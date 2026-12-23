#ifndef GUARD_FIELD_OBJ_MOVE_H
#define GUARD_FIELD_OBJ_MOVE_H

#include "global.h"

struct FieldObj;

/* Scripted moves of an object: straight ones by speed or by time, and the swing on a circle. */

/* The moves (FieldObj.moveMode while one runs), and with it what speedOrFrames of the functions that start them
 * means: the speed, in 8.8 pixels a frame, or the time in frames */
enum MoveKind
{
    MOVE_NONE,
    MOVE_BY_SPEED,
    MOVE_BY_FRAMES,
    SWING_BY_SPEED,
    SWING_BY_FRAMES,
    SWING_BY_ANGLE /* the angle for each frame, 0x10000 for a full turn */
};

u8 obj_start_straight_move(struct FieldObj *obj, s32 kind, s32 relative, s32 x, s32 y, s32 z,
                           u16 speedOrFrames);
u8 obj_start_swing_move(struct FieldObj *obj, u32 kind, u32 relative, s32 pivotX, s32 pivotY, s32 pivotZ,
                        s32 axisX, s32 axisY, s32 axisZ, u16 scaleX, u16 scaleY, u16 scaleZ, u16 angle,
                        u16 speedOrFrames, s32 direction, u32 pivotEntry);
void obj_step_move(struct FieldObj *obj, struct FieldObj **entries);
void obj_check_move_end(struct FieldObj *obj);
void obj_end_move(struct FieldObj *obj);
void obj_end_jump(struct FieldObj *obj);

#endif /* GUARD_FIELD_OBJ_MOVE_H */
