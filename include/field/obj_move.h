#ifndef GUARD_FIELD_OBJ_MOVE_H
#define GUARD_FIELD_OBJ_MOVE_H

#include "global.h"

struct FieldObj;
struct FieldObj;

/* Starts and advances a field object's straight-line and timed moves. */

/* Moves obj in a straight line to pixel (x, y, z) (by it when relative == 1); kind: enum MoveKind. */
u8 obj_start_straight_move(struct FieldObj *obj, s32 kind, s32 relative, s32 x, s32 y, s32 z,
                           u16 speedOrFrames);
/* Starts a move of obj to (x, y, z) in pixels (relative to its position if `relative`). mode is
 MOTION_BY_SPEED or MOTION_BY_TIME. skip_* = 0x100 leaves an axis out of the distance used for the
 speed; speed 0 uses the entity's speed at 0x23E. target_slot is -1 or an entity of the owner's list.
 Returns 0 if obj is already there, 1 if a move was started. */
u8 obj_start_swing_move(struct FieldObj *obj, u32 move_mode, u32 relative, s32 target_x, s32 target_y,
                        s32 target_z, s32 skip_x, s32 skip_y, s32 skip_z, u16 scale_x, u16 scale_y,
                        u16 scale_z, u16 angle, u16 speed, s32 direction, u32 target_slot);
void obj_step_move(struct FieldObj *obj, struct FieldObj **entries);
void obj_check_move_end(struct FieldObj *obj);
void obj_end_move(struct FieldObj *obj);
void obj_end_jump(struct FieldObj *obj);

#endif /* GUARD_FIELD_OBJ_MOVE_H */
