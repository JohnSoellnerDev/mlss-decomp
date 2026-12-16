#ifndef GUARD_STRUCT_ACTION_RECORD_H
#define GUARD_STRUCT_ACTION_RECORD_H

#include "global.h"

struct ActionRecord
{
    u8 filler0[0x11 - 0x0];
    u8 unk11;
    u8 flags;
    u8 filler13[0x16 - 0x13];
    u16 unk16;
    u8 filler18[0x1E - 0x18];
    u8 unk1E;
    u8 filler1F;
    u8 display;
    u8 unk21;
    u8 filler22;
    u8 unk23;
};

#endif // GUARD_STRUCT_ACTION_RECORD_H
