#ifndef GUARD_STRUCT_ANIM_TASK_H
#define GUARD_STRUCT_ANIM_TASK_H

#include "global.h"

struct AnimTask
{
    u8 filler0[0x4 - 0x0];
    void (*state)(struct AnimTask *);
    void *obj; /* what the task works on */
    u8 fillerC[0x10 - 0xC];
    u16 timer; /* frames left in the current state (state_countdown_slot) */
    u8 filler12[0x18 - 0x12];
    const u8 *unk18;
    void *unk1C;
    u16 unk20;
    u8 unk22[6];
    u8 unk28;
    u8 filler29[0x2C - 0x29];
};

#endif // GUARD_STRUCT_ANIM_TASK_H
