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
 * Angles: 0x100 to a full turn.
 *
 * There are 308 of these effects. Each has a step fx_x, a function spawn_fx_x that starts it (in
 * gEffectRoutineTable) and a start state gFxXStart. Their names say what is drawn, how many pieces of it and how
 * they move. The arrangements of the pieces:
 *   pair    two pieces, left and right
 *   ring    lies on the ground, seen from above
 *   circle  faces the viewer
 *   hoop    is seen from the side
 *   ball    tumbles around all axes
 *   spray   flies out in arcs
 * Numbers such as 125 are the size in percent; _flip is the same with its sprite mirrored like its owner. */

/* The sprites of the effects: the first group belongs to the heroes and their hits, the second to the enemies. */
enum FxSprite
{
    FX_SPRITE_STAR_RISE = 0x207C,
    FX_SPRITE_STAR = 0x207D,
    FX_SPRITE_STAR_LARGE = 0x207E,
    FX_SPRITE_STAR_SMEAR = 0x207F,
    FX_SPRITE_PUFF = 0x2080,
    FX_SPRITE_ICE = 0x208E,
    FX_SPRITE_FLAME_WISP = 0x2092,
    FX_SPRITE_HIT_BLUE = 0x20A7,
    FX_SPRITE_HIT_GOLD = 0x20A8,
    FX_SPRITE_HIT_WHITE = 0x20A9,
    FX_SPRITE_HIT_YELLOW = 0x20AA,
    FX_SPRITE_GREEN_SMOKE = 0x20AB,
    FX_SPRITE_DROPS = 0x20AC,
    FX_SPRITE_SHOCK = 0x20AE,
    FX_SPRITE_EXPLOSION = 0x20AF,
    FX_SPRITE_LIGHTNING = 0x20B0,
    FX_SPRITE_GOLD_FLASH = 0x20B3,
    FX_SPRITE_GLINT = 0x20B4,
    FX_SPRITE_SWIRL = 0x20B5,
    FX_SPRITE_SPLASH = 0x20B6,
    FX_SPRITE_SPIKED_RING = 0x20B7,
    FX_SPRITE_ORANGE_RAYS = 0x20B8,
    FX_SPRITE_CYAN_RAYS = 0x20B9,
    FX_SPRITE_GOOMBA = 0x4002,
    FX_SPRITE_SPINY = 0x400B,
    FX_SPRITE_WIGGLER = 0x400C,
    FX_SPRITE_CROSS_FLASH = 0x4027,
    FX_SPRITE_BLUE_ORB = 0x402B,
    FX_SPRITE_CROWN = 0x403F,
    FX_SPRITE_FIRE_BURST = 0x4040,
    FX_SPRITE_MACE = 0x4043,
    FX_SPRITE_RED_STAR = 0x404D,
    FX_SPRITE_WING = 0x4079,
    FX_SPRITE_BEANIE_FLAT = 0x40AA,
    FX_SPRITE_HAMMER = 0x40AC,
    FX_SPRITE_GOLD_HAMMER = 0x40AD,
    FX_SPRITE_CLUB = 0x40AF,
    FX_SPRITE_BEANIE = 0x40B0,
    FX_SPRITE_BAT = 0x40C4,
    FX_SPRITE_RED_OHO_JEE = 0x40C6,
    FX_SPRITE_BLUE_OHO_JEE = 0x40C8,
    FX_SPRITE_PINK_ORB = 0x40D3,
    FX_SPRITE_SAND_BALL = 0x40DC,
    FX_SPRITE_FIREBALL_2 = 0x40E0,
    FX_SPRITE_PURPLE_FIREBALL = 0x40E1,
    FX_SPRITE_FIREBALL_1 = 0x40E6,
    FX_SPRITE_HEART = 0x40F4,
    FX_SPRITE_WAND = 0x4110,
    FX_SPRITE_SMOKE = 0x4159,
    FX_SPRITE_DARK_SMOKE = 0x415A,
    FX_SPRITE_DUST = 0x415B,
    FX_SPRITE_PINK_SMOKE = 0x415C,
    FX_SPRITE_LILAC_SMOKE = 0x415D,
    FX_SPRITE_SMALL_FLAME = 0x415E,
    FX_SPRITE_FLAME = 0x415F,
    FX_SPRITE_BIG_STAR = 0x4164,
    FX_SPRITE_SMALL_STAR = 0x4165,
    FX_SPRITE_BIG_STAR_2 = 0x4167,
    FX_SPRITE_STAR_CLUSTER = 0x4168,
    FX_SPRITE_WHITE_DISC = 0x4169,
    FX_SPRITE_WHITE_DISC_2 = 0x416A,
    FX_SPRITE_SUNBURST = 0x416B,
    FX_SPRITE_LEAF = 0x416C,
    FX_SPRITE_COIN = 0x416D,
    FX_SPRITE_BLUE_COIN = 0x416E,
    FX_SPRITE_ROCK_CHIP = 0x4172,
    FX_SPRITE_ROCK = 0x4173,
    FX_SPRITE_ORB = 0x4174,
    FX_SPRITE_SPECK = 0x4175,
    FX_SPRITE_BROWN_SPECK = 0x4176,
    FX_SPRITE_WHITE_SPECK = 0x4177,
    FX_SPRITE_LIGHT_BALL_1 = 0x4178,
    FX_SPRITE_LIGHT_BALL_2 = 0x4179,
    FX_SPRITE_LIGHT_BALL_3 = 0x417A,
    FX_SPRITE_GREEN_SPLINTER = 0x417C,
    FX_SPRITE_PURPLE_SPLINTER = 0x417D,
    FX_SPRITE_GLINT_SMALL = 0x4182,
    FX_SPRITE_BUBBLE = 0x4183,
    FX_SPRITE_SANDOON = 0x4184
};

#define MODEL_COS(angle) (gCosineTable[(angle) & 0xFF] / 0x40)
#define MODEL_SIN(angle) (gSineTable[(angle) & 0xFF] / 0x40)

/* Before the first point: finds the part count of the sprite's picture and its rows in the OAM list. */
#define MODEL_BEGIN(oam, partCount, oamTaken, sprite) \
    {                                                 \
        oam = sprite->oamNodes;                       \
        partCount = block_flag_byte(sprite);          \
        oamTaken = 0;                                 \
        oam_nodes_copy(oam, partCount);               \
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
    map_point_to_screen(x, y, z, 0);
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

/* The sprite of all points gets the same width and height. */
#define MODEL_SIZE_SPRITE(sprite, size) \
    {                                   \
        sprite->scaleX = size;          \
        sprite->scaleY = size;          \
    }

/* Turns the sprite, the other way when the object faces left. */
#define MODEL_TURN_SPRITE(obj, sprite, turn) sprite->rotation = (obj->mirrored ? -turn : turn) << 8

/* The same for an angle in finer steps. */
#define MODEL_TURN_SPRITE_BY(obj, sprite, turn, steps) \
    sprite->rotation = (obj->mirrored ? -turn : turn) / steps << 8

/* A piece that has landed jumps up again. `rebound` is the speed of the next jump in pixels a frame; it gets
 * weaker by `loss`, until the piece lies still at 0. */
#define MODEL_REBOUND(speedY, rebound, loss) \
    {                                        \
        rebound += loss;                     \
        if (rebound > 0)                     \
            rebound = 0;                     \
        speedY = rebound << 8;               \
    }

#endif // GUARD_EFFECT_POINT_MODEL_H
