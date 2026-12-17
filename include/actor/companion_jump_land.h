#ifndef GUARD_ACTOR_COMPANION_JUMP_LAND_H
#define GUARD_ACTOR_COMPANION_JUMP_LAND_H

#include "global.h"

struct ActorBody;
struct Body;
struct PartnerObj;

/* Companion jump and landing: the parts' hops toward the partner, their contact effects and group motion. */

void spawn_hero_children(struct ActorBody *body);
void spawn_pending_child(struct ActorBody *body);
void timed_child_effects(struct ActorBody *body);
void spawn_twelve_parts(struct ActorBody *body);
void pose_offset_place(struct ActorBody *body);
void focus_follow_fall_step(struct ActorBody *body);
void body_fall_and_land(struct ActorBody *body);
s32 tick_timer_or_remove(struct ActorBody *body, struct ActorBody *hitter);
void start_pair_motion(struct ActorBody *body);
void approach_heroes_step(struct ActorBody *body);
void arrange_child_nodes(struct ActorBody *body);
void arrange_child_or_remove(struct ActorBody *body);
void countdown_then_next_state(struct ActorBody *body);
void step_motion_or_remove(struct Body *body);
void anim_b_then_wait(struct Body *body);
s32 part_step_spawn_hero_children(struct Body *body);
void stop_anim_when_shown(struct Body *body);
void move_between_poses(struct Body *body);
void spawn_child_part(struct Body *body);
void companion_jump_land_step_toward_partner(struct Body *body);
s32 contact_effect(struct Body *target, struct Body *attacker, s32 arg);
s32 slot_contact_effect(struct Body *body, struct Body *other);
void counter_then_begin_motion(struct Body *body);
void fall_step_then_remove(struct Body *body);
void reset_to_counter_state(struct Body *body);
void set_state_when_shown(struct Body *body);
void start_timed_motion_if_free(struct Body *body);
s32 part_step_move_between_poses(struct Body *body);
void anim_by_partner_pose(struct Body *body);
void anim_by_sprite_key(struct Body *body);
void anim4_with_effect_rate(struct Body *body);
void advance_and_fx_when_ready(struct Body *body);
void spawn_effect_child(struct Body *body);
void setup_group_motion(struct Body *body);
void step_and_detach_child(struct Body *body);
void remove_when_group_idle(struct Body *body);
void step_then_remove_if_flagged(struct Body *body);
s32 slot_effect_then_detach(struct Body *body, struct Body *other);
s32 link_partner_effect_remove(struct Body *body, struct PartnerObj *partner, u32 mode);
void anim7_when_shown(struct Body *body);
s32 enter_anim_by_sprite_key(struct Body *body);
void group_targets_then_step(struct Body *body);

#endif /* GUARD_ACTOR_COMPANION_JUMP_LAND_H */
