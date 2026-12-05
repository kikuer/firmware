#ifndef INDUSTRIAL_KEY_DEBOUNCE_H
#define INDUSTRIAL_KEY_DEBOUNCE_H

#include <stdint.h>

typedef struct
{
    uint32_t stable;
    uint32_t candidate;
    uint8_t samples[4];
} key_debounce_t;

void key_debounce_init(key_debounce_t *state);
/* Call at 10 ms intervals; returns new press events after 3 stable samples. */
uint32_t key_debounce_update(key_debounce_t *state, uint32_t raw_pressed);
#endif
