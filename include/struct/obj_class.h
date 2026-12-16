#ifndef GUARD_STRUCT_OBJ_CLASS_H
#define GUARD_STRUCT_OBJ_CLASS_H

#include "global.h"

struct ObjClass
{
    u8 filler0[0x8 - 0x0];
    s16 unk8;
    u16 unkA;
    void (*unkC)(void *, u32);
    u8 filler10[0x30 - 0x10];
    s16 thisOffset30;
    u8 filler32[0x34 - 0x32];
    void (*fn34)(void *);
    s16 thisOffset38;
    u8 filler3A[0x3C - 0x3A];
    void (*fn3C)(void *);
};

#endif // GUARD_STRUCT_OBJ_CLASS_H
