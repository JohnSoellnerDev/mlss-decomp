#ifndef GUARD_STRUCT_PART_TEMPLATE_H
#define GUARD_STRUCT_PART_TEMPLATE_H

#include "global.h"

struct Actor;
struct ActorPart;

/* What the sprite of a bro needs in battle; an enemy's PartSetup starts the same way */
struct BodySetup
{
    u16 spriteId;     /* for hidden_sprite_set_id; 0: no sprite of its own */
    u16 defeatEffect; /* the effect when it is defeated, 0: none */
    s8 ofsX;          /* copied to the body's ofsX/Y/Z: the point others aim at, in pixels */
    s8 ofsY;
    s8 ofsZ;

    u8 shadow; /* one of World.shadows, 1-based; 0: none */
};

/* What an enemy's sprite needs */
struct PartSetup
{
    u16 spriteId; /* see BodySetup */
    u16 defeatEffect;
    s8 ofsX;
    s8 ofsY;
    s8 ofsZ;
    u8 shadow;

    s8 hurtAction;   /* what it plays when it is hit (mostly ENEMY_HURT); REST_ACTION: it goes on */
    u8 tossedAction; /* and when the hit throws it into the air (ActorPart.tossed) */
    u8 drawDepth;
    s8 markX; /* where the marks of raised and lowered stats are, from the sprite's position */
    s8 markY;
};

/* How the heroes get out of an attack's way; both heroes' marks show the button (dodge_signs_update) */
enum DodgeKind
{
    DODGE_NONE = 0,
    DODGE_JUMP = 1,
    DODGE_HAMMER = 2,
    DODGE_SHELL = 3 /* the shell of a Troopea, which a jump sends back to the enemies */
};

/* Attack.hitFlags */
#define ATTACK_HITS_AGAIN  0x20 /* it can hit the same hero more than once */
#define ATTACK_HURTS       0x40 /* the hero shows the hit */
#define ATTACK_RUNS_ON_HIT 0x80 /* a hit starts Actor.onHit */

/* Attack.openFlags */
#define ATTACK_OPEN 0x80 /* the heroes can hit the enemy during it */

/* What every attack starts with (Actor.attack). The heroes' solo attacks are just this: gMarioSoloAttacks
 * (Mario) and gLuigiSoloAttacks (Luigi), indexed by World.soloAttack. */
struct Attack
{
    const u16 *codes;         /* the reaction codes of a target that is hit, [0]: the kind of the attack */
    bool (*routine)(Actor *); /* starts it; false: it cannot be used now */
    u8 hitFlags;              /* ATTACK_* */
    u8 openFlags;             /* ATTACK_OPEN */
    u8 dodge;                 /* enum DodgeKind */
};

/* An attack in an enemy's list; the enemy runs its routine once it is attached to it (enemy_start_attack). */
struct EnemyAttack
{
    Attack attack;
    u16 power;

    /* what the routine finds in Actor.work (enum ArgsWork) */
    s16 delay;
    s16 speed;
    s16 x        : 15;
    u16 unused12 : 1;
};

/* PartTemplate.status: how likely each kind of status is to take hold on an enemy, in percent. Without one of
 * a kind it is immune. */
#define PART_STAT_30    1 /* lowered POW, DEF or speed (gStatChancePct) */
#define PART_STAT_60    2
#define PART_STAT_100   3
#define PART_POISON_30  (1 << 2) /* STATUS_POISONED (gPoisonChancePct) */
#define PART_POISON_60  (2 << 2)
#define PART_POISON_100 (3 << 2)
#define PART_DOWN_30    (1 << 4) /* STATUS_DOWN (gDownChancePct) */
#define PART_DOWN_60    (2 << 4)
#define PART_DOWN_100   (3 << 4)
/* Nothing asks for bit 6 alone, so what it stands for is unknown. Only body parts, copies and the like do not
 * have it. */
#define IS_MAIN_PART 0x80 /* the main part of an enemy made of several parts */

/* The rows of the tables with the chances */
#define PART_STAT_CLASS(status)   ((status) & 3)
#define PART_POISON_CLASS(status) (((status) >> 2) & 3)
#define PART_DOWN_CLASS(status)   (((status) >> 4) & 3)

/* What happens when a hero hits it with a kind of attack (part_reaction_to) */
enum PartReaction
{
    REACTION_HIT = 0,
    REACTION_AVOID = 1, /* it has spikes against jumps, and hammers and hands don't get it out of the air */
    REACTION_IMMUNE = 2 /* 1 damage */
};

/* PartTemplate.reaction */
#define AVOIDS_HAMMER 0x10 /* the hammer's is REACTION_AVOID */

/* What fire and thunder do to it */
enum PartElement
{
    ELEMENT_NORMAL = 0,
    ELEMENT_WEAK = 1, /* twice the damage */
    ELEMENT_HEALS = 2 /* gives it HP */
};

/* An enemy (gPartTemplates, indexed by enum EnemyId); place_part_in_slot copies it to
 * BattleWork.templates. */
struct PartTemplate
{
    u8 ***names; /* per language */
    u8 level;
    u16 hp;
    PartSetup *setup;

    EnemyAttack *attacks;
    void (*init)(ActorPart *); /* run once the part is in its slot, if any */
    u16 *sequence; /* load_template_sprites: three id groups, the first two 0xFFFF-ended, the last 0-ended */
    s16 def;

    u16 speed;
    u8 status;   /* PART_*, IS_MAIN_PART */
    u8 reaction; /* enum PartReaction to a jump << 6, a hammer << 4 and a hand << 2 */
    u8 unused0 : 4;
    u8 thunder : 2;
    u8 fire    : 2;
    ScriptAddr turnScript; /* ActorPart.turnScript */
    u16 exp;               /* added to gWorld->expGain when it is beaten */
    u16 coins;             /* added to gWorld->coinGain */

    /* the two items it may drop: chance weight and item (kind << 7 | index) */
    u16 dropWeight0 : 5;
    u16 dropItem0   : 11;
    u16 dropWeight1 : 5;
    u16 dropItem1   : 11;
};

extern BodySetup gMarioSetup;
extern BodySetup gLuigiSetup;
extern PartTemplate gPartTemplates[];

#endif /* GUARD_STRUCT_PART_TEMPLATE_H */
