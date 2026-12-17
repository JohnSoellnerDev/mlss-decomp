#ifndef GUARD_SCENE_OBJECT_DEFS_H
#define GUARD_SCENE_OBJECT_DEFS_H

#include "global.h"

struct DefObj;

/* Lookups in the object definition banks: start positions, box limits and modes. */

struct DefObj *load_object_def(u16 def, u8 index, struct DefObj *obj);
void init_object_from_def(u8 index, struct DefObj *source, struct DefObj *obj);
u32 find_def_index(u16 bank, u8 *index, u8 *obj);
u32 object_def_mode(u16 bank, u8 index);
u8 bank_byte1_high(u16 bank, u8 *out);
u8 *bank_data_5bit(u16 bank, u8 *count);
u8 *bank_data_6bit(u16 bank, u8 *count);
u32 table_083d8e28(u16 index);
u32 table_085213d0(u16 index);

#endif /* GUARD_SCENE_OBJECT_DEFS_H */
