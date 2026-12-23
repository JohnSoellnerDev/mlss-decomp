/* The game's random number generator, a Mersenne Twister (MT19937). */

#include "global.h"
#include "math/mt19937.h"

#define MT_N 624
#define MT_M 397
#define MT_MATRIX_A 0x9908B0DF
#define MT_UPPER_MASK 0x80000000
#define MT_LOWER_MASK 0x7FFFFFFF
#define MT_MIXBITS(u, v) (((u) & MT_UPPER_MASK) | ((v) & MT_LOWER_MASK))
#define MT_TWIST(u, v) ((MT_MIXBITS(u, v) >> 1) ^ ((bool)((v) & 1) ? MT_MATRIX_A : 0))
#define MT_TEMPERING_MASK_B 0x9D2C5680
#define MT_TEMPERING_MASK_C 0xEFC60000

/* Mersenne Twister (MT19937) generator state. */
struct Mt19937
{
    u32 state[MT_N];
    s32 left;               /* words left before the state is regenerated */
    u32 *next;              /* next state word to temper and return */
};

/* Returns the next 32-bit random number. Once the state words are used up, all of them are made anew first.
   The code follows the version its authors published in 2002 (mt19937ar-cok.c). */
u32 mt19937_next(void)
{
    u32 y;

    if (--gRandomState->left == 0)
    {
        u32 *word = gRandomState->state;
        s32 count;

        gRandomState->left = MT_N;
        gRandomState->next = gRandomState->state;

        for (count = MT_N - MT_M + 1; --count; word++)
            *word = word[MT_M] ^ MT_TWIST(word[0], word[1]);
        /* from here on the word M ahead is one of those at the start of the state */
        for (count = MT_M; --count; word++)
            *word = word[MT_M - MT_N] ^ MT_TWIST(word[0], word[1]);
        *word = word[MT_M - MT_N] ^ MT_TWIST(word[0], gRandomState->state[0]);
    }

    /* tempering */
    y = *gRandomState->next++;
    y ^= y >> 11;
    y ^= (y << 7) & MT_TEMPERING_MASK_B;
    y ^= (y << 15) & MT_TEMPERING_MASK_C;
    y ^= y >> 18;
    return y;
}

/* Seeds the Mersenne Twister state mt from seed (Knuth's initialisation, multiplier 0x6C078965) and makes
   it the game's generator. */
void mt19937_seed(struct Mt19937 *mt, u32 seed)
{
    s32 i;

    gRandomState = mt;
    mt->state[0] = seed;
    for (i = 1; i < MT_N; i++)
        gRandomState->state[i] =
            0x6C078965 * (gRandomState->state[i - 1] ^ (gRandomState->state[i - 1] >> 30)) + i;
    gRandomState->left = 1;
}
