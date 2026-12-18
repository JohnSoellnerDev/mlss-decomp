#ifndef GUARD_STRUCT_SAVE_SLOT_INFO_H
#define GUARD_STRUCT_SAVE_SLOT_INFO_H

#include "global.h"

/* A party member shown for a save slot. */
struct SpriteListEnt
{
    u16 kind;
    u8 record;
    u8 frame;
    u8 unk4; /* shown by draw_member_status */
    u8 filler5[3];
};

/* What a save slot shows: its party and which members (2 = both). save_slot_info fills it from the
 * save image; an empty slot is zeroed with area 0xFFFF when its image is blank. */
struct SaveSlotInfo
{
    struct SpriteListEnt ent[2];
    u16 unk10;
    u16 area; /* where the slot was saved (area_table_lookup_081240AC), 0xFFFF: none */
    u8 unk14;
    u8 unk15;
    u8 hours; /* play time, at most 99:59 */
    u8 minutes;
    u8 mode;
    u8 filler19[3];
};

#endif // GUARD_STRUCT_SAVE_SLOT_INFO_H
