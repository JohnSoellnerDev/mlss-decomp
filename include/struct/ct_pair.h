#ifndef GUARD_STRUCT_CT_PAIR_H
#define GUARD_STRUCT_CT_PAIR_H

#include "global.h"

struct CtPair
{
    u8 filler0[0x28 - 0x0];
    struct FieldObj *entries[42];
    struct FieldObj *followD0;
    u8 fillerD4[0xF9 - 0xD4];
    u8 flagsF9;
    u8 fillerFA;
    u8 flagsFB;
    u8 fillerFC[0x10B - 0xFC];
    u8 count10B;
    u8 filler10C[0x10E - 0x10C];
    u8 pStart;
    u8 pCount;
    u8 aStart;
    u8 aCount;
    u8 cStart;
    u8 cCount;
    u8 eStart;
    u8 eCount;
    u8 fStart;
    u8 fCount;
    u8 filler118[0x11A - 0x118];
    u8 dStart;
    u8 dCount;
    u8 filler11C[0x12A - 0x11C];
    u8 action;
    u8 filler12B[0x200 - 0x12B];
    struct FieldObj *subs[2];
    u8 flags208;
    u8 flags209;
    u8 filler20A[0x246 - 0x20A];
    u8 state246;
    u8 filler247[0x2B8 - 0x247];
    u8 flags2B8;
    u8 filler2B9[0x2BC - 0x2B9];
};

#endif // GUARD_STRUCT_CT_PAIR_H
