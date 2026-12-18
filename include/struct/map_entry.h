#ifndef GUARD_STRUCT_MAP_ENTRY_H
#define GUARD_STRUCT_MAP_ENTRY_H

#include "global.h"

struct MapEntry
{
    u8 filler0[0x2 - 0x0];
    u8 kind;
};

#endif // GUARD_STRUCT_MAP_ENTRY_H
