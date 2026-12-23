#ifndef GUARD_STRUCT_ACTOR_PART_H
#define GUARD_STRUCT_ACTOR_PART_H

#include "global.h"
#include "struct/actor.h"
#include "struct/items.h"
#include "struct/part_template.h"

/* ActorPart.id of the two heroes: the bitwise NOT of their index in gParty. An enemy's id is its index
 * in gPartTemplates. */
#define PART_ID_MARIO -1
#define PART_ID_LUIGI -2

/* The heroes' own sprites (sprite_set_action). Luigi's are Mario's + 0x2F for the attacks. */
enum HeroSprite
{
    SPRITE_MARIO = 0x2000,
    SPRITE_MARIO_LOOK = 0x2001, /* turns to the other bro */
    SPRITE_MARIO_REST = 0x2002,
    SPRITE_MARIO_STAND = 0x2003,
    SPRITE_MARIO_STUMBLE = 0x2004,
    SPRITE_LUIGI_STUMBLE = 0x2005,
    SPRITE_LUIGI_BURNT = 0x2009,
    SPRITE_MARIO_ITEM = 0x2022,
    SPRITE_MARIO_REVIVE = 0x2023,
    SPRITE_MARIO_HAMMER = 0x2024,
    SPRITE_MARIO_DODGE_HAMMER = 0x2025,
    SPRITE_MARIO_HAND = 0x2026,
    SPRITE_MARIO_FLEE = 0x2027,
    SPRITE_MARIO_DOWN = 0x2028,
    SPRITE_MARIO_TRIPPED = 0x2029,
    SPRITE_MARIO_CURED = 0x202B,
    SPRITE_MARIO_GET_READY = 0x202F,
    SPRITE_MARIO_SPLASH = 0x2030, /* the Bros. Attacks */
    SPRITE_MARIO_BOUNCE = 0x2031,
    SPRITE_MARIO_SWING = 0x2032,
    SPRITE_MARIO_CHOPPER = 0x2033,
    SPRITE_MARIO_KNOCKBACK = 0x2034,
    SPRITE_MARIO_CYCLONE = 0x2035,
    SPRITE_MARIO_FIRE = 0x2036,
    SPRITE_MARIO_THUNDER = 0x2037,
    SPRITE_MARIO_HINT = 0x2038, /* tells or learns about an advanced form */
    SPRITE_MARIO_KO = 0x2039, /* also: cheers after he helped the other one up */
    SPRITE_MARIO_CARRIES = 0x203A, /* with the other bro on his back */
    SPRITE_MARIO_ON_BACK = 0x203B,

    SPRITE_LUIGI = 0x204D,
    SPRITE_LUIGI_LOOK = 0x204E,
    SPRITE_LUIGI_REST = 0x204F,
    SPRITE_LUIGI_STAND = 0x2050,
    SPRITE_LUIGI_ITEM = 0x2051,
    SPRITE_LUIGI_REVIVE = 0x2052,
    SPRITE_LUIGI_HAMMER = 0x2053,
    SPRITE_LUIGI_DODGE_HAMMER = 0x2054,
    SPRITE_LUIGI_HAND = 0x2055,
    SPRITE_LUIGI_FLEE = 0x2056,
    SPRITE_LUIGI_DOWN = 0x2057,
    SPRITE_LUIGI_TRIPPED = 0x2058,
    SPRITE_LUIGI_CURED = 0x205A,
    SPRITE_LUIGI_GET_READY = 0x205E,
    SPRITE_LUIGI_SPLASH = 0x205F,
    SPRITE_LUIGI_BOUNCE = 0x2060,
    SPRITE_LUIGI_SWING = 0x2061,
    SPRITE_LUIGI_CHOPPER = 0x2062,
    SPRITE_LUIGI_KNOCKBACK = 0x2063,
    SPRITE_LUIGI_CYCLONE = 0x2064,
    SPRITE_LUIGI_FIRE = 0x2065,
    SPRITE_LUIGI_THUNDER = 0x2066,
    SPRITE_LUIGI_HINT = 0x2067,
    SPRITE_LUIGI_KO = 0x2068,
    SPRITE_LUIGI_CARRIES = 0x2069,
    SPRITE_LUIGI_ON_BACK = 0x206A,

