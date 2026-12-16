#ifndef GUARD_STRUCT_BEHAVIOR_H
#define GUARD_STRUCT_BEHAVIOR_H

#include "global.h"

/* View of an Actor from +0x58 (the enemy AI's base pointer): index is Actor.index, the
 * variant (0-3) that picks entries of the EnemyRec's per-variant tables. */
struct Behavior
{
    u8 filler0[0x158 - 0x0];
    struct ZoneAnim *anim158; /* Actor.rec */
    u8 filler15C[0x166 - 0x15C];
    s16 variant166; /* obj->variant */
    u8 filler168[0x178 - 0x168];
    u16 index; /* Enemy.index: random variant 0-3 picked for the current move */
    u16 timerB; /* Enemy.unk1D2 */
    u16 timer; /* Enemy.unk1D4: frames left in timed_step_state's hold */
    u8 flags;
    u8 filler17F[0x184 - 0x17F];
    s32 homeX; /* where the leap started (Actor.homeX..homeDz) */
    s32 homeY;
    s32 homeZ;
    s32 homeDZ;
};

#endif // GUARD_STRUCT_BEHAVIOR_H
