#ifndef GUARD_BATTLE_ENEMIES_CACKLETTA_H
#define GUARD_BATTLE_ENEMIES_CACKLETTA_H

#include "global.h"

struct Actor;

#define SE_THUNDER_HOLE 0x15D

/* From the front: thunder and bats */
enum CacklettaAction
{
    CACKLETTA_STANDS = 0,
    CACKLETTA_WINDS_UP_MARIO = 2,  /* laughs */
    CACKLETTA_POINTS_AT_MARIO = 3, /* one arm stretched out */
    CACKLETTA_LOWERS_ARM_MARIO = 4,

    CACKLETTA_WINDS_UP_LUIGI = 5,
    CACKLETTA_POINTS_AT_LUIGI = 6, /* the other arm */
    CACKLETTA_LOWERS_ARM_LUIGI = 7,

    CACKLETTA_WINDS_UP_BOTH = 8,
    CACKLETTA_POINTS_AT_BOTH = 9,
    CACKLETTA_LOWERS_ARMS_BOTH = 10,
    CACKLETTA_WRAPS_UP = 11,
    CACKLETTA_DISSOLVES = 12 /* into bats */
};

/* The bats are FX_SPRITE_BAT. */
enum CacklettaSprite
{
    SPRITE_CACKLETTA_SIDE = 0x40BE,
    SPRITE_CACKLETTA_FRONT = 0x40BF,
    SPRITE_HOLE = 0x40C0,
    SPRITE_HOLE_BACK = 0x40C1, /* the half behind the hero who has fallen in */
    SPRITE_THUNDER = 0x40C2
};

enum CacklettaEffect
{
    EFFECT_HOLES_THROWN = 0x11B8,  /* the screen changes its colour, the map shakes */
    EFFECT_THUNDER_POINT = 0x11E6, /* it gets dark */
    EFFECT_THUNDER_FLASH = 0x11F0,
    EFFECT_THUNDER_STRIKES = 0x1202, /* sparks on the ground */
    EFFECT_BATS_SWIRL_UP = 0x1B78,
    EFFECT_HOLES = 0x2C7D /* blue lightning now and then, the map shakes */
};

enum CacklettaThunderAction
{
    THUNDER_COMES_DOWN = 1,
    THUNDER_STRIKES = 2,
    THUNDER_FADES = 3
};

u32 cackletta_holes(struct Actor *obj);

u32 cackletta_thunder(struct Actor *obj);

void cackletta_thunder_both_lower(struct Actor *obj);
void cackletta_thunder_both_strike(struct Actor *obj);
void thunder_both_strike(struct Actor *obj);
u32 cackletta_thunder_both(struct Actor *obj);

u32 cackletta_bats(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_CACKLETTA_H */
