#ifndef GUARD_FIELD_OBJ_MOVE_H
#define GUARD_FIELD_OBJ_MOVE_H

#include "global.h"

struct FieldObj;
struct MoveObj;
struct ShapeRef;

/* Starts and advances a field object's straight-line and timed moves. */

u32 contacts_obj_start_move(struct MoveObj *obj, s32 kind, s32 relative, s32 x, s32 y, s32 z, u16 speedOrFrames);
u8 cell_motion_obj_move_toward_target(struct FieldObj *obj, u32 move_mode, u32 relative, s32 target_x, s32 target_y, s32 target_z, s32 skip_x, s32 skip_y, s32 skip_z, u16 scale_x, u16 scale_y, u16 scale_z, u16 angle, u16 speed, s32 direction, u32 target_slot);
void advance_obj_motion(struct FieldObj *obj, struct ShapeRef **shapes);
void obj_advance_motion(struct FieldObj *obj);
void obj_finish_move_step(struct FieldObj *obj);
void obj_stop_motion(struct FieldObj *obj);

#endif /* GUARD_FIELD_OBJ_MOVE_H */
