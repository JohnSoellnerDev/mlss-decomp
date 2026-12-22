#ifndef GUARD_ACTOR_ELLIPSE_GROUP_H
#define GUARD_ACTOR_ELLIPSE_GROUP_H

#include "global.h"

struct Actor;

/* Ellipse group of orbiting bodies: spiral in and out around a centre, the twin part chain and the link
 * effects. */

void build_part_chain(struct Actor *body);
void arrange_group_on_ellipse(struct Actor *body);
void orbit_parts_step(struct Actor *body);
void orbit_parts_sway(struct Actor *body);
void land_group_with_effect(struct Actor *body);
void place_chain_nodes(struct Actor *body);
void build_twin_part_chain(struct Actor *body);
void start_script_step(struct Actor *body);
void move_base_toward_target(struct Actor *body);
void swing_then_draw(struct Actor *body);
void place_members_on_orbit(struct Actor *body);
u32 link_to_partner_fx(struct Actor *body, struct Actor *partner, u32 mode);
void end_anim_when_active(struct Actor *body);
void end_anim_when_active_b(struct Actor *body);
void settle_members_then_orbit(struct Actor *body);
s32 set_state_fx_twin_chain(struct Actor *body);
s32 set_state_fx_part_chain(struct Actor *body);
void start_fx_then_twin_chain(struct Actor *body);
void start_fx_then_part_chain(struct Actor *body);

#endif /* GUARD_ACTOR_ELLIPSE_GROUP_H */
