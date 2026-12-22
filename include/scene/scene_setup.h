#ifndef GUARD_SCENE_SCENE_SETUP_H
#define GUARD_SCENE_SCENE_SETUP_H

#include "global.h"

struct CartGame;
struct CartLight;
struct Task;
struct TileRing;
struct CartObj;
struct CartSpawn;
#include "struct/vec.h"

/* Scene start and teardown, the iris and camera updates, scene object creation, and the hero and
 * dropping-object message handlers. */

void minigame_start(s32 scene);
void save_set_minigame_byte(s32 index, u8 value);
u8 game_var_read(s32 index);
void game_var_write(s32 index, u8 value);
void minigame_free_sprites(void);
struct CartLight *cart_light_init(struct CartLight *iris);
void cart_light_update(struct CartLight *iris, u32 mode);
void cart_light_follow_mario(struct CartLight *iris, struct Vec2 *hero);
void cart_light_build_rows(struct CartLight *iris, struct Vec2 *hero);
void cart_light_allow_change(struct CartLight *iris, s32 on);
void cart_light_set_radius(struct CartLight *iris, s32 radius);
s32 cart_light_get_scale(struct CartLight *iris);
void cart_light_grow_to(struct CartLight *iris, s32 value);
void cart_light_build_rows_at_origin(struct CartLight *iris);
void cart_light_turn_off(struct CartLight *iris);
void cart_light_turn_on(struct CartLight *iris);
void cart_light_start_wobble(struct CartLight *iris, s32 vy);
u32 cart_light_hits(struct CartLight *iris, struct Vec2 *point, struct Vec2 *hero);
void cart_light_set(struct CartLight *iris, struct Vec2 *centre, struct Vec2 *hero, s32 radius);
struct Vec2 *cart_light_get_offset(struct CartLight *iris);
void cart_light_move_by_keys(struct CartLight *iris);
void cart_light_destroy(struct CartLight *iris, u32 freeFlags);
void cart_save_results(void);
void cart_irq_hblank_bars(void);
u32 cart_obj_overlap(struct CartObj *a, struct CartObj *b);
void *cart_game_init(void *obj, u32 kind, const u8 *tag);
void cart_game_destroy(struct CartGame *state, u32 task);
void cart_game_load_level(struct CartGame *scene);
void cart_game_free_level(struct CartGame *state);
s32 cart_game_update_objects(struct CartGame *game);
void cart_game_move_light(struct CartGame *game);
void cart_game_center_camera(struct CartGame *game);
struct CartObj *cart_obj_create(void *unused, const struct CartSpawn *spawn);
void cart_game_set_stopped(struct CartGame *game, u32 active);
void cart_draw_task_update(struct Task *task);
u32 cart_hero_update(struct CartObj *hero, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg);
u32 cart_hero_move(struct CartObj *hero, struct TileRing *ground, s16 gravity, struct Vec2 *scroll);
u32 cart_mario_dropper_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                              u8 msg);
u32 cart_luigi_dropper_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                              u8 msg);

#endif /* GUARD_SCENE_SCENE_SETUP_H */
