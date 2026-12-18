#ifndef GUARD_SYSTEM_MT19937_H
#define GUARD_SYSTEM_MT19937_H

#include "global.h"

struct Mt19937;

/* The game's random number generator, a Mersenne Twister (MT19937): gRandomState is the state it runs on. */

u32 mt19937_next(void);
void mt19937_seed(struct Mt19937 *mt, u32 seed);
extern struct Mt19937 *gRandomState;

#endif /* GUARD_SYSTEM_MT19937_H */
