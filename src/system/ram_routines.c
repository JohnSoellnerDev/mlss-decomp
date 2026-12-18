/* agbcc: -fno-builtin */
#include "global.h"
#include "structs.h"
#include "ram_routines.h"

/* Start-up helpers: copy the IWRAM routine blocks (memory and math routines) into RAM, read the
   current scanline and turn arc_tan2 into a byte angle. */

u32 arc_tan2(s32 x, s32 y);
void cpu_set(const void *src, void *dst, u32 ctl);

/* Copies the RAM routine block (iwram_fill up to iwram_sqrt) into the heap block at buf, 4-byte aligned, and
 * points gMemRoutines at the copy. Returns the first byte after the copy. Without a block, gMemRoutines is
 * set to the original iwram_fill and it returns 0. */
u8 *mem_routines_init(u8 *buf)
{
    u8 *copy;
    u32 routineSize;
    u32 routineStart;

    if (buf == 0)
    {
        gMemRoutines = iwram_fill;
        return 0;
    }
    copy = (u8 *)(((u32)buf + 3) & -4);
    routineStart = (u32)iwram_fill;
    routineSize = (u32)iwram_sqrt - routineStart;
    cpu_set(iwram_fill, copy, (routineSize << 10) >> 11);
    gMemRoutines = copy;
    copy += routineSize;
    return copy;
}

/* Reads the current scanline (REG_VCOUNT, 0-159 are drawn lines) into *scanline and returns it. */
u8 vcount_store(u8 *scanline)
{
    *scanline = REG_VCOUNT;
    return *scanline;
}

/* Angle from (dx, dy) as one byte: 0-255 is a full turn, from arc_tan2 shifted down to its top 8 bits. */
u32 atan2_angle(s16 dx, s16 dy)
{
    return (arc_tan2(dx, dy) << 16) >> 24;
}

/* Copies the math routines (sqrt through the sine tables) from ROM into IWRAM at buf, 4-byte aligned,
 * and points gMathRoutines at the copy. Returns the first byte after the copy, or 0 when buf is NULL
 * (then the routines stay in ROM). */
u8 *math_routines_init(u8 *buf)
{
    u8 *dst;
    u32 blockSize;
    u32 sqrtStart;

    if (buf == 0)
    {
        gMathRoutines = iwram_sqrt;
        return 0;
    }
    dst = (u8 *)(((u32)buf + 3) & -4);
    sqrtStart = (u32)iwram_sqrt;
    blockSize = (u32)gSineTable - sqrtStart;
    cpu_set(iwram_sqrt, dst, ((blockSize << 9) >> 11) | 0x04000000);
    gMathRoutines = dst;
    dst += blockSize;
    return dst;
}
