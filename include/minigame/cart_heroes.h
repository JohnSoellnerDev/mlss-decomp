#ifndef GUARD_MINIGAME_CART_HEROES_H
#define GUARD_MINIGAME_CART_HEROES_H

#include "global.h"

struct CartObj;
struct TileRing;
struct Vec2;

#define SOUND_CART_LANDING 0x38
#define SOUND_CART_JUMP 0x69

/* CartObj.state of a dropper */
enum DropperState
{
    DROP_STATE_IDLE,    /* not near the screen */
    DROP_STATE_ARMED,   /* waits for its brother */
    DROP_STATE_SHAKING,
    DROP_STATE_LANDED,  /* its dust shows */
    DROP_STATE_DONE,
};

u32 cart_hero_update(struct CartObj *hero, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg);
u32 cart_hero_move(struct CartObj *hero, struct TileRing *ground, s16 gravity, struct Vec2 *scroll);
u32 cart_mario_dropper_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                              u8 msg);
u32 cart_luigi_dropper_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                              u8 msg);

#endif /* GUARD_MINIGAME_CART_HEROES_H */
