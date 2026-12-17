#ifndef GUARD_ACTOR_ELLIPSE_GROUP_H
#define GUARD_ACTOR_ELLIPSE_GROUP_H

#include "global.h"

struct Body;

/* Ellipse group of orbiting bodies: spiral in and out around a centre, the twin part chain and the link effects. */

void build_part_chain(struct Body *body);
void arrange_group_on_ellipse(struct Body *body);
void orbit_parts_step(struct Body *body);
void orbit_parts_sway(struct Body *body);
void land_group_with_effect(struct Body *body);
void place_chain_nodes(struct Body *body);
void build_twin_part_chain(struct Body *body);
void start_script_step(struct Body *body);
void move_base_toward_target(struct Body *body);
void swing_then_draw(struct Body *body);
void place_members_on_orbit(struct Body *body);
u32 link_to_partner_fx(struct Body *body, struct Body *partner, u32 mode);
void end_anim_when_active(struct Body *body);
void end_anim_when_active_b(struct Body *body);
void settle_members_then_orbit(struct Body *body);
s32 set_state_fx_twin_chain(struct Body *body);
s32 set_state_fx_part_chain(struct Body *body);
void start_fx_then_twin_chain(struct Body *body);
void start_fx_then_part_chain(struct Body *body);

#endif /* GUARD_ACTOR_ELLIPSE_GROUP_H */
