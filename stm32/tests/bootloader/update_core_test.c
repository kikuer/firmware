#include "update_core.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define BASE 0x08000000u
static unsigned char flash[1024 * 1024];
static int writes_before_failure = -1;
static int read_flash(uint32_t a, void *p, size_t n) {
    if (a < BASE || n > sizeof flash || a - BASE > sizeof flash - n) return 0;
    memcpy(p, flash + a - BASE, n); return 1;
}
static int write_word(uint32_t a, uint32_t value) {
    uint32_t old;
    if (writes_before_failure == 0) return 0;
    if (writes_before_failure > 0) --writes_before_failure;
    if ((a & 3u) || !read_flash(a, &old, 4) || (old & value) != value) return 0;
    memcpy(flash + a - BASE, &value, 4); return 1;
}
static int erase_range(uint32_t a, size_t n) { memset(flash + a - BASE, 0xff, n); return 1; }
static int erase_stage(void) { return erase_range(UPDATE_STAGE_BASE, UPDATE_SLOT_SIZE); }
static int erase_app(void) { return erase_range(UPDATE_APP_BASE, UPDATE_SLOT_SIZE); }
static const update_storage_t storage = {read_flash, write_word, erase_stage, erase_app};

static void receive(update_session_t *s, const unsigned char *img, size_t n) {
    assert(update_begin(s, (uint32_t)n, update_crc32(0, img, n)));
    for (uint32_t i = 0; i < n; i += 4) {
        uint32_t word = 0xffffffffu;
        size_t k = n - i < 4 ? n - i : 4;
        memcpy(&word, img + i, k);
        assert(update_data(s, i, word));
        assert(update_data(s, i, word)); /* Lost acknowledgement. */
        assert(!update_data(s, i, word ^ 1u));
    }
    assert(update_finish(s));
}

int main(void) {
    unsigned char image[67];
    uint32_t stack = 0x20020000u, reset = UPDATE_APP_BASE + 9u;
    memset(flash, 0xff, sizeof flash); memset(image, 0x5a, sizeof image);
    memcpy(image, &stack, 4); memcpy(image + 4, &reset, 4);
    assert(update_crc32(0, "123456789", 9) == 0xcbf43926u);
    assert(update_idle_action(1, 1, 5000) == UPDATE_WAIT);
    assert(update_idle_action(1, 1, 5001) == UPDATE_RESET);
    assert(update_idle_action(0, 1, 5001) == UPDATE_BOOT_APP);
    assert(update_idle_action(0, 0, 5001) == UPDATE_WAIT);
    assert(!update_vector_valid(stack, UPDATE_APP_BASE + 8u, sizeof image));
    assert(!update_vector_valid(0x20020008u, reset, sizeof image));
    update_session_t s = {.storage = storage};
    assert(!update_recover(&storage));
    assert(update_begin(&s, sizeof image, 1));
    assert(!update_data(&s, 4, 0));
    assert(!update_finish(&s));
    receive(&s, image, sizeof image);
    for (int cut = 0; cut < 18; ++cut) {
        writes_before_failure = cut;
        assert(!update_recover(&storage));
        writes_before_failure = -1;
        /* Simulate power loss before trying the same pending installation again. */
        if (cut == 17) break;
    }
    writes_before_failure = -1;
    assert(update_recover(&storage));
    assert(!memcmp(flash + UPDATE_APP_BASE - BASE, image, sizeof image));
    assert(update_recover(&storage));
    image[15] ^= 1;
    receive(&s, image, sizeof image);
    flash[UPDATE_STAGE_BASE - BASE + 16] ^= 1; /* Corrupt staging; do not erase app. */
    assert(!update_recover(&storage));
    assert(flash[UPDATE_APP_BASE - BASE + 15] != image[15]);
    /* A bad pending image can be replaced and installed on a later attempt. */
    receive(&s, image, sizeof image);
    assert(update_recover(&storage));
    assert(!memcmp(flash + UPDATE_APP_BASE - BASE, image, sizeof image));
    puts("bootloader update core: all tests passed");
    return 0;
}
