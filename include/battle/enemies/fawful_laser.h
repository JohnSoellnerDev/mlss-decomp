#ifndef GUARD_BATTLE_ENEMIES_FAWFUL_LASER_H
#define GUARD_BATTLE_ENEMIES_FAWFUL_LASER_H

#include "global.h"

struct Actor;

void fawful_laser_add_blocks(struct Actor *obj);
void fawful_laser_add_clock(struct Actor *obj);
void fawful_laser_count_down(struct Actor *obj);
void fawful_laser_shoot(struct Actor *obj);

void laser_block_start(struct Actor *obj);
void laser_block_come_down(struct Actor *obj);
void laser_block_hover(struct Actor *obj);
s32 laser_block_touch(struct Actor *obj, struct Actor *hitter, s32 face);

void sweep_laser_grow(struct Actor *obj);
void sweep_laser_sweep(struct Actor *obj);
void sweep_laser_stretch(struct Actor *obj);
void sweep_laser_fade(struct Actor *obj);
void sweep_laser_wait(struct Actor *obj);
void laser_block_leave(struct Actor *obj);
void fawful_laser_watch(struct Actor *obj);
s32 fawful_laser(struct Actor *obj);
void fawful_laser_end(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_FAWFUL_LASER_H */
