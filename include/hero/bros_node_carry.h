#ifndef GUARD_HERO_BROS_NODE_CARRY_H
#define GUARD_HERO_BROS_NODE_CARRY_H

#include "global.h"

struct HeroBody;

/* Bros carrying a node: walking to the partner with it, the input steps that hold and drop it, and the node drop and link. */

s32 hero_pair_start_pose_done(struct HeroBody *body);
void hero_a_go_to_partner_random(struct HeroBody *body);
void hero_a_spawn_node(struct HeroBody *body);
void hero_a_node_step_with_input(struct HeroBody *body);
void hero_a_node_step_with_input_b(struct HeroBody *body);
void hero_a_release_node(struct HeroBody *body);
void hero_a_begin_step_sprite_15_b(struct HeroBody *body);
void hero_a_prepare_step_b(struct HeroBody *body);
void hero_a_advance_place_pair_5d20(struct HeroBody *body);
void hero_a_drop_node_5f18(struct HeroBody *body);
void hero_a_sprite_step_18_5fcc(struct HeroBody *body);
void hero_a_ready_step_6044(struct HeroBody *body);
void hero_a_advance_place_pair_6100(struct HeroBody *body);
void hero_a_link_partner_62f8(struct HeroBody *body);
void hero_a_link_partner_6364(struct HeroBody *body);
s32 hero_pair_pose_start_63d0(struct HeroBody *body);
void hero_b_pose_to_partner_rand_6464(struct HeroBody *body);
void hero_b_spawn_node_66c8(struct HeroBody *body);
void hero_b_node_input_step_67a8(struct HeroBody *body);
void hero_b_node_input_step_b_6a3c(struct HeroBody *body);
void hero_b_drop_node_6c40(struct HeroBody *body);
void hero_b_sprite_step_15_6d00(struct HeroBody *body);
void hero_b_ready_step_6d78(struct HeroBody *body);
void hero_b_gate_place_pair_6e34(struct HeroBody *body);
void hero_b_drop_node_702c(struct HeroBody *body);
void hero_b_sprite_step_18_70e8(struct HeroBody *body);
void hero_b_ready_step_7160(struct HeroBody *body);
void hero_pair_place_finish_on_b_active(struct HeroBody *body);
void hero_b_active_link_to_partner(struct HeroBody *body);
void hero_b_active_link_to_partner_alt(struct HeroBody *body);

#endif /* GUARD_HERO_BROS_NODE_CARRY_H */
