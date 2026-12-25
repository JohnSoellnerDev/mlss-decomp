#ifndef GUARD_FIELD_ENEMIES_BLOOPER_SAND_CHEEP_H
#define GUARD_FIELD_ENEMIES_BLOOPER_SAND_CHEEP_H

#include "global.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"

struct Room;

/* How high the drifters rise while they wander, and how fast they go up and sideways */
#define DRIFTER_HEIGHT       PIXELS(108)
#define DRIFTER_WANDER_SPEED FIXED(2)

#define DRIFTER_START_MOVE(obj)             \
    do                                      \
    {                                       \
        (obj)->state = OBJ_STATE_TURN_PLAY; \
        (obj)->ai.ready = 0;                \
        (obj)->ai.busy = 1;                 \
    } while (0)

void blooper_start_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void blooper_rise_and_sink(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void blooper_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void blooper_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_run_unused(struct Room *room, struct FieldObj *enemy);
void drifter_check_reach(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_start_sink_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_sink_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_start_chase_unused(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void drifter_run(struct Room *room, struct FieldObj *enemy);
void drifter_start_sink(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void drifter_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
bool drifter_bro_in_reach(struct Room *room, struct FieldObj *enemy);

void hidden_blooper_appear(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_first_dive(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_first_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_start_drop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_start_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_go_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hidden_blooper_leave(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void buried_fish_chase_unused(struct Room *room, struct FieldObj *enemy);
void buried_fish_submerge(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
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
bool buried_fish_bro_in_reach(struct Room *room, struct FieldObj *enemy);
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

#endif /* GUARD_FIELD_ENEMIES_BLOOPER_SAND_CHEEP_H */
