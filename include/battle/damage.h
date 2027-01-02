#ifndef GUARD_BATTLE_DAMAGE_H
#define GUARD_BATTLE_DAMAGE_H

#include "global.h"
#include "struct/actor_part.h"

struct Actor;

/* A number in 8.8 fixed point, as all factors of the damage are. It is cut off, not rounded. */
#define Q8(number) ((s32)((number) * 0x100))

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
#define HIT_THIRD       0x40 /* a third one, which no weapon has */
#define HIT_ATTACK      0x7F /* mask of all of the above */
#define HIT_BROS_ATTACK (HIT_BROS | 0x80)

/* ... how it went: an enum SoloGrade, or of a Bros. Attack an enum SplashHit to ThunderHit ... */
#define HIT_GRADE(grade)  ((grade) << 8)
#define HIT_GRADE_OF(hit) (((hit) >> 8) & 0xF)
#define HIT_SOLO_GRADES   HIT_GRADE(3) /* mask of an enum SoloGrade */

/* ... what it is to the target (PartTemplate.reaction, neither: a hand; PartTemplate.fire and thunder) ... */
#define HIT_AS_JUMP   0x1000
#define HIT_AS_HAMMER 0x2000
#define HIT_FIRE      0x4000
#define HIT_THUNDER   0x8000

/* ... and what it does */
#define HIT_PIERCES       0x10000 /* spikes don't hurt the hero, the hit counts double instead */
#define HIT_REACHES       0x20000 /* also hits a target that would get out of the way */
#define HIT_AVOIDED_WAITS 0x40000 /* a target that got out of the way goes on to actor_spring_home_delayed */
#define HIT_LANDS_ON      0x80000 /* the hero lands on the target (World.landedOn) */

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

/* What GEAR_EFFECT_MUSHROOM_POW adds to the damage of a hit: 0.2, 0.2, 0.25 and 0.3 for each Mushroom, Super
 * Mushroom, Ultra Mushroom and Max Mushroom that the bros carry */
#define MUSHROOM_POWER(item, each) (gParty->items[item] != ITEM_NEVER_HAD ? gParty->items[item] * (each) : 0)
#define MUSHROOM_BONUS                                                                              \
    ((MUSHROOM_POWER(ITEM_MUSHROOM, Q8(0.2)) + MUSHROOM_POWER(ITEM_SUPER_MUSHROOM, Q8(0.2)) +       \
      MUSHROOM_POWER(ITEM_ULTRA_MUSHROOM, Q8(0.25)) + MUSHROOM_POWER(ITEM_MAX_MUSHROOM, Q8(0.3))) / \
     256)

/* a hero jumps on an attacking enemy, or meets it with the hammer */
#define HIT_COUNTER_JUMP (HIT_JUMP | HIT_COUNTER | HIT_AS_JUMP | HIT_REACHES | HIT_POPUP_ON_BODY)
#define HIT_COUNTER_HAMMER \
    (HIT_HAMMER | HIT_COUNTER | HIT_AS_HAMMER | HIT_PIERCES | HIT_REACHES | HIT_POPUP_ON_GROUND)

/* The grade of a hit: what happened in the attack, and so how hard it is. A counterattack has none. Of a solo
 * attack ... */
enum SoloGrade
{
    SOLO_WEAK = 0, /* the button was not pressed in time */
    SOLO_GOOD = 1,
    SOLO_LUCKY = 2 /* a good one that bro_attack_hit has made a lucky hit */
};

/* ... and of the Bros. Attacks. WEAK and GOOD (or GREAT): without and with the button in time, ADV: in the
 * advanced form. */
enum SplashHit
{
    SPLASH_HIT_LOW_WEAK = 0, /* Mario drops onto the target from a low leap */
    SPLASH_HIT_LOW_GOOD = 1,
    SPLASH_HIT_SOLO_WEAK = 2, /* he dives from high up, alone */
    SPLASH_HIT_SOLO_GOOD = 3,
    SPLASH_HIT_PAIR_WEAK = 4, /* with Luigi hanging under him */
    SPLASH_HIT_PAIR_GOOD = 5,
    SPLASH_HIT_ADV_LOW = 6, /* after a bad toss by Luigi */
    SPLASH_HIT_ADV_WEAK = 7,
    SPLASH_HIT_ADV_GOOD = 8
};

enum SwingHit
{
    SWING_HIT_MISSED = 0,    /* Luigi hops at the target on his own */
    SWING_HIT_SLIP = 1,      /* he slips out of the swing */
    SWING_HIT_SLOW_WEAK = 2, /* he lets go in a slow, a medium or a fast spin */
    SWING_HIT_SLOW_GREAT = 3,
    SWING_HIT_MEDIUM_WEAK = 4,
    SWING_HIT_MEDIUM_GREAT = 5,
    SWING_HIT_FAST_WEAK = 6,
    SWING_HIT_FAST_GREAT = 7,
    SWING_HIT_ADV = 8
};

