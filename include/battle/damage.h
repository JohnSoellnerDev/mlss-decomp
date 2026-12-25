#ifndef GUARD_BATTLE_DAMAGE_H
#define GUARD_BATTLE_DAMAGE_H

#include "global.h"
#include "struct/actor_part.h"

struct Actor;

/* The hits of a battle: how much damage an attack does, what else it does to the target (statuses, items, HP
 * for the attacker) and what is shown of it. */
#define HIT_MARIO 0
#define HIT_LUIGI 1

#define HIT_WEAPON 6 /* mask of the next three */
#define HIT_JUMP   0
#define HIT_HAMMER 2
#define HIT_HAND   4

#define HIT_KIND 0x18 /* mask of the next three */
#define HIT_SOLO 0
#define HIT_BROS 8

#define HIT_COUNTER     0x10 /* a counterattack in the enemy's turn */
#define HIT_SECOND      0x20 /* the hero's second bros attack with that weapon */
#define HIT_ATTACK      0x7F /* mask of all of the above */
#define HIT_BROS_ATTACK (HIT_BROS | 0x80)

#define HIT_STEP(n)       ((n) << 8) /* solo: 0 badly timed, 1 well timed; bros: which hit of the attack */
#define HIT_GET_STEP(hit) (((hit) >> 8) & 0xF)

/* ... what it is to the target (PartTemplate.reaction, neither: a hand; PartTemplate.element) ... */
#define HIT_AS_JUMP   0x1000
#define HIT_AS_HAMMER 0x2000
#define HIT_FIRE      0x4000
#define HIT_THUNDER   0x8000

/* ... and what it does */
#define HIT_PIERCES       0x10000 /* spikes don't hurt the hero, the hit counts double instead */
#define HIT_REACHES       0x20000 /* also hits a target that would get out of the way */
#define HIT_AVOIDED_WAITS 0x40000 /* a target that got out of the way goes on to actor_spring_home_delayed */
#define HIT_LANDS_ON      0x80000 /* the hero lands on the target (World.hitFlags.landedOn) */

/* mask of the next six: the status it inflicts, or the item it gets out of the target */
#define HIT_EXTRA           0x3F00000
#define HIT_POISONS_SHORT   0x100000
#define HIT_POISONS         0x200000
#define HIT_LOWERS_POW      0x400000
#define HIT_LOWERS_DEF      0x800000
#define HIT_DOWNS           0x1000000
#define HIT_DROPS_ITEM      0x2000000
#define HIT_POPUP_ON_BODY   0x4000000 /* where the damage pops up */
#define HIT_POPUP_ON_GROUND 0x8000000

/* a hero jumps on an attacking enemy, or meets it with the hammer */
#define HIT_COUNTER_JUMP (HIT_JUMP | HIT_COUNTER | HIT_AS_JUMP | HIT_REACHES | HIT_POPUP_ON_BODY)
#define HIT_COUNTER_HAMMER \
    (HIT_HAMMER | HIT_COUNTER | HIT_AS_HAMMER | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_GROUND)
#define HIT_BY(hero) ((hero)->part->id == PART_ID_MARIO ? HIT_MARIO : HIT_LUIGI)

/* How the number over the target looks (Actor.popupKind) */
enum HitPopup
{
    POPUP_NORMAL = 0,
    POPUP_LUCKY = 1,
    POPUP_CRITICAL = 2, /* it is weak against the element: twice the damage */
    POPUP_HEALS = 3,    /* the element heals it */
    POPUP_POISON = 4
};

/* What bro_attack_hit returns */
enum AttackResult
{
    ATTACK_BEATS = -1, /* the target has no HP left */
    ATTACK_HITS = 0,
    ATTACK_ON_SPIKES = 1, /* the jump landed on spikes */
    ATTACK_AVOIDED = 2    /* or blocked */
};

s32 bro_attack_hit(struct Actor *actor, struct Actor *target, s32 unusedX, s32 unusedZ, s32 hit);
s32 enemy_attack_hit(struct Actor *enemy, struct Actor *target, s32 face);
u32 poison_hurt(struct Actor *actor);

/* Takes `amount` off the HP of the target's part and records the hit in the target. */
void hit_apply(struct Actor *attacker, struct Actor *target, s32 amount, s32 row, s32 popupX, s32 popupZ,
               s32 popupKind);
void hit_apply_to_bro(struct Actor *attacker, struct Actor *target, s32 damage, s32 pose, s32 popupX,
                      s32 popupZ, s32 popupKind);
s32 bro_attack_damage(struct Actor *obj, struct Actor *target, s32 hit);

#endif /* GUARD_BATTLE_DAMAGE_H */
