#ifndef GUARD_SCENE_TRANSITION_SCENE_H
#define GUARD_SCENE_TRANSITION_SCENE_H

#include "global.h"
#include "struct/cart_obj.h"
#include "struct/sprite.h"
#include "struct/vec.h"

struct OldCartTitle;
struct OldCartLight;
struct Task;
struct OldCartPopBanner;
struct OldCartFinalBanner;
struct CartSpawn;
struct CartStep;
struct OldCartEndBanner;
struct OldCartCounter;
struct Sprite;
struct TileRing;
struct OldCartEndStep;
struct CartNextStep;
struct CartReadyStep;
struct CartObj;
struct OldCartGame;

/* The unused older version of the mine cart game (old_cart_*), and the base class of the objects of both
 * versions (cart_obj_*). */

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
void old_cart_irq_vblank(void);
void old_cart_irq_hblank(void);
void old_cart_irq_hblank_bars(void);
u32 old_cart_obj_overlap(struct CartObj *a, struct CartObj *b);
struct OldCartGame *old_cart_game_init(struct OldCartGame *game, u8 kind, const u8 *tag);
void old_cart_game_destroy(struct OldCartGame *game, u32 flags);
void old_cart_game_load_level(struct OldCartGame *game);
void old_cart_game_free_level(struct OldCartGame *game);
s32 old_cart_game_update_objects(struct OldCartGame *game);
void old_cart_game_center_camera(struct OldCartGame *game);
struct CartObj *old_cart_obj_create(struct OldCartGame *game, const struct CartSpawn *spawn);
void old_cart_draw_task_update(struct Task *task);
u32 old_cart_hero_update(struct CartObj *hero, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                         u8 msg);
u32 old_cart_hero_move(struct CartObj *hero, struct TileRing *ground, s16 gravity, struct Vec2 *scroll);
struct CartObj *old_cart_mario_dropper_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind);
u32 old_cart_mario_dropper_update(struct CartObj *obj, struct TileRing *ground, u16 gravity,
                                  struct Vec2 *scroll, u8 msg);
struct CartObj *old_cart_luigi_dropper_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 kind);
u32 old_cart_luigi_dropper_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused,
                                  u8 msg);
u32 old_cart_ground_bat_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                               u8 msg);
u32 old_cart_homing_bat_update(struct CartObj *obj, u32 unused, u16 gravity, s32 *scrollX, u8 msg);
u32 old_cart_diamond_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused3, u8 msg);
u32 old_cart_late_diamond_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, u32 unused3,
                                 u8 msg);
struct CartObj *old_cart_boo_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);
u32 old_cart_boo_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                        u8 msg);
struct CartObj *old_cart_mario_sign_init(struct CartObj *obj, const struct CartSpawn *spawn, u16 param);
u32 old_cart_mario_sign_update(struct CartObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                               u8 msg);
u32 old_cart_cheep_update(struct CartObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg);
u32 old_cart_battery_update(struct CartObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg);
struct OldCartCounter *old_cart_counter_init(struct OldCartCounter *counter);
void old_cart_counter_update(struct OldCartCounter *counter);
struct OldCartPopBanner *old_cart_pop_banner_init(struct OldCartPopBanner *banner);
s32 old_cart_pop_banner_update(struct OldCartPopBanner *banner);
struct OldCartTitle *old_cart_title_init(struct OldCartTitle *banner);
s32 old_cart_title_update(struct OldCartTitle *banner);
struct OldCartEndBanner *old_cart_end_banner_init(struct OldCartEndBanner *banner);
s32 old_cart_end_banner_update(struct OldCartEndBanner *banner);
struct OldCartFinalBanner *old_cart_final_banner_init(struct OldCartFinalBanner *banner);
s32 old_cart_final_banner_update(struct OldCartFinalBanner *banner);
s32 old_cart_setup_step_run(struct CartStep *prevStep, struct OldCartGame *game);
s32 old_cart_ready_step_run(struct CartReadyStep *step, struct OldCartGame *game);
s32 old_cart_play_step_run(struct CartStep *step, struct OldCartGame *game);
struct CartStep *old_cart_next_step_init(struct CartNextStep *step, struct OldCartGame *game);
s32 old_cart_next_step_run(struct CartNextStep *step, struct OldCartGame *game);
s32 old_cart_end_step_run(struct OldCartEndStep *step, struct OldCartGame *game);
struct CartStep *old_cart_ready_step_init(struct CartReadyStep *step);
void old_cart_step_init(struct CartStep *step);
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
struct Task *old_cart_draw_task_init(struct Task *task, u8 kind, const u8 *tag);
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
struct CartObj *cart_obj_init(struct CartObj *obj, const struct CartSpawn *spawn);
void cart_obj_create_sprite(struct CartObj *obj, u32 unused);
struct Sprite *cart_obj_get_sprite(struct CartObj *obj);
void cart_obj_hide_sprite(struct CartObj *obj);
void cart_obj_show_sprite(struct CartObj *obj);
void cart_obj_nop(void);
void cart_obj_init_class(struct CartObj *obj);
void cart_obj_set_anim(struct CartObj *obj, s16 kind);
void cart_obj_place_sprite(struct CartObj *obj, struct Vec2 *cam);
void cart_obj_update_speed(struct CartObj *obj);
void cart_obj_move_by_speed(struct CartObj *obj, s32 extraY);
void cart_obj_free_sprite(struct CartObj *obj);
void cart_obj_destroy(struct CartObj *obj, u32 flags);
void cart_obj_clear_flag_2(struct CartObj *obj);
void cart_obj_set_flag_2(struct CartObj *obj);
u8 cart_obj_test_flag_2(struct CartObj *obj);
void cart_obj_clear_near(struct CartObj *obj);
void cart_obj_set_near(struct CartObj *obj);
u32 cart_obj_is_near(struct CartObj *obj);

/* The swing of a walker or a flyer that hangs, and how far it is off its path as it flies */
#define MOVER_SWING(obj)                                                                             \
    {                                                                                                \
        (obj)->u.mover.phase += 4;                                                                   \
        cart_obj_get_sprite(obj)->rotation = (gCosineTable[(obj)->u.mover.phase & 0xFF] / 512) << 8; \
    }
#define MOVER_BOB(obj) ((gCosineTable[(obj)->u.mover.phase & 0xFF] / 64) >> 1)

/* Draws the second sprite of an object at the same priorities as its first one. */
static inline void overlay_copy_priorities(struct CartObj *obj)
{
    struct Sprite *sprite;

    sprite = cart_obj_get_sprite(obj);
    obj->u.overlay.sprite->priority.bits.prio0 = sprite->priority.bits.prio0;
    sprite = cart_obj_get_sprite(obj);
    obj->u.overlay.sprite->priority.bits.prio1 = (sprite->priority.byte & 0xC) >> 2;
    sprite = cart_obj_get_sprite(obj);
    obj->u.overlay.sprite->priority.bits.prio2 = (sprite->priority.byte & 0x30) >> 4;
    sprite = cart_obj_get_sprite(obj);
    obj->u.overlay.sprite->priority.bits.prio3 = sprite->priority.byte >> 6;
}

#endif /* GUARD_SCENE_TRANSITION_SCENE_H */
