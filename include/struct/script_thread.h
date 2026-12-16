#ifndef GUARD_STRUCT_SCRIPT_THREAD_H
#define GUARD_STRUCT_SCRIPT_THREAD_H

#include "global.h"

/* The script thread a command runs in. */
struct ScriptThread
{
    u8 *start;
    u32 end;
    u32 nextPc;
    u32 nextEnd;
    u8 filler10[0x14 - 0x10];
    u32 *cmdStart; /* the command being run: pc = cmdStart runs it again next frame */
    u8 filler18[0x9C - 0x18];
    u32 waitTimer;
    u16 flags;
    u16 nextFlags;
    u8 caller;
    u8 nextCaller;
    u8 fillerA6;
    u8 command;
};

#endif // GUARD_STRUCT_SCRIPT_THREAD_H
