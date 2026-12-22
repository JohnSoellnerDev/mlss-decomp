#ifndef GUARD_SCENE_ZONE_HITS_H
#define GUARD_SCENE_ZONE_HITS_H

#include "global.h"
#include "struct/room.h"

struct FieldObj;
struct ScriptWatch;

/* The conditions of the script watches: tests against party members and objects. */

u8 zone_hit_sub_full(struct Room *room, struct ScriptWatch *watch);
u8 zone_hit_sub_offsets(struct Room *room, struct ScriptWatch *watch);
u8 zone_hit_box_full(struct Room *room, struct ScriptWatch *watch);
u8 zone_hit_box_offsets(struct Room *room, struct ScriptWatch *watch);
u32 zone_facing_entry(struct Room *room, struct ScriptWatch *watch);
/* Old-style definition: callers pass the arguments as full words. */
u32 boxes_overlap(s16 *extents, struct FieldObj *self, struct FieldObj *other, s16 zAbove, s16 zBelow);
/* Old-style definition: callers pass the arguments as full words. */
u32 boxes_overlap_oriented(s16 *hitBox, struct FieldObj *self, struct FieldObj *other, s16 zAbove,
                           s16 zBelow);
u8 find_active_entry(struct Room *room, u8 *chosen);

/* The bro an enemy goes for: the one find_active_entry picks, else the one playerSteers selects */
static inline struct FieldObj *enemy_target_partner(struct Room *room)
{
    u8 found;

    if (find_active_entry(room, &found) != 0)
        return *(room->entries + found);
    return *(room->entries + room->playerSteers);
}

u8 point_in_box(s16 *bounds, struct FieldObj *obj, s32 zMaxIn, s32 zMinIn);
u32 slot_obj_flag_1d6(struct Room *room, struct ScriptWatch *watch);
u32 slot_obj_not_bits_2_3(struct Room *room, struct ScriptWatch *watch);
u8 zone_oriented_offsets(struct Room *room, struct ScriptWatch *watch);
u8 zone_oriented_full(struct Room *room, struct ScriptWatch *watch);
u8 zone_overlap_offsets(struct Room *room, struct ScriptWatch *watch);
u8 zone_overlap_full(struct Room *room, struct ScriptWatch *watch);
u8 zone_point_offsets(struct Room *room, struct ScriptWatch *watch);
u8 zone_point_full(struct Room *room, struct ScriptWatch *watch);
u8 slot_obj_in_box_z(struct Room *room, struct ScriptWatch *watch);
u8 slot_obj_in_box(struct Room *room, struct ScriptWatch *watch);
u32 slot_kind_matches(struct Room *room, struct ScriptWatch *watch);

#endif /* GUARD_SCENE_ZONE_HITS_H */
