#ifndef GUARD_BATTLE_PARTNER_CONTACT_H
#define GUARD_BATTLE_PARTNER_CONTACT_H

#include "global.h"

struct Actor;

/* Resolves contacts between partner heroes and the hits, marker damage and effects that follow. */

s32 resolve_contact_action(struct Actor *actor, struct Actor *target, s32 a2, s32 a3, s32 flags);
u32 partner_link_update(struct Actor *obj, struct Actor *partner, u32 mode);
u32 hero_random_offset(struct Actor *obj);
/* Deals `strength` damage from a to b (scaled, subtracted from b's owner's HP) and records the hit on b. */
void apply_partner_effect(struct Actor *attacker, struct Actor *target, s32 amount, s32 code_idx, s32 pos_x,
                          s32 pos_z, s32 extra);
void attach_marker_to_part(struct Actor *obj, struct Actor *marker, s32 damage, s32 column, s32 arg5,
                           s32 arg6, s32 arg7);
s32 action_factor(struct Actor *obj, struct Actor *target, s32 action);

#endif /* GUARD_BATTLE_PARTNER_CONTACT_H */
