#ifndef GUARD_HERO_FOCUS_FOLLOW_H
#define GUARD_HERO_FOCUS_FOLLOW_H

#include "global.h"

struct Actor;
struct Actor;
struct LayerTileTask;

/* Hero focus follow: the orbit-node and animation chain around the focus, and the walk toward the partner
 * with its focus drops. */

void focus_follow_spawn_orbit_child_a(struct Actor *body);
void orbit_nodes_a(struct Actor *body);
void pose_update_if_active_a(struct Actor *body);
u32 enter_set_anim_12(struct Actor *body);
void set_anim_12(struct Actor *body);
void anim_13_fx_then_spawn(struct Actor *body);
void focus_follow_spawn_orbit_child_b(struct Actor *body);
void orbit_nodes_b(struct Actor *body);
void pose_update_if_active_b(struct Actor *body);
u32 enter_set_anim_0f(struct Actor *body);
void set_anim_0f(struct Actor *body);
void anim_10_fx_then_child(struct Actor *body);
void focus_follow_spawn_orbit_child_c(struct Actor *body);
void orbit_nodes_c(struct Actor *body);
void pose_update_if_active_c(struct Actor *body);
u32 enter_set_anim_0c(struct Actor *body);
void set_anim_0c(struct Actor *body);
void anim_0d_fx_then_spawn_c(struct Actor *body);
void focus_follow_step_toward_partner(struct Actor *body);
void start_parts_after_32(struct Actor *body);
void drop_to_focus(struct Actor *body);
void load_obj_palette_picture(s32 entry, s32 picture);
void approach_partner(struct Actor *body);
void start_parts_after_16(struct Actor *body);
void drop_to_focus_b(struct Actor *body);
void update_layer_tiles(struct LayerTileTask *task);
void spawn_trail_part(struct Actor *body);
void trail_follow_partner(struct Actor *body);
void begin_tile_update(struct Actor *body);
s32 lookup_part_or_wait(struct Actor *body, struct Actor *partner, s32 kind);
u32 hero_step_start_anim6(struct Actor *body);
u32 hero_step_start_approach(struct Actor *body);
u32 hero_step_reset_anim2(struct Actor *body);
void update_pose_if_shown(struct Actor *body);
void start_anim6_then_effect(struct Actor *body);
void start_approach_anim2(struct Actor *body);
void run_sub_state(struct Actor *body);
void reset_anim2_then_9c85(struct Actor *body);
void effect_0d26_then_wait(struct Actor *body);
void anim8_when_shown(struct Actor *body);
void anim9_when_shown(struct Actor *body);
void anim10_when_shown(struct Actor *body);

#endif /* GUARD_HERO_FOCUS_FOLLOW_H */
