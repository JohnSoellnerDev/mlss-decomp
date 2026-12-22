#ifndef GUARD_SCENE_TRANSITION_SCENE_H
#define GUARD_SCENE_TRANSITION_SCENE_H

#include "global.h"
#include "struct/trans_obj.h"
#include "struct/sprite.h"
#include "struct/vec.h"

struct SlideBanner;
struct CamObj;
struct Task;
struct PopBanner;
struct FinalBanner;
struct TransSpawn;
struct TransStep;
struct EndBanner;
struct ScoreDisplay;
struct Sprite;
struct TileRing;
struct TransEndStep;
struct TransLevelEndStep;
struct TransIrisStep;
struct TransObj;
struct TransScene;

/* Transition scene: camera and water effects, the transition scene task with its spawned objects, banners
 * and children, plus sprite helpers and near-screen flags. */

void *obj_init_ext_fields(void *obj);
void cam_pan_by_keys(struct CamObj *cam);
void cam_scroll_anim(struct CamObj *cam, u8 enable);
void cam_follow_target(struct CamObj *cam, struct Vec2 *target);
void cam_build_line_table(struct CamObj *cam, struct Vec2 *pos);
void cam_set_factor(struct CamObj *cam, s32 factor);
void cam_start_scroll_to(struct CamObj *cam, s32 radius);
void call_zeroed_arg_block_b(struct CamObj *cam);
void obj_clear_halfword_528_bit0(struct CamObj *cam);
void cam_enable_scroll(struct CamObj *cam);
void cam_start_wobble(struct CamObj *cam, s32 step);
s32 cam_target_within_range(struct CamObj *cam, struct Vec2 *target, struct Vec2 *origin);
void cam_setup_relative(struct CamObj *cam, struct Vec2 *target, struct Vec2 *anchor, s32 zoom);
void stub_nop_0815a8a8(void);
void cam_free(struct CamObj *cam, u32 flags);
void bg_update_wave(void);
void irq_hblank_fx_bg(void);
void irq_hblank_fx_blend(void);
u32 obj_overlap_box(struct TransObj *a, struct TransObj *b);
struct TransScene *transition_scene_init(struct TransScene *game, u8 kind, const u8 *tag);
void transition_exit(struct TransScene *scene, u32 task);
void scene_init_objects(struct TransScene *scene);
void scene_free_objects(struct TransScene *scene);
s32 transition_scene_step(struct TransScene *game);
void camera_follow_chars(struct TransScene *scene);
struct TransObj *obj_spawn_by_kind(struct TransScene *scene, const struct TransSpawn *spawn);
void update_bg_scroll_shadows(struct Task *task);
u32 obj_command(struct TransObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg);
u32 obj_step_by_state(struct TransObj *obj, struct TileRing *ground, s16 gravity, struct Vec2 *scroll);
struct TransObj *set_class_e7e0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 classIdx);
u32 obj_cmd_follow_a(struct TransObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg);
struct TransObj *set_class_e7a0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 classIdx);
u32 obj_cmd_follow_b(struct TransObj *obj, struct TileRing *groundCoord, u16 gravity, u32 unused, u8 msg);
u32 obj_cmd_approach_char(struct TransObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll,
                          u8 msg);
u32 obj_cmd_seek_char(struct TransObj *obj, u32 unused1, u16 gravity, s32 *view, u8 msg);
u32 obj_cmd_motion(struct TransObj *obj, struct TileRing *ctx, u16 gravity, u32 unused3, u8 msg);
u32 obj_cmd_move_spawn(struct TransObj *obj, struct TileRing *ctx, u16 gravity, u32 unused3, u8 msg);
struct TransObj *obj_init_e8a0(struct TransObj *obj, const struct TransSpawn *spawn, u16 param);
u32 obj_cmd_home(struct TransObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg);
struct TransObj *obj_init_e620(struct TransObj *obj, const struct TransSpawn *spawn, u16 param);
u32 obj_cmd_follow(struct TransObj *obj, struct TileRing *ground, u16 gravity, struct Vec2 *scroll, u8 msg);
u32 obj_cmd_fly(struct TransObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg);
u32 obj_cmd_drop(struct TransObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg);
struct ScoreDisplay *sprite_group4_init(struct ScoreDisplay *g);
void obj_update_sprites_e130(struct ScoreDisplay *obj);
struct PopBanner *sprite_group5_init(struct PopBanner *group);
s32 sprite_group5_update(struct PopBanner *group);
struct SlideBanner *obj_create_group_e4a0(struct SlideBanner *banner);
s32 obj_anim_e620(struct SlideBanner *banner);
struct EndBanner *obj_create_group_e714(struct EndBanner *group);
s32 obj_timer_e7c8(struct EndBanner *group);
struct FinalBanner *obj_create_group_e890(struct FinalBanner *group);
s32 obj_timer_ea04(struct FinalBanner *group);
s32 transition_setup(struct TransStep *prevStep, struct TransScene *scene);
s32 transition_children_transition_step_b(struct TransIrisStep *step, struct TransScene *scene);
s32 transition_spawn_child(struct TransStep *step, struct TransScene *scene);
struct TransStep *transition_children_obj_init_scan_pool(struct TransLevelEndStep *step,
                                                         struct TransScene *scene);
