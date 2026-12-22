/* Spring-bobbing and bouncing point effects, and spinning point rings. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_spring_bounce.h"
#include "globals.h"

/*
 * Draws 2 sprites that bob on a spring. obj->data holds a scale, the spring's displacement and
 * its velocity, then 2 x/y/z points. Each point is scaled by scale/256, turned about the
 * vertical axis by the displacement (as an angle, 256 to a turn), tilted by a fixed angle
 * (12/256 of a turn), raised or lowered by the displacement, mirrored when the object is
 * flipped, offset by the object's position and placed on screen through the camera. Afterwards
 * the spring moves on: the displacement grows by the velocity, which is pulled back by 1/128 of it.
 */
void obj_spring_turn_points_2eb8(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 scale;
    s32 spring;
    s32 springVel;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    spring = *data++;
    springVel = *data++;
    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);
    for (i = 0; i < 2; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spring);
        MODEL_ROTATE(y, z, 12);
        y += spring;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    spring += springVel;
    springVel -= spring / 0x80;
    data = obj->data;
    *data++ = scale;
    *data++ = spring;
    *data = springVel;
}

/*
 * Draws 2 sprites that bob on a spring (same as obj_spring_turn_points_2eb8). obj->data holds a
 * scale, the spring's displacement and its velocity, then 2 x/y/z points. Each point is scaled by
 * scale/256, turned about the vertical axis by the displacement (as an angle, 256 to a turn),
 * tilted by a fixed angle (12/256 of a turn), raised or lowered by the displacement, mirrored when
 * the object is flipped, offset by the object's position and placed on screen through the camera.
 * Afterwards the spring moves on: the displacement grows by the velocity, which is pulled back by
 * 1/128 of it.
 */
void obj_spring_turn_points_3120(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 scale;
    s32 spring;
    s32 springVel;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    spring = *data++;
    springVel = *data++;
    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);
    for (i = 0; i < 2; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spring);
        MODEL_ROTATE(y, z, 12);
        y += spring;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    spring += springVel;
    springVel -= spring / 0x80;
    data = obj->data;
    *data++ = scale;
    *data++ = spring;
    *data = springVel;
}

/*
 * Effect update: two sprites whose offsets (8.8 fixed point) are scaled by a
 * fixed zoom, turned by a yaw angle that swings back and forth like a spring
 * (the angle also lifts them in Y), tilted by a fixed pitch (angle 12), then
 * drawn around the object (mirrored in X when flag 0x80 is set).
 * Same as obj_spring_turn_points_2c50.
 */
void obj_spring_turn_points_3388(struct PointModel *obj)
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

/*
 * Same as obj_spring_turn_points_2eb8: draws 2 sprites bobbing on a spring. obj->data holds a
 * scale, the spring's displacement and its velocity, then 2 x/y/z points; each is scaled, turned
 * by the displacement, tilted by 12/256 of a turn, raised by the displacement, mirrored when the
 * object is flipped, offset by its position and placed through the camera. Then the spring moves on.
 */
void obj_spring_turn_points_35f0(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 scale;
    s32 spring;
    s32 springVel;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    spring = *data++;
    springVel = *data++;
    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);
    for (i = 0; i < 2; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spring);
        MODEL_ROTATE(y, z, 12);
        y += spring;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    spring += springVel;
    springVel -= spring / 0x80;
    data = obj->data;
    *data++ = scale;
    *data++ = spring;
    *data = springVel;
}

/*
 * Draws 1 sprite that drifts sideways while it grows. obj->data holds the drift and the sprite's
 * scale, then 1 x/y/z point. The point is moved by the drift, mirrored when the object is flipped,
 * offset by the object's position and placed on screen through the camera. Afterwards the drift
 * grows by 3 pixels and the scale by 8/256.
 */
void obj_scroll_point_3858(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 drift;
    s32 scale;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    drift = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x += drift;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    drift += 0x300;
    scale += 8;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = drift;
    *data = scale;
}

/*
 * Draws 1 sprite that drifts sideways while it bounces and grows. obj->data holds the drift, the
 * bounce height and its velocity and the sprite's scale, then 1 x/y/z point. The point is moved by
 * the drift and the height, mirrored when the object is flipped, offset by the object's position
 * and placed on screen through the camera. Afterwards the drift grows by 2 pixels, gravity (0x80)
 * pulls the bounce down, landing (height > 0) kicks it back up at -0x600, and the scale grows by
 * 4/256.
 */
