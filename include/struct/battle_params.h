#ifndef GUARD_STRUCT_BATTLE_PARAMS_H
#define GUARD_STRUCT_BATTLE_PARAMS_H

#include "global.h"

enum BattleResult
{
    BATTLE_WON = 0,
    BATTLE_FLED = 1,
    BATTLE_LOST = 2
};

/* What a battle is started with (effect_start gets the room's copy), and its result */
struct BattleParams
{
    u16 battle; /* entry of gTaskPickTable */
    u8 background;
    s8 music; /* > 0: a song, -1: the usual one (owner_wait_entry) */
    u8 opening; /* 0-5: what happens before the first turn (task_state_machine) */
    u8 result : 2; /* enum BattleResult */
    u8 party : 2; /* 0, 1: both heroes, 2: only Mario, 3: only Luigi */
    u8 luigiLeads : 1; /* the opening is Luigi's */
    u8 unused5 : 3;
    u16 scriptValue; /* script command 0x8D; 0xFFFE at the start */
    u16 nextBattle; /* the battle to go on with, 0xFFFF: none */
    u16 fadeColour;
};

#endif // GUARD_STRUCT_BATTLE_PARAMS_H
