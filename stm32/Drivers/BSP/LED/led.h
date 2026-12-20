#ifndef INDUSTRIAL_LED_H
#define INDUSTRIAL_LED_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { LED_0 = 0, LED_1 = 1 } led_id_t;

/* PF9 red and PF10 green, both active low, as in led0_led1. */
void led_init(void);
void led_set(led_id_t led, bool on);
void led_toggle(led_id_t led);
/* Optional TIM14 PWM on LED0; retain the normal on/off and toggle API. */
void led0_pwm_enable(uint8_t brightness_percent);
void led0_set_brightness(uint8_t brightness_percent);
#endif
