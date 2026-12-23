#ifndef GUARD_MINIGAME_OLD_CART_STEPS_H
#define GUARD_MINIGAME_OLD_CART_STEPS_H

#include "global.h"

struct CartNextStep;
struct CartReadyStep;
struct CartStep;
struct OldCartEndStep;
struct OldCartGame;

s32 old_cart_setup_step_run(struct CartStep *prevStep, struct OldCartGame *game);
s32 old_cart_ready_step_run(struct CartReadyStep *step, struct OldCartGame *game);
s32 old_cart_play_step_run(struct CartStep *step, struct OldCartGame *game);
struct CartStep *old_cart_next_step_init(struct CartNextStep *step, struct OldCartGame *game);
s32 old_cart_next_step_run(struct CartNextStep *step, struct OldCartGame *game);
s32 old_cart_end_step_run(struct OldCartEndStep *step, struct OldCartGame *game);
struct CartStep *old_cart_ready_step_init(struct CartReadyStep *step);
void old_cart_step_init(struct CartStep *step);

#endif /* GUARD_MINIGAME_OLD_CART_STEPS_H */
