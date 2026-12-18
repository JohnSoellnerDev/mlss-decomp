#ifndef GUARD_STRUCT_LANG_TEXT_H
#define GUARD_STRUCT_LANG_TEXT_H

#include "global.h"

/* One entry in each of the five languages. As a struct member the array is indexed with an
 * ARRAY_REF, which loads the table's address before the language. */
struct LangText
{
    u8 *text[5];
};

#endif // GUARD_STRUCT_LANG_TEXT_H
