/* Effects 172 to 185: bubbles, weapons and caps that are knocked away, fireballs. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_drift_hop.h"

/* The same for a piece that also flies sideways, at half the speed after each bounce. */
static inline void point_bounce_aside(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 rebound = *data++;
    s32 unused = *data++;

    MODEL_DRAW_ONE_AT(obj, obj->sprite, data, offsetX, offsetY);
    offsetX += speedX;
    offsetY += speedY;
    speedY += 0x40;
    if (offsetY > 0)
    {
        speedX /= 2;
        offsetY = 0;
        MODEL_REBOUND(speedY, rebound, 1);
    }
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = rebound;
    *data = unused;
}

/* A fireball shoots up and shrinks. */
static inline void model_fireball(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 size = *data++;
    s32 offsetY = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW(obj, sprite, data, 5, { y += offsetY; });
    offsetY -= 0x400;
    size -= 0x20;
    MODEL_SIZE_SPRITE(sprite, size);
    data = obj->data;
    *data++ = size;
    *data = offsetY;
}

void fx_bubble_spout_medium(struct PointModel *obj)
{
    point_rise(obj, 96, 192);
}

void fx_bubble_spout_small(struct PointModel *obj)
{
    point_rise(obj, 48, 96);
}

void fx_heart_rise(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetY = *data++;
    s32 speedY = *data++;

    MODEL_DRAW_ONE_AT(obj, obj->sprite, data, 0, offsetY);
    offsetY += speedY;
    data = obj->data;
    *data++ = offsetY;
    *data = speedY;
}

void fx_club_bounce_away(struct PointModel *obj)
{
    point_bounce_away(obj, 4);
}

void fx_hammer_bounce_away(struct PointModel *obj)
{
    point_bounce_away(obj, 16);
}

void fx_gold_hammer_bounce_away(struct PointModel *obj)
{
    point_bounce_away(obj, 16);
}

void fx_beanie_sucked_in(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;
    s32 turn = *data++;
    s32 size = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE_AT(obj, sprite, data, offsetX, offsetY);
    offsetX += speedX;
    offsetY += speedY;
    turn += 4;
    MODEL_TURN_SPRITE(obj, sprite, turn);
    size -= 12;
    MODEL_SIZE_SPRITE(sprite, size);
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data++ = speedY;
    *data++ = turn;
    *data = size;
}

void fx_speck_ring5_converge(struct PointModel *obj)
{
    MODEL_CONVERGE(obj);
}

void fx_fireball_fly_up_1(struct PointModel *obj)
{
    model_fireball(obj);
}

void fx_fireball_fly_up_2(struct PointModel *obj)
{
    model_fireball(obj);
}

void fx_purple_fireball_fly_up(struct PointModel *obj)
{
    model_fireball(obj);
}

void fx_red_oho_jee_bounce(struct PointModel *obj)
{
    point_bounce_aside(obj);
}

void fx_blue_oho_jee_bounce(struct PointModel *obj)
{
    point_bounce_aside(obj);
}

void fx_beanie_knocked_up(struct PointModel *obj)
{
    point_fly_turning(obj, 0x40, 2);
}
