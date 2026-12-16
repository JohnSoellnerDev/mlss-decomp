#ifndef GUARD_STRUCT_FIELD_SUB_H
#define GUARD_STRUCT_FIELD_SUB_H

#include "global.h"

/* the sprite drawn for a FieldObj; scales are 8.8 fixed point */
struct FieldSub
{
    s16 posX;
    s16 posY;
    u16 scaleX; /* sprite scale, applied before the rotation */
    u16 scaleY;
    u16 postScaleX; /* screen scale, applied after the rotation */
    u16 postScaleY;
    u16 rotation; /* high byte: angle 0-255 */
    u16 depth;
    u8 filler10;
    u8 unk11;
    u8 unk12;
    u8 count13;
    u16 mask14;
    u16 unk16; /* sprite entry index in its bank */
    u8 filler18[0x1C - 0x18];
    u16 unk1C;
    u8 unk1E; /* bits 0-3: sprite bank (gTableEntryRows) */
    u8 unk1F;
    u8 unk20;
    u8 unk21;
    u8 unk22;
    u8 unk23;
    u8 filler24[0x28 - 0x24];
    u16 unk28; /* struct SubBits28 */
    u16 unk2A;
    u16 unk2C;
    u8 filler2E[0x48 - 0x2E];
    u8 *gfx48; /* graphics; +4: the packed tiles */
};

#endif // GUARD_STRUCT_FIELD_SUB_H
