#ifndef GUARD_MINIGAME_CART_CLASSES_H
#define GUARD_MINIGAME_CART_CLASSES_H

#include "global.h"

struct CartClearStep;
struct CartCounter;
struct CartGame;
struct CartObj;
struct CartPlayStep;
struct CartSpawn;
struct CartStep;
struct CartTitle;
struct Task;
struct TileRing;
struct Vec2;

void cart_title_destroy(struct CartTitle *title, u32 flags);
struct CartTitle *cart_title_init(struct CartTitle *title);

void cart_counter_show(struct CartCounter *counter);
void cart_counter_stop_effect(struct CartCounter *counter);
void cart_counter_add(struct CartCounter *counter, s16 value);
s16 cart_counter_get(struct CartCounter *counter);
void cart_counter_set(struct CartCounter *counter, s16 value);
void cart_counter_destroy(struct CartCounter *counter, u32 flags);

s32 cart_guide_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused, u8 msg);
bool cart_guide_stands(struct CartObj *obj);
void cart_guide_jump(struct CartObj *obj);
void cart_guide_destroy(struct CartObj *obj, u32 flags);
struct CartObj *cart_guide_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);

s32 cart_flame_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused, u8 msg);
void cart_flame_destroy(struct CartObj *obj, u32 flags);
struct CartObj *cart_flame_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);
void cart_lamp_place_sprite(void);
s32 cart_lamp_update(struct CartObj *obj, u32 unused1, u32 unused2, u32 unused3, u8 msg);
void cart_lamp_destroy(struct CartObj *obj, u32 flags);
struct CartObj *cart_lamp_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);
void cart_battery_destroy(struct CartObj *obj, u32 flags);
struct CartObj *cart_battery_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);

void cart_cheep_place_sprite(struct CartObj *obj, struct Vec2 *scroll);
void cart_cheep_destroy(struct CartObj *obj, u32 flags);
s32 cart_luigi_sign_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused, u8 msg);
void cart_luigi_sign_destroy(struct CartObj *obj, u32 flags);
struct CartObj *cart_luigi_sign_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);
void cart_mario_sign_place_sprite(struct CartObj *obj, struct Vec2 *scroll);
void cart_mario_sign_destroy(struct CartObj *obj, u32 flags);

s32 cart_diamond_goal_update(struct CartObj *obj);
void cart_diamond_goal_destroy(struct CartObj *obj, u32 flags);
struct CartObj *cart_diamond_goal_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);
s32 cart_pole_update(struct CartObj *obj, u32 unused1, u32 unused2, struct Vec2 *scroll);
void cart_pole_create_sprite(struct CartObj *obj);
void cart_pole_destroy(struct CartObj *obj, u32 flags);
struct CartObj *cart_pole_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);

s32 cart_empty_obj_update(void);
void cart_empty_obj_destroy(struct CartObj *obj, u32 flags);
struct CartObj *cart_empty_obj_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);
void cart_boo_destroy(struct CartObj *obj, u32 flags);
void cart_late_diamond_place_sprite(struct CartObj *obj, struct Vec2 *scroll);
void cart_late_diamond_destroy(struct CartObj *obj, u32 flags);
struct CartObj *cart_late_diamond_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);

void cart_diamond_place_sprite(struct CartObj *obj, struct Vec2 *scroll);
void cart_diamond_destroy(struct CartObj *obj, u32 flags);
struct CartObj *cart_diamond_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);

void cart_homing_bat_stun(struct CartObj *obj);
void cart_homing_bat_destroy(struct CartObj *obj, u32 flags);
struct CartObj *cart_homing_bat_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);
void cart_ground_bat_dive(struct CartObj *obj, s32 speed);
void cart_ground_bat_stun(struct CartObj *obj);
void cart_ground_bat_destroy(struct CartObj *obj, u32 flags);
struct CartObj *cart_ground_bat_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);

void cart_luigi_dropper_set_pos(struct CartObj *obj, struct Vec2 *pos);
void cart_luigi_dropper_place_sprite(struct CartObj *obj, struct Vec2 *scroll);
void cart_dropper_create_sprite(struct CartObj *obj);
void cart_luigi_dropper_destroy(struct CartObj *obj, u32 flags);
struct CartObj *cart_luigi_dropper_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);

void cart_mario_dropper_set_pos(struct CartObj *obj, struct Vec2 *pos);
void cart_mario_dropper_place_sprite(struct CartObj *obj, struct Vec2 *scroll);
void cart_mario_dropper_destroy(struct CartObj *obj, u32 flags);
struct CartObj *cart_mario_dropper_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);

void cart_hero_show_lost(struct CartObj *obj);
void cart_hero_show_won(struct CartObj *obj);
void cart_hero_place_sprite(struct CartObj *obj, struct Vec2 *scroll);
void cart_hero_follow_camera(struct CartObj *obj, u32 enable);
bool cart_hero_in_air(struct CartObj *obj);
void cart_hero_set_pos(struct CartObj *obj, struct Vec2 *pos);
void cart_hero_reset(struct CartObj *obj);
void cart_hero_stop(struct CartObj *obj);
void cart_hero_start_run(struct CartObj *obj);
void cart_hero_put_on_ground(struct CartObj *obj, struct TileRing *ground);
void cart_hero_keep_above_ground(struct CartObj *obj, struct TileRing *ground);
void cart_hero_move_by_speed(struct CartObj *obj, u32 unused, s32 extraY);
void cart_hero_clamp_y(struct CartObj *obj, s32 limit);
void cart_hero_destroy(struct CartObj *obj, u32 flags);
struct CartObj *cart_hero_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 flags);

void cart_game_update_sound(struct CartGame *game);
void cart_game_play_sound(struct CartGame *game, s32 sound);
void cart_game_set_blend(void *unused, s32 mode);
void cart_game_set_step(struct CartGame *game, struct CartStep *step);
struct CartObj *cart_game_find_variant(struct CartGame *game, s32 kind, s32 variant);
struct CartObj *cart_game_find_obj(struct CartGame *game, s32 kind);
struct CartObj *cart_game_spawn(struct CartGame *game, const struct CartSpawn *spawn);
s32 cart_game_find_free_slot(struct CartGame *game);
void cart_game_light_mario(struct CartGame *game);
void cart_game_update(struct CartGame *game);

void cart_irq_hblank(void);
void cart_irq_vblank(void);
struct Task *cart_draw_task_init(struct Task *task, u8 prio, const u8 *tag);

void cart_game_over_step_nop(void);
void cart_clear_step_nop(void);
void cart_clear_step_destroy(struct CartStep *step, u32 flags);
struct CartStep *cart_clear_step_init(struct CartClearStep *step);
void cart_next_step_nop(void);
void cart_next_step_destroy(struct CartStep *step, u32 flags);
void cart_tutorial_step_nop(void);
void cart_tutorial_step_destroy(struct CartStep *step, u32 flags);
void cart_play_step_nop(void);
void cart_play_step_destroy(struct CartStep *step, u32 flags);
struct CartStep *cart_play_step_init(struct CartPlayStep *step);
void cart_ready_step_nop(void);
void cart_ready_step_destroy(struct CartStep *step, u32 flags);
void cart_setup_step_nop(void);
void cart_setup_step_destroy(struct CartStep *step, u32 flags);
struct CartStep *cart_setup_step_init(struct CartStep *step);

#endif /* GUARD_MINIGAME_CART_CLASSES_H */
