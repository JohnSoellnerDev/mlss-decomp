#ifndef GUARD_FIELD_OBJ_STATE_H
#define GUARD_FIELD_OBJ_STATE_H

#include "global.h"

struct FieldObj;

/* Field object frame coordinate, state and step index, state overrides and sprite slot. */

void obj_set_cell_coord(struct FieldObj *obj, s32 index, u32 loadFlags);
void obj_sync_sub_slot(struct FieldObj *obj, s32 slot);
void obj_step_index(struct FieldObj *obj, struct FieldObj *src, u32 advance);
void obj_set_state(struct FieldObj *obj, u8 state);
void obj_apply_state_a(struct FieldObj *obj);
void obj_apply_state_b(struct FieldObj *obj);
void obj_set_sprite_slot(struct FieldObj *obj, u32 slot);

#endif /* GUARD_FIELD_OBJ_STATE_H */
