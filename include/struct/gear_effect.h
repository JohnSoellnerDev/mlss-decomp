#ifndef GUARD_STRUCT_GEAR_EFFECT_H
#define GUARD_STRUCT_GEAR_EFFECT_H

/* What a piece of gear does besides raising a stat, in the order of the texts of gTileInfoTbl. ActorPart.gearEffect
 * holds these numbers; GearRow.stat1 / stat2, Gear8Row.stat and BroStats.gearStat hold them less 1 (or a GEAR_STAT_*, or
 * 0xFF for none). */
enum GearEffect
{
    /* badges, ActorPart.gearEffect[0] */
    GEAR_EFFECT_COUNTER = 1,     /* stronger counterattacks */
    GEAR_EFFECT_SPINY_JUMP = 2,  /* jumping on spiked enemies hurts them, twice as much */
    GEAR_EFFECT_BP_REGEN = 3,    /* some BP back every turn */
    GEAR_EFFECT_HEAL_JUMP = 4,   /* the solo attack heals */
    GEAR_EFFECT_HEAL_HAMMER = 5,
    GEAR_EFFECT_HEAL_HAND = 6,
    GEAR_EFFECT_LUCKY_HITS = 7,
    GEAR_EFFECT_POW_UP = 8,      /* starts the battle with raised POW */
    GEAR_EFFECT_MUSHROOM_POW = 9, /* the more Mushrooms carried, the more damage */
    GEAR_EFFECT_ITEM_GRAB = 0xA, /* enemies drop more items */
    /* trousers, gearEffect[1] */
    GEAR_EFFECT_HP_REGEN = 0xB,
    GEAR_EFFECT_AFTER_MARIO = 0xC,  /* Luigi's turn comes right after Mario's */
    GEAR_EFFECT_BEFORE_MARIO = 0xD,
    GEAR_EFFECT_FIRST = 0xE,        /* always the first turn */
    GEAR_EFFECT_POISON_DODGE_30 = 0xF,
    GEAR_EFFECT_DOWN_DODGE_30 = 0x10,
    GEAR_EFFECT_POISON_DODGE_60 = 0x11,
    GEAR_EFFECT_DOWN_DODGE_60 = 0x12,
    GEAR_EFFECT_LIGHT = 0x13,         /* always under STATUS_LIGHT */
    GEAR_EFFECT_HEAVY = 0x14,         /* always under STATUS_HEAVY */
    GEAR_EFFECT_RANDOM_WEIGHT = 0x15, /* light, heavy or normal, rolled every turn */
    GEAR_EFFECT_DEF_UP = 0x16,        /* starts the battle with raised DEF */
    GEAR_EFFECT_WIN_MUSHROOM = 0x17,  /* a Mushroom after every battle */
    GEAR_EFFECT_MUSHROOM_HEAL = 0x18,
    GEAR_EFFECT_MUSHROOM_LUCK = 0x19, /* the more Mushrooms carried, the more lucky hits */
    /* accessories, gearEffect[2] */
    GEAR_EFFECT_DOUBLE_COINS = 0x1A,
    GEAR_EFFECT_DOUBLE_EXP = 0x1B,    /* when no HP were lost */
    GEAR_EFFECT_FLOAT_JUMP = 0x1C,    /* holding the button floats in a defending jump */
    GEAR_EFFECT_DOUBLE_DAMAGE = 0x1D, /* dealt and taken */
    GEAR_EFFECT_HAMMER_GRIP = 0x1E,   /* the hammer's head never falls off when defending */
    GEAR_EFFECT_DOUBLE_STACHE = 0x1F,
    GEAR_EFFECT_RARE_ITEMS = 0x20
};

/* The other values of GearRow.stat1 / stat2 and BroStats.gearStat: the stat the gear raises */
#define GEAR_STAT_MAX_HP 100
#define GEAR_STAT_MAX_BP 101
#define GEAR_STAT_POW 102
#define GEAR_STAT_DEF 103

#endif // GUARD_STRUCT_GEAR_EFFECT_H
