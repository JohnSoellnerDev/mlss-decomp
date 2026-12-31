#ifndef GUARD_MATH_SPLINE_PATH_H
#define GUARD_MATH_SPLINE_PATH_H

#include "global.h"
#include "struct/task.h"

struct SplinePath;
struct Swing;

/* A sprite that moves to the right by a pixel a frame. Not used. */
class MovingSprite : public Task
{
public:
    u8 x;
    u8 y;
    u16 tile;
    u8 palette;
    u8 priority;

    MovingSprite(u8 prio, const char *tag, u16 y, u16 tileOffset, u8 colour, u8 priority);
    ~MovingSprite();
    virtual void run();
};

void quat_normalize(s32 *quat);
void swing_rotate(struct Swing *swing, u8 angle, s32 *outX, s32 *outY, s32 *outZ);
void vec3_normalize(s32 *vec);
void swing_init(struct Swing *swing, s32 dx, s32 dy, s32 dz, s32 axisX, s32 axisY, s32 axisZ, u16 scaleX,
                u16 scaleY, u16 scaleZ);

void quat_mul_vec(s32 *q, s32 vx, s32 vy, s32 vz);
void quat_mul(s32 *q, s32 *p);
u32 *quat_set(u32 *quat, u32 x, u32 y, u32 z, u32 w);
void quat_clear(u32 *quat);

#endif /* GUARD_MATH_SPLINE_PATH_H */
