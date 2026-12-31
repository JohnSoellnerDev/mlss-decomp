/* The game's random number generator, a Mersenne Twister (MT19937). */

#include "global.h"
#include "math/mt19937.h"

#define MT_M                397
#define MT_MATRIX_A         0x9908B0DF
#define MT_UPPER_MASK       0x80000000
#define MT_LOWER_MASK       0x7FFFFFFF
#define MT_TEMPERING_MASK_B 0x9D2C5680
#define MT_TEMPERING_MASK_C 0xEFC60000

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
            *word = word[MT_M] ^ ((((word[0] & MT_UPPER_MASK) | (word[1] & MT_LOWER_MASK)) >> 1) ^
                                  ((word[1] & 1) ? MT_MATRIX_A : 0));

        /* from here on the word M ahead is one of those at the start of the state */
        for (count = MT_M; --count; word++)
            *word = word[MT_M - MT_N] ^ ((((word[0] & MT_UPPER_MASK) | (word[1] & MT_LOWER_MASK)) >> 1) ^
                                         ((word[1] & 1) ? MT_MATRIX_A : 0));

        *word = word[MT_M - MT_N] ^
                ((((word[0] & MT_UPPER_MASK) | (gRandomState->state[0] & MT_LOWER_MASK)) >> 1) ^
                 ((gRandomState->state[0] & 1) ? MT_MATRIX_A : 0));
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
    {
        gRandomState->state[i] =
            0x6C078965 * (gRandomState->state[i - 1] ^ (gRandomState->state[i - 1] >> 30)) + i;
    }

    gRandomState->left = 1;
}
