#ifndef GUARD_STRUCT_ITEMS_H
#define GUARD_STRUCT_ITEMS_H

#include "global.h"

enum ItemKind
{
    ITEM_KIND_HEAL_HP = 1,
    ITEM_KIND_CURE = 2,   /* ends every status */
    ITEM_KIND_REVIVE = 3, /* only on a bro with 0 HP */
    ITEM_KIND_RAISE_MAX_HP = 4,
    ITEM_KIND_RAISE_SPEED = 5,
    ITEM_KIND_RAISE_STACHE = 6,
    ITEM_KIND_RAISE_MAX_BP = 7,
    ITEM_KIND_RAISE_POW = 8,
    ITEM_KIND_RAISE_DEF = 9,
    ITEM_KIND_RAISE_CHOSEN = 10, /* raises the stat the player picks (kind 4 + stat) */

    ITEM_KIND_HEAL_BP = 11,
    ITEM_KIND_HEAL_HP_BP = 12,
    ITEM_KIND_BATTLE_POW = 13, /* raises a stat for a while in battle (status_change_pow, */
    ITEM_KIND_BATTLE_DEF = 14  /* status_change_def) */
};

/* ItemEntry.amount: a part of the bro's maximum, rounded up, instead of points (points_restored) */
#define ITEM_AMOUNT_QUARTER 0xFFFD
#define ITEM_AMOUNT_HALF    0xFFFE
#define ITEM_AMOUNT_FULL    0xFFFF

/* Where an item is of use (ItemEntry.flags) */
#define ITEM_IN_FIELD  1
#define ITEM_IN_BATTLE 2
#define ITEM_ANYWHERE  (ITEM_IN_FIELD | ITEM_IN_BATTLE)

/* An entry of gItemTable; names: per language, its texts (name, description) */
struct ItemEntry
{
    u8 kind;     /* enum ItemKind */
    u8 shopIcon; /* its icon among the shop's tiles */
    u8 icon;     /* its icon among the bag's tiles */
    u8 rateClass;
    u8 flags;              /* ITEM_IN_FIELD, ITEM_IN_BATTLE */
    u8 forBoth;            /* both bros get it */
    u8 filler6[0x8 - 0x6]; /* unknown */

    u16 amount; /* how much it restores or raises, or ITEM_AMOUNT_QUARTER, ... */
    u16 price;
    u8 ***names;
};

/* What party_give can give: the kinds of numbers that stand for something to get (kind << 7 | id) */
enum Goods
{
    GOODS_BADGE = 1,
    GOODS_PANTS = 2,
    GOODS_BEAN = 3,
    GOODS_ITEM = 4,
    GOODS_KEY_ITEM = 5,
    GOODS_ACCESSORY = 6,
    GOODS_COINS = 8,
    GOODS_5_COINS = 9,
    GOODS_10_COINS = 12
};

#define GOODS_ROW_MASK 0x7F /* the id below the kind */

/* Rows of gItemTable (Party.items) */
#define ITEM_MUSHROOM       0
#define ITEM_SUPER_MUSHROOM 1
#define ITEM_ULTRA_MUSHROOM 2
#define ITEM_MAX_MUSHROOM   3
#define ITEM_NUTS           4 /* the nuts heal both bros */
#define ITEM_MAX_NUTS       7

/* The counts of Party (items, beans, gear): the bros have none, and have not had one yet */
#define ITEM_NEVER_HAD 0xFF

/* The end of a list of items */
#define ITEM_NONE 0xFF

/* What the bros carry: the lists of the items page and of item_list_fill */
enum Bag
{
    BAG_ITEMS,
    BAG_KEY_ITEMS,
    BAG_BEANS,
    BAGS
};

/* Whom an item can be used on (item_find_target) besides Mario (0) and Luigi (1) */
#define ITEM_TARGET_BOTH   0xFD
#define ITEM_TARGET_EITHER 0xFE
#define ITEM_TARGET_NONE   0xFF

/* The kinds of gear as the menus list them */
enum GearList
{
    GEAR_PANTS,       /* gPantsTable */
    GEAR_BADGES,      /* gBadgeTable */
    GEAR_ACCESSORIES, /* gAccessoryTable */
    GEAR_LISTS
};

/* gearList of a menu: the list is open */
#define GEAR_LIST_OPEN  0x80
#define GEAR_INDEX_MASK 0x7F /* the rest: enum GearList */

/* What a piece of gear does besides raising a stat, in the order of the texts of gGearEffectTexts.
 * ActorPart.gearEffect holds these numbers; GearRow.stat1 / stat2, AccessoryRow.stat and BroStats.gearStat
 * hold them less 1 (or a GEAR_STAT_*, also for none). */
