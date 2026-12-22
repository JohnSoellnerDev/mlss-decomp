#ifndef GUARD_HERO_FOCUS_FOLLOW_H
#define GUARD_HERO_FOCUS_FOLLOW_H

#include "global.h"

struct Actor;
struct LayerTileTask;

/* Enemy attacks: the three shock waves of Queen Bean (a slow one of 5 pictures, two quick ones of 9) and the
 * attacks of Wiggler: the two runs over the bros and the wave when it stamps on the ground. A wave is a ring of
 * picture nodes (Actor.node) that widens, ever faster, around the point where it started; the bros have to jump
 * over it. */

void queen_bean_slow_wave(struct Actor *self);
void queen_bean_slow_wave_spread(struct Actor *self);
void queen_bean_slow_end(struct Actor *self);
u32 queen_bean_slow_start(struct Actor *self);
void queen_bean_slow_raise(struct Actor *self);
void queen_bean_slow_strike(struct Actor *self);
void queen_bean_wave_b_send(struct Actor *self);
void queen_bean_wave_b_spread(struct Actor *self);
void queen_bean_wave_b_end(struct Actor *self);
u32 queen_bean_wave_b_start(struct Actor *self);
void queen_bean_wave_b_raise(struct Actor *self);
void queen_bean_wave_b_strike(struct Actor *self);
void queen_bean_wave_a_send(struct Actor *self);
void queen_bean_wave_a_spread(struct Actor *self);
void queen_bean_wave_a_end(struct Actor *self);
u32 queen_bean_wave_a_start(struct Actor *self);
void queen_bean_wave_a_raise(struct Actor *self);
void queen_bean_wave_a_strike(struct Actor *self);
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
s32 wiggler_part_contact_jump(struct Actor *body, struct Actor *partner, s32 kind);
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

#endif /* GUARD_HERO_FOCUS_FOLLOW_H */
