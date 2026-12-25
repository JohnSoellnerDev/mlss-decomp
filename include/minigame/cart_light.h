#ifndef GUARD_MINIGAME_CART_LIGHT_H
#define GUARD_MINIGAME_CART_LIGHT_H

#include "global.h"

struct CartLight;
struct Vec2;

struct CartLight *cart_light_init(struct CartLight *light);
void cart_light_update(struct CartLight *light, u32 unused);
void cart_light_follow_mario(struct CartLight *light, struct Vec2 *mario);
void cart_light_build_rows(struct CartLight *light, struct Vec2 *mario);
void cart_light_allow_change(struct CartLight *light, s32 on);
void cart_light_set_radius(struct CartLight *light, s32 radius);

s32 cart_light_get_scale(struct CartLight *light);
void cart_light_grow_to(struct CartLight *light, s32 scale);
void cart_light_build_rows_at_origin(struct CartLight *light);

void cart_light_turn_off(struct CartLight *light);
void cart_light_turn_on(struct CartLight *light);
void cart_light_start_wobble(struct CartLight *light, s32 speedY);

u32 cart_light_hits(struct CartLight *light, struct Vec2 *point, struct Vec2 *mario);
void cart_light_set(struct CartLight *light, struct Vec2 *centre, struct Vec2 *mario, s32 radius);
struct Vec2 *cart_light_get_offset(struct CartLight *light);
void cart_light_move_by_keys(struct CartLight *light);
void cart_light_destroy(struct CartLight *light, u32 flags);

#endif /* GUARD_MINIGAME_CART_LIGHT_H */
