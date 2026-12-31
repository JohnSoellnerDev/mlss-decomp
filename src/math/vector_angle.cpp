/* The angle of a vector. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "script/script_vars.h"
#include "struct/game_vars.h"
#include "struct/party.h"
#include "struct/script.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "text/get_font.h"

/* The angle of a vector (0x10000: a full turn), counted from 5/16 of a turn. The BIOS takes only 16 bits per
 * part. */
u16 vector_angle(s32 x, s32 y)
{
    s32 absX;
    s32 absY;
    s32 negX;
    s32 negY;

    absX = x;
    if (absX < 0)
    {
        negX = 1;
        absX = -absX;
    }
    else
    {
        negX = 0;
    }

    absY = y;
    if (absY < 0)
    {
        negY = 1;
        absY = -absY;
    }
    else
    {
        negY = 0;
    }

    while (((absX | absY) & 0xFFFF8000) != 0)
    {
        absX >>= 1;
        absY >>= 1;
    }

    if (negX)
        absX = -absX;
    if (negY)
        absY = -absY;
    return arc_tan2(absX, absY) + FULL_TURN * 5 / 16;
}
