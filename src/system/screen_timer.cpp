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

ScreenTimer *gScreenTimer;

const u8 gScreenTimerGlyphs[] = {
#include "data/system/screen_timer/gScreenTimerGlyphs.inc"
};

/* Counts the timer and draws it as mm:ss:hh. A digit is two tiles of the font, one above the other; the
 * colons sit a pixel higher. */
void ScreenTimer::run()
{
    u8 digits[8];
    u8 n;

    /* the timer counts only while it is not stopped */
    if (!stopped)
    {
        /* counting up: at the top of the range the timer stops */
        if (dir > 0)
        {
            if (++frames == 60)
            {
                frames = 0;

                if (++seconds == 60)
                {
                    seconds = 0;

                    if (++minutes == 100)
                    {
                        minutes = 0;
                        frames = 59;
                        seconds = 59;
                        minutes = 99;
                        hundredths = 99;
                        dir = 0;
                    }
                }
            }
        }
        else if (dir < 0)
        {
            /* counting down: borrows from the seconds and minutes */
            if (--frames < 0)
            {
                frames = 59;

                if (--seconds < 0)
                {
                    seconds = 59;

                    if (--minutes < 0)
                    {
                        dir = 0;
                        hundredths = 0;
                        minutes = 0;
                        seconds = 0;
                        frames = 0;
                    }
                }
            }

            /* down to zero: the timer stops */
            if (frames + seconds + minutes == 0)
            {
                hundredths = 0;
                dir = 0;
            }
        }
    }

    /* no tile given: nothing is drawn */
    if (tile == SCREEN_TIMER_NO_TILE)
        return;
    if (!shown)
        return;

    /* the two colons between the numbers */
    digits[2] = digits[5] = 32;
    u8 tileOfs = 0;

    /* the minutes: tens first, then units, each as a tile offset */
    for (n = minutes; n > 9; n -= 10)
        tileOfs += 2;

    digits[0] = tileOfs;
    tileOfs = 0;
    for (; n != 0; n--)
        tileOfs += 2;

    digits[1] = tileOfs;
    tileOfs = 0;
    for (n = seconds; n > 9; n -= 10)
        tileOfs += 2;

    digits[3] = tileOfs;
    tileOfs = 0;
    for (; n != 0; n--)
        tileOfs += 2;

    digits[4] = tileOfs;

    /* the hundredths come from the frames: 60 frames are a second */
    n = DIV(frames * 100, 60);
    hundredths = n;
    tileOfs = 0;

    for (; n > 9; n -= 10)
        tileOfs += 2;
    digits[6] = tileOfs;
    tileOfs = 0;

    for (; n != 0; n--)
        tileOfs += 2;
    digits[7] = tileOfs;
    u16 *oam = gSys.oamCur;

    u16 x = this->x;

    /* each digit gets its sprite, 8 pixels further right */
    for (s32 i = 0; i < 8; i++, x += 8)
    {
        u16 dy = (i == 2 || i == 5) ? -1 : 0;
        u16 y = this->y;

        oam[0] = OAM_Y(y + dy) | OAM_TALL;
        oam[1] = OAM_X(x);
        oam[2] = OAM_PALETTE(palette) | ((tile >> 5) + digits[i]);
        oam += 4;
    }

    gSys.oamCur = oam;
}

/* Makes the timer unless there is one, asleep. */
void screen_timer_open(u32 prio)
{
    if (gScreenTimer == NULL)
    {
        gScreenTimer = new (HEAP_IWRAM, "TIME", false) ScreenTimer(prio, "TIME");
        gScreenTimer->pause();
    }
}

void screen_timer_close(void)
{
    if (gScreenTimer != NULL)
    {
        delete gScreenTimer;
        gScreenTimer = NULL;
    }
}

/* Makes the timer, hidden and at zero. */
ScreenTimer::ScreenTimer(u8 prio, const char *tag) : Task(prio, tag)
{
    glyphs = new (HEAP_EWRAM, "TIME", false) u8[read_packed_length(gScreenTimerGlyphs)];
    gRamDecompressRoutine(gScreenTimerGlyphs, glyphs);

    tile = 0;
    minutes = 0;
    seconds = 0;
    frames = 0;
    hundredths = 0;
    shown = 0;
}

ScreenTimer::~ScreenTimer()
{
    delete[] glyphs;
}

/* Sets the place in the OBJ VRAM and the palette, and copies the digits there. */
void ScreenTimer::set_gfx(u16 vramOffset, u8 palette)
{
    tile = vramOffset;

    if (vramOffset != SCREEN_TIMER_NO_TILE)
    {
        dma_copy_or_queue(glyphs, OBJ_TILES(0) + vramOffset, read_packed_length(gScreenTimerGlyphs), 32,
                          DMA_NEXT_VBLANK);
    }

    this->palette = palette;
}

/* Sets the time; the timer stands still. */
void ScreenTimer::set_time(s8 minutes, s8 seconds, s8 frames)
{
    this->minutes = minutes;
    this->seconds = seconds;
    this->frames = frames;
    hundredths = DIV(frames * 100, 60);
    dir = 0;
    stopped = 0;
}

void ScreenTimer::show_at(u8 pos)
{
    x = pos;
    y = pos;
    shown = 1;
}
