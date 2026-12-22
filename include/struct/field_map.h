#ifndef GUARD_STRUCT_FIELD_MAP_H
#define GUARD_STRUCT_FIELD_MAP_H

#include "global.h"
#include "struct/map_anim_slot.h"
#include "struct/task.h"

struct MapTile;

/* One keyframe of a map's alpha-blend animation, packed in a word. */
struct BlendKeyframe
{
    u32 eva : 5; /* BLDALPHA first-target coefficient */
    u32 evb : 5; /* BLDALPHA second-target coefficient */
    u32 duration : 8;
    u32 last : 1;
    u32 unused : 13;
};

/* The map of a room: three BG layers of metatiles (0: BG1, 1: BG2, 2: BG3, the main layer), their
 * scrolling, the collision grid, and the map's tile, blend and line-scroll animations. */
struct FieldMap
{
    struct Task task;
    s16 phase; /* loading phase, -5 to 0 (map_obj_slots_obj_state_step) */
    u16 selector; /* the map's row in gColumnTable */
    u8 filler20[0x22 - 0x20];
    u16 startX; /* camera position the map starts with */
    u16 startY;
    u16 gridCols; /* size of the collision grid: that of the last layer loaded, the main one */
    u16 gridRows;
    u16 stride[3]; /* metatiles per row of each layer (mapCols rounded up to 4) */
    u16 rows[3]; /* mapRows, cut to 8 bits */
    u16 pixelW[3];
    u16 pixelH[3];
    u16 mapCols[3]; /* size in metatiles */
    u16 mapRows[3];
    s16 scrollX[3]; /* camera position on each layer, in pixels */
    s16 scrollY[3];
    s16 screenX[3]; /* the same as written to the BG scroll registers: doesn't wrap with the layer */
    s16 screenY[3];
    s16 stepX[3]; /* pixels to scroll this frame */
    s16 stepY[3];
    u16 baseX[3]; /* offset of a parallax layer: scrollX = (screenX[2] * scaleX >> 2) + baseX */
    u16 baseY[3];
    s16 scaleX[3]; /* parallax factor, 4 = 1:1 */
    s16 scaleY[3];
    u8 layerFlags[3]; /* MAP_LAYER_*, low bits: drift direction (gWaveX, gWaveY) */
    u8 driftPhase[3];
    u8 driftRate[3]; /* quarter steps a frame */
    u8 filler93;
    u16 *bgBuf; /* tilemap of BG1-BG3, copied to VRAM when bgDirty is set */
    u16 *tilemap; /* 0x800 metatile numbers a layer */
    u8 *grid; /* collision tile of each metatile */
    struct MapTile *gridTiles; /* the 256 collision tiles */
    void *tileBuf;
    u16 (*metatiles)[4];
    struct MapAnimSlot anim[16];
    u8 blendFlags; /* BLEND_ANIM_ACTIVE | a BLEND_ANIM_* mode */
    u8 blendBounces; /* ping-pong: turns so far; odd while walking backwards */
    u8 blendFrame;
    u8 filler56F;
    u16 blendBldCnt;
    u16 blendTimer; /* frames left on the current keyframe */
    struct BlendKeyframe *blendKeys;
    u8 loaded; /* the layers are still in memory: only VRAM has to be filled again */
    u8 bgDirty;
    u8 filler57A[0x57C - 0x57A];
    void *spriteCtx; /* the menu object the map's sprites belong to */
    u8 spriteSlots[4];
    u8 lineScrollOn;
    u8 waveLayer; /* the layer the line scroll moves */
    u8 waveTop; /* first and last line that waves */
    u8 waveBottom;
    u8 waveSpeed; /* waves that move the lines sideways (WAVE_VERTICAL: up and down) */
    u8 filler589;
    u16 waveFreq;
    u16 waveAmp;
    u16 wavePhase;
    u16 waveFreqY; /* waves that move the lines up and down in the modes with both */
    u16 waveAmpY;
    u16 wavePhaseY;
    u8 waveSpeedY;
    u8 waveMode; /* WAVE_* */
    u8 waveGrowTimer;
    u8 changed; /* a map change was made this frame (map_layer3_entry) */
    u8 filler59A[0x59C - 0x59A];
};

/* FieldMap.layerFlags */
#define MAP_LAYER_WRAPS 0x40
#define MAP_LAYER_DRIFTS 0x80 /* moves by itself, and with the camera 1:1 */

/* FieldMap.blendFlags */
#define BLEND_ANIM_ACTIVE 0x80
#define BLEND_ANIM_MODE_MASK 3
#define BLEND_ANIM_LOOP 0 /* after the last keyframe start again at the first */
#define BLEND_ANIM_PINGPONG 1 /* walk the keyframes forwards, then backwards */

/* FieldMap.waveMode */
#define WAVE_HORIZONTAL 0
#define WAVE_VERTICAL 1
#define WAVE_BOTH 2
#define WAVE_BOTH_GROWING 3

#endif // GUARD_STRUCT_FIELD_MAP_H
