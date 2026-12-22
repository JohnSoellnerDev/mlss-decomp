#ifndef GUARD_FIELD_OBJ_MOTION_H
#define GUARD_FIELD_OBJ_MOTION_H

#include "global.h"

struct FieldObj;
struct FieldObj;
struct OamNode;

/* Field object class: constructor, jumps and motion, sprite refresh, screen placement, contacts and the
 * step toward a goal. */

struct FieldObj *obj_init(struct FieldObj *obj, s32 def, u32 index);
void obj_refresh_dirty(struct FieldObj *obj);
/* Starts a jump: the launch speed that reaches `height` pixels under `gravity` (-1: the object's
 * defaults). */
void motion_obj_set_move_target(struct FieldObj *obj, s32 height, s32 gravity, s32 airSpeed);
void obj_init_motion(struct FieldObj *obj, u32 velocity, u32 gravity, s32 airSpeed);
void motion_obj_step_motion(struct FieldObj *obj);
void obj_update_state(struct FieldObj *obj);
void obj_create_sub(struct FieldObj *obj, const u16 *ids, const u16 *extras, void *table);
void obj_update_special_flag(struct FieldObj *obj);
void obj_refresh_anim_state(struct FieldObj *obj, u8 mode, s32 record, s32 flip);
void obj_copy_sub_fields(struct FieldObj *obj);
void obj_refresh_motion_state(struct FieldObj *obj, u32 force);
void obj_sync_sub_state(struct FieldObj *obj, u8 force);
void obj_update_screen_pos(struct FieldObj *obj, s16 camX, s16 camY, struct FieldObj **objs);
void obj_update_cell_levels(struct FieldObj *obj);
struct OamNode *obj_emit_entry(struct FieldObj *obj, struct OamNode *oam, struct FieldObj **list);
void obj_load_part_shape(struct FieldObj *obj);
void obj_set_part_sizes(struct FieldObj *obj, u32 boxNo, u8 width, u8 depth, u8 height);
void obj_try_ride_platform(struct FieldObj *obj, struct FieldObj **list);
void obj_resolve_contacts(struct FieldObj *obj, struct FieldObj **list, u32 count, u8 flag);
u32 obj_step_toward_goal(struct FieldObj *obj);

#endif /* GUARD_FIELD_OBJ_MOTION_H */
