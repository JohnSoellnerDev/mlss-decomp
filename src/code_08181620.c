#include "global.h"
#include "structs.h"
#include "struct/model_ctx.h"
#include "effect/point_model_jump_spring.h"
#include "effect/point_model_quarter_turn.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"

struct PtLocal
{
    s32 x;
    s32 y;
    s32 z;
    u32 model;
};

extern struct ModelCtx *gModelCtx;


extern s16 gSineTable[];
extern s16 gCosineTable[];

/* Draws a ten-point sprite object that zooms and tilts. data[0] is its zoom (8.8 fixed point) and
 * data[1] the zoom's speed. Each point is scaled, rotated with the table entries at index 12 (the
 * tilt), lowered by 0x800, offset by the object's position and placed through the camera. Then the
 * zoom grows by its speed and the speed decays by an eighth. */
void obj_zoom_tilt10_1620(struct PtObj *self)
{
    register struct PtObj *obj asm("r6") = self;
    struct PtLocal l;
    struct PtRecord *rec;
    s32 zoom;
    s32 speed;
    u32 *cursor;
    u32 blockFlags;
    u32 modelSaved;
    s32 i;
    s32 *yPtr;
    s32 *zPtr;
    u32 *oamSlot;
    s32 ptX;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 rotY;
    s32 tmp;
    s32 offX;

    cursor = obj->data;
    zoom = *cursor++;
    speed = *cursor++;
    rec = obj->rec;
    l.model = rec->model;
    blockFlags = block_flag_byte((struct PartObj *)rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)l.model, blockFlags);
    yPtr = &l.y;
    zPtr = &l.z;
    oamSlot = &l.model;
    for (i = 0; i < 10; i++) {
        ptX = *cursor++;
        l.x = ptX;
        l.y = *cursor++;
        l.z = *cursor++;
        scaledX = (ptX * zoom) / 0x100;
        l.x = scaledX;
        scaledY = (l.y * zoom) / 0x100;
        l.y = scaledY;
        scaledZ = (l.z * zoom) / 0x100;
        l.z = scaledZ;
        tmp = scaledY;
        tmp = tmp * (gCosineTable[12] / 0x40);
        rotY = (tmp - (gSineTable[12] / 0x40) * scaledZ) / 0x100;
        l.y = rotY;
        l.z = ((scaledZ * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * scaledY)) / 0x100;
        l.y = rotY - 0x800;

        if (obj->flags & 0x80) {
            tmp = obj->posX;
            offX = scaledX;
            if (offX < 0) {
                offX += 0xFF;
            }
            offX >>= 8;
            l.x = tmp - offX;
        } else {
            tmp = obj->posX;
            offX = scaledX;
            if (offX < 0) {
                offX += 0xFF;
            }
            offX >>= 8;
            l.x = tmp + offX;
        }
        l.y = obj->posY + l.y / 0x100;
        l.z = obj->posZ + l.z / 0x100;
        offset_words_camera((u32)(&l.x), (u32)yPtr, (u32)zPtr, 0);
        oam_place_points(oamSlot, blockFlags, l.x, l.y, l.z << 14, 0, 0);
        if (!modelSaved) {
            l.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = l.model;
    }
    zoom += speed;
    speed = (speed * 7) / 8;
    cursor = obj->data;
    *cursor++ = zoom;
    *cursor = speed;
}

/*
 * Draws 8 sprites in a ring that spins and shrinks away. obj->data holds a scale, its shrink speed
 * and a spin angle (256 to a turn), then 8 x/y/z points. Each point is scaled by scale/256, tipped
 * a quarter turn so the ring lies flat, spun in the screen plane by the angle, lifted 16 pixels,
 * mirrored when the object is flipped, offset by the object's position and placed on screen
 * through the camera. Each frame the scale drops by the speed, which grows by 0x20, and the angle
 * advances by 3.
 */
