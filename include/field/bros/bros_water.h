#ifndef GUARD_FIELD_BROS_BROS_WATER_H
#define GUARD_FIELD_BROS_BROS_WATER_H

#include "global.h"

struct FieldObj;
struct Room;

void bros_start_spray(struct Room *room);
void bros_start_spit(struct Room *room);
void bros_start_spit_out(struct Room *room);
void bro_start_spit_out(struct Room *room, struct FieldObj *bro);

/* bros_shot_state: these, or the kind of the shot that flies (TOOL_SPRAY, TOOL_SPIT, TOOL_SPIT_ALL) */
#define SHOT_NONE        0
#define SHOT_ONLY_ACTION 1 /* the bros' action runs, nothing flies */

u32 bros_shot_state(struct Room *room);
void bros_step_water(struct Room *room);

#endif /* GUARD_FIELD_BROS_BROS_WATER_H */
