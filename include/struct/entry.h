#ifndef GUARD_STRUCT_ENTRY_H
#define GUARD_STRUCT_ENTRY_H

#include "global.h"

struct Sprite;

/* A task list_add_task adds; it runs its state with itself as the Owner */
struct Entry
{
    u8 filler0[0x8 - 0x0];
    struct Sprite *obj8;
    void *target; /* Owner.target of the task */
    struct Part *part;
    s32 e14;
    s32 e18;
    u8 filler1C[0x74 - 0x1C];
    s8 unk74; /* -1, 0 or 1: set by entry_value_command */
    u8 filler75[0x7A - 0x75];
    u16 unk7A;
    u16 unk7C;
    u8 filler7E[0x90 - 0x7E];
    u16 unk90;
    u16 unk92; /* move speed (8.8 px per frame), set by cmd_slot_set_step */
    s32 unk94; /* speed change per frame that stops the move; 0 when not moving */
};

#endif // GUARD_STRUCT_ENTRY_H
