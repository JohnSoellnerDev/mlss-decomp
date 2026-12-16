#ifndef GUARD_STRUCT_FADE_H
#define GUARD_STRUCT_FADE_H

#include "global.h"

struct Fade
{
    u8 filler0[0x18 - 0x0];
    const void *cb18;
    u8 unk1C;
    u8 filler1D[0x24 - 0x1D];
    struct TaskObj *unk24;
    u8 unk28; /* the cursor of the two-choice prompt: 0 or 1 (fade_tick) */
    u8 filler29;
    u16 unk2A; /* the BLDY shadow (gUnk_02000054) before fade_start, put back by fade_end */
    u16 unk2C; /* the BLDCNT shadow (gUnk_02000050) before fade_start, put back by fade_end */
    u16 unk2E; /* brightness, 8.8 fixed point: starts at 0x1000 (16) and drops 1/16 a frame */
};

#endif // GUARD_STRUCT_FADE_H