s32 transition_children_transition_step_d(struct TransLevelEndStep *step, struct TransScene *scene);
s32 transition_step_e(struct TransEndStep *step, struct TransScene *scene);
struct TransStep *obj_init_e4a0(struct TransIrisStep *step);
void obj_reset_e920(struct TransStep *step);
void obj_free_slots_flag(struct FinalBanner *obj, u32 freeFlags);
void obj_free_ptr_fields_d(struct EndBanner *obj);
void obj_release_children_9(struct EndBanner *obj, u32 flags);
void obj_free_ptr_fields_a(struct SlideBanner *obj);
void obj_release_children_5(struct SlideBanner *obj, u32 flags);
void obj_free_ptr_fields_b(struct PopBanner *obj);
void obj_free_ptr_fields_c(struct PopBanner *obj, u32 flags);
void obj_set_child_flag20(struct ScoreDisplay *score);
void obj_step_pos18(struct ScoreDisplay *score, s16 delta);
s16 obj_get_pos18(struct ScoreDisplay *score);
void obj_store_nonneg_u16_18(struct ScoreDisplay *score, s16 value);
void obj_release_children_4(struct ScoreDisplay *score, u32 flags);
s32 obj_move_dispatch(struct TransObj *obj, struct TileRing *ctx, u16 speed, u32 unused, u8 msg);
void set_class_e4e0(struct TransObj *obj, u32 flags);
struct TransObj *set_class_e4e0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
void stub_nop_0815fbf4(void);
s32 transition_children_obj_dispatch_by_mode(struct TransObj *obj, u32 unused1, u32 unused2, u32 unused3,
                                             u8 msg);
