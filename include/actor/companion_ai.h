#ifndef GUARD_ACTOR_COMPANION_AI_H
#define GUARD_ACTOR_COMPANION_AI_H

#include "global.h"
#include "struct/vtable.h"

struct FieldObj;
struct Room;

/* Behaviours of enemies on the map, one group of functions per species (gEntityModeDataTable 34 to 43): the
 * drifters, an unused sibling of the Blooper; the hidden Blooper that dives at the bros; the fish in the sand
 * of Teehee Valley; the Ice Snifit; the Glurp; the Gunner Guy, whose other half is in companion_zone.c. */

void drifter_start_chase(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut);
u8 drifter_bro_in_reach(struct Room *owner, struct FieldObj *ent);
void hidden_blooper_appear(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut);
void hidden_blooper_first_dive(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut);
void hidden_blooper_first_drop(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut);
void hidden_blooper_start_chase(struct Room *owner, struct FieldObj *ent, EnemyFn *stateOut);
void hidden_blooper_start_drop(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void hidden_blooper_start_home(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void hidden_blooper_go_home(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void hidden_blooper_leave(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void buried_fish_chase_unused(struct Room *parent, struct FieldObj *obj);
void buried_fish_emerge(struct Room *parent, struct FieldObj *obj);
void buried_fish_leap(struct Room *parent, struct FieldObj *obj);
void buried_fish_dig_in(struct Room *parent, struct FieldObj *obj);
void buried_fish_wander(struct Room *parent, struct FieldObj *obj);
void buried_fish_chase(struct Room *parent, struct FieldObj *obj);
void buried_fish_shake(struct Room *parent, struct FieldObj *obj);
void buried_fish_hop_off(struct Room *parent, struct FieldObj *obj);
void buried_fish_set_handler(struct Room *parent, struct FieldObj *obj, u8 state);
void buried_fish_play_state(struct Room *parent, struct FieldObj *obj, u8 state);
void buried_fish_set_timers(struct Room *parent, struct FieldObj *obj, u8 state);
void buried_fish_set_state(struct Room *parent, struct FieldObj *obj, u8 state);
u32 buried_fish_bro_in_reach(struct Room *owner, struct FieldObj *other);
void buried_fish_leap_upright(struct Room *parent, struct FieldObj *obj);
void buried_fish_go_home(struct Room *parent, struct FieldObj *obj);
void buried_fish_start(struct Room *parent, struct FieldObj *obj);
void hidden_blooper_hide(struct Room *parent, struct FieldObj *obj, EnemyFn *handlers);
void hidden_blooper_start_leave(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void hidden_blooper_drop_on_way_home(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void hidden_blooper_drop(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void hidden_blooper_chase(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void hidden_blooper_first_chase(struct Room *parent, struct FieldObj *obj, EnemyFn *stateOut);
void hidden_blooper_reset(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void hidden_blooper_start(struct FieldObj *parent, struct FieldObj *obj);
void drifter_chase(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot);
void drifter_sink(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot);
void drifter_wander(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot);
void drifter_start_wander(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot);
void drifter_start(struct FieldObj *parent, struct FieldObj *obj);
void drifter_chase_unused(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot);
void drifter_drop_low_unused(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot);
void drifter_wander_unused(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot);
void drifter_start_wander_unused(struct Room *parent, struct FieldObj *obj, EnemyFn *handlerSlot);
void blooper_start(struct FieldObj *parent, struct FieldObj *obj);
void hidden_blooper_wait(struct Room *owner, struct FieldObj *ent, EnemyFn *out);
void drifter_start_drop(struct Room *parent, struct FieldObj *obj, EnemyFn *stateOut);
void drifter_start_sink_on(struct Room *parent, struct FieldObj *obj, EnemyFn *nextState);
void drifter_start_drop_unused(struct Room *parent, struct FieldObj *ent, EnemyFn *nextState);
void drifter_start_sink_on_unused(struct Room *parent, struct FieldObj *ent, EnemyFn *nextState);
void drifter_drop(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void drifter_sink_on(struct Room *owner, struct FieldObj *obj, EnemyFn *nextHandler);
void drifter_drop_unused(struct Room *parent, struct FieldObj *ent, EnemyFn *stateOut);
void ice_snifit_shot_init(struct FieldObj *ent);
void ice_snifit_start_stroll(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void ice_snifit_stroll(struct Room *owner, struct FieldObj *obj, EnemyFn *slot);
void ice_snifit_start_chase(struct Room *owner, struct FieldObj *obj, EnemyFn *slot);
void ice_snifit_chase(struct Room *owner, struct FieldObj *obj, EnemyFn *slot);
void ice_snifit_face_bro(struct Room *owner, struct FieldObj *obj, EnemyFn *nextHandler);
void ice_snifit_aim(struct Room *leader, struct FieldObj *obj, EnemyFn *nextAi);
void ice_snifit_throw_ahead(struct Room *unused, struct FieldObj *obj, EnemyFn *slot);
void ice_snifit_shot_slide(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void ice_snifit_throw_up(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void ice_snifit_shot_rise(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void ice_snifit_shot_aim(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void ice_snifit_shot_drop(struct Room *unused, struct FieldObj *obj, EnemyFn *slot);
void glurp_start(void *parent, struct FieldObj *obj);
void glurp_lurk(struct Room *owner, struct FieldObj *obj, EnemyFn *slot);
void glurp_grow(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void glurp_start_crawl(struct Room *owner, struct FieldObj *obj, EnemyFn *slot);
void glurp_crawl(struct Room *owner, struct FieldObj *obj, EnemyFn *slot);
void glurp_start_bite(struct Room *owner, struct FieldObj *obj, EnemyFn *nextHandler);
void glurp_bite(struct Room *parent, struct FieldObj *obj, EnemyFn *nextHandler);
void glurp_bite_back_down(struct Room *parent, struct FieldObj *obj, EnemyFn *slot);
void glurp_load_params(struct FieldObj *obj);
void glurp_face_movement(struct Room *owner, struct FieldObj *obj);
void glurp_play_bite_backwards(struct Room *parent, struct FieldObj *obj);
void glurp_play_crawl(struct FieldObj *obj, u8 mode);
void glurp_start_wander(struct Room *parent, struct FieldObj *obj, EnemyFn *nextState);
u32 glurp_is_in_home(struct FieldObj *obj);
void glurp_bite_end(struct Room *parent, struct FieldObj *obj, EnemyFn *nextHandler);
void glurp_go_home(struct Room *parent, struct FieldObj *obj, EnemyFn *next_handler);
void entity_mode_42_noop(void);
void ice_snifit_start_standing(void *parent, struct FieldObj *obj);
void ice_snifit_start(void *parent, struct FieldObj *obj);
void glurp_wander(struct Room *parent, struct FieldObj *obj, EnemyFn *nextHandler);
void gunner_guy_start(struct Room *parent, struct FieldObj *obj);
void gunner_guy_run(struct Room *owner, struct FieldObj *companion);
void gunner_guy_watch(struct Room *owner, struct FieldObj *obj, EnemyFn *slot);
void gunner_guy_start_shot(struct Room *owner, struct FieldObj *obj, EnemyFn *slot);
void gunner_guy_follow_bro(struct Room *owner, struct FieldObj *obj, EnemyFn *handler);
void gunner_guy_load_params(struct FieldObj *obj);
void gunner_guy_rest(struct FieldObj *obj, EnemyFn *handlers);
void gunner_shot_init(struct FieldObj *obj);
void gunner_shot_launch(struct FieldObj *obj, u8 kind);
u32 gunner_guy_bro_ahead_unused(void *self, struct FieldObj *obj, struct FieldObj *other);
u8 gunner_guy_bro_beside(struct FieldObj *obj, struct FieldObj *other);

#endif /* GUARD_ACTOR_COMPANION_AI_H */
