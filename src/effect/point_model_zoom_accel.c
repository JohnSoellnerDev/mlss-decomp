/* Fixed-point zoom bursts that accelerate, grow and fall. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_zoom_accel.h"
#include "globals.h"

// Zoom burst at 5 model points: each frame the zoom grows, the sprite shrinks and spins faster,
// and the shrink speed accelerates.
void fx_big_star_ring5_spread(struct PointModel *obj)
{
    s32 zoom;
    s32 zoomSpeed;
    s32 shrink;
    s32 shrinkSpeed;
    struct Sprite *sprite;
    u32 *data;

    data = obj->data;
    zoom = *data++;
    zoomSpeed = *data++;
    shrink = *data++;
    shrinkSpeed = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 5, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 38);
        MODEL_ROTATE(y, z, 32);
    });
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 4) / 5;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    sprite->rotation = (obj->mirrored ? -shrink : shrink) / 8 << 8;
    sprite->scaleX = 0x100 - shrink;
    sprite->scaleY = 0x100 - shrink;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = shrink;
    *data = shrinkSpeed;
}

/* Draws a five-point model that spins while it zooms in or out: each point is scaled by scale, turned by spin
 * and tilted by a fixed angle, then placed at the object's position as an OAM point. The zoom and spin state
 * advances each frame and is written back to obj->data; the sprite's size fields follow the growing size. */
void fx_small_star_ring5_spin(struct PointModel *obj)
{
    s32 scale;
    s32 scaleSpeed;
    s32 size;
    s32 counter;
    s32 spin;
    struct Sprite *sprite;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    size = *data++;
    counter = *data++;
    spin = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 5, {
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 32);
    });
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 3) / 4;
    size += counter;
    counter++;
    spin += 6;
    sprite->rotation = (obj->mirrored ? -size : size) / 8 << 8;
    sprite->scaleX = 0x200 - size;
    sprite->scaleY = 0x200 - size;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = size;
    *data++ = counter;
    *data = spin;
}

// Zoom burst at 6 model points: the scale grows by scaleSpeed each frame while the speed
// decays to 4/5 of itself, the points spin around the vertical axis and tip over, and the
// sprite shrinks once the tenth frame has passed.
void fx_small_star_ring6_spin_near(struct PointModel *obj)
{
    s32 scale;
    s32 scaleSpeed;
    s32 spriteScale;
    s32 spin;
    s32 counter;
    struct Sprite *sprite;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    spriteScale = *data++;
    spin = *data++;
    counter = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 6, {
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 32);
    });
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 4) / 5;
    spin += 6;
    sprite->scaleX = spriteScale;
    sprite->scaleY = spriteScale;
    counter++;
    if (counter > 10)
    {
        spriteScale -= 0x20;
    }
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = spriteScale;
    *data++ = spin;
    *data = counter;
}

// Zoom-spin effect: draws the sprite at the 6 model points, each turned by the spin angle (which grows every
// frame) and tilted back by a fixed angle; the zoom eases out, and after 10 frames the sprite shrinks.
// State words: zoom, zoomSpeed, size, spin, counter.
void fx_small_star_ring6_spin_mid(struct PointModel *obj)
{
    s32 zoom;
    s32 zoomSpeed;
    s32 size;
    s32 spin;
    s32 counter;
    struct Sprite *sprite;
    u32 *data;

    data = obj->data;
    zoom = *data++;
    zoomSpeed = *data++;
    size = *data++;
    spin = *data++;
    counter = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 6, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 32);
    });

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    spin += 6;
    sprite->scaleX = size;
    sprite->scaleY = size;
    counter++;
    if (counter > 10)
    {
        size -= 0x20;
    }
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = size;
    *data++ = spin;
    *data = counter;
}

