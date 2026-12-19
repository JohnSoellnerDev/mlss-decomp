#ifndef GUARD_STRUCT_BATTLE_OBJ_H
#define GUARD_STRUCT_BATTLE_OBJ_H

#include "global.h"

struct BattleOwner;

/* A battle object from obj_spawn: the command and status slot blocks (World.table2FC) */
struct BattleObj
{
    u8 filler0[0x08];
    struct Pic *pic;
    u8 filler0C[0x10 - 0x0C];
    s32 x;
    s32 y;
    s32 z;
    u8 filler1C[0x38 - 0x1C];
    s32 unk38;
    s32 unk3C;
    u8 filler40[0x4C - 0x40];
    struct BattleOwner *owner;
    u8 filler50[0x7C - 0x50];
    u16 speed;
    u8 ctrl;
    u8 filler7F[0x84 - 0x7F];
    s32 x0;
    s32 y0;
    s32 h;
    s32 unk90;
    s32 unk94;
    s32 unk98;
    s32 kind;
    u32 state;
    s32 unkA4;
    s32 unkA8;
    u16 phase;
    u8 fillerAE[0x11E - 0xAE];
    u16 bits;
};

#endif // GUARD_STRUCT_BATTLE_OBJ_H
