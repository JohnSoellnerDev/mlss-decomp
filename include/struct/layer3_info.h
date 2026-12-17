#ifndef GUARD_STRUCT_LAYER3_INFO_H
#define GUARD_STRUCT_LAYER3_INFO_H

#include "global.h"

/* gLayer3Table, per map variant: its change list and the index into gLayer3Sets of its layer 3. */
struct Layer3Info
{
    const void *list;
    u16 set;
};

#endif // GUARD_STRUCT_LAYER3_INFO_H
