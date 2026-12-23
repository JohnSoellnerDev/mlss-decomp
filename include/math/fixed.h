#ifndef GUARD_MATH_FIXED_H
#define GUARD_MATH_FIXED_H

#include "global.h"

s16 recip_fixed16(s16 x);
s16 fixed_div_8_8(s16 num, s16 den);
s16 fixed_mul_8_8(s16 a, s16 b);
u32 decimal_digits(s32 x);

#endif /* GUARD_MATH_FIXED_H */
