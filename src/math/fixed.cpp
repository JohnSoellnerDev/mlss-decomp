/* Fixed-point division and multiplication, and the digits of a number. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "math/fixed.h"
#include "struct/unpack_job.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/unpack.h"

u8 gUnpackSuspended;
u32 gUnpackRegs[16];
u32 gUnpackSp;
u32 gMainSp;
u32 gUnpackPc;
void (*gUnpackTask)(void);
u8 gUnpackRunning;

void unpack_reset(void)
{
    gUnpackSuspended = 0;
    gUnpackSp = gUnpackStackTop;
    gUnpackTask = NULL;
}

u32 decimal_digits(s32 x)
{
    u32 digits = 0;
    s32 power = 1;

    do
    {
        digits++;
        power *= 10;
    } while (power <= x);

    return digits;
}

s16 fixed_mul_8_8(s16 a, s16 b)
{
    s32 product = a * b;

    product /= 256;
    return product;
}

s16 fixed_div_8_8(s16 num, s16 den)
{
    return (num << 8) / den;
}

/* 1 / x in 8.8 fixed point */
s16 recip_fixed16(s16 x)
{
    s32 n = 0x10000;

    return n / x;
}
