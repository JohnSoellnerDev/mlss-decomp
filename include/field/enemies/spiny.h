#ifndef GUARD_FIELD_ENEMIES_SPINY_H
#define GUARD_FIELD_ENEMIES_SPINY_H

#include "global.h"

struct FieldObj;
struct Room;

void spiny_wander(struct Room *room, struct FieldObj *enemy);
void spiny_chase(struct Room *room, struct FieldObj *enemy);
void spiny_dash(struct Room *room, struct FieldObj *enemy);
void spiny_enter_chase(struct Room *room, struct FieldObj *enemy);
void spiny_enter_wander(struct Room *room, struct FieldObj *enemy);
void spiny_start(struct Room *room, struct FieldObj *enemy);

#endif /* GUARD_FIELD_ENEMIES_SPINY_H */
