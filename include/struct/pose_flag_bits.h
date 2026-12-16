#ifndef GUARD_STRUCT_POSE_FLAG_BITS_H
#define GUARD_STRUCT_POSE_FLAG_BITS_H

#include "global.h"

/* ActorPose.flags; bit 3 (8) is set when the animation has reached its end */
struct PoseFlagBits
{
    u8 bit0 : 1;
    u8 mode : 2; /* at the animation's end: 0 loop, 1 hold the last frame, 2 stop */
    u8 unk0_3 : 1; /* set when the animation has reached its end */
    u8 hold : 1; /* freezes the animation on its current frame */
    u16 field5 : 5;
    u16 unk10 : 6;
};

#endif // GUARD_STRUCT_POSE_FLAG_BITS_H
