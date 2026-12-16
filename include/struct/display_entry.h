#ifndef GUARD_STRUCT_DISPLAY_ENTRY_H
#define GUARD_STRUCT_DISPLAY_ENTRY_H

#include "global.h"

struct DisplayEntry
{
    u8 filler0[0x4 - 0x0];
    void (*state)(struct DisplayEntry *);
    void *data;
    struct DisplaySub *sub;
    u16 unk10;
    u16 unk12;
    u16 unk14;
    u16 unk16;
    u16 mode18;
    u8 filler1A[0x1C - 0x1A];
};

#endif // GUARD_STRUCT_DISPLAY_ENTRY_H
