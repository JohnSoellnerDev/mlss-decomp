#ifndef GUARD_MARIO_BROS_SPRITE_LIST_H
#define GUARD_MARIO_BROS_SPRITE_LIST_H

#include "global.h"

struct MbActor;
struct MbSprite;

s32 mb_screen_x(s32 x);
void mb_slot_sprite_shifted(struct MbActor *actor);
void mb_slot_sprite_plain(struct MbActor *actor);
void mb_actor_draw_tall(struct MbActor *actor);
void mb_oam_entry_write(struct MbSprite *sprite);
void mb_sprite_add_obj(struct MbSprite *sprite, u8 affineMode, u8 matrix);

#endif /* GUARD_MARIO_BROS_SPRITE_LIST_H */
