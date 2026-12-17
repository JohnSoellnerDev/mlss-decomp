#ifndef GUARD_POINT1_OBJ_H
#define GUARD_POINT1_OBJ_H

#include "global.h"
#include "struct/point1_local.h"
#include "struct/point1_obj.h"

/* the sprite an effect object draws */
struct ObjRecord
{
    u8 filler0[4];
    u16 unk4;           /* sprite scale x, 8.8 fixed point (0x100 = normal size) */
    u16 unk6;           /* sprite scale y */
    u8 filler8[4];
    u16 unkC;           /* sprite rotation angle, 8.8 in 1/256 turns */
    u8 filler10[0x34 - 0x10];
    u32 model;          /* first OAM node of the sprite's parts */
};


/* Point1Obj.flags: the object faces left, so x offsets and angles are mirrored. */
#define POINT1_OBJ_MIRRORED 0x80


struct ModelCtx
{
    u8 filler0[0x38];
    u32 model;
};

extern struct ModelCtx *gModelCtx;

u32 block_flag_byte(struct ObjRecord *rec);
void oam_list_rows_b(u32 model, u32 h);
void offset_words_camera(s32 *x, s32 *y, s32 *z, u32 w);
void oam_place_points(u32 *slot, u32 h, s32 x, s32 y, s32 z, u32 a, u32 b);

#endif // GUARD_POINT1_OBJ_H
