/* Bouncing zoom points and spinning models that rise. */

#include "global.h"
#include "struct/oam_node.h"
#include "struct/point_obj.h"
#include "struct/obj_list_head.h"
#include "struct/part_obj.h"
#include "struct/point1_obj.h"
#include "struct/model_point.h"
#include "structs.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/ram_routines.h"
#include "effect/point_model_bounce_rise.h"
#include "globals.h"

/*
 * Draws 1 sprite that bounces while it zooms. obj->data holds a scale, its per-frame step, a
 * height above the ground (negative is up), the falling velocity and a bounce counter (negative,
 * counting up to 0), then 1 x/y/z point. The point is scaled by scale/256, tilted by a fixed angle
 * (12/256 of a turn), raised by the height, mirrored when the object is flipped, offset by the
 * object's position and placed on screen through the camera. Afterwards the scale grows by its
 * step and the height falls under gravity (0x40 per frame); on landing the zoom step halves and
 * the sprite bounces back up with counter * 256, until the counter reaches 0.
 */
void obj_bounce_zoom_point_a(struct PointObj *obj)
{
    struct ModelPoint pt;
    s32 *data;
    s32 scale;
    s32 scaleStep;
    s32 height;
    s32 fallVel;
    s32 bounce;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 ry;
    s32 tmp;
    s32 offs;

    data = obj->data;
    scale = *data++;
    scaleStep = *data++;
    height = *data++;
    fallVel = *data++;
    bounce = *data++;
    pt.oam = obj->rec->model;
    pieceCount = block_flag_byte(obj->rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.oam, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        srcX = *data++;
        pt.x = srcX;
        srcY = *data++;
        pt.y = srcY;
        srcZ = *data++;
        pt.z = srcZ;

        /* scale */
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (srcY * scale) / 0x100;
        pt.y = sy;
        sz = (srcZ * scale) / 0x100;
        pt.z = sz;

        /* fixed tilt towards the camera */
        tmp = sy;
        tmp = tmp * (gCosineTable[12] / 0x40);
        ry = (tmp - (gSineTable[12] / 0x40) * sz) / 0x100;
        pt.y = ry;
        pt.z = ((sz * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * sy)) / 0x100;
        pt.y = ry + height;
        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            offs = sx;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = tmp - offs;
        }
        else
        {
            tmp = obj->posX;
            offs = sx;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = tmp + offs;
        }
        tmp = obj->posY;
        offs = pt.y;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.y = tmp + offs;
        tmp = obj->posZ;
        offs = pt.z;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.z = tmp + offs;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(cursor, pieceCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!cursorSaved)
        {
            pt.oam = gModelCtx->oamCur;
            cursorSaved = 1;
        }
    }
    if (cursorSaved)
    {
        gModelCtx->oamCur = pt.oam;
    }
    scale += scaleStep;
    height += fallVel;
    fallVel += 0x40;
    if (height > 0)
    {
        /* landed: bounce back up, a little less each time */
        scaleStep = scaleStep / 2;
        height = 0;
        bounce++;
        if (bounce > 0)
        {
            bounce = 0;
        }
        fallVel = bounce << 8;
    }
    data = obj->data;
    *data++ = scale;
    *data++ = scaleStep;
    *data++ = height;
    *data++ = fallVel;
    *data = bounce;
}

/* Bouncing effect: draws the sprite at one model point, zoomed and tilted by angle 12, at a height
 * that falls under gravity. Each time it lands it bounces back up a little less high and zooms half
 * as fast, until it comes to rest. */
