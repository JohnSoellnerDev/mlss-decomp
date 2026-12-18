#ifndef GUARD_STRUCT_FIELD_BITS24_H
#define GUARD_STRUCT_FIELD_BITS24_H

#include "global.h"

/* The field object's state word at 0x24 (FieldObj.unk24 and the bytes after it),
   and its copy at 0x4C. low is the facing direction; b15 is set to 1 when the
   object settles on a tile and to 2 when it lands on the ground. */
struct FieldBits24
{
    u32 low : 3;
    u32 b3 : 4;
    u32 b7 : 2;
    u32 b9 : 1;
    u32 b10 : 1;
    u32 b11 : 4;
    u32 b15 : 2;
    u32 rest : 15;
};

/* The low half of the copy at 0x4C as obj_resolve_contacts tests it. */
struct FieldBits4C
{
    u16 low : 3;
    u16 b3 : 4;
    u16 b7 : 2;
    u16 rest : 7;
};

#endif // GUARD_STRUCT_FIELD_BITS24_H
