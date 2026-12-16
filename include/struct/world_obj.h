#ifndef GUARD_STRUCT_WORLD_OBJ_H
#define GUARD_STRUCT_WORLD_OBJ_H

#include "global.h"

struct WorldObj
{
    struct WorldObj *next;
    u8 filler4[0x8 - 0x4];
    u8 *sprite8;
    u8 fillerC[0x18 - 0xC];
    s32 x18;
    u8 filler1C[0x28 - 0x1C];
    struct WorldObj *anim28;
    u8 filler2C[0x34 - 0x2C];
    struct HeroActor *target34;
    u8 filler38[0x40 - 0x38];
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    u32 state4C;
    u8 filler50[0x54 - 0x50];
    u32 unk54;
    u8 filler58[0x76 - 0x58];
    u8 mode76;
    u8 flags77;
    u8 flags78;
    u8 flags79;
    u16 unk7A;
    u8 filler7C[0x7E - 0x7C];
    u8 ctrl7E;
    u8 flags7F;
    u32 handle80;
    u32 unk84;
    u32 unk88;
    u32 unk8C;
    u8 filler90[0x92 - 0x90];
    u16 unk92;
    u32 unk94;
    u32 unk98;
    u8 filler9C[0xAE - 0x9C];
    u16 unkAE;
    u16 unkB0;
    u16 unkB2;
    u32 unkB4;
    u8 fillerB8[0xD8 - 0xB8];
    s32 xD8;
    u8 fillerDC[0xE4 - 0xDC];
    s8 *offsets;
    u8 fillerE8[0xEC - 0xE8];
    s16 animIndex;
    u8 fillerEE[0xF0 - 0xEE];
    const struct PartTemplate *partF0; /* an enemy's gPartTemplates entry */
    u8 unkF4;
    u8 fillerF5;
    u16 hp;
    s16 maxHp;
    u8 fillerFA[0xFC - 0xFA];
    u16 unkFC;
    u8 fillerFE[0x110 - 0xFE];
    u8 flags110;
    u8 filler111[0x11E - 0x111];
    u16 bits11E;
    u8 filler120[0x122 - 0x120];
    u16 flags122;
    u8 filler124[0x12B - 0x124];
    u8 mode12B;
    u8 unk12C;
    u8 unk12D;
    u8 filler12E[0x130 - 0x12E];
};

#endif // GUARD_STRUCT_WORLD_OBJ_H
