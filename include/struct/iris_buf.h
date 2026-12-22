#ifndef GUARD_STRUCT_IRIS_BUF_H
#define GUARD_STRUCT_IRIS_BUF_H

#include "global.h"

/* What the scenes' HBlank interrupts and DMA read per screen line (gIrisHblankBuf) */
struct IrisBuf
{
    s16 surfaceY; /* the surface's world y in pixels; below it BG2 is wavy (waveScroll) */
    s16 barLines; /* lines blacked out at the top and at the bottom */
    u16 win0h[0xE4]; /* REG_WIN0H */
    u16 color[0xE4]; /* backdrop colour */
    s16 waveScroll[0xE4]; /* BG2's horizontal scroll */
    u16 wavePhase;
};

#endif // GUARD_STRUCT_IRIS_BUF_H
