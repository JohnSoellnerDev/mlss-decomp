#ifndef GUARD_STRUCT_TRANS_OBJ_H
#define GUARD_STRUCT_TRANS_OBJ_H

#include "global.h"

struct Pos16;
struct Sprite;
struct SubObj;

/* An object of the transition scenes (transition_scene.c, transition_states.c, scene_setup.c): a
 * sprite moving with speed and acceleration, stepped by its behavior class; slot34..slot40 hold
 * what the behavior needs. */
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
     * spriteBank/spriteId (0xFF: none)/anim/byte2C (sprite's unk0E)/byte2D (the 2-bit value put
     * in all four fields of the sprite's unk1F); width/height are the collision box */
    u8 spriteBank;
    u8 width;
    u8 height;
    u8 spriteId;
    u8 anim;
    u8 byte2C;
    u8 byte2D;
    u8 flags2E; /* bit 0: near the screen */
    u8 filler2F;
    const void *behavior; /* class table (gClassE280, gClassE2c0, ... or struct ChildTable *) */

    union
    {
        struct TransObj *child;
        struct Sprite *sprite;
        s32 word;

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
        struct Sprite *sprite;
    } slot38;

    union
    {
        u16 half;
        s32 word;
        struct TransObj *child;
        struct Sprite *sprite;

        struct
        {
            u16 lo;
            u16 hi;
        } pair;
    } slot3C;

    union
    {
        u16 half;
        struct TransObj *child;
        struct Sprite *sprite;
        struct SubObj *sub; /* sub-sprite object from create_obj_de4, released on reset */
        struct Pos16 *pos;

        struct
        {
            u8 unk40;
            u8 unk41;
            u8 unk42;
            u8 unk43;
        } bytes;
    } slot40;

    s32 unk44;
};

#endif // GUARD_STRUCT_TRANS_OBJ_H
