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

void dry_bones_zone_start(struct Room *room, struct Enemy *enemy);
void dry_bones_start(struct Room *room, struct Enemy *enemy);

void beanie_zone_start(struct Room *room, struct Enemy *enemy);
void beanie_start(struct Room *room, struct Enemy *enemy);

#endif /* GUARD_FIELD_ENEMIES_BEANIE_DRY_BONES_H */