void obj_zoom_quarter_spin8_1804(struct PtObj *obj)
{
    struct PtLocal pt;
    struct PtRecord *rec;
    s32 scale;
    s32 shrinkSpeed;
    s32 angle;
    u32 *data;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    u32 *cursor;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 ty;
    s32 rx;
    s32 ry;
    s32 tmp;
    s32 offs;

    data = obj->data;
    scale = *data++;
    shrinkSpeed = *data++;
    angle = *data++;
    rec = obj->rec;
    pt.model = rec->model;
    pieceCount = block_flag_byte((struct PartObj *)rec);
    cursorSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.model;
    for (i = 0; i < 8; i++) {
        srcX = *data++;
        pt.x = srcX;
        pt.y = *data++;
        pt.z = *data++;

        /* scale */
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;

        /* tip a quarter turn about the x axis */
        tmp = sy;
        tmp = tmp * (gCosineTable[64] / 0x40);
        ty = (tmp - (gSineTable[64] / 0x40) * sz) / 0x100;
        pt.y = ty;
        pt.z = ((sz * (gCosineTable[64] / 0x40)) + ((gSineTable[64] / 0x40) * sy)) / 0x100;

        /* spin in the screen plane */
        rx = sx;
        rx = rx * (gCosineTable[angle & 0xFF] / 0x40);
        rx = (rx - (gSineTable[angle & 0xFF] / 0x40) * ty) / 0x100;
        pt.x = rx;
        ry = ((ty * (gCosineTable[angle & 0xFF] / 0x40)) + ((gSineTable[angle & 0xFF] / 0x40) * sx)) / 0x100;
        pt.y = ry - 0x1000;

        if (obj->flags & 0x80) {
            tmp = obj->posX;
            offs = rx;
            if (offs < 0) {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = tmp - offs;
        } else {
            tmp = obj->posX;
            offs = rx;
            if (offs < 0) {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = tmp + offs;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera((u32)(&pt.x), (u32)py, (u32)pz, 0);
        oam_place_points(cursor, pieceCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!cursorSaved) {
            pt.model = gModelCtx->model;
            cursorSaved = 1;
        }
    }
    if (cursorSaved) {
        gModelCtx->model = pt.model;
    }
    scale -= shrinkSpeed;
    shrinkSpeed += 0x20;
    angle += 3;
    data = obj->data;
    *data++ = scale;
    *data++ = shrinkSpeed;
    *data = angle;
}

// Eight-point object that shrinks ever faster while it turns: each point is zoomed (8.8 fixed point),
// turned around the vertical axis by `yaw` (a table angle), tilted by the fixed angle 12, shifted
// along y by the yaw itself and drawn at the object (mirrored when flags bit 7 is set). Every frame
// the zoom drops by a speed that grows by 0x20, and the yaw turns by 3.
void obj_zoom_tilt_rise8_1a5c(struct PtObj *obj)
{
    struct PtLocal pt;
    s16 *cosYaw;
    s16 *sinYaw;
    s16 *cosTilt;
    s16 *sinTilt;
    struct PtRecord *rec;
    s32 zoom;
    s32 shrinkVel;
    s32 yaw;
    u32 *words;
    u32 oamFlags;
    u32 modelSaved;
    s32 i;
    s32 *pY;
    s32 *pZ;
    u32 *pModel;
    s32 px;
    s32 zx;
    s32 zy;
    s32 zz;
    s32 yawZ;
    s32 yawX;
    s32 tiltY;
    s32 tiltZ;
    s32 t;
    s32 pos;

    words = obj->data;
    zoom = *words++;
    shrinkVel = *words++;
    yaw = *words++;
    rec = obj->rec;
    pt.model = rec->model;
    oamFlags = block_flag_byte((struct PartObj *)rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, oamFlags);
    pY = &pt.y;
    pZ = &pt.z;
    pModel = &pt.model;
    for (i = 0; i < 8; i++) {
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
        cosYaw = &gCosineTable[yaw & 0xFF];
        tiltY = tiltY * (*cosYaw / 0x40);
        sinYaw = &gSineTable[yaw & 0xFF];
        yawZ = (tiltY - (*sinYaw / 0x40) * zx) / 0x100;
        pt.z = yawZ;
        yawX = ((zx * (*cosYaw / 0x40)) + ((*sinYaw / 0x40) * zz)) / 0x100;
        pt.x = yawX;
        // ...and tilt it.
        t = zy;
        cosTilt = &gCosineTable[12];
        t = t * (*cosTilt / 0x40);
        sinTilt = &gSineTable[12];
        tiltY = (t - (*sinTilt / 0x40) * yawZ) / 0x100;
        pt.y = tiltY;
        tiltZ = ((yawZ * (*cosTilt / 0x40)) + ((*sinTilt / 0x40) * zy)) / 0x100;
        pt.z = tiltZ;
        pt.y = tiltY + yaw;

        if (obj->flags & 0x80) {
            t = obj->posX;
            pos = yawX;
            if (pos < 0) {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t - pos;
        } else {
            t = obj->posX;
            pos = yawX;
            if (pos < 0) {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera((u32)(&pt.x), (u32)pY, (u32)pZ, 0);
        oam_place_points(pModel, oamFlags, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    zoom -= shrinkVel;
    shrinkVel += 0x20;
    yaw += 3;
    words = obj->data;
    *words++ = zoom;
    *words++ = shrinkVel;
    *words = yaw;
}

// Eight-point object that spreads out while it turns and falls: each point is zoomed (8.8 fixed
// point), turned around the vertical axis by `yaw` (a table angle), tilted by the fixed angle 12,
// lowered by the fall and drawn at the object (mirrored when flags bit 7 is set). Every frame the
// zoom grows by a speed that slows down by 0x14, the yaw turns by 1 and gravity (0x60) speeds up the fall.
void obj_jump_zoom_turn_points_1cb8(struct PtObj *obj)
{
    struct PtLocal pt;
    s16 *cosYaw;
    s16 *sinYaw;
    s16 *cosTilt;
    s16 *sinTilt;
    struct PtRecord *rec;
    s32 zoom;
    s32 zoomVel;
    s32 yaw;
    s32 fallY;
    s32 fallVel;
    u32 *words;
    u32 oamFlags;
    u32 modelSaved;
    s32 i;
    s32 *pY;
    s32 *pZ;
    u32 *pModel;
    s32 px;
    s32 zx;
    s32 zy;
    s32 zz;
    s32 yawZ;
    s32 yawX;
    s32 tiltY;
    s32 tiltZ;
    s32 t;
    s32 pos;

    words = obj->data;
    zoom = *words++;
    zoomVel = *words++;
    yaw = *words++;
    fallY = *words++;
    fallVel = *words++;
    rec = obj->rec;
    pt.model = rec->model;
    oamFlags = block_flag_byte((struct PartObj *)rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, oamFlags);
    pY = &pt.y;
    pZ = &pt.z;
    pModel = &pt.model;
    for (i = 0; i < 8; i++) {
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
        cosYaw = &gCosineTable[yaw & 0xFF];
        tiltY = tiltY * (*cosYaw / 0x40);
        sinYaw = &gSineTable[yaw & 0xFF];
        yawZ = (tiltY - (*sinYaw / 0x40) * zx) / 0x100;
        pt.z = yawZ;
        yawX = ((zx * (*cosYaw / 0x40)) + ((*sinYaw / 0x40) * zz)) / 0x100;
        pt.x = yawX;
        // ...and tilt it.
        t = zy;
        cosTilt = &gCosineTable[12];
        t = t * (*cosTilt / 0x40);
        sinTilt = &gSineTable[12];
        tiltY = (t - (*sinTilt / 0x40) * yawZ) / 0x100;
        pt.y = tiltY;
        tiltZ = ((yawZ * (*cosTilt / 0x40)) + ((*sinTilt / 0x40) * zy)) / 0x100;
        pt.z = tiltZ;
        pt.y = tiltY + fallY;

        if (obj->flags & 0x80) {
            t = obj->posX;
            pos = yawX;
            if (pos < 0) {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t - pos;
        } else {
            t = obj->posX;
            pos = yawX;
            if (pos < 0) {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera((u32)(&pt.x), (u32)pY, (u32)pZ, 0);
        oam_place_points(pModel, oamFlags, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    zoom += zoomVel;
    zoomVel -= 0x14;
    yaw += 1;
    fallY += fallVel;
    fallVel += 0x60; // gravity
    words = obj->data;
    *words++ = zoom;
    *words++ = zoomVel;
    *words++ = yaw;
    *words++ = fallY;
    *words = fallVel;
}

/*
 * Draws 2 sprites on a ring that rises and turns: obj->data holds the height and the spin angle
 * (256 to a turn), then 2 x/y/z points. Each point is scaled by 24, turned in the screen plane by
 * the angle, tipped by a fixed 12/256 turn, lifted by the height, mirrored when the object is
 * flipped, offset by the object's position and placed on screen through the camera. Each frame the
 * height drops by 0x100 and the angle advances by 12.
 */
void obj_rise_turn_points_1f4c(struct PtObj *obj)
{
    struct PtLocal pt;
    s16 *cosEntry;
    s16 *sinEntry;
    struct PtRecord *rec;
    s32 *words;
    s32 height;
    s32 angle;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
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

    words = (s32 *)obj->data;
    height = *words++;
    angle = *words++;
    rec = obj->rec;
    pt.model = rec->model;
    pieceCount = block_flag_byte((struct PartObj *)rec);
    cursorSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.model;
    for (i = 0; i < 2; i++) {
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
        pt.y = ry + height;
        if (obj->flags & 0x80) {
            tmp = obj->posX;
            dx = rx;
            if (dx < 0) {
                dx += 0xFF;
            }
            dx >>= 8;
            pt.x = tmp - dx;
        } else {
            tmp = obj->posX;
            dx = rx;
            if (dx < 0) {
                dx += 0xFF;
            }
            dx >>= 8;
            pt.x = tmp + dx;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera((u32)(&pt.x), (u32)py, (u32)pz, 0);
        oam_place_points(cursor, pieceCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!cursorSaved) {
            pt.model = gModelCtx->model;
            cursorSaved = 1;
        }
    }
    if (cursorSaved) {
        gModelCtx->model = pt.model;
    }
    height -= 0x100;
    angle += 0xC;
    words = (s32 *)obj->data;
    *words++ = height;
    *words = angle;
}

void obj_grow_spin_points_2180(struct PtObj *obj)
{
    struct PtLocal pt;
    u32 *words;
    s16 *new_var;
    struct PtRecord *rec;
    s32 timer;
    u32 h;
    u32 saved;
    s32 i;
    s32 yaw;
    s32 *p1;
    s32 *p2;
    u32 *pslot;
    s16 *cosYaw;
    s16 *sinYaw;
    s16 *cosTilt;
    s16 *sinTilt;
    s16 *cosSpin;
    s16 *sinSpin;
    s16 *sinTable;
    s32 x;
    s32 y;
    s32 z;
    s32 sy;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 t;
    s32 pos;
    s32 mask;

    words = obj->data;
    timer = *words++;
    rec = obj->rec;
    pt.model = rec->model;
    h = block_flag_byte((struct PartObj *)rec);
    saved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, h);
    p1 = &pt.y;
    p2 = &pt.z;
    pslot = &pt.model;
    yaw = timer * 2;
    mask = 0xFF;
    for (i = 0; i < 10; i++) {
        x = *words++;
        pt.x = x;
        y = *words++;
        pt.y = y;
        z = *words++;
        pt.z = z;
        t = (yaw + timer) * 0x20 + 0x800;
        x = (x * t) / 0x100;
        pt.x = x;
        sy = (y * t) / 0x100;
        pt.y = sy;
        z = (z * t) / 0x100;
        pt.z = z;
        /* turn around the vertical axis by timer * 2 */
        y = z;
        cosYaw = &gCosineTable[yaw & 0xFF];
        y = y * (*cosYaw / 0x40);
        sinTable = gSineTable;
        sinYaw = sinTable + (yaw & 0xFF);
        rz = (y - (*sinYaw / 0x40) * x) / 0x100;
        pt.z = rz;
        rx = (x * (*cosYaw / 0x40) + (*sinYaw / 0x40) * z) / 0x100;
        pt.x = rx;
        /* tilt by timer */
        t = sy;
        new_var = sinTable;
        cosTilt = &gCosineTable[mask & timer];
        t = t * (*cosTilt / 0x40);
        sinTilt = new_var + (mask & timer);
        y = rz;
        ry = (t - (*sinTilt / 0x40) * y) / 0x100;
        pt.y = ry;
        pt.z = (rz * (*cosTilt / 0x40) + (*sinTilt / 0x40) * sy) / 0x100;
        /* spin in the screen plane by timer / 4, then lift 8 pixels */
        t = rx;
        cosSpin = &gCosineTable[(timer / 4) & 0xFF];
        t = t * (*cosSpin / 0x40);
        sinSpin = new_var + ((timer / 4) & 0xFF);
        t = (t - (*sinSpin / 0x40) * ry) / 0x100;
        pt.x = t;
        pt.y = (ry * (*cosSpin / 0x40) + (*sinSpin / 0x40) * rx) / 0x100 - 0x800;

        if (obj->flags & 0x80) {
            x = obj->posX;
            pos = t;
            if (pos < 0) {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = x - pos;
        } else {
            x = obj->posX;
            pos = t;
            if (pos < 0) {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = x + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera((u32)(&pt.x), (u32)p1, (u32)p2, 0);
        oam_place_points(pslot, h, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!saved) {
            pt.model = gModelCtx->model;
            saved = 1;
        }
    }
    if (saved) {
        gModelCtx->model = pt.model;
    }
    timer += 2;
    words = obj->data;
    *words = timer;
}

void obj_grow_spin_points_2428(struct PtObj *obj)
{
    struct PtLocal pt;
    u32 *words;
    s16 *new_var;
    struct PtRecord *rec;
    s32 timer;
    u32 h;
    u32 saved;
    s32 i;
    s32 yaw;
    s32 *p1;
    s32 *p2;
    u32 *pslot;
    s16 *cosYaw;
    s16 *sinYaw;
    s16 *cosTilt;
    s16 *sinTilt;
    s16 *cosSpin;
    s16 *sinSpin;
    s16 *sinTable;
    s32 x;
    s32 y;
    s32 z;
    s32 sy;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 t;
    s32 pos;
    s32 mask;

    words = obj->data;
    timer = *words++;
    rec = obj->rec;
    pt.model = rec->model;
    h = block_flag_byte((struct PartObj *)rec);
    saved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, h);
    p1 = &pt.y;
    p2 = &pt.z;
    pslot = &pt.model;
    yaw = timer * 2;
    mask = 0xFF;
    for (i = 0; i < 8; i++) {
        x = *words++;
        pt.x = x;
        y = *words++;
        pt.y = y;
        z = *words++;
        pt.z = z;
        t = (yaw + timer) * 0x20 + 0x800;
        x = (x * t) / 0x100;
        pt.x = x;
        sy = (y * t) / 0x100;
        pt.y = sy;
        z = (z * t) / 0x100;
        pt.z = z;
        /* turn around the vertical axis by timer * 2 */
        y = z;
        cosYaw = &gCosineTable[yaw & 0xFF];
        y = y * (*cosYaw / 0x40);
        sinTable = gSineTable;
        sinYaw = sinTable + (yaw & 0xFF);
        rz = (y - (*sinYaw / 0x40) * x) / 0x100;
        pt.z = rz;
        rx = (x * (*cosYaw / 0x40) + (*sinYaw / 0x40) * z) / 0x100;
        pt.x = rx;
        /* tilt by timer */
        t = sy;
        new_var = sinTable;
        cosTilt = &gCosineTable[mask & timer];
        t = t * (*cosTilt / 0x40);
        sinTilt = new_var + (mask & timer);
        y = rz;
        ry = (t - (*sinTilt / 0x40) * y) / 0x100;
        pt.y = ry;
        pt.z = (rz * (*cosTilt / 0x40) + (*sinTilt / 0x40) * sy) / 0x100;
        /* spin in the screen plane by timer / 4, then lift 8 pixels */
        t = rx;
        cosSpin = &gCosineTable[(timer / 4) & 0xFF];
        t = t * (*cosSpin / 0x40);
        sinSpin = new_var + ((timer / 4) & 0xFF);
        t = (t - (*sinSpin / 0x40) * ry) / 0x100;
        pt.x = t;
        pt.y = (ry * (*cosSpin / 0x40) + (*sinSpin / 0x40) * rx) / 0x100 - 0x800;

        if (obj->flags & 0x80) {
            x = obj->posX;
            pos = t;
            if (pos < 0) {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = x - pos;
        } else {
            x = obj->posX;
            pos = t;
            if (pos < 0) {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = x + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera((u32)(&pt.x), (u32)p1, (u32)p2, 0);
        oam_place_points(pslot, h, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!saved) {
            pt.model = gModelCtx->model;
            saved = 1;
        }
    }
    if (saved) {
        gModelCtx->model = pt.model;
    }
    timer += 2;
    words = obj->data;
    *words = timer;
}

void obj_grow_spin_points_26d0(struct PtObj *obj)
{
    u32 *words;
    s16 *new_var;
    struct PtLocal pt;
    struct PtRecord *rec;
    s32 timer;
    u32 h;
    u32 saved;
    s32 i;
    s32 yaw;
    s32 *p1;
    s32 *p2;
    u32 *pslot;
    s16 *cosYaw;
    s16 *sinYaw;
    s16 *cosTilt;
    s16 *sinTilt;
    s16 *cosSpin;
    s16 *sinSpin;
    s16 *sinTable;
    s32 x;
    s32 y;
    s32 z;
    s32 sy;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 t;
    s32 pos;
    s32 mask;

    words = obj->data;
    timer = *words++;
    rec = obj->rec;
    pt.model = rec->model;
    h = block_flag_byte((struct PartObj *)rec);
    saved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, h);
    p1 = &pt.y;
    p2 = &pt.z;
    pslot = &pt.model;
    yaw = timer * 2;
    mask = 0xFF;
    for (i = 0; i < 8; i++) {
        x = *words++;
        pt.x = x;
        y = *words++;
        pt.y = y;
        z = *words++;
        pt.z = z;
        t = (yaw + timer) * 0x20 + 0x800;
        x = (x * t) / 0x100;
        pt.x = x;
        sy = (y * t) / 0x100;
        pt.y = sy;
        z = (z * t) / 0x100;
        pt.z = z;
        /* spin about the vertical axis */
        y = z;
        cosYaw = &gCosineTable[yaw & 0xFF];
        y = y * (*cosYaw / 0x40);
        sinTable = gSineTable;
        sinYaw = sinTable + (yaw & 0xFF);
        rz = (y - (*sinYaw / 0x40) * x) / 0x100;
        pt.z = rz;
        rx = (x * (*cosYaw / 0x40) + (*sinYaw / 0x40) * z) / 0x100;
        pt.x = rx;
        /* tilt around the x axis */
        t = sy;
        new_var = sinTable;
        cosTilt = &gCosineTable[mask & timer];
        t = t * (*cosTilt / 0x40);
        sinTilt = new_var + (mask & timer);
        y = rz;
        ry = (t - (*sinTilt / 0x40) * y) / 0x100;
        pt.y = ry;
        pt.z = (rz * (*cosTilt / 0x40) + (*sinTilt / 0x40) * sy) / 0x100;
        /* turn around the z axis */
        t = rx;
        cosSpin = &gCosineTable[(timer / 4) & 0xFF];
        t = t * (*cosSpin / 0x40);
        sinSpin = new_var + ((timer / 4) & 0xFF);
        t = (t - (*sinSpin / 0x40) * ry) / 0x100;
        pt.x = t;
        pt.y = (ry * (*cosSpin / 0x40) + (*sinSpin / 0x40) * rx) / 0x100;

        if (obj->flags & 0x80) {
            x = obj->posX;
            pos = t;
            if (pos < 0) {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = x - pos;
        } else {
            x = obj->posX;
            pos = t;
            if (pos < 0) {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = x + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera((u32)(&pt.x), (u32)p1, (u32)p2, 0);
        oam_place_points(pslot, h, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!saved) {
            pt.model = gModelCtx->model;
            saved = 1;
        }
    }
    if (saved) {
        gModelCtx->model = pt.model;
    }
    timer += 2;
    rec->unk4 = 0x200;
    rec->unk6 = 0x200;
    words = obj->data;
    *words = timer;
}

void obj_grow_spin_points_2980(struct PtObj *obj)
{
  struct PtLocal pt;
  u32 *words;
  s16 *new_var;
  struct PtRecord *rec;
  s32 timer;
  u32 h;
  u32 saved;
  s32 i;
  s32 yaw;
  s32 *p1;
  s32 *p2;
  u32 *pslot;
  s16 *cosYaw;
  s16 *sinYaw;
  s16 *cosTilt;
  s16 *sinTilt;
  s16 *cosSpin;
  s16 *sinSpin;
  s16 *sinTable;
  s32 x;
  s32 y;
  s32 z;
  s32 sy;
  s32 rx;
  s32 ry;
  s32 rz;
  s32 t;
  s32 pos;
  s32 mask;
  words = obj->data;
  timer = *(words++);
  rec = obj->rec;
  pt.model = rec->model;
  h = block_flag_byte((struct PartObj *)rec);
  saved = 0;
  oam_list_rows_b((struct OamRow *)pt.model, h);
  p1 = &pt.y;
  p2 = &pt.z;
  pslot = &pt.model;
  yaw = timer * 2;
  mask = 0xFF;
  for (i = 0; i < 8; i++)
  {
    x = *(words++);
    pt.x = x;
    y = *(words++);
    pt.y = y;
    z = *(words++);
    pt.z = z;
    t = ((yaw + timer) * 0x20) + 0x800;
    x = (x * t) / 0x100;
    pt.x = x;
    sy = (y * t) / 0x100;
    pt.y = sy;
    z = (z * t) / 0x100;
    pt.z = z;
    y = z;
    cosYaw = &gCosineTable[yaw & 0xFF];
    y = y * ((*cosYaw) / 0x40);
    sinTable = gSineTable;
    sinYaw = sinTable + (yaw & 0xFF);
    rz = (y - (((*sinYaw) / 0x40) * x)) / 0x100;
    pt.z = rz;
    rx = ((x * ((*cosYaw) / 0x40)) + (((*sinYaw) / 0x40) * z)) / 0x100;
    pt.x = rx;
    t = sy;
    new_var = sinTable;
    cosTilt = &gCosineTable[mask & timer];
    t = t * ((*cosTilt) / 0x40);
    sinTilt = new_var + (mask & timer);
    y = rz;
    ry = (t - (((*sinTilt) / 0x40) * y)) / 0x100;
    pt.y = ry;
    pt.z = ((rz * ((*cosTilt) / 0x40)) + (((*sinTilt) / 0x40) * sy)) / 0x100;
    t = rx;
    cosSpin = &gCosineTable[(timer / 4) & 0xFF];
    t = t * ((*cosSpin) / 0x40);
    sinSpin = new_var + ((timer / 4) & 0xFF);
    t = (t - (((*sinSpin) / 0x40) * ry)) / 0x100;
    pt.x = t;
    pt.y = (((ry * ((*cosSpin) / 0x40)) + (((*sinSpin) / 0x40) * rx)) / 0x100) - 0xC00;
    if (obj->flags & 0x80)
    {
      x = obj->posX;
      pos = t;
      if (pos < 0)
      {
        pos += 0xFF;
      }
      pos >>= 8;
      pt.x = x - pos;
    }
    else
    {
      x = obj->posX;
      pos = t;
      if (pos < 0)
      {
        pos += 0xFF;
      }
      pos >>= 8;
      pt.x = x + pos;
    }
    pt.y = obj->posY + (pt.y / 0x100);
    pt.z = obj->posZ + (pt.z / 0x100);
    offset_words_camera((u32)(&pt.x), (u32)p1, (u32)p2, 0);
    oam_place_points(pslot, h, pt.x, pt.y, pt.z << 14, 0, 0);
    if (!saved)
    {
      pt.model = gModelCtx->model;
      saved = 1;
    }
  }

  if (saved)
  {
    gModelCtx->model = pt.model;
  }
  timer += 2;
  rec->unkC = (obj->flags & 0x80) ? ((-timer) << 9) : (timer << 9);
  rec->unk4 = 0x1F0;
  rec->unk6 = 0x1F0;
  words = obj->data;
  *words = timer;
}

/*
 * Effect update: two sprites whose offsets (8.8 fixed point) are scaled by a
 * fixed zoom, turned by a yaw angle that swings back and forth like a spring
 * (the angle also lifts them in Y), tilted by a fixed pitch (angle 12), then
 * drawn around the object (mirrored in X when flag 0x80 is set).
 */
void obj_spring_turn_points_2c50(struct PtObj *obj)
{
    struct { s32 x; s32 y; s32 z; u32 model; } pt;
    s32 *state;
    s32 zoom;
    s32 angle;
    s32 angleVel;
    u32 rowCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s16 *cosA;
    s16 *sinA;
    s32 offX;
    s32 offY;
    s32 offZ;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 yawX;
    s32 tmpY;
    s32 yawZ;
    s32 tmp;
    s32 ofs;

    state = (s32 *)obj->data;
    zoom = *state++;
    angle = *state++;
    angleVel = *state++;
    pt.model = obj->rec->model;
    rowCount = block_flag_byte((struct PartObj *)obj->rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, rowCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (i = 0; i < 2; i++) {
        offX = *state++;
        pt.x = offX;
        offY = *state++;
        pt.y = offY;
        offZ = *state++;
        pt.z = offZ;

        /* scale the offset by zoom / 256 */
        scaledX = (offX * zoom) / 0x100;
        pt.x = scaledX;
        scaledY = (offY * zoom) / 0x100;
        pt.y = scaledY;
        scaledZ = (offZ * zoom) / 0x100;
        pt.z = scaledZ;

        /* yaw by the swinging angle: rotate in the X/Z plane */
        tmpY = scaledZ;
        cosA = &gCosineTable[angle & 0xFF];
        tmpY = tmpY * (*cosA / 0x40);
        sinA = &gSineTable[angle & 0xFF];
        yawZ = (tmpY - (*sinA / 0x40) * scaledX) / 0x100;
        pt.z = yawZ;
        yawX = (scaledX * (*cosA / 0x40) + (*sinA / 0x40) * scaledZ) / 0x100;
        pt.x = yawX;

        /* fixed pitch: rotate in the Y/Z plane */
        tmp = scaledY;
        tmp = tmp * (gCosineTable[12] / 0x40);
        tmpY = (tmp - (gSineTable[12] / 0x40) * yawZ) / 0x100;
        pt.y = tmpY;
        pt.z = ((yawZ * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * scaledY)) / 0x100;
        pt.y = tmpY + angle;

        if (obj->flags & 0x80) {
            tmp = obj->posX;
            ofs = yawX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = tmp - ofs;
        } else {
            tmp = obj->posX;
            ofs = yawX;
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
        offset_words_camera((u32)(&pt.x), (u32)py, (u32)pz, 0);
        oam_place_points(pmodel, rowCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    /* spring: the angle accelerates back towards 0 */
    angle += angleVel;
    angleVel -= angle / 0x80;
    state = (s32 *)obj->data;
    *state++ = zoom;
    *state++ = angle;
    *state = angleVel;
}
