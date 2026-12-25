#ifndef GUARD_FIELD_ENEMIES_ANUBOO_GRITTY_GOOMBA_H
#define GUARD_FIELD_ENEMIES_ANUBOO_GRITTY_GOOMBA_H

#include "global.h"

struct EnemySteps;
struct FieldObj;
struct Room;

void gritty_goomba_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void gritty_goomba_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void anuboo_start(struct Room *room, struct FieldObj *enemy);
void anuboo_look(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void anuboo_start_vanish(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void anuboo_vanish(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void anuboo_appear(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void anuboo_appear_shake(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void anuboo_aim(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void anuboo_throw(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void anuboo_fly_body(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void anuboo_return_shake(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void anuboo_reset_body(struct FieldObj *enemy);
void anuboo_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void gritty_goomba_start_leap(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void gritty_goomba_start_hop(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void gritty_goomba_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void gritty_goomba_start(struct Room *room, struct FieldObj *enemy);
void gritty_goomba_leap(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void gritty_goomba_start_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void gritty_goomba_return(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

#endif /* GUARD_FIELD_ENEMIES_ANUBOO_GRITTY_GOOMBA_H */
