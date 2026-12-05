#include "key_debounce.h"
#include "key.h"

/* Returns a failure bit mask; this test uses no hardware or FreeRTOS. */
int key_debounce_test(void)
{
    key_debounce_t state;
    int failures = 0;
    key_debounce_init(&state);
    if (key_debounce_update(&state, KEY_LEFT) != 0U) failures |= 1;
    if (key_debounce_update(&state, 0U) != 0U) failures |= 1;
    if (key_debounce_update(&state, KEY_LEFT) != 0U) failures |= 1;
    if (key_debounce_update(&state, KEY_LEFT) != 0U) failures |= 1;
    if (key_debounce_update(&state, KEY_LEFT) != KEY_LEFT) failures |= 2;
    if (key_debounce_update(&state, KEY_LEFT) != 0U) failures |= 4;
    if (key_debounce_update(&state, 0U) != 0U) failures |= 8;
    if (key_debounce_update(&state, 0U) != 0U) failures |= 8;
    if (key_debounce_update(&state, 0U) != 0U || state.stable != 0U) failures |= 8;
    if (key_debounce_update(&state, KEY_LEFT | KEY_UP) != 0U) failures |= 16;
    if (key_debounce_update(&state, KEY_LEFT | KEY_UP) != 0U) failures |= 16;
    if (key_debounce_update(&state, KEY_LEFT | KEY_UP) != (KEY_LEFT | KEY_UP)) failures |= 16;
    if (state.stable != (KEY_LEFT | KEY_UP)) failures |= 32;
    return failures;
}

#ifdef KEY_DEBOUNCE_TEST_MAIN
int main(void) { return key_debounce_test(); }
#endif
