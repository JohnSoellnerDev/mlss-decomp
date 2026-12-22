#ifndef GUARD_STRUCT_DMA_REGS_H
#define GUARD_STRUCT_DMA_REGS_H

#include "global.h"

struct DmaRegs
{
    vu32 src;
    vu32 dst;
    vu32 ctl;
};

#define DMA3_REGS ((struct DmaRegs *)REG_ADDR_DMA3SAD)

#endif // GUARD_STRUCT_DMA_REGS_H
