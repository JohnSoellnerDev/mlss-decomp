#ifndef GUARD_FIELD_ROOM_CAMERA_H
#define GUARD_FIELD_ROOM_CAMERA_H

#include "global.h"

struct FieldObj;
struct Room;

void room_place_bros(struct Room *obj);
void camera_jump_to_entry(struct Room *obj, s32 idx, u32 snap);
void camera_update(struct Room *obj, s32 focus_idx);
void room_start_obj_script(struct Room *room, struct FieldObj *bro, struct FieldObj *other);
void room_start_scroll(struct Room *obj, u32 mode, u32 relative, s32 targetX, s32 targetY, s16 speed);
void room_step_scroll(struct Room *obj);

#endif /* GUARD_FIELD_ROOM_CAMERA_H */
