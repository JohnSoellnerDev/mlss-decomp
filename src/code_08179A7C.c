#include "global.h"
#include "ram_routines.h"
#include "point1_obj.h"
#include "effect/point_model_bounce_turn.h"
#include "effect/point_model_zoom_fall.h"

/* Draws the object's spinning three-point shape and steps it on. The object data holds the height,
 * the yaw angle, then three points: each is scaled by 24, turned by the yaw around the vertical axis
 * and tilted by the fixed angle 12, then placed at the object's position with the camera offset. The
 * first point's OAM entries come from the record; the rest take the model context's free OAM list
 * (gModelCtx + 0x38), whose head is put back after the last point. Each call adds 0xB to the yaw and
 * takes 0x400 off the height. */
void spin_scroll_9a7c(struct Point1Obj *obj)
{
    struct Point1Local pt;
    s16 *cosEntry;
    s16 *sinEntry;
    struct ObjRecord *rec;
    u32 *data;
    s32 height;
    s32 angle;
    u32 rowCount;
    u32 cursorSaved;
    s32 remaining;
    s32 *zPtr;
    u32 *oamPtr;
    s32 *yPtr;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 rotX;
    s32 rotY;
    s32 rotZ;
    s32 tmp;
    s32 screenDX;

    data = obj->data;
    height = *data++;
    angle = *data++;
    rec = obj->rec;
    pt.model = rec->model;
    rowCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.model, rowCount);
    yPtr = &pt.y;
    zPtr = &pt.z;
    oamPtr = &pt.model;
    remaining = 3;
    for (;;) {
        srcX = *data++;
        pt.x = srcX;
        srcY = *data++;
        pt.y = srcY;
        srcZ = *data++;
        pt.z = srcZ;
        scaledX = (srcX * 3) << 3;
        pt.x = scaledX;
        scaledY = (srcY * 3) << 3;
        pt.y = scaledY;
        scaledZ = (srcZ * 3) << 3;
        pt.z = scaledZ;
        rotY = scaledZ;
        cosEntry = &gCosineTable[angle & 0xFF];
        rotY = rotY * (*cosEntry / 0x40);
        sinEntry = &gSineTable[angle & 0xFF];
        rotZ = (rotY - (*sinEntry / 0x40) * scaledX) / 0x100;
        pt.z = rotZ;
        rotX = (scaledX * (*cosEntry / 0x40) + (*sinEntry / 0x40) * scaledZ) / 0x100;
        pt.x = rotX;
        tmp = scaledY;
        tmp = tmp * (gCosineTable[12] / 0x40);
        rotY = (tmp - (gSineTable[12] / 0x40) * rotZ) / 0x100;
        pt.y = rotY;
        pt.z = ((rotZ * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * scaledY)) / 0x100;
        pt.y = rotY + height;
        tmp = obj->posX;
        screenDX = rotX;
        if (screenDX < 0)
        {
            screenDX += 0xFF;
        }
        screenDX >>= 8;
        pt.x = tmp + screenDX;
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, yPtr, zPtr, 0);
        oam_place_points(oamPtr, rowCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!cursorSaved)
        {
            pt.model = gModelCtx->model;
            cursorSaved = 1;
        }
        remaining--;
        if (remaining < 0)
        {
            break;
        }
    }
    if (cursorSaved)
    {
        gModelCtx->model = pt.model;
    }
    height -= 0x400;
    angle += 0xB;
    data = obj->data;
    *data++ = height;
    *data = angle;
}
/*
 * Draws the 4 sprites of a ring that spins in place at a fixed height: obj->data holds the ring's
 * height and spin angle (256 to a turn). Each point is scaled by 24, turned in the screen plane by
 * the angle, tipped by a fixed 12/256 turn, raised by the height, offset by the object's position
 * and placed on screen through the camera. Each frame the angle advances by 11.
 */
