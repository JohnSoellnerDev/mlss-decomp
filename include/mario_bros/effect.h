#ifndef GUARD_MARIO_BROS_EFFECT_H
#define GUARD_MARIO_BROS_EFFECT_H

#include "global.h"

/* MbEffect.kind: index + 1 into gEffectHandlerTable */
enum MbEffectKind
{
    EFFECT_DUST = 1, /* a player brakes */
    EFFECT_SPLASH = 2, /* somebody has fallen into the water */
    EFFECT_POINTS = 3
};

#define NO_EFFECT 0xFFFF /* mb_effect_spawn: all are in use */

/* A cloud of dust, a splash, points that rise (gMb.effects) */
struct MbEffect
{
    /* 00 */ u16 kind; /* enum MbEffectKind; 0: free */
    /* 02 */ u8 phase;
    /* 04 */ u16 tile; /* EFFECT_POINTS: enum MbPoints */
    /* 06 */ u8 unk6;
    /* 07 */ u8 fromRight : 1; /* EFFECT_SPLASH: from which side the next coin comes */
    /* 07 */ u8 noCoin : 1; /* EFFECT_SPLASH: a player has fallen, no coin comes out */
    /* 07 */ u8 unk7_2 : 6;
    /* 08 */ u8 frame;
    /* 09 */ u8 unk9;
    /* 0C */ s32 x; /* 24.8 */
    /* 10 */ s32 y;
    /* 14 */ s32 vx;
    /* 18 */ s32 vy;
    /* 1C */ u16 timer;
    /* 20 */ void *work;
};

typedef void MbEffectFn(struct MbEffect *effect);

extern const struct MbEffect gEffectTemplate;
extern MbEffectFn *const gEffectHandlerTable[7];

#endif /* GUARD_MARIO_BROS_EFFECT_H */
