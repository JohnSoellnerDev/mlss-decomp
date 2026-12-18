#ifndef GUARD_STRUCT_OBJ_SLOT_H
#define GUARD_STRUCT_OBJ_SLOT_H

#include "global.h"

/* ObjSlot.flags7E as bits */
struct ObjSlotFlags7EBits
{
    u8 unused0 : 1;
    u8 mode : 2;
    u8 unused3 : 5;
} __attribute__((packed));

union ObjSlotFlags7EByte
{
    u8 byte;
    struct ObjSlotFlags7EBits bits;
} __attribute__((packed));

/* World.slotA / slotB: a part at +8 (OBJ_SLOT_PART), and the object linked to it. */
struct ObjSlot
{
    u8 unk0;
    u8 filler1;
    u8 unk2;
    u8 filler3[0x8 - 0x3];
    void *ptrA;
    void *ptrB;
    u8 unk10;
    u8 unk11;
    u8 unk12[4];
    u8 unk16 : 7;
    u8 flag16 : 1;
    u8 filler17[0x38 - 0x17];
    struct SpriteObj *link;
    u8 filler3C[0x7E - 0x3C];
    union ObjSlotFlags7EByte flags7E; /* the part's flags76: ModeBits.mode 1 while it is in play */
    u8 filler7F;
};

#endif // GUARD_STRUCT_OBJ_SLOT_H
