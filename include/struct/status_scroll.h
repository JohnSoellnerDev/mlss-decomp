#ifndef GUARD_STRUCT_STATUS_SCROLL_H
#define GUARD_STRUCT_STATUS_SCROLL_H

#include "global.h"

/* Per-scanline BG1/BG2 scroll table of the status screen, fed to the registers by HBlank DMA. */
struct StatusScrollBits
{
    u8 on : 1; /* the bands scroll each frame */
    u8 b1 : 1;
    u8 b2 : 1;
    u8 mode3 : 2;
    u8 rest : 3;
} __attribute__((packed));

struct StatusScroll
{
    union
    {
        u8 byte;
        struct StatusScrollBits bits;
    } __attribute__((packed)) flags;

    u8 filler1;
    u16 top;
    s32 scroll[4];
    u16 lines[160][4];
};

#endif // GUARD_STRUCT_STATUS_SCROLL_H