enum ChopperHit
{
    CHOPPER_HIT_MISSED = 0, /* Luigi bumps into the target */
    CHOPPER_HIT_WEAK = 1,   /* Mario's hammer alone */
    CHOPPER_HIT_FALL = 2,   /* Mario falls past the target */
    CHOPPER_HIT_ADV_WEAK = 3,
    CHOPPER_HIT_WHIRL = 4,     /* again and again, each hit weaker */
    CHOPPER_HIT_ADV_LAUNCH = 5 /* tosses the enemy up, again and again */
};

enum FireHit
{
    FIRE_HIT_UNLOADED = 0,   /* Luigi runs into the target, on fire, before a ball is loaded */
    FIRE_HIT_MISSED = 1,     /* the same after some balls */
    FIRE_HIT_BALL = 2,       /* each ball, also the big ones of the advanced form */
    FIRE_HIT_ADV_MISSED = 3, /* the last ball, harder for each one before it */
    FIRE_HIT_ADV_WEAK = 4,
    FIRE_HIT_ADV_GOOD = 5
};

enum BounceHit
{
    BOUNCE_HIT_LOW_WEAK = 0, /* Luigi jumps low off Mario */
    BOUNCE_HIT_LOW_GOOD = 1,
    BOUNCE_HIT_HIGH_WEAK = 2, /* he jumps high */
    BOUNCE_HIT_HIGH_GOOD = 3,
    BOUNCE_HIT_JOINT_WEAK = 4, /* both come down together */
    BOUNCE_HIT_JOINT_GOOD = 5,
    BOUNCE_HIT_ADV_JOINT = 6,
    BOUNCE_HIT_ADV_LUIGI_WEAK = 7, /* then each of them on his own */
    BOUNCE_HIT_ADV_LUIGI_GOOD = 8,
    BOUNCE_HIT_ADV_MARIO_WEAK = 9,
    BOUNCE_HIT_ADV_MARIO_GOOD = 10
};

enum KnockbackHit
{
    KNOCKBACK_HIT_MISSED = 0,   /* Mario bumps into the target */
    KNOCKBACK_HIT_WEAK = 1,     /* after a weak blow of Luigi's hammer */
    KNOCKBACK_HIT_FLY_WEAK = 2, /* Mario flies at the target */
    KNOCKBACK_HIT_FLY_GOOD = 3,
    KNOCKBACK_HIT_ADV_FLY = 4, /* he flies into it and does not kick himself off */
    KNOCKBACK_HIT_ADV_KICK = 5 /* he kicks himself off, again and again */
};

enum CycloneHit
{
    CYCLONE_HIT_MISSED = 0, /* Mario bumps into the target */
    CYCLONE_HIT_SPIN = 1,   /* each round of the spin */
    CYCLONE_HIT_ADV_WEAK = 2,
    CYCLONE_HIT_ADV_GOOD = 3
};

enum ThunderHit
{
    THUNDER_HIT_MISSED = 0, /* Luigi bumps into the target with Mario */
    THUNDER_HIT_WEAK = 1,
    THUNDER_HIT_FIZZLED = 2,    /* he falls down: all enemies */
    THUNDER_HIT_STRIKE_ALL = 3, /* all enemies */
    THUNDER_HIT_ADV_WEAK = 4,
    THUNDER_HIT_ADV_TOSS = 5, /* tosses the enemy up */
    THUNDER_HIT_ADV_BLAST = 6 /* all enemies */
};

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

s32 bro_attack_hit(Actor *actor, Actor *target, s32 unusedX, s32 unusedZ, s32 hit);
s32 enemy_attack_hit(Actor *enemy, Actor *target, s32 face);
u32 poison_hurt(Actor *actor);

/* Takes `amount` off the HP of the target's part and records the hit in the target. */
void hit_apply(Actor *attacker, Actor *target, s32 amount, s32 row, s32 popupX, s32 popupZ, s32 popupKind);

/* Damage of a counter hit: half a plain attack's, times mult (8.8) when that is above 1.0; at least 1. */
inline s32 Actor::counter_damage(Actor *target, s32 mult)
{
    s32 attack = part->pow;
    u16 attackScale = part->powScale;
    s32 defense = target->part->def;
    u16 defenseScale = target->part->defScale;
    s32 damage;

    damage = attack * Q8(0.4);
    damage = damage * attackScale / 256 - defenseScale * Q8(0.2) * defense / 256;
    damage /= 2;

    if (mult > Q8(1.0))
    {
        damage *= mult;
        damage /= 256 * 256;
    }
    else
    {
        damage /= 256;
    }

    if (damage <= 1)
        damage = 1;
    return damage;
}

#endif /* GUARD_BATTLE_DAMAGE_H */
