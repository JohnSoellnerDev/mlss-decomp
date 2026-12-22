#ifndef GUARD_SCENE_OBJECT_DEFS_H
#define GUARD_SCENE_OBJECT_DEFS_H

#include "global.h"

struct FieldObj;
struct RoomZoneTable;

/* Lookups in the object definition banks: start positions, box limits and modes. */

struct FieldObj *load_object_def(u16 def, u8 index, struct FieldObj *obj);
void init_object_from_def(u8 index, struct FieldObj *source, struct FieldObj *obj);
u8 find_def_index(u16 bank, u8 *index, struct FieldObj *obj);
u32 object_def_mode(u16 bank, u8 index);
u8 bank_byte1_high(u16 bank, u8 *out);
u8 *bank_data_5bit(u16 bank, u8 *count);
u8 *bank_data_6bit(u16 bank, u8 *count);
struct RoomZoneTable *table_083d8e28(u16 index);
u8 *table_085213d0(u16 index);

#endif /* GUARD_SCENE_OBJECT_DEFS_H */
