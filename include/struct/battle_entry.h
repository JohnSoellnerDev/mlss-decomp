#ifndef GUARD_STRUCT_BATTLE_ENTRY_H
#define GUARD_STRUCT_BATTLE_ENTRY_H

#include "global.h"

/* An enemy of a battle; its place comes from gRomMotionTable */
struct BattleEnemy
{
    u16 id; /* index in gPartTemplates */
    u8 later : 1; /* not there at the start */
    s8 gfx : 3; /* which of World.partGfx has its graphics (negative: none) */
    u8 ring : 2; /* not 0: belongs together with the others that have the same number (ActorPart.link) */
    u8 : 2;
    u8 filler3;
};

/* BattleEntry.flags */
#define BATTLE_CHANCE 0x7F /* in percent; else it is one of the next entries */
#define BATTLE_NO_FLEE 0x80

/* An entry of gTaskPickTable: a battle */
struct BattleEntry
{
    u8 flags; /* BATTLE_CHANCE, BATTLE_NO_FLEE */
    u8 layout; /* row of gRomMotionTable */
    u8 gfxSizes; /* entry of gTaskPickMaskTable */
    s8 background; /* <= 0: the one of the room (gEffectIndexTable) */
    u32 script;
    struct BattleEnemy enemies[6];
};

/* An entry of gTaskPickMaskTable: the room for the graphics of the up to three kinds of enemies, in tiles */
struct BattleGfxSizes
{
    u32 size0 : 10;
    u32 size1 : 10;
    u32 size2 : 10;
    u32 : 2;
};

/* The place of an enemy on the battle field (gRomMotionTable) */
struct MotionEntry
{
    s32 x : 10;
    s32 y : 10;
    s32 z : 10;
    u32 flag : 1;
    u32 bit31 : 1;
};

#endif // GUARD_STRUCT_BATTLE_ENTRY_H
