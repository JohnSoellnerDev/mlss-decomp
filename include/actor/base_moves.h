#ifndef GUARD_ACTOR_BASE_MOVES_H
#define GUARD_ACTOR_BASE_MOVES_H

#include "global.h"

struct ActorObj;
struct PartnerObj;

/* Base-move actors: approach and move-to-owner flights, drop to base, hover and linked waits, with their sprite actions. */

void obj_pose_active_aim_at_owner_part(struct ActorObj *obj);
void obj_begin_approach(struct ActorObj *obj);
void obj_begin_idle_at_base(struct ActorObj *obj);
void obj_begin_move_to_owner(struct ActorObj *obj);
void obj_begin_drop_to_base(struct ActorObj *obj);
void obj_begin_move_to_params(struct ActorObj *obj);
u32 obj_unlink_reset(struct ActorObj *obj, struct PartnerObj *partner, u32 mode);
void obj_wait_action7(struct ActorObj *obj);
void obj_count_timer_then_move(struct ActorObj *obj);
void obj_begin_hover_at_base(struct ActorObj *obj);
s32 obj_store_base_as_params(struct ActorObj *obj);
void obj_action0_to_idle(struct ActorObj *obj);
void obj_action3_begin(struct ActorObj *obj);
void base_moves_obj_wait_ready_action2(struct ActorObj *obj);
void obj_action3_wait_pose(struct ActorObj *obj);
void obj_tick_counter_place(struct ActorObj *obj);
void base_moves_obj_wait_ready_place_sprite(struct ActorObj *obj);
void obj_begin_table_move(struct ActorObj *obj);
void obj_begin_table_jump(struct ActorObj *obj);
void obj_tick_wait_table_timer(struct ActorObj *obj);
void obj_tick_action4_timer(struct ActorObj *obj);
s32 unknown_part_steps_08062044(struct ActorObj *obj);
s32 sub_08062058(struct ActorObj *obj);
void obj_timer_down_idle7(struct ActorObj *obj);
void obj_timer_down_action5(struct ActorObj *obj);
void obj_slot_notify_action(struct ActorObj *obj);
void obj_spawn_child_sprite(struct ActorObj *obj);
void obj_spawn_child_glide(struct ActorObj *obj);
void obj_spawn_child_when_none(struct ActorObj *obj);
void obj_update_jump_arc(struct ActorObj *obj);
void obj_action0_then_spawn(struct ActorObj *obj);
void obj_update_scroll_left(struct ActorObj *obj);
void obj_action0_to_idle_b(struct ActorObj *obj);
void obj_timer_action4_or_8(struct ActorObj *obj);
s32 obj_bump_param_9c_a(struct ActorObj *obj);
s32 obj_param_from_slot_a(struct ActorObj *obj);
s32 unknown_part_steps_080628f0(struct ActorObj *obj);
s32 obj_bump_param_9c_b(struct ActorObj *obj);
s32 unknown_part_steps_08062928(struct ActorObj *obj);
s32 obj_param_from_slot_b(struct ActorObj *obj);
void obj_remove_child_idle(struct ActorObj *obj);
void obj_wait_ready_spawn_glide(struct ActorObj *obj);
void obj_wait_ready_action_flag(struct ActorObj *obj);
void obj_begin_linked_wait(struct ActorObj *obj);
void obj_wait_timer_sprite_notify(struct ActorObj *obj);
u32 obj_try_link_slot(struct ActorObj *obj, struct ActorObj *partner);
u32 obj_release_link_idle(struct ActorObj *obj, struct ActorObj *partner);
void obj_timer_action_a_idle(struct ActorObj *obj);
u32 obj_param_from_slot_c(struct ActorObj *obj);
void obj_wait_ready_action2_next(struct ActorObj *obj);
void obj_action3_place_sprite(struct ActorObj *obj);
void obj_begin_move_fixed_x(struct ActorObj *obj);
void obj_notify_action5_or_7(struct ActorObj *obj);
void obj_timer_action6_or_8(struct ActorObj *obj);

#endif /* GUARD_ACTOR_BASE_MOVES_H */
