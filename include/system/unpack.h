#ifndef GUARD_SYSTEM_UNPACK_H
#define GUARD_SYSTEM_UNPACK_H

#include "global.h"

struct UnpackJob;

void unpack_reset(void);
bool submit_unpack_job(struct UnpackJob *job);
u32 read_packed_length(const u8 *src);
void unpack_init(void);

#endif /* GUARD_SYSTEM_UNPACK_H */
