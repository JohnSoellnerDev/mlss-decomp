#ifndef GUARD_SYSTEM_UNPACK_H
#define GUARD_SYSTEM_UNPACK_H

#include "global.h"
#include "struct/unpack_job.h"

void unpack_reset(void);
bool submit_unpack_job(UnpackJob *job);
u32 read_packed_length(const u8 *src);
void unpack_init(void);

#endif /* GUARD_SYSTEM_UNPACK_H */
