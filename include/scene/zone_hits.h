#ifndef GUARD_SCENE_ZONE_HITS_H
#define GUARD_SCENE_ZONE_HITS_H

#include "global.h"
#include "struct/room.h"

struct FieldObj;
struct ScriptWatch;

/* The conditions of the script watches (gScriptConditions). A watch belongs to an object (watch->obj) and
 * has two boxes; the first is an area of the map, or what the object reaches or sees. The bro is the one
 * box->entry names, or the active one. The `_z` versions look at the heights of the box, too. */

u8 cond_obj_in_area_bro_in_view(struct Room *room, struct ScriptWatch *watch);
u8 cond_obj_in_area_bro_in_view_z(struct Room *room, struct ScriptWatch *watch);
u8 cond_bro_in_area_and_view(struct Room *room, struct ScriptWatch *watch);
u8 cond_bro_in_area_and_view_z(struct Room *room, struct ScriptWatch *watch);
u32 cond_bro_faces_obj(struct Room *room, struct ScriptWatch *watch);
/* Old-style definition: callers pass the arguments as full words. */
u32 obj_reaches(s16 *reach, struct FieldObj *self, struct FieldObj *other, s16 above, s16 below);
/* Old-style definition: callers pass the arguments as full words. */
u32 obj_sees(s16 *reach, struct FieldObj *self, struct FieldObj *other, s16 above, s16 below);
u8 room_find_able_bro(struct Room *room, u8 *chosen);

/* The bro an enemy goes for: the one room_find_able_bro picks, else the one playerSteers selects */
static inline struct FieldObj *enemy_target_bro(struct Room *room)
{
    u8 found;

    if (room_find_able_bro(room, &found) != 0)
        return room_entry(room, found);
    return room_entry(room, room->playerSteers);
}

u8 obj_is_in_area(s16 *area, struct FieldObj *obj, s16 above, s16 below);
u32 cond_obj_ready(struct Room *room, struct ScriptWatch *watch);
u32 cond_obj_ai_bits_unset(struct Room *room, struct ScriptWatch *watch);
u8 cond_bro_in_view_z(struct Room *room, struct ScriptWatch *watch);
u8 cond_bro_in_view(struct Room *room, struct ScriptWatch *watch);
u8 cond_bro_near_z(struct Room *room, struct ScriptWatch *watch);
u8 cond_bro_near(struct Room *room, struct ScriptWatch *watch);
u8 cond_bro_in_area_z(struct Room *room, struct ScriptWatch *watch);
u8 cond_bro_in_area(struct Room *room, struct ScriptWatch *watch);
u8 cond_obj_in_area_z(struct Room *room, struct ScriptWatch *watch);
u8 cond_obj_in_area(struct Room *room, struct ScriptWatch *watch);
u32 cond_obj_touched(struct Room *room, struct ScriptWatch *watch);

#endif /* GUARD_SCENE_ZONE_HITS_H */
