#ifndef GUARD_STRUCT_VIEW_OWNER_H
#define GUARD_STRUCT_VIEW_OWNER_H

#include "global.h"

struct ViewOwner
{
    u8 filler0[0x14 - 0x0];
    struct ScreenView *screen;
};

#endif // GUARD_STRUCT_VIEW_OWNER_H
