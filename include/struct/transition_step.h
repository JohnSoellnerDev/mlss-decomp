#ifndef GUARD_STRUCT_TRANSITION_STEP_H
#define GUARD_STRUCT_TRANSITION_STEP_H

#include "global.h"

/* One step of a scene transition: a class object (klass04) that owns up to five sub-objects. */
struct TransitionStep
{
    void *unk00;
    void *klass04; /* the class, or the first of the five owned sub-objects */
    void *unk08;
    void *child0C;
    void *unk10;
    void *unk14;
    u8 filler18[0x1A - 0x18];
    u8 unk1A;
};

#endif // GUARD_STRUCT_TRANSITION_STEP_H
