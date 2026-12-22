#ifndef GUARD_STRUCT_SPRITE_H
#define GUARD_STRUCT_SPRITE_H

#include "global.h"

/* Sprite.flags: the animation has reached its end (SpriteFlagsBits.animDone) */
#define SPRITE_ANIM_DONE 0x08

/* Sprite.flags as bits */
struct SpriteFlagsBits
{
    u8 unused0 : 1;
    u8 mode : 2; /* at the animation's end: 0 loop, 1 hold the last frame, 2 stop */
    u8 animDone : 1; /* set when the animation has reached its end */
    u8 hold : 1; /* freezes the animation on its current frame */
    u8 refresh : 1; /* queued for a sprite refresh (OBJ_FLAG_REFRESH) */
    u8 tiles : 2; /* 0, or gSys.oamSwap + 1 once the tile data is in place (obj_load_record) */
} __attribute__((packed));

union SpriteFlagsByte
{
    u8 byte;
    struct SpriteFlagsBits bits;
} __attribute__((packed));

/* Sprite.unk10 as bits (obj_list_pass_0a8c also reads it with the next byte as a halfword: bits 6-9
 * the count of palette slots used) */
struct SpriteUnk10Bits
{
    u8 b0 : 1;
    u8 pal : 5; /* OBJ palette slot */
    u8 unused6 : 2;
} __attribute__((packed));

union SpriteUnk10Byte
{
    u8 byte;
    struct SpriteUnk10Bits bits;
} __attribute__((packed));

/* Sprite.mirror as bits */
struct SpriteFlipBits
{
    u8 unused0 : 2;
    u8 mode : 2;
    u8 bit4 : 1;
    u8 tableBit : 1; /* bit 7 of byte 6 of the record table (obj_load_record) */
    u8 flip : 1; /* flipped horizontally */
    u8 vflip : 1; /* flipped vertically */
} __attribute__((packed));

union SpriteFlipByte
{
    u8 byte;
    struct SpriteFlipBits bits;
} __attribute__((packed));

/* Sprite.flags13 as bits */
struct SpriteFlags13Bits
{
    u8 slots : 2; /* 0, or gSys.oamSwap + 1 when the palette and tile slots were filled */
    u8 ownsBlock48 : 1; /* the sprite allocated block48 itself (OBJ_OWNS_BLOCK48) */
    u8 ownsBlock44 : 1; /* the sprite allocated block44 itself (OBJ_OWNS_BLOCK44) */
    u8 palette : 4;
} __attribute__((packed));

union SpriteFlags13Byte
{
    u8 byte;
    struct SpriteFlags13Bits bits;
} __attribute__((packed));

/* Sprite.unk1F as bits: the four 2-bit priorities */
struct SpritePrioBits
{
    u8 prio0 : 2;
    u8 prio1 : 2;
    u8 prio2 : 2;
    u8 prio3 : 2;
} __attribute__((packed));

union SpritePrioByte
{
    u8 byte;
    struct SpritePrioBits bits;
} __attribute__((packed));

/* Sprite.b1E as bits */
struct SpriteBankBits
{
    u8 tileBank : 4; /* bank of the tile data */
    u8 partBank : 4; /* bank of the parts */
} __attribute__((packed));

union SpriteBankByte
{
    u8 byte;
    struct SpriteBankBits bits;
} __attribute__((packed));

/* Sprite.flags29 as bits */
struct SpriteFlags29Bits
{
    u8 unused0 : 1;
    u8 bit1 : 1;
    u8 sharesRange : 1; /* shares another sprite's tile range (obj_list_pass_0a8c) */
    u8 sharesPal : 1; /* shares another sprite's palette */
    u8 unused4 : 1;
    u8 bit5 : 1;
    u8 unused6 : 2;
} __attribute__((packed));

union SpriteFlags29Byte
{
    u8 byte;
    struct SpriteFlags29Bits bits;
} __attribute__((packed));

/* A sprite: one 0x6C-byte entry of the object list (gObjLists), made by create_obj_de4: its screen
 * position and affine values, tiles and palette slots, animation, OAM nodes and list links. */
struct Sprite
{
    s16 x; /* screen x */
    s16 y; /* screen y */
    s16 unk04; /* the four affine values, 0x100 = 1.0 (create_obj_de4) */
    s16 scale; /* 0x100 is normal size */
    s16 unk08;
    s16 unk0A;
    s16 rotation;
    u16 unkE;
    union SpriteUnk10Byte unk10;
    union SpriteFlipByte mirror;
    union SpriteFlagsByte flags;
    union SpriteFlags13Byte flags13;
    u16 slotMask;
    u16 key16;
    u16 unk18;
    u16 unk1A;
    u16 unk1C;
    union SpriteBankByte b1E;
    union SpritePrioByte unk1F; /* attribute byte */
    s8 animSpeed; /* 0x10 = normal */
    u8 anim; /* current animation (set by obj_load_record) */
    u8 unk22;
    u8 frame; /* current frame of the animation */
    u8 unk24;
    u8 unk25;
    u8 byte26;
    u8 byte27;
    u8 byte28;
    union SpriteFlags29Byte flags29;
    s16 unk2A;
    s16 unk2C;
    u16 rangeStart;
    u16 rangeLen;
    u8 filler32[0x34 - 0x32];
    struct OamNode *ring;
    u8 *unk38;
    u8 *table3C;
    u8 *result40;
    u8 *block44;
    u32 *block48;
    u8 *block4C;
    u8 *block50;
    u16 *unk54;
    u8 *unk58;
    void (*callback5C)(); /* called by sprite_step_e6a0 with the sprite and data60 */
    s32 data60;
    struct Sprite *prev;
    struct Sprite *next;
    u8 filler6C[0xBA - 0x6C];
    u16 unkBA;
};

#endif // GUARD_STRUCT_SPRITE_H
