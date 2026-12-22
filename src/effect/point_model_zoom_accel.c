/* Fixed-point zoom bursts that accelerate, grow and fall. */

#include "global.h"
#include "struct/obj_list_head.h"
#include "struct/model_point.h"
#include "struct/oam_node.h"
#include "point1_obj.h"
#include "system/ram_routines.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_list.h"
#include "effect/point_model_zoom_accel.h"
#include "globals.h"

// Zoom burst at 5 model points: each frame the zoom grows, the sprite shrinks and spins faster,
// and the shrink speed accelerates.
void obj_zoom_fixed5_size100_8254(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    register s32 zoom asm("r9");
    s32 zoom_speed;
    s32 shrink;
    s32 shrink_speed;
    struct PartObj *sprite;
    u32 *words;
    u32 row_count;
    u32 cursor_taken;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s16 *cos_ptr;
    s32 src_x;
    s32 src_y;
    s32 src_z;
    s32 scaled_x;
    s32 scaled_y;
    s32 scaled_z;
    s32 rot_x;
    s32 rot_y;
    s32 rot_z;
    s32 t;
    s32 offset;

    words = obj->data;
    zoom = *words++;
    zoom_speed = *words++;
    shrink = *words++;
    shrink_speed = *words++;
    sprite = obj->rec;
    pt.oam = sprite->model;
    row_count = block_flag_byte(sprite);
    cursor_taken = 0;
    oam_list_rows_b(pt.oam, row_count);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.oam;
    for (i = 0; i < 5; i++)
    {
        src_x = *words++;
        pt.x = src_x;
        src_y = *words++;
        pt.y = src_y;
        src_z = *words++;
        pt.z = src_z;

        // Scale the point by the zoom (8.8 fixed point).
        scaled_x = (src_x * zoom) / 0x100;
        pt.x = scaled_x;
        scaled_y = (src_y * zoom) / 0x100;
        pt.y = scaled_y;
        scaled_z = (src_z * zoom) / 0x100;
        pt.z = scaled_z;

        // Turn it around the Y axis by angle 38.
        t = scaled_z;
        t = t * (gCosineTable[38] / 0x40);
        rot_z = (t - (gSineTable[38] / 0x40) * scaled_x) / 0x100;
        pt.z = rot_z;
        rot_x = (scaled_x * (gCosineTable[38] / 0x40) + (gSineTable[38] / 0x40) * scaled_z) / 0x100;
        pt.x = rot_x;

        // Tilt it back around the X axis by angle 32.
        t = scaled_y;
        cos_ptr = &gCosineTable[32];
        t = t * (*cos_ptr / 0x40);
        rot_y = (t - (gSineTable[32] / 0x40) * rot_z) / 0x100;
        pt.y = rot_y;
        pt.z = ((rot_z * (*cos_ptr / 0x40)) + (scaled_y * (gSineTable[32] / 0x40))) / 0x100;

        // Place it around the object, mirrored if the object faces left.
        if (obj->flags & POINT1_OBJ_MIRRORED)
        {
            t = obj->posX;
            offset = rot_x;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = t - offset;
        }
        else
        {
            t = obj->posX;
            offset = rot_x;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = t + offset;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(cursor, row_count, pt.x, pt.y, pt.z << 14, 0, 0);

        // The first copy uses the sprite's own OAM rows, the rest take free ones.
        if (!cursor_taken)
        {
            pt.oam = gModelCtx->oamCur;
            cursor_taken = 1;
        }
    }
    if (cursor_taken)
    {
        gModelCtx->oamCur = pt.oam;
    }
    zoom += zoom_speed;
    zoom_speed = (zoom_speed * 4) / 5;
    shrink += shrink_speed;
    shrink_speed++;
    sprite->unkC = ((obj->flags & 0x80) ? -shrink : shrink) / 8 << 8;
    sprite->unk4 = 0x100 - shrink;
    sprite->unk6 = 0x100 - shrink;
    words = obj->data;
    *words++ = zoom;
    *words++ = zoom_speed;
    *words++ = shrink;
    *words = shrink_speed;
}

/* Draws a five-point model that spins while it zooms in or out: each point is scaled by scale, turned
   by spin and tilted by a fixed angle, then placed at the object's position as an OAM point. The
   zoom and spin state advances each frame and is written back to obj->data; the record's size fields
   follow the growing size. */
void obj_zoom_spin5_size200_84cc(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    register s32 scale asm("r10");
    s32 scaleSpeed;
    s32 size;
    s32 counter;
    s32 spin;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    u32 *cursor;
    s16 *sinTable;
    s16 *cosp;
    s16 *sinp;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 rz;
    s32 t;
    s32 pos;

    cursor = obj->data;
    scale = *cursor++;
    scaleSpeed = *cursor++;
    size = *cursor++;
    counter = *cursor++;
    spin = *cursor++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (piece = 0; piece < 5; piece++)
    {
        srcX = *cursor++;
        pt.x = srcX;
        pt.y = *cursor++;
        pt.z = *cursor++;
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;
        rz = sz;
        cosp = &gCosineTable[spin & 0xFF];
        rz = rz * (*cosp / 0x40);
        sinTable = gSineTable;
        sinp = sinTable + (spin & 0xFF);
        rz = (rz - (*sinp / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosp / 0x40) + (*sinp / 0x40) * sz) / 0x100;
        pt.x = rx;
        t = sy;
        t = t * (gCosineTable[32] / 0x40);
        pt.y = (t - (sinTable[32] / 0x40) * rz) / 0x100;
        pt.z = ((rz * (gCosineTable[32] / 0x40)) + ((sinTable[32] / 0x40) * sy)) / 0x100;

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
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 3) / 4;
    size += counter;
    counter++;
    spin += 6;
    rec->unkC = ((obj->flags & 0x80) ? -size : size) / 8 << 8;
    rec->unk4 = 0x200 - size;
    rec->unk6 = 0x200 - size;
    cursor = obj->data;
    *cursor++ = scale;
    *cursor++ = scaleSpeed;
    *cursor++ = size;
    *cursor++ = counter;
    *cursor = spin;
}

// Zoom burst at 6 model points: the scale grows by scaleSpeed each frame while the speed
// decays to 4/5 of itself, the points spin around the vertical axis and tip over, and the
// sprite shrinks once the tenth frame has passed.
void obj_zoom_spin6_shrink_8754(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 scaleSpeed;
    s32 spriteScale;
    s32 spin;
    s32 counter;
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
    s32 rz;
    s32 t;
    s32 pos;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    spriteScale = *state++;
    spin = *state++;
    counter = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    /* each piece: its offset (x, y, z) follows the state words */
    for (piece = 0; piece < 6; piece++)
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
        rz = sz;
        cosp = &gCosineTable[spin & 0xFF];
        rz = rz * (*cosp / 0x40);
        sinTable = gSineTable;
        sinp = sinTable + (spin & 0xFF);
        rz = (rz - (*sinp / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosp / 0x40) + (*sinp / 0x40) * sz) / 0x100;
        pt.x = rx;
        /* tip over an eighth of a turn around the x axis */
        t = sy;
        t = t * (gCosineTable[32] / 0x40);
        pt.y = (t - (sinTable[32] / 0x40) * rz) / 0x100;
        pt.z = ((rz * (gCosineTable[32] / 0x40)) + ((sinTable[32] / 0x40) * sy)) / 0x100;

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
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 4) / 5;
    spin += 6;
    rec->unk4 = spriteScale;
    rec->unk6 = spriteScale;
    counter++;
    if (counter > 10)
    {
        spriteScale -= 0x20;
    }
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state++ = spriteScale;
    *state++ = spin;
    *state = counter;
}

