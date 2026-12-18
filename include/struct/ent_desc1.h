#ifndef GUARD_STRUCT_ENT_DESC1_H
#define GUARD_STRUCT_ENT_DESC1_H

#include "global.h"

struct EntDesc1
{
    s16 viewOff;
    u8 filler2[0x4 - 0x2];
    void (*cb)(void *);
};

#endif // GUARD_STRUCT_ENT_DESC1_H
