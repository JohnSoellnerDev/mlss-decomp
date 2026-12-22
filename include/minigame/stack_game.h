#ifndef GUARD_MINIGAME_STACK_GAME_H
#define GUARD_MINIGAME_STACK_GAME_H

#include "global.h"

struct Ball;
struct Bar;
struct BarEnd;
struct Catcher;
struct Countdown;
struct MiniDrawTask;
struct MiniObj;
struct MiniObjList;
struct ScorePanel;
struct StackGame;

/* Stack minigame: stacking parts, spread and chase states, and the stage object with its counter. */

void obj_update_anim_pair(struct Countdown *obj, u8 snap, u8 tick);
struct ScorePanel *obj_create_group(struct ScorePanel *obj, struct MiniObjList *list, u32 best);
void obj_place_children(struct ScorePanel *obj, u8 flag);
struct Bar *obj_create_pair_children(struct Bar *bar, struct MiniObjList *list);
void obj_step_child_speeds(struct Bar *bar);
void obj_aim_children(struct Bar *bar);
struct Catcher *obj_create_stack(struct Catcher *catcher, struct MiniObjList *list, s32 x, s32 y, s32 yStep);
void obj_move_child_step(struct Catcher *catcher);
void obj_sync_children_pos(struct Catcher *catcher);
s32 obj_chase_step(struct Ball *ball, struct MiniObjList *list, struct Bar *bar, struct Catcher *left,
                   struct Catcher *right);
struct StackGame *obj_scene_init(struct StackGame *game, u8 prio, const u8 *tag);
void obj_step_stages(struct StackGame *game);
void obj_step_children(struct StackGame *game);
void obj_step_stage2(struct StackGame *game);
void obj_spawn_phase(struct StackGame *game);
void obj_step_stage4(struct StackGame *game);
void obj_tween_state(struct StackGame *game);
void obj_frame_callback(void);
void obj_destroy_parts(struct StackGame *game, u32 flags);
void obj_destroy_ec08(struct MiniObj *obj, u32 flags);
struct Ball *init_vt_08cdec08(struct Ball *ball, u32 kind);
u32 obj_flag78_test(struct Catcher *catcher);
u32 obj_flag78_is_zero(struct Catcher *catcher);
void obj_destroy_ec18(struct MiniObj *obj, u32 flags);
void obj_clear_flag88_slot97(struct Bar *bar);
void obj_set_flag88_slot97(struct Bar *bar);
void obj_destroy_ec28(struct MiniObj *obj, u32 flags);
void obj_pos_copy_18_1c(struct BarEnd *end);
void obj_step_bounce(struct BarEnd *end);
void obj_step70_add20_sub20(struct BarEnd *end);
void obj_step70_sub20(struct BarEnd *end);
void obj_destroy_ec38(struct MiniObj *obj, u32 flags);
struct BarEnd *init_vt_08cdec38(struct BarEnd *end, u32 frame, u32 x);
void obj_clear_class_flag50(struct ScorePanel *scores);
void obj_timer_clamp_18(struct ScorePanel *scores, s32 delta);
void obj_free_flag_e924(void *obj, u32 flags);
u32 obj_both_children_done(struct Countdown *countdown);
void obj_set_wait_60(struct Countdown *countdown);
void obj_free_flag_e976(void *p, u32 flags);
struct Countdown *obj_init_pair_e990(struct Countdown *countdown, struct MiniObjList *list);
void obj_remove_ebf0(struct MiniDrawTask *drawTask, u32 flags);
struct MiniDrawTask *init_vt_08cdebf0(struct MiniDrawTask *drawTask, u8 kind, const u8 *tag);

#endif /* GUARD_MINIGAME_STACK_GAME_H */
