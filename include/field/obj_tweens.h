#ifndef GUARD_FIELD_OBJ_TWEENS_H
#define GUARD_FIELD_OBJ_TWEENS_H

#include "global.h"

struct FieldObj;

/* Scale and rotation tweens of a field object: starting each axis tween and advancing them per frame. */

/* The mode of a tween: what its `speed` is */
enum TweenMode
{
    TWEEN_STEP = 1, /* added every frame until the target is reached */
    TWEEN_TIMED = 2 /* the time to the target, in frames */
};

u32 obj_tween_scale_x(struct FieldObj *obj, u32 mode, u32 relative, s16 value, u16 speed);
u32 obj_tween_scale_y(struct FieldObj *obj, u32 mode, u32 relative, s16 value, u16 speed);
u32 obj_tween_stretch_x(struct FieldObj *obj, u32 mode, u32 relative, u16 value, u16 speed);
u32 obj_tween_stretch_y(struct FieldObj *obj, u32 mode, u32 relative, u16 value, u16 speed);
void obj_step_tweens(struct FieldObj *obj);

#endif /* GUARD_FIELD_OBJ_TWEENS_H */
