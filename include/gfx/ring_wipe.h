#ifndef GUARD_GFX_RING_WIPE_H
#define GUARD_GFX_RING_WIPE_H

#include "global.h"

struct RingWipe;

u32 ring_wipe_start(struct RingWipe *wipe, u8 mode);
u32 ring_wipe_step(struct RingWipe *wipe);
void ring_wipe_end(struct RingWipe *wipe);
void ring_wipe_destroy(struct RingWipe *wipe, u32 destroyFlags);
struct RingWipe *ring_wipe_init(struct RingWipe *wipe);

#endif /* GUARD_GFX_RING_WIPE_H */
