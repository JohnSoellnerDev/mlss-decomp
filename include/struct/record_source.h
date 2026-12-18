#ifndef GUARD_STRUCT_RECORD_SOURCE_H
#define GUARD_STRUCT_RECORD_SOURCE_H

#include "global.h"

struct RecordSource
{
    u8 filler0[0x48 - 0x0];
    u32 *rec;
    u32 unk4C;
    u32 unk50;
};

#endif // GUARD_STRUCT_RECORD_SOURCE_H
