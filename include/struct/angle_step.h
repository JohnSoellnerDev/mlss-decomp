#ifndef GUARD_STRUCT_ANGLE_STEP_H
#define GUARD_STRUCT_ANGLE_STEP_H

#include "global.h"

struct AngleStep
{
    u16 step;
    u8 filler2[0x8 - 0x2];
};

#endif // GUARD_STRUCT_ANGLE_STEP_H
