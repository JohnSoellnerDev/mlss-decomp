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

extern void (*gUnpackTask)(void);
extern u8 gUnpackQueueCount;
extern struct UnpackJob *gUnpackQueue[]; /* unpack queue: jobs waiting to decompress */

#endif /* GUARD_STRUCT_UNPACK_JOB_H */
