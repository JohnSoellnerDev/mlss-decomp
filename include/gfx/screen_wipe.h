#ifndef GUARD_GFX_SCREEN_WIPE_H
#define GUARD_GFX_SCREEN_WIPE_H

#include "global.h"

struct WipeTask;

/* Screen wipes: a shape opens or closes over the whole screen (enum WipeKind). */

struct WipeTask *wipe_init(struct WipeTask *obj, u8 taskKind, const u8 *tag, u8 kind, u16 duration,
                           void *shape, u32 window, u32 windowArg, void (*release)(void *shape));
void wipe_step(struct WipeTask *task);
void wipe_destroy(struct WipeTask *task, u32 freeMem);

#endif /* GUARD_GFX_SCREEN_WIPE_H */
