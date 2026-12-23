#ifndef GUARD_MARIO_BROS_EFFECT_H
#define GUARD_MARIO_BROS_EFFECT_H

#include "global.h"

struct MbPlayer;

/* MbEffect.kind: index + 1 into gEffectHandlerTable */
enum MbEffectKind
{
    EFFECT_DUST = 1, /* a player brakes */
    EFFECT_SPLASH = 2, /* somebody has fallen into the water */
    EFFECT_POINTS = 3,
    EFFECT_BURST = 4, /* stars where two players run into each other or something is kicked */
    EFFECT_CLOSE_MESSAGE = 5, /* battle: "P1 CLOSE!" */
    EFFECT_STAR_SPARKLE = 6, /* around a player with a star */
    EFFECT_POW_DUST = 7 /* a thrown POW block has landed */
};

#define NO_EFFECT 0xFFFF /* mb_effect_spawn: all are in use */

/* MbEffect.work of a burst: its stars, 24.8 and relative to the effect */
#define BURST_STARS 4

struct MbBurstWork
{
    u8 count;
    s32 x[BURST_STARS];
    s32 y[BURST_STARS];
    s32 vx[BURST_STARS];
    s32 vy[BURST_STARS];
};

/* MbEffect.work of a message "CLOSE!" */
struct MbCloseWork
{
    struct MbPlayer *player;
};

/* A cloud of dust, a splash, points that rise (gMb.effects) */
struct MbEffect
{
    /* 00 */ u16 kind; /* enum MbEffectKind; 0: free */
    /* 02 */ u8 phase;
    /* 04 */ u16 tile; /* EFFECT_POINTS: enum MbPoints */
    /* 06 */ u8 priority : 2;
    /* 06 */ u8 unk6_2 : 2;
    /* 06 */ u8 palette : 4;
    /* 07 */ u8 fromRight : 1; /* EFFECT_SPLASH: from which side the next coin comes */
    /* 07 */ u8 noCoin : 1; /* EFFECT_SPLASH: a player has fallen, no coin comes out */
    /* 07 */ u8 unk7_2 : 6;
    /* 08 */ u8 frame; /* counts the frames of a picture */
    /* 09 */ u8 picture;
    /* 0C */ s32 x; /* 24.8 */
    /* 10 */ s32 y;
    /* 14 */ s32 vx;
    /* 18 */ s32 vy;
    /* 1C */ u16 timer;
    /* 20 */ union
    {
        void *any;
        struct MbBurstWork *burst;
        struct MbCloseWork *close;
    } work;
};

typedef void MbEffectFn(struct MbEffect *effect);

extern const struct MbEffect gEffectTemplate;
extern MbEffectFn *const gEffectHandlerTable[7];

#endif /* GUARD_MARIO_BROS_EFFECT_H */
