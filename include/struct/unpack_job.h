#ifndef GUARD_STRUCT_UNPACK_JOB_H
#define GUARD_STRUCT_UNPACK_JOB_H

#include "global.h"

/* Packed data to decompress, handed to table_register. */
struct UnpackJob
{
    u32 state; /* UNPACK_* */
    const void *src; /* packed data */
    void *dst; /* where it unpacks to; also the job's key in the queue */
    u32 unkC;
};

/* UnpackJob.state */
#define UNPACK_DONE 0 /* unpacked */
#define UNPACK_PENDING 1 /* to submit */
#define UNPACK_QUEUED 2 /* waiting in gUnpackQueue */

#endif // GUARD_STRUCT_UNPACK_JOB_H
