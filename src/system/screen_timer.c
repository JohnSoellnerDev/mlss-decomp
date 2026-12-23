/* The clock at the edge of the screen that counts a time down. */

#include "global.h"
#include "struct/screen_timer.h"
#include "struct/sys.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/screen_timer.h"
#include "system/task.h"
#include "system/unpack.h"

extern const u8 gScreenTimerClass[];

extern const u8 gScreenTimerGlyphs[];
extern const u8 gHeapTagScreenTimer[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);

/* Counts the timer and draws it as mm:ss:hh. A digit is two tiles of the font, one above the other; the colons
   sit a pixel higher. */
void screen_timer_update(struct ScreenTimer *timer)
{
    u8 digits[8];
    u8 n;
    u8 tileOfs;
    s16 *oam;
    u16 x;
    u16 y;
    u16 dy;
    s32 i;

    if (!timer->stopped)
    {
        if (timer->dir > 0)
        {
            if (++timer->frames == 60)
            {
                timer->frames = 0;
                if (++timer->seconds == 60)
                {
                    timer->seconds = 0;
                    if (++timer->minutes == 100)
                    {
                        timer->minutes = 0;
                        timer->frames = 59;
                        timer->seconds = 59;
                        timer->minutes = 99;
                        timer->hundredths = 99;
                        timer->dir = 0;
                    }
                }
            }
        }
        else if (timer->dir < 0)
        {
            if (--timer->frames < 0)
            {
                timer->frames = 59;
                if (--timer->seconds < 0)
                {
                    timer->seconds = 59;
                    if (--timer->minutes < 0)
                    {
                        timer->dir = 0;
                        timer->hundredths = 0;
                        timer->minutes = 0;
                        timer->seconds = 0;
                        timer->frames = 0;
                    }
                }
            }
            if (timer->frames + timer->seconds + timer->minutes == 0)
            {
                timer->hundredths = 0;
                timer->dir = 0;
            }
        }
    }

    if (timer->tile == SCREEN_TIMER_NO_TILE)
        return;
    if (!timer->shown)
        return;

    digits[2] = digits[5] = 0x20;
    tileOfs = 0;
    for (n = timer->minutes; n > 9; n -= 10)
        tileOfs += 2;
    digits[0] = tileOfs;
    tileOfs = 0;
    for (; n != 0; n--)
        tileOfs += 2;
    digits[1] = tileOfs;
    tileOfs = 0;
    for (n = timer->seconds; n > 9; n -= 10)
        tileOfs += 2;
    digits[3] = tileOfs;
    tileOfs = 0;
    for (; n != 0; n--)
        tileOfs += 2;
    digits[4] = tileOfs;
    n = DIV(timer->frames * 100, 60);
    timer->hundredths = n;
    tileOfs = 0;
    for (; n > 9; n -= 10)
        tileOfs += 2;
    digits[6] = tileOfs;
    tileOfs = 0;
    for (; n != 0; n--)
        tileOfs += 2;
    digits[7] = tileOfs;

    oam = gSys.oamCur;
    x = timer->x;
    for (i = 0; i < 8; i++, x += 8)
    {
        dy = (i == 2 || i == 5) ? 0xFFFF : 0;
        y = timer->y;
        oam[0] = ((y + dy) & 0xFF) | 0x8000;
        oam[1] = x & 0x1FF;
        oam[2] = (timer->palette << 12) | ((timer->tile >> 5) + digits[i]);
        oam += 4;
    }
    gSys.oamCur = oam;
}

void screen_timer_show_at(struct ScreenTimer *timer, u8 pos)
{
    timer->x = pos;
    timer->y = pos;
    timer->shown = 1;
}

/* Sets the time; the timer stands still. */
void screen_timer_set_time(struct ScreenTimer *timer, s8 minutes, s8 seconds, s8 frames)
{
    timer->minutes = minutes;
    timer->seconds = seconds;
    timer->frames = frames;
    timer->hundredths = DIV(frames * 100, 60);
    timer->dir = 0;
    timer->stopped = 0;
}

/* Sets the place in the OBJ VRAM and the palette, and copies the digits there. */
void screen_timer_set_gfx(struct ScreenTimer *timer, u16 firstTile, u8 palette)
{
    u32 size;

    timer->tile = firstTile;
    if (firstTile != SCREEN_TIMER_NO_TILE)
    {
        size = read_packed_length(gScreenTimerGlyphs);
        dma_copy_or_queue(timer->glyphs, OBJ_TILES(0) + firstTile, size, 0x20, 0);
    }
    timer->palette = palette;
}

void screen_timer_destroy(struct ScreenTimer *timer, u32 prio)
{
    timer->task.vtable = gScreenTimerClass;
    if (timer->glyphs != NULL)
        heap_delete_array(timer->glyphs);
    task_remove(&timer->task, prio);
}

/* Makes the timer, hidden and at zero. */
struct ScreenTimer *screen_timer_create(struct ScreenTimer *timer, u8 prio, const u8 *tag)
{
    task_insert(&timer->task, prio, tag);
    timer->task.vtable = gScreenTimerClass;
    timer->glyphs = heap_new_array(read_packed_length(gScreenTimerGlyphs), 1, gHeapTagScreenTimer, 0);
    gRamDecompressRoutine(gScreenTimerGlyphs, timer->glyphs);
    timer->tile = 0;
    timer->minutes = 0;
    timer->seconds = 0;
    timer->frames = 0;
    timer->hundredths = 0;
    timer->shown = 0;
    return timer;
}

void screen_timer_close(void)
{
    if (gScreenTimer != NULL)
    {
        screen_timer_destroy(gScreenTimer, 3);
        gScreenTimer = NULL;
    }
}

/* Makes the timer unless there is one, asleep. */
void screen_timer_open(u32 prio)
{
    if (gScreenTimer == NULL)
    {
        gScreenTimer = screen_timer_create(heap_new(sizeof(struct ScreenTimer), 0, gHeapTagScreenTimer, 0),
                                           prio, gHeapTagScreenTimer);
        task_pause(&gScreenTimer->task);
    }
}
