#ifndef GUARD_STRUCT_SPRITE_H
#define GUARD_STRUCT_SPRITE_H

#include "global.h"

/* Sprite.flags as bits */
struct SpriteFlagsBits
{
    u8 unused0 : 1;
    u8 mode : 2; /* play mode */
    u8 animDone : 1; /* the animation has played out */
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 unused6 : 2;
} __attribute__((packed));

union SpriteFlagsByte
{
    u8 byte;
    struct SpriteFlagsBits bits;
} __attribute__((packed));

struct Sprite
{
    u16 x; /* screen x */
    s16 y; /* screen y */
    u16 unk04;
    u16 scale; /* 0x100 is normal size */
    u32 unk8;
    u16 rotation;
    u16 unkE;
    u8 filler10;
    u8 mirror; /* bit 6: flipped horizontally */
    union SpriteFlagsByte flags;
    u8 filler13;
    u16 unk14;
    u16 key16;
    u8 filler18[0x1E - 0x18];
    u8 b1E;
    u8 unk1F; /* attribute byte: the four 2-bit priorities (Prio4Bits) */
    u8 animSpeed; /* 0x10 = normal */
    u8 anim; /* current animation (set by obj_load_record) */
    u8 filler22;
    u8 frame; /* current frame of the animation */
    u8 filler24[0x29 - 0x24];
    u8 flags29;
    s16 unk2A;
    s16 unk2C;
    u8 filler2E[0x34 - 0x2E];
    struct MarkerNode *ring;
    u8 filler38[0x5C - 0x38];
    void (*callback5C)();
    void *data60;
    u8 filler64[0xBA - 0x64];
    u16 unkBA;
};

#endif // GUARD_STRUCT_SPRITE_H