void obj_bounce_zoom_point_b(struct PointObj *obj)
{
    struct ModelPoint pt;
    s32 *data;
    s32 scale;
    s32 scaleStep;
    s32 height;
    s32 fallVel;
    s32 bounce;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 x;
    s32 y;
    s32 z;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 ry;
    s32 tmp;
    s32 offs;

    data = obj->data;
    scale = *data++;
    scaleStep = *data++;
    height = *data++;
    fallVel = *data++;
    bounce = *data++;
    pt.oam = obj->rec->model;
    pieceCount = block_flag_byte(obj->rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.oam, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        x = *data++;
        pt.x = x;
        y = *data++;
        pt.y = y;
        z = *data++;
        pt.z = z;

        /* zoom the point (8.8 fixed point), tilt it around the X axis, lift it */
        sx = (x * scale) / 0x100;
        pt.x = sx;
        sy = (y * scale) / 0x100;
        pt.y = sy;
        sz = (z * scale) / 0x100;
        pt.z = sz;
        tmp = sy;
        tmp = tmp * (gCosineTable[12] / 0x40);
        ry = (tmp - (gSineTable[12] / 0x40) * sz) / 0x100;
        pt.y = ry;
        pt.z = ((sz * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * sy)) / 0x100;
        pt.y = ry + height;

        /* place it around the object, mirrored if the object faces left */
        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            offs = sx;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = tmp - offs;
        }
        else
        {
            tmp = obj->posX;
            offs = sx;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = tmp + offs;
        }
        tmp = obj->posY;
        offs = pt.y;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.y = tmp + offs;
        tmp = obj->posZ;
        offs = pt.z;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.z = tmp + offs;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(cursor, pieceCount, pt.x, pt.y, pt.z << 14, 0, 0);

        /* the first copy uses the sprite's own OAM rows, any others take free ones */
        if (!cursorSaved)
        {
            pt.oam = gModelCtx->oamCur;
            cursorSaved = 1;
        }
    }
    if (cursorSaved)
    {
        gModelCtx->oamCur = pt.oam;
    }

    scale += scaleStep;
    height += fallVel;
    fallVel += 0x40;
    /* landed (heights are negative upwards): bounce with the next, weaker speed */
    if (height > 0)
    {
        scaleStep = scaleStep / 2;
        height = 0;
        bounce++;
        if (bounce > 0)
        {
            bounce = 0;
        }
        fallVel = bounce << 8;
    }

    data = obj->data;
    *data++ = scale;
    *data++ = scaleStep;
    *data++ = height;
    *data++ = fallVel;
    *data = bounce;
}

/*
 * Draws 10 sprites that bounce while they zoom. obj->data holds a scale, its per-frame step, a
 * height above the ground (negative is up), the falling velocity and a bounce counter (negative,
 * counting up to 0), then 10 x/y/z points. Each point is scaled by scale/256, tilted by a fixed
 * angle (12/256 of a turn), raised by the height, mirrored when the object is flipped, offset by
 * the object's position and placed on screen through the camera. Afterwards the scale grows by its
 * step and the height falls under gravity (0x40 per frame); on landing the zoom step halves and
 * the sprites bounce back up with counter * 256, until the counter reaches 0.
 */
