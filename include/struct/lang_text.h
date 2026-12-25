#ifndef GUARD_STRUCT_LANG_TEXT_H
#define GUARD_STRUCT_LANG_TEXT_H

#include "global.h"
#include "struct/sys.h"

/* A text in each of the five languages (index: gSys.lang) */
struct LangText
{
    u8 *text[5];
};

extern const u8 gText[];

/* The text of a language at gText + off; LANG_TEXT: of the language that is chosen (needs struct/sys.h) */
#define TEXT_IN(lang, off) (((const struct LangText *)(gText + (off)))->text[lang])
#define LANG_TEXT(off)     TEXT_IN(gSys.lang, off)

#endif /* GUARD_STRUCT_LANG_TEXT_H */
