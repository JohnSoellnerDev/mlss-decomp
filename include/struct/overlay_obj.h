#ifndef GUARD_STRUCT_OVERLAY_OBJ_H
#define GUARD_STRUCT_OVERLAY_OBJ_H

#include "global.h"

/* One choice of a Game Over style (gStyleRecordPtrs[style], 16 bytes each). */
struct OverlayChoice
{
    u8 filler0[4];
    u16 lo4 : 6;                    /* 0x04 */
    u16 area : 9;                   /* text id for area_table_lookup_081240AC */
    u16 hi4 : 1;
    u8 filler6[4];
    u8 flagsA;                      /* 0x0A: bit 1 = the last choice */
    u8 fillerB;
    u8 **text;                      /* 0x0C: one per language */
};

/* OverlaySprite.flags12 as bits */
struct OverlaySpriteFlags12Bits
{
    u8 unused0 : 4;
    u8 b4 : 1;
    u8 unused5 : 3;
} __attribute__((packed));

union OverlaySpriteFlags12Byte
{
    u8 byte;
    struct OverlaySpriteFlags12Bits bits;
} __attribute__((packed));

/* A sprite of the Game Over screen (create_obj_de4). */
struct OverlaySprite
{
    u16 x;                          /* 0x00 */
    u16 y;                          /* 0x02 */
    u8 filler4[0x11 - 4];
    u8 lo11 : 6;                    /* 0x11 */
    u8 flipH : 1;
    u8 flipV : 1;
    union OverlaySpriteFlags12Byte flags12;                     /* 0x12 */
    u8 filler13[0x1F - 0x13];
    u8 q0 : 2;                      /* 0x1F */
    u8 q1 : 2;
    u8 q2 : 2;
    u8 q3 : 2;
    u8 filler20;
    u8 anim21;                      /* 0x21 */
};

/* The Game Over screen; overlay_update and overlay_free are in scene/scene_overlay.c. */
struct OverlayObj
{
    u8 state; /* 0x00 */
    u8 filler1[0x14 - 0x1];
    void *owner14; /* 0x14 */
    void *vtable; /* 0x18 */
    u16 timer1C; /* 0x1C */
    u8 filler1E[0x20 - 0x1E];
    void *heap20; /* 0x20 */
    void *tiles24; /* 0x24: heap20 aligned to 32 bytes */
    void *heap28; /* 0x28 */
    void *heap2C; /* 0x2C: the text voice */
    void *task30; /* 0x30 */

    union
    {
        u8 byte;

        struct
        {
            u8 hasSave : 1;
            u8 notFirst : 1; /* a choice other than the first is selected */
            u8 rest : 6;
        } __attribute__((packed)) bits;
    } __attribute__((packed)) flags34; /* 0x34 */

    u8 style35; /* 0x35 */
    s8 sel36; /* 0x36: selected choice */
    u8 selMin37; /* 0x37 */
    u8 selMax38; /* 0x38 */
    u8 unk39[4]; /* 0x39 */
    u8 filler3D[0x40 - 0x3D];
    u8 *save40; /* 0x40: the save slot in use, or NULL */
    struct OverlaySprite *cursor44; /* 0x44 */
    struct OverlaySprite *sprites48[4];
    struct OverlaySprite *sprites58[4];
};

#endif // GUARD_STRUCT_OVERLAY_OBJ_H
