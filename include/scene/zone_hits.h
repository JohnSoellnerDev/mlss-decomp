#ifndef GUARD_SCENE_ZONE_HITS_H
#define GUARD_SCENE_ZONE_HITS_H

#include "global.h"

struct Room;

struct FieldObj;
struct SceneSlot;

/* Zone hit tests of scene slots against party members and objects. */

u8 zone_hit_sub_full(struct Room *list, struct SceneSlot *slot);
u8 zone_hit_sub_offsets(struct Room *owner, struct SceneSlot *slot);
u8 zone_hit_box_full(struct Room *list, struct SceneSlot *slot);
u8 zone_hit_box_offsets(struct Room *owner, struct SceneSlot *slot);
u32 zone_facing_entry(struct Room *owner, struct SceneSlot *slot);
/* Old-style definition: callers pass the arguments as full words. */
u32 boxes_overlap(s16 *extents, struct FieldObj *self, struct FieldObj *other, s32 zAbove, s32 zBelow);
/* Old-style definition: callers pass the arguments as full words. */
u32 boxes_overlap_oriented(s16 *hitBox, struct FieldObj *self, struct FieldObj *other, s32 zAbove,
                           s32 zBelow);
u8 find_active_entry(struct Room *room, u8 *chosen);
u8 point_in_box(s16 *bounds, struct FieldObj *obj, s32 zMaxIn, s32 zMinIn);
u32 slot_obj_flag_1d6(u32 owner, struct SceneSlot *slot);
u32 slot_obj_not_bits_2_3(u32 owner, struct SceneSlot *slot);
u8 zone_oriented_offsets(struct Room *owner, struct SceneSlot *slot);
u8 zone_oriented_full(struct Room *owner, struct SceneSlot *slot);
u8 zone_overlap_offsets(struct Room *owner, struct SceneSlot *slot);
u8 zone_overlap_full(struct Room *scene, struct SceneSlot *slot);
u8 zone_point_offsets(struct Room *pair, struct SceneSlot *slot);
u8 zone_point_full(struct Room *owner, struct SceneSlot *slot);
u8 slot_obj_in_box_z(u32 owner, struct SceneSlot *slot);
u8 slot_obj_in_box(u32 owner, struct SceneSlot *slot);
u32 slot_kind_matches(u8 *owner, struct SceneSlot *slot);

#endif /* GUARD_SCENE_ZONE_HITS_H */
