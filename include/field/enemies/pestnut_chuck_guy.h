#ifndef GUARD_FIELD_ENEMIES_PESTNUT_CHUCK_GUY_H
#define GUARD_FIELD_ENEMIES_PESTNUT_CHUCK_GUY_H

#include "global.h"

struct EnemySteps;
struct FieldObj;
struct Room;

void pestnut_wait_hidden(struct Room *room, struct FieldObj *enemy);
void pestnut_start_leave(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void pestnut_wander(struct Room *room, struct FieldObj *enemy);
void pestnut_chase(struct Room *room, struct FieldObj *enemy);

void chuck_guy_start(struct Room *room, struct FieldObj *enemy);
void chuck_guy_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void chuck_guy_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void chuck_guy_notice_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void chuck_guy_start_throw(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void chuck_guy_throw(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void chuck_guy_fly_body(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void chuck_guy_wind_up(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void pestnut_start_dash(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void pestnut_enter_chase(struct Room *room, struct FieldObj *enemy);
void pestnut_enter_wander(struct Room *room, struct FieldObj *enemy);
void pestnut_leave(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void pestnut_fall(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void pestnut_start(struct Room *room, struct FieldObj *enemy);

#endif /* GUARD_FIELD_ENEMIES_PESTNUT_CHUCK_GUY_H */
