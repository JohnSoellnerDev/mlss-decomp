#ifndef GUARD_TEXT_TEXT_SYSTEM_H
#define GUARD_TEXT_TEXT_SYSTEM_H

#include "global.h"
#include "struct/text_printer.h"

struct Emotes;

u32 text_measure_pages(struct TextPrinter printer, u32 mode);
void text_insert_command(struct TextPrinter *printer, u32 measuring);

void text_insert_free(void);
void text_insert_alloc(void);
void text_system_close(void);
void text_system_open(void);

#endif /* GUARD_TEXT_TEXT_SYSTEM_H */
