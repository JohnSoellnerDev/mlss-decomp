/* Copying and filling by DMA: at once, or queued until the next VBlank. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "struct/sys.h"
#include "system/dma_queue.h"
#include "system/ram_routines.h"

struct DmaQueueEntry
{
    u32 src;           /* or the fill value */
    u32 dst;
    u32 len : 19;      /* bytes */
    u8 isFill : 1;     /* a fill (src is the value), not a copy */
    u8 is32 : 1;       /* unit 0x20: 32-bit transfer */
    u8 keep : 1;       /* kept in the queue after it ran */
    u32 unused8_22 : 10;
    u32 control;       /* of DMA3 */
};

/* Copies len bytes in units of 16 or 32 bits. flags 2: at once; 0: in the next VBlank; 1: in every
   VBlank. Returns 0 if the queue is full. */
u32 dma_copy_or_queue(const void *src, void *dst, u32 len, u32 unit, u32 flags)
{
    if (flags == 2)
    {
        if (unit == 0x20)
        {
            if (gSys.cpuCopy)
            {
                MEM_COPY(src, dst, len);
            }
            else
            {
                DmaCopy32(3, src, dst, len);
            }
        }
        else if (gSys.cpuCopy)
        {
            CpuCopy16(src, dst, len);
        }
        else
        {
            DmaCopy16(3, src, dst, len);
        }
    }
    else
    {
        struct DmaQueueEntry *e;
        u32 i;
        u32 is32;
        u32 ctl;

        REG_IME = 0;
        e = gSys.dmaQueue;
        for (i = 0x80; i != 0; i--, e++)
        {
            if (e->dst != 0)
            {
                if (e->dst != (u32)dst)
                    continue;
            }
            else
            {
                do
                {
                    gSys.dmaCount++;
                } while (0);
            }
            e->src = (u32)src;
            e->dst = (u32)dst;
            e->len = len;
            e->isFill = 0;
            is32 = unit == 0x20;
            e->is32 = is32;
            e->keep = flags;
            if (unit == 0x20)
            {
                u32 count = len;

                count >>= 2;
                ctl = 0x84000000 | count;
            }
            else
            {
                u32 count = len;

                count >>= 1;
                ctl = 0x80000000 | count;
            }
            e->control = ctl;
            REG_IME = 1;
            return 1;
        }
        REG_IME = 1;
        return 0;
    }
    return 1;
}

/* Like dma_copy_or_queue, but fills with a value. */
u32 dma_fill_or_queue(u32 value, void *dst, u32 len, u32 unit, u32 flags)
{
    vu16 fill;

    if (flags == 2)
    {
        if (unit == 0x20)
        {
            MEM_FILL(value, dst, len);
        }
        else if (gSys.cpuCopy)
        {
            fill = value;
            cpu_set((void *)&fill, dst, CPU_SET_SRC_FIXED | ((len / 2) & 0x1FFFFF));
        }
        else
        {
            fill = value;
            DmaSet(3, &fill, dst, ((DMA_ENABLE | DMA_SRC_FIXED) << 16) | len / 2);
        }
    }
    else
    {
        struct DmaQueueEntry *e;
        u32 i;
        u32 is32;
        u32 ctl;

        REG_IME = 0;
        e = gSys.dmaQueue;
        for (i = 0x80; i != 0; i--, e++)
        {
            if (e->dst != 0)
            {
                if (e->dst != (u32)dst)
                    continue;
            }
            else
            {
                gSys.dmaCount++;
            }
            e->src = value;
            e->dst = (u32)dst;
            e->len = len;
            e->isFill = 1;
            is32 = unit == 0x20;
            e->is32 = is32;
            e->keep = flags;
            if (unit == 0x20)
            {
                u32 count = len;

                count >>= 2;
                ctl = 0x85000000 | count;
            }
            else
            {
                u32 count = len;

                count >>= 1;
                ctl = 0x81000000 | count;
            }
            e->control = ctl;
            REG_IME = 1;
            return 1;
        }
        REG_IME = 1;
        return 0;
    }
    return 1;
}

/* Takes the entry for dst out of the DMA queue. */
u32 dma_cancel_request(u32 dst)
{
    s32 i;
    s32 j;

    for (i = 0; i < gSys.dmaCount; i++)
    {
        if (gSys.dmaQueue[i].dst == dst)
        {
            struct DmaQueueEntry *q;

            REG_IME = 0;
            for (j = i + 1; i < gSys.dmaCount - 1; i++, j++)
            {
                q = gSys.dmaQueue;
                q[i] = q[j];
            }
            {
                u32 zero = 0;

                q = gSys.dmaQueue;
                q[i].src = zero;
                q[i].dst = zero;
            }
            gSys.dmaCount--;
            REG_IME = 1;
            return 1;
        }
    }
    return 0;
}

/* Moves the next request behind the free entry e, number i of the queue, into it. Returns the number of the
   entry the request came from, or dmaCount if there is none. */
static inline s32 dma_queue_fill_gap(struct DmaQueueEntry *e, s32 i)
{
    s32 j = i;
    struct DmaQueueEntry *f = e;

    while (j < gSys.dmaCount)
    {
        j++;
        f++;
        if (j < gSys.dmaCount && f->dst != 0)
        {
            *e = *f;
            f->dst = 0;
            return j;
        }
    }
    return j;
}

/* Runs the queue as far as the VBlank lasts, drops the entries that are done and closes the gaps. */
void dma_queue_drain(void)
{
    struct DmaQueueEntry *e;
    s32 i;
    u16 fill;
    struct DmaQueueEntry *p;
    s32 count;

    if (!gSys.cpuCopy)
    {
        u32 n;

        e = gSys.dmaQueue;
        for (n = gSys.dmaCount; n != 0 && !((REG_DISPSTAT ^ 1) & 1); n--, e++)
        {
            if (e->isFill == 0)
            {
                DmaSet(3, e->src, e->dst, e->control);
            }
            else if (e->is32 != 0)
            {
                MEM_FILL(e->src, (void *)e->dst, e->len);
            }
            else
            {
                u16 *fp = &fill;

                *fp = e->src;
                DmaSet(3, fp, e->dst, e->control);
            }
            if (e->keep == 0)
                e->dst = 0;
        }
    }
    else
    {
        u32 n;

        e = gSys.dmaQueue;
        for (n = gSys.dmaCount; n != 0 && !((REG_DISPSTAT ^ 1) & 1); n--, e++)
        {
            if (e->isFill == 0)
            {
                if (e->is32 != 0)
                    MEM_COPY((void *)e->src, (void *)e->dst, e->len);
                else
                    CpuCopy16((void *)e->src, (void *)e->dst, e->len);
            }
            else if (e->is32 != 0)
            {
                MEM_FILL(e->src, (void *)e->dst, e->len);
            }
            else
            {
                fill = e->src;
                cpu_set(&fill, (void *)e->dst, CPU_SET_SRC_FIXED | e->len / 2);
            }
            if (e->keep == 0)
                e->dst = 0;
        }
    }

    for (i = 0, e = gSys.dmaQueue; i < gSys.dmaCount - 1; i++, e++)
    {
        if (e->dst == 0)
        {
            if (dma_queue_fill_gap(e, i) == gSys.dmaCount)
                break;
        }
    }
    count = 0;
    p = gSys.dmaQueue;
    while (p->dst != 0)
    {
        p++;
        count++;
    }
    gSys.dmaCount = count;
}
