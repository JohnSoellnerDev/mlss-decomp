#ifndef GUARD_STRUCT_WINDOW_CHILD_H
#define GUARD_STRUCT_WINDOW_CHILD_H

#include "global.h"

struct WindowChild
{
    u8 filler0[0x14 - 0x0];
    struct WindowObj *unk14;
    const void *cls18;
};

#endif // GUARD_STRUCT_WINDOW_CHILD_H
