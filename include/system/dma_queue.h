#ifndef GUARD_SYSTEM_DMA_QUEUE_H
#define GUARD_SYSTEM_DMA_QUEUE_H

#include "global.h"

/* When a DMA runs */
enum DmaWhen
{
    DMA_NEXT_VBLANK,
    DMA_EVERY_VBLANK, /* it stays in the queue */
    DMA_AT_ONCE
};

struct DmaQueueEntry
{
    u32 src;           /* or the fill value */
    u32 dst;
    u32 len : 19;      /* bytes */
    u8 isFill : 1;     /* a fill (src is the value), not a copy */
    u8 is32 : 1;       /* 32-bit transfer */
    u8 keep : 1;       /* kept in the queue after it ran */
    u32 unused8_22 : 10;
    u32 control;       /* of DMA3 */
};

#define DMA_QUEUE_ENTRIES 128

u32 dma_copy_or_queue(const void *src, void *dst, u32 len, u32 bits, u32 when);
u32 dma_fill_or_queue(u32 value, void *dst, u32 len, u32 bits, u32 when);
u32 dma_cancel_request(u32 dst);
void dma_queue_drain(void);

#endif /* GUARD_SYSTEM_DMA_QUEUE_H */
