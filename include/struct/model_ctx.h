#ifndef GUARD_STRUCT_MODEL_CTX_H
#define GUARD_STRUCT_MODEL_CTX_H

#include "global.h"

struct ModelCtx
{
    u8 filler0[0x8 - 0x0];
    u16 unk8;
    u8 fillerA[0xC - 0xA];
    u16 cells[16]; /* owner of each OBJ palette: 0xFFFF free, 0x1FFF lent to place_layer_tile */
    u8 filler2C[0x30 - 0x2C];
    struct SpriteEnt *list30;
    u32 unk34;
    u32 model;
    u8 *list3C;
};

#endif // GUARD_STRUCT_MODEL_CTX_H
