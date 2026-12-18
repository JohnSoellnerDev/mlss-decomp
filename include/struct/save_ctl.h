#ifndef GUARD_STRUCT_SAVE_CTL_H
#define GUARD_STRUCT_SAVE_CTL_H

#include "global.h"

/* gSaveSlotCtl: save/session state bits. */
struct SaveCtl
{
    u8 serial : 1; /* the serial buffers (var, flag and anim blocks) are allocated */
    u16 bit1 : 1; /* the game was loaded from a save */
    u16 slot : 2; /* selected save slot */
    u8 rest : 4;
    u8 filler1;
};

/* gSaveSlotCtl, read as a whole word or by its bits */
union SaveSlotCtl
{
    u32 word;
    struct SaveCtl bits;
};

#endif // GUARD_STRUCT_SAVE_CTL_H
