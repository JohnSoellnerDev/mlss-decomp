#ifndef GUARD_MATH_MT19937_H
#define GUARD_MATH_MT19937_H

#include "global.h"
#include "system/interwork_glue.h"

#define MT_N 624

/* Mersenne Twister (MT19937) generator state. */
struct Mt19937
{
    u32 state[MT_N];
    s32 left;  /* words left before the state is regenerated */
    u32 *next; /* next state word to temper and return */
};

u32 mt19937_next(void);
void mt19937_seed(struct Mt19937 *mt, u32 seed);

extern struct Mt19937 *gRandomState;

#endif /* GUARD_MATH_MT19937_H */
