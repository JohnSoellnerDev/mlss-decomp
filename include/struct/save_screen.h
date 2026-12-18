#ifndef GUARD_STRUCT_SAVE_SCREEN_H
#define GUARD_STRUCT_SAVE_SCREEN_H

#include "global.h"
#include "struct/save_entry.h"

/* The save menu (system/save_game.c) as the three helpers below see it. */
struct SaveScreen
{
    u8 unk0;
    u8 filler1[0x14 - 0x1];
    void *unk14;
    u8 filler18[0x20 - 0x18];
    struct SubObj *sub20;
    u8 filler24[0x48 - 0x24];
    void *unk48;
    u8 filler4C[0x69 - 0x4C];
    u8 flag69;
    u8 filler6A[0xA2 - 0x6A];
    u16 dispcntCopyA2;
    u8 fillerA4[0xE4 - 0xA4];
    u16 unkE4;
    u16 unkE6;
    u8 fillerE8[0xEE - 0xE8];
    u8 unkEE;
    u8 unkEF;
    u8 fillerF0;
    u8 unkF1;
    u8 fillerF2;
    u8 unkF3;
    u8 fillerF4[0xFA - 0xF4];
    s8 unkFA;
    u8 fillerFB[0x100 - 0xFB];
    struct SaveEntry entries[3];
    u8 unk154[3];
    u8 unk157;
    u8 filler158[0x15C - 0x158];
    void *child15C;
};

#endif // GUARD_STRUCT_SAVE_SCREEN_H
