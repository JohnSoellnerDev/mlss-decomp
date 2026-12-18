#ifndef GUARD_STRUCT_CT_AUX_H
#define GUARD_STRUCT_CT_AUX_H

#include "global.h"

struct CtAux
{
    u8 filler0[0x4 - 0x0];
    u16 unk4;
    u16 unk6;
    u8 filler8[0x12 - 0x8];
    u8 flags12;
    u8 filler13[0x16 - 0x13];
    u16 kind16;
};

#endif // GUARD_STRUCT_CT_AUX_H
