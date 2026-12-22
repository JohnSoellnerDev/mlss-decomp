/* Jumping and spinning point groups, and spring-turn point effects. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_jump_spring.h"
#include "globals.h"

// Eight-point object that spreads out while it turns and falls: each point is zoomed (8.8 fixed
// point), turned around the vertical axis by `yaw` (a table angle), tilted by the fixed angle 12,
// lowered by the fall and drawn at the object (mirrored when flags bit 7 is set). Every frame the
// zoom grows by a speed that slows down by 0x14, the yaw turns by 1 and gravity (0x60) speeds up the fall.
void obj_jump_zoom_turn_points_1cb8(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 zoom;
    s32 zoomVel;
    s32 yaw;
    s32 fallY;
    s32 fallVel;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    zoomVel = *data++;
    yaw = *data++;
    fallY = *data++;
    fallVel = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, yaw);
        MODEL_ROTATE(y, z, 12);
        y += fallY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    zoomVel -= 0x14;
    yaw += 1;
    fallY += fallVel;
    fallVel += 0x60; // gravity
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomVel;
    *data++ = yaw;
    *data++ = fallY;
    *data = fallVel;
}

/*
 * Draws 2 sprites on a ring that rises and turns: obj->data holds the height and the spin angle
 * (256 to a turn), then 2 x/y/z points. Each point is scaled by 24, turned in the screen plane by
 * the angle, tipped by a fixed 12/256 turn, lifted by the height, mirrored when the object is
 * flipped, offset by the object's position and placed on screen through the camera. Each frame the
 * height drops by 0x100 and the angle advances by 12.
 */
void obj_rise_turn_points_1f4c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 *data;
    s32 height;
    s32 angle;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    height = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 2; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x = x * 3 << 3;
        y = y * 3 << 3;
        z = z * 3 << 3;
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 12);
        y += height;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    height -= 0x100;
    angle += 0xC;
    data = obj->data;
    *data++ = height;
    *data = angle;
}

void obj_grow_spin_points_2180(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    s32 timer;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 t;
    s32 u;

    data = obj->data;
    timer = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 10; i++)
    {
        s32 oldX;

        MODEL_READ_POINT(x, y, z, data);
        t = timer * 0x60 + 0x800;
        u = x * t / 0x100;
        x = u;
        y = y * t / 0x100;
        z = z * t / 0x100;
        MODEL_ROTATE(z, x, timer * 2);
        MODEL_ROTATE(y, z, timer);
        /* MODEL_ROTATE(x, y, timer / 4) */
        oldX = x;
        t = oldX * MODEL_COS(timer / 4);
        x = (t - MODEL_SIN(timer / 4) * y) / 0x100;
        y = (y * MODEL_COS(timer / 4) + MODEL_SIN(timer / 4) * oldX) / 0x100;
        y -= 0x800;
        /* MODEL_PLACE(x, y, z, obj) */
        if (obj->mirrored)
        {
            u = obj->x;
            x = u - x / 0x100;
        }
        else
        {
            u = obj->x;
            x = u + x / 0x100;
        }
        y = obj->y + y / 0x100;
        z = obj->z + z / 0x100;
        model_point_to_screen(&x, &y, &z);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    timer += 2;
    data = obj->data;
    *data = timer;
}

void obj_grow_spin_points_2428(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    s32 timer;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 t;
    s32 u;

    data = obj->data;
    timer = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        s32 oldX;

        MODEL_READ_POINT(x, y, z, data);
        t = timer * 0x60 + 0x800;
        u = x * t / 0x100;
        x = u;
        y = y * t / 0x100;
        z = z * t / 0x100;
        MODEL_ROTATE(z, x, timer * 2);
        MODEL_ROTATE(y, z, timer);
        /* MODEL_ROTATE(x, y, timer / 4) */
        oldX = x;
        t = oldX * MODEL_COS(timer / 4);
        x = (t - MODEL_SIN(timer / 4) * y) / 0x100;
        y = (y * MODEL_COS(timer / 4) + MODEL_SIN(timer / 4) * oldX) / 0x100;
        y -= 0x800;
        /* MODEL_PLACE(x, y, z, obj) */
        if (obj->mirrored)
        {
            u = obj->x;
            x = u - x / 0x100;
        }
        else
        {
            u = obj->x;
            x = u + x / 0x100;
        }
        y = obj->y + y / 0x100;
        z = obj->z + z / 0x100;
        model_point_to_screen(&x, &y, &z);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    timer += 2;
    data = obj->data;
    *data = timer;
}