void set_class_e560(struct TransObj *obj, u32 flags);
struct TransObj *set_class_e560_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
void set_class_e520(struct TransObj *obj, u32 flags);
struct TransObj *set_class_e520_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 speed);
void set_class_e5a0(struct TransObj *obj, u32 flags);
struct TransObj *set_class_e5a0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
s32 obj_set_state_by_mode(struct TransObj *obj, struct TileRing *ctx, u16 speed, u32 unused, u8 msg);
void set_class_e5e0(struct TransObj *obj, u32 flags);
struct TransObj *set_class_e5e0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
void transition_children_obj_sync_sprite_pos(struct TransObj *obj, struct Vec2 *cam);
void set_class_e620(struct TransObj *obj, u32 flags);
s32 obj_check_chars(struct TransObj *obj);
void set_class_e660(struct TransObj *obj, u32 flags);
struct TransObj *set_class_e660_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
u32 obj_drift_x(struct TransObj *obj, u32 unused1, u32 unused2, s32 *scrollX);
void obj_finish_sprites(struct TransObj *obj);
void set_class_e820(struct TransObj *obj, u32 flags);
struct TransObj *set_class_e820_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
s32 stub_return_zero_0815ffac(void);
void set_class_e860(struct TransObj *obj, u32 record);
struct TransObj *obj_set_class_e860_val(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
void set_class_e8a0(struct TransObj *obj, u32 flags);
void obj_prepare(struct TransObj *obj, struct Vec2 *cam);
void set_class_e6a0(struct TransObj *obj, u32 record);
struct TransObj *set_class_e6a0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
void obj_prepare_2(struct TransObj *obj, struct Vec2 *cam);
void set_class_e6e0(struct TransObj *obj, u32 flags);
struct TransObj *set_class_e6e0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
void set_class_e720(struct TransObj *obj, u32 flags);
struct TransObj *set_class_e720_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
void obj_init_state3(struct TransObj *obj, s32 arg);
void obj_set_dir_to_char_a(struct TransObj *obj);
void set_class_e760(struct TransObj *obj, u32 record);
struct TransObj *set_class_e760_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
void obj_sync_sprites_a(struct TransObj *obj, struct Vec2 *cam);
void obj_finish_sprites_c0(struct TransObj *obj);
void set_class_e7a0(struct TransObj *obj, u32 flags);
void obj_sync_sprites_b(struct TransObj *obj, struct Vec2 *cam);
void set_class_e7e0(struct TransObj *obj, u32 flags);
void clear_child_u16_0c(struct TransObj *obj);
void trans_obj_set_speed_from_level(struct TransObj *obj);
void set_pos_from_view_coord(struct TransObj *obj, struct TileRing *view);
void obj_update_y_limit(struct TransObj *obj, struct TileRing *view);
void obj_apply_092c(struct TransObj *obj, struct TileRing *unused, s32 dy);
void clamp_max_reset_timer(struct TransObj *obj, s32 maxY);
void set_class_e8e0(struct TransObj *obj, u32 flags);
struct TransObj *set_class_e8e0_ex(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind);
void transition_child_init(struct TransScene *scene);
void store_at_1e94(struct TransScene *scene, struct TransStep *step);
struct TransObj *pool_find_kind1_2(struct TransScene *game, s32 kind);
struct TransObj *pool_spawn_by_kind(struct TransScene *game, const struct TransSpawn *spawn);
s32 pool_first_free_slot_3(struct TransScene *game);
void game_dma3_scroll(struct TransScene *scene);
struct Task *init_vt_08cde430(struct Task *task, u8 kind, const u8 *tag);
void stub_nop_08160640(void);
void obj_class_e920_free(struct TransStep *step, u32 flags);
struct TransStep *init_child_e440(struct TransStep *step);
void stub_nop_0816067c(void);
void obj_class_e920_free_2(struct TransStep *step, u32 flags);
void stub_nop_081606a0(void);
void obj_class_e920_free_3(struct TransStep *step, u32 flags);
struct TransStep *init_child_e480(struct TransStep *step);
void stub_nop_081606dc(void);
void obj_class_e920_free_4(struct TransStep *step, u32 flags);
void stub_nop_08160700(void);
void obj_class_e920_free_5(struct TransStep *step, u32 flags);
struct TransStep *init_child_e4c0(struct TransStep *step);
struct TransObj *obj_init_from_record(struct TransObj *obj, const struct TransSpawn *spawn);
void obj_create_sprite(struct TransObj *obj, u32 unused);
struct Sprite *obj_get_sprite(struct TransObj *obj);
void obj_free_sprite_slots(struct TransObj *obj);
void obj_update_sprite(struct TransObj *obj);
void stub_nop_081608a8(void);
void obj_set_class_e940(struct TransObj *obj);
void obj_set_sprite_kind(struct TransObj *obj, s16 kind);
void sprite_set_pos_rel_cam(struct TransObj *obj, struct Vec2 *cam);
void obj_update_speed(struct TransObj *obj);
void obj_move_by_speed(struct TransObj *obj, s32 extraY);
void obj_release_sprite(struct TransObj *obj);
void obj_reset(struct TransObj *obj, u32 flags);
void obj_bit2e_ops(struct TransObj *obj);
void obj_bit2e_set(struct TransObj *obj);
u8 obj_bit2e_test(struct TransObj *obj);
void obj_near_flag_clear(struct TransObj *obj);
void obj_near_flag_set(struct TransObj *obj);
u32 obj_near_flag_test(struct TransObj *obj);

/* The swing of a walker or a flyer that hangs, and how far it is off its path as it flies */
#define MOVER_SWING(obj)                                                                        \
    {                                                                                           \
        (obj)->u.mover.phase += 4;                                                              \
        obj_get_sprite(obj)->rotation = (gCosineTable[(obj)->u.mover.phase & 0xFF] / 512) << 8; \
    }
#define MOVER_BOB(obj) ((gCosineTable[(obj)->u.mover.phase & 0xFF] / 64) >> 1)

/* Draws the second sprite of an object at the same priorities as its first one. */
static inline void overlay_copy_priorities(struct TransObj *obj)
{
    struct Sprite *sprite;

    sprite = obj_get_sprite(obj);
    obj->u.overlay.sprite->priority.bits.prio0 = sprite->priority.bits.prio0;
    sprite = obj_get_sprite(obj);
    obj->u.overlay.sprite->priority.bits.prio1 = (sprite->priority.byte & 0xC) >> 2;
    sprite = obj_get_sprite(obj);
    obj->u.overlay.sprite->priority.bits.prio2 = (sprite->priority.byte & 0x30) >> 4;
    sprite = obj_get_sprite(obj);
    obj->u.overlay.sprite->priority.bits.prio3 = sprite->priority.byte >> 6;
}

#endif /* GUARD_SCENE_TRANSITION_SCENE_H */
