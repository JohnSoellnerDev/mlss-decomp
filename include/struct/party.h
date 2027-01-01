#ifndef GUARD_STRUCT_PARTY_H
#define GUARD_STRUCT_PARTY_H

#include "global.h"

/* A bro's stats in gParty (0x3C bytes each; 0: Mario, 1: Luigi). The first of each
 * pair is the bro's own value, the second the one in effect with the worn gear. */
struct BroStats
{
    u32 brosLevels; /* 2 bits per bros attack: the level picked last (World.brosLevels) */
    u32 exp     : 24;
    u32 unused7 : 2; /* Luigi starts with 3 */

    /* the bros attacks, 6 bits per kind (jump, hammer, hand): the hero can use it, */
    u32 brosJump   : 6;
    u32 brosHammer : 6;
    u32 brosHand   : 6;

    /* there is a hint about its advanced form (enum BrosAdvance), */
    u32 hintJump   : 6;
    u32 hintHammer : 6;
    u32 hintHand   : 6;

    /* the hero knows the advanced form */
    u32 advancedJump   : 6;
    u32 advancedHammer : 6;
    u32 advancedHand   : 6;

    u16 hp; /* never above maxHp */
    u16 maxHpBase;
    u16 maxHp;
    u16 bp; /* never above maxBp */
    u16 maxBpBase;
    u16 maxBp;

    u16 powBase;
    u16 pow;
    u16 speedBase;
    u16 speed;
    u16 defBase;
    u16 def;
    u16 stacheBase;
    u16 stache;

    u16 jumpScale;            /* ActorPart.damageScale for jumps and bros attacks */
    u16 hammerScale;          /* the same for hammer blows */
    u8 filler2E[0x30 - 0x2E]; /* unknown */

    u8 level;

    /* worn gear: badge (gBadgeTable row, or GEAR_NONE), trousers (gPantsTable row), accessory
     * (gAccessoryTable row) */
    u8 gear[3];
    u8 gearStat[5];           /* what the worn gear does (enum WornStat): GearRow.stat1 or stat2 */
    u8 unused39[0x3C - 0x39]; /* not padding: gBrosStartStats has values here */
};

/* BroStats.gearStat */
enum WornStat
{
    WORN_BADGE_STAT,
    WORN_BADGE_EFFECT,
    WORN_PANTS_STAT,
    WORN_PANTS_EFFECT,
    WORN_ACCESSORY_EFFECT
};

/* BroStats.gear: what a bro wears, or GEAR_NONE */
#define WORN_BADGE     0
#define WORN_PANTS     1
#define WORN_ACCESSORY 2
#define GEAR_NONE      0xFF

#define STAT_MAX  999
#define LEVEL_MAX 99

/* One level of gLevelExpTable (99 per bro, 12 bytes): the stat gains of reaching it and the
   experience the next level needs. */
enum LevelStat
{
    LEVEL_HP,
    LEVEL_BP,
    LEVEL_POW,
    LEVEL_SPEED,
    LEVEL_STACHE,
    LEVEL_DEF
};

struct LevelExp
{
    u8 inc[6];     /* by enum LevelStat */
    u32 exp : 24;  /* the experience the next level needs */
    u8 filler9[3]; /* the rows are 0xC bytes; a packed struct has to spell that out */
} __attribute__((packed, aligned(2)));

/* A bro's sprite in the party block (gParty + 0x78, two of them; gPartySpriteRecs points at them) */
struct PartySpriteRec
{
    u16 spriteId; /* bits 12-15: the bank, bits 0-11: the number in it */
    u8 anim;      /* with the direction worked in (sprite_dir_anim) */
    u8 frame;
    u8 otherFace;      /* the menus show the other picture of his face */
    u8 flipped    : 1; /* the sprite faces the other way */
    u8 upsideDown : 1; /* never set */
    u8 rest       : 6;
};

/* index into gParty->bros */
#define PARTY_MARIO 0
#define PARTY_LUIGI 1

/* How much of each kind gParty has room for */
#define ITEM_COUNT      32
#define BEAN_COUNT      8
#define KEY_ITEM_BYTES  8 /* one bit per key item */
#define BADGE_COUNT     56
#define PANTS_COUNT     56
#define ACCESSORY_COUNT 16

/* gParty: the two bros' records, the coins and how many of each item and gear row they carry
 * (worn gear included), with the order the gear rows were got in (party_init, party_give). */
struct Party
{
    BroStats bros[2];

    PartySpriteRec sprites[2];   /* gPartySpriteRecs points at them */
    u16 coins;                   /* 9999 max */
    u8 items[ITEM_COUNT];        /* per gItemTable entry: the amount carried (99 max, or ITEM_NEVER_HAD) */
    u8 beans[BEAN_COUNT];        /* per gBeanTable entry (99 max, or ITEM_NEVER_HAD) */
    u8 keyItems[KEY_ITEM_BYTES]; /* one bit per GOODS_KEY_ITEM */
    u8 badgeCount[BADGE_COUNT];  /* per gBadgeTable row (9 max, or ITEM_NEVER_HAD) */
    u8 pantsCount[PANTS_COUNT];  /* per gPantsTable row */
    u8 accessoryCount[ACCESSORY_COUNT]; /* per gAccessoryTable row */

    u8 badgeOrder[BADGE_COUNT]; /* the gBadgeTable rows in the order they were got (GEAR_NONE: none yet) */
    u8 pantsOrder[PANTS_COUNT]; /* the gPantsTable rows in that order (the bros' worn rows first) */
    u8 accessoryOrder[ACCESSORY_COUNT]; /* the gAccessoryTable rows in that order */
};

#define MAX_COINS 9999
#define MAX_GEAR  9 /* of one kind */
#define MAX_ITEMS 99

extern Party *gParty; /* the party block: the bros' records, money, items and gear */

/* the two sprite records in the party block (gParty->sprites) */
extern PartySpriteRec *gPartySpriteRecs;
extern LevelExp gLevelExpTable[2][99];

#endif /* GUARD_STRUCT_PARTY_H */
