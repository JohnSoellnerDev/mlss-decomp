#ifndef GUARD_STRUCT_KEY_STATE_H
#define GUARD_STRUCT_KEY_STATE_H

#include "global.h"

/* obj->record as read by obj_test_mode: the keys of the frame */
struct KeyState
{
    u16 held;
    u16 pressed; /* newly pressed this frame */
    u8 filler4[0x28 - 0x4];
    u16 unk28;
    u8 filler2A[0x3C - 0x2A];
    u16 unk3C;
    u16 unk3E;
    u8 filler40[0x8C0 - 0x40];
    u8 lang;
    u8 filler8C1;
};

#endif // GUARD_STRUCT_KEY_STATE_H
