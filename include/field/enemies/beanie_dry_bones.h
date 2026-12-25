#ifndef GUARD_FIELD_ENEMIES_BEANIE_DRY_BONES_H
#define GUARD_FIELD_ENEMIES_BEANIE_DRY_BONES_H

#include "global.h"
#include "field/enemies/enemy_modes.h"
#include "field/obj_state.h"
#include "math/motion.h"
#include "script/conditions.h"
#include "struct/room.h"

struct EnemySteps;
struct FieldObj;

void beanie_wander(struct Room *room, struct FieldObj *enemy);
void beanie_chase(struct Room *room, struct FieldObj *enemy);
void beanie_zone_wander(struct Room *room, struct FieldObj *enemy);
void beanie_zone_chase(struct Room *room, struct FieldObj *enemy);

void dry_bones_wander(struct Room *room, struct FieldObj *enemy);
void dry_bones_ready_skull(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void dry_bones_throw(struct Room *room, struct FieldObj *enemy);
void dry_bones_zone_wander(struct Room *room, struct FieldObj *enemy);
void dry_bones_zone_throw(struct Room *room, struct FieldObj *enemy);
void dry_bones_zone_enter_wander(struct Room *room, struct FieldObj *enemy);
void dry_bones_zone_start(struct Room *room, struct FieldObj *enemy);
void dry_bones_catch_skull(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void dry_bones_enter_wander(struct Room *room, struct FieldObj *enemy);
void dry_bones_start(struct Room *room, struct FieldObj *enemy);

void beanie_zone_enter_wander(struct Room *room, struct FieldObj *enemy);
void beanie_zone_start(struct Room *room, struct FieldObj *enemy);
void beanie_dash(struct Room *room, struct FieldObj *enemy);
void beanie_enter_chase(struct Room *room, struct FieldObj *enemy);
void beanie_enter_wander(struct Room *room, struct FieldObj *enemy);
void beanie_start(struct Room *room, struct FieldObj *enemy);
void beanie_rest(struct Room *room, struct FieldObj *enemy);
void dry_bones_throw_skull(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);
void dry_bones_fly_skull(struct Room *room, struct FieldObj *enemy, struct EnemySteps *steps);

/* The same, and the enemy turns to it. */
#define FACE_ABLE_BRO(room, enemy, bro, broIndex, dir8)                                   \
    {                                                                                     \
        FIND_ABLE_BRO(room, bro, broIndex);                                               \
        dir8 = vector_dir8_u16((bro)->posX - (enemy)->posX, (bro)->posY - (enemy)->posY); \
        if (dir8 != (enemy)->dir)                                                         \
            obj_set_dir(enemy, dir8);                                                     \
    }

#endif /* GUARD_FIELD_ENEMIES_BEANIE_DRY_BONES_H */
