#ifndef GUARD_STRUCT_BRO_STATS_H
#define GUARD_STRUCT_BRO_STATS_H

#include "global.h"

/* a bit field that may cross into the next word */
#define PACKED __attribute__((packed))

/* A bro's stats in gParty (0x3C bytes each; 0: Mario, 1: Luigi). The first of each
 * pair is the bro's own value, the second the one in effect with the worn gear. */
struct BroStats
{
    u32 brosLevels; /* 2 bits per bros attack: the level picked last (World.brosLevels) */
    u32 exp : 24;
    u32 : 2;
    /* the bros attacks, 6 bits per kind (jump, hammer, hand): the hero can use it, */
    u32 brosJump : 6 PACKED;
    u32 brosHammer : 6 PACKED;
    u32 brosHand : 6 PACKED;
    /* there is a hint about its advanced form (enum BrosAdvance), */
    u32 hintJump : 6 PACKED;
    u32 hintHammer : 6 PACKED;
    u32 hintHand : 6 PACKED;
    /* the hero knows the advanced form */
    u32 advancedJump : 6 PACKED;
    u32 advancedHammer : 6 PACKED;
    u32 advancedHand : 6 PACKED;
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
    u16 jumpScale;   /* ActorPart.damageScale for jumps and bros attacks */
    u16 hammerScale; /* the same for hammer blows */
    u8 filler2E[0x30 - 0x2E];
    u8 level;
    /* worn gear: badge (gRowTableC row, or 0xFF), trousers (gRowTable row), accessory (gRowTable8 row) */
    u8 gear[3];
    u8 gearStat
        [5]; /* what the worn gear does, as in GearRow.stat1 / stat2: badge's two, trousers' two, accessory's */
    u8 filler39[0x3C - 0x39];
};

#endif // GUARD_STRUCT_BRO_STATS_H
