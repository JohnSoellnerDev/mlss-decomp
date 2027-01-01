/* The routines that run in RAM are copied there at the start; and two short helpers */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "system/ram_routines.h"

/* mem_routines_init for square root, division and remainder (math/math_routines.s) */
u8 *math_routines_init(u8 *buf)
{
    u8 *dst;
    u32 blockSize;
    u8 *start;

    if (buf == NULL)
    {
        gSqrt = iwram_sqrt;
        return NULL;
    }

    dst = (u8 *)(((u32)buf + 3) & -4);
    start = math_routines;
    blockSize = math_routines_end - start;
    CpuCopy32(start, dst, blockSize);
    gSqrt = (s32 (*)(s32))dst;
    dst += blockSize;
    return dst;
}

/* The direction of (dx, dy), 0x100 to a turn */
u32 atan2_angle(s32 dx, s32 dy)
{
    return arc_tan2(dx, dy) >> 8;
}

/* The line of the screen that is being drawn (0-227) */
u8 vcount_store(u8 *scanline)
{
    *scanline = REG_VCOUNT;
    return *scanline;
}

/* Copies the routines that fill and copy memory into buf, from where they run faster, and returns the end of
 * the copy. Without buf they stay where they are. */
u8 *mem_routines_init(u8 *buf)
{
    u8 *copy;
    u32 routineSize;
    u8 *start;

    if (buf == NULL)
    {
        gMemFill = iwram_fill;
        return NULL;
    }

    copy = (u8 *)(((u32)buf + 3) & -4);
    start = mem_routines;
    routineSize = mem_routines_end - start;
    CpuCopy16(start, copy, routineSize);
    gMemFill = (void (*)(u32, void *, u32))copy;
    copy += routineSize;
    return copy;
}
