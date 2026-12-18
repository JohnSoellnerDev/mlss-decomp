#ifndef GUARD_STRUCT_BATTLE_PANEL_H
#define GUARD_STRUCT_BATTLE_PANEL_H

#include "global.h"

/* Task or raster-line node used by battle status panels, slot markers and window slides. */
struct BattlePanel
{
    u8 filler0[0x4 - 0x0];
    void *unk4;
    void *unk8;
    struct BattlePanel *unkC;
    u16 unk10;
    u16 unk12;
    u16 unk14;
    u16 unk16;
    u16 unk18;
};

#endif /* GUARD_STRUCT_BATTLE_PANEL_H */
