#ifndef GUARD_STRUCT_UNPACK_JOB_H
#define GUARD_STRUCT_UNPACK_JOB_H

#include "global.h"

/* Packed data to decompress, handed to submit_unpack_job. */
struct UnpackJob
{
    u32 state;            /* UNPACK_* */
    const void *src;      /* packed data */
    void *dst;            /* where it unpacks to; also the job's key in the queue */
    void (*onDone)(void); /* called without interrupts when it is unpacked; no job has one */
};

/* UnpackJob.state */
#define UNPACK_DONE    0 /* unpacked */
#define UNPACK_PENDING 1 /* to submit */
#define UNPACK_QUEUED  2 /* waiting in gUnpackQueue */

/* The unpack task (system/unpack_task.s) and what is saved of it while it does not run */
extern u8 gUnpackSuspended;
extern u32 gUnpackRegs[16]; /* r0-r12 and CPSR */
extern u32 gUnpackSp;
extern u32 gMainSp;
extern u32 gUnpackPc;
extern void (*gUnpackTask)(void);
extern u8 gUnpackRunning;

/* Its queue (system/unpack.cpp) */
extern u8 gUnpackQueueCount;
extern void (*gRamDecompressRoutine)(const void *src, void *dst); /* the unpacking function, copied to RAM */
extern UnpackJob *gUnpackQueue[]; /* unpack queue: jobs waiting to decompress */
extern u8 gUnpackQueueHead;       /* the slot the search for a free one starts at */

#endif /* GUARD_STRUCT_UNPACK_JOB_H */
