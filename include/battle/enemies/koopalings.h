#ifndef GUARD_BATTLE_ENEMIES_KOOPALINGS_H
#define GUARD_BATTLE_ENEMIES_KOOPALINGS_H

#include "global.h"
#include "battle/actor.h"
#include "struct/actor_part.h"

struct Actor;

enum KoopalingSprite
{
    SPRITE_IGGY = 0x4018,
    SPRITE_MORTON = 0x4019,
    SPRITE_LEMMY = 0x401A,
    SPRITE_LUDWIG = 0x401B,
    SPRITE_ROY = 0x401C,
    SPRITE_WENDY = 0x401D,
    SPRITE_LARRY = 0x401E,
    SPRITE_WENDY_RING_FRONT = 0x4041, /* the half in front of the bro */
    SPRITE_WENDY_RING_BACK = 0x4042
};

/* The actions all of them have; what comes after these is different for each one */
enum KoopalingAction
{
    KOOPALING_STANDS = 0,
    KOOPALING_WALKS = 2,
    KOOPALING_STANDS_STILL = 3, /* one picture */
    KOOPALING_GATHERS_FIRE = 4,
    KOOPALING_DRAWS_BREATH = 5,
    KOOPALING_SPITS_FIRE = 6,
    KOOPALING_STANDS_AGAIN = 7
};

u32 wendy_rings_start(struct Actor *obj);
u32 larry_tennis_start(struct Actor *obj);
u32 koopaling_whirl_start(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_KOOPALINGS_H */
