#ifndef GUARD_FIELD_OBJ_STATE_H
#define GUARD_FIELD_OBJ_STATE_H

#include "global.h"

struct FieldObj;

/* Direction, animation and state of an object, with the states that are taken back later. */

void obj_set_dir_anim(struct FieldObj *obj, s32 index, u32 loadFlags);
void obj_save_anim(struct FieldObj *obj, s32 slot);
void obj_set_depth_layer(struct FieldObj *obj, struct FieldObj *src, u32 advance);
void obj_set_state(struct FieldObj *obj, u8 state);
void obj_undo_override_0(struct FieldObj *obj);
void obj_undo_override_1(struct FieldObj *obj);
void obj_set_palette_slot(struct FieldObj *obj, u32 slot);

#endif /* GUARD_FIELD_OBJ_STATE_H */
