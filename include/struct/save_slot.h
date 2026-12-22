#ifndef GUARD_STRUCT_SAVE_SLOT_H
#define GUARD_STRUCT_SAVE_SLOT_H

#include "global.h"
#include "struct/party.h"

/* An area entry of a save slot */
struct SaveSlotArea
{
    u16 entry; /* area entry, see area_table_lookup_081240AC */
    u8 filler2[12 - 2];
};

/* The checksummed part of a save slot (from slot offset 4) */
struct SaveSlotData
{
    u8 flags0 : 3;
    u8 area : 1; /* which of areas[] is current */
    u8 flags4 : 4;
    u8 filler1[3];
    struct SaveSlotArea areas[2];
    struct Party party; /* copy of the gParty block (0x1BC bytes) */
    u8 fillerParty[0x1BC - sizeof(struct Party)];
    u8 filler1D8[0x6EC - 0x1D8];
};

/* One save slot in the EEPROM image (gSaveImageBuf + 0x10 + n * 0x6F8), see menu/party_stats.c. */
struct SaveSlot
{
    u8 index; /* slot number 0-2 */
    u8 sum; /* low byte of the sum of the 0x6F0 bytes from data */
    u8 tag[2]; /* "AD" once written */

    union
    {
        u8 bytes[0x6EC];
        struct SaveSlotData fields;
    } data;

    u32 playTime; /* gSys.playTime when saved */
    u8 tail[4];
};

#endif // GUARD_STRUCT_SAVE_SLOT_H
