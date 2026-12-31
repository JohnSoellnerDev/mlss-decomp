#ifndef GUARD_BATTLE_ENEMIES_CHUCKOLATOR_H
#define GUARD_BATTLE_ENEMIES_CHUCKOLATOR_H

#include "global.h"

struct Actor;

/* The Chuckolator has four forms, each with a sprite of its own and other actions: with a sword and a shield,
 * a gun and the shield, the sword and the gun, and at last without arms. */
enum ChuckolatorAction
{
    /* all forms */
    CHUCKOLATOR_STANDS = 0,
    CHUCKOLATOR_IS_HIT = 1,

    /* with the sword */
    CHUCKOLATOR_WALKS = 4, /* also back home after the wave */
    CHUCKOLATOR_RAISES_SWORD = 5,
    CHUCKOLATOR_STRIKES = 6,
    CHUCKOLATOR_CATCHES_WAVE = 8,

    /* the first of the seven actions of a shot, with the shield or with the sword */
    CHUCKOLATOR_SHOOTS_WITH_SHIELD = 3,
    CHUCKOLATOR_SHOOTS_WITH_SWORD = 9,

    /* without arms */
    CHUCKOLATOR_BARE_GETS_READY = 2,
    CHUCKOLATOR_BARE_WALKS = 3,
    CHUCKOLATOR_BARE_RAMS = 4,
    CHUCKOLATOR_BARE_WALKS_HOME = 5
};

enum ChuckolatorSprite
{
    SPRITE_CHUCKOLATOR_WAVE = 0x408A,
    SPRITE_CHUCKOLATOR_SHOT_AT_MARIO = 0x408B,
    SPRITE_CHUCKOLATOR_SHOT_AT_LUIGI = 0x408C
};

enum ChuckolatorEffect
{
    /* drops that splash */
    EFFECT_CHUCKOLATOR_STRIKES = 0xD7A,
    EFFECT_CHUCKOLATOR_WAVE_BREAKS = 0xD82,
    EFFECT_CHUCKOLATOR_FIRES_AT_MARIO = 0xD92,
    EFFECT_CHUCKOLATOR_FIRES_AT_LUIGI = 0xD9A,

    /* dust */
    EFFECT_CHUCKOLATOR_STEP = 0xDB2,
    EFFECT_CHUCKOLATOR_STEP_BACK = 0xDBB
};

void chuckolator_wave_walk(struct Actor *obj);
void chuckolator_wave_release(struct Actor *obj);
void chuckolator_wave_walk_home(struct Actor *obj);

s32 chuckolator_wave_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
s32 chuckolator_wave_touch(struct Actor *obj, struct Actor *partner, s32 face);

void chuckolator_wave_roll(struct Actor *obj);
void chuckolator_wave_walk_on(struct Actor *obj);
u32 chuckolator_charge(struct Actor *obj);
u32 chuckolator_shoot(struct Actor *obj);
u32 chuckolator_wave(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_CHUCKOLATOR_H */
