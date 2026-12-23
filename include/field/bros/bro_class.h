#ifndef GUARD_FIELD_BROS_BRO_CLASS_H
#define GUARD_FIELD_BROS_BRO_CLASS_H

#include "global.h"
#include "struct/field_obj_class.h"

struct FieldObj;

s32 obj_link_on_floor(struct FieldObj *obj);
void bro_settle_on_floor(struct FieldObj *bro, struct FieldObj **entries, u32 cellStep, u32 force);
u8 bro_stop_at_tiles(struct FieldObj *bro);
void bro_update_slowdown(struct FieldObj *bro);
void bro_restore_action_set(struct FieldObj *bro);
void bro_end_hammer(struct FieldObj *bro);
void bro_start_exhausted(struct FieldObj *bro);
void bro_set_table_sprite(struct FieldObj *bro, u8 tableIndex);
void bro_override_table_sprite(struct FieldObj *bro, u8 tableIndex);
void bro_step_motion(struct FieldObj *bro, struct FieldObj **entries);

#endif /* GUARD_FIELD_BROS_BRO_CLASS_H */
