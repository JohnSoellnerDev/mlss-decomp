#ifndef GUARD_GFX_SCREEN_WIPE_H
#define GUARD_GFX_SCREEN_WIPE_H

#include "global.h"

struct ShapeTask;

/* Screen-wipe (iris) task: starts the wipe shape, redraws it every frame and releases it. */

/* starts a screen wipe task of shape `shape` lasting `duration` frames (see actor/link_anim.c) */
struct ShapeTask *spawn_kind_sprite(struct ShapeTask *obj, u8 taskKind, const u8 *tag, u8 kind, u16 duration,
                                    void *shape, u32 window, u32 windowArg, void (*release)(void *shape));
void iris_timer_step(struct ShapeTask *task);
void sprite_release(struct ShapeTask *task, u32 freeMem);

#endif /* GUARD_GFX_SCREEN_WIPE_H */
