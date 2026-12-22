#ifndef GUARD_BATTLE_BATTLE_END_H
#define GUARD_BATTLE_BATTLE_END_H

#include "global.h"

struct TaskNode;

/* Battle-end checks, hero markers, the object chain and the results effects with the status display setup. */

u32 process_object_chain(void);
void world_mode_step(struct TaskNode *owner);
void state_update_hero_markers(struct TaskNode *owner);
void state_hero_anim_begin(struct TaskNode *owner);
void state_choose_hero(struct TaskNode *owner);
void state_check_slots(struct TaskNode *owner);
void state_wait_free_slots(struct TaskNode *owner);
void state_hero_fx_dispatch(struct TaskNode *owner);
void state_play_result_effects(struct TaskNode *owner);
void state_fig_flags_reset(struct TaskNode *owner);
void state_setup_status_display(struct TaskNode *owner);

#endif /* GUARD_BATTLE_BATTLE_END_H */
