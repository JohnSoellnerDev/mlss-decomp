#ifndef GUARD_STRUCT_TRANS_SCENE_H
#define GUARD_STRUCT_TRANS_SCENE_H

#include "global.h"
#include "struct/task.h"
#include "struct/tile_ring.h"
#include "struct/vec2.h"

struct EndBanner;
struct ScoreDisplay;
struct SlideBanner;
struct CamObj;
struct TransStep;
struct TransObj;

/* The first transition scene (transition_scene_init builds it, transition_exit tears it down).
 * Below its water line the hblank handlers swap in a darker palette and shift BG1 by a per-line
 * wave offset. Positions and scrolls are 24.8 fixed point. */
struct TransScene
{
    struct Task task;
    struct TileRing tileBufs[3]; /* BG1 (hero A's ground), BG3 (hero B's ground), BG0 */
    s32 bg1OffsetX; /* added to the camera's scroll */
    s32 bg1OffsetY;
    s32 bg3OffsetX; /* BG0 scrolls at a quarter of it */
    s32 bg3OffsetY;
    struct TransObj *objects[256];
    struct TransObj *heroA; /* the one in the lead */
    struct TransObj *heroB;
    s16 gravity; /* passed to every object's update */
    u8 filler1CA2[2];
    struct Vec2 scroll; /* BG1's */
    u8 filler1CAC[4];
    u16 unk1CB0;
    u8 unk1CB2;
    u8 unk1CB3;
    u16 flags;
    u8 filler1CB6[2];
    struct ScoreDisplay *score;
    struct CamObj *cam;
    u16 unk1CC0;
    s16 waterLine;           /* scanline; 0: no water */
    u16 waterPalette[0x40];  /* used below the water line: the scene's palette halved */
    u16 waveOffsets[0xA0];   /* added to BG1's horizontal scroll, per scanline */
    u16 wavePhase;           /* +2 each frame */
    u8 filler1E86[2];
    struct SlideBanner *banner;
    struct EndBanner *endBanner;
    struct DialogWindow *window;
    struct TransStep *step; /* the step running now */
    u16 heroSpeed;           /* the level's walkSpeed */
    u16 heroSlowSpeed;       /* the same less 100 */
    u16 startGravity;
    u16 jumpSpeed;           /* upward speed a jump starts with */
    u8 filler1EA0[2];
    u8 level;                /* index into gSceneLayerSetupTable (gGameMode & 0x1F) */
    u8 filler1EA3;
    struct Task *drawTask; /* runs update_bg_scroll_shadows */
};

extern struct TransScene *gHblankFxState;

#endif // GUARD_STRUCT_TRANS_SCENE_H
