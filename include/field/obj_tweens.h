#ifndef GUARD_FIELD_OBJ_TWEENS_H
#define GUARD_FIELD_OBJ_TWEENS_H

#include "global.h"

struct FieldObj;

/* Scale and rotation tweens of a field object: starting each axis tween and advancing them per frame. */

u32 obj_set_motion_a_08046AA4(struct FieldObj *obj, u32 mode, u32 relative, s32 value, s32 speed);
u32 obj_set_motion_b(struct FieldObj *obj, u32 mode, u32 relative, s32 value, s32 speed);
u32 obj_set_motion_a_08046BDC(struct FieldObj *obj, u32 mode, u32 relative, u16 value, u16 speed);
u32 obj_set_motion_a_compare(struct FieldObj *obj, u32 mode, u32 relative, u16 value, u16 speed);
void obj_advance_axes(struct FieldObj *obj);

#endif /* GUARD_FIELD_OBJ_TWEENS_H */
