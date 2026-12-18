#ifndef GUARD_STRUCT_SCRIPT_SLOT_H
#define GUARD_STRUCT_SCRIPT_SLOT_H

#include "global.h"

/* A 0x100-byte script slot record (owner->unk2C + 0x700 + slot * 0x100). */
struct ScriptSlot
{
    u8 filler0[0xA0];
    u16 unkA0;
    u8 fillerA2[0xFD - 0xA2];
    u8 unkFD;
    u8 fillerFE[0x100 - 0xFE];
};

#endif /* GUARD_STRUCT_SCRIPT_SLOT_H */
