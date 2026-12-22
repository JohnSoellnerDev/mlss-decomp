#ifndef GUARD_STRUCT_FRAME_REC_H
#define GUARD_STRUCT_FRAME_REC_H

#include "global.h"

/* The script of a node effect (fx_particles_step): this header, then the parameters its spawn and
 * movement routines read. */
struct NodeEffectScript
{
    u16 kind;     /* bits 0-5: which routines (gParticleInitFns/gParticleStepFns), bits 6-7: projection */
    s16 picture;  /* gPictureOffsets entry of its tiles; its palette follows */
    u16 count;    /* points to spawn */
    s16 duration; /* frames to run, 0: until the points are gone */
    s16 params[1];
};

#endif // GUARD_STRUCT_FRAME_REC_H