void spin_scroll_9c94(struct Point1Obj *obj)
{
    struct Point1Local pt;
    s16 *cosEntry;
    s16 *sinEntry;
    struct ObjRecord *rec;
    u32 *words;
    s32 height;
    s32 angle;
    u32 pieceCount;
    u32 cursorSaved;
    s32 remaining;
    s32 *pz;
    u32 *cursor;
    s32 *py;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 tmp;
    s32 dx;

    words = obj->data;
    height = *words++;
    angle = *words++;
    rec = obj->rec;
    pt.model = rec->model;
    pieceCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.model, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.model;
    remaining = 3;
    for (;;) {
        srcX = *words++;
        pt.x = srcX;
        srcY = *words++;
        pt.y = srcY;
        srcZ = *words++;
        pt.z = srcZ;
        scaledX = (srcX * 3) << 3;
        pt.x = scaledX;
        scaledY = (srcY * 3) << 3;
        pt.y = scaledY;
        scaledZ = (srcZ * 3) << 3;
        pt.z = scaledZ;
        ry = scaledZ;
        cosEntry = &gCosineTable[angle & 0xFF];
        ry = ry * (*cosEntry / 0x40);
        sinEntry = &gSineTable[angle & 0xFF];
        rz = (ry - (*sinEntry / 0x40) * scaledX) / 0x100;
        pt.z = rz;
        rx = (scaledX * (*cosEntry / 0x40) + (*sinEntry / 0x40) * scaledZ) / 0x100;
        pt.x = rx;
        tmp = scaledY;
        tmp = tmp * (gCosineTable[12] / 0x40);
        ry = (tmp - (gSineTable[12] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = ((rz * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * scaledY)) / 0x100;
        pt.y = ry + height;
        tmp = obj->posX;
        dx = rx;
        if (dx < 0) {
            dx += 0xFF;
        }
        dx >>= 8;
        pt.x = tmp + dx;
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(cursor, pieceCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!cursorSaved) {
            pt.model = gModelCtx->model;
            cursorSaved = 1;
        }
        remaining--;
        if (remaining < 0) {
            break;
        }
    }
    if (cursorSaved) {
        gModelCtx->model = pt.model;
    }
    angle += 0xB;
    words = obj->data;
    *words++ = height;
    *words = angle;
}
/*
 * Draws 4 sprites on a ring that spins and drifts: obj->data holds an x and a y offset that move the
 * ring away from the object, the spin angle (256 to a turn), then 4 x/y/z points. Each point is
 * scaled by 24, turned in the screen plane by the angle, tipped by a fixed 12/256 turn, shifted by
 * the offset, offset by the object's position and placed on screen through the camera. Each frame
 * the offsets grow by 0x300 and the angle advances by 11.
 */
void spin_offset_9ea4(struct Point1Obj *obj)
{
    struct Point1Local pt;
    s16 *cosEntry;
    s16 *sinEntry;
    struct ObjRecord *rec;
    u32 *words;
    s32 offX;
    s32 offY;
    s32 angle;
    u32 pieceCount;
    u32 cursorSaved;
    s32 left;
    s32 *py;
    s32 *pz;
    u32 *cursor;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 tmp;
    s32 dx;

    words = obj->data;
    offX = *words++;
    offY = *words++;
    angle = *words++;
    rec = obj->rec;
    pt.model = rec->model;
    pieceCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.model, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.model;
    left = 3;
    for (;;) {
        srcX = *words++;
        pt.x = srcX;
        srcY = *words++;
        pt.y = srcY;
        srcZ = *words++;
        pt.z = srcZ;
        sx = (srcX * 3) << 3;
        pt.x = sx;
        sy = (srcY * 3) << 3;
        pt.y = sy;
        sz = (srcZ * 3) << 3;
        pt.z = sz;
        ry = sz;
        cosEntry = &gCosineTable[angle & 0xFF];
        ry = ry * (*cosEntry / 0x40);
        sinEntry = &gSineTable[angle & 0xFF];
        rz = (ry - (*sinEntry / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosEntry / 0x40) + (*sinEntry / 0x40) * sz) / 0x100;
        pt.x = rx;
        tmp = sy;
        tmp = tmp * (gCosineTable[12] / 0x40);
        ry = (tmp - (gSineTable[12] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = ((rz * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * sy)) / 0x100;
        pt.x = rx + offX;
        pt.y = ry + offY;
        tmp = obj->posX;
        dx = pt.x;
        if (dx < 0) {
            dx += 0xFF;
        }
        dx >>= 8;
        pt.x = tmp + dx;
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(cursor, pieceCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!cursorSaved) {
            pt.model = gModelCtx->model;
            cursorSaved = 1;
        }
        left--;
        if (left < 0) {
            break;
        }
    }
    if (cursorSaved) {
        gModelCtx->model = pt.model;
    }
    angle += 0xB;
    offX += 0x300;
    offY += 0x300;
    words = obj->data;
    *words++ = offX;
    *words++ = offY;
    *words = angle;
}
/*
 * Draws 4 sprites on a ring that spins and drifts: obj->data holds an x and a y offset that move the
 * ring away from the object, the spin angle (256 to a turn), then 4 x/y/z points. Each point is
 * scaled by 24, turned in the screen plane by the angle, tipped by a fixed 12/256 turn, shifted by
 * the offset, offset by the object's position and placed on screen through the camera. Each frame
 * the offsets drop by 0x300 and the angle advances by 11.
 */
void spin_offset_a0cc(struct Point1Obj *obj)
{
    struct Point1Local pt;
    s16 *cosEntry;
    s16 *sinEntry;
    struct ObjRecord *rec;
    u32 *words;
    s32 offX;
    s32 offY;
    s32 angle;
    u32 pieceCount;
    u32 cursorSaved;
    s32 left;
    s32 *py;
    s32 *pz;
    u32 *cursor;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 tmp;
    s32 dx;

    words = obj->data;
    offX = *words++;
    offY = *words++;
    angle = *words++;
    rec = obj->rec;
    pt.model = rec->model;
    pieceCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.model, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.model;
    left = 3;
    for (;;) {
        srcX = *words++;
        pt.x = srcX;
        srcY = *words++;
        pt.y = srcY;
        srcZ = *words++;
        pt.z = srcZ;
        sx = (srcX * 3) << 3;
        pt.x = sx;
        sy = (srcY * 3) << 3;
        pt.y = sy;
        sz = (srcZ * 3) << 3;
        pt.z = sz;
        ry = sz;
        cosEntry = &gCosineTable[angle & 0xFF];
        ry = ry * (*cosEntry / 0x40);
        sinEntry = &gSineTable[angle & 0xFF];
        rz = (ry - (*sinEntry / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosEntry / 0x40) + (*sinEntry / 0x40) * sz) / 0x100;
        pt.x = rx;
        tmp = sy;
        tmp = tmp * (gCosineTable[12] / 0x40);
        ry = (tmp - (gSineTable[12] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = ((rz * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * sy)) / 0x100;
        pt.x = rx + offX;
        pt.y = ry + offY;
        tmp = obj->posX;
        dx = pt.x;
        if (dx < 0) {
            dx += 0xFF;
        }
        dx >>= 8;
        pt.x = tmp + dx;
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(cursor, pieceCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!cursorSaved) {
            pt.model = gModelCtx->model;
            cursorSaved = 1;
        }
        left--;
        if (left < 0) {
            break;
        }
    }
    if (cursorSaved) {
        gModelCtx->model = pt.model;
    }
    angle += 0xB;
    offX -= 0x300;
    offY -= 0x300;
    words = obj->data;
    *words++ = offX;
    *words++ = offY;
    *words = angle;
}

/*
 * Draws the object's eight points turned 90 degrees about one axis and then tilted by about 115 degrees
 * (table angles 64 and 82), scaled by the zoom and shifted in x by `off`, and mirrored in x when flags
 * bit 7 is set. Then the zoom grows by zoom_step, which shrinks to 2/3 each frame, and off falls by 0x80.
 */
void zoom_turn_a2f8(struct Point1Obj *obj)
{
    struct Point1Local pt;
    u32 *words;
    s32 zoom;
    s32 zoomStep;
    s32 xOff;
    struct ObjRecord *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 pointsLeft;
    s32 *pY;
    s32 *pZ;
    u32 *pModel;
    s32 inX;
    s32 inY;
    s32 inZ;
    s32 scaledY;
    s32 scaledZ;
    s32 turnY;
    s32 turnZ;
    s32 tiltZ;
    s32 tiltX;
    s32 acc;
    s32 pix;

    words = obj->data;
    zoom = *words++;
    zoomStep = *words++;
    xOff = *words++;
    rec = obj->rec;
    pt.model = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.model, blockFlags);
    pY = &pt.y;
    pZ = &pt.z;
    pModel = &pt.model;
    pointsLeft = 7;
    for (;;) {
        inX = *words++;
        pt.x = inX;
        inY = *words++;
        pt.y = inY;
        inZ = *words++;
        pt.z = inZ;
        pt.x = (inX * zoom) / 0x100;
        scaledY = (inY * zoom) / 0x100;
        pt.y = scaledY;
        scaledZ = (inZ * zoom) / 0x100;
        pt.z = scaledZ;
        acc = scaledY;
        acc = acc * (gCosineTable[64] / 0x40);
        turnY = (acc - (gSineTable[64] / 0x40) * scaledZ) / 0x100;
        pt.y = turnY;
        turnZ = (scaledZ * (gCosineTable[64] / 0x40) + (gSineTable[64] / 0x40) * scaledY) / 0x100;
        pt.z = turnZ;
        acc = turnZ;
        tiltZ = (acc * (gCosineTable[82] / 0x40) - (gSineTable[82] / 0x40) * pt.x) / 0x100;
        pt.z = tiltZ;
        acc = pt.x;
        tiltX = (acc * (gCosineTable[82] / 0x40) + (gSineTable[82] / 0x40) * turnZ) / 0x100 + xOff;
        pt.x = tiltX;
        if (obj->flags & 0x80) {
            acc = obj->posX;
            pix = tiltX;
            if (pix < 0) {
                pix += 0xFF;
            }
            pix >>= 8;
            pt.x = acc - pix;
        } else {
            acc = obj->posX;
            pix = tiltX;
            if (pix < 0) {
                pix += 0xFF;
            }
            pix >>= 8;
            pt.x = acc + pix;
        }
        acc = obj->posY;
        pix = pt.y;
        if (pix < 0) {
            pix += 0xFF;
        }
        pix >>= 8;
        pt.y = acc + pix;
        acc = obj->posZ;
        pix = pt.z;
        if (pix < 0) {
            pix += 0xFF;
        }
        pix >>= 8;
        pt.z = acc + pix;
        offset_words_camera(&pt.x, pY, pZ, 0);
        oam_place_points(pModel, blockFlags, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
        pointsLeft--;
        if (pointsLeft < 0) {
            break;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    zoom += zoomStep;
    zoomStep = (zoomStep * 2) / 3;
    xOff -= 0x80;
    rec->unk4 = 0x160;
    rec->unk6 = 0x160;
    words = obj->data;
    *words++ = zoom;
    *words++ = zoomStep;
    *words = xOff;
}

/* Zoom-turn object update. Each of the 8 points is scaled by the current zoom, tilted by the
 * two fixed table angles (64 and 82), moved by the object's position and placed as an OAM point.
 * Then the zoom grows by its velocity, the velocity decays and the x offset steps. */
void zoom_turn_a534(struct Point1Obj *obj)
{
    struct Point1Local l;
    u32 *words;
    s32 zoom;
    s32 vel;
    s32 xOff;
    struct ObjRecord *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 pointsLeft;
    s32 *p1;
    s32 *p2;
    u32 *pslot;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    s32 scaledY;
    s32 scaledZ;
    s32 pitchY;
    s32 pitchZ;
    s32 yawZ;
    s32 yawX;
    s32 pos;
    s32 t;

    words = obj->data;
    zoom = *words++;
    vel = *words++;
    xOff = *words++;
    rec = obj->rec;
    l.model = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(l.model, blockFlags);
    p1 = &l.y;
    p2 = &l.z;
    pslot = &l.model;
    pointsLeft = 7;
    for (;;) {
        srcX = *words++;
        l.x = srcX;
        srcY = *words++;
        l.y = srcY;
        srcZ = *words++;
        l.z = srcZ;
        l.x = (srcX * zoom) / 0x100;
        scaledY = (srcY * zoom) / 0x100;
        l.y = scaledY;
        scaledZ = (srcZ * zoom) / 0x100;
        l.z = scaledZ;
        pos = scaledY;
        pos = pos * (gCosineTable[64] / 0x40);
        pitchY = (pos - (gSineTable[64] / 0x40) * scaledZ) / 0x100;
        l.y = pitchY;
        pitchZ = (scaledZ * (gCosineTable[64] / 0x40) + (gSineTable[64] / 0x40) * scaledY) / 0x100;
        l.z = pitchZ;
        pos = pitchZ;
        yawZ = (pos * (gCosineTable[82] / 0x40) - (gSineTable[82] / 0x40) * l.x) / 0x100;
        l.z = yawZ;
        pos = l.x;
        yawX = (pos * (gCosineTable[82] / 0x40) + (gSineTable[82] / 0x40) * pitchZ) / 0x100 + xOff;
        l.x = yawX;
        if (obj->flags & 0x80) {
            pos = obj->posX;
            t = yawX;
            if (t < 0) {
                t += 0xFF;
            }
            t >>= 8;
            l.x = pos - t;
        } else {
            pos = obj->posX;
            t = yawX;
            if (t < 0) {
                t += 0xFF;
            }
            t >>= 8;
            l.x = pos + t;
        }
        pos = obj->posY;
        t = l.y;
        if (t < 0) {
            t += 0xFF;
        }
        t >>= 8;
        l.y = pos + t;
        pos = obj->posZ;
        t = l.z;
        if (t < 0) {
            t += 0xFF;
        }
        t >>= 8;
        l.z = pos + t;
        offset_words_camera(&l.x, p1, p2, 0);
        oam_place_points(pslot, blockFlags, l.x, l.y, l.z << 14, 0, 0);
        if (!modelSaved) {
            l.model = gModelCtx->model;
            modelSaved = 1;
        }
        pointsLeft--;
        if (pointsLeft < 0) {
            break;
        }
    }
    if (modelSaved) {
        gModelCtx->model = l.model;
    }
    zoom += vel;
    vel = (vel * 2) / 3;
    xOff -= 0x80;
    rec->unk4 = 0x140;
    rec->unk6 = 0x140;
    words = obj->data;
    *words++ = zoom;
    *words++ = vel;
    *words = xOff;
}

/* Draws one frame of the zoom-and-slide model: the object's 8 points (its data holds the zoom, the zoom
   speed and the slide offset, each as 3 words) are scaled by zoom/0x100, turned 90 degrees, placed
   at the object's position and slid by `slide` along x, then drawn. The zoom then grows by its speed,
   which decays to 2/3 each frame, and the slide moves 0x80 back for the next frame. */
void obj_model8_zoom_xslide_a770(struct Point1Obj *obj)
{
    struct Point1Local l;
    u32 *words;
    s32 zoom;
    s32 zoomVel;
    s32 slide;
    struct ObjRecord *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 pointsLeft;
    s32 *pY;
    s32 *pZ;
    u32 *pModel;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    s32 sy;
    s32 sz;
    s32 ry;
    s32 rz;
    s32 rz2;
    s32 rx;
    s32 pos;
    s32 t;

    words = obj->data;
    zoom = *words++;
    zoomVel = *words++;
    slide = *words++;
    rec = obj->rec;
    l.model = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(l.model, blockFlags);
    pY = &l.y;
    pZ = &l.z;
    pModel = &l.model;
    pointsLeft = 7;
    for (;;) {
        srcX = *words++;
        l.x = srcX;
        srcY = *words++;
        l.y = srcY;
        srcZ = *words++;
        l.z = srcZ;
        l.x = (srcX * zoom) / 0x100;
        sy = (srcY * zoom) / 0x100;
        l.y = sy;
        sz = (srcZ * zoom) / 0x100;
        l.z = sz;
        pos = sy;
        pos = pos * (gCosineTable[64] / 0x40);
        ry = (pos - (gSineTable[64] / 0x40) * sz) / 0x100;
        l.y = ry;
        rz = (sz * (gCosineTable[64] / 0x40) + (gSineTable[64] / 0x40) * sy) / 0x100;
        l.z = rz;
        pos = rz;
        rz2 = (pos * (gCosineTable[82] / 0x40) - (gSineTable[82] / 0x40) * l.x) / 0x100;
        l.z = rz2;
        pos = l.x;
        rx = (pos * (gCosineTable[82] / 0x40) + (gSineTable[82] / 0x40) * rz) / 0x100 + slide;
        l.x = rx;
        if (obj->flags & 0x80) {
            pos = obj->posX;
            t = rx;
            if (t < 0) {
                t += 0xFF;
            }
            t >>= 8;
            l.x = pos - t;
        } else {
            pos = obj->posX;
            t = rx;
            if (t < 0) {
                t += 0xFF;
            }
            t >>= 8;
            l.x = pos + t;
        }
        pos = obj->posY;
        t = l.y;
        if (t < 0) {
            t += 0xFF;
        }
        t >>= 8;
        l.y = pos + t;
        pos = obj->posZ;
        t = l.z;
        if (t < 0) {
            t += 0xFF;
        }
        t >>= 8;
        l.z = pos + t;
        offset_words_camera(&l.x, pY, pZ, 0);
        oam_place_points(pModel, blockFlags, l.x, l.y, l.z << 14, 0, 0);
        if (!modelSaved) {
            l.model = gModelCtx->model;
            modelSaved = 1;
        }
        pointsLeft--;
        if (pointsLeft < 0) {
            break;
        }
    }
    if (modelSaved) {
        gModelCtx->model = l.model;
    }
    zoom += zoomVel;
    zoomVel = (zoomVel * 2) / 3;
    slide -= 0x80;
    words = obj->data;
    *words++ = zoom;
    *words++ = zoomVel;
    *words = slide;
}

/* One-point object that doesn't move: draws its single piece at the 24.8 fixed-point offset in
 * obj->data (3 words) from the object's position, mirrored in x when flags bit 7 is set, and sets
 * the record's size (unk4, unk6) to 0x160. */
void obj_point_static_oam_160_a99c(struct Point1Obj *obj)
{
    struct Point1Local pt;
    u32 *words;
    struct ObjRecord *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 offX;
    s32 tmp;
    s32 ofs;

    words = obj->data;
    rec = obj->rec;
    pt.model = rec->model;
    rowCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.model, rowCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (i = 0; i < 1; i++) {
        offX = *words++;
        pt.x = offX;
        pt.y = *words++;
        pt.z = *words++;
        /* flags bit 7: mirrored in x */
        if (obj->flags & 0x80) {
            tmp = obj->posX;
            ofs = offX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = tmp - ofs;
        } else {
            tmp = obj->posX;
            ofs = offX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = tmp + ofs;
        }
        tmp = obj->posY;
        ofs = pt.y;
        if (ofs < 0) {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.y = tmp + ofs;
        tmp = obj->posZ;
        ofs = pt.z;
        if (ofs < 0) {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.z = tmp + ofs;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, rowCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    rec->unk4 = 0x160;
    rec->unk6 = 0x160;
}

/* Zoom object update (same shape as zoom_turn_a534): the 8 points are scaled by the zoom, tilted by
 * table angles 64 and 82, moved by the object's position and placed as OAM points. Then the zoom
 * grows by its velocity, the velocity decays to 7/8 and the x offset steps. */
void obj_model8_zoom_vel7_oam_130_aaa0(struct Point1Obj *obj)
{
    struct Point1Local l;
    s32 xOff;
    struct ObjRecord *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 pointsLeft;
    s32 *p1;
    s32 *p2;
    u32 *pslot;
    u32 *words;
    s32 zoom;
    s32 vel;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    s32 scaledY;
    s32 scaledZ;
    s32 pitchY;
    s32 pitchZ;
    s32 yawX;
    s32 pos;
    s32 t;

    words = obj->data;
    zoom = *words++;
    vel = *words++;
    xOff = *words++;
    rec = obj->rec;
    l.model = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(l.model, blockFlags);
    p1 = &l.y;
    p2 = &l.z;
    pslot = &l.model;
    pointsLeft = 7;
    for (;;) {
        srcX = *words++;
        l.x = srcX;
        srcY = *words++;
        l.y = srcY;
        srcZ = *words++;
        l.z = srcZ;
        l.x = (srcX * zoom) / 0x100;
        scaledY = (srcY * zoom) / 0x100;
        l.y = scaledY;
        scaledZ = (srcZ * zoom) / 0x100;
        l.z = scaledZ;
        pos = scaledY;
        pos = pos * (gCosineTable[64] / 0x40);
        pitchY = (pos - (gSineTable[64] / 0x40) * scaledZ) / 0x100;
        l.y = pitchY;
        pitchZ = (scaledZ * (gCosineTable[64] / 0x40) + (gSineTable[64] / 0x40) * scaledY) / 0x100;
        l.z = pitchZ;
        pos = pitchZ;
        l.z = (pos * (gCosineTable[82] / 0x40) - (gSineTable[82] / 0x40) * l.x) / 0x100;
        pos = l.x;
        yawX = (pos * (gCosineTable[82] / 0x40) + (gSineTable[82] / 0x40) * pitchZ) / 0x100;
        l.x = yawX;
        if (obj->flags & 0x80) {
            pos = obj->posX;
            t = yawX;
            if (t < 0) {
                t += 0xFF;
            }
            t >>= 8;
            l.x = pos - t;
        } else {
            pos = obj->posX;
            t = yawX;
            if (t < 0) {
                t += 0xFF;
            }
            t >>= 8;
            l.x = pos + t;
        }
        pos = obj->posY;
        t = l.y;
        if (t < 0) {
            t += 0xFF;
        }
        t >>= 8;
        l.y = pos + t;
        pos = obj->posZ;
        t = l.z;
        if (t < 0) {
            t += 0xFF;
        }
        t >>= 8;
        l.z = pos + t;
        offset_words_camera(&l.x, p1, p2, 0);
        oam_place_points(pslot, blockFlags, l.x, l.y, l.z << 14, 0, 0);
        if (!modelSaved) {
            l.model = gModelCtx->model;
            modelSaved = 1;
        }
        pointsLeft--;
        if (pointsLeft < 0) {
            break;
        }
    }
    if (modelSaved) {
        gModelCtx->model = l.model;
    }
    zoom += vel;
    vel = (vel * 7) / 8;
    xOff -= 0x80;
    rec->unk4 = 0x130;
    rec->unk6 = 0x130;
    words = obj->data;
    *words++ = zoom;
    *words++ = vel;
    *words = xOff;
}

/* Zoom object update (same shape as obj_model8_zoom_vel7_oam_130_aaa0): the 8 points are scaled by
 * the zoom, tilted by table angles 64 and 82, moved by the object's position and placed as OAM
 * points. Then the zoom grows by its velocity, the velocity decays to 7/8 and the x offset steps. */
void obj_model8_zoom_vel7_oam_130_acd8(struct Point1Obj *obj)
{
    struct Point1Local l;
    s32 xOff;
    struct ObjRecord *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 pointsLeft;
    s32 *p1;
    s32 *p2;
    u32 *pslot;
    u32 *words;
    s32 zoom;
    s32 vel;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    s32 scaledY;
    s32 scaledZ;
    s32 pitchY;
    s32 pitchZ;
    s32 yawX;
    s32 pos;
    s32 t;

    words = obj->data;
    zoom = *words++;
    vel = *words++;
    xOff = *words++;
    rec = obj->rec;
    l.model = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(l.model, blockFlags);
    p1 = &l.y;
    p2 = &l.z;
    pslot = &l.model;
    pointsLeft = 7;
    for (;;) {
        srcX = *words++;
        l.x = srcX;
        srcY = *words++;
        l.y = srcY;
        srcZ = *words++;
        l.z = srcZ;
        l.x = (srcX * zoom) / 0x100;
        scaledY = (srcY * zoom) / 0x100;
        l.y = scaledY;
        scaledZ = (srcZ * zoom) / 0x100;
        l.z = scaledZ;
        pos = scaledY;
        pos = pos * (gCosineTable[64] / 0x40);
        pitchY = (pos - (gSineTable[64] / 0x40) * scaledZ) / 0x100;
        l.y = pitchY;
        pitchZ = (scaledZ * (gCosineTable[64] / 0x40) + (gSineTable[64] / 0x40) * scaledY) / 0x100;
        l.z = pitchZ;
        pos = pitchZ;
        l.z = (pos * (gCosineTable[82] / 0x40) - (gSineTable[82] / 0x40) * l.x) / 0x100;
        pos = l.x;
        yawX = (pos * (gCosineTable[82] / 0x40) + (gSineTable[82] / 0x40) * pitchZ) / 0x100;
        l.x = yawX;
        if (obj->flags & 0x80) {
            pos = obj->posX;
            t = yawX;
            if (t < 0) {
                t += 0xFF;
            }
            t >>= 8;
            l.x = pos - t;
        } else {
            pos = obj->posX;
            t = yawX;
            if (t < 0) {
                t += 0xFF;
            }
            t >>= 8;
            l.x = pos + t;
        }
        pos = obj->posY;
        t = l.y;
        if (t < 0) {
            t += 0xFF;
        }
        t >>= 8;
        l.y = pos + t;
        pos = obj->posZ;
        t = l.z;
        if (t < 0) {
            t += 0xFF;
        }
        t >>= 8;
        l.z = pos + t;
        offset_words_camera(&l.x, p1, p2, 0);
        oam_place_points(pslot, blockFlags, l.x, l.y, l.z << 14, 0, 0);
        if (!modelSaved) {
            l.model = gModelCtx->model;
            modelSaved = 1;
        }
        pointsLeft--;
        if (pointsLeft < 0) {
            break;
        }
    }
    if (modelSaved) {
        gModelCtx->model = l.model;
    }
    zoom += vel;
    vel = (vel * 7) / 8;
    xOff -= 0x80;
    rec->unk4 = 0x130;
    rec->unk6 = 0x130;
    words = obj->data;
    *words++ = zoom;
    *words++ = vel;
    *words = xOff;
}

/*
 * Effect update: draws 5 pieces whose offsets are scaled by the zoom (8.8), tilted by a fixed
 * 12/256 turn around the x axis (y/z plane) and shifted by a common offset. The zoom grows by 4.0
 * every frame while the offset falls with gravity 0x60; state is 4 words in obj->data (zoom,
 * offset x, offset y, offset y speed), then 3 words per piece.
 */
void obj_model5_zoom_drop_af10(struct Point1Obj *obj)
{
    struct Point1Local pt;
    u32 *state;
    s32 zoom;
    s32 offsetX;
    s32 offsetY;
    s32 offsetYVel;
    struct ObjRecord *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 piecesLeft;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 offX;
    s32 offY;
    s32 offZ;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 tiltY;
    s32 tiltZ;
    s32 shiftedX;
    s32 tmp;
    s32 ofs;

    state = obj->data;
    zoom = *state++;
    offsetX = *state++;
    offsetY = *state++;
    offsetYVel = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    rowCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.model, rowCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    piecesLeft = 4;
    for (;;) {
        offX = *state++;
        pt.x = offX;
        offY = *state++;
        pt.y = offY;
        offZ = *state++;
        pt.z = offZ;

        /* scale the offset by zoom / 256 */
        scaledX = offX * zoom / 0x100;
        pt.x = scaledX;
        scaledY = offY * zoom / 0x100;
        pt.y = scaledY;
        scaledZ = offZ * zoom / 0x100;
        pt.z = scaledZ;

        /* tilt: rotate in the Y/Z plane */
        tmp = scaledY;
        tmp = tmp * (gCosineTable[12] / 0x40);
        tiltY = (tmp - (gSineTable[12] / 0x40) * scaledZ) / 0x100;
        pt.y = tiltY;
        tiltZ = (scaledZ * (gCosineTable[12] / 0x40) + (gSineTable[12] / 0x40) * scaledY) / 0x100;
        pt.z = tiltZ;

        shiftedX = offsetX + scaledX;
        pt.x = shiftedX;
        pt.y = tiltY + offsetY;

        /* flags bit 7: mirrored in x */
        if (obj->flags & 0x80) {
            tmp = obj->posX;
            ofs = shiftedX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = tmp - ofs;
        } else {
            tmp = obj->posX;
            ofs = shiftedX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = tmp + ofs;
        }
        tmp = obj->posY;
        ofs = pt.y;
        if (ofs < 0) {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.y = tmp + ofs;
        tmp = obj->posZ;
        ofs = pt.z;
        if (ofs < 0) {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.z = tmp + ofs;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, rowCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
        piecesLeft--;
        if (piecesLeft < 0) {
            break;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    zoom += 0x400;
    offsetY += offsetYVel;
    offsetYVel += 0x60;
    state = obj->data;
    *state++ = zoom;
    *state++ = offsetX;
    *state++ = offsetY;
    *state = offsetYVel;
}

// Five-point object that grows and falls: each point is zoomed (8.8 fixed point), tilted by the
// fixed table angle 12, shifted by the x offset and the fall height and drawn at the object
// (mirrored when flags bit 7 is set). Every frame the zoom grows by 4.0, gravity speeds up the
// fall, and the record's size (0xA0 - shrink) shrinks ever faster.
void obj_model5_zoom_fall_oam_b0e0(struct Point1Obj *obj)
{
    struct Point1Local pt;
    u32 *words;
    s32 zoom;
    s32 shrink;
    s32 shrinkSpeed;
    s32 offsetX;
    s32 fallY;
    s32 fallSpeed;
    struct ObjRecord *rec;
    u32 oamFlags;
    u32 modelSaved;
    s32 pointsLeft;
    s32 *pY;
    s32 *pZ;
    u32 *pModel;
    s32 px;
    s32 py;
    s32 pz;
    s32 zx;
    s32 zy;
    s32 zz;
    s32 tiltY;
    s32 tiltZ;
    s32 shiftedX;
    s32 t;
    s32 pos;

    // State: six words in obj->data, followed by the points.
    words = obj->data;
    zoom = *words++;
    shrink = *words++;
    shrinkSpeed = *words++;
    offsetX = *words++;
    fallY = *words++;
    fallSpeed = *words++;
    rec = obj->rec;
    pt.model = rec->model;
    oamFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.model, oamFlags);
    pY = &pt.y;
    pZ = &pt.z;
    pModel = &pt.model;
    pointsLeft = 4;
    for (;;) {
        // The point's offset from the object.
        px = *words++;
        pt.x = px;
        py = *words++;
        pt.y = py;
        pz = *words++;
        pt.z = pz;
        // Zoom it.
        zx = px * zoom / 0x100;
        pt.x = zx;
        zy = py * zoom / 0x100;
        pt.y = zy;
        zz = pz * zoom / 0x100;
        pt.z = zz;
        // Tilt it.
        t = zy;
        t = t * (gCosineTable[12] / 0x40);
        tiltY = (t - (gSineTable[12] / 0x40) * zz) / 0x100;
        pt.y = tiltY;
        tiltZ = (zz * (gCosineTable[12] / 0x40) + (gSineTable[12] / 0x40) * zy) / 0x100;
        pt.z = tiltZ;
        // Shift it and let it fall.
        shiftedX = offsetX + zx;
        pt.x = shiftedX;
        pt.y = tiltY + fallY;
        if (obj->flags & 0x80) {
            t = obj->posX;
            pos = shiftedX;
            if (pos < 0) {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t - pos;
        } else {
            t = obj->posX;
            pos = shiftedX;
            if (pos < 0) {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t + pos;
        }
        t = obj->posY;
        pos = pt.y;
        if (pos < 0) {
            pos += 0xFF;
        }
        pos >>= 8;
        pt.y = t + pos;
        t = obj->posZ;
        pos = pt.z;
        if (pos < 0) {
            pos += 0xFF;
        }
        pos >>= 8;
        pt.z = t + pos;
        offset_words_camera(&pt.x, pY, pZ, 0);
        oam_place_points(pModel, oamFlags, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
        pointsLeft--;
        if (pointsLeft < 0) {
            break;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    zoom += 0x400;
    fallY += fallSpeed;
    fallSpeed += 0x60; // gravity
    shrink += shrinkSpeed;
    shrinkSpeed += 1;
    rec->unk4 = 0xA0 - shrink;
    rec->unk6 = 0xA0 - shrink;
    words = obj->data;
    *words++ = zoom;
    *words++ = shrink;
    *words++ = shrinkSpeed;
    *words++ = offsetX;
    *words++ = fallY;
    *words = fallSpeed;
}
