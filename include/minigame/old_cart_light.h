#ifndef GUARD_MINIGAME_OLD_CART_LIGHT_H
#define GUARD_MINIGAME_OLD_CART_LIGHT_H

#include "global.h"

struct OldCartLight;
struct Vec2;

struct OldCartLight *old_cart_light_init(struct OldCartLight *light);
void old_cart_light_move_by_keys(struct OldCartLight *light);
void old_cart_light_update(struct OldCartLight *light, u8 enable);
void old_cart_light_follow_mario(struct OldCartLight *light, struct Vec2 *target);
void old_cart_light_build_rows(struct OldCartLight *light, struct Vec2 *pos);
void old_cart_light_set_radius(struct OldCartLight *light, s32 radius);

void old_cart_light_grow_to(struct OldCartLight *light, s32 scale);
void old_cart_light_build_rows_at_origin(struct OldCartLight *light);
void old_cart_light_turn_off(struct OldCartLight *light);
void old_cart_light_turn_on(struct OldCartLight *light);

void old_cart_light_start_wobble(struct OldCartLight *light, s32 step);
s32 old_cart_light_hits(struct OldCartLight *light, struct Vec2 *target, struct Vec2 *origin);
void old_cart_light_set(struct OldCartLight *light, struct Vec2 *target, struct Vec2 *anchor, s32 zoom);
void old_cart_light_nop(void);
void old_cart_light_destroy(struct OldCartLight *light, u32 flags);

#endif /* GUARD_MINIGAME_OLD_CART_LIGHT_H */
