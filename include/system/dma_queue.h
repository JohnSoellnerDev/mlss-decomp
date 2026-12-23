#ifndef GUARD_SYSTEM_DMA_QUEUE_H
#define GUARD_SYSTEM_DMA_QUEUE_H

#include "global.h"

u32 dma_copy_or_queue(const void *src, void *dst, u32 len, u32 unit, u32 flags);
u32 dma_fill_or_queue(u32 value, void *dst, u32 len, u32 unit, u32 flags);
u32 dma_cancel_request(u32 dst);
void dma_queue_drain(void);

#endif /* GUARD_SYSTEM_DMA_QUEUE_H */
