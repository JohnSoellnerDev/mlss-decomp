#ifndef GUARD_ACTOR_COMPANION_AI_H
#define GUARD_ACTOR_COMPANION_AI_H

#include "global.h"
#include "struct/vtable.h"

struct FieldObj;
struct EnemySteps;
struct Room;

/* Behaviours of enemies on the map, one group of functions per species (gEntityModeDataTable 34 to 43): the
 * drifters, an unused sibling of the Blooper; the hidden Blooper that dives at the bros; the fish in the sand
 * of Teehee Valley; the Ice Snifit; the Glurp; the Gunner Guy, whose other half is in companion_zone.c. */

void drifter_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
u8 drifter_bro_in_reach(struct Room *room, struct FieldObj *enemy);
void hidden_blooper_appear(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_first_dive(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_first_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_start_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_start_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_go_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_leave(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void buried_fish_chase_unused(struct Room *room, struct FieldObj *enemy);
void buried_fish_emerge(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void buried_fish_leap(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void buried_fish_dig_in(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void buried_fish_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void buried_fish_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void buried_fish_shake(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void buried_fish_hop_off(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void buried_fish_set_handler(struct Room *room, struct FieldObj *enemy, u8 state);
void buried_fish_play_state(struct Room *room, struct FieldObj *enemy, u8 state);
void buried_fish_set_timers(struct Room *room, struct FieldObj *enemy, u8 state);
void buried_fish_set_state(struct Room *room, struct FieldObj *enemy, u8 state);
u32 buried_fish_bro_in_reach(struct Room *room, struct FieldObj *enemy);
void buried_fish_leap_upright(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void buried_fish_go_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void buried_fish_start(struct Room *room, struct FieldObj *enemy);
void hidden_blooper_hide(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_start_leave(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_drop_on_way_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_first_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_reset(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_start(struct Room *room, struct FieldObj *enemy);
void drifter_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_sink(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_start(struct Room *room, struct FieldObj *enemy);
void drifter_chase_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_drop_low_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_wander_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_start_wander_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void blooper_start(struct Room *room, struct FieldObj *enemy);
void hidden_blooper_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_start_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_start_sink_on(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_start_drop_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_start_sink_on_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_sink_on(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_drop_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void ice_snifit_shot_init(struct FieldObj *enemy);
void ice_snifit_start_stroll(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void ice_snifit_stroll(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void ice_snifit_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void ice_snifit_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void ice_snifit_face_bro(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void ice_snifit_aim(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void ice_snifit_throw_ahead(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void ice_snifit_shot_slide(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void ice_snifit_throw_up(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void ice_snifit_shot_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void ice_snifit_shot_aim(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void ice_snifit_shot_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void glurp_start(struct Room *room, struct FieldObj *enemy);
void glurp_lurk(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void glurp_grow(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void glurp_start_crawl(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void glurp_crawl(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void glurp_start_bite(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void glurp_bite(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void glurp_bite_back_down(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void glurp_load_params(struct FieldObj *enemy);
void glurp_face_movement(struct Room *room, struct FieldObj *enemy);
void glurp_play_bite_backwards(struct Room *room, struct FieldObj *enemy);
void glurp_play_crawl(struct FieldObj *enemy, u8 mode);
void glurp_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
u32 glurp_is_in_home(struct FieldObj *enemy);
void glurp_bite_end(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void glurp_go_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void entity_mode_42_noop(void);
void ice_snifit_start_standing(struct Room *room, struct FieldObj *enemy);
void ice_snifit_start(struct Room *room, struct FieldObj *enemy);
void glurp_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

/* The Gunner Guy, a cannon that shoots to its side or towards the viewer. Its body is the shot, which has steps of its
 * own. The second half is in companion_zone.c. */
enum GunDirection
{
    GUN_SIDEWAYS,
    GUN_DOWN,
};

enum GunnerGuyAnim /* GUN_SIDEWAYS and GUN_DOWN: it waits */
{
    GUNNER_GUY_ANIM_SHOOT_SIDEWAYS = 4,
    GUNNER_GUY_ANIM_SHOOT_DOWN,
    GUNNER_GUY_ANIM_FOLLOW_SIDEWAYS,
    GUNNER_GUY_ANIM_FOLLOW_DOWN,
    GUNNER_GUY_ANIM_SHOT
};

/* Where the cannon points: the value has the place of the hop height, which it does not need. */
#define GUN_DIRECTION(ai) ((ai)->hopHeight)

void gunner_guy_start(struct Room *room, struct FieldObj *enemy);
void gunner_guy_run(struct Room *room, struct FieldObj *enemy);
void gunner_guy_watch(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void gunner_guy_start_shot(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void gunner_guy_follow_bro(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void gunner_guy_load_params(struct FieldObj *enemy);
void gunner_guy_rest(struct FieldObj *enemy, struct EnemySteps *steps);
void gunner_shot_init(struct FieldObj *shot);
void gunner_shot_launch(struct FieldObj *shot, u8 kind);
u32 gunner_guy_bro_ahead_unused(struct Room *room, struct FieldObj *enemy, struct FieldObj *bro);
u8 gunner_guy_bro_beside(struct FieldObj *enemy, struct FieldObj *bro);

#endif /* GUARD_ACTOR_COMPANION_AI_H */
