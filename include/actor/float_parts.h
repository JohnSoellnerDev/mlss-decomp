#ifndef GUARD_ACTOR_FLOAT_PARTS_H
#define GUARD_ACTOR_FLOAT_PARTS_H

#include "global.h"

struct ActorBody;

/* Floating parts: five linked parts above a body with their pair animations and falls, and the hero helper attachments. */

void spawn_five_children(struct ActorBody *body);
void start_child_chain(struct ActorBody *body);
void float_above_focus(struct ActorBody *body);
void draw_while_group_busy(struct ActorBody *body);
void enter_start_pose_4(struct ActorBody *body);
u32 check_child_gone(struct ActorBody *body);
void place_beside_partner(struct ActorBody *body);
void clear_state_if_sprite_active(struct ActorBody *body);
u32 enter_start_pose_2(struct ActorBody *body);
u32 enter_place_beside_partner(struct ActorBody *body);
void enter_stop_after_index_bump(struct ActorBody *body);
void start_pose_4(struct ActorBody *body);
void start_pose_2(struct ActorBody *body);
void stop_after_index_bump(struct ActorBody *body);
void anim_stop_if_sprite_active(struct ActorBody *body);
void float_parts_spawn_part_child(struct ActorBody *body);
void orbit_parts_falling(struct ActorBody *body);
void spawn_small_child(struct ActorBody *body);
void orbit_parts_gentle(struct ActorBody *body);
void pose_update_a(struct ActorBody *body);
s32 enter_start_anim4_fx_a(struct ActorBody *body);
void pose_update_b(struct ActorBody *body);
s32 enter_start_anim4_fx_b(struct ActorBody *body);
void set_sub_state_spawn_child(struct ActorBody *body);
void start_anim4_fx_a(struct ActorBody *body);
void start_anim4_fx_b(struct ActorBody *body);
void spawn_child_and_stop(struct ActorBody *body);
void start_pair_anims_a(struct ActorBody *body);
void start_pair_anims_b(struct ActorBody *body);
void pair_wait_then_spawn_small(struct ActorBody *body);
void pair_wait_then_spawn_part(struct ActorBody *body);
void place_by_heroes(struct ActorBody *body);
void hero_helper_spawn(struct ActorBody *body);
void hero_pair_link(struct ActorBody *body);
void slide_and_settle(struct ActorBody *body);
void lower_height_then_slide(struct ActorBody *body);
void step_then_effect(struct ActorBody *body);
u32 reset_heroes_mode(struct ActorBody *body);

#endif /* GUARD_ACTOR_FLOAT_PARTS_H */
