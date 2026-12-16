#ifndef GUARD_STRUCT_STEP_VT_H
#define GUARD_STRUCT_STEP_VT_H

#include "global.h"

/* The class table (GCC 2 vtable) of a scene object as transition_scene_step calls it: each entry
 *    has the `this` adjustment it needs before it. */
struct StepVt
{
    u8 filler0[0x8 - 0x0];
    s16 off8; /* this offset */
    u8 fillerA[0xC - 0xA];
    void (*release)(void *, u32);
    s16 off10;
    u8 filler12[0x14 - 0x12];
    u32 (*update)(void *, void *, s16, void *, u32);
    s16 off18;
    u8 filler1A[0x1C - 0x1A];
    void (*idle)(void *, void *);
};

#endif // GUARD_STRUCT_STEP_VT_H
