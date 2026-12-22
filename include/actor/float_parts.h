#ifndef GUARD_ACTOR_FLOAT_PARTS_H
#define GUARD_ACTOR_FLOAT_PARTS_H

#include "global.h"

struct Actor;

/* Floating parts: five linked parts above a body with their pair animations and falls, and the hero helper
 * attachments. */

void spawn_five_children(struct Actor *body);
void start_child_chain(struct Actor *body);
void float_above_focus(struct Actor *body);
void draw_while_group_busy(struct Actor *body);
void enter_start_pose_4(struct Actor *body);
u32 check_child_gone(struct Actor *body);
void place_beside_partner(struct Actor *body);
void clear_state_if_sprite_active(struct Actor *body);
u32 enter_start_pose_2(struct Actor *body);
u32 enter_place_beside_partner(struct Actor *body);
void enter_stop_after_index_bump(struct Actor *body);
void start_pose_4(struct Actor *body);
void start_pose_2(struct Actor *body);
void stop_after_index_bump(struct Actor *body);
void anim_stop_if_sprite_active(struct Actor *body);
void float_parts_spawn_part_child(struct Actor *body);
void orbit_parts_falling(struct Actor *body);
void spawn_small_child(struct Actor *body);
void orbit_parts_gentle(struct Actor *body);
void pose_update_a(struct Actor *body);
s32 enter_start_anim4_fx_a(struct Actor *body);
void pose_update_b(struct Actor *body);
s32 enter_start_anim4_fx_b(struct Actor *body);
void set_sub_state_spawn_child(struct Actor *body);
void start_anim4_fx_a(struct Actor *body);
void start_anim4_fx_b(struct Actor *body);
void spawn_child_and_stop(struct Actor *body);
void start_pair_anims_a(struct Actor *body);
void start_pair_anims_b(struct Actor *body);
void pair_wait_then_spawn_small(struct Actor *body);
void pair_wait_then_spawn_part(struct Actor *body);
void place_by_heroes(struct Actor *body);
void hero_helper_spawn(struct Actor *body);
void hero_pair_link(struct Actor *body);
void slide_and_settle(struct Actor *body);
void lower_height_then_slide(struct Actor *body);
void step_then_effect(struct Actor *body);
u32 reset_heroes_mode(struct Actor *body);

#endif /* GUARD_ACTOR_FLOAT_PARTS_H */
