#ifndef GUARD_STRUCT_ACTOR_PART_H
#define GUARD_STRUCT_ACTOR_PART_H

#include "global.h"
#include "struct/actor.h"
#include "struct/hero_sprite.h"
#include "struct/items.h"
#include "struct/part_template.h"

/* ActorPart.id of the two heroes: the bitwise NOT of their index in gParty. An enemy's id is its index
 * in gPartTemplates. */
#define PART_ID_MARIO -1
#define PART_ID_LUIGI -2

/* ActorPart.attackFlags */
struct ActorPartAttackFlags
{
    u8 attack : 5; /* entry of template->attacks it was attached to last (enemy_start_attack); of a hero: enum
                    * SoloAttack, HERO_ATTACK_BROS or HERO_ATTACK_ITEM */
    u8 untargetable : 1; /* can't be picked as a target */
    u8 flip         : 1; /* the sprite is mirrored (place_part_in_slot) */
    u8 hadTurn      : 1; /* has had its turn in this round (turn_next_battler) */
} __attribute__((packed));

/* ActorPart.battleFlags */
struct ActorPartBattleFlags
{
    u8 goingDown : 1; /* defeated, on its way out */
    u8 staysUp   : 1; /* a hit that would defeat it doesn't stop it yet */
    u8 locked    : 1; /* taking part in a Bros action */
    u8 tossed    : 1; /* the hit it gets now throws it into the air */
    u8 unused4   : 4;
} __attribute__((packed));

/* The statuses a battler is under (ActorPart.status); status_inflict inflicts them. Poison replaces poison,
 * raised and lowered replace each other, heavy and light cancel out. */
enum BattleStatus
{
    STATUS_POISON_SHORT = 0x0001, /* 2 to 6 HP lost a turn, for three turns */
    STATUS_POISON = 0x0002,       /* 4 to 12 HP lost a turn, until it is cured */
    STATUS_POW_UP = 0x0004,       /* powScale */
    STATUS_POW_DOWN = 0x0008,
    STATUS_DEF_UP = 0x0010, /* defScale */
    STATUS_DEF_DOWN = 0x0020,
    STATUS_SPEED_UP = 0x0040, /* speedScale */
    STATUS_SPEED_DOWN = 0x0080,

    STATUS_DOWN = 0x0100,    /* its turns are skipped, for one or two turns */
    STATUS_TRIPPED = 0x0200, /* the same for the next turn only, bros only */

    /* heavy gravity, for a bro: Red Peppers, some trousers. The bros attacks run at another speed */
    STATUS_HEAVY = 0x0400,
    STATUS_LIGHT = 0x0800,   /* light gravity: Green Peppers, some trousers */
    STATUS_NO_JUMP = 0x1000, /* can't use solo and bros attacks with a jump */
    STATUS_NO_HAMMER = 0x2000,
    STATUS_NO_HAND = 0x4000,
    STATUS_NO_ITEMS = 0x8000,

    STATUS_POISONED = STATUS_POISON_SHORT | STATUS_POISON,
    STATUS_POW = STATUS_POW_UP | STATUS_POW_DOWN,
    STATUS_DEF = STATUS_DEF_UP | STATUS_DEF_DOWN,
    STATUS_SPEED = STATUS_SPEED_UP | STATUS_SPEED_DOWN,
    STATUS_STATS = STATUS_POW | STATUS_DEF | STATUS_SPEED,
    STATUS_NO_TURN = STATUS_DOWN | STATUS_TRIPPED,
    STATUS_WEIGHT = STATUS_HEAVY | STATUS_LIGHT,
    STATUS_SEALED = STATUS_NO_JUMP | STATUS_NO_HAMMER | STATUS_NO_HAND | STATUS_NO_ITEMS,

    /* what an ITEM_KIND_CURE item ends, besides a timed STATUS_WEIGHT */
    STATUS_CURABLE = STATUS_POISONED | STATUS_POW_DOWN | STATUS_DEF_DOWN | STATUS_SPEED_DOWN | STATUS_DOWN |
        STATUS_SEALED
};

/* the STATUS_NO_* bits: jump, hammer, hand (as in World.soloAttacks) and items */
#define STATUS_SEALED_SHIFT 12

