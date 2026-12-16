#ifndef GUARD_STRUCT_FRAME_OBJ_H
#define GUARD_STRUCT_FRAME_OBJ_H

#include "global.h"

struct FrameObj
{
    u8 filler0[0x4 - 0x0];
    u32 callback;
    struct FramePose *pose;
    struct FrameRec *rec;
    u16 delay;
    u8 filler12[0x18 - 0x12];
    u16 zero18;
    u8 filler1A[0x28 - 0x1A];
    u8 *data;
    u8 filler2C[0x44 - 0x2C];
    s8 unk44; /* frame box, scaled from the row */
    s8 unk45;
    s8 unk46;
    s8 unk47;
    s8 unk48;
    s8 unk49;
    u8 filler4A[0x76 - 0x4A];
    u8 flags76;
    u8 filler77;
};

#endif // GUARD_STRUCT_FRAME_OBJ_H
