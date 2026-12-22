/* Zoom and tilt models and single points with fixed offsets that rise or slide. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_tilt_zoom.h"
#include "globals.h"

void obj_tilt_zoom2_oam_c0_baf4(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 zoom;
    s32 vel;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    struct Sprite *sprite;
    data = obj->data;
    zoom = *data++;
    vel = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 2; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }

    MODEL_END(oam, oamTaken);
    zoom += vel;
    vel = (vel * 4) / 5;
    sprite->scaleX = 0xC0;
    sprite->scaleY = 0xC0;
    data = obj->data;
    *data++ = zoom;
    *data = vel;
}

/* Effect update: draws 2 pieces that spread out (scale grows by a speed that slows to 4/5 each frame),
   tipped 12/256 of a turn around the x axis; state is 2 words in obj->data (scale, scale speed),
   followed by each piece's offset (x, y, z). */
void obj_tilt_zoom2_bcd4(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 scale;
    s32 scaleSpeed;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 2; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 12);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 4) / 5;
    data = obj->data;
    *data++ = scale;
    *data = scaleSpeed;
}

/*
 * Effect update (the same as obj_tilt_zoom2_b920): draws 2 pieces whose offsets are scaled by the
 * zoom (8.8) and tilted by a fixed 12/256 turn around the x axis (y/z plane). The zoom grows by its
 * speed every frame and the speed drops to 4/5; state is 2 words in obj->data (zoom, zoom speed),
 * then 3 words per piece.
 */
void obj_tilt_zoom2_bea8(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 zoom;
    s32 zoomVel;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    zoomVel = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 2; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    zoomVel = (zoomVel * 4) / 5;
    data = obj->data;
    *data++ = zoom;
    *data = zoomVel;
}

/*
 * Draws an 8-part sprite model that zooms in: obj->data holds the zoom (8.8 fixed point),
 * the zoom velocity and the 8 parts' (x, y, z) offsets. Each offset is scaled by the zoom,
 * tilted about the X axis by angle 64 of the sine table and moved up 12 and back 1 pixel,
 * mirrored in X if obj->mirrored, then placed as OAM at the object's screen position.
 * Afterwards the zoom grows by its velocity, which slows to 7/8 each frame.
 */
void obj_model8_zoom_c07c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 zoom;
    s32 zoomVel;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    zoomVel = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        y -= 0xC00;
        z -= 0x100;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    zoomVel = (zoomVel * 7) / 8;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;
    data = obj->data;
    *data++ = zoom;
    *data = zoomVel;
}

/* Draws the object's sprite model at 8 points: obj->data holds the zoom (0x100 = 1.0), its
 * velocity, then 8 (x, y, z) offsets. Each offset is scaled by the zoom, turned by sine-table
 * angle 64 about the X axis, shifted by (0, -0xC00, -0x100), mirrored in x when flags bit 7 is set,
 * and placed relative to the object. The first copy reuses the model's own OAM rows, the others go
 * to the shared list at gModelCtx->model. Then the zoom grows by its velocity, which decays to 7/8. */
void obj_model8_zoom_c274(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 zoom;
    s32 zoomVel;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    zoomVel = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        y -= 0xC00;
        z -= 0x100;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    zoomVel = (zoomVel * 7) / 8;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;
    data = obj->data;
    *data++ = zoom;
    *data = zoomVel;
}

// Eight-point object that zooms out: each point is zoomed (8.8 fixed point), tilted by the fixed
// table angle 64, raised by 12 and pushed back by 1, then drawn at the object (mirrored when
// flags bit 7 is set). Every frame the zoom grows by a speed that decays to 7/8; the record's
// size stays at 0x200.
void obj_model8_zoom_c46c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 zoom;
    s32 zoomVel;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    // State: two data in obj->data, followed by the points.
    data = obj->data;
    zoom = *data++;
    zoomVel = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        y -= 0xC00;
        z -= 0x100;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    zoomVel = (zoomVel * 7) / 8;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;
    data = obj->data;
    *data++ = zoom;
    *data = zoomVel;
}

// Eight-point object whose zoom grows ever more slowly: each point is zoomed (8.8 fixed point), tilted
// by the fixed table angle 64, raised by 0xC and pulled forward by 1 (whole units) and drawn at the
// object (mirrored when flags bit 7 is set). Every frame the zoom speed decays to 7/8; the record's
// size stays 0x190.
void obj_model8_zoom_oam_190_c664(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 zoom;
    s32 zoomVel;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    // State: two data in obj->data, followed by the points.
    data = obj->data;
    zoom = *data++;
    zoomVel = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        y -= 0xC00;
        z -= 0x100;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    zoomVel = (zoomVel * 7) / 8; // friction
    sprite->scaleX = 0x190;
    sprite->scaleY = 0x190;
    data = obj->data;
    *data++ = zoom;
    *data = zoomVel;
}

// Same as obj_model8_zoom_c46c with the record's size held at 0x180: eight points zoomed
// (8.8 fixed point), tilted by the fixed table angle 64, raised by 12 and pushed back by 1, then
// drawn at the object (mirrored when flags bit 7 is set). The zoom speed decays to 7/8 per frame.
void obj_model8_zoom_oam_180_c85c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 zoom;
    s32 zoomVel;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    // State: two data in obj->data, followed by the points.
    data = obj->data;
    zoom = *data++;
    zoomVel = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        y -= 0xC00;
        z -= 0x100;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    zoomVel = (zoomVel * 7) / 8;
    sprite->scaleX = 0x180;
    sprite->scaleY = 0x180;
    data = obj->data;
    *data++ = zoom;
    *data = zoomVel;
}

/*
 * Effect update: draws 1 piece at its fixed offset from obj->data (3 words: x, y, z in 8.8),
 * moved up 12 and back 1 pixel and mirrored in x if obj->flags bit 7 is set, then sets the
 * record's unk4/unk6 (both 0x180).
 */
void obj_point_fixed_ca54(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y -= 0xC00;
        z -= 0x100;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    sprite->scaleX = 0x180;
    sprite->scaleY = 0x180;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when flag
// 0x80 is set), raised by 12 px and moved 1 px in z, and shrinks the sprite by 0x20/256 per frame. State in
// obj->data: the sprite scale, then the piece's x, y, z.
void obj_point_shrink_cb70(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 spriteScale;

    data = obj->data;
    spriteScale = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y -= 0xC00;
        z -= 0x100;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    spriteScale -= 0x20;
    sprite->scaleX = spriteScale;
    sprite->scaleY = spriteScale;
    data = obj->data;
    *data = spriteScale;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   POINT1_OBJ_MIRRORED is set), at a fixed 0xA0/0x100 scale. obj->data holds an extra x offset, which
   slides the piece left by half a pixel (0x80) each frame, then the piece's offset (x, y, z). */
void obj_point_slide_x_oam_a0_cc8c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 slide;

    data = obj->data;
    slide = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x += slide;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    slide -= 0x80;
    sprite->scaleX = 0xA0;
    sprite->scaleY = 0xA0;
    data = obj->data;
    *data = slide;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   POINT1_OBJ_MIRRORED is set), at a fixed 0x160/0x100 scale. obj->data holds an extra x offset, which
   slides the piece left by half a pixel (0x80) each frame, then the piece's offset (x, y, z). */
void obj_point_slide_x_oam_160_cd9c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 slide;

    data = obj->data;
    slide = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x += slide;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    slide -= 0x80;
    sprite->scaleX = 0x160;
    sprite->scaleY = 0x160;
    data = obj->data;
    *data = slide;
}