    SPRITE_COIN = 0x2089, /* lost while they flee */
    SPRITE_FLAME = 0x208A, /* over Mario's hand */
    SPRITE_SPARK = 0x208B, /* over Luigi's hand */
    SPRITE_MUSHROOM = 0x208C,
    SPRITE_DRINK = 0x208D,
    SPRITE_FIRE_BALL = 0x2092,
    SPRITE_SWING_MARKER = 0x2093, /* over the enemy Luigi would hit */
    SPRITE_THUNDER_GLOW = 0x2095 /* around the charged Luigi, with the same actions as he */
};

/* Actions of SPRITE_MARIO and SPRITE_LUIGI */
enum HeroAction
{
    HERO_STAND = 0,
    HERO_WIND_UP = 4, /* crouches before a jump */
    HERO_JUMP = 5,
    HERO_FALL = 6,
    HERO_LAND = 8
};

/* ActorPart.attackFlags as bits */
struct ActorPartAttackFlagsBits
{
    u8 attack : 5; /* entry of template->attacks it was attached to last (enemy_start_attack) */
    u8 untargetable : 1; /* can't be picked as a target */
    u8 flip : 1; /* the sprite is mirrored (place_part_in_slot) */
    u8 hadTurn : 1; /* has had its turn in this round (turn_next_battler) */
} __attribute__((packed));

union ActorPartAttackFlagsByte
{
    u8 byte;
    struct ActorPartAttackFlagsBits bits;
} __attribute__((packed));

/* ActorPart.battleFlags as bits */
struct ActorPartBattleFlagsBits
{
    u8 goingDown : 1; /* defeated, on its way out */
    u8 staysUp : 1; /* a hit that would defeat it doesn't stop it yet */
    u8 locked : 1; /* taking part in a Bros action */
    u8 bit3 : 1;
    u8 unused4 : 4;
} __attribute__((packed));

union ActorPartBattleFlagsByte
{
    u8 byte;
    struct ActorPartBattleFlagsBits bits;
} __attribute__((packed));

/* The statuses a battler is under (ActorPart.status); status_inflict inflicts them. Poison replaces poison,
 * raised and lowered replace each other, heavy and light cancel out. */
enum BattleStatus
{
    STATUS_POISON_SHORT = 0x0001, /* 2 to 6 HP lost a turn, for three turns */
    STATUS_POISON = 0x0002, /* 4 to 12 HP lost a turn, until it is cured */
    STATUS_POW_UP = 0x0004, /* powScale */
    STATUS_POW_DOWN = 0x0008,
    STATUS_DEF_UP = 0x0010, /* defScale */
    STATUS_DEF_DOWN = 0x0020,
    STATUS_SPEED_UP = 0x0040, /* speedScale */
    STATUS_SPEED_DOWN = 0x0080,
    STATUS_DOWN = 0x0100, /* its turns are skipped, for one or two turns */
    STATUS_TRIPPED = 0x0200, /* the same for the next turn only, bros only */
    STATUS_HEAVY =
        0x0400, /* heavy gravity, for a bro: Red Peppers, some trousers. The bros attacks run at another speed */
    STATUS_LIGHT = 0x0800, /* light gravity: Green Peppers, some trousers */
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

#define STATUS_SEALED_SHIFT \
    12 /* the STATUS_NO_* bits: jump, hammer, hand (as in World.soloAttacks) and items */

/* The turns the statuses of ActorPart.status have left, and three flags */
struct ActorPartTurns
{
    u32 poison : 3; /* STATUS_POISON_SHORT; 0 with STATUS_POISON */
    u32 pow : 3; /* STATUS_POW */
    u32 def : 3; /* STATUS_DEF */
    u32 speed : 3; /* STATUS_SPEED */
    u32 down : 3; /* STATUS_NO_TURN */
    u32 weight : 3; /* STATUS_WEIGHT; 0 when it comes from the worn gear */
    u32 sealed : 3; /* STATUS_SEALED */
    u32 statusEnds : 1; /* a task plays the end of a status (status_end_down, status_end_poison) */
    u32 poseCached : 1; /* lowestPose is set */
    u32 dropState : 2; /* not 0: the item drop roll is done */
    u32 unused25 : 7;
};

#define TURNS_WEIGHT 0x38000 /* ActorPartTurns.weight in the word */

#define TURNS_HI_DROP 0x180 /* ActorPartTurnsHi.dropState */

/* the first three bytes of ActorPart.turns */
struct ActorPartTurnsByte0
{
    u8 poison : 3;
    u8 pow : 3;
    u8 defLo : 2;
} __attribute__((packed));

union ActorPartTurnsByte0Byte
{
    u8 byte;
    struct ActorPartTurnsByte0 bits;
} __attribute__((packed));

struct ActorPartTurnsByte1
{
    u8 defHi : 1;
    u8 speed : 3;
    u8 down : 3;
    u8 weightLo : 1;
} __attribute__((packed));

union ActorPartTurnsByte1Byte
{
    u8 byte;
    struct ActorPartTurnsByte1 bits;
} __attribute__((packed));

struct ActorPartTurnFlags
{
    u8 weightHi : 2;
    u8 sealed : 3;
    u8 statusEnds : 1;
    u8 poseCached : 1;
    u8 dropStateLo : 1;
} __attribute__((packed));

union ActorPartTurnFlagsByte
{
    u8 byte;
    struct ActorPartTurnFlags bits;
} __attribute__((packed));

/* the upper half of ActorPart.turns */
struct ActorPartTurnsHi
{
    u16 other : 7;
    u16 dropState : 2;
    u16 unused9 : 7;
} __attribute__((packed));

union ActorPartTurnsHiHalf
{
    s16 half;
    struct ActorPartTurnsHi bits;
} __attribute__((packed));

union ActorPartTurnsWord
{
    u32 word;
    struct ActorPartTurns bits;

