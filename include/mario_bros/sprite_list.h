#ifndef GUARD_MARIO_BROS_SPRITE_LIST_H
#define GUARD_MARIO_BROS_SPRITE_LIST_H

#include "global.h"

struct MbActor;
struct MbSprite;

s32 mb_screen_x(s32 x);
void mb_sprite_add(struct MbSprite *sprite);
void mb_actor_draw(struct MbActor *actor);
void mb_actor_draw_wide(struct MbActor *actor);
void mb_sprite_add_tall(s32 x, s32 y, u8 hFlip, u8 vFlip, u8 palette, u16 tile, u8 priority);
void mb_actor_draw_tall(struct MbActor *actor);
void mb_sprite_add_affine(struct MbSprite *sprite, u8 affineMode, u8 matrix);

#endif /* GUARD_MARIO_BROS_SPRITE_LIST_H */
