#ifndef GUARD_STRUCT_POSE_FLIP_BITS_H
#define GUARD_STRUCT_POSE_FLIP_BITS_H

#include "global.h"

/* A sprite's mirror byte (+0x11) as packed 16-bit bit fields; bit 6 flips the pose horizontally. */
struct PoseFlipBits
{
    u16 lo6 : 6;
    u16 flipX : 1;
    u16 bit7 : 1;
} __attribute__((packed));

#endif // GUARD_STRUCT_POSE_FLIP_BITS_H
