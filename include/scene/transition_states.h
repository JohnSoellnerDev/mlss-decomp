#ifndef GUARD_SCENE_TRANSITION_STATES_H
#define GUARD_SCENE_TRANSITION_STATES_H

#include "global.h"

struct DigitCounter;
struct GameState;
struct SlideSprite;
struct Task;
struct TileRing;
struct TransClearStep;
struct TransGameOverStep;
struct TransIrisStep;
struct TransLevelEndStep;
struct TransObj;
struct TransPlayStep;
struct TransSpawn;
struct TransStep;
struct TransTutorialStep;
#include "struct/vec.h"

/* Transition state machines and their transition object classes: setup, per-frame steps, sprites and state
 * changes. */

u32 obj_anim_fall_step(struct SlideSprite *title);
void obj_create_sprite_record(struct SlideSprite *title);
s32 transition_setup_scene(struct TransStep *step, struct GameState *scene);
s32 transition_step_a(struct TransIrisStep *step, struct GameState *game);
s32 transition_states_transition_step_b(struct TransPlayStep *step, struct GameState *game);
s32 obj_step_ddf00(struct TransTutorialStep *step, struct GameState *game);
struct TransStep *transition_states_obj_init_scan_pool(struct TransLevelEndStep *step,
                                                       struct GameState *scene);
u32 transition_state_step(struct TransLevelEndStep *step, struct GameState *scene);
u32 transition_step_c(struct TransClearStep *step, struct GameState *scene);
u32 transition_states_transition_step_d(struct TransGameOverStep *step, struct GameState *scene);
void transition_states_obj_destroy(struct TransGameOverStep *step, u32 flags);
struct TransStep *obj_init_alloc(struct TransGameOverStep *step);
void obj_update_scroll(struct TransTutorialStep *step, u8 *text);
s32 obj_is_ready(struct TransTutorialStep *step);
struct TransStep *obj_init_find_type13(struct TransTutorialStep *step);
struct TransStep *obj_init_basic(struct TransIrisStep *step);
void obj_reset_e400(struct TransStep *step);
void obj_release_child(struct SlideSprite *title, u32 flags);
struct SlideSprite *obj_init_timer(struct SlideSprite *title);
void obj_update_digits(struct DigitCounter *counter);
void obj_clear_field20(struct DigitCounter *counter);
void obj_add_value(struct DigitCounter *counter, s16 value);
s16 obj_get_value(struct DigitCounter *counter);
void obj_set_value(struct DigitCounter *counter, s16 value);
void obj_release_all(struct DigitCounter *counter, u32 flags);
s32 transition_states_obj_move_step(struct TransObj *obj, struct TileRing *view, u16 speed, u32 unused,
                                    u8 msg);
s32 obj_byte24_is_zero(struct TransObj *obj);
void obj_init_timed_state(struct TransObj *obj);
void set_class_df80(struct TransObj *obj, u32 flags);
struct TransObj *set_class_df80_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
s32 transition_states_obj_move_step_b(struct TransObj *obj, struct TileRing *ctx, u16 baseSpeed, u32 unused,
                                      u8 msg);
