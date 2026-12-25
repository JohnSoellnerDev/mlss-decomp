#ifndef GUARD_BATTLE_BATTLE_MAP_H
#define GUARD_BATTLE_BATTLE_MAP_H

#include "global.h"

struct Actor;
struct BattleMap;
struct Sprite;

/* The depth of a sprite at the back edge of the field. Whoever stands further down has a lower one, and so is
 * drawn in front. */
#define SPRITE_DEPTH_BASE 496

void battle_map_scroll(struct BattleMap *obj);

void battle_map_place_actor_sprite(struct BattleMap *camera, struct Actor *obj);
void battle_map_screen_to_map(struct BattleMap *camera, s32 *x, s32 *y);
void battle_map_point_to_screen(struct BattleMap *camera, s32 *x, s32 *y, s32 *z, u32 e);
void battle_map_world_to_screen(struct BattleMap *camera, s32 *x, s32 *y, s32 *z, u32 hide);
void battle_map_place_sprite_flat(struct BattleMap *camera, struct Sprite *sprite, s32 x, s32 y, s32 z);
void battle_map_place_sprite(struct BattleMap *camera, struct Sprite *sprite, u32 x, u32 y, u32 z,
                             u32 unused);

void battle_map_move_camera(struct BattleMap *obj, s32 dx, s32 dy);
void battle_map_set_camera(struct BattleMap *obj, s32 x, s32 y);
s16 battle_map_camera_y(struct BattleMap *obj);
s16 battle_map_camera_x(struct BattleMap *obj);

void battle_map_destroy(struct BattleMap *obj, u32 flags);
struct BattleMap *battle_map_init(struct BattleMap *obj, u8 prio, const u8 *tag, u8 cfg, s16 x, s16 y,
                                  u32 ptr);
struct BattleMap *battle_map_init_at_origin(struct BattleMap *obj, u8 prio, const u8 *tag, u8 cfg, u32 ptr);

#endif /* GUARD_BATTLE_BATTLE_MAP_H */
