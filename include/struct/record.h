#ifndef GUARD_STRUCT_RECORD_H
#define GUARD_STRUCT_RECORD_H

#include "global.h"

/* Record.unk17E as bits */
struct RecordUnk17EBits
{
    u8 bit0 : 1;
    u8 b1 : 1;
    u8 unused2 : 6;
} __attribute__((packed));

union RecordUnk17EByte
{
    u8 byte;
    struct RecordUnk17EBits bits;
} __attribute__((packed));

struct Record
{
    u8 filler0[0x14 - 0x0];
    u16 unk14[3];
    u16 unk1A; /* frames of a wait: the reload value of a countdown, and the look interval */
    u8 filler1C[0x22 - 0x1C];
    u8 unk22;  /* hover enemies: bob amplitude */
    u8 unk23;  /* hover enemies: bob speed */
    u16 unk24; /* hover enemies: hover height above the ground, 16 px units */
    u16 unk26; /* hover enemies: how fast the hover height is reached (24.8 per frame) */
    u8 filler28[0x2E - 0x28];
    u16 unk2E;
    u16 unk30;
    u16 unk32;
    u16 unk34;
    u16 speeds[4]; /* glide enemies: [0] is the chance (0-99, signed) of starting a glide */
    u8 unk3E;
    u8 filler3F[0x46 - 0x3F];
    u8 unk46;
    u8 filler47[0x4A - 0x47];
    u16 unk4A[1];
    u16 unk4C;
    u8 filler4E[0x54 - 0x4E];
    u8 unk54;
    u8 filler55[0xA0 - 0x55];
    u16 unkA0;
    u8 fillerA2[0x140 - 0xA2];
    void *unk140;
    u8 filler144[0x158 - 0x144];
    u32 unk158;
    u32 unk15C;
    u8 filler160[0x17E - 0x160];
    union RecordUnk17EByte unk17E;
    u8 filler17F;
};

#endif // GUARD_STRUCT_RECORD_H
