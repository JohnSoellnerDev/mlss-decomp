#ifndef GUARD_STRUCT_MODEL_CTX_H
#define GUARD_STRUCT_MODEL_CTX_H

#include "global.h"

struct ModelCtx
{
    u8 filler0[0x8 - 0x0];
    u16 unk8;
    u8 fillerA[0x28 - 0xA];
    u16 unk28;
    u16 unk2A;
    u8 filler2C[0x30 - 0x2C];
    struct SpriteEnt *list30;
    u32 unk34;
    u32 model;
    u8 *list3C;
};

#endif // GUARD_STRUCT_MODEL_CTX_H