void obj_grow_spin_points_26d0(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    s32 timer;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 t;
    s32 u;

    data = obj->data;
    timer = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        s32 oldX;

        MODEL_READ_POINT(x, y, z, data);
        t = timer * 0x60 + 0x800;
        u = x * t / 0x100;
        x = u;
        y = y * t / 0x100;
        z = z * t / 0x100;
        MODEL_ROTATE(z, x, timer * 2);
        MODEL_ROTATE(y, z, timer);
        /* MODEL_ROTATE(x, y, timer / 4) */
        oldX = x;
        t = oldX * MODEL_COS(timer / 4);
        x = (t - MODEL_SIN(timer / 4) * y) / 0x100;
        y = (y * MODEL_COS(timer / 4) + MODEL_SIN(timer / 4) * oldX) / 0x100;
        /* MODEL_PLACE(x, y, z, obj) */
        if (obj->mirrored)
        {
            u = obj->x;
            x = u - x / 0x100;
        }
        else
        {
            u = obj->x;
            x = u + x / 0x100;
        }
        y = obj->y + y / 0x100;
        z = obj->z + z / 0x100;
        model_point_to_screen(&x, &y, &z);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    timer += 2;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;
    data = obj->data;
    *data = timer;
}

void obj_grow_spin_points_2980(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    s32 timer;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 t;
    s32 u;

    data = obj->data;
    timer = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        s32 oldX;

        MODEL_READ_POINT(x, y, z, data);
        t = timer * 0x60 + 0x800;
        u = x * t / 0x100;
        x = u;
        y = y * t / 0x100;
        z = z * t / 0x100;
        MODEL_ROTATE(z, x, timer * 2);
        MODEL_ROTATE(y, z, timer);
        /* MODEL_ROTATE(x, y, timer / 4) */
        oldX = x;
        t = oldX * MODEL_COS(timer / 4);
        x = (t - MODEL_SIN(timer / 4) * y) / 0x100;
        y = (y * MODEL_COS(timer / 4) + MODEL_SIN(timer / 4) * oldX) / 0x100;
        y -= 0xC00;
        /* MODEL_PLACE(x, y, z, obj) */
        if (obj->mirrored)
        {
            u = obj->x;
            x = u - x / 0x100;
        }
        else
        {
            u = obj->x;
            x = u + x / 0x100;
        }
        y = obj->y + y / 0x100;
        z = obj->z + z / 0x100;
        model_point_to_screen(&x, &y, &z);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    timer += 2;
    sprite->rotation = (obj->mirrored ? -timer : timer) << 9;
    sprite->scaleX = 0x1F0;
    sprite->scaleY = 0x1F0;
    data = obj->data;
    *data = timer;
}

/*
 * Effect update: two sprites whose offsets (8.8 fixed point) are scaled by a
 * fixed zoom, turned by a yaw angle that swings back and forth like a spring
 * (the angle also lifts them in Y), tilted by a fixed pitch (angle 12), then
 * drawn around the object (mirrored in X when flag 0x80 is set).
 */
void obj_spring_turn_points_2c50(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 zoom;
    s32 angle;
    s32 angleVel;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    angle = *data++;
    angleVel = *data++;
    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);
    for (i = 0; i < 2; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 12);
        y += angle;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    /* spring: the angle accelerates back towards 0 */
    angle += angleVel;
    angleVel -= angle / 0x80;
    data = obj->data;
    *data++ = zoom;
    *data++ = angle;
    *data = angleVel;
}
