#ifndef GUARD_STRUCT_SPRITE_H
#define GUARD_STRUCT_SPRITE_H

#include "global.h"

struct Sprite
{
    u16 unk00; /* screen x */
    s16 y; /* screen y */
    u16 unk04;
    u16 unk06;
    u32 unk8;
    u16 unkC;
    u16 unkE;
    u8 filler10;
    u8 unk11; /* bit 6: flipped horizontally */
    u8 flags; /* bits 1-2: play mode, bit 3: the animation has ended */
    u8 filler13;
    u16 unk14;
    u16 key16;
    u8 filler18[0x1E - 0x18];
    u8 b1E;
    u8 unk1F; /* attribute byte: the four 2-bit priorities (Prio4Bits) */
    u8 unk20; /* animation speed, 0x10 = normal */
    u8 unk21; /* current animation (set by obj_load_record) */
    u8 filler22;
    u8 unk23;
    u8 filler24[0x2A - 0x24];
    s16 unk2A;
    s16 unk2C;
};

#endif // GUARD_STRUCT_SPRITE_H
