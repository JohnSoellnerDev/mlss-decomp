#ifndef GUARD_STRUCT_DMA_CHANNEL_H
#define GUARD_STRUCT_DMA_CHANNEL_H

#include "global.h"

struct DmaChannel
{
    vu32 sad;
    vu32 dad;
    vu16 cntL;
    vu16 cntH;
};

#endif // GUARD_STRUCT_DMA_CHANNEL_H
