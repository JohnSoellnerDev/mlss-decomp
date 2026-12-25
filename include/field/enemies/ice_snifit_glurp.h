#ifndef GUARD_FIELD_ENEMIES_ICE_SNIFIT_GLURP_H
#define GUARD_FIELD_ENEMIES_ICE_SNIFIT_GLURP_H

#include "global.h"

struct EnemySteps;
struct FieldObj;
struct Room;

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
bool glurp_is_in_home(struct FieldObj *enemy);
void glurp_bite_end(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void glurp_go_home(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void enemy_mode_42_noop(void);

void ice_snifit_start_standing(struct Room *room, struct FieldObj *enemy);
void ice_snifit_start(struct Room *room, struct FieldObj *enemy);
void glurp_wander(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

#endif /* GUARD_FIELD_ENEMIES_ICE_SNIFIT_GLURP_H */
