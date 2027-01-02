#ifndef GUARD_STRUCT_SAVE_FILE_H
#define GUARD_STRUCT_SAVE_FILE_H

#include "global.h"
#include "struct/dir.h"
#include "struct/party.h"

/* The options; the menu for them is class OptionsMenu. */
struct SaveOpts
{
    u8 lang      : 3; /* enum Language */
    u8 easySleep : 1;
    u8 rumble    : 1;
    u8 autoSleep : 1;
    u8 rest      : 2;
    u8 unused[6];
    u8 sum; /* checksum of the bytes before it */
};

/* Where a bro was */
struct SaveBro
{
    u16 room;
    u8 dir : 3;
    u8     : 5;
    s16 x;
    s16 y;
    s16 z;
    s16 zOffset;
};

/* What class Room holds about the bros */
struct SaveRoom
{
    u32 cameraFollows : 1;
    u32 maySwitch     : 1;
    u32 playerSteers  : 1;
    u32 leader        : 1;
    u32 joinsOnTouch  : 1;
    u32 together      : 1;
    u32 waterShots    : 3;
    u32               : 1;

    u32 pairMove     : 3;
    u32 cameraTarget : 5;
    u32 switching    : 1;
    u32 joinsOnLeave : 1;

    u32 keyMask : 10; /* gKeySoundMask */
    u32 rest    : 2;
    SaveBro bros[2];
};

/* What a save slot keeps of the game */
struct SaveData
{
    SaveRoom room;
    Party party;     /* gParty */
    u32 flags[0xDB]; /* GameVars.flags */
    u16 vars[0xD4];  /* GameVars.vars16 and vars8 */
    u32 playTime;    /* Sys.playTime */
};

/* SaveSlot.index: its write was broken off */
#define SAVE_SLOT_BROKEN 0xFF

struct SaveSlot
{
    u8 index;  /* 0-2, SAVE_SLOT_BROKEN */
    u8 sum;    /* checksum of data */
    u8 tag[2]; /* "AD" */
    SaveData data;
    u8 tail[4];
};

/* The second word of a record: a new record is written as a whole word. */
union RecordPhase
{
    u32 word;

    struct
    {
        u8 reached; /* the title shows it below the score */
        u8 unused[2];
        u8 sum; /* checksum of the bytes before it */
    } bytes;
};

/* The record of Mario Bros., which survives a reset in struct ResetInfo and is saved after it */
struct ScoreRecord
{
    u32 score;
    RecordPhase phase;
};

#define DEFAULT_RECORD_SCORE 20000
#define DEFAULT_RECORD_PHASE 3

/* the EEPROM between the three slots and the score record */
#define SAVE_UNUSED_SIZE 0xB00

/* The contents of the 8 KiB EEPROM (gSaveFile). A checksum is the low byte of the sum of the bytes. */
struct SaveFile
{
    u8 magic[6];  /* "MALRPG" */
    u8 slotsUsed; /* bit n: slot n */
    u8 damaged;   /* while loading; bit 0: the header, bit n + 1: slot n */
    SaveOpts opts;
    SaveSlot slots[3];
    u8 unused[SAVE_UNUSED_SIZE];
    ScoreRecord record;
};

#define EEPROM_BLOCK_SIZE  8
#define EEPROM_BLOCK_COUNT 0x400
#define SAVE_BLOCK_FAILED  0xFFFF /* instead of the next block to write: this one could not be written */
#define SAVE_SLOT_BLOCKS   0xDF

/* gSaveSlotCtl: save/session state bits. */
struct SaveCtl
{
    u16 sessionOpen : 1; /* the serial buffers (var, flag and anim blocks) are allocated */
    u16 fromSave    : 1; /* the game was loaded from a save */
    u16 slot        : 2; /* selected save slot */
    u16 rest        : 12;
};

/* gSaveSlotCtl, read as a whole word or by its bits */
union SaveSlotCtl
{
    u32 word;
    SaveCtl bits;
};

extern u16 gKeySoundMask;
extern SaveFile *gSaveFile;

#endif /* GUARD_STRUCT_SAVE_FILE_H */
