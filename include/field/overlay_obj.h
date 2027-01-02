#ifndef GUARD_FIELD_OVERLAY_OBJ_H
#define GUARD_FIELD_OVERLAY_OBJ_H

#include "global.h"

class Enemy;
struct EnemySteps;
class FieldObj;
class Room;

/* Never called, see overlay_obj.cpp */
void nop_method_1(void);
void nop_method_3(void);
void nop_method_5(void);

void wanderer_enter(Room *room, Enemy *enemy);
void wanderer_start(Room *room, Enemy *enemy);

#endif /* GUARD_FIELD_OVERLAY_OBJ_H */
