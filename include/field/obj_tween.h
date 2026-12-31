#ifndef GUARD_FIELD_OBJ_TWEEN_H
#define GUARD_FIELD_OBJ_TWEEN_H

#include "global.h"

struct FieldObj;

/* The mode of a tween: what its `speed` is */
enum TweenMode
{
    TWEEN_STEP = 1, /* added every frame until the target is reached */
    TWEEN_TIMED = 2 /* the time to the target, in frames */
};

#endif /* GUARD_FIELD_OBJ_TWEEN_H */
