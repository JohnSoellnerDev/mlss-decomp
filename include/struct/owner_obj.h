#ifndef GUARD_STRUCT_OWNER_OBJ_H
#define GUARD_STRUCT_OWNER_OBJ_H

#include "global.h"

struct OwnerObj
{
    u8 filler0[0x4 - 0x0];
    void *unk4;
    void *unk8;
    void *unkC;
    u8 filler10[0x14 - 0x10];
    struct Room *room; /* the room whose objects the script works on */
    u8 filler18[0x20 - 0x18];
    u8 *textEntries[2]; /* text holders made by create_text_entry */
    void *slotTable; /* init_obj_slot_table, see setup_bg_entry */
    u8 *state;
    u8 *bgEntry; /* the text entry setup_bg_entry gave a BG layer */
    u8 filler34[0x124 - 0x34];
    u16 kind;
    u8 filler126[0x200 - 0x126];
    u32 tgtA;
    u32 tgtB;
};

#endif // GUARD_STRUCT_OWNER_OBJ_H
