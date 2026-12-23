#ifndef GUARD_MARIO_BROS_SCREEN_UTIL_H
#define GUARD_MARIO_BROS_SCREEN_UTIL_H

#include "global.h"

void mb_stop_irqs(void);
void mb_screen_off(void);
void mb_rand_step(void);
void mb_reset_scroll(void);
void mb_fade_to_stage(u8 stage);

#endif /* GUARD_MARIO_BROS_SCREEN_UTIL_H */
