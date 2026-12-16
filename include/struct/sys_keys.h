#ifndef GUARD_STRUCT_SYS_KEYS_H
#define GUARD_STRUCT_SYS_KEYS_H

#include "global.h"

/* the key state in the system area (gSys) */
struct SysKeys
{
    u8 filler0[0x28 - 0x0];
    u16 unk28;
    u16 pressed; /* 0x2A */
    u16 unk2C;
    u16 unk2E; /* 0x2E: menu keys (up 0x40, down 0x80) */
    u8 filler30[0x3E - 0x30];
    u16 keys3E;
    u8 filler40[0x42 - 0x40];
    u16 repeat;
    u8 filler44[0x880 - 0x44];
    u16 *oamPtr; /* next free OAM entry of the buffer being filled */
    u8 filler884[0x8C0 - 0x884];
    u8 lang;
    u8 filler8C1[0x8C4 - 0x8C1];
};

#endif // GUARD_STRUCT_SYS_KEYS_H
