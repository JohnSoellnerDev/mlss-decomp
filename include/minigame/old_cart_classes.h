#ifndef GUARD_MINIGAME_OLD_CART_CLASSES_H
#define GUARD_MINIGAME_OLD_CART_CLASSES_H

#include "global.h"

struct CartObj;
struct CartSpawn;
struct CartStep;
struct OldCartCounter;
struct OldCartEndBanner;
struct OldCartFinalBanner;
struct OldCartGame;
struct OldCartPopBanner;
struct OldCartTitle;
struct Task;
struct TileRing;
struct Vec2;

void old_cart_final_banner_destroy(struct OldCartFinalBanner *banner, u32 freeFlags);
void old_cart_end_banner_show(struct OldCartEndBanner *banner);
void old_cart_end_banner_destroy(struct OldCartEndBanner *banner, u32 flags);
void old_cart_title_show(struct OldCartTitle *banner);
void old_cart_title_destroy(struct OldCartTitle *banner, u32 flags);
void old_cart_pop_banner_show(struct OldCartPopBanner *banner);
void old_cart_pop_banner_destroy(struct OldCartPopBanner *banner, u32 flags);

void old_cart_counter_stop_effect(struct OldCartCounter *counter);
void old_cart_counter_add(struct OldCartCounter *counter, s16 delta);
s16 old_cart_counter_get(struct OldCartCounter *counter);
void old_cart_counter_set(struct OldCartCounter *counter, s16 value);
void old_cart_counter_destroy(struct OldCartCounter *counter, u32 flags);

s32 old_cart_flame_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused, u8 msg);
void old_cart_flame_destroy(struct CartObj *obj, u32 flags);
struct CartObj *old_cart_flame_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);

void old_cart_lamp_place_sprite(void);
s32 old_cart_lamp_update(struct CartObj *obj, u32 unused1, u32 unused2, u32 unused3, u8 msg);
void old_cart_lamp_destroy(struct CartObj *obj, u32 flags);
struct CartObj *old_cart_lamp_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);
void old_cart_battery_destroy(struct CartObj *obj, u32 flags);
struct CartObj *old_cart_battery_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);

void old_cart_cheep_destroy(struct CartObj *obj, u32 flags);
struct CartObj *old_cart_cheep_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind);
s32 old_cart_luigi_sign_update(struct CartObj *obj, struct TileRing *ground, u16 speed, u32 unused, u8 msg);
void old_cart_luigi_sign_destroy(struct CartObj *obj, u32 flags);
struct CartObj *old_cart_luigi_sign_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);
void old_cart_mario_sign_place_sprite(struct CartObj *obj, struct Vec2 *scroll);
void old_cart_mario_sign_destroy(struct CartObj *obj, u32 flags);
s32 old_cart_diamond_goal_update(struct CartObj *obj);
void old_cart_diamond_goal_destroy(struct CartObj *obj, u32 flags);
struct CartObj *old_cart_diamond_goal_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);

u32 old_cart_pole_update(struct CartObj *obj, u32 unused1, u32 unused2, s32 *scrollX);
void old_cart_pole_create_sprite(struct CartObj *obj);
void old_cart_pole_destroy(struct CartObj *obj, u32 flags);
struct CartObj *old_cart_pole_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind);

s32 old_cart_empty_obj_update(void);
void old_cart_empty_obj_destroy(struct CartObj *obj, u32 flags);
struct CartObj *old_cart_empty_obj_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);
void old_cart_boo_destroy(struct CartObj *obj, u32 flags);
void old_cart_late_diamond_place_sprite(struct CartObj *obj, struct Vec2 *scroll);
void old_cart_late_diamond_destroy(struct CartObj *obj, u32 flags);
struct CartObj *old_cart_late_diamond_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);

void old_cart_diamond_place_sprite(struct CartObj *obj, struct Vec2 *scroll);
void old_cart_diamond_destroy(struct CartObj *obj, u32 flags);
struct CartObj *old_cart_diamond_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind);
void old_cart_homing_bat_destroy(struct CartObj *obj, u32 flags);
struct CartObj *old_cart_homing_bat_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);

void old_cart_ground_bat_knock_away(struct CartObj *obj, s32 gravity);
void old_cart_ground_bat_walk_to_mario(struct CartObj *obj);
void old_cart_ground_bat_destroy(struct CartObj *obj, u32 flags);
struct CartObj *old_cart_ground_bat_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind);

void old_cart_luigi_dropper_place_sprite(struct CartObj *obj, struct Vec2 *scroll);
void old_cart_dropper_create_sprite(struct CartObj *obj);
void old_cart_luigi_dropper_destroy(struct CartObj *obj, u32 flags);
void old_cart_mario_dropper_place_sprite(struct CartObj *obj, struct Vec2 *scroll);
void old_cart_mario_dropper_destroy(struct CartObj *obj, u32 flags);

void old_cart_hero_reset(struct CartObj *obj);
void old_cart_hero_start_run(struct CartObj *obj);
void old_cart_hero_put_on_ground(struct CartObj *obj, struct TileRing *ground);
void old_cart_hero_keep_above_ground(struct CartObj *obj, struct TileRing *ground);
void old_cart_hero_move_by_speed(struct CartObj *obj, struct TileRing *unused, s32 extraY);
void old_cart_hero_clamp_y(struct CartObj *obj, s32 limit);
void old_cart_hero_destroy(struct CartObj *obj, u32 flags);
struct CartObj *old_cart_hero_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 flags);

void old_cart_game_next_level(struct OldCartGame *game);
void old_cart_game_set_step(struct OldCartGame *game, struct CartStep *step);
struct CartObj *old_cart_game_find_obj(struct OldCartGame *game, s32 kind);
struct CartObj *old_cart_game_spawn(struct OldCartGame *game, const struct CartSpawn *spawn);
s32 old_cart_game_find_free_slot(struct OldCartGame *game);
void old_cart_game_update(struct OldCartGame *game);
struct Task *old_cart_draw_task_init(struct Task *task, u8 prio, const u8 *tag);

void old_cart_end_step_nop(void);
void old_cart_end_step_destroy(struct CartStep *step, u32 flags);
struct CartStep *old_cart_end_step_init(struct CartStep *step);
void old_cart_next_step_nop(void);
void old_cart_next_step_destroy(struct CartStep *step, u32 flags);
void old_cart_play_step_nop(void);
void old_cart_play_step_destroy(struct CartStep *step, u32 flags);
struct CartStep *old_cart_play_step_init(struct CartStep *step);
void old_cart_ready_step_nop(void);
void old_cart_ready_step_destroy(struct CartStep *step, u32 flags);
void old_cart_setup_step_nop(void);
void old_cart_setup_step_destroy(struct CartStep *step, u32 flags);
struct CartStep *old_cart_setup_step_init(struct CartStep *step);

#endif /* GUARD_MINIGAME_OLD_CART_CLASSES_H */
