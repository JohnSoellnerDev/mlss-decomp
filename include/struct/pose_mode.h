#ifndef GUARD_STRUCT_POSE_MODE_H
#define GUARD_STRUCT_POSE_MODE_H

#include "global.h"

struct PoseMode
{
    u8 filler0[0x12 - 0x0];
    u8 unk12_0 : 1;
    u8 mode : 2; /* at the animation's end: 0 loop, 1 hold the last frame, 2 stop */
    u8 unk12_3 : 1; /* set when the animation has reached its end */
    u8 hold : 1; /* freezes the animation on its current frame */
    u8 unk12_5 : 3;
};

#endif // GUARD_STRUCT_POSE_MODE_H
