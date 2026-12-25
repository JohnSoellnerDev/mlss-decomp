/* Fixed-point division and multiplication, and the digits of a number. */

#include "global.h"
#include "math/fixed.h"

/* 1 / x in 8.8 fixed point */
s16 recip_fixed16(s16 x)
{
    s32 n = 0x10000;

    return n / x;
}

s16 fixed_div_8_8(s16 num, s16 den)
{
    return (num << 8) / den;
}

s16 fixed_mul_8_8(s16 a, s16 b)
{
    s32 product = a * b;

    product /= 256;
    return product;
}

u32 decimal_digits(s32 x)
{
    u32 digits = 0;
    s32 power = 1;

    do
    {
        digits++;
        power = power * 10;
    } while (power <= x);

    return digits;
}
