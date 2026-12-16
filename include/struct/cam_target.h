#ifndef GUARD_STRUCT_CAM_TARGET_H
#define GUARD_STRUCT_CAM_TARGET_H

#include "global.h"

struct CamTarget
{
    u8 filler0[0xC - 0x0];
    s32 ofsX;
    u8 filler10[0x28 - 0x10];
    u8 *ptr28;
};

#endif // GUARD_STRUCT_CAM_TARGET_H
