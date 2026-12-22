#ifndef GUARD_STRUCT_SAVE_SLOT_INFO_H
#define GUARD_STRUCT_SAVE_SLOT_INFO_H

#include "global.h"
#include "struct/party_sprite_rec.h"

/* What a save slot shows: its party and which members (2 = both). save_slot_info fills it from the
 * save image; an empty slot is zeroed with area 0xFFFF when its image is blank. */
struct SaveSlotInfo
{
    struct PartySpriteRec sprites[2];
    u16 coins;
    u16 area; /* where the slot was saved (area_table_lookup_081240AC), 0xFFFF: none */
    u8 level[2];
    u8 hours; /* play time, at most 99:59 */
    u8 minutes;
    u8 bros; /* the bro in front, 2: both together */
    u8 filler19[3];
};

#endif // GUARD_STRUCT_SAVE_SLOT_INFO_H
