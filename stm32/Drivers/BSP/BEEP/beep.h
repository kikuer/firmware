#ifndef INDUSTRIAL_BEEP_H
#define INDUSTRIAL_BEEP_H

/* PF8: high is sounding and low is silent on the tested board. */
typedef enum
{
    BEEP_LEVEL_LOW = 0,
    BEEP_LEVEL_HIGH = 1
} beep_level_t;

/* Reference board: PF8 push-pull output, initially low. */
void beep_init(void);
void beep_set_level(beep_level_t level);
void beep_on(void);
void beep_off(void);

#endif
