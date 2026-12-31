#ifndef GUARD_SCRIPT_BATTLE_SCRIPT_H
#define GUARD_SCRIPT_BATTLE_SCRIPT_H

#include "global.h"

struct BattleScript;
struct BattleThread;
struct Emotes;

/* Arguments of BattleScript::cmd_start_slot_script. */
struct SlotStartCmd
{
    /* bit 0: this script waits for the slot's; bit 1: the slot's script is at pc, else it is what comes up
     * to pc and this script goes on there; bit 2: it is queued if the slot's thread runs one */
    s32 mode;
    s32 slot;
    s32 pc;
};

#endif /* GUARD_SCRIPT_BATTLE_SCRIPT_H */
