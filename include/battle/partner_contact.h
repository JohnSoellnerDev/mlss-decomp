#ifndef GUARD_BATTLE_PARTNER_CONTACT_H
#define GUARD_BATTLE_PARTNER_CONTACT_H

#include "global.h"

struct Actor;

/* Resolves contacts between partner heroes and the hits, marker damage and effects that follow. */

/* A hero's hit (resolve_contact_action, action_factor): which attack it is ... */
#define HIT_MARIO 0
#define HIT_LUIGI 1
#define HIT_WEAPON 6 /* mask of the next three */
#define HIT_JUMP 0
#define HIT_HAMMER 2
#define HIT_HAND 4
#define HIT_KIND 0x18 /* mask of the next three */
#define HIT_SOLO 0
#define HIT_BROS 8
#define HIT_COUNTER 0x10 /* a counterattack in the enemy's turn */
#define HIT_SECOND 0x20 /* the hero's second bros attack with that weapon */
#define HIT_ATTACK 0x7F /* mask of all of the above */
#define HIT_BROS_ATTACK (HIT_BROS | 0x80)
#define HIT_STEP(n) ((n) << 8) /* solo: 0 badly timed, 1 well timed; bros: which hit of the attack */
#define HIT_GET_STEP(hit) (((hit) >> 8) & 0xF)
/* ... what it is to the target (PartTemplate.reaction, neither: a hand; PartTemplate.element) ... */
#define HIT_AS_JUMP 0x1000
#define HIT_AS_HAMMER 0x2000
#define HIT_FIRE 0x4000
#define HIT_THUNDER 0x8000
/* ... and what it does */
#define HIT_PIERCES 0x10000 /* spikes don't hurt the hero, the hit counts double instead */
#define HIT_REACHES 0x20000 /* also hits a target that would get out of the way */
#define HIT_AVOIDED_WAITS \
    0x40000 /* a target that got out of the way goes on to candidates_countdown_then_state */
#define HIT_LANDS_ON 0x80000 /* the hero lands on the target (World.hitFlags.landedOn) */
#define HIT_EXTRA \
    0x3F00000 /* mask of the next six: the status it inflicts, or the item it gets out of the target */
#define HIT_POISONS_SHORT 0x100000
#define HIT_POISONS 0x200000
#define HIT_LOWERS_POW 0x400000
#define HIT_LOWERS_DEF 0x800000
#define HIT_DOWNS 0x1000000
#define HIT_DROPS_ITEM 0x2000000
#define HIT_POPUP_ON_BODY 0x4000000 /* where the damage pops up */
#define HIT_POPUP_ON_GROUND 0x8000000
/* a hero jumps on an attacking enemy, or meets it with the hammer */
#define HIT_COUNTER_JUMP (HIT_JUMP | HIT_COUNTER | HIT_AS_JUMP | HIT_REACHES | HIT_POPUP_ON_BODY)
#define HIT_COUNTER_HAMMER \
    (HIT_HAMMER | HIT_COUNTER | HIT_AS_HAMMER | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_GROUND)
#define HIT_BY(hero) ((hero)->part->id == PART_ID_MARIO ? HIT_MARIO : HIT_LUIGI)

s32 resolve_contact_action(struct Actor *actor, struct Actor *target, s32 unusedX, s32 unusedZ, s32 hit);
s32 partner_link_update(struct Actor *obj, struct Actor *partner, s32 kind);
u32 hero_random_offset(struct Actor *obj);
/* Deals `strength` damage from a to b (scaled, subtracted from b's owner's HP) and records the hit on b. */
void apply_partner_effect(struct Actor *attacker, struct Actor *target, s32 amount, s32 code_idx, s32 pos_x,
                          s32 pos_z, s32 extra);
void attach_marker_to_part(struct Actor *obj, struct Actor *marker, s32 damage, s32 column, s32 arg5,
                           s32 arg6, s32 arg7);
s32 action_factor(struct Actor *obj, struct Actor *target, s32 hit);

#endif /* GUARD_BATTLE_PARTNER_CONTACT_H */
