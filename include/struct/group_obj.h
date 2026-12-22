#ifndef GUARD_STRUCT_GROUP_OBJ_H
#define GUARD_STRUCT_GROUP_OBJ_H

#include "global.h"

struct Sprite;

/* The 0x68-byte object the tween groups and the minigames are built from, kept in an ObjList
   (unk4/unk8 link it): the sprite at unk10 (obj_create_sprite_10), the position at unk18-unk20
   (obj_set_fields_18) and the script at unk44, read at unk48. BigObj (0x6C bytes) starts with it. */
struct GroupObj
{
    u32 unk0;
    struct GroupObj *unk4;
    struct GroupObj *unk8;
    const void *unkC;
    struct Sprite *sprite;
    void *unk14;
    s32 unk18;
    s32 unk1C;
    s32 unk20;
    s32 unk24;
    s32 unk28;
    s32 unk2C;
    s32 unk30;
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    u32 unk40;
    const s16 *script; /* what obj_script_step runs, NULL: nothing */
    u16 scriptPos; /* the next word of it */
    u16 unk4A;
    u16 unk4C;
    u16 unk4E;
    u16 unk50;
    u16 unk52;
    u16 unk54;
    u16 unk56;
    u16 unk58;
    u16 unk5A;
    u32 jumpPeak;  /* height offset at the top of the arc (1/256 px) */
    /* (half the arc's length)^2 * 256 / its height: unk3C = peak -/+ t^2 * 65536 / jumpCurve */
    u32 jumpCurve;
    void *unk64;
};

#endif // GUARD_STRUCT_GROUP_OBJ_H
