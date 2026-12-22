#ifndef GUARD_FIELD_OBJ_MOVE_H
#define GUARD_FIELD_OBJ_MOVE_H

#include "global.h"

struct FieldObj;

/* Scripted moves of an object: straight ones by speed or by time, and the swing on a circle. */

/* What speedOrFrames of obj_start_straight_move means (also FieldObj.moveMode while the move runs) */
enum MoveKind
{
    MOVE_BY_SPEED = 1, /* the speed, 8.8 pixels a frame */
    MOVE_BY_FRAMES = 2 /* the time, in frames */
};

u8 obj_start_straight_move(struct FieldObj *obj, s32 kind, s32 relative, s32 x, s32 y, s32 z,
                           u16 speedOrFrames);
u8 obj_start_swing_move(struct FieldObj *obj, u32 move_mode, u32 relative, s32 target_x, s32 target_y,
                        s32 target_z, s32 skip_x, s32 skip_y, s32 skip_z, u16 scale_x, u16 scale_y,
                        u16 scale_z, u16 angle, u16 speed, s32 direction, u32 target_slot);
void obj_step_move(struct FieldObj *obj, struct FieldObj **entries);
void obj_check_move_end(struct FieldObj *obj);
void obj_end_move(struct FieldObj *obj);
void obj_end_jump(struct FieldObj *obj);

#endif /* GUARD_FIELD_OBJ_MOVE_H */
