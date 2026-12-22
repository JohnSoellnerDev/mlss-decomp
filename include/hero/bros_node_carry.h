#ifndef GUARD_HERO_BROS_NODE_CARRY_H
#define GUARD_HERO_BROS_NODE_CARRY_H

#include "global.h"

struct Actor;

/* Bros carrying a node: walking to the partner with it, the input steps that hold and drop it, and the
 * node drop and link. */

s32 hero_pair_start_pose_done(struct Actor *body);
void hero_a_go_to_partner_random(struct Actor *body);
void hero_a_spawn_node(struct Actor *body);
void hero_a_node_step_with_input(struct Actor *body);
void hero_a_node_step_with_input_b(struct Actor *body);
void hero_a_release_node(struct Actor *body);
void hero_a_begin_step_sprite_15_b(struct Actor *body);
void hero_a_prepare_step_b(struct Actor *body);
void hero_a_advance_place_pair_5d20(struct Actor *body);
void hero_a_drop_node_5f18(struct Actor *body);
void hero_a_sprite_step_18_5fcc(struct Actor *body);
void hero_a_ready_step_6044(struct Actor *body);
void hero_a_advance_place_pair_6100(struct Actor *body);
void hero_a_link_partner_62f8(struct Actor *body);
void hero_a_link_partner_6364(struct Actor *body);
s32 hero_pair_pose_start_63d0(struct Actor *body);
void hero_b_pose_to_partner_rand_6464(struct Actor *body);
void hero_b_spawn_node_66c8(struct Actor *body);
void hero_b_node_input_step_67a8(struct Actor *body);
void hero_b_node_input_step_b_6a3c(struct Actor *body);
void hero_b_drop_node_6c40(struct Actor *body);
void hero_b_sprite_step_15_6d00(struct Actor *body);
void hero_b_ready_step_6d78(struct Actor *body);
void hero_b_gate_place_pair_6e34(struct Actor *body);
void hero_b_drop_node_702c(struct Actor *body);
void hero_b_sprite_step_18_70e8(struct Actor *body);
void hero_b_ready_step_7160(struct Actor *body);
void hero_pair_place_finish_on_b_active(struct Actor *body);
void hero_b_active_link_to_partner(struct Actor *body);
void hero_b_active_link_to_partner_alt(struct Actor *body);

#endif /* GUARD_HERO_BROS_NODE_CARRY_H */
