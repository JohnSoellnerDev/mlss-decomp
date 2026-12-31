#ifndef GUARD_BATTLE_ENEMIES_WIGGLER_H
#define GUARD_BATTLE_ENEMIES_WIGGLER_H

#include "global.h"

struct Actor;
struct LayerTileTask;

void load_obj_palette_picture(s32 entry, s32 picture);

u32 wiggler_stamp_start(struct Actor *self);
u32 wiggler_run_start(struct Actor *self);
u32 wiggler_run_slow_start(struct Actor *self);

#endif /* GUARD_BATTLE_ENEMIES_WIGGLER_H */
