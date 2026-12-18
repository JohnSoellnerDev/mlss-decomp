#ifndef GUARD_STRUCT_PAIR_FRAMES_H
#define GUARD_STRUCT_PAIR_FRAMES_H

#include "global.h"

/* What PairPart.frames points at. */
struct PairFrames
{
    u8 count;
    u8 filler1;
    u8 frame;
    u8 filler3;
    u16 keys; /* the keys that hold the current move */
    u8 filler6[0x10 - 0x6];
    u8 cnt10;
    u8 cnt11;
    u8 byte12;
    u8 filler13[0x16 - 0x13];
    u8 lo16 : 7;
    u8 bit16_7 : 1;
    u8 filler17;
};

#endif // GUARD_STRUCT_PAIR_FRAMES_H