void obj_bounce_zoom_model10(struct PointObj *obj)
{
    struct ModelPoint pt;
    s32 *data;
    s32 scale;
    s32 scaleStep;
    s32 height;
    s32 fallVel;
    s32 bounce;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 ry;
    s32 tmp;
    s32 offs;

    data = obj->data;
    scale = *data++;
    scaleStep = *data++;
    height = *data++;
    fallVel = *data++;
    bounce = *data++;
    pt.oam = obj->rec->model;
    pieceCount = block_flag_byte(obj->rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.oam, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.oam;
    for (i = 0; i < 10; i++)
    {
        srcX = *data++;
        pt.x = srcX;
        srcY = *data++;
        pt.y = srcY;
        srcZ = *data++;
        pt.z = srcZ;

        /* scale */
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (srcY * scale) / 0x100;
        pt.y = sy;
        sz = (srcZ * scale) / 0x100;
        pt.z = sz;

        /* fixed tilt towards the camera */
        tmp = sy;
        tmp = tmp * (gCosineTable[12] / 0x40);
        ry = (tmp - (gSineTable[12] / 0x40) * sz) / 0x100;
        pt.y = ry;
        pt.z = ((sz * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * sy)) / 0x100;
        pt.y = ry + height;
        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            offs = sx;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = tmp - offs;
        }
        else
        {
            tmp = obj->posX;
            offs = sx;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = tmp + offs;
        }
        tmp = obj->posY;
        offs = pt.y;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.y = tmp + offs;
        tmp = obj->posZ;
        offs = pt.z;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.z = tmp + offs;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(cursor, pieceCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!cursorSaved)
        {
            pt.oam = gModelCtx->oamCur;
            cursorSaved = 1;
        }
    }
    if (cursorSaved)
    {
        gModelCtx->oamCur = pt.oam;
    }
    scale += scaleStep;
    height += fallVel;
    fallVel += 0x40;
    if (height > 0)
    {
        /* landed: bounce back up, a little less each time */
        scaleStep = scaleStep / 2;
        height = 0;
        bounce++;
        if (bounce > 0)
        {
            bounce = 0;
        }
        fallVel = bounce << 8;
    }
    data = obj->data;
    *data++ = scale;
    *data++ = scaleStep;
    *data++ = height;
    *data++ = fallVel;
    *data = bounce;
}

// Single point that bounces: its height (8.8 fixed, negative is up) falls by the speed and the
// speed grows by gravity (0x40). On landing the height clamps to 0 and the bounce count rises
// towards 0; the next rebound speed is bounce << 8, so each bounce is weaker until it stops.
void obj_bounce_point_plain(struct Point1Obj *obj)
{
    struct ModelPoint l;
    u32 cursorSaved;
    s32 *words;
    s32 height;
    s32 speed;
    s32 bounce;
    u32 pieceCount;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 i;
    s32 srcX;
    s32 srcY;
    s32 tmp;
    s32 offs;

    words = obj->data;
    height = *words++;
    speed = *words++;
    bounce = *words++;
    l.oam = obj->rec->model;
    pieceCount = block_flag_byte(obj->rec);
    cursorSaved = 0;
    oam_list_rows_b(l.oam, pieceCount);
    py = &l.y;
    pz = &l.z;
    cursor = &l.oam;
    for (i = 0; i < 1; i++)
    {
        srcX = *words++;
        l.x = srcX;
        srcY = *words++;
        l.y = srcY;
        l.z = *words++;
        l.y = srcY + height;
        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            l.x = tmp - offs;
        }
        else
        {
            tmp = obj->posX;
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            l.x = tmp + offs;
        }
        tmp = obj->posY;
        offs = l.y;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        l.y = tmp + offs;
        tmp = obj->posZ;
        offs = l.z;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        l.z = tmp + offs;
        offset_words_camera(&l.x, py, pz, 0);
        oam_place_points(cursor, pieceCount, l.x, l.y, l.z << 14, 0, 0);
        if (!cursorSaved)
        {
            l.oam = gModelCtx->oamCur;
            cursorSaved = 1;
        }
    }
    if (cursorSaved)
    {
        gModelCtx->oamCur = l.oam;
    }
    height += speed;
    speed += 0x40;
    if (height > 0)
    {
        height = 0;
        bounce++;
        if (bounce > 0)
        {
            bounce = 0;
        }
        speed = bounce << 8;
    }
    words = obj->data;
    *words++ = height;
    *words++ = speed;
    *words = bounce;
}

/* Effect update: draws 3 pieces that spread out (scale grows by a step that shrinks to 7/8 each frame),
   spin around the vertical axis (6/256 per frame), are tilted by a fixed angle (12/256) and rise by
   0x300 per frame; state is 4 words in obj->data. */
