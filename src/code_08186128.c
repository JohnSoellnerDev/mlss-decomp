#include "point1_obj.h"
#include "ram_routines.h"
#include "effect/point_model_height_turn.h"
#include "effect/point_model_swing_spin.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_list.h"


/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped over a quarter turn (64/256) around the x axis, with the sprites drawn at double size; state
   is 2 words in obj->data (scale, scale speed), followed by each piece's offset (x, y, z). */
void obj_tilt_zoom8_6128(struct Point1Obj *obj)
{
    struct Point1Local pt;
    s32 scale;
    s32 scaleSpeed;
    s32 *state;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 ry;
    s32 t;
    s32 pos;

    state = (s32 *)obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (piece = 0; piece < 8; piece++) {
        srcX = *state++;
        pt.x = srcX;
        srcY = *state++;
        pt.y = srcY;
        srcZ = *state++;
        pt.z = srcZ;
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (srcY * scale) / 0x100;
        pt.y = sy;
        sz = (srcZ * scale) / 0x100;
        pt.z = sz;
        /* tip over a quarter turn around the x axis */
        t = sy;
        t = t * (gCosineTable[64] / 0x40);
        ry = (t - (gSineTable[64] / 0x40) * sz) / 0x100;
        pt.y = ry;
        pt.z = ((sz * (gCosineTable[64] / 0x40)) + ((gSineTable[64] / 0x40) * sy)) / 0x100;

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
        offset_words_camera(&pt.x, py, pz, 0);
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
    scaleSpeed = (scaleSpeed * 8 - scaleSpeed) / 8;
    rec->unk4 = 0x200;
    rec->unk6 = 0x200;
    state = (s32 *)obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

/* Effect update: draws 4 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped over a quarter turn (64/256) around the x axis and then turned an eighth (32/256) in the
   screen plane, with the sprites drawn at double size; state is 2 words in obj->data (scale, scale
   speed), followed by each piece's offset (x, y, z). */
void obj_turn_zoom4_6310(struct Point1Obj *obj)
{
    s16 *cosTable;
    s16 *sinTable;
    s16 *cosTip;
    s16 *sinTip;
    s16 *cosTurn;
    s16 *sinTurn;
    struct Point1Local pt;
    s32 scale;
    s32 scaleSpeed;
    u32 *state;
    struct PartObj *rec;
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
    s32 rx;
    s32 t;
    s32 pos;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (piece = 0; piece < 4; piece++) {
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
        cosTip = cosTable + 64;
        t = t * (*cosTip / 0x40);
        sinTable = gSineTable;
        sinTip = sinTable + 64;
        ry = (t - (*sinTip / 0x40) * sz) / 0x100;
        pt.y = ry;
        pt.z = ((sz * (*cosTip / 0x40)) + ((*sinTip / 0x40) * sy)) / 0x100;
        /* turn an eighth in the screen plane */
        t = sx;
        cosTurn = cosTable + 32;
        t = t * (*cosTurn / 0x40);
        sinTurn = sinTable + 32;
        rx = (t - (*sinTurn / 0x40) * ry) / 0x100;
        pt.x = rx;
        pt.y = ((ry * (*cosTurn / 0x40)) + ((*sinTurn / 0x40) * sx)) / 0x100;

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
        offset_words_camera(&pt.x, py, pz, 0);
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
    rec->unk4 = 0x200;
    rec->unk6 = 0x200;
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped over a quarter turn (64/256) around the x axis, with the sprites drawn at double size; state
   is 2 words in obj->data (scale, scale speed), followed by each piece's offset (x, y, z). */
void obj_tilt_zoom8_6560(struct Point1Obj *obj)
{
    struct Point1Local pt;
    s32 scale;
    s32 scaleSpeed;
    s32 *state;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 ry;
    s32 t;
    s32 pos;

    state = (s32 *)obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (piece = 0; piece < 8; piece++) {
        srcX = *state++;
        pt.x = srcX;
        srcY = *state++;
        pt.y = srcY;
        srcZ = *state++;
        pt.z = srcZ;
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (srcY * scale) / 0x100;
        pt.y = sy;
        sz = (srcZ * scale) / 0x100;
        pt.z = sz;
        /* tip over a quarter turn around the x axis */
        t = sy;
        t = t * (gCosineTable[64] / 0x40);
        ry = (t - (gSineTable[64] / 0x40) * sz) / 0x100;
        pt.y = ry;
        pt.z = ((sz * (gCosineTable[64] / 0x40)) + ((gSineTable[64] / 0x40) * sy)) / 0x100;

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
        offset_words_camera(&pt.x, py, pz, 0);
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
    rec->unk4 = 0x200;
    rec->unk6 = 0x200;
    state = (s32 *)obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

/* Effect update: draws 4 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped a quarter turn (64/256) around the x axis and then an eighth turn (32/256) around the
   z axis, with sprites at double size; state is 2 words in obj->data (scale, scale speed). */
void obj_turn_zoom4_6748(struct Point1Obj *obj)
{
    s16 *cosTable;
    s16 *sinTable;
    s16 *cosp;
    s16 *sinp;
    s16 *cosp2;
    s16 *sinp2;
    struct Point1Local pt;
    s32 scale;
    s32 scaleSpeed;
    u32 *state;
    struct PartObj *rec;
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
    s32 rx;
    s32 t;
    s32 pos;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    /* each piece: its offset (x, y, z) follows the state words */
    for (piece = 0; piece < 4; piece++) {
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
        cosp = cosTable + 64;
        t = t * (*cosp / 0x40);
        sinTable = gSineTable;
        sinp = sinTable + 64;
        ry = (t - (*sinp / 0x40) * sz) / 0x100;
        pt.y = ry;
        pt.z = ((sz * (*cosp / 0x40)) + ((*sinp / 0x40) * sy)) / 0x100;
        /* then an eighth turn around the z axis */
        t = sx;
        cosp2 = cosTable + 32;
        t = t * (*cosp2 / 0x40);
        sinp2 = sinTable + 32;
        rx = (t - (*sinp2 / 0x40) * ry) / 0x100;
        pt.x = rx;
        pt.y = ((ry * (*cosp2 / 0x40)) + ((*sinp2 / 0x40) * sx)) / 0x100;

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
        offset_words_camera(&pt.x, py, pz, 0);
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
    rec->unk4 = 0x200;
    rec->unk6 = 0x200;
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

/* Effect update: draws one piece at its offset (x, y, z) plus a hop offset (x mirrored when flags
   bit 7 is set), then moves the hop: x by its speed, y by a speed that drops by 0x18 a frame and,
   once below -0x100, starts again at 0x100 with the x speed turned round, so the piece hops to and
   fro; y also drifts by 0x80 a frame. State is 4 words in obj->data (x offset, x speed, y offset,
   y speed; 1/256 px), followed by the piece's offset. */
void obj_bounce_reverse_point(struct Point1Obj *obj)
{
    struct Point1Local pt;
    s32 *state;
    s32 hopX;
    s32 speedX;
    s32 hopY;
    s32 speedY;
    u32 attr;
    u32 modelSaved;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 piece;
    s32 srcX;
    s32 srcY;
    s32 pos;
    s32 t;

    state = (s32 *)obj->data;
    hopX = *state++;
    speedX = *state++;
    hopY = *state++;
    speedY = *state++;
    pt.model = obj->rec->model;
    attr = block_flag_byte(obj->rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (piece = 0; piece < 1; piece++) {
        srcX = *state++;
        pt.x = srcX;
        srcY = *state++;
        pt.y = srcY;
        pt.z = *state++;
        pt.x = srcX + hopX;
        pt.y = srcY + hopY;
        /* bit 7: mirrored */
        if (obj->flags & 0x80) {
            pos = obj->posX;
            t = pt.x;
            if (t < 0) {
                t += 0xFF;
            }
            t >>= 8;
            pt.x = pos - t;
        } else {
            pos = obj->posX;
            t = pt.x;
            if (t < 0) {
                t += 0xFF;
            }
            t >>= 8;
            pt.x = pos + t;
        }
        pos = obj->posY;
        t = pt.y;
        if (t < 0) {
            t += 0xFF;
        }
        t >>= 8;
        pt.y = pos + t;
        pos = obj->posZ;
        t = pt.z;
        if (t < 0) {
            t += 0xFF;
        }
        t >>= 8;
        pt.z = pos + t;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, attr, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    hopX += speedX;
    speedY -= 0x18;
    if (speedY < -0x100) {
        speedY = 0x100;
        speedX = -speedX;
    }
    hopY += speedY;
    hopY += 0x80;
    state = (s32 *)obj->data;
    *state++ = hopX;
    *state++ = speedX;
    *state++ = hopY;
    *state = speedY;
}


/* Effect update: draws one piece at its offset (x, y, z) plus a swing offset (x mirrored when flags
   bit 7 is set), then moves the swing: its x speed is pulled back by a 64th of the x offset each
   frame, like a spring, and its y speed by a 256th of the x offset, so the piece sways to and fro.
   State is 4 words in obj->data (x offset, y offset, x speed, y speed; 1/256 px), followed by the
   piece's offset. */
void obj_swing_point(struct Point1Obj *obj)
{
    struct Point1Local pt;
    s32 *state;
    s32 swingX;
    s32 swingY;
    s32 speedX;
    s32 speedY;
    u32 attr;
    u32 modelSaved;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 piece;
    s32 srcX;
    s32 srcY;
    s32 pos;
    s32 t;

    state = (s32 *)obj->data;
    swingX = *state++;
    swingY = *state++;
    speedX = *state++;
    speedY = *state++;
    pt.model = obj->rec->model;
    attr = block_flag_byte(obj->rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (piece = 0; piece < 1; piece++) {
        srcX = *state++;
        pt.x = srcX;
        srcY = *state++;
        pt.y = srcY;
        pt.z = *state++;
        pt.x = srcX + swingX;
        pt.y = srcY + swingY;
        /* bit 7: mirrored */
        if (obj->flags & 0x80) {
            pos = obj->posX;
            t = pt.x;
            if (t < 0) {
                t += 0xFF;
            }
            t >>= 8;
            pt.x = pos - t;
        } else {
            pos = obj->posX;
            t = pt.x;
            if (t < 0) {
                t += 0xFF;
            }
            t >>= 8;
            pt.x = pos + t;
        }
        pos = obj->posY;
        t = pt.y;
        if (t < 0) {
            t += 0xFF;
        }
        t >>= 8;
        pt.y = pos + t;
        pos = obj->posZ;
        t = pt.z;
        if (t < 0) {
            t += 0xFF;
        }
        t >>= 8;
        pt.z = pos + t;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, attr, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    /* speedX -= swingX / 64 */
    t = swingX;
    if (t < 0) {
        t += 0x3F;
    }
    t >>= 6;
    speedX -= t;
    swingX += speedX;
    /* speedY -= swingX / 256 */
    t = swingX;
    if (t < 0) {
        t += 0xFF;
    }
    t >>= 8;
    speedY -= t;
    swingY += speedY;
    state = (s32 *)obj->data;
    *state++ = swingX;
    *state++ = swingY;
    *state++ = speedX;
    *state = speedY;
}

/*
 * One frame of an object made of five pieces that grows (scale), spins about the vertical axis
 * (angle, +6 per frame), tilts around x and turns a quarter turn around z. Each piece's point is
 * scaled, rotated with the sine/cosine tables (256 steps a turn), placed at the object's position
 * and written as an OAM point. The object's data holds the state: scale, scaleSpeed, sizeAcc,
 * frame, angle. The sprite's scale follows sizeAcc (ending at 0x200); the object faces left when
 * flags bit 7 is set.
 */
void obj_spin_hop_rot90_model5(struct Point1Obj *obj)
{
    struct Point1Local pt;
    s32 scale;
    s32 scaleSpeed;
    s32 sizeAcc;
    s32 frame;
    s32 angle;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *pyOut;
    s32 *pzOut;
    u32 *pmodelOut;
    u32 *data;
    s16 *cosTab;
    s16 *cosPtr;
    s16 *sinPtr;
    s32 px;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 x2;
    s32 t;
    s32 dxPix;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sizeAcc = *data++;
    frame = *data++;
    angle = *data++;
    rec = obj->rec;
    pt.model = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    pyOut = &pt.y;
    pzOut = &pt.z;
    pmodelOut = &pt.model;
    for (piece = 0; piece < 5; piece++) {
        px = *data++;
        pt.x = px;
        pt.y = *data++;
        pt.z = *data++;
        sx = (px * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;
        /* spin about the vertical axis */
        rz = sz;
        cosTab = gCosineTable;
        cosPtr = cosTab + (angle & 0xFF);
        rz = rz * (*cosPtr / 0x40);
        sinPtr = &gSineTable[angle & 0xFF];
        rz = (rz - (*sinPtr / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosPtr / 0x40) + (*sinPtr / 0x40) * sz) / 0x100;
        pt.x = rx;
        /* tilt around the x axis */
        t = sy;
        t = t * (gCosineTable[16] / 0x40);
        ry = (t - (gSineTable[16] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = (rz * (gCosineTable[16] / 0x40) + (gSineTable[16] / 0x40) * sy) / 0x100;
        /* turn a quarter turn around the z axis */
        t = rx;
        t = t * (gCosineTable[64] / 0x40);
        x2 = (t - (gSineTable[64] / 0x40) * ry) / 0x100;
        pt.x = x2;
        pt.y = (ry * (gCosineTable[64] / 0x40) + (gSineTable[64] / 0x40) * rx) / 0x100;

        if (obj->flags & 0x80) {
            t = obj->posX;
            dxPix = x2;
            if (dxPix < 0) {
                dxPix += 0xFF;
            }
            dxPix >>= 8;
            pt.x = t - dxPix;
        } else {
            t = obj->posX;
            dxPix = x2;
            if (dxPix < 0) {
                dxPix += 0xFF;
            }
            dxPix >>= 8;
            pt.x = t + dxPix;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, pyOut, pzOut, 0);
        oam_place_points(pmodelOut, attr, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 3) / 4;
    sizeAcc += frame;
    frame++;
    angle += 6;
    rec->unkC = ((obj->flags & 0x80) ? -sizeAcc : sizeAcc) / 8 << 8;
    rec->unk4 = 0x200 - sizeAcc;
    rec->unk6 = 0x200 - sizeAcc;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = sizeAcc;
    *data++ = frame;
    *data = angle;
}

/*
 * One frame of an object made of five pieces that grows (scale), spins about the vertical axis
 * (angle, +6 per frame), tilts around x and turns 45 degrees around z. Each piece's point is
 * scaled, rotated with the sine/cosine tables (256 steps a turn), placed at the object's position
 * and written as an OAM point. The object's data holds the state: scale, scaleSpeed, sizeAcc,
 * frame, angle. The sprite's scale follows sizeAcc (ending at 0x200); the object faces left when
 * flags bit 7 is set.
 */
void obj_spin_hop_rot45_model5(struct Point1Obj *obj)
{
    struct Point1Local pt;
    s32 scale;
    s32 scaleSpeed;
    s32 sizeAcc;
    s32 frame;
    s32 angle;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *pyOut;
    s32 *pzOut;
    u32 *pmodelOut;
    u32 *data;
    s16 *cosTab;
    s16 *cosPtr;
    s16 *sinPtr;
    s32 px;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 x2;
    s32 t;
    s32 dxPix;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sizeAcc = *data++;
    frame = *data++;
    angle = *data++;
    rec = obj->rec;
    pt.model = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    pyOut = &pt.y;
    pzOut = &pt.z;
    pmodelOut = &pt.model;
    for (piece = 0; piece < 5; piece++) {
        px = *data++;
        pt.x = px;
        pt.y = *data++;
        pt.z = *data++;
        sx = (px * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;
        /* spin about the vertical axis */
        rz = sz;
        cosTab = gCosineTable;
        cosPtr = cosTab + (angle & 0xFF);
        rz = rz * (*cosPtr / 0x40);
        sinPtr = &gSineTable[angle & 0xFF];
        rz = (rz - (*sinPtr / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosPtr / 0x40) + (*sinPtr / 0x40) * sz) / 0x100;
        pt.x = rx;
        /* tilt around the x axis */
        t = sy;
        t = t * (gCosineTable[16] / 0x40);
        ry = (t - (gSineTable[16] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = (rz * (gCosineTable[16] / 0x40) + (gSineTable[16] / 0x40) * sy) / 0x100;
        /* turn around the z axis */
        t = rx;
        t = t * (gCosineTable[32] / 0x40);
        x2 = (t - (gSineTable[32] / 0x40) * ry) / 0x100;
        pt.x = x2;
        pt.y = (ry * (gCosineTable[32] / 0x40) + (gSineTable[32] / 0x40) * rx) / 0x100;

        if (obj->flags & 0x80) {
            t = obj->posX;
            dxPix = x2;
            if (dxPix < 0) {
                dxPix += 0xFF;
            }
            dxPix >>= 8;
            pt.x = t - dxPix;
        } else {
            t = obj->posX;
            dxPix = x2;
            if (dxPix < 0) {
                dxPix += 0xFF;
            }
            dxPix >>= 8;
            pt.x = t + dxPix;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, pyOut, pzOut, 0);
        oam_place_points(pmodelOut, attr, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 3) / 4;
    sizeAcc += frame;
    frame++;
    angle += 6;
    rec->unkC = ((obj->flags & 0x80) ? -sizeAcc : sizeAcc) / 8 << 8;
    rec->unk4 = 0x200 - sizeAcc;
    rec->unk6 = 0x200 - sizeAcc;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = sizeAcc;
    *data++ = frame;
    *data = angle;
}

// Effect update: five sprite pieces tilt around the x axis, spin about the y axis and turn around the
// z axis, then are drawn around the object's position (mirrored in x when flag 0x80 is set). The
// effect zooms out: its scale and shrink step grow each frame and its angle keeps spinning.
// obj->data holds, in order, scale, scaleSpeed, shrink, shrinkSpeed and spin, then the five pieces'
// offsets (x, y, z).
void obj_spin_swap_model5(struct Point1Obj *obj)
{
    struct Point1Local pt;
    s32 scale;
    s32 scaleSpeed;
    s32 shrink;
    s32 shrinkSpeed;
    s32 spin;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    u32 *data;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    s32 sy;
    s32 sz;
    s32 rz;
    s32 rx;
    s32 work;
    s32 scaledX;
    s32 tmp;
    s32 offsetX;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    shrink = *data++;
    shrinkSpeed = *data++;
    spin = *data++;
    rec = obj->rec;
    pt.model = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (piece = 0; piece < 5; piece++) {
        srcX = *data++;
        pt.x = srcX;
        srcY = *data++;
        pt.y = srcY;
        srcZ = *data++;
        pt.z = srcZ;
        pt.x = (srcX * scale) / 0x100;
        sy = (srcY * scale) / 0x100;
        pt.y = sy;
        sz = (srcZ * scale) / 0x100;
        pt.z = sz;
        /* tilt around the x axis */
        tmp = sy;
        tmp = tmp * (gCosineTable[64] / 0x40);
        pt.y = (tmp - (gSineTable[64] / 0x40) * sz) / 0x100;
        rz = (sz * (gCosineTable[64] / 0x40) + (gSineTable[64] / 0x40) * sy) / 0x100;
        pt.z = rz;
        /* spin around the y axis */
        work = rz;
        work = work * (gCosineTable[spin & 0xFF] / 0x40);
        pt.z = (work - (gSineTable[spin & 0xFF] / 0x40) * pt.x) / 0x100;
        scaledX = pt.x;
        rx = (scaledX * (gCosineTable[spin & 0xFF] / 0x40) + (gSineTable[spin & 0xFF] / 0x40) * rz) / 0x100;
        pt.x = rx;
        /* turn around the z axis */
        tmp = rx;
        work = (tmp * (gCosineTable[82] / 0x40) - (gSineTable[82] / 0x40) * pt.y) / 0x100;
        pt.x = work;
        tmp = pt.y;
        pt.y = (tmp * (gCosineTable[82] / 0x40) + (gSineTable[82] / 0x40) * rx) / 0x100;

        if (obj->flags & 0x80) {
            tmp = obj->posX;
            offsetX = work;
            if (offsetX < 0) {
                offsetX += 0xFF;
            }
            offsetX >>= 8;
            pt.x = tmp - offsetX;
        } else {
            tmp = obj->posX;
            offsetX = work;
            if (offsetX < 0) {
                offsetX += 0xFF;
            }
            offsetX >>= 8;
            pt.x = tmp + offsetX;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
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
    scaleSpeed = (scaleSpeed * 3) / 4;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;
    rec->unkC = ((obj->flags & 0x80) ? -shrink : shrink) / 8 << 8;
    rec->unk4 = 0x200 - shrink;
    rec->unk6 = 0x200 - shrink;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

/* Effect update: draws 5 pieces that spread out (scale grows by scaleSpeed, which slows to 3/4 each
 * frame). Each piece is tipped by 48/256 of a turn around the x axis, turned by 82/256 around the y
 * axis and spun by spin around the z axis, then drawn at the object's position (mirrored when flags
 * bit 7 is set). The record's sprite angle and scale follow progress, which speeds up each frame.
 * State is 5 words in obj->data (scale, scaleSpeed, progress, progressStep, spin), then each piece's
 * offset (x, y, z). */
void obj_spin_tilt67_model5(struct Point1Obj *obj)
{
    struct Point1Local pt;
    s32 scale;
    s32 scaleSpeed;
    s32 progress;
    s32 progressStep;
    s32 spin;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    u32 *state;
    s32 offX;
    s32 offY;
    s32 offZ;
    s32 scaledY;
    s32 scaledZ;
    s32 tippedZ;
    s32 turnedX;
    s32 spunX;
    s32 work;
    s32 tmp;
    s32 pixX;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    progress = *state++;
    progressStep = *state++;
    spin = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (piece = 0; piece < 5; piece++) {
        offX = *state++;
        pt.x = offX;
        offY = *state++;
        pt.y = offY;
        offZ = *state++;
        pt.z = offZ;
        pt.x = (offX * scale) / 0x100;
        scaledY = (offY * scale) / 0x100;
        pt.y = scaledY;
        scaledZ = (offZ * scale) / 0x100;
        pt.z = scaledZ;
        /* tilt around the x axis */
        tmp = scaledY;
        tmp = tmp * (gCosineTable[48] / 0x40);
        pt.y = (tmp - (gSineTable[48] / 0x40) * scaledZ) / 0x100;
        tippedZ = (scaledZ * (gCosineTable[48] / 0x40) + (gSineTable[48] / 0x40) * scaledY) / 0x100;
        pt.z = tippedZ;
        /* turn around the y axis */
        work = tippedZ;
        pt.z = (work * (gCosineTable[82] / 0x40) - (gSineTable[82] / 0x40) * pt.x) / 0x100;
        work = pt.x;
        turnedX = (work * (gCosineTable[82] / 0x40) + (gSineTable[82] / 0x40) * tippedZ) / 0x100;
        pt.x = turnedX;
        /* spin around the z axis */
        spunX = turnedX;
        spunX = spunX * (gCosineTable[spin & 0xFF] / 0x40);
        spunX = (spunX - (gSineTable[spin & 0xFF] / 0x40) * pt.y) / 0x100;
        pt.x = spunX;
        work = pt.y;
        pt.y = (work * (gCosineTable[spin & 0xFF] / 0x40) + (gSineTable[spin & 0xFF] / 0x40) * turnedX) / 0x100;

        /* bit 7: mirrored */
        if (obj->flags & 0x80) {
            tmp = obj->posX;
            pixX = spunX;
            if (pixX < 0) {
                pixX += 0xFF;
            }
            pixX >>= 8;
            pt.x = tmp - pixX;
        } else {
            tmp = obj->posX;
            pixX = spunX;
            if (pixX < 0) {
                pixX += 0xFF;
            }
            pixX >>= 8;
            pt.x = tmp + pixX;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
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
    scaleSpeed = (scaleSpeed * 3) / 4;
    progress += progressStep;
    progressStep++;
    spin += 6;
    rec->unkC = ((obj->flags & 0x80) ? -progress : progress) / 8 << 8;
    rec->unk4 = 0x200 - progress;
    rec->unk6 = 0x200 - progress;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state++ = progress;
    *state++ = progressStep;
    *state = spin;
}

/* Effect update: one piece that flies off, falls (gravity 0x40 per frame) and bounces while it spins
   16/256 of a turn per frame (the other way when mirrored by flags bit 7). On each landing its x speed
   halves and it bounces back up at bounceSpeed pixels per frame, which loses 1 per bounce until 0.
   State in obj->data: xOff, xVel, yOff, yVel, bounceSpeed (negative = up), angle, then the offset (x, y, z). */
void obj_bounce_turn_point(struct Point1Obj *obj)
{
    struct Point1Local pt;
    s32 *state;
    s32 xOff;
    s32 xVel;
    s32 angle;
    struct PartObj *rec;
    u32 modelSaved;
    s32 yOff;
    s32 yVel;
    s32 bounceSpeed;
    u32 attr;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 piece;
    s32 srcX;
    s32 srcY;
    s32 movedX;
    s32 base;
    s32 whole;

    state = (s32 *)obj->data;
    xOff = *state++;
    xVel = *state++;
    yOff = *state++;
    yVel = *state++;
    bounceSpeed = *state++;
    angle = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (piece = 0; piece < 1; piece++) {
        srcX = *state++;
        pt.x = srcX;
        srcY = *state++;
        pt.y = srcY;
        pt.z = *state++;
        movedX = srcX + xOff;
        pt.x = movedX;
        pt.y = srcY + yOff;
        /* 8.8 offsets to whole pixels around the object; bit 7: mirrored in x */
        if (obj->flags & 0x80) {
            base = obj->posX;
            whole = movedX;
            if (whole < 0) {
                whole += 0xFF;
            }
            whole >>= 8;
            pt.x = base - whole;
        } else {
            base = obj->posX;
            whole = movedX;
            if (whole < 0) {
                whole += 0xFF;
            }
            whole >>= 8;
            pt.x = base + whole;
        }
        base = obj->posY;
        whole = pt.y;
        if (whole < 0) {
            whole += 0xFF;
        }
        whole >>= 8;
        pt.y = base + whole;
        base = obj->posZ;
        whole = pt.z;
        if (whole < 0) {
            whole += 0xFF;
        }
        whole >>= 8;
        pt.z = base + whole;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, attr, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    xOff += xVel;
    yOff += yVel;
    yVel += 0x40;
    if (yOff > 0) {
        /* landed: bounce */
        xVel = xVel / 2;
        yOff = 0;
        bounceSpeed++;
        if (bounceSpeed > 0) {
            bounceSpeed = 0;
        }
        yVel = bounceSpeed << 8;
    }
    angle += 0x10;
    if (obj->flags & 0x80) {
        rec->unkC = -angle << 8;
    } else {
        rec->unkC = angle << 8;
    }
    state = (s32 *)obj->data;
    *state++ = xOff;
    *state++ = xVel;
    *state++ = yOff;
    *state++ = yVel;
    *state++ = bounceSpeed;
    *state = angle;
}
