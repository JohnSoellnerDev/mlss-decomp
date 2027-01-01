#ifndef GUARD_FIELD_ENEMIES_TROOPEA_AND_OTHERS_H
#define GUARD_FIELD_ENEMIES_TROOPEA_AND_OTHERS_H

#include "global.h"
#include "field/enemies/enemy_base.h"
#include "gfx/sprite.h"
#include "struct/field_obj.h"

class Room;

void paratroopea_start(Room *room, Enemy *enemy);

void sharpea_held_start(Room *room, Enemy *enemy);

void lakipea_start(Room *room, Enemy *enemy);
void lakipea_move_thrown(Room *room, Enemy *enemy);

void bob_omb_start(Room *room, Enemy *enemy);

void tanoomba_start(Room *room, Enemy *enemy);

void parabeanie_start(Room *room, Enemy *enemy);

void sharpea_start(Room *room, Enemy *enemy);

void troopea_start(Room *room, Enemy *enemy);

void enemy_mode_none(Room *room, Enemy *enemy);
void enemy_mode_wander_rush(Room *room, Enemy *enemy);

#endif /* GUARD_FIELD_ENEMIES_TROOPEA_AND_OTHERS_H */
