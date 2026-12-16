#ifndef GUARD_STRUCT_ENTITY_H
#define GUARD_STRUCT_ENTITY_H

#include "global.h"

struct Entity
{
    u8 filler0[0x2 - 0x0];
    u8 byte2;
    u8 filler3[0xC - 0x3];
    s32 unkC; /* x, 24.8 fixed point */
    s32 unk10; /* y, 24.8 fixed point */
    s32 unk14; /* z = unk14 + unk18, 24.8 fixed point */
    s32 unk18;
    u8 filler1C[0x20 - 0x1C];
    void *tile20;
    u8 byte24;
    u8 unk25;
    u8 flags26;
    u8 filler27[0x34 - 0x27];
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x54 - 0x44];
    u8 unk54;
    u8 filler55[0xF8 - 0x55];
    u16 unkF8;
    u8 fillerFA[0x130 - 0xFA];
    u8 unk130;
    u8 unk131;
    u8 filler132[0x134 - 0x132];
    u16 unk134;
    u8 unk136;
    u8 unk137;
    u8 filler138[0x146 - 0x138];
    u16 unk146[8]; /* quad coordinates, set by set_quad_coords (four x/y pairs) */
    u8 filler156[0x198 - 0x156];
    void *unk198;
    u8 filler19C[0x1B0 - 0x19C];
    u32 unk1B0;
    u32 unk1B4;
    u8 filler1B8[0x1D6 - 0x1B8];
    u8 unk1D6;
    u8 filler1D7[0x20C - 0x1D7];
    u8 unk20C;
    u8 unk20D;
    u8 filler20E;
    u8 unk20F;
    u8 filler210[0x214 - 0x210];
    u8 unk214;
    u8 unk215;
    u8 filler216[0x218 - 0x216];
    u16 unk218;
    u8 filler21A[0x21C - 0x21A];
    u16 unk21C;
    u8 filler21E[0x24C - 0x21E];
    s32 unk24C;
    u8 filler250[0x25C - 0x250];
    s32 unk25C;
    u8 filler260[0x270 - 0x260];
    u16 unk270;
    u8 filler272[0x282 - 0x272];
    u8 width;
    u8 unk283; /* height in pixels above its position (place_list_text puts text above it) */
    u8 filler284[0x290 - 0x284];
    void *layer290;
    struct SubObj *sub294;
    u8 filler298[0x2B6 - 0x298];
    u8 unk2B6;
    u8 filler2B7[0x2F4 - 0x2B7];
    u32 unk2F4;
    u16 unk2F8;
    u8 filler2FA[0x338 - 0x2FA];
    u8 *unk338;
    u8 unk33C;
    u8 filler33D[0x344 - 0x33D];
    struct Entity *link344;
};

#endif // GUARD_STRUCT_ENTITY_H
