#ifndef GUARD_STRUCT_BATTLE_OWNER_H
#define GUARD_STRUCT_BATTLE_OWNER_H

#include "global.h"

struct BattleObj;

/* Task node that drives battle command-slot motion, status ring updates and voice messages. */
struct BattleOwner
{
    u8 filler0[0x4];
    void (*state)(struct BattleOwner *);
    struct BattleObj *obj;
    u8 filler0C[0x10 - 0x0C];
    u16 progress;
    s16 startY;
    s16 startX;
    u16 timer;
    u16 flag18;
};

#endif /* GUARD_STRUCT_BATTLE_OWNER_H */