/* The turns the statuses of ActorPart.status have left, and three flags. The fields are plain `unsigned` and
 * are compared with unsigned constants: that way the compiler tests them in place (docs/matching.md). */
struct ActorPartTurns
{
    unsigned poison : 3; /* STATUS_POISON_SHORT; 0 with STATUS_POISON */
    unsigned pow    : 3; /* STATUS_POW */
    unsigned def    : 3; /* STATUS_DEF */
    unsigned speed  : 3; /* STATUS_SPEED */
    unsigned down   : 3; /* STATUS_NO_TURN */
    unsigned weight : 3; /* STATUS_WEIGHT; 0 when it comes from the worn gear */
    unsigned sealed : 3; /* STATUS_SEALED */

    unsigned statusEnds  : 1; /* a task plays the end of a status (status_end_down, status_end_poison) */
    unsigned frontCached : 1; /* frontSprite is set */
    unsigned dropState   : 2; /* not 0: the item drop roll is done */
    unsigned unused25    : 7;
};

/* A battler, one of gWorld->slots: a hero or a part of an enemy. Its own object is body; more objects
 * (Actor.part points back here) can belong to it. */
struct ActorPart
{
    struct ActorPart *link; /* ring of the parts of a multi-part enemy */
    struct Sprite *sprite;  /* the sprite it owns (body.sprite points to it while it is in play) */
    struct Actor body;

    s32 homeX; /* where place_part_in_slot put it, 8.8; it goes back there after an action */
    s32 homeY;
    s32 homeZ;
    struct PartSetup *setup;
    u32 turnScript; /* enemies: PartTemplate.turnScript */

    s16 id; /* PART_ID_MARIO, PART_ID_LUIGI or an index in gPartTemplates */
    u8 fillerEE[0xF0 - 0xEE];
    struct PartTemplate *template; /* enemies: their copy of it (BattleWork.templates) */
    u8 slot;                       /* its index in gWorld->slots */
    s8 level;

    s16 hp; /* 0 once the actor is finished (thunder_adv_blasted_land stops it then) */
    s16 maxHp;
    s16 shownHp; /* what the counter on the screen shows while it rolls (hp_panel_draw) */
    s16 bp;
    s16 maxBp;
    s16 shownBp;

    s16 pow;
    s16 def;
    s16 speed;
    s16 stache;   /* enemies: half the sum of both heroes' values up to its level */
    u16 powScale; /* 8.8 multipliers set by STATUS_POW, STATUS_DEF */
    u16 defScale;
    u16 turnCount; /* turns it has had */

    struct ActorPartAttackFlags attackFlags;
    struct ActorPartBattleFlags battleFlags;
    u8 shakeFrame; /* frames into gDownShakeSteps, the shaking of STATUS_DOWN */

    /* a byte for the routines of the enemy: a phase or a count its objects share, or what it stole
     * (popple_steal_touch: 0x80 | item, 0xFF nothing) */
    u8 enemyState;
    s32 damageScale;            /* 8.8 multiplier on the damage dealt, used only above 1.0 */
    struct Sprite *frontSprite; /* what is drawn in front of the rest of it (enemy_front_sprite) */
    u16 speedScale;             /* 8.8 multiplier set by STATUS_SPEED */
    u16 status;                 /* enum BattleStatus */
    struct ActorPartTurns turns;

    /* 8.8 damage multiplier for the next hit only; a pair shot sets it to 0x100 - 51 per hit */
    u16 onceScale;
    u16 markTimer; /* its status mark (status_marks_update): frames until the next picture */
    s8 markFrame;
    s8 statMark;  /* which of the raised and lowered stats (STATUS_STATS) is shown, -1: none */
    u8 hadStatus; /* set with each new status; nothing reads it */

    /* heroes: enum GearEffect of the worn badge, trousers and accessory, 0 for none */
    u8 gearEffect[3];
    u8 filler12E[0x130 - 0x12E];
};

/* The home position in whole pixels: the arguments x, y and z of a call */
#define HOME_PX(part) TO_PIXELS((part)->homeX), TO_PIXELS((part)->homeY), TO_PIXELS((part)->homeZ)

#endif /* GUARD_STRUCT_ACTOR_PART_H */
