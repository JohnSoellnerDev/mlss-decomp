#ifndef GUARD_TEXT_TEXT_SYSTEM_H
#define GUARD_TEXT_TEXT_SYSTEM_H

#include "global.h"
#include "struct/text_printer.h"

struct Emotes;

void *emotes_init(struct Emotes *emotes);
u8 emote_show(struct Emotes *emotes, u8 objIndex, u8 record, u8 follow, s16 x, s16 y, u8 lifetime);

u32 text_measure_pages(struct TextPrinter printer, u32 mode);
void text_insert_command(struct TextPrinter *printer, u32 measuring);
void *format_decimal(void *dst, u16 width, s32 value);
char *copy_item_name(char *dst, u16 idx);

void text_insert_free(void);
void text_insert_alloc(void);
void text_system_close(void);
void text_system_open(void);

void emote_place(struct Emotes *emotes, u8 index);
bool emote_countdown(struct Emotes *emotes, u8 index);
void emote_hide(struct Emotes *emotes, u8 index);
void emotes_destroy(struct Emotes *emotes, u32 flags);

#endif /* GUARD_TEXT_TEXT_SYSTEM_H */