// Zoom-spin effect: draws the sprite at the 6 model points, each turned by the spin angle (which grows every
// frame) and tilted back by a fixed angle; the zoom eases out, and after 10 frames the sprite shrinks.
// State words: zoom, zoom_speed, size, spin, counter.
void obj_zoom_spin6_shrink_89c0(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 zoom;
    s32 zoom_speed;
    s32 size;
    s32 spin;
    s32 counter;
    struct PartObj *sprite;
    u32 row_count;
    u32 cursor_taken;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    u32 *words;
    s16 *sin_table;
    s16 *cos_p;
    s16 *sin_p;
    s32 vx;
    s32 x;
    s32 y;
    s32 z;
    s32 rot_x;
    s32 rot_z;
    s32 t;
    s32 dx;

    words = obj->data;
    zoom = *words++;
    zoom_speed = *words++;
    size = *words++;
    spin = *words++;
    counter = *words++;
    sprite = obj->rec;
    pt.oam = sprite->model;
    row_count = block_flag_byte(sprite);
    cursor_taken = 0;
    oam_list_rows_b(pt.oam, row_count);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.oam;
    for (i = 0; i < 6; i++)
    {
        vx = *words++;
        pt.x = vx;
        pt.y = *words++;
        pt.z = *words++;
        x = (vx * zoom) / 0x100;
        pt.x = x;
        y = (pt.y * zoom) / 0x100;
        pt.y = y;
        z = (pt.z * zoom) / 0x100;
        pt.z = z;
        rot_z = z;
        cos_p = &gCosineTable[spin & 0xFF];
        rot_z = rot_z * (*cos_p / 0x40);
        sin_table = gSineTable;
        sin_p = sin_table + (spin & 0xFF);
        rot_z = (rot_z - (*sin_p / 0x40) * x) / 0x100;
        pt.z = rot_z;
        rot_x = (x * (*cos_p / 0x40) + (*sin_p / 0x40) * z) / 0x100;
        pt.x = rot_x;
        t = y;
        t = t * (gCosineTable[32] / 0x40);
        pt.y = (t - (sin_table[32] / 0x40) * rot_z) / 0x100;
        pt.z = ((rot_z * (gCosineTable[32] / 0x40)) + ((sin_table[32] / 0x40) * y)) / 0x100;

        // Place it around the object, mirrored if the object faces left.
        if (obj->flags & POINT1_OBJ_MIRRORED)
        {
            t = obj->posX;
            dx = rot_x;
            if (dx < 0)
            {
                dx += 0xFF;
            }
            dx >>= 8;
            pt.x = t - dx;
        }
        else
        {
            t = obj->posX;
            dx = rot_x;
            if (dx < 0)
            {
                dx += 0xFF;
            }
            dx >>= 8;
            pt.x = t + dx;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(cursor, row_count, pt.x, pt.y, pt.z << 14, 0, 0);

        // The first copy uses the sprite's own OAM rows, the rest take free ones.
        if (!cursor_taken)
        {
            pt.oam = gModelCtx->oamCur;
            cursor_taken = 1;
        }
    }
    if (cursor_taken)
    {
        gModelCtx->oamCur = pt.oam;
    }

    zoom += zoom_speed;
    zoom_speed = (zoom_speed * 7) / 8;
    spin += 6;
    sprite->unk4 = size;
    sprite->unk6 = size;
    counter++;
    if (counter > 10)
    {
        size -= 0x20;
    }
    words = obj->data;
    *words++ = zoom;
    *words++ = zoom_speed;
    *words++ = size;
    *words++ = spin;
    *words = counter;
}

// Zoom and spin burst at 6 model points: the zoom grows while its speed decays, the sprite spins,
// and after 10 frames it starts to shrink.
void obj_zoom_spin6_shrink_8c30(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 zoom;
    s32 zoom_speed;
    s32 size;
    s32 spin;
    s32 frame;
    struct PartObj *sprite;
    u32 row_count;
    u32 cursor_taken;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    u32 *words;
    s16 *sin_table;
    s16 *cos_ptr;
    s16 *sin_ptr;
    s32 src_x;
    s32 scaled_x;
    s32 scaled_y;
    s32 scaled_z;
    s32 rot_x;
    s32 rot_z;
    s32 t;
    s32 offset;

    words = obj->data;
    zoom = *words++;
    zoom_speed = *words++;
    size = *words++;
    spin = *words++;
    frame = *words++;
    sprite = obj->rec;
    pt.oam = sprite->model;
    row_count = block_flag_byte(sprite);
    cursor_taken = 0;
    oam_list_rows_b(pt.oam, row_count);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.oam;
    for (i = 0; i < 6; i++)
    {
        src_x = *words++;
        pt.x = src_x;
        pt.y = *words++;
        pt.z = *words++;

        // Scale the point by the zoom (8.8 fixed point).
        scaled_x = (src_x * zoom) / 0x100;
        pt.x = scaled_x;
        scaled_y = (pt.y * zoom) / 0x100;
        pt.y = scaled_y;
        scaled_z = (pt.z * zoom) / 0x100;
        pt.z = scaled_z;

        // Turn it around the Y axis by the spin angle, then tilt it back by angle 32.
        rot_z = scaled_z;
        cos_ptr = &gCosineTable[spin & 0xFF];
        rot_z = rot_z * (*cos_ptr / 0x40);
        sin_table = gSineTable;
        sin_ptr = sin_table + (spin & 0xFF);
        rot_z = (rot_z - (*sin_ptr / 0x40) * scaled_x) / 0x100;
        pt.z = rot_z;
        rot_x = (scaled_x * (*cos_ptr / 0x40) + (*sin_ptr / 0x40) * scaled_z) / 0x100;
        pt.x = rot_x;
        t = scaled_y;
        t = t * (gCosineTable[32] / 0x40);
        pt.y = (t - (sin_table[32] / 0x40) * rot_z) / 0x100;
        pt.z = ((rot_z * (gCosineTable[32] / 0x40)) + ((sin_table[32] / 0x40) * scaled_y)) / 0x100;

        // Place it around the object, mirrored if the object faces left.
        if (obj->flags & POINT1_OBJ_MIRRORED)
        {
            t = obj->posX;
            offset = rot_x;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = t - offset;
        }
        else
        {
            t = obj->posX;
            offset = rot_x;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = t + offset;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(cursor, row_count, pt.x, pt.y, pt.z << 14, 0, 0);

        // The first copy uses the sprite's own OAM rows, the rest take free ones.
        if (!cursor_taken)
        {
            pt.oam = gModelCtx->oamCur;
            cursor_taken = 1;
        }
    }
    if (cursor_taken)
    {
        gModelCtx->oamCur = pt.oam;
    }
    zoom += zoom_speed;
    zoom_speed = (zoom_speed * 10) / 11;
    spin += 6;
    sprite->unk4 = size;
    sprite->unk6 = size;
    frame++;
    if (frame > 10)
    {
        size -= 0x20;
    }
    words = obj->data;
    *words++ = zoom;
    *words++ = zoom_speed;
    *words++ = size;
    *words++ = spin;
    *words = frame;
}

// Zoom burst at 6 model points: each frame the scale grows by its speed and the speed falls
// to 16/17 of itself, the points spin around the vertical axis and tip over an eighth of a turn,
// and after 20 frames the sprite shrinks by 0x20 a frame.
void obj_zoom_spin6_shrink_8ea0(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 scaleSpeed;
    s32 spriteScale;
    s32 spin;
    s32 frames;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    u32 *words;
    s16 *sineTable;
    s16 *cosPtr;
    s16 *sinPtr;
    s32 pointX;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 rotX;
    s32 rotZ;
    s32 tmp;
    s32 offset;

    words = obj->data;
    scale = *words++;
    scaleSpeed = *words++;
    spriteScale = *words++;
    spin = *words++;
    frames = *words++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    /* each point: its offset (x, y, z) follows the header words */
    for (i = 0; i < 6; i++)
    {
        pointX = *words++;
        pt.x = pointX;
        pt.y = *words++;
        pt.z = *words++;
        scaledX = (pointX * scale) / 0x100;
        pt.x = scaledX;
        scaledY = (pt.y * scale) / 0x100;
        pt.y = scaledY;
        scaledZ = (pt.z * scale) / 0x100;
        pt.z = scaledZ;
        /* spin around the vertical axis */
        rotZ = scaledZ;
        cosPtr = &gCosineTable[spin & 0xFF];
        rotZ = rotZ * (*cosPtr / 0x40);
        sineTable = gSineTable;
        sinPtr = sineTable + (spin & 0xFF);
        rotZ = (rotZ - (*sinPtr / 0x40) * scaledX) / 0x100;
        pt.z = rotZ;
        rotX = (scaledX * (*cosPtr / 0x40) + (*sinPtr / 0x40) * scaledZ) / 0x100;
        pt.x = rotX;
        /* tip over an eighth of a turn (table index 32) around the x axis */
        tmp = scaledY;
        tmp = tmp * (gCosineTable[32] / 0x40);
        pt.y = (tmp - (sineTable[32] / 0x40) * rotZ) / 0x100;
        pt.z = ((rotZ * (gCosineTable[32] / 0x40)) + ((sineTable[32] / 0x40) * scaledY)) / 0x100;

        /* mirrored when the object faces left */
        if (obj->flags & POINT1_OBJ_MIRRORED)
        {
            tmp = obj->posX;
            offset = rotX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = tmp - offset;
        }
        else
        {
            tmp = obj->posX;
            offset = rotX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = tmp + offset;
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
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 16) / 17;
    spin += 3;
    rec->unk4 = spriteScale;
    rec->unk6 = spriteScale;
    frames++;
    if (frames > 20)
    {
        spriteScale -= 0x20;
    }
    words = obj->data;
    *words++ = scale;
    *words++ = scaleSpeed;
    *words++ = spriteScale;
    *words++ = spin;
    *words = frames;
}

// Six-point object that grows and falls: each point is zoomed (8.8 fixed point), tilted by the
// fixed table angle 12, shifted by the x offset and the fall height and drawn at the object
// (mirrored when flags bit 7 is set). Every frame the zoom grows by 2.0, gravity speeds up the
// fall, and the record's size (0xA0 - shrink) shrinks ever faster.
void obj_zoom_fixed6_accel_910c(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *words;
    s32 zoom;
    s32 shrink;
    s32 shrinkSpeed;
    s32 offsetX;
    s32 fallY;
    s32 fallVel;
    struct PartObj *rec;
    u32 oamFlags;
    u32 modelSaved;
    s32 pointsLeft;
    s32 *pY;
    s32 *pZ;
    struct OamNode **pModel;
    s32 px;
    s32 py;
    s32 pz;
    s32 zx;
    s32 zy;
    s32 zz;
    s32 tiltY;
    s32 tiltZ;
    s32 shiftedX;
    s32 pos;
    s32 t;
    s32 size;

    // State: six words in obj->data, followed by the points.
    words = obj->data;
    zoom = *words++;
    shrink = *words++;
    shrinkSpeed = *words++;
    offsetX = *words++;
    fallY = *words++;
    fallVel = *words++;
    rec = obj->rec;
    pt.oam = rec->model;
    oamFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, oamFlags);
    pY = &pt.y;
    pZ = &pt.z;
    pModel = &pt.oam;
    pointsLeft = 5;
    for (;;)
    {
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
        tiltZ = (zz * (gCosineTable[12] / 0x40) + zy * (gSineTable[12] / 0x40)) / 0x100;
        pt.z = tiltZ;
        // Shift it and let it fall.
        shiftedX = zx + offsetX;
        pt.x = shiftedX;
        pt.y = tiltY + fallY;
        if (obj->flags & 0x80)
        {
            t = obj->posX;
            pos = shiftedX;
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
            pos = shiftedX;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t + pos;
        }
        t = obj->posY;
        pos = pt.y;
        if (pos < 0)
        {
            pos += 0xFF;
        }
        pos >>= 8;
        pt.y = t + pos;
        t = obj->posZ;
        pos = pt.z;
        if (pos < 0)
        {
            pos += 0xFF;
        }
        pos >>= 8;
        pt.z = t + pos;
        offset_words_camera(&pt.x, pY, pZ, 0);
        oam_place_points(pModel, oamFlags, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved)
        {
            pt.oam = gModelCtx->oamCur;
            modelSaved = 1;
        }
        pointsLeft--;
        if (pointsLeft < 0)
        {
            break;
        }
    }
    if (modelSaved)
    {
        gModelCtx->oamCur = pt.oam;
    }
    zoom += 0x200;
    fallY += fallVel;
    fallVel += 0x60; // gravity
    shrink += shrinkSpeed;
    shrinkSpeed++;
    size = 0xA0 - shrink;
    rec->unk4 = size;
    rec->unk6 = size;
    words = obj->data;
    *words++ = zoom;
    *words++ = shrink;
    *words++ = shrinkSpeed;
    *words++ = offsetX;
    *words++ = fallY;
    *words = fallVel;
}

// Ten-point object that grows and falls: each point is zoomed (8.8 fixed point), tilted by the
// fixed table angle 12, lowered by the fall height and drawn at the object (mirrored when flags
// bit 7 is set). Every frame the zoom grows by 4.0, gravity speeds up the fall, and the record's
// size (0x140 - shrink) shrinks ever faster.
void obj_zoom_fixed10_accel_9304(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 zoom;
    s32 shrink;
    s32 shrinkSpeed;
    s32 fallY;
    s32 fallVel;
    struct PartObj *rec;
    u32 *words;
    u32 oamFlags;
    u32 modelSaved;
    s32 i;
    s32 *pY;
    s32 *pZ;
    struct OamNode **pModel;
    s32 px;
    s32 py;
    s32 pz;
    s32 zx;
    s32 zy;
    s32 zz;
    s32 tiltY;
    s32 tiltZ;
    s32 t;
    s32 pos;

    // State: five words in obj->data, followed by the points.
    words = obj->data;
    zoom = *words++;
    shrink = *words++;
    shrinkSpeed = *words++;
    fallY = *words++;
    fallVel = *words++;
    rec = obj->rec;
    pt.oam = rec->model;
    oamFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, oamFlags);
    pY = &pt.y;
    pZ = &pt.z;
    pModel = &pt.oam;
    for (i = 0; i < 10; i++)
    {
        // The point's offset from the object.
        px = *words++;
        pt.x = px;
        py = *words++;
        pt.y = py;
        pz = *words++;
        pt.z = pz;
        // Zoom it.
        zx = (px * zoom) / 0x100;
        pt.x = zx;
        zy = (py * zoom) / 0x100;
        pt.y = zy;
        zz = (pz * zoom) / 0x100;
        pt.z = zz;
        // Tilt it.
        t = zy;
        t = t * (gCosineTable[12] / 0x40);
        tiltY = (t - (gSineTable[12] / 0x40) * zz) / 0x100;
        pt.y = tiltY;
        tiltZ = (zz * (gCosineTable[12] / 0x40) + zy * (gSineTable[12] / 0x40)) / 0x100;
        pt.z = tiltZ;
        // Let it fall.
        pt.y = tiltY + fallY;

        if (obj->flags & 0x80)
        {
            t = obj->posX;
            pos = zx;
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
            pos = zx;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t + pos;
        }
        t = obj->posY;
        pos = pt.y;
        if (pos < 0)
        {
            pos += 0xFF;
        }
        pos >>= 8;
        pt.y = t + pos;
        t = obj->posZ;
        pos = pt.z;
        if (pos < 0)
        {
            pos += 0xFF;
        }
        pos >>= 8;
        pt.z = t + pos;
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
    zoom += 0x400;
    fallY += fallVel;
    fallVel += 0x60; // gravity
    shrink += shrinkSpeed;
    shrinkSpeed++;
    rec->unk4 = 0x140 - shrink;
    rec->unk6 = 0x140 - shrink;
    words = obj->data;
    *words++ = zoom;
    *words++ = shrink;
    *words++ = shrinkSpeed;
    *words++ = fallY;
    *words = fallVel;
}
