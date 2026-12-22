#ifndef GUARD_STRUCT_REC_H
#define GUARD_STRUCT_REC_H

#include "global.h"

struct EnemyAttack;

struct RecordTable
{
    u8 filler0[0xC];
    struct EnemyAttack *slots; /* actors attached to the record run these slots' routines */
};

struct Rec
{
    struct Rec *ringNext;
    u16 w4;
    u16 h6;
    u8 unk8;
    u8 filler9[0x10 - 0x9];
    struct Sprite *pose10;
    u8 filler14[0x1A - 0x14];
    s8 detectBox[6];
    s32 h;
    s16 unk24;
    u8 unk26;
    u8 unk27;
    u8 filler28[0x38 - 0x28];
    struct Actor *field38;
    u8 filler3C[0x40 - 0x3C];
    s32 baseX;
    s32 baseY;
    s32 unk48;
    void (*state)(struct Actor *);
    u8 filler50[0x78 - 0x50];
    u16 count78;
    u16 extra7A;
    u8 unk7C;
    u8 unk7D;
    u8 flags7E;
    u8 filler7F[0x81 - 0x7F];
    u8 flags81;
    u8 filler82[0xD8 - 0x82];
    s32 targetX;
    s32 targetY;
    s32 targetH;
    struct Frame *frame;
    u8 fillerE8[0xEC - 0xE8];
    s16 slot;
    u8 fillerEE[0xF0 - 0xEE];
    struct RecordTable *table;
    u8 fillerF4[0xF6 - 0xF4];
    s16 timer;
    u8 fillerF8[0x110 - 0xF8];
    u8 status110;
    u8 status111;
    u8 filler112[0x114 - 0x112];
};

#endif // GUARD_STRUCT_REC_H
