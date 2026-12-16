#ifndef GUARD_STRUCT_ACTOR_POSE_H
#define GUARD_STRUCT_ACTOR_POSE_H

#include "global.h"

struct ActorPose
{
    u8 filler0[0x4 - 0x0];
    u16 unk4;
    u16 unk6;
    u8 filler8[0xC - 0x8];
    u16 unkC;
    u8 fillerE[0x11 - 0xE];
    u8 unk11; /* bit 6: the sprite faces the other way (flipped) */
    u8 flags; /* bit 3 (0x8): the pose's animation has played out */
    u8 filler13[0x16 - 0x13];
    u16 tile16;
    u8 filler18[0x1E - 0x18];
    u8 byte1E;
    u8 filler1F;
    u8 mode;
    u8 busy;
    u8 filler22;
    u8 record23;
    u8 filler24[0x29 - 0x24];
    u8 flags29;
    u8 filler2A[0x5C - 0x2A];
    void (*callback5C)();
    void *data60;
};

#endif // GUARD_STRUCT_ACTOR_POSE_H
