#ifndef INDUSTRIAL_LED_H
#define INDUSTRIAL_LED_H

#include <stdbool.h>

typedef enum { LED_0 = 0, LED_1 = 1 } led_id_t;

/* PF9 red and PF10 green, both active low, as in led0_led1. */
void led_init(void);
void led_set(led_id_t led, bool on);
void led_toggle(led_id_t led);
#endif
