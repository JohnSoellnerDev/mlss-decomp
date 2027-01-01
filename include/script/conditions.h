#ifndef GUARD_SCRIPT_CONDITIONS_H
#define GUARD_SCRIPT_CONDITIONS_H

#include "global.h"
#include "struct/field_obj.h"
#include "struct/room.h"

struct ScriptWatch;

u8 cond_obj_in_area_bro_in_view(Room *room, ScriptWatch *watch);
u8 cond_obj_in_area_bro_in_view_z(Room *room, ScriptWatch *watch);
u8 cond_bro_in_area_and_view(Room *room, ScriptWatch *watch);
u8 cond_bro_in_area_and_view_z(Room *room, ScriptWatch *watch);
bool cond_bro_faces_obj(Room *room, ScriptWatch *watch);
bool obj_reaches(s16 *reach, FieldObj *self, FieldObj *other, s16 above, s16 below);
bool obj_sees(s16 *reach, FieldObj *self, FieldObj *other, s16 above, s16 below);

bool obj_is_in_area(s16 *area, FieldObj *obj, s16 above, s16 below);
bool cond_obj_ready(Room *room, ScriptWatch *watch);
bool cond_obj_not_stuck(Room *room, ScriptWatch *watch);
u8 cond_bro_in_view_z(Room *room, ScriptWatch *watch);
u8 cond_bro_in_view(Room *room, ScriptWatch *watch);
u8 cond_bro_near_z(Room *room, ScriptWatch *watch);
u8 cond_bro_near(Room *room, ScriptWatch *watch);
u8 cond_bro_in_area_z(Room *room, ScriptWatch *watch);
u8 cond_bro_in_area(Room *room, ScriptWatch *watch);
u8 cond_obj_in_area_z(Room *room, ScriptWatch *watch);
u8 cond_obj_in_area(Room *room, ScriptWatch *watch);
bool cond_obj_touched(Room *room, ScriptWatch *watch);

#endif /* GUARD_SCRIPT_CONDITIONS_H */
