#ifndef GUARD_STRUCT_OWNER_FLAGS_H
#define GUARD_STRUCT_OWNER_FLAGS_H

#include "global.h"

struct OwnerFlags
{
    u8 unk0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 unk3 : 5;
} __attribute__((packed));

#endif // GUARD_STRUCT_OWNER_FLAGS_H
