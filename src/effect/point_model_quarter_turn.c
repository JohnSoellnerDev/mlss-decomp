/* Zoom bursts turned by a quarter turn, and rings of sprites that spin and shrink. */

#include "global.h"
#include "struct/model_ctx.h"
#include "struct/fall_obj.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "ram_routines.h"
#include "structs.h"

struct FallRecord
{
    u8 filler0[4];
    u16 unk4;
    u16 unk6;
    u8 filler8[4];
    u16 unkC;
    u8 filler10[0x34 - 0x10];
    u32 model;
};

struct FallLocal
{
    s32 x;
    s32 y;
    s32 z;
    u32 model;
};

extern struct ModelCtx *gModelCtx;

/* Effect update: draws 6 pieces that spread out (scale grows by a slowing speed), spin around the
   vertical axis, are tilted by a fixed angle (12/256) and fall with gravity; state is 5 words in obj->data. */
void obj_zoom_fall6_0a80(struct FallObj *obj)
{
    s16 *cosp;
    s16 *sinp;
    struct FallLocal pt;
    struct FallRecord *rec;
    s32 scale;
    s32 scaleSpeed;
    s32 yaw;
    s32 yOffset;
    s32 ySpeed;
    u32 *state;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 yawIdx;
    s32 t;
    s32 pos;


    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    yaw = *state++;
    yOffset = *state++;
    ySpeed = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    attr = block_flag_byte((struct PartObj *)rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    /* each piece: its offset (x, y, z) follows the state words */
    for (piece = 0; piece < 6; piece++) {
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
        sinp = &gSineTable[yawIdx];
        rz = (ry - (*sinp / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosp / 0x40) + (*sinp / 0x40) * sz) / 0x100;
        pt.x = rx;
        /* tilt around the x axis */
        t = sy;
        t = t * (gCosineTable[12] / 0x40);
        ry = (t - (gSineTable[12] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = ((rz * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * sy)) / 0x100;
        pt.y = ry + yOffset;

        /* bit 7: mirrored */
        if (obj->flags & 0x80) {
            t = obj->posX;
            pos = rx;
            if (pos < 0) {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t - pos;
        } else {
            t = obj->posX;
            pos = rx;
            if (pos < 0) {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera((u32)(&pt.x), (u32)py, (u32)pz, 0);
        oam_place_points(pmodel, attr, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    scale += scaleSpeed;
    scaleSpeed -= 0x14;
    yaw += 1;
    yOffset += ySpeed;
    ySpeed += 0x60;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state++ = yaw;
    *state++ = yOffset;
    *state = ySpeed;
}

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   are tipped over by a quarter turn (64/256) around the x axis, spin in the screen plane (around the
   z axis) and are drawn 16 px higher; state is 3 words in obj->data (scale, scale speed, spin). */
void obj_zoom_quarter_spin8_0d14(struct FallObj *obj)
{
    s16 *cosTable;
    s16 *cosQuarter;
    s16 *sinTable;
    s16 *sinQuarter;
    s16 *cosp;
    s16 *sinp;
    struct FallLocal pt;
    struct FallRecord *rec;
    s32 scale;
    s32 scaleSpeed;
    s32 spin;
    u32 *state;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 ry;
    s32 spinIdx;
    s32 ty;
    s32 tz;
    s32 t;
    s32 pos;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    spin = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    attr = block_flag_byte((struct PartObj *)rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    /* each piece: its offset (x, y, z) follows the state words */
    for (piece = 0; piece < 8; piece++) {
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
        /* tip over a quarter turn around the x axis */
        t = sy;
        cosTable = gCosineTable;
        cosQuarter = cosTable + 64;
        t = t * (*cosQuarter / 0x40);
        sinTable = gSineTable;
        sinQuarter = sinTable + 64;
        ty = (t - (*sinQuarter / 0x40) * sz) / 0x100;
        pt.y = ty;
        tz = ((sz * (*cosQuarter / 0x40)) + ((*sinQuarter / 0x40) * sy)) / 0x100;
        pt.z = tz;
        /* spin around the z axis */
        rx = sx;
        spinIdx = spin & 0xFF;
        cosp = &gCosineTable[spinIdx];
        rx = rx * (*cosp / 0x40);
        sinp = sinTable + spinIdx;
        rx = (rx - (*sinp / 0x40) * ty) / 0x100;
        pt.x = rx;
        ry = (ty * (*cosp / 0x40) + (*sinp / 0x40) * sx) / 0x100;
        pt.y = ry - 0x1000;

        /* bit 7: mirrored */
        if (obj->flags & 0x80) {
            t = obj->posX;
            pos = rx;
            if (pos < 0) {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t - pos;
        } else {
            t = obj->posX;
            pos = rx;
            if (pos < 0) {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera((u32)(&pt.x), (u32)py, (u32)pz, 0);
        oam_place_points(pmodel, attr, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 7) / 8;
    spin += 3;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state = spin;
}

/*
 * Draws a ring of 8 sprites facing the camera. obj->data holds the ring's scale, scale velocity
 * and spin angle, then 8 x/y/z points. Each point is scaled by scale/256, tipped a quarter turn
 * (64/256) about the x axis so the ring stands upright, spun about the view axis by the spin
 * angle, raised by 16 px, mirrored when the object is flipped, offset by the object's position
 * and placed on screen through the camera. Afterwards the scale springs: it grows by its
 * velocity, which is pulled back by 1/128 of the scale, and the ring spins on by 4.
 */
void obj_zoom_quarter_spin8_0f78(struct FallObj *obj)
{
    s16 *cosTable;
    s16 *cosQuarter;
    s16 *sinTable;
    s16 *sinQuarter;
    s16 *cosEntry;
    s16 *sinEntry;
    struct FallLocal pt;
    struct FallRecord *rec;
    s32 scale;
    s32 scaleVel;
    s32 spin;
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
    s32 rx;
    s32 ry;
    s32 angleIdx;
    s32 tippedY;
    s32 tippedZ;
    s32 tmp;
    s32 offs;

    data = obj->data;
    scale = *data++;
    scaleVel = *data++;
    spin = *data++;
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
        cosTable = gCosineTable;
        cosQuarter = cosTable + 64;
        tmp = tmp * (*cosQuarter / 0x40);
        sinTable = gSineTable;
        sinQuarter = sinTable + 64;
        tippedY = (tmp - (*sinQuarter / 0x40) * sz) / 0x100;
        pt.y = tippedY;
        tippedZ = ((sz * (*cosQuarter / 0x40)) + ((*sinQuarter / 0x40) * sy)) / 0x100;
        pt.z = tippedZ;

        /* spin about the view axis */
        rx = sx;
        angleIdx = spin & 0xFF;
        cosEntry = &gCosineTable[angleIdx];
        rx = rx * (*cosEntry / 0x40);
        sinEntry = sinTable + angleIdx;
        rx = (rx - (*sinEntry / 0x40) * tippedY) / 0x100;
        pt.x = rx;
        ry = (tippedY * (*cosEntry / 0x40) + (*sinEntry / 0x40) * sx) / 0x100;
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
    scale += scaleVel;
    scaleVel -= scale / 0x80;
    spin += 4;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = spin;
}


/* Zoom burst at 8 model points: each frame the scale grows by its speed, which is pulled back
   by scale / 0x80; the points spin about the vertical axis, tilt towards the camera by a fixed
   angle (table index 12) and rise by the spin angle. */
void obj_zoom_tilt_rise8_11dc(struct FallObj *obj)
{
    s16 *cosEntry;
    s16 *sinEntry;
    struct FallLocal pt;
    struct FallRecord *rec;
    s32 scale;
    s32 scaleSpeed;
    s32 spin;
    u32 *words;
    u32 attr;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    u32 *oamCursor;
    s32 pointX;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 rotX;
    s32 rotY;
    s32 rotZ;
    s32 tiltZ;
    s32 tmp;
    s32 offset;

    words = obj->data;
    scale = *words++;
    scaleSpeed = *words++;
    spin = *words++;
    rec = obj->rec;
    pt.model = rec->model;
    attr = block_flag_byte((struct PartObj *)rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    oamCursor = &pt.model;
    for (i = 0; i < 8; i++) {
        pointX = *words++;
        pt.x = pointX;
        pt.y = *words++;
        pt.z = *words++;

        /* scale */
        scaledX = (pointX * scale) / 0x100;
        pt.x = scaledX;
        scaledY = (pt.y * scale) / 0x100;
        pt.y = scaledY;
        scaledZ = (pt.z * scale) / 0x100;
        pt.z = scaledZ;

        /* spin about the vertical axis */
        rotY = scaledZ;
        cosEntry = &gCosineTable[spin & 0xFF];
        rotY = rotY * (*cosEntry / 0x40);
        sinEntry = &gSineTable[spin & 0xFF];
        rotZ = (rotY - (*sinEntry / 0x40) * scaledX) / 0x100;
        pt.z = rotZ;
        rotX = (scaledX * (*cosEntry / 0x40) + (*sinEntry / 0x40) * scaledZ) / 0x100;
        pt.x = rotX;

        /* fixed tilt towards the camera */
        tmp = scaledY;
        tmp = tmp * (gCosineTable[12] / 0x40);
        rotY = (tmp - (gSineTable[12] / 0x40) * rotZ) / 0x100;
        pt.y = rotY;
        tiltZ = (rotZ * (gCosineTable[12] / 0x40) + (gSineTable[12] / 0x40) * scaledY) / 0x100;
        pt.z = tiltZ;
        pt.y = rotY + spin;

        if (obj->flags & 0x80) {
            tmp = obj->posX;
            offset = rotX;
            if (offset < 0) {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = tmp - offset;
        } else {
            tmp = obj->posX;
            offset = rotX;
            if (offset < 0) {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = tmp + offset;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera((u32)(&pt.x), (u32)py, (u32)pz, 0);
        oam_place_points(oamCursor, attr, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    scale += scaleSpeed;
    scaleSpeed -= scale / 0x80;
    spin += 4;
    words = obj->data;
    *words++ = scale;
    *words++ = scaleSpeed;
    *words = spin;
}

/* Effect update: draws 10 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped a quarter turn (64/256) around the x axis and lifted 16 pixels; state is 2 words in obj->data
   (scale, scale speed). */
void obj_zoom_quarter10_1440(struct FallObj *obj)
{
    struct FallLocal pt;
    struct FallRecord *rec;
    s32 scale;
    s32 scaleSpeed;
    u32 *state;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 ry;
    s32 t;
    s32 pos;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    attr = block_flag_byte((struct PartObj *)rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    /* each piece: its offset (x, y, z) follows the state words */
    for (piece = 0; piece < 10; piece++) {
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
        /* tip over a quarter turn around the x axis, then lift 16 pixels */
        t = sy;
        t = t * (gCosineTable[64] / 0x40);
        ry = (t - (gSineTable[64] / 0x40) * sz) / 0x100;
        pt.y = ry;
        pt.z = ((sz * (gCosineTable[64] / 0x40)) + ((gSineTable[64] / 0x40) * sy)) / 0x100;
        pt.y = ry - 0x1000;

        /* bit 7: mirrored */
        if (obj->flags & 0x80) {
            t = obj->posX;
            pos = sx;
            if (pos < 0) {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t - pos;
        } else {
            t = obj->posX;
            pos = sx;
            if (pos < 0) {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera((u32)(&pt.x), (u32)py, (u32)pz, 0);
        oam_place_points(pmodel, attr, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 7) / 8;
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

struct PtLocal
{
    s32 x;
    s32 y;
    s32 z;
    u32 model;
};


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
