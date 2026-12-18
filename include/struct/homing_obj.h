#ifndef GUARD_STRUCT_HOMING_OBJ_H
#define GUARD_STRUCT_HOMING_OBJ_H

#include "global.h"

/* An enemy that bobs in place, then flies at hero A once it is close (obj_behavior_e1e0, like
 *    obj_cmd_seek_char in scene/transition_scene.c); caught in the light it is stunned, then knocked away. */
struct HomingObj
{
    u8 filler0[0x4 - 0x0];
    s32 x;
    s32 y;
    u8 fillerC[0x14 - 0xC];
    u16 vx; /* 8.8 pixels a frame */
    u8 filler16[0x18 - 0x16];
    u16 vy;
    u8 filler1A[0x1C - 0x1A];
    u16 heading; /* HOMING_CHASE: 8.8 angle it flies at; HOMING_KNOCKED: x acceleration */
    u8 filler1E[0x20 - 0x1E];
    u16 extraGravity; /* added to the frame's gravity while knocked away */
    u8 filler22[0x24 - 0x22];
    u8 state; /* enum HomingState */
    u8 filler25;
    u8 waitBehind; /* HOMING_WAIT: 0 = until the character is 50 px past it, else until it is within 100 px */
    u8 filler27[0x2E - 0x27];
    u8 unk2E; /* bit 0: still on screen */
    u8 filler2F;
    struct E0E0Table *klass;
    u8 filler34[0x36 - 0x34];
    u16 stunTimer; /* HOMING_STUNNED: frames left */
    u16 bobPhase; /* index into gCosineTable for the up-and-down bob */
    u8 filler3A[0x3C - 0x3A];
};

#endif // GUARD_STRUCT_HOMING_OBJ_H
