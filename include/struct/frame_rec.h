#ifndef GUARD_STRUCT_FRAME_REC_H
#define GUARD_STRUCT_FRAME_REC_H

#include "global.h"

/* One frame of a picture-archive animation (start_obj_frame). */
struct FrameRec
{
    u8 flags;
    u8 filler1;
    s16 index; /* gTileHalfTable entry of its tiles; its palette follows */
    u16 delay; /* frames it stays on screen */
    u8 filler6[0x1C - 0x6];
};

#endif // GUARD_STRUCT_FRAME_REC_H
