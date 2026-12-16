#ifndef GUARD_STRUCT_MOTION_BITS_H
#define GUARD_STRUCT_MOTION_BITS_H

#include "global.h"

/* motion mode, pending-axis pairs and axis lock bits at +0x2B5..+0x2B7 */
struct MotionBits
{
    u8 lo4 : 4;
    u8 xMode : 2;
    u8 yMode : 2;
    u8 filler1[0x2B5 - 0x1];
    u32 mode : 3;
    u32 bit3 : 1;
    u8 axisA : 2;
    u8 axisB : 2;
    u8 axisC : 2;
    u8 axisD : 2;
    u8 axisE : 2;
    u8 hi6 : 2;
    u32 lock : 3;
    u32 hi3 : 5;
};

#endif // GUARD_STRUCT_MOTION_BITS_H
