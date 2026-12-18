#ifndef GUARD_STRUCT_SYMBOL_ENTRY_H
#define GUARD_STRUCT_SYMBOL_ENTRY_H

#include "global.h"

/* gSymbolTable: 0xC bytes per entry kind */
struct SymbolEntry
{
    u8 ***names; /* per language: name, description */
    u16 sprite;
    u16 filler6;
    u32 record;
};

#endif // GUARD_STRUCT_SYMBOL_ENTRY_H
