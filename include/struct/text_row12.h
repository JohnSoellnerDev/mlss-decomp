#ifndef GUARD_STRUCT_TEXT_ROW12_H
#define GUARD_STRUCT_TEXT_ROW12_H

#include "global.h"

/* A 12-byte gSymbolTable / gStringTable12 entry. */
struct TextRow12
{
    u8 ***names;
    u8 filler4[0xC - 0x4];
};

#endif // GUARD_STRUCT_TEXT_ROW12_H
