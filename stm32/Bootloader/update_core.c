#include "update_core.h"

int update_idle_action(int install_ready, int valid_app, uint32_t idle_ms)
{
    if (idle_ms <= 5000u) return UPDATE_WAIT;
    if (install_ready) return UPDATE_RESET;
    return valid_app ? UPDATE_BOOT_APP : UPDATE_WAIT;
}

uint32_t update_crc32(uint32_t crc, const void *data, size_t size)
{
    const uint8_t *p = data;
    crc ^= 0xffffffffu;
    while (size--) {
        crc ^= *p++;
        for (unsigned i = 0; i < 8; ++i)
            crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return crc ^ 0xffffffffu;
}

int update_vector_valid(uint32_t stack, uint32_t reset, uint32_t size)
{
    uint32_t address = reset & ~1u;
    return (stack & 7u) == 0u && stack > 0x20000000u && stack <= 0x20020000u &&
           (reset & 1u) != 0u && size >= 8u && size <= UPDATE_SLOT_SIZE &&
           address >= UPDATE_APP_BASE && address - UPDATE_APP_BASE < size;
}

int update_latest(const update_storage_t *s, update_record_t *last, uint32_t *last_address)
{
    int result = 0;
    for (uint32_t pos = UPDATE_META_BASE; pos <= UPDATE_META_BASE + UPDATE_META_SIZE - sizeof(update_record_t); pos += sizeof(update_record_t)) {
        update_record_t r;
        if (!s->read(pos, &r, sizeof r)) return -1;
        if (r.state == UPDATE_ERASED) continue; /* Also skip interrupted, uncommitted records. */
        if (r.state != UPDATE_PENDING && r.state != UPDATE_INSTALLED) return -1;
        if (r.size < 8u || r.size > UPDATE_SLOT_SIZE) return -1;
        *last = r;
        *last_address = pos;
        result = r.state == UPDATE_PENDING ? 2 : 1;
    }
    return result;
}

static int image_valid(const update_storage_t *s, uint32_t base, uint32_t size, uint32_t expected)
{
    uint8_t data[128];
    uint32_t vectors[2], crc = 0;
    if (!s->read(base, vectors, sizeof vectors) || !update_vector_valid(vectors[0], vectors[1], size)) return 0;
    for (uint32_t off = 0; off < size;) {
        size_t n = size - off < sizeof data ? size - off : sizeof data;
        if (!s->read(base + off, data, n)) return 0;
        crc = update_crc32(crc, data, n);
        off += (uint32_t)n;
    }
    return crc == expected;
}

int update_begin(update_session_t *s, uint32_t size, uint32_t crc)
{
    update_record_t r;
    uint32_t address;
    int status = update_latest(&s->storage, &r, &address);
    s->receiving = 0;
    /* A damaged pending image can be replaced; until another record commits,
       recovery stays in the loader and never boots a partially copied app. */
    if (status < 0 || size < 8u || size > UPDATE_SLOT_SIZE) return 0;
    for (address = UPDATE_META_BASE; address <= UPDATE_META_BASE + UPDATE_META_SIZE - sizeof r; address += sizeof r) {
        if (!s->storage.read(address, &r, sizeof r)) return 0;
        if (r.size == UPDATE_ERASED && r.crc == UPDATE_ERASED && r.state == UPDATE_ERASED) break;
    }
    if (address > UPDATE_META_BASE + UPDATE_META_SIZE - sizeof r || !s->storage.erase_stage()) return 0;
    s->size = size; s->crc = crc; s->offset = 0; s->receiving = 1;
    return 1;
}

int update_data(update_session_t *s, uint32_t offset, uint32_t word)
{
    uint32_t old;
    if (!s->receiving || (offset & 3u) || offset >= s->size || offset > s->offset) return 0;
    if (offset < s->offset) /* Retry after a lost acknowledgement, never overwrite. */
        return s->storage.read(UPDATE_STAGE_BASE + offset, &old, sizeof old) && old == word;
    if (!s->storage.write_word(UPDATE_STAGE_BASE + offset, word)) return 0;
    if (!s->storage.read(UPDATE_STAGE_BASE + offset, &old, sizeof old) || old != word) return 0;
    s->offset += 4u;
    return 1;
}

int update_finish(update_session_t *s)
{
    update_record_t r;
    uint32_t address;
    if (!s->receiving || s->offset < s->size || !image_valid(&s->storage, UPDATE_STAGE_BASE, s->size, s->crc)) return 0;
    for (address = UPDATE_META_BASE; address <= UPDATE_META_BASE + UPDATE_META_SIZE - sizeof r; address += sizeof r) {
        if (!s->storage.read(address, &r, sizeof r)) return 0;
        if (r.size == UPDATE_ERASED && r.crc == UPDATE_ERASED && r.state == UPDATE_ERASED) break;
    }
    if (address > UPDATE_META_BASE + UPDATE_META_SIZE - sizeof r) return 0;
    /* Commit marker is written last; prior to it the old app is untouched. */
    if (!s->storage.write_word(address, s->size) || !s->storage.write_word(address + 4u, s->crc) ||
        !s->storage.write_word(address + 8u, UPDATE_PENDING)) return 0;
    s->receiving = 0;
    return 1;
}

int update_recover(const update_storage_t *s)
{
    update_record_t r;
    uint32_t address, word;
    int state = update_latest(s, &r, &address);
    if (state <= 0) return 0;
    if (state == 2) {
        if (!image_valid(s, UPDATE_STAGE_BASE, r.size, r.crc) || !s->erase_app()) return 0;
        for (uint32_t off = 0; off < r.size; off += 4u) {
            if (!s->read(UPDATE_STAGE_BASE + off, &word, sizeof word) ||
                !s->write_word(UPDATE_APP_BASE + off, word)) return 0;
        }
        if (!image_valid(s, UPDATE_APP_BASE, r.size, r.crc) ||
            !s->write_word(address + 8u, UPDATE_INSTALLED)) return 0;
    }
    return image_valid(s, UPDATE_APP_BASE, r.size, r.crc);
}
