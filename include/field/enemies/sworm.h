#ifndef GUARD_FIELD_ENEMIES_SWORM_H
#define GUARD_FIELD_ENEMIES_SWORM_H

#include "global.h"

struct EnemySteps;
struct FieldObj;
struct Room;

void hoverer_look(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void sworm_wait_hidden(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void sworm_try_appear(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void sworm_rise(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void sworm_stand(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void sworm_sink(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void sworm_start(struct Room *room, struct FieldObj *enemy);
void hoverer_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hoverer_start(struct Room *room, struct FieldObj *enemy);
void sworm_enter_hidden(struct Room *room, struct FieldObj *enemy);
void hoverer_leave(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void hoverer_enter_wander(struct Room *room, struct FieldObj *enemy);

#endif /* GUARD_FIELD_ENEMIES_SWORM_H */
