#ifndef GUARD_STRUCT_POINT_MODEL_H
#define GUARD_STRUCT_POINT_MODEL_H

#include "global.h"

struct Sprite;

/* A model of points, each drawn with the same sprite: a task on World.modelTasks (made by point_model_spawn,
 * run by model_tasks_step), whose step function moves the model and draws it once per frame. */
struct PointModel
{
    struct PointModel *next;
    void (*step)(struct PointModel *);
    struct Sprite *sprite;
    u32 *data; /* the words of its state, then x, y and z of each point */

    s16 timer; /* frames left */
    s16 x;
    s16 y;
    s16 z;
    u8 filler18[3];
    u8          : 7;
    u8 mirrored : 1; /* faces left */
};

#endif /* GUARD_STRUCT_POINT_MODEL_H */
