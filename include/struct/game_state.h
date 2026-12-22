#ifndef GUARD_STRUCT_GAME_STATE_H
#define GUARD_STRUCT_GAME_STATE_H

#include "global.h"
#include "struct/task.h"
#include "struct/tile_ring.h"
#include "struct/vec.h"

struct DigitCounter;
struct IrisObj;
struct SlideSprite;
struct SlideBanner;
struct TransObj;
struct TransStep;

enum GameStateFlags
{
    GAME_FLAG_JUMP_KEYS = 1,  /* A and B make the heroes jump */
    GAME_FLAG_BLEND = 2,      /* BG2 blended over the scene */
    GAME_FLAG_BG0 = 4,        /* BG0 is a third layer; without it the backdrop has a colour per line */
    GAME_FLAG_LIGHT_KEYS = 8, /* the D-pad moves the light */
    GAME_FLAG_STOPPED = 0x10, /* the heroes stand still and nothing hurts them */
    GAME_FLAG_MODE_6 = 0x20,  /* game modes above 5: all levels in a row */
};

/* The second transition scene (scene_init_display builds it, scene_teardown tears it down). Positions
 * and scrolls are 24.8 fixed point. */
struct GameState
{
    struct Task task;
    struct TileRing tileBufs[3]; /* BG1 (hero A's ground), BG3 (hero B's ground), BG0 */
    s32 bg1OffsetX;              /* added to the camera's scroll */
    s32 bg1OffsetY;
    s32 bg3OffsetX;              /* BG0 scrolls at a quarter of it */
    s32 bg3OffsetY;
    struct TransObj *objects[256]; /* NULL where free; the heroes are the first two */
    struct TransObj *heroA;
    struct TransObj *heroB;
    struct SlideSprite *title;
    struct SlideBanner *clearBanner;
    struct DialogWindow *window;
    struct TransStep *step; /* the step running now */
    struct DigitCounter *counter;
    struct IrisObj *light;
    struct Vec2 scroll;
    u8 filler1CC0[4];
    u16 flags; /* enum GameStateFlags */
    u16 unk1CC6;
    s16 waterLine;        /* scanline; 0: no water */
    u16 dimPalette[0x40]; /* the first 4 palette rows, recoloured */
    u8 filler1D4A[0x1F12 - 0x1D4A];
    s16 gravity; /* passed to every object's update */
    u16 unk1F14;
    u16 heroSpeed;     /* the level's walkSpeed */
    u16 heroSlowSpeed; /* the same less 100 */
    u16 startGravity;
    u16 jumpSpeed; /* upward speed a jump starts with */
    u8 filler1F1E[2];
    u8 level; /* index into gSceneStateTable_083CCAC0 */
    u8 unk1F21;
    u8 unk1F22;
    u8 filler1F23;
    s16 levelRecord; /* the records read at setup (script vars 0x1CDF / 0x1CE0) */
    s16 scoreRecord;
    s16 cooldownSound;  /* sound id last started by game_set_1f28; 0 once its cooldown ends */
    u16 cooldownFrames; /* frames left on that sound's cooldown (game_set_1f28 sets 0x5A) */
    s16 score;          /* the counter's value at the end of the last level */
    u8 filler1F2E[2];
    struct Task *drawTask; /* runs scene_update_screen */
};

#endif // GUARD_STRUCT_GAME_STATE_H
