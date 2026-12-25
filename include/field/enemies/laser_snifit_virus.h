#ifndef GUARD_FIELD_ENEMIES_LASER_SNIFIT_VIRUS_H
#define GUARD_FIELD_ENEMIES_LASER_SNIFIT_VIRUS_H

#include "global.h"
#include "struct/field_obj.h"
#include "struct/stack_arg.h"

struct Room;

void laser_snifit_wander(struct Room *room, struct FieldObj *enemy);
void laser_snifit_face_bro(struct Room *room, struct FieldObj *enemy);
void laser_snifit_line_up(struct Room *room, struct FieldObj *enemy);
void laser_snifit_charge(struct Room *room, struct FieldObj *enemy);
void laser_snifit_fire(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void virus_start_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void virus_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void virus_notice(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void virus_follow(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void virus_start_ready(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

void virus_ready(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void virus_start_leap(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void virus_land(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void virus_landed_wait(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
bool virus_sees_bro(struct Room *room, struct FieldObj *enemy);
void virus_start_move(struct FieldObj *enemy, s32 x, s32 y, s32 z, u32 speed, BoolArg relative,
                      struct EnemySteps *steps, EnemyStep next);
void virus_leap(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void virus_start(struct Room *room, struct FieldObj *enemy);

void laser_snifit_fly_laser(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void laser_snifit_shoot(struct Room *room, struct FieldObj *enemy);
void laser_snifit_enter_face_bro(struct Room *room, struct FieldObj *enemy);
void laser_snifit_enter_wander(struct Room *room, struct FieldObj *enemy);
void laser_snifit_start(struct Room *room, struct FieldObj *enemy);
void virus_move(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

#endif /* GUARD_FIELD_ENEMIES_LASER_SNIFIT_VIRUS_H */