enum GearEffect
{
    /* badges, ActorPart.gearEffect[WORN_BADGE] */
    GEAR_EFFECT_COUNTER = 1,    /* stronger counterattacks */
    GEAR_EFFECT_SPINY_JUMP = 2, /* jumping on spiked enemies hurts them, twice as much */
    GEAR_EFFECT_BP_REGEN = 3,   /* some BP back every turn */
    GEAR_EFFECT_HEAL_JUMP = 4,  /* the solo attack heals */
    GEAR_EFFECT_HEAL_HAMMER = 5,
    GEAR_EFFECT_HEAL_HAND = 6,
    GEAR_EFFECT_LUCKY_HITS = 7,
    GEAR_EFFECT_POW_UP = 8,       /* starts the battle with raised POW */
    GEAR_EFFECT_MUSHROOM_POW = 9, /* the more Mushrooms carried, the more damage */
    GEAR_EFFECT_ITEM_GRAB = 0xA,  /* enemies drop more items */

    /* trousers, gearEffect[WORN_PANTS] */
    GEAR_EFFECT_HP_REGEN = 0xB,
    GEAR_EFFECT_AFTER_MARIO = 0xC, /* Luigi's turn comes right after Mario's */
    GEAR_EFFECT_BEFORE_MARIO = 0xD,
    GEAR_EFFECT_FIRST = 0xE, /* always the first turn */
    GEAR_EFFECT_POISON_DODGE_30 = 0xF,
    GEAR_EFFECT_DOWN_DODGE_30 = 0x10,
    GEAR_EFFECT_POISON_DODGE_60 = 0x11,
    GEAR_EFFECT_DOWN_DODGE_60 = 0x12,

    GEAR_EFFECT_LIGHT = 0x13,         /* always under STATUS_LIGHT */
    GEAR_EFFECT_HEAVY = 0x14,         /* always under STATUS_HEAVY */
    GEAR_EFFECT_RANDOM_WEIGHT = 0x15, /* light, heavy or normal, rolled every turn */

    GEAR_EFFECT_DEF_UP = 0x16,       /* starts the battle with raised DEF */
    GEAR_EFFECT_WIN_MUSHROOM = 0x17, /* a Mushroom after every battle */
    GEAR_EFFECT_MUSHROOM_HEAL = 0x18,
    GEAR_EFFECT_MUSHROOM_LUCK = 0x19, /* the more Mushrooms carried, the more lucky hits */

    /* accessories, gearEffect[WORN_ACCESSORY] */
    GEAR_EFFECT_DOUBLE_COINS = 0x1A,
    GEAR_EFFECT_DOUBLE_EXP = 0x1B,    /* when no HP were lost */
    GEAR_EFFECT_FLOAT_JUMP = 0x1C,    /* holding the button floats in a defending jump */
    GEAR_EFFECT_DOUBLE_DAMAGE = 0x1D, /* dealt and taken */
    GEAR_EFFECT_HAMMER_GRIP = 0x1E,   /* the hammer's head never falls off when defending */
    GEAR_EFFECT_DOUBLE_STACHE = 0x1F,
    GEAR_EFFECT_RARE_ITEMS = 0x20
};

/* The other values of GearRow.stat1 / stat2 and BroStats.gearStat: the stat the gear raises */
#define GEAR_STAT_NONE   0xFF
#define GEAR_STAT_MAX_HP 100
#define GEAR_STAT_MAX_BP 101
#define GEAR_STAT_POW    102
#define GEAR_STAT_DEF    103

/* GearRow.wearers */
#define WEARER_MARIO 1
#define WEARER_LUIGI 2
#define WEARERS_BOTH (WEARER_MARIO | WEARER_LUIGI)

/* A row of gPantsTable and gBadgeTable (20 bytes): the stats of the gear's two bonuses and its icon
 * tile offset. */
struct GearRow
{
    u8 ***names; /* per language: name, description */
    u16 price;
    u8 stat1; /* GEAR_STAT_*: the stat of the first bonus */
    u16 amount1;

    u8 stat2; /* the same of the second bonus, or an enum GearEffect - 1 (a row of gGearEffectTexts) */
    u16 amount2;
    u8 rateClass;
    u8 fillerF[0x11 - 0xF]; /* unknown */

    u8 wearers; /* WEARER_* */
};

/* A row of gAccessoryTable (8 bytes): an accessory. */
struct AccessoryRow
{
    u8 ***names;
    u8 stat; /* enum GearEffect - 1 */
};

/* gKeyItemTable: 0xC bytes per entry kind */
struct KeyItemEntry
{
    u8 ***names; /* per language: name, description */
    u16 sprite;
    u16 unused6; /* not padding: the ROM has values here */
    u32 anim;
};

/* What the menus say about a bonus of a piece of gear (enum GearEffect counts the rows) */
struct GearEffectText
{
    u8 ***names;
    u8 icon;
    u8 unused5; /* not padding: the ROM has values here */
};

extern ItemEntry gItemTable[];
extern KeyItemEntry gKeyItemTable[];
extern KeyItemEntry gBeanTable[];
extern GearRow gBadgeTable[];
extern GearRow gPantsTable[];
extern AccessoryRow gAccessoryTable[];
extern GearEffectText gGearEffectTexts[];
extern u16 gItemEffects[];
extern u16 gItemSpriteList[];

#endif /* GUARD_STRUCT_ITEMS_H */
