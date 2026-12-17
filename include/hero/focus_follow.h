#ifndef GUARD_HERO_FOCUS_FOLLOW_H
#define GUARD_HERO_FOCUS_FOLLOW_H

#include "global.h"

struct HeroBody;
struct LayerTileTask;
struct Actor;

/* Hero focus follow: the orbit-node and animation chain around the focus, and the walk toward the partner with its focus drops. */

void focus_follow_spawn_orbit_child_a(struct HeroBody *body);
void orbit_nodes_a(struct HeroBody *body);
void pose_update_if_active_a(struct HeroBody *body);
u32 enter_set_anim_12(struct HeroBody *body);
void set_anim_12(struct HeroBody *body);
void anim_13_fx_then_spawn(struct HeroBody *body);
void focus_follow_spawn_orbit_child_b(struct HeroBody *body);
void orbit_nodes_b(struct HeroBody *body);
void pose_update_if_active_b(struct HeroBody *body);
u32 enter_set_anim_0f(struct HeroBody *body);
void set_anim_0f(struct HeroBody *body);
void anim_10_fx_then_child(struct HeroBody *body);
void focus_follow_spawn_orbit_child_c(struct HeroBody *body);
void orbit_nodes_c(struct HeroBody *body);
void pose_update_if_active_c(struct HeroBody *body);
u32 enter_set_anim_0c(struct HeroBody *body);
void set_anim_0c(struct HeroBody *body);
void anim_0d_fx_then_spawn_c(struct HeroBody *body);
void focus_follow_step_toward_partner(struct HeroBody *body);
void start_parts_after_32(struct HeroBody *body);
void drop_to_focus(struct HeroBody *body);
void unknown_code_08099f58(s32 entry, s32 picture);
void approach_partner(struct HeroBody *body);
void start_parts_after_16(struct HeroBody *body);
void drop_to_focus_b(struct HeroBody *body);
void update_layer_tiles(struct LayerTileTask *task);
void spawn_trail_part(struct HeroBody *body);
void trail_follow_partner(struct HeroBody *body);
void begin_tile_update(struct HeroBody *body);
u32 lookup_part_or_wait(struct HeroBody *body, struct Actor *arg1, u32 arg2);
u32 unknown_part_steps_0809a7dc(struct HeroBody *body);
u32 sub_0809A7E8(struct HeroBody *body);
u32 sub_0809A7F4(struct HeroBody *body);
void update_pose_if_shown(struct HeroBody *body);
void start_anim6_then_effect(struct HeroBody *body);
void start_approach_anim2(struct HeroBody *body);
void run_sub_state(struct HeroBody *body);
void reset_anim2_then_9c85(struct HeroBody *body);
void effect_0d26_then_wait(struct HeroBody *body);
void anim8_when_shown(struct HeroBody *body);
void anim9_when_shown(struct HeroBody *body);
void anim10_when_shown(struct HeroBody *body);

#endif /* GUARD_HERO_FOCUS_FOLLOW_H */
