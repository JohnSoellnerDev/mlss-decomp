#ifndef GUARD_STRUCT_MAP_LOADER_OBJ_H
#define GUARD_STRUCT_MAP_LOADER_OBJ_H

#include "global.h"
#include "struct/map_anim_slot.h"
#include "struct/task.h"

/* The map object as map_obj_slots_obj_state_step steps it (struct MapLoaderObj in field/map_loader.c). */
struct MapLoaderObj
{
    struct Task task;
    s16 phase;
    u16 selector;
    s16 impulseX;
    s16 impulseY;
    s16 baseX;
    s16 baseY;
    s16 scaleX;
    s16 scaleY;
    u8 filler2C;
    u8 wavePhase;
    u8 waveStep;
    u8 filler2F;
    u16 posX;
    u16 accX;
    u16 posY;
    u16 accY;
    void *tilemap;
    void *chunks;
    void *gfx;
    void *metatiles;
    u8 filler48[0x4E - 0x48];
    u16 trackA[3];
    u16 trackB[3];
    s16 dstA[3]; /* per-layer scroll targets (struct TrackObj's dstA/dstB) */
    s16 dstB[3];
    u8 filler66[0x68 - 0x66];
    void *tilemapBuf; /* 0x3000 bytes: the tilemap */
    u8 filler6C[0x70 - 0x6C];
    void *tilesBuf; /* 0x6000 bytes: the tileset graphics */
    u8 filler74[0x78 - 0x74];
    void *paletteBuf; /* 0x200 bytes: the palette */
    u8 filler7C[0x94 - 0x7C];
    void *bgBuf; /* DMAed to BG VRAM while layer3Flag579 is set */
    void *layerTiles;
    u8 filler9C[0xA4 - 0x9C];
    void *tileBuf; /* copied to character VRAM by the load phases */
    u8 fillerA8[0xAC - 0xA8];
    struct MapAnimSlot anim[16];
    u8 blendFlags; /* BLEND_ANIM_ACTIVE | a BLEND_ANIM_* mode */
    u8 blendBounces; /* ping-pong: turns so far; odd while walking backwards */
    u8 blendFrame; /* current keyframe */
    u8 filler56F;
    u16 blendBldCnt; /* written to the BLDCNT shadow every frame */
    u16 blendTimer; /* frames left on the current keyframe */
    struct BlendKeyframe *blendKeys;
    u8 flag578;
    u8 layer3Flag579;
    u8 filler57A[0x57C - 0x57A];
    void *stateSpriteCtx;
    u8 stateSpriteSlots[4];
    u8 displayFlag584;
    u8 displayIndex585;
    u8 display586;
    u8 display587;
    u8 display588;
    u8 filler589;
    u16 display58A;
    u16 display58C;
    u16 display58E;
    u16 display590;
    u16 display592;
    u16 display594;
    u8 display596;
    u8 display597;
    u8 display598;
    u8 layer3Flag599;
    u8 filler59A[0x768 - 0x59A];
    void *spriteCtx;
    u8 spriteSlots[4];
    u8 animLock;
    u8 filler771[0x774 - 0x771];
};

#endif // GUARD_STRUCT_MAP_LOADER_OBJ_H
