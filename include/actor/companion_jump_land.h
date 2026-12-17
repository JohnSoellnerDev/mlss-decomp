#ifndef GUARD_ACTOR_COMPANION_JUMP_LAND_H
#define GUARD_ACTOR_COMPANION_JUMP_LAND_H

#include "global.h"

struct Actor;
struct Actor;
struct PartnerObj;

/* Companion jump and landing: the parts' hops toward the partner, their contact effects and group motion. */

void spawn_hero_children(struct Actor *body);
void spawn_pending_child(struct Actor *body);
void timed_child_effects(struct Actor *body);
void spawn_twelve_parts(struct Actor *body);
void pose_offset_place(struct Actor *body);
void focus_follow_fall_step(struct Actor *body);
void body_fall_and_land(struct Actor *body);
s32 tick_timer_or_remove(struct Actor *body, struct Actor *hitter);
void start_pair_motion(struct Actor *body);
void approach_heroes_step(struct Actor *body);
void arrange_child_nodes(struct Actor *body);
void arrange_child_or_remove(struct Actor *body);
void countdown_then_next_state(struct Actor *body);
void step_motion_or_remove(struct Actor *body);
void anim_b_then_wait(struct Actor *body);
s32 part_step_spawn_hero_children(struct Actor *body);
void stop_anim_when_shown(struct Actor *body);
void move_between_poses(struct Actor *body);
void spawn_child_part(struct Actor *body);
void companion_jump_land_step_toward_partner(struct Actor *body);
s32 contact_effect(struct Actor *target, struct Actor *attacker, s32 arg);
s32 slot_contact_effect(struct Actor *body, struct Actor *other);
void counter_then_begin_motion(struct Actor *body);
void fall_step_then_remove(struct Actor *body);
void reset_to_counter_state(struct Actor *body);
void set_state_when_shown(struct Actor *body);
void start_timed_motion_if_free(struct Actor *body);
s32 part_step_move_between_poses(struct Actor *body);
void anim_by_partner_pose(struct Actor *body);
void anim_by_sprite_key(struct Actor *body);
void anim4_with_effect_rate(struct Actor *body);
void advance_and_fx_when_ready(struct Actor *body);
void spawn_effect_child(struct Actor *body);
void setup_group_motion(struct Actor *body);
void step_and_detach_child(struct Actor *body);
void remove_when_group_idle(struct Actor *body);
void step_then_remove_if_flagged(struct Actor *body);
s32 slot_effect_then_detach(struct Actor *body, struct Actor *other);
s32 link_partner_effect_remove(struct Actor *body, struct PartnerObj *partner, u32 mode);
void anim7_when_shown(struct Actor *body);
s32 enter_anim_by_sprite_key(struct Actor *body);
void group_targets_then_step(struct Actor *body);

#endif /* GUARD_ACTOR_COMPANION_JUMP_LAND_H */
