#ifndef GUARD_SYSTEM_SCREEN_TIMER_H
#define GUARD_SYSTEM_SCREEN_TIMER_H

#include "global.h"

struct ScreenTimer;

void screen_timer_update(struct ScreenTimer *timer);
void screen_timer_show_at(struct ScreenTimer *timer, u8 pos);
void screen_timer_set_time(struct ScreenTimer *timer, s8 minutes, s8 seconds, s8 frames);
void screen_timer_set_gfx(struct ScreenTimer *timer, u16 vramOffset, u8 palette);
void screen_timer_destroy(struct ScreenTimer *timer, u32 prio);
struct ScreenTimer *screen_timer_create(struct ScreenTimer *timer, u8 prio, const u8 *tag);
void screen_timer_close(void);
void screen_timer_open(u32 prio);

#endif /* GUARD_SYSTEM_SCREEN_TIMER_H */
