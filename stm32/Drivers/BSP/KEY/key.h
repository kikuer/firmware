#ifndef INDUSTRIAL_KEY_H
#define INDUSTRIAL_KEY_H

#include <stdint.h>

#define KEY_LEFT  (1U << 0)
#define KEY_DOWN  (1U << 1)
#define KEY_RIGHT (1U << 2)
#define KEY_UP    (1U << 3)

/* PE2/3/4 active low, PA0 active high, per the reference project. */
void key_init(void);
uint32_t key_read_pressed(void);

#endif
