/* The game's random number generator, a Mersenne Twister (MT19937). */

#include "global.h"
#include "math/mt19937.h"

#define MT_N 624
#define MT_M 397
#define MT_MATRIX_A 0x9908B0DF
#define MT_UPPER_MASK 0x80000000
#define MT_LOWER_MASK 0x7FFFFFFF
#define MT_MIXBITS(u, v) (((u) & MT_UPPER_MASK) | ((v) & MT_LOWER_MASK))
#define MT_TWIST(u, v) ((MT_MIXBITS(u, v) >> 1) ^ ((v) & 1 ? MT_MATRIX_A : 0))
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
   This is the code its authors published in 2002 (mt19937ar-cok.c); the bodies of the two loops say
       *word = word[MT_M] ^ MT_TWIST(word[0], word[1]);
       *word = word[MT_M - MT_N] ^ MT_TWIST(word[0], word[1]);
   and are spelled out only because the compiler moves the masks out of the loops otherwise (hence the "= 0"). */
u32 mt19937_next(void)
{
    u32 y;
    u32 *word = gRandomState->state;

    if (--gRandomState->left == 0)
    {
        s32 count;
        u32 upperBits;

        gRandomState->left = MT_N;
        gRandomState->next = gRandomState->state;

        /* words 0 .. N-M-1 twist with the word M ahead */
        for (count = MT_N - MT_M + 1; --count; word++)
        {
            u32 upper = 0;
            u32 lower = 0;
            s32 offset = 0;
            u32 bit = 0;
            u32 mixed;

            register u32 nextWord asm("r2");
            u32 partner;
            register u32 result asm("r2");

            upperBits = word[0];
            upper = MT_UPPER_MASK;
            upperBits &= upper;
            nextWord = word[1];
            lower = MT_LOWER_MASK;
            mixed = (upperBits | (nextWord & lower)) >> 1;
            offset = MT_M * 4;
            partner = *(u32 *)((u8 *)word + offset);
            bit = 1;
            nextWord &= bit;
            if (nextWord)
            {
                result = MT_MATRIX_A;
                result ^= partner;
            }
            else
                result = partner;
            result ^= mixed;
            *word = result;
        }

        /* words N-M .. N-2 wrap around to the start of the state */
        for (count = MT_M; --count; word++)
        {
            u32 upper = 0;
            u32 lower = 0;
            s32 offset = 0;
            u32 bit = 0;
            u32 mixed;

            register u32 nextWord asm("r2");
            u32 partner;
            register u32 result asm("r0");

            upperBits = word[0];
            upper = MT_UPPER_MASK;
            upperBits &= upper;
            nextWord = word[1];
            lower = MT_LOWER_MASK;
            mixed = (upperBits | (nextWord & lower)) >> 1;
            offset = (MT_M - MT_N) * 4;
            partner = *(u32 *)((u8 *)word + offset);
            bit = 1;
            nextWord &= bit;
            if (nextWord)
            {
                result = MT_MATRIX_A;
                result ^= partner;
            }
            else
                result = partner;
            result ^= mixed;
            *word = result;
        }

        /* the last word twists with state[0] */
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
