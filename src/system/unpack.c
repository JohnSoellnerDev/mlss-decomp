/* The queue of packed data that is decompressed in the frame task. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "struct/unpack_job.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/unpack.h"

#define HEAP_TAG_UNPACK (gHeapTags + 0x48)

/* Size of the decompression queue gUnpackQueue (a ring) */
#define UNPACK_QUEUE_SIZE 32

extern u32 gUnpackSp; /* the stack pointer of gUnpackTask while it does not run */
extern const u8 decompress[];
extern const u8 decompress_end[];
/* the RAM copy of decompress */
extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern u8 gUnpackQueueHead; /* unpack queue head: the slot the search for a free one starts at */

void unpack_reset(void)
{
    gUnpackSuspended = 0;
    gUnpackSp = gUnpackStackTop;
    gUnpackTask = NULL;
}

/* Decompresses a block: queued for the time a frame has left, or at once when gUnpackTask is NULL. Returns 1 if
 * the job was queued. */
u32 submit_unpack_job(struct UnpackJob *job)
{
    if (gUnpackTask == unpack_queue_run)
    {
        if (job->state <= UNPACK_PENDING)
        {
            s32 slot = gUnpackQueueHead;
            s32 tries;

            for (tries = 0; tries < UNPACK_QUEUE_SIZE; tries++)
            {
                struct UnpackJob *queued = gUnpackQueue[slot];

                if (queued == NULL)
                    goto found;
                if (queued->dst == job->dst)
                    break; /* already waiting */
                if (gUnpackQueue[slot] == NULL)
                {
                found:
                    gUnpackQueue[slot] = job;
                    job->state = UNPACK_QUEUED;
                    gUnpackQueueCount++;
                    return 1;
                }
                slot++;
                slot %= UNPACK_QUEUE_SIZE;
            }
        }
    }
    else
    {
        gRamDecompressRoutine(job->src, job->dst);
        job->state = UNPACK_DONE;
    }
    return 0;
}

/* The unpacked size at the start of packed data: bits 6-7 of the first byte are the number of bytes that
   follow. */
u32 read_packed_length(const u8 *src)
{
    u32 value = src[0];
    u32 extra = value >> 6;
    s32 shift;
    u32 count;

    value &= 0x3F;
    if (extra != 0)
    {
        shift = 6;
        count = extra;
        do
        {
            extra = *(++src);
            value += extra << shift;
            shift += 8;
        } while ((--count) != 0);
    }
    value += 1;
    return value;
}

/* Copies the decompression routine to RAM and starts the queue. */
void unpack_init(void)
{
    s32 len = (u32)decompress_end;
    u8 *buf;

    len -= (u32)decompress;
    buf = heap_new_array(len, 0, HEAP_TAG_UNPACK, 0);
    gRamDecompressRoutine = (void (*)(const void *, void *))buf;
    if (len < 0)
        len += 3;
    CpuCopy32(decompress, buf, (u32)len);
    gUnpackTask = unpack_queue_run;
    gUnpackQueueHead = 0;
    gUnpackQueueCount = 0;
}