void set_class_dfc0(struct TransObj *obj, u32 flags);
struct TransObj *set_class_dfc0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
void stub_nop_0815939C(void);
s32 obj_dispatch_mode(struct TransObj *obj, u32 unused1, u32 unused2, u32 unused3, u8 msg);
void set_class_e040(struct TransObj *obj, u32 flags);
struct TransObj *set_class_e040_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
void set_class_e000(struct TransObj *obj, u32 flags);
struct TransObj *set_class_e000_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
void obj_sync_sprite_scroll(struct TransObj *obj, struct Vec2 *cam);
void set_class_e080(struct TransObj *obj, u32 flags);
s32 obj_mode_update(struct TransObj *obj, struct TileRing *ctx, u16 speed, u32 unused, u8 msg);
void set_class_e0c0(struct TransObj *obj, u32 flags);
struct TransObj *set_class_e0c0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
void transition_states_obj_sync_sprite_pos(struct TransObj *obj, struct Vec2 *cam);
void set_class_e100(struct TransObj *obj, u32 flags);
s32 obj_phase_update(struct TransObj *obj);
void set_class_e140(struct TransObj *obj, u32 flags);
struct TransObj *set_class_e140_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
s32 obj_scroll_recycle(struct TransObj *obj, u32 unused1, u32 unused2, struct Vec2 *scroll);
void transition_states_obj_setup_sprites(struct TransObj *obj);
void set_class_e300(struct TransObj *obj, u32 flags);
struct TransObj *set_class_e300_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
s32 stub_return_zero_08159764(void);
void set_class_e340(struct TransObj *obj, u32 flags);
struct TransObj *obj_set_class_e340_val(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
void set_class_e380(struct TransObj *obj, u32 flags);
void obj_prepare_a(struct TransObj *obj, struct Vec2 *cam);
void set_class_e180(struct TransObj *obj, u32 flags);
struct TransObj *set_class_e180_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
void transition_states_obj_prepare_b(struct TransObj *obj, void *cam);
void set_class_e1c0(struct TransObj *obj, u32 flags);
struct TransObj *set_class_e1c0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
void trans_flyer_stun(struct TransObj *obj);
void obj_setup_e200(struct TransObj *obj, u32 flags);
struct TransObj *obj_create_e200(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
void trans_walker_start_fall(struct TransObj *obj, s32 speed);
void trans_walker_stun(struct TransObj *obj);
void obj_setup_e240(struct TransObj *obj, u32 flags);
struct TransObj *obj_create_e240_random(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
void obj_init_from_pair_a(struct TransObj *obj, struct Vec2 *src);
void obj_update_sub_pos_e280(struct TransObj *obj, struct Vec2 *cam);
void obj_create_sprite_c0(struct TransObj *obj);
void obj_reset_e280(struct TransObj *obj, u32 flags);
struct TransObj *obj_create_e280(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
void obj_init_from_pair_b(struct TransObj *obj, struct Vec2 *pair);
void obj_update_sub_pos_e2c0(struct TransObj *obj, struct Vec2 *cam);
void obj_reset_e2c0(struct TransObj *obj, u32 flags);
struct TransObj *obj_create_e2c0(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
void obj_set_mode_flag25_de(struct TransObj *obj);
void obj_set_mode_flag25_bc(struct TransObj *obj);
void obj_update_pos_e3c0(struct TransObj *obj, struct Vec2 *cam);
void obj_set_flag36_bit11(struct TransObj *obj, u32 enable);
s32 obj_pos_less_than_limit(struct TransObj *obj);
void obj_copy_pair(struct TransObj *obj, struct Vec2 *pair);
void obj_clear_state_flags(struct TransObj *obj);
void obj_clear_offset_14(struct TransObj *obj);
void obj_set_char_offset(struct TransObj *obj);
void obj_init_value_9(struct TransObj *obj, struct TileRing *pos);
void obj_update_view_pos(struct TransObj *obj, struct TileRing *pos);
void obj_step_by_speed(struct TransObj *obj, u32 unused, s32 extraY);
void obj_clamp_value_8(struct TransObj *obj, s32 limit);
void obj_teardown_e3c0(struct TransObj *obj, u32 flags);
struct TransObj *obj_create_e3c0(struct TransObj *obj, const struct TransSpawn *spawn, u16 flags);
void game_countdown_1f2a(struct GameState *game);
void game_set_1f28(struct GameState *game, s32 sound);
void set_win_blend_shadow(void *unused, s32 mode);
void store_at_1cac(struct GameState *game, struct TransStep *step);
struct TransObj *pool_find_kind2(struct GameState *game, s32 kind, s32 sub);
struct TransObj *pool_find_by_kind(struct GameState *game, s32 kind);
struct TransObj *pool_spawn_from_record(struct GameState *game, const struct TransSpawn *spawn);
s32 pool_first_free_slot(struct GameState *game);
void transition_place_camera_obj(struct GameState *game);
void transition_end_check(struct GameState *game);
void irq_hblank_line(void);
void irq_copy_tilemaps(void);
struct Task *obj_set_class_de90(struct Task *task, u8 kind, const u8 *tag);
void stub_nop_0815a1b8(void);
void stub_nop_0815a1bc(void);
void obj_free_ddec0(struct TransStep *step, u32 flags);
struct TransStep *obj_set_class_dec0(struct TransClearStep *step);
void stub_nop_0815a1fc(void);
void obj_free_ddee0(struct TransStep *step, u32 flags);
void stub_nop_0815a220(void);
void obj_free_ddf00(struct TransStep *step, u32 flags);
void stub_nop_0815a244(void);
void obj_free_ddf20(struct TransStep *step, u32 flags);
struct TransStep *obj_set_class_df20(struct TransPlayStep *step);
void stub_nop_0815a284(void);
void obj_free_ddf40(struct TransStep *step, u32 flags);
void stub_nop_0815a2a8(void);
void obj_free_ddf60(struct TransStep *step, u32 free_flag);
struct TransStep *obj_init_class_df60(struct TransStep *step);

#endif /* GUARD_SCENE_TRANSITION_STATES_H */
