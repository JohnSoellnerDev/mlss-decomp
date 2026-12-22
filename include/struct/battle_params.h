#ifndef GUARD_STRUCT_BATTLE_PARAMS_H
#define GUARD_STRUCT_BATTLE_PARAMS_H

#include "global.h"

enum BattleResult
{
    BATTLE_WON = 0,
    BATTLE_FLED = 1,
    BATTLE_LOST = 2
};

/* How the bro met the enemy a battle starts with (BattleParams.opening) */
enum BattleStart
{
    BATTLE_START_TOUCH,
    BATTLE_START_STOMP, /* he jumped on it */
    BATTLE_START_HAMMER, /* he hit it with the hammer */
    BATTLE_START_SPIKED, /* he jumped on an enemy with spikes */
    BATTLE_START_CAUGHT, /* it ran into the bro behind, or attacked */
    BATTLE_START_SPIKE_GEAR /* he jumped on an enemy with spikes but wears the gear for it */
};

/* What a battle is started with (effect_start gets the room's copy), and its result */
struct BattleParams
{
    u16 battle; /* entry of gTaskPickTable */
    u8 background;
    s8 music; /* > 0: a song, -1: the usual one (owner_wait_entry) */
    u8 opening; /* enum BattleStart */
    u8 result : 2; /* enum BattleResult */
    u8 party : 2; /* 0, 1: both heroes, 2: only Mario, 3: only Luigi */
    u8 luigiLeads : 1; /* the opening is Luigi's */
    u8 unused5 : 3;
    s16 menu; /* menu to open when it is over, -2: none */
    u16 nextBattle; /* the battle to go on with, 0xFFFF: none */
    u16 fadeColour;
};

#endif // GUARD_STRUCT_BATTLE_PARAMS_H
