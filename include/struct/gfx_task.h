#ifndef GUARD_STRUCT_GFX_TASK_H
#define GUARD_STRUCT_GFX_TASK_H

#include "global.h"

struct GfxTask
{
    u8 filler0[0x18 - 0x0];
    const u8 *klass;
};

#endif // GUARD_STRUCT_GFX_TASK_H
