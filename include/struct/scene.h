#ifndef GUARD_STRUCT_SCENE_H
#define GUARD_STRUCT_SCENE_H

#include "global.h"

struct Scene
{
    u8 filler0[0x34 - 0x0];
    struct Owner *entry;
    struct LinkObj *main;
    u8 filler3C[0x40 - 0x3C];

    union ScenePos
    {
        s32 x;      /* left edge the link objects stop at */
        u16 scroll; /* menu scroll position */
    } pos40;

    u8 filler44[0x54 - 0x44];
    void (*cb54)(struct LinkObj *);
    u8 filler58[0x5C - 0x58];
    void (*cb5C)(struct LinkObj *);
    u8 filler60[0x7E - 0x60];
    u8 unk7E;
    u8 unk7F;
    u8 filler80[0xA4 - 0x80];
    s32 copyA4;
    s32 copyA8;
    s32 copyAC;
    u8 fillerB0[0xD8 - 0xB0];
    s32 x;
    s32 y;
    s32 z;
    u8 fillerE4[0xEC - 0xE4];
    u16 slot;
    u8 fillerEE[0xF6 - 0xEE];
    s16 unkF6;
    u8 fillerF8[0x113 - 0xF8];
    u8 mode;
};

#endif // GUARD_STRUCT_SCENE_H
