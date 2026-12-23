#ifndef GUARD_STRUCT_LANG_TEXT_H
#define GUARD_STRUCT_LANG_TEXT_H

#include "global.h"
#include "struct/sys.h"

/* One entry in each of the five languages. As a struct member the array is indexed with an
 * ARRAY_REF, which loads the table's address before the language. */
struct LangText
{
    u8 *text[5];
};

/* The current language's text of the entry at gText + off (needs globals.h and struct/sys.h) */
#define LANG_TEXT(off) (((const struct LangText *)(gText + (off)))->text[gSys.lang])

extern const u8 gText[];

#endif // GUARD_STRUCT_LANG_TEXT_H
