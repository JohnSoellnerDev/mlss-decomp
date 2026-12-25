#ifndef GUARD_STRUCT_SCREEN_TIMER_H
#define GUARD_STRUCT_SCREEN_TIMER_H

#include "global.h"
#include "struct/task.h"

/* ScreenTimer.tile: the digits have no place in VRAM yet */
#define SCREEN_TIMER_NO_TILE 0xFFFF

/* The timer on the screen that scripts start (gScreenTimer): mm:ss:hh, drawn with eight sprites
 * (screen_timer_update). */
struct ScreenTimer
{
    struct Task task;
    void *glyphs; /* the unpacked tiles of the digits */
    u16 tile;     /* where they are in the OBJ VRAM, a byte offset */
    s8 minutes;
    s8 seconds;
    s8 frames;
    s8 hundredths; /* what screen_timer_update shows for the frames */

    u8 x;
    u8 y;
    u8 shown      : 1;
    u8 stopped    : 1;
    u8 palette    : 4;
    u8 unused28_6 : 2;
    s8 dir; /* 1 counts up, -1 down, 0: at the end */
};

extern struct ScreenTimer *gScreenTimer;

#endif /* GUARD_STRUCT_SCREEN_TIMER_H */
