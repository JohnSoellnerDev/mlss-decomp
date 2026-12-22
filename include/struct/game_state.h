#ifndef GUARD_STRUCT_GAME_STATE_H
#define GUARD_STRUCT_GAME_STATE_H

#include "global.h"
#include "struct/task.h"

struct GameState
{
    struct Task task;
    u8 tileBufs[3][2084]; /* each freed with obj_free_tile_bufs */
    s32 bg1OffsetX; /* layer offsets added to the camera scroll, 24.8 fixed point */
    s32 bg1OffsetY;
    s32 bg3OffsetX;
    s32 bg3OffsetY;
    void *objects[256]; /* struct ReleaseObj: the scene's objects, NULL where free */
    struct CharObj *charA;
    struct CharObj *charB;
    void *unk1CA0;
    void *unk1CA4;
    void *window;
    void *unk1CAC;
    void *mainObj;
    struct CamTarget *camTarget;
    s32 camX;
    s32 camY;
    u8 filler1CC0[0x1CC4 - 0x1CC0];
    u16 flags;
    u8 filler1CC6[0x1CC8 - 0x1CC6];
    s16 waveAmp; /* heat-wave strength, 0 = off */
    u8 filler1CCA[0x1F12 - 0x1CCA];
    s16 speed; /* passed to every object's update */
    u8 filler1F14[0x1F1C - 0x1F14];
    u16 jumpSpeed; /* initial jump speed of the walker (StateObj), 500 */
    u8 filler1F1E[0x1F20 - 0x1F1E];
    u8 sceneState;
    u8 filler1F21[0x1F24 - 0x1F21];
    s16 levelRecord; /* the records read at setup (script vars 0x1CDF / 0x1CE0) */
    s16 scoreRecord;
    s16 cooldownSound; /* sound id last started by game_set_1f28; 0 once its cooldown ends */
    u16 cooldownFrames; /* frames left on that sound's cooldown (game_set_1f28 sets 0x5A) */
};

#endif // GUARD_STRUCT_GAME_STATE_H
