#ifndef GUARD_STRUCT_IRIS_OBJ_H
#define GUARD_STRUCT_IRIS_OBJ_H

#include "global.h"

/* Iris/table object (scene_setup.c, transition_states.c). */
struct IrisObj
{
    void *rows;
    s32 posX;
    s32 posY;
    s32 x;
    s32 y;
    s32 z;

    union
    {
        u16 vy;
        s32 dz;
    } field18;

    u16 count;
    u8 filler1E[0x20 - 0x1E];
    u16 unk20;
    u8 filler22[0x24 - 0x22];
    u8 unk24;
    u8 filler25[0x28 - 0x25];

    union
    {
        void *sub28;

        struct
        {
            u8 halfW;
            u8 halfH;
        } half;
    } field28;

    u16 flags;
    u8 filler2E[0x30 - 0x2E];

    union
    {
        void *behavior;
        s32 radius;
    } field30;

    s32 base;
    s32 value;
    s32 steps;
    s32 unk40;
};

#endif // GUARD_STRUCT_IRIS_OBJ_H
