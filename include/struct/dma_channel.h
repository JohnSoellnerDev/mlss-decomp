#ifndef GUARD_STRUCT_DMA_CHANNEL_H
#define GUARD_STRUCT_DMA_CHANNEL_H

#include "global.h"

/* A DMA channel's control register: written as one word (word count and control bits), or the
 * control half (CNT_H) alone. */
union DmaCnt
{
    vu32 word;

    struct
    {
        vu16 count;
        vu16 control;
    } half;
};

/* The registers of one DMA channel (REG_ADDR_DMA0SAD + 12 * channel). */
struct DmaChannel
{
    vu32 sad;
    vu32 dad;
    union DmaCnt cnt;
};

#endif // GUARD_STRUCT_DMA_CHANNEL_H
