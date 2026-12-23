#ifndef GUARD_SCRIPT_CONDITIONS_H
#define GUARD_SCRIPT_CONDITIONS_H

#include "global.h"
#include "struct/field_obj.h"
#include "struct/room.h"

struct ScriptWatch;

u8 cond_obj_in_area_bro_in_view(struct Room *room, struct ScriptWatch *watch);
u8 cond_obj_in_area_bro_in_view_z(struct Room *room, struct ScriptWatch *watch);
u8 cond_bro_in_area_and_view(struct Room *room, struct ScriptWatch *watch);
u8 cond_bro_in_area_and_view_z(struct Room *room, struct ScriptWatch *watch);
bool cond_bro_faces_obj(struct Room *room, struct ScriptWatch *watch);
/* Old-style definition: callers pass the arguments as full words. */
bool obj_reaches(s16 *reach, struct FieldObj *self, struct FieldObj *other, s16 above, s16 below);
/* Old-style definition: callers pass the arguments as full words. */
bool obj_sees(s16 *reach, struct FieldObj *self, struct FieldObj *other, s16 above, s16 below);
bool room_find_able_bro(struct Room *room, u8 *chosen);

/* The bro an enemy goes for: the one room_find_able_bro picks, else the one playerSteers selects */
static inline struct FieldObj *enemy_target_bro(struct Room *room)
{
    u8 found;

    if (room_find_able_bro(room, &found))
        return room_entry(room, found);
    return room_entry(room, room->playerSteers);
}

bool obj_is_in_area(s16 *area, struct FieldObj *obj, s16 above, s16 below);
bool cond_obj_ready(struct Room *room, struct ScriptWatch *watch);
bool cond_obj_ai_bits_unset(struct Room *room, struct ScriptWatch *watch);
u8 cond_bro_in_view_z(struct Room *room, struct ScriptWatch *watch);
u8 cond_bro_in_view(struct Room *room, struct ScriptWatch *watch);
u8 cond_bro_near_z(struct Room *room, struct ScriptWatch *watch);
u8 cond_bro_near(struct Room *room, struct ScriptWatch *watch);
u8 cond_bro_in_area_z(struct Room *room, struct ScriptWatch *watch);
u8 cond_bro_in_area(struct Room *room, struct ScriptWatch *watch);
u8 cond_obj_in_area_z(struct Room *room, struct ScriptWatch *watch);
u8 cond_obj_in_area(struct Room *room, struct ScriptWatch *watch);
bool cond_obj_touched(struct Room *room, struct ScriptWatch *watch);

#endif /* GUARD_SCRIPT_CONDITIONS_H */
