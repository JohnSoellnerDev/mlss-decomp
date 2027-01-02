#ifndef GUARD_EFFECT_POINT_MODEL_H
#define GUARD_EFFECT_POINT_MODEL_H

#include "global.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "system/ram_routines.h"
#include "struct/obj_list_head.h"
#include "struct/point_model.h"
#include "struct/sprite.h"

/* The steps that all point models share. A model is a list of points (x, y and z, 8.8 fixed point) in
 * the object's data, behind the words of its state. Each point is read, scaled, turned and moved to
 * the object's position, and the sprite of the object's part is drawn there.
 *
 * Coordinates: x goes to the right, y down and z away from the viewer. There is no perspective: z moves
 * nothing on the screen, it only decides what is drawn in front. point_model_spawn puts the points on a
 * circle of radius 1 on the ground (y = 0), so a zoom is the radius of the model in 8.8 pixels.
 * Angles: 0x100 to a full turn. MODEL_ROTATE turns the model around the axis that is not named:
 *   z, x    around the upright axis: a ring on the ground spins
 *   y, z    tips it: at 0 a ring is seen from the edge, at 64 (90 degrees) it faces the viewer
 *   x, y    turns it on the screen like a wheel
 * Words of obj->data: the state first, in the order in which the step reads it, then x, y and z of each
 * point. The step writes only the state back. An effect runs for as many frames as its start function says,
 * or with 0 until the animation of its sprite is over.
 *
 * There are 308 of these effects. Each has a step (fx_white_disc_grow), which draws the model where its
 * state says and moves the state on by a frame, a function in gEffectRoutineTable that starts it
 * (spawn_fx_white_disc_grow) in its start state. The state is the locals that are
 * read from obj->data; sizes, zooms and offsets in it are 8.8 fixed point, too. The names say what is
 * drawn, how many pieces of it and how they move. The arrangements of the pieces:
 *   pair    two pieces, left and right
 *   ring    lies on the ground, seen from above
 *   circle  faces the viewer
 *   hoop    is seen from the side
 *   ball    tumbles around all axes
 *   spray   flies out in arcs
 * Numbers such as 125 are the size in percent; _flip is the same with its sprite mirrored like its owner. */

/* The sprites of the effects: the first group belongs to the heroes and their hits, the second to the
 * enemies. */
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

    FX_SPRITE_POPPLE_FLAT = 0x40AA,
    FX_SPRITE_HAMMER = 0x40AC,
    FX_SPRITE_GOLD_HAMMER = 0x40AD,
    FX_SPRITE_POPPLE_BAG = 0x40AF,
    FX_SPRITE_POPPLE = 0x40B0,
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

/* The steps of the effects. They were macros: all 308 effects have them, the same each time, and when they are
 * functions that the compiler copies in, no effect matches (docs/matching.md). Their names are ours. */

/* Before the first point: finds how many parts the sprite's picture has, and their rows in the OAM list */
#define MODEL_BEGIN(oam, partCount, oamTaken, sprite) \
    oam = sprite->oamNodes;                           \
    partCount = sprite_count_parts(sprite);           \
    oamTaken = 0;                                     \
    oam_nodes_copy(oam, partCount)

/* Makes the model bigger or smaller; 0x100 leaves it as it is */
#define MODEL_SCALE(x, y, z, scale) \
    x = x * (scale) / 256;          \
    y = y * (scale) / 256;          \
    z = z * (scale) / 256

/* Turns the model around one axis; `a` and `b` are the coordinates of the other two */
#define MODEL_ROTATE(a, b, angle)                                                                       \
    {                                                                                                   \
        s32 oldA = a;                                                                                   \
                                                                                                        \
        a = (oldA * (gCosineTable[(angle) & 0xFF] / 64) - b * (gSineTable[(angle) & 0xFF] / 64)) / 256; \
        b = (b * (gCosineTable[(angle) & 0xFF] / 64) + oldA * (gSineTable[(angle) & 0xFF] / 64)) / 256; \
    }

/* Moves a point to its owner and from there to the screen. The model is mirrored when the owner faces left. */
#define MODEL_PLACE(x, y, z, obj) \
    if (obj->mirrored)            \
        x = obj->x - x / 256;     \
    else                          \
        x = obj->x + x / 256;     \
                                  \
    y = obj->y + y / 256;         \
    z = obj->z + z / 256;         \
    map_point_to_screen(&x, &y, &z, 0)

/* Draws the sprite at a point of the screen. The first point uses the sprite's own rows of the OAM list, the
 * others the next free ones. */
#define MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z) \
    oam_rows_draw(&oam, partCount, x, y, z << 14, 0, 0);    \
    if (!oamTaken)                                          \
    {                                                       \
        oam = gActiveObjList->oamCur;                       \
        oamTaken = 1;                                       \
    }

/* After the last point: keeps the rows that the points have taken */
#define MODEL_END(oam, oamTaken) \
    if (oamTaken)                \
    gActiveObjList->oamCur = oam

#endif /* GUARD_EFFECT_POINT_MODEL_H */
