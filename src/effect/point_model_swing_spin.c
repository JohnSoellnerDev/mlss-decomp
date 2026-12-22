/* Effects 162 to 171: falling leaves, spinning stars, a wand and wings that are lost. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "effect/point_model_swing_spin.h"

/* The leaf rises slower and slower, then falls and turns back to the other side. */
void fx_leaf_flutter(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 offsetX = *data++;
    s32 speedX = *data++;
    s32 offsetY = *data++;
    s32 speedY = *data++;

    MODEL_DRAW_ONE_AT(obj, obj->sprite, data, offsetX, offsetY);
    offsetX += speedX;
    speedY -= 0x18;
    if (speedY < -0x100)
    {
        speedY = 0x100;
        speedX = -speedX;
    }
    offsetY += speedY;
    offsetY += 0x80;
    data = obj->data;
    *data++ = offsetX;
    *data++ = speedX;
    *data++ = offsetY;
    *data = speedY;
}

/* Its speed sideways is pulled back to the middle, its speed down is highest there. */
void fx_leaf_swing(struct PointModel *obj)
{
    s32 *data = obj->data;
    s32 offsetX = *data++;
    s32 offsetY = *data++;
    s32 speedX = *data++;
    s32 speedY = *data++;

    MODEL_DRAW_ONE_AT(obj, obj->sprite, data, offsetX, offsetY);
    speedX -= offsetX / 0x40;
    offsetX += speedX;
    speedY -= offsetX / 0x100;
    offsetY += speedY;
    data = obj->data;
    *data++ = offsetX;
    *data++ = offsetY;
    *data++ = speedX;
    *data = speedY;
}

void fx_small_star_ring5_spin_side(struct PointModel *obj)
{
    MODEL_SPIN_RING(obj, 5, 64, 4, 0x200);
}

void fx_small_star_ring5_spin_slanted(struct PointModel *obj)
{
    MODEL_SPIN_RING(obj, 5, 32, 4, 0x200);
}

void fx_small_star_ring5_spin_upright(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 shrink = *data++;
    s32 shrinkSpeed = *data++;
    s32 spin = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW(obj, sprite, data, 5, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(x, y, 82);
    });
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 3) / 4;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;
    MODEL_TURN_SPRITE_BY(obj, sprite, shrink, 8);
    MODEL_SIZE_SPRITE(sprite, 0x200 - shrink);
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

void fx_small_star_hoop5_spin(struct PointModel *obj)
{
    MODEL_SPIN_HOOP(obj, 5, 4, 0x200);
}

void fx_wand_bounce_away(struct PointModel *obj)
{
    point_bounce_away(obj, 16);
}

void fx_wing_fall_right(struct PointModel *obj)
{
    point_fly_turning(obj, 0x20, -6);
}

void fx_wing_fall_left(struct PointModel *obj)
{
    point_fly_turning(obj, 0x20, 6);
}

void fx_bubble_spout_large(struct PointModel *obj)
{
    point_rise(obj, 192, 384);
}
