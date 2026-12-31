#ifndef GUARD_FIELD_ENEMIES_TROOPEA_AND_OTHERS_H
#define GUARD_FIELD_ENEMIES_TROOPEA_AND_OTHERS_H

#include "global.h"
#include "field/enemies/enemy_base.h"
#include "gfx/sprite.h"
#include "struct/field_obj.h"

struct Room;

void paratroopea_start(struct Room *room, struct Enemy *enemy);

void sharpea_held_start(struct Room *room, struct Enemy *enemy);

void lakipea_start(struct Room *room, struct Enemy *enemy);
void lakipea_move_thrown(struct Room *room, struct Enemy *enemy);

void bob_omb_start(struct Room *room, struct Enemy *enemy);

void tanoomba_start(struct Room *room, struct Enemy *enemy);

void parabeanie_start(struct Room *room, struct Enemy *enemy);

void sharpea_start(struct Room *room, struct Enemy *enemy);

void troopea_start(struct Room *room, struct Enemy *enemy);

void enemy_mode_none(struct Room *room, struct Enemy *enemy);
void enemy_mode_wander_rush(struct Room *room, struct Enemy *enemy);

#endif /* GUARD_FIELD_ENEMIES_TROOPEA_AND_OTHERS_H */
