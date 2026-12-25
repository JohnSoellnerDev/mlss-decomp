#ifndef GUARD_BATTLE_ENEMIES_WIGGLER_H
#define GUARD_BATTLE_ENEMIES_WIGGLER_H

#include "global.h"

struct Actor;
struct LayerTileTask;

void wiggler_run_slow_come(struct Actor *self);

void wiggler_run_slow_wait(struct Actor *self);
void wiggler_run_slow_over(struct Actor *self);
void load_obj_palette_picture(s32 entry, s32 picture);
void wiggler_run_come(struct Actor *self);
void wiggler_run_wait(struct Actor *self);
void wiggler_run_over(struct Actor *self);

void wiggler_wave_draw_task(struct LayerTileTask *task);
void wiggler_stamp_wave(struct Actor *self);
void wiggler_wave_spread(struct Actor *self);
void wiggler_wave_start_draw(struct Actor *self);

s32 wiggler_part_contact_jump(struct Actor *body, struct Actor *partner, s32 face);
u32 wiggler_stamp_start(struct Actor *self);
u32 wiggler_run_start(struct Actor *self);
u32 wiggler_run_slow_start(struct Actor *self);

void wiggler_stamp_end(struct Actor *self);
void wiggler_stamp_rear_up(struct Actor *self);
void wiggler_run_approach(struct Actor *self);
void wiggler_hurt_run(struct Actor *self);
void wiggler_run_slow_approach(struct Actor *self);
void wiggler_stamp_wave_feet(struct Actor *self);
void wiggler_stamp_wave_feet_2(struct Actor *self);
void wiggler_stamp_wave_feet_3(struct Actor *self);
void wiggler_stamp_drop(struct Actor *self);

#endif /* GUARD_BATTLE_ENEMIES_WIGGLER_H */
