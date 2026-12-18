#ifndef GUARD_STRUCT_TRANS_OBJ_H
#define GUARD_STRUCT_TRANS_OBJ_H

#include "global.h"

struct ObjCore;
struct Pos16;
struct Sprite;
struct SubObj;

/* An object of the transition scenes (transition_scene.c, transition_states.c): a sprite moving
 * with speed and acceleration, stepped by its behavior class; slot34..slot40 hold what the
 * behavior needs. */
struct TransObj
{
    struct Sprite *sprite;
    s32 posX;
    s32 posY;
    s32 prevX;
    s32 prevY;
    s16 speedX;
    u8 filler16[2];
    s16 speedY;
    u8 unk1A;     /* set to 1 (speed down) or 2 (speed up) by obj_add_speed_y */
    u8 unk1B;     /* timer, set to 100 by obj_add_speed_y */
    u16 unk1C;    /* acceleration X per frame */
    u8 filler1E[2];
    u16 unk20;    /* acceleration Y per frame */
    u8 filler22[2];
    u8 state;
    u8 kind; /* PlacementRecord.kind: the object pool lookups (pool_find_kind1_2) match objects by it */
    u8 unk26;
    /* copied from the InitRecord by obj_init_from_record, used by obj_create_sprite:
     * [0] sprite bank, [3] sprite id (0xFF: none), [4] animation, [5] the sprite's unk0E,
     * [6] the 2-bit value put in all four fields of the sprite's unk1F; [1], [2] unknown */
    u8 filler27[0x2E - 0x27];
    u8 flags2E; /* bit 0: near the screen */
    u8 filler2F;
    const void *behavior;
    union
    {
        struct TransObj *child;
        struct Sprite *sprite;
        struct
        {
            s16 kind;
            u16 unk36;
        } pair;
    } slot34;
    union
    {
        u16 half;
        s32 word;
        struct TransObj *child;
    } slot38;
    union
    {
        u16 half;
        s32 word;
        struct TransObj *child;
        struct Sprite *sprite;
    } slot3C;
    union
    {
        u16 half;
        struct TransObj *child;
        struct Sprite *sprite;
        struct Pos16 *pos;
    } slot40;
    s32 unk44;
};

/* View of a transition scene object used by transition_states.c and scene_setup.c (same 0x48-byte
 * layout as struct TransObj). */
struct TransView
{
    struct ObjCore *core;
    s32 unk04;
    s32 unk08;
    s32 unk0C;
    s32 unk10;
    s16 unk14;
    u8 filler16[2];
    s16 unk18;
    u8 filler1A[2];
    u16 unk1C;
    u8 filler1E[6];
    u8 unk24;
    u8 unk25;               /* PlacementRecord.kind */
    u8 unk26;
    u8 filler27;
    u8 unk28;
    u8 unk29;
    u8 filler2A[0x2E - 0x2A];
    u8 flags2E;             /* bit 0: near the screen */
    u8 filler2F;
    const void *unk30;      /* class table (gClassE280, gClassE2c0, ... or struct ChildTable *) */
    u16 unk34;
    u16 unk36;
    u32 unk38;
    struct TransView *unk3C;
    struct SubObj *unk40;   /* sub-sprite object from create_obj_de4, released on reset */
    s32 unk44;
};

#endif // GUARD_STRUCT_TRANS_OBJ_H
