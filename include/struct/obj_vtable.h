#ifndef GUARD_STRUCT_OBJ_VTABLE_H
#define GUARD_STRUCT_OBJ_VTABLE_H

#include "global.h"
#include "struct/vt_slot8.h"
#include "struct/vt_slot.h"
#include "struct/vt_entry.h"

struct ObjVtable
{
    u8 filler0[0x8 - 0x0];
    struct VtSlot8 slot8;
    struct VtSlot slot10;
    struct VtSlot slot18;
    s16 thisOffset;
    u8 filler22[0x24 - 0x22];
    void (*update)(void *);
    struct VtSlot slot28;
    struct VtSlot slot30;
    u8 filler38[0x40 - 0x38];
    struct VtSlot slot40;
    struct VtSlot slot48;
    struct VtSlot slot50;
    struct VtSlot slot58;
    struct VtSlot slot60;
    struct VtSlot slot68;
    struct VtSlot slot70;
    u8 filler78[0x80 - 0x78];
    struct VtEntry e80;
    struct VtSlot slot88;
};

#endif // GUARD_STRUCT_OBJ_VTABLE_H
