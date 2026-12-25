#ifndef GUARD_FIELD_ENEMIES_GOOMDIVER_STARKISS_H
#define GUARD_FIELD_ENEMIES_GOOMDIVER_STARKISS_H

#include "global.h"

struct EnemySteps;
struct FieldObj;
struct Room;

void goomdiver_start(struct Room *room, struct FieldObj *enemy);
void goomdiver_mark(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void goomdiver_start_dive(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void cheep_cheep_run(struct Room *room, struct FieldObj *enemy);
void cheep_cheep_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void cheep_cheep_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void cheep_cheep_start_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void cheep_cheep_chase(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void cheep_cheep_start_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void cheep_cheep_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void starkiss_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void starkiss_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void starkiss_notice(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void starkiss_pose(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void starkiss_release_heart(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void starkiss_swing_heart(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void starkiss_star_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void starkiss_place_heart(struct FieldObj *heart);
bool starkiss_sees_bro(struct Room *room, struct FieldObj *enemy);
void starkiss_start(struct Room *room, struct FieldObj *enemy);

bool cheep_cheep_sees_bro(struct Room *room, struct FieldObj *enemy);
void cheep_cheep_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void cheep_cheep_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void cheep_cheep_start(struct Room *room, struct FieldObj *enemy);

void goomdiver_reset_body(struct FieldObj *body);
void goomdiver_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void goomdiver_dive(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void goomdiver_mark_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void goomdiver_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void starkiss_reset_heart(struct FieldObj *body);
void goomdiver_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

#endif /* GUARD_FIELD_ENEMIES_GOOMDIVER_STARKISS_H */
