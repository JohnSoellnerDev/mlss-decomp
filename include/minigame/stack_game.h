#ifndef GUARD_MINIGAME_STACK_GAME_H
#define GUARD_MINIGAME_STACK_GAME_H

#include "global.h"

struct ChaseLine;
struct ChaseObj;
struct ChildObj;
struct DigitPair;
struct DigitPanel;
struct EffectObj;
struct GroupObj;
struct StageObj;

/* Stack minigame: stacking parts, spread and chase states, and the stage object with its counter. */

void obj_update_anim_pair(struct DigitPair *obj, u8 snap, u8 tick);
struct DigitPanel *obj_create_group(struct DigitPanel *obj, void *list, u32 arg);
void obj_place_children(struct DigitPanel *obj, u8 flag);
struct ChildObj *obj_create_pair_children(struct ChildObj *obj, void *partList);
void obj_step_child_speeds(struct ChildObj *obj);
void obj_aim_children(struct ChildObj *obj);
struct ChildObj *obj_create_stack(struct ChildObj *obj, void *list, s32 x, s32 y, s32 yStep);
void obj_move_child_step(struct ChildObj *stack);
void obj_sync_children_pos(struct ChildObj *stack);
s32 obj_chase_step(struct ChaseObj *ball, void *list, struct ChaseLine *line, void *left, void *right);
struct StageObj *obj_scene_init(struct StageObj *obj, u8 prio, u8 *data);
void obj_step_stages(struct StageObj *game);
void obj_step_children(struct ChildObj *obj);
void obj_step_stage2(struct StageObj *obj);
void obj_spawn_phase(struct StageObj *obj);
void obj_step_stage4(struct StageObj *obj);
void obj_tween_state(struct EffectObj *obj);
void obj_frame_callback(void);
void obj_destroy_parts(struct EffectObj *obj, u32 flags);
void obj_destroy_ec08(struct GroupObj *obj, u32 flags);
struct EffectObj *init_vt_08cdec08(struct EffectObj *puff, u32 kind);
u32 obj_flag78_test(struct EffectObj *obj);
u32 obj_flag78_is_zero(struct EffectObj *obj);
void obj_destroy_ec18(struct GroupObj *obj, u32 flags);
void obj_clear_flag88_slot97(struct EffectObj *obj);
void obj_set_flag88_slot97(struct EffectObj *obj);
void obj_destroy_ec28(struct GroupObj *obj, u32 flags);
void obj_pos_copy_18_1c(struct EffectObj *obj);
void obj_step_bounce(struct EffectObj *obj);
void obj_step70_add20_sub20(struct EffectObj *obj);
void obj_step70_sub20(struct EffectObj *obj);
void obj_destroy_ec38(struct GroupObj *obj, u32 flags);
struct EffectObj *init_vt_08cdec38(struct EffectObj *part, u32 frame, u32 x);
void obj_clear_class_flag50(struct EffectObj *obj);
void obj_timer_clamp_18(struct EffectObj *obj, s32 delta);
void obj_free_flag_e924(void *obj, u32 flags);
u32 obj_both_children_done(struct EffectObj *obj);
void obj_set_wait_60(struct EffectObj *obj);
void obj_free_flag_e976(void *p, u32 flags);
struct EffectObj *obj_init_pair_e990(struct EffectObj *countdown, void *list);
void obj_remove_ebf0(struct EffectObj *obj, u32 flags);
struct EffectObj *init_vt_08cdebf0(struct EffectObj *obj, u8 kind, u8 *data);

#endif /* GUARD_MINIGAME_STACK_GAME_H */
