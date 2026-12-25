#ifndef GUARD_GBA_MACRO_H
#define GUARD_GBA_MACRO_H

// The SDK's macros for copying and filling memory with the BIOS and with DMA. Sizes are in bytes.

#define CPU_SET_SRC_FIXED 0x01000000
#define CPU_SET_16BIT     0x00000000
#define CPU_SET_32BIT     0x04000000

#define CPU_FILL(value, dst, size, bit)                                                    \
    {                                                                                      \
        vu##bit tmp = (vu##bit)(value);                                                    \
        cpu_set((void *)&tmp, dst,                                                         \
                CPU_SET_##bit##BIT | CPU_SET_SRC_FIXED | ((size) / (bit / 8) & 0x1FFFFF)); \
    }

#define CpuFill16(value, dst, size) CPU_FILL(value, dst, size, 16)
#define CpuFill32(value, dst, size) CPU_FILL(value, dst, size, 32)

// CpuFill32 with a variable of the caller that holds the value
#define CpuFillFrom(var, value, dst, size)                                               \
    {                                                                                    \
        var = value;                                                                     \
        cpu_set(&var, dst, CPU_SET_SRC_FIXED | CPU_SET_32BIT | ((size) / 4 & 0x1FFFFF)); \
    }

#define CPU_COPY(src, dst, size, bit) cpu_set(src, dst, CPU_SET_##bit##BIT | ((size) / (bit / 8) & 0x1FFFFF))
#define CpuCopy16(src, dst, size)     CPU_COPY(src, dst, size, 16)
#define CpuCopy32(src, dst, size)     CPU_COPY(src, dst, size, 32)

// 8 words at a time
#define CpuFastFill(value, dst, size)                                                 \
    {                                                                                 \
        vu32 tmp = (vu32)(value);                                                     \
        cpu_fast_set((void *)&tmp, dst, CPU_SET_SRC_FIXED | ((size) / 4 & 0x1FFFFF)); \
    }

#define CpuFastCopy(src, dst, size) cpu_fast_set(src, dst, (size) / 4 & 0x1FFFFF)

#define DmaSet(channel, src, dst, control)                  \
    {                                                       \
        vu32 *dmaRegs = (vu32 *)REG_ADDR_DMA##channel##SAD; \
        dmaRegs[0] = (vu32)(src);                           \
        dmaRegs[1] = (vu32)(dst);                           \
        dmaRegs[2] = (vu32)(control);                       \
        dmaRegs[2];                                         \
    }

#define DmaCopy32(channel, src, dst, size) \
    DmaSet(channel, src, dst, ((DMA_ENABLE | DMA_32BIT) << 16) | ((size) / 4))
#define DmaCopy16(channel, src, dst, size) DmaSet(channel, src, dst, (DMA_ENABLE << 16) | ((size) / 2))

#define DmaFill32(channel, value, dst, size)                                                         \
    {                                                                                                \
        vu32 tmp = (vu32)(value);                                                                    \
        DmaSet(channel, &tmp, dst, ((DMA_ENABLE | DMA_32BIT | DMA_SRC_FIXED) << 16) | ((size) / 4)); \
    }

#define DmaFill16(channel, value, dst, size)                                             \
    {                                                                                    \
        vu16 tmp = (vu16)(value);                                                        \
        DmaSet(channel, &tmp, dst, ((DMA_ENABLE | DMA_SRC_FIXED) << 16) | ((size) / 2)); \
    }

// DmaSet without reading the control register back
#define DMA_START(channel, src, dst, control)               \
    {                                                       \
        vu32 *dmaRegs = (vu32 *)REG_ADDR_DMA##channel##SAD; \
        REG_DMA##channel##CNT_H = 0;                        \
        dmaRegs[0] = (vu32)(src);                           \
        dmaRegs[1] = (vu32)(dst);                           \
        dmaRegs[2] = (vu32)(control);                       \
    }

// Stops a repeating DMA
#define DmaStop(channel)                                            \
    {                                                               \
        vu16 *dmaRegs = (vu16 *)REG_ADDR_DMA##channel##SAD;         \
        dmaRegs[5] &= ~(DMA_START_MASK | DMA_DREQ_ON | DMA_REPEAT); \
        dmaRegs[5] &= ~DMA_ENABLE;                                  \
        dmaRegs[5];                                                 \
    }

// Switches an interrupt (IRQ_*) on or off and forgets a pending one.
#define IRQ_ON(irq)      \
    {                    \
        REG_IME = 0;     \
        REG_IE |= (irq); \
        REG_IF |= (irq); \
        REG_IME = 1;     \
    }

#define IRQ_OFF(irq)      \
    {                     \
        REG_IME = 0;      \
        REG_IE &= ~(irq); \
        REG_IF |= (irq);  \
        REG_IME = 1;      \
    }

#endif // GUARD_GBA_MACRO_H
