#ifndef GUARD_STRUCT_BATTLE_MAP_H
#define GUARD_STRUCT_BATTLE_MAP_H

#include "global.h"
#include "struct/map_anim_slot.h"
#include "struct/task.h"

/* One of a battle map's tile rectangle animations: every durations[frame] frames the next frame's
 * rectangles are put on the two layers. */
struct MapTileAnim
{
    u8 active;
    u8 type;
    u8 frame;
    u8 timer;
    u8 frameCount;
    u8 filler5;
    u8 durations[16];
    u8 filler16[0x18 - 0x16];
    u16 *rects0[16]; /* on layer 0 (NULL: none) */
    u16 *rects1[16];
};

/* The background of a battle: two layers of metatiles (BG0 and BG1), BG1 the ground that follows the
 * camera, BG0 with its own parallax or drift. */
struct BattleMap
{
    struct Task task;
    s16 phase; /* loading phase, -4 to 0 (map_obj_update) */
    u16 selector; /* the map's row in gSelTable */
    s16 moveX; /* pixels the camera moves this frame */
    s16 moveY;
    s16 baseX; /* offset of BG0 */
    s16 baseY;
    s16 scaleX; /* parallax factor of BG0, 4 = 1:1 */
    s16 scaleY;
    u8 filler2C;
    u8 driftPhase;
    u8 driftRate; /* quarter steps a frame */
    u8 filler2F;
    u16 backX; /* scroll of BG0 */
    u16 groundX; /* scroll of BG1 */
    u16 backY;
    u16 groundY;
    u16 *bgBuf; /* tilemap of BG0 and BG1 */
    u16 *tilemap; /* 0x200 metatile numbers a layer */
    void *tileBuf;
    u16 (*metatiles)[4];
    struct MapTileAnim tileAnims[4];
    struct MapAnimSlot anim[16];
    void *spriteCtx; /* the menu object the map's sprites belong to */
    u8 spriteSlots[4];
    u8 animLock; /* stops the tile animations */
    u8 filler771[0x774 - 0x771];
    s16 cameraX;
    s16 cameraY;
    u16 targetX; /* where the camera moves next */
    u16 targetY;
};

#endif // GUARD_STRUCT_BATTLE_MAP_H