void obj_scroll_bounce_point_3978(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 drift;
    s32 bounce;
    s32 bounceVel;
    s32 scale;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    drift = *data++;
    bounce = *data++;
    bounceVel = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x += drift;
        y += bounce;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    drift += 0x200;
    bounce += bounceVel;
    bounceVel += 0x80;
    if (bounce > 0)
    {
        bounceVel = -0x600;
    }
    scale += 4;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = drift;
    *data++ = bounce;
    *data++ = bounceVel;
    *data = scale;
}

/*
 * Draws 3 sprites that grow, spin and sink. obj->data holds a scale, a turn angle (256 to a turn)
 * and a height, then 3 x/y/z points. Each point is scaled by scale/256, turned about the vertical
 * axis, tilted by 12/256 of a turn, raised by the height, mirrored when the object is flipped,
 * offset by the object's position and placed on screen through the camera. Each frame the scale
 * grows by 1.0, the angle by 4 and the height drops by 1.0.
 */
void obj_grow_turn_points_3ac0(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 scale;
    s32 angle;
    s32 height;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    angle = *data++;
    height = *data++;
    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);
    for (i = 0; i < 3; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 12);
        y += height;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += 0x100;
    angle += 4;
    height -= 0x100;
    data = obj->data;
    *data++ = scale;
    *data++ = angle;
    *data = height;
}

/* Effect update: draws 3 pieces that spread out (scale grows by a step that shrinks to 7/8 each frame),
   spin around the vertical axis, are tilted by a fixed angle (12/256) and rise steadily;
   state is 4 words in obj->data. */
void obj_damped_zoom_turn_points_3d24(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 scale;
    s32 scaleStep;
    s32 yaw;
    s32 yOffset;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleStep = *data++;
    yaw = *data++;
    yOffset = *data++;
    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);
    /* each i: its offset (x, y, z) follows the data words */
    for (i = 0; i < 3; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, yaw);
        MODEL_ROTATE(y, z, 12);
        y += yOffset;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleStep;
    scaleStep = (scaleStep * 7) / 8;
    yaw += 8;
    yOffset -= 0x200;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleStep;
    *data++ = yaw;
    *data = yOffset;
}

/*
 * Draws 1 sprite that bounces to rest. obj->data holds the bounce height (negative is up), its
 * velocity and a launch counter (counts up to 0), then 1 x/y/z point. The point is raised by the
 * height, mirrored when the object is flipped, offset by the object's position and placed on
 * screen through the camera. Afterwards gravity (0x40) pulls the velocity down; on landing the
 * sprite is launched again at counter * 256, each bounce lower, until the counter reaches 0.
 */
void obj_bounce_point_3fb0(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 height;
    s32 velocity;
    s32 launch;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    height = *data++;
    velocity = *data++;
    launch = *data++;
    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y += height;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    height += velocity;
    velocity += 0x40;
    if (height > 0)
    {
        height = 0;
        launch++;
        if (launch > 0)
        {
            launch = 0;
        }
        velocity = launch << 8;
    }
    data = obj->data;
    *data++ = height;
    *data++ = velocity;
    *data = launch;
}

/*
 * Draws 1 sprite that bounces to a stop (same as obj_bounce_point_3fb0). obj->data holds a height,
 * its velocity and the next rebound (negative, in 1/256 of the velocity's unit), then 1 x/y/z point.
 * The point is raised by the height, mirrored when the object is flipped, offset by the object's
 * position and placed on screen through the camera. Afterwards the height moves by the velocity,
 * which gravity pulls down by 0x40; on landing (height > 0) the rebound weakens by 1 (stopping at 0)
 * and kicks the velocity back up to rebound * 256.
 */
void obj_bounce_point_40dc(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 height;
    s32 heightVel;
    s32 rebound;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    height = *data++;
    heightVel = *data++;
    rebound = *data++;
    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y += height;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    height += heightVel;
    heightVel += 0x40;
    if (height > 0)
    {
        height = 0;
        rebound++;
        if (rebound > 0)
        {
            rebound = 0;
        }
        heightVel = rebound << 8;
    }
    data = obj->data;
    *data++ = height;
    *data++ = heightVel;
    *data = rebound;
}
