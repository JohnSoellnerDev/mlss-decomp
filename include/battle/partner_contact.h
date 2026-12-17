#ifndef GUARD_BATTLE_PARTNER_CONTACT_H
#define GUARD_BATTLE_PARTNER_CONTACT_H

#include "global.h"

struct ActionObj;
struct PartnerObj;

/* Resolves contacts between partner heroes and the hits, marker damage and effects that follow. */

s32 resolve_contact_action(struct PartnerObj *actor, struct PartnerObj *target, s32 a2, s32 a3, s32 flags);
u32 partner_link_update(struct PartnerObj *obj, struct PartnerObj *partner, u32 mode);
u32 hero_random_offset(struct PartnerObj *obj);
/* Deals `strength` damage from a to b (scaled, subtracted from b's owner's HP) and records the hit on b. */
void apply_partner_effect(struct PartnerObj *attacker, struct PartnerObj *target, s32 amount, s32 code_idx, s32 pos_x, s32 pos_z, s32 extra);
void attach_marker_to_part(struct ActionObj *obj, struct ActionObj *marker, s32 damage, s32 column, s32 arg5, s32 arg6, s32 arg7);
s32 action_factor(struct ActionObj *obj, struct ActionObj *target, s32 action);

#endif /* GUARD_BATTLE_PARTNER_CONTACT_H */
