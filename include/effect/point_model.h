#ifndef GUARD_EFFECT_POINT_MODEL_H
#define GUARD_EFFECT_POINT_MODEL_H

#include "global.h"
#include "globals.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "struct/obj_list_head.h"
#include "struct/point_model.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"

/* The steps that all point models share. A model is a list of points (x, y and z, 8.8 fixed point) in
 * the object's data, behind the words of its state. Each point is read, scaled, turned and moved to
 * the object's position, and the sprite of the object's part is drawn there.
 * Angles: 0x100 to a full turn. */

#define MODEL_COS(angle) (gCosineTable[(angle) & 0xFF] / 0x40)
#define MODEL_SIN(angle) (gSineTable[(angle) & 0xFF] / 0x40)

/* Before the first point: finds the part count of the sprite's picture and its rows in the OAM list. */
#define MODEL_BEGIN(oam, partCount, oamTaken, sprite) \
    {                                                 \
        oam = sprite->oamNodes;                       \
        partCount = block_flag_byte(sprite);          \
        oamTaken = 0;                                 \
        oam_list_rows_b(oam, partCount);              \
    }

/* Reads the next point of the model. */
#define MODEL_READ_POINT(x, y, z, data) \
    {                                   \
        x = *data++;                    \
        y = *data++;                    \
        z = *data++;                    \
    }

/* Scales a point; 0x100 leaves it as it is. */
#define MODEL_SCALE(x, y, z, scale) \
    {                               \
        x = x * (scale) / 0x100;    \
        y = y * (scale) / 0x100;    \
        z = z * (scale) / 0x100;    \
    }

/* Rotates (a, b), two coordinates of a point, around the origin. */
#define MODEL_ROTATE(a, b, angle)                                     \
    {                                                                 \
        s32 oldA = a;                                                 \
                                                                      \
        a = (oldA * MODEL_COS(angle) - MODEL_SIN(angle) * b) / 0x100; \
        b = (b * MODEL_COS(angle) + MODEL_SIN(angle) * oldA) / 0x100; \
    }

/* Moves a point from the object's position in the world to the screen. */
static inline void model_point_to_screen(s32 *x, s32 *y, s32 *z)
{
    offset_words_camera(x, y, z, 0);
}

/* Moves a point to the object, mirrored when the object faces left, and from there to the screen. */
#define MODEL_PLACE(x, y, z, obj)          \
    {                                      \
        if (obj->mirrored)                 \
            x = obj->x - x / 0x100;        \
        else                               \
            x = obj->x + x / 0x100;        \
        y = obj->y + y / 0x100;            \
        z = obj->z + z / 0x100;            \
        model_point_to_screen(&x, &y, &z); \
    }

/* The same for an object that never faces left. */
#define MODEL_PLACE_STRAIGHT(x, y, z, obj) \
    {                                      \
        x = obj->x + x / 0x100;            \
        y = obj->y + y / 0x100;            \
        z = obj->z + z / 0x100;            \
        model_point_to_screen(&x, &y, &z); \
    }

/* Draws the sprite at a point on the screen. The first one uses the rows of the sprite itself, the others
 * take the next free ones of the OAM list. */
#define MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z)     \
    {                                                           \
        oam_place_points(&oam, partCount, x, y, z << 14, 0, 0); \
        if (!oamTaken)                                          \
        {                                                       \
            oam = gModelCtx->oamCur;                            \
            oamTaken = 1;                                       \
        }                                                       \
    }

/* Keeps the OAM rows that the points have taken. */
#define MODEL_END(oam, oamTaken)     \
    {                                \
        if (oamTaken)                \
            gModelCtx->oamCur = oam; \
    }

#define MODEL_DRAW_PLACED(obj, sprite, data, count, turn, PLACE) \
    {                                                            \
        s32 x, y, z;                                             \
        struct OamNode *oam;                                     \
        u32 partCount;                                           \
        u32 oamTaken;                                            \
        s32 i;                                                   \
                                                                 \
        MODEL_BEGIN(oam, partCount, oamTaken, sprite);           \
        for (i = 0; i < (count); i++)                            \
        {                                                        \
            MODEL_READ_POINT(x, y, z, data);                     \
            turn;                                                \
            PLACE(x, y, z, obj);                                 \
            MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z); \
        }                                                        \
        MODEL_END(oam, oamTaken);                                \
    }

/* Draws a model of `count` points. `turn` are the statements that scale, turn and move a point (x, y, z)
 * before it is placed at the object. */
#define MODEL_DRAW(obj, sprite, data, count, turn) \
    MODEL_DRAW_PLACED(obj, sprite, data, count, turn, MODEL_PLACE)

/* The same for an object that never faces left. */
#define MODEL_DRAW_STRAIGHT(obj, sprite, data, count, turn) \
    MODEL_DRAW_PLACED(obj, sprite, data, count, turn, MODEL_PLACE_STRAIGHT)

/* Draws a model of one point that is only moved by (offX, offY), not turned or scaled. */
#define MODEL_DRAW_ONE_AT(obj, sprite, data, offX, offY) \
    MODEL_DRAW(obj, sprite, data, 1, {                   \
        x += (offX);                                     \
        y += (offY);                                     \
    })
#define MODEL_DRAW_ONE(obj, sprite, data) MODEL_DRAW_ONE_AT(obj, sprite, data, 0, 0)

#endif // GUARD_EFFECT_POINT_MODEL_H