// Zoom and spin burst at 6 model points: the zoom grows while its speed decays, the sprite spins,
// and after 10 frames it starts to shrink.
void fx_small_star_ring6_spin_far(struct PointModel *obj)
{
    s32 zoom;
    s32 zoomSpeed;
    s32 size;
    s32 spin;
    s32 frame;
    struct Sprite *sprite;
    u32 *data;

    data = obj->data;
    zoom = *data++;
    zoomSpeed = *data++;
    size = *data++;
    spin = *data++;
    frame = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 6, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 32);
    });
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 10) / 11;
    spin += 6;
    sprite->scaleX = size;
    sprite->scaleY = size;
    frame++;
    if (frame > 10)
    {
        size -= 0x20;
    }
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data++ = size;
    *data++ = spin;
    *data = frame;
}

// Zoom burst at 6 model points: each frame the scale grows by its speed and the speed falls
// to 16/17 of itself, the points spin around the vertical axis and tip over an eighth of a turn,
// and after 20 frames the sprite shrinks by 0x20 a frame.
void fx_small_star_ring6_spin_farthest(struct PointModel *obj)
{
    s32 scale;
    s32 scaleSpeed;
    s32 spriteScale;
    s32 spin;
    s32 frames;
    struct Sprite *sprite;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    spriteScale = *data++;
    spin = *data++;
    frames = *data++;
    sprite = obj->sprite;
    /* each point: its offset (x, y, z) follows the header data */
    MODEL_DRAW(obj, sprite, data, 6, {
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 32);
    });
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 16) / 17;
    spin += 3;
    sprite->scaleX = spriteScale;
    sprite->scaleY = spriteScale;
    frames++;
    if (frames > 20)
    {
        spriteScale -= 0x20;
    }
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = spriteScale;
    *data++ = spin;
    *data = frames;
}

// Six-point object that grows and falls: each point is zoomed (8.8 fixed point), tilted by the fixed table
// angle 12, shifted by the x offset and the fall height and drawn at the object (mirrored when obj->mirrored
// is set). Every frame the zoom grows by 2.0, gravity speeds up the fall, and the sprite's size (0xA0 -
// shrink) shrinks ever faster.
void fx_purple_rock_spray6(struct PointModel *obj)
{
    u32 *data;
    s32 zoom;
    s32 shrink;
    s32 shrinkSpeed;
    s32 offsetX;
    s32 fallY;
    s32 fallVel;
    struct Sprite *sprite;
    s32 size;

    // State: six data in obj->data, followed by the points.
    data = obj->data;
    zoom = *data++;
    shrink = *data++;
    shrinkSpeed = *data++;
    offsetX = *data++;
    fallY = *data++;
    fallVel = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 6, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        x += offsetX;
        y += fallY;
    });
    zoom += 0x200;
    fallY += fallVel;
    fallVel += 0x60; // gravity
    shrink += shrinkSpeed;
    shrinkSpeed++;
    size = 0xA0 - shrink;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = zoom;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data++ = offsetX;
    *data++ = fallY;
    *data = fallVel;
}

// Ten-point object that grows and falls: each point is zoomed (8.8 fixed point), tilted by the fixed table
// angle 12, lowered by the fall height and drawn at the object (mirrored when obj->mirrored is set). Every
// frame the zoom grows by 4.0, gravity speeds up the fall, and the sprite's size (0x140 - shrink) shrinks
// ever faster.
void fx_purple_rock_spray10(struct PointModel *obj)
{
    s32 zoom;
    s32 shrink;
    s32 shrinkSpeed;
    s32 fallY;
    s32 fallVel;
    struct Sprite *sprite;
    u32 *data;

    // State: five data in obj->data, followed by the points.
    data = obj->data;
    zoom = *data++;
    shrink = *data++;
    shrinkSpeed = *data++;
    fallY = *data++;
    fallVel = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 10, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        y += fallY;
    });
    zoom += 0x400;
    fallY += fallVel;
    fallVel += 0x60; // gravity
    shrink += shrinkSpeed;
    shrinkSpeed++;
    sprite->scaleX = 0x140 - shrink;
    sprite->scaleY = 0x140 - shrink;
    data = obj->data;
    *data++ = zoom;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data++ = fallY;
    *data = fallVel;
}
