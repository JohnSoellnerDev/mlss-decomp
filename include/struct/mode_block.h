#ifndef GUARD_STRUCT_MODE_BLOCK_H
#define GUARD_STRUCT_MODE_BLOCK_H

#include "global.h"

struct ModeBlock
{
    u8 filler0[0xA - 0x0];
    u8 mode;
};

#endif // GUARD_STRUCT_MODE_BLOCK_H
