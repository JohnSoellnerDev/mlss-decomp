#ifndef GUARD_STRUCT_HERO_WORK_H
#define GUARD_STRUCT_HERO_WORK_H

#include "global.h"
#include "struct/hero_span.h"

/* The hero action states keep other values in three places of the actor's motion work area
 * (struct Actor 0x84, 0xAC, 0xAE): a walk's X range, the progress before the last step, and the
 * bros timing word. HERO_WORK(actor) reads the actor through this view. */
struct HeroWork
{
    u8 filler0[0x84];
    struct HeroSpan span; /* 0x84 (Actor.targetX): as place_targets packs it */
    u8 filler88[0xAC - 0x88];
    s16 step; /* 0xAC (Actor.timer): progress before the last step_motion */
    u16 timing; /* 0xAE (Actor.dx): bros timing, frames in bits 0-11 and the mode in bits 12-15 */
};

#define HERO_WORK(actor) ((struct HeroWork *)(actor))

#endif // GUARD_STRUCT_HERO_WORK_H