void obj_spin_rise_model3_fast(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 yawIdx;
    s32 scaleStep;
    s32 yaw;
    s32 yOffset;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    u32 *state;
    s16 *sinTable;
    s16 *cosp;
    s16 *sinp;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 t;
    s32 pos;

    state = obj->data;
    scale = *state++;
    scaleStep = *state++;
    yaw = *state++;
    yOffset = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    /* each piece: its offset (x, y, z) follows the state words */
    for (piece = 0; piece < 3; piece++)
    {
        srcX = *state++;
        pt.x = srcX;
        pt.y = *state++;
        pt.z = *state++;
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;
        /* spin around the vertical axis */
        ry = sz;
        yawIdx = yaw & 0xFF;
        cosp = &gCosineTable[yawIdx];
        ry = ry * (*cosp / 0x40);
        sinTable = gSineTable;
        sinp = sinTable + yawIdx;
        rz = (ry - (*sinp / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosp / 0x40) + (*sinp / 0x40) * sz) / 0x100;
        pt.x = rx;
        /* tilt around the x axis */
        t = sy;
        t = t * (gCosineTable[12] / 0x40);
        ry = (t - (sinTable[12] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = ((rz * (gCosineTable[12] / 0x40)) + ((sinTable[12] / 0x40) * sy)) / 0x100;
        pt.y = ry + yOffset;

        /* bit 7: mirrored */
        if (obj->flags & 0x80)
        {
            t = obj->posX;
            pos = rx;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t - pos;
        }
        else
        {
            t = obj->posX;
            pos = rx;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, attr, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved)
        {
            pt.oam = gModelCtx->oamCur;
            modelSaved = 1;
        }
    }
    if (modelSaved)
    {
        gModelCtx->oamCur = pt.oam;
    }
    scale += scaleStep;
    scaleStep = (scaleStep * 7) / 8;
    yaw += 6;
    yOffset -= 0x300;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleStep;
    *state++ = yaw;
    *state = yOffset;
}

/* Effect update: draws 3 pieces that spread out (scale grows by a step that shrinks to 7/8 each frame),
   spin around the vertical axis (3/256 per frame), are tilted by a fixed angle (12/256) and rise by
   0x200 per frame; state is 4 words in obj->data. */
void obj_spin_rise_model3_a(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 yawIdx;
    s32 scaleStep;
    s32 yaw;
    s32 yOffset;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    u32 *state;
    s16 *sinTable;
    s16 *cosp;
    s16 *sinp;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 t;
    s32 pos;

    state = obj->data;
    scale = *state++;
    scaleStep = *state++;
    yaw = *state++;
    yOffset = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    /* each piece: its offset (x, y, z) follows the state words */
    for (piece = 0; piece < 3; piece++)
    {
        srcX = *state++;
        pt.x = srcX;
        pt.y = *state++;
        pt.z = *state++;
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;
        /* spin around the vertical axis */
        ry = sz;
        yawIdx = yaw & 0xFF;
        cosp = &gCosineTable[yawIdx];
        ry = ry * (*cosp / 0x40);
        sinTable = gSineTable;
        sinp = sinTable + yawIdx;
        rz = (ry - (*sinp / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosp / 0x40) + (*sinp / 0x40) * sz) / 0x100;
        pt.x = rx;
        /* tilt around the x axis */
        t = sy;
        t = t * (gCosineTable[12] / 0x40);
        ry = (t - (sinTable[12] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = ((rz * (gCosineTable[12] / 0x40)) + ((sinTable[12] / 0x40) * sy)) / 0x100;
        pt.y = ry + yOffset;

        /* bit 7: mirrored */
        if (obj->flags & 0x80)
        {
            t = obj->posX;
            pos = rx;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t - pos;
        }
        else
        {
            t = obj->posX;
            pos = rx;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, attr, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved)
        {
            pt.oam = gModelCtx->oamCur;
            modelSaved = 1;
        }
    }
    if (modelSaved)
    {
        gModelCtx->oamCur = pt.oam;
    }
    scale += scaleStep;
    scaleStep = (scaleStep * 7) / 8;
    yaw += 3;
    yOffset -= 0x200;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleStep;
    *state++ = yaw;
    *state = yOffset;
}

// Three-point object that spins while it rises: each point is zoomed (8.8 fixed point), turned
// around the vertical axis by `yaw` (a table angle), tilted by the fixed angle 12, lifted and drawn
// at the object (mirrored when flags bit 7 is set). Every frame the zoom grows by a speed that
// shrinks to 7/8, the yaw turns by 3 and the object rises by 0x200.
void obj_spin_rise_model3_b(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 zoom;
    s32 yawIdx;
    s32 zoomVel;
    s32 yaw;
    s32 lift;
    struct PartObj *rec;
    u32 oamFlags;
    u32 modelSaved;
    s32 i;
    s32 *pY;
    s32 *pZ;
    struct OamNode **pModel;
    u32 *words;
    s16 *sinTab;
    s16 *cosYaw;
    s16 *sinYaw;
    s32 px;
    s32 zx;
    s32 zy;
    s32 zz;
    s32 yawX;
    s32 tiltY;
    s32 yawZ;
    s32 t;
    s32 pos;

    words = obj->data;
    zoom = *words++;
    zoomVel = *words++;
    yaw = *words++;
    lift = *words++;
    rec = obj->rec;
    pt.oam = rec->model;
    oamFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, oamFlags);
    pY = &pt.y;
    pZ = &pt.z;
    pModel = &pt.oam;
    for (i = 0; i < 3; i++)
    {
        // The point's offset from the object, zoomed.
        px = *words++;
        pt.x = px;
        pt.y = *words++;
        pt.z = *words++;
        zx = (px * zoom) / 0x100;
        pt.x = zx;
        zy = (pt.y * zoom) / 0x100;
        pt.y = zy;
        zz = (pt.z * zoom) / 0x100;
        pt.z = zz;
        // Turn it around the vertical axis...
        tiltY = zz;
        yawIdx = yaw & 0xFF;
        cosYaw = &gCosineTable[yawIdx];
        tiltY = tiltY * (*cosYaw / 0x40);
        sinTab = gSineTable;
        sinYaw = sinTab + yawIdx;
        yawZ = (tiltY - (*sinYaw / 0x40) * zx) / 0x100;
        pt.z = yawZ;
        yawX = (zx * (*cosYaw / 0x40) + (*sinYaw / 0x40) * zz) / 0x100;
        pt.x = yawX;
        // ...and tilt it.
        t = zy;
        t = t * (gCosineTable[12] / 0x40);
        tiltY = (t - (sinTab[12] / 0x40) * yawZ) / 0x100;
        pt.y = tiltY;
        pt.z = ((yawZ * (gCosineTable[12] / 0x40)) + ((sinTab[12] / 0x40) * zy)) / 0x100;
        pt.y = tiltY + lift;

        if (obj->flags & 0x80)
        {
            t = obj->posX;
            pos = yawX;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t - pos;
        }
        else
        {
            t = obj->posX;
            pos = yawX;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, pY, pZ, 0);
        oam_place_points(pModel, oamFlags, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved)
        {
            pt.oam = gModelCtx->oamCur;
            modelSaved = 1;
        }
    }
    if (modelSaved)
    {
        gModelCtx->oamCur = pt.oam;
    }
    zoom += zoomVel;
    zoomVel = (zoomVel * 7) / 8;
    yaw += 3;
    lift -= 0x200;
    words = obj->data;
    *words++ = zoom;
    *words++ = zoomVel;
    *words++ = yaw;
    *words = lift;
}

/* Effect update (same as obj_spin_rise_model3_a): draws 3 pieces that spread out (scale grows by a step
   that shrinks to 7/8 each frame), spin around the vertical axis (3/256 per frame), are tilted by a fixed
   angle (12/256) and rise by 0x200 per frame; state is 4 words in obj->data. */
void obj_spin_rise_model3_c(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 yawIdx;
    s32 scaleStep;
    s32 yaw;
    s32 yOffset;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    u32 *state;
    s16 *sinTable;
    s16 *cosp;
    s16 *sinp;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 t;
    s32 pos;

    state = obj->data;
    scale = *state++;
    scaleStep = *state++;
    yaw = *state++;
    yOffset = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    /* each piece: its offset (x, y, z) follows the state words */
    for (piece = 0; piece < 3; piece++)
    {
        srcX = *state++;
        pt.x = srcX;
        pt.y = *state++;
        pt.z = *state++;
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;
        /* spin around the vertical axis */
        ry = sz;
        yawIdx = yaw & 0xFF;
        cosp = &gCosineTable[yawIdx];
        ry = ry * (*cosp / 0x40);
        sinTable = gSineTable;
        sinp = sinTable + yawIdx;
        rz = (ry - (*sinp / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosp / 0x40) + (*sinp / 0x40) * sz) / 0x100;
        pt.x = rx;
        /* tilt around the x axis */
        t = sy;
        t = t * (gCosineTable[12] / 0x40);
        ry = (t - (sinTable[12] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = ((rz * (gCosineTable[12] / 0x40)) + ((sinTable[12] / 0x40) * sy)) / 0x100;
        pt.y = ry + yOffset;

        /* bit 7: mirrored */
        if (obj->flags & 0x80)
        {
            t = obj->posX;
            pos = rx;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t - pos;
        }
        else
        {
            t = obj->posX;
            pos = rx;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, attr, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved)
        {
            pt.oam = gModelCtx->oamCur;
            modelSaved = 1;
        }
    }
    if (modelSaved)
    {
        gModelCtx->oamCur = pt.oam;
    }
    scale += scaleStep;
    scaleStep = (scaleStep * 7) / 8;
    yaw += 3;
    yOffset -= 0x200;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleStep;
    *state++ = yaw;
    *state = yOffset;
}

/* Effect update: draws 12 pieces that spread out (scale grows by a step that shrinks to 7/8 each frame),
   spin around the vertical axis (3/256 per frame), are tilted by a fixed angle (12/256) and rise by
   0x200 per frame; state is 4 words in obj->data. */
void obj_spin_rise_model12(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 yawIdx;
    s32 scaleStep;
    s32 yaw;
    s32 yOffset;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    u32 *state;
    s16 *sinTable;
    s16 *cosp;
    s16 *sinp;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 t;
    s32 pos;

    state = obj->data;
    scale = *state++;
    scaleStep = *state++;
    yaw = *state++;
    yOffset = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    /* each piece: its offset (x, y, z) follows the state words */
    for (piece = 0; piece < 12; piece++)
    {
        srcX = *state++;
        pt.x = srcX;
        pt.y = *state++;
        pt.z = *state++;
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;
        /* spin around the vertical axis */
        ry = sz;
        yawIdx = yaw & 0xFF;
        cosp = &gCosineTable[yawIdx];
        ry = ry * (*cosp / 0x40);
        sinTable = gSineTable;
        sinp = sinTable + yawIdx;
        rz = (ry - (*sinp / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosp / 0x40) + (*sinp / 0x40) * sz) / 0x100;
        pt.x = rx;
        /* tilt around the x axis */
        t = sy;
        t = t * (gCosineTable[12] / 0x40);
        ry = (t - (sinTable[12] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = ((rz * (gCosineTable[12] / 0x40)) + ((sinTable[12] / 0x40) * sy)) / 0x100;
        pt.y = ry + yOffset;

        /* bit 7: mirrored */
        if (obj->flags & 0x80)
        {
            t = obj->posX;
            pos = rx;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t - pos;
        }
        else
        {
            t = obj->posX;
            pos = rx;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, attr, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved)
        {
            pt.oam = gModelCtx->oamCur;
            modelSaved = 1;
        }
    }
    if (modelSaved)
    {
        gModelCtx->oamCur = pt.oam;
    }
    scale += scaleStep;
    scaleStep = (scaleStep * 7) / 8;
    yaw += 3;
    yOffset -= 0x200;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleStep;
    *state++ = yaw;
    *state = yOffset;
}
