#ifndef GUARD_SYSTEM_SCREEN_TIMER_H
#define GUARD_SYSTEM_SCREEN_TIMER_H

#include "global.h"

struct ScreenTimer;

void screen_timer_close(void);
void screen_timer_open(u32 prio);

#endif /* GUARD_SYSTEM_SCREEN_TIMER_H */
