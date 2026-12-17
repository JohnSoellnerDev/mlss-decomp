#ifndef GUARD_BATTLE_BATTLE_END_H
#define GUARD_BATTLE_BATTLE_END_H

#include "global.h"

struct StateOwner;

/* Battle-end checks, hero markers, the object chain and the results effects with the status display setup. */

u32 process_object_chain(void);
void world_mode_step(struct StateOwner *owner);
void state_update_hero_markers(struct StateOwner *owner);
void state_hero_anim_begin(struct StateOwner *owner);
void state_choose_hero(struct StateOwner *owner);
void state_check_slots(struct StateOwner *owner);
void state_wait_free_slots(u32 *owner);
void state_hero_fx_dispatch(struct StateOwner *owner);
void state_play_result_effects(struct StateOwner *owner);
void state_fig_flags_reset(struct StateOwner *owner);
void state_setup_status_display(struct StateOwner *owner);

#endif /* GUARD_BATTLE_BATTLE_END_H */
