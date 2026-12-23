#ifndef GUARD_MATH_SPLINE_PATH_H
#define GUARD_MATH_SPLINE_PATH_H

#include "global.h"
#include "struct/task.h"

struct SplinePath;
struct Swing;

/* A sprite that moves to the right by a pixel a frame. Not used. */
struct MovingSprite
{
    struct Task task;
    u8 x;
    u8 y;
    u16 tile;
    u8 palette;
    u8 priority;
};

extern const u8 gMovingSpriteClass[];

struct MovingSprite *moving_sprite_create(struct MovingSprite *obj, u8 prio, const u8 *tag, u16 y,
                                          u16 tileOffset, u8 colour, u8 priority);
bool spline_path_step(struct SplinePath *path, s32 *outX, s32 *outY);
void quat_normalize(s32 *quat);
void swing_rotate(struct Swing *swing, u8 angle, s32 *outX, s32 *outY, s32 *outZ);
void vec3_normalize(s32 *vec);
void swing_init(struct Swing *swing, s32 dx, s32 dy, s32 dz, s32 axisX, s32 axisY, s32 axisZ, u16 scaleX,
                u16 scaleY, u16 scaleZ);
void quat_mul_vec(s32 *q, s32 vx, s32 vy, s32 vz);
void quat_mul(s32 *q, s32 *p);
u32 *quat_set(u32 *rec, u32 w0, u32 w1, u32 w2, u32 w3);
void quat_clear(u32 *rec);
void spline_path_start(struct SplinePath *path, const void *points, u16 count, s16 speed);
void *spline_path_clear(struct SplinePath *path);
void moving_sprite_update(struct MovingSprite *sprite);

#endif /* GUARD_MATH_SPLINE_PATH_H */