    struct
    {
        u16 lo;
        union ActorPartTurnsHiHalf hi;
    } half;

    struct
    {
        union ActorPartTurnsByte0Byte byte0;
        union ActorPartTurnsByte1Byte byte1;
        union ActorPartTurnFlagsByte flags;
        u8 byte3;
    } b;
};

/* A battler, one of gWorld->slots: a hero or a part of an enemy. Its own object is body; more objects
 * (Actor.part points back here) can belong to it. */
struct ActorPart
{
    struct ActorPart *link; /* ring of the parts of a multi-part enemy */
    struct Sprite *sprite; /* the sprite it owns (body.sprite points to it while it is in play) */
    struct Actor body;
    s32 homeX; /* where place_part_in_slot put it, 8.8; it goes back there after an action */
    s32 homeY;
    s32 homeZ;
    struct PartSetup *setup;
    u32 turnScript; /* enemies: PartTemplate.turnScript */
    s16 id; /* PART_ID_MARIO, PART_ID_LUIGI or an index in gPartTemplates */
    u8 fillerEE[0xF0 - 0xEE];
    struct PartTemplate *template; /* enemies: their copy of it (BattleWork.templates) */
    u8 slot; /* its index in gWorld->slots */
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
    s16 stache; /* enemies: half the sum of both heroes' values up to its level */
    u16 powScale; /* 8.8 multipliers set by STATUS_POW, STATUS_DEF */
    u16 defScale;
    u16 turnCount; /* turns it has had */
    union ActorPartAttackFlagsByte attackFlags;
    union ActorPartBattleFlagsByte battleFlags;
    u8 shakeFrame; /* frames into gDownShakeSteps, the shaking of STATUS_DOWN */
    /* a byte for the routines of the enemy: a phase or a count its objects share, or what it stole
     * (popple_steal_touch: 0x80 | item, 0xFF nothing) */
    u8 enemyState;
    s32 damageScale; /* 8.8 multiplier on the damage dealt, used only above 1.0 */
    struct Sprite *lowestPose; /* the sprite of the ring drawn lowest (enemy_front_sprite) */
    u16 speedScale; /* 8.8 multiplier set by STATUS_SPEED */
    u16 status; /* enum BattleStatus */
    union ActorPartTurnsWord turns;
    u16 onceScale; /* 8.8 damage multiplier for the next hit only; a pair shot sets it to 0x100 - 51 per hit */
    u16 markTimer; /* its status mark (status_marks_update): frames until the next picture */
    s8 markFrame;
    s8 statMark; /* which of the raised and lowered stats (STATUS_STATS) is shown, -1: none */
    u8 hadStatus; /* set with each new status; nothing reads it */
    /* heroes: enum GearEffect of the worn badge, trousers and accessory, 0 for none */
    u8 gearEffect[3];
    u8 filler12E[0x130 - 0x12E];
};

/* The home position in whole pixels: the arguments x, y and z of a call */
#define HOME_PX(part) (part)->homeX / 0x100, (part)->homeY / 0x100, (part)->homeZ / 0x100

#endif /* GUARD_STRUCT_ACTOR_PART_H */
