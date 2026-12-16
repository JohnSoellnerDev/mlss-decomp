#ifndef GUARD_STRUCT_STATUS_SCROLL_H
#define GUARD_STRUCT_STATUS_SCROLL_H

#include "global.h"

/* Per-scanline BG1/BG2 scroll table of the status screen, fed to the registers by HBlank DMA. */
struct StatusScroll
{
    u8 flags;
    u8 filler1;
    u16 top;
    s32 scroll[4];
    u16 lines[160][4];
};

#endif // GUARD_STRUCT_STATUS_SCROLL_H
