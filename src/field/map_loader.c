/* Map loader object: tilemap and layer loading, scroll and line-scroll drawing, tile
 * animations, layer-3 edits and palette upload. */

#include "global.h"
#include "struct/metatile_map_obj.h"
#include "struct/map_loader_obj.h"
#include "struct/track_obj.h"
#include "struct/map_layers.h"
#include "struct/layer3_info.h"
#include "struct/map_obj.h"
#include "struct/area_entry.h"
#include "struct/scroll_obj.h"
#include "struct/sys.h"
#include "struct/map_anim_slot.h"
#include "struct/bg_slot_entry.h"
#include "structs.h"
#include "field/map_loader.h"
#include "system/agb_main.h"
#include "system/ram_routines.h"
#include "scene/scene_obj_state.h"
#include "text/text_window.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "menu/menu_objects.h"

struct MapStateScroll
{
    u8 filler0[0xC];
    u16 scroll;
};

/* gAreaLayerCfg (the area entry map_obj_draw_load_map_state copies) as map_obj_start reads it. */
struct AreaLayerCfg
{
    u8 filler0[2];
    u8 layerOrder;  /* bits 5-6: BG priority order */
    u8 filler3[0xC - 3];
    u16 layerMode;  /* per layer: follow/wrap flags, parallax rates */
    u8 fillerE[0x12 - 0xE];
    u16 layerOfs;   /* per layer: start offset (sign + 3 bits) */
};

extern u8 gMapObjClass[];
extern const u8 gColumnTable[];
extern s16 gWaveX[];
extern s16 gWaveY[];
extern const u8 gHeapTagObjBgLayers[];
extern const u16 gTblMapLayers[];
extern const u32 gLayerSets[];
extern const u32 gLayer3Sets[];
extern const u8 gLayouts[];

extern const u8 gMapObjBuf94Tag[];
extern const u8 gMapObjBuf98Tag[];
extern const u8 gMapObjBufA8Tag[];
extern const u8 gMapObjBuf9cTag[];
extern const u8 gMapObjBufA0Tag[];
struct MapLayers *map_obj_start(obj, kind, data, selector, x, y, extra)
struct MapLayers *obj;
u8 kind;
u8 *data;
u16 selector;
u16 x;
u16 y;
void *extra;
{
    void **buf94;
    void **buf98;
    void **bufA8;
    void **buf9C;
    void **bufA0;
    void **bufA4;
    u32 zero;
    s16 i;
    u8 layerOrder;
    u16 bg1Priority;
    u16 bg2Priority;
    u16 bg3Priority;
    task_insert((struct ListNode *)obj, kind, data);
    obj->desc = gMapObjClass;
    obj->extra57C = extra;
    obj->phase = 0xFFFB;
    obj->selector = selector;
    obj->startX = x;
    obj->startY = y;
    buf94 = &obj->buf94;
    *buf94 = heap_alloc(0x3000, 1, gMapObjBuf94Tag, 0);
    buf98 = (void **)(&obj->tilemap);
    *buf98 = heap_alloc(0x3000, 1, gMapObjBuf98Tag, 0);
    bufA8 = &obj->bufA8;
    *bufA8 = heap_alloc(0x2800, 1, gMapObjBufA8Tag, 0);
    buf9C = &obj->buf9C;
    *buf9C = heap_alloc(0x1000, 1, gMapObjBuf9cTag, 0);
    bufA0 = &obj->bufA0;
    *bufA0 = heap_alloc(0x400, 1, gMapObjBufA0Tag, 0);
    bufA4 = &obj->bufA4;
    *bufA4 = heap_alloc(0x2000, 1, gHeapTagObjBgLayers, 0);
    zero = 0;
    cpu_fast_set(&zero, *buf94, 0x01000C00);
    zero = 0;
    cpu_fast_set(&zero, *buf98, 0x01000C00);
    zero = 0;
    cpu_fast_set(&zero, *bufA8, 0x01000A00);
    zero = 0;
    cpu_fast_set(&zero, *buf9C, 0x01000400);
    zero = 0;
    cpu_fast_set(&zero, *bufA0, 0x01000100);
    zero = 0;
    cpu_fast_set(&zero, *bufA4, 0x01000800);
    map_obj_draw_load_map_state(obj, obj->selector & 0x7FFF);
    obj->baseX[2] = 0;
    obj->baseY[2] = 0;
    obj->layerFlags[2] = 0;
    if (((struct AreaLayerCfg *)gAreaLayerCfg)->layerOfs & 0x80)
    {
        obj->baseX[1] = (-((((struct AreaLayerCfg *)gAreaLayerCfg)->layerOfs & 0x70) >> 4)) * 480;
    }
    else
    {
        obj->baseX[1] = (((((struct AreaLayerCfg *)gAreaLayerCfg)->layerOfs & 0x70) >> 3) >> 1) * 480;
    }
    if (((struct AreaLayerCfg *)gAreaLayerCfg)->layerOfs & 8)
    {
        obj->baseY[1] = (-(((struct AreaLayerCfg *)gAreaLayerCfg)->layerOfs & 7)) * 320;
    }
    else
    {
        obj->baseY[1] = (((struct AreaLayerCfg *)gAreaLayerCfg)->layerOfs & 7) * 320;
    }
    obj->layerFlags[1] = 0;
    if ((((struct AreaLayerCfg *)gAreaLayerCfg)->layerMode & 0x3000) == 0x1000)
    {
        u8 follow = 0x80;
        obj->layerFlags[1] = follow | (((struct AreaLayerCfg *)gAreaLayerCfg)->layerMode & 7);
    }
    if (((struct AreaLayerCfg *)gAreaLayerCfg)->layerMode & 0x400)
    {
        obj->layerFlags[1] |= 0x40;
    }
    if (((struct AreaLayerCfg *)gAreaLayerCfg)->layerOfs & 0x8000)
    {
        obj->baseX[0] = (-((((struct AreaLayerCfg *)gAreaLayerCfg)->layerOfs & 0x7000) >> 12)) * 480;
    }
    else
    {
        obj->baseX[0] = ((((struct AreaLayerCfg *)gAreaLayerCfg)->layerOfs & 0x7000) >> 12) * 480;
    }
    if (((struct AreaLayerCfg *)gAreaLayerCfg)->layerOfs & 0x800)
    {
        obj->baseY[0] = (-((((struct AreaLayerCfg *)gAreaLayerCfg)->layerOfs & 0x700) >> 8)) * 320;
    }
    else
    {
        obj->baseY[0] = ((((struct AreaLayerCfg *)gAreaLayerCfg)->layerOfs & 0x700) >> 8) * 320;
    }
    obj->layerFlags[0] = 0;
    if ((((struct AreaLayerCfg *)gAreaLayerCfg)->layerMode & 0xC000) == 0x4000)
    {
        u8 follow = 0x80;
        obj->layerFlags[0] = follow | ((((struct AreaLayerCfg *)gAreaLayerCfg)->layerMode & 0x38) >> 3);
    }
    if (((struct AreaLayerCfg *)gAreaLayerCfg)->layerMode & 0x800)
    {
        obj->layerFlags[0] |= 0x40;
    }
    obj->scaleY[2] = 4;
    obj->scaleX[2] = 4;
    switch (((struct AreaLayerCfg *)gAreaLayerCfg)->layerMode & 0x300)
    {
    case 0:
        obj->scaleX[0] = 4;
        obj->scaleY[0] = 4;
        obj->rate[0] = 4;
        break;
    case 0x100:
        obj->scaleX[0] = 1;
        obj->scaleY[0 & 0xFFFFFFFF] = 1;
        obj->rate[0] = 1;
        break;
    case 0x200:
        obj->scaleX[0] = 2;
        obj->scaleY[0] = 2;
        obj->rate[0] = 2;
        break;
    case 0x300:
        obj->scaleX[0] = 8;
        obj->scaleY[0] = 8;
        obj->rate[0] = 8;
        break;
    }
    if ((((struct AreaLayerCfg *)gAreaLayerCfg)->layerMode & 0x38) == 8)
    {
        obj->scaleY[0] = 4;
    }
    else if ((((struct AreaLayerCfg *)gAreaLayerCfg)->layerMode & 0x38) == 0x10)
    {
        obj->scaleX[0] = 4;
    }
    switch (((struct AreaLayerCfg *)gAreaLayerCfg)->layerMode & 0xC0)
    {
    case 0:
        obj->scaleX[1] = 4;
        obj->scaleY[1] = 4;
        obj->rate[1] = 4;
        break;
    case 0x40:
        obj->scaleX[1] = 1;
        obj->scaleY[1] = 1;
        obj->rate[1] = 1;
        break;
    case 0x80:
        obj->scaleX[1] = 2;
        obj->scaleY[1] = 2;
        obj->rate[1] = 2;
        break;
    case 0xC0:
        obj->scaleX[1] = 8;
        obj->scaleY[1] = 8;
        obj->rate[1] = 8;
        break;
    }
    if ((((struct AreaLayerCfg *)gAreaLayerCfg)->layerMode & 7) == 1)
    {
        obj->scaleY[1] = 4;
    }
    else if ((((struct AreaLayerCfg *)gAreaLayerCfg)->layerMode & 7) == 2)
    {
        obj->scaleX[1] = 4;
    }
    for (i = 2; i >= 0; i--)
    {
        if ((i != 2) && (!(obj->layerFlags[i] & 0x80)))
        {
            obj->scrollX[i] = obj->baseX[i] + ((obj->targetX[2] * obj->scaleX[i]) >> 2);
            obj->scrollY[i] = obj->baseY[i] + ((obj->targetY[2] * obj->scaleY[i]) >> 2);
            if (obj->scrollX[i] < 0)
            {
                obj->scrollX[i] = 0;
            }
            else if (obj->scrollX[i] > (obj->pixelW[i] - 240))
            {
                obj->scrollX[i] = obj->pixelW[i] - 240;
            }
            if (obj->scrollY[i] < 0)
            {
                obj->scrollY[i] = 0;
            }
            else if (obj->scrollY[i] > (obj->pixelH[i] - 160))
            {
                obj->scrollY[i] = obj->pixelH[i] - 160;
            }
            obj->targetX[i] = obj->scrollX[i];
            obj->targetY[i] = obj->scrollY[i];
        }
        else
        {
            obj->scrollX[i] = obj->startX;
            obj->scrollY[i] = obj->startY;
            obj->targetX[i] = obj->startX;
            obj->targetY[i] = obj->startY;
        }
        obj->stepX[i] = 0;
        obj->stepY[i] = 0;
    }
    layerOrder = ((struct AreaLayerCfg *)gAreaLayerCfg)->layerOrder & 0x60;
    bg1Priority = 0;
    bg2Priority = 0;
    bg3Priority = 0;
    switch (layerOrder)
    {
    case 0:
        bg1Priority = 1;
        bg2Priority = 2;
        bg3Priority = 3;
        break;
    case 0x20:
        bg1Priority = 1;
        bg2Priority = 3;
        bg3Priority = 2;
        break;
    case 0x40:
        bg1Priority = 2;
        bg2Priority = 3;
        bg3Priority = 1;
        break;
    }
    *(vu16 *)0x0200000A = bg1Priority | ((BGCNT_TXT512x256 | BGCNT_SCREENBASE(0)) | BGCNT_CHARBASE(1));
    *(vu16 *)0x0200000C = bg2Priority | ((BGCNT_TXT512x256 | BGCNT_SCREENBASE(2)) | BGCNT_CHARBASE(1));
    *(vu16 *)0x0200000E = bg3Priority | ((BGCNT_TXT512x256 | BGCNT_SCREENBASE(4)) | BGCNT_CHARBASE(1));
    obj->flag578 = 0;
    return obj;
}

/* Releases a map object: resets its class, stops its line scroll if one runs, cancels its
 * pending VRAM DMA, frees the six heap buffers it owns and removes its task. */
void obj_release_parts(struct MapObj *obj, u32 mode)
{
    obj->posH = (s32)gMapObjClass;
    if (((u8 *)obj)[0x584] != 0)
    {
        obj_stop_line_scroll((u8 *)obj);
    }
    dma_cancel_request(0x06000000);
    if ((void *)obj->wait != NULL)
    {
        heap_free_a((void *)obj->wait);
    }
    if ((void *)obj->radius != NULL)
    {
        heap_free_a((void *)obj->radius);
    }
    if ((void *)obj->param9C != NULL)
    {
        heap_free_a((void *)obj->param9C);
    }
    if ((void *)obj->angle != NULL)
    {
        heap_free_a((void *)obj->angle);
    }
    if (obj->unk98 != NULL)
    {
        heap_free_a(obj->unk98);
    }
    if (obj->bgMap != NULL)
    {
        heap_free_a(obj->bgMap);
    }
    task_remove((struct ListNode *)obj, mode);
}

/*
 * Sets the map scene's BG layers up: allocates and clears its 8 KiB layer buffer (obj+0xA4) and
 * writes the BG1-BG3 control shadows (gBg1CntShadow, mirrors of REG_BG1CNT..REG_BG3CNT): 512x256
 * text BGs with tiles in char block 1 and maps at screen blocks 0, 2 and 4. Their priorities come
 * from bits 5-6 of the current area entry's byte 2 (gAreaLayerCfg[2]); an unknown order leaves all 0.
 */
void init_obj_bg_layers(u8 *obj)
{
    u32 zero = 0;
    u16 phase = 0xFFFB;
    void **bufSlot;
    void *buf;
    u8 layerOrder;
    u16 bg1Priority;
    u16 bg2Priority;
    u16 bg3Priority;

    *(u16 *)(obj + 0x1C) = phase;
    obj[0x578] = 1;
    bufSlot = (void **)(obj + 0xA4);
    buf = heap_alloc(0x2000, 1, gHeapTagObjBgLayers, 0);
    *bufSlot = buf;
    {
        u32 fill = zero;

        // Fill 0x800 words (8 KiB) with 0.
        cpu_fast_set(&fill, buf, 0x1000800);
    }
    layerOrder = gAreaLayerCfg[2] & 0x60;
    bg1Priority = 0;
    bg2Priority = 0;
    bg3Priority = 0;
    switch (layerOrder)
    {
    case 0:
        bg1Priority = 1;
        bg2Priority = 2;
        bg3Priority = 3;
        break;
    case 0x20:
        bg1Priority = 1;
        bg2Priority = 3;
        bg3Priority = 2;
        break;
    case 0x40:
        bg1Priority = 2;
        bg2Priority = 3;
        bg3Priority = 1;
        break;
    }
    *(vu16 *)0x0200000A = bg1Priority | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(0) | BGCNT_CHARBASE(1));
    *(vu16 *)0x0200000C = bg2Priority | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(2) | BGCNT_CHARBASE(1));
    *(vu16 *)0x0200000E = bg3Priority | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(4) | BGCNT_CHARBASE(1));
}

/* Clamps the camera target (x, y) to the map's pixel size, given a 240x160 screen. Stores the
 * scroll step from the current camera position for this layer and returns edge flags:
 * 4 = left, 8 = right, 1 = top, 2 = bottom. */
u8 clamp_camera_to_map(struct TrackObj *obj, s16 target_x, s16 target_y)
{
    s16 cam_x;
    s16 cam_y;
    u8 edge_flags;
    u32 slot;

    cam_x = target_x;
    cam_y = target_y;
    edge_flags = 0;
    slot = 2;
    if (cam_x <= 0)
    {
        cam_x = 0;
        edge_flags = 4;
    }
    else if (cam_x >= obj->widthPx[slot] - 240)
    {
        cam_x = obj->widthPx[slot] - 240;
        edge_flags = 8;
    }
    if (cam_y <= 0)
    {
        cam_y = 0;
        edge_flags |= 1;
    }
    else if (cam_y >= obj->heightPx[slot] - 160)
    {
        cam_y = obj->heightPx[slot] - 160;
        edge_flags |= 2;
    }
    obj->stepA[slot] = cam_x - (s16)obj->posA[slot];
    obj->stepB[slot] = cam_y - (s16)obj->posB[slot];
    return edge_flags;
}

extern const u8 gTbase[];
extern const u8 gLoadList[];
extern u32 gTileUnpackJob[];

/* One step of the map object's loading state machine: phases 0-3 queue the tile blocks of the
 * current tileset (one per DMA slot at 0x06004000, 0x06006000, 0x06008000), phase 4 sets up the
 * map's sprites, layer and scroll state, and later phases run the per-frame map updates.
 * Finally it copies the BG buffer to VRAM when layer 3 has changed. */
void map_obj_slots_obj_state_step(struct MapLoaderObj *obj)
{
    const u8 *tileGfx;
    const u32 *tileOffsets;
    u8 tileset;
    u32 entry;
    u32 zero;
    u32 i;
    tileGfx = gTbase;
    tileOffsets = (const u32 *)tileGfx;
    tileset = gAreaLayerCfg[3];
    obj->layer3Flag599 = 0;
    switch ((s16)(obj->phase + 5))
    {
    case 0:
        ((u8 *)obj)[0x579] = 1;
        copy_rom_block_fixed_dst(obj);
        zero = 0;
        gTileUnpackJob[0] = zero;
        {
            register const u8 *list asm("r1") = gLoadList;
            do
            {
                i = tileset * 4;
                entry = *((const u8 *)(i + ((u32)list)));
            } while (0);
        }
        if (entry != 0xFF)
        {
            gTileUnpackJob[1] = (u32)(tileGfx + tileOffsets[entry]);
            gTileUnpackJob[2] = (u32)obj->tileBuf;
            gTileUnpackJob[3] = zero;
            table_register((struct UnpackJob *)gTileUnpackJob);
        }
        obj->phase++;
        break;

    case 1:
    {
        u32 state = gTileUnpackJob[0];
        if (state != 0)
        {
            break;
        }
        cpu_fast_set(obj->tileBuf, (void *)0x06004000, 0x800);
        gTileUnpackJob[0] = state;
        {
            const u8 *list = gLoadList;
            list += (tileset * 4) + 1;
            entry = *list;
        }
        if (entry != 0xFF)
        {
            gTileUnpackJob[1] = (u32)(tileGfx + tileOffsets[entry]);
            gTileUnpackJob[2] = (u32)obj->tileBuf;
            gTileUnpackJob[3] = state;
            table_register((struct UnpackJob *)gTileUnpackJob);
        }
        obj->phase++;
        break;
    }

    case 2:
    {
        u32 state = gTileUnpackJob[0];
        if (state != 0)
        {
            break;
        }
        cpu_fast_set(obj->tileBuf, (void *)0x06006000, 0x800);
        gTileUnpackJob[0] = state;
        {
            register const u8 *list asm("r1") = gLoadList;
            i = (tileset * 4) + 2;
            entry = *((const u8 *)(i + ((u32)list)));
        }
        if (entry != 0xFF)
        {
            gTileUnpackJob[1] = (u32)(tileGfx + tileOffsets[entry]);
            gTileUnpackJob[2] = (u32)obj->tileBuf;
            gTileUnpackJob[3] = state;
            table_register((struct UnpackJob *)gTileUnpackJob);
            obj->phase++;
        }
        else
        {
            obj->phase = -1;
        }
        break;
    }

    case 3:
        if (gTileUnpackJob[0] != 0)
        {
            break;
        }
        cpu_fast_set(obj->tileBuf, (void *)0x06008000, 0x800);
        obj->phase++;
        break;

    case 4:
        if (obj->flag578 == 0)
        {
            obj_reload_map((u8 *)obj);
        }
        map_anim2_init(obj);
        map_refresh_entry(obj);
        obj_load_rom_block_a0((u8 *)obj);
        obj_blit_tile_rows((u8 *)obj);
        map_obj_setup_state_sprites(obj);
        map_check_layer3(obj);
        obj->displayFlag584 = 0;
        obj->phase++;
        break;

    default:
        obj_slots_update((struct TrackObj *)obj);
        obj_slots_motion((struct TrackObj *)obj);
        map_anim2_update(obj);
        map_entry_step(obj);
        write_scroll_shadows((u8 *)obj);
        if (obj->displayFlag584 != 0)
        {
            update_scanline_offsets((u8 *)obj);
        }
        break;
    }

    if (obj->layer3Flag579 != 0)
    {
        dma_copy_or_queue(obj->bgBuf, (void *)0x06000000, 0x3000, 0x20, 0);
        obj->layer3Flag579 = 0;
    }
}

/* Shifts the object's base position on one map layer (0 or 1) by (dx, dy) pixels, but only when
 * that layer is in scroll mode 2: bits 14-15 of the map scroll word for layer 0, bits 12-13 for
 * layer 1. The x shift goes to baseA[layer] and the y shift to baseB[layer]. */
void offset_obj_pos_by_mode(struct TrackObj *obj, u8 layer, s16 dx, s16 dy)
{
    s16 *pos;

    switch (layer)
    {
    case 0:
        if ((((struct MapStateScroll *)gAreaLayerCfg)->scroll & 0xC000) != 0x8000)
            return;
        pos = &obj->baseA[0];
        *pos = dx + *pos;
        pos += 3;
        *pos = dy + *pos;
        break;
    case 1:
        if ((((struct MapStateScroll *)gAreaLayerCfg)->scroll & 0x3000) != 0x2000)
            return;
        pos = &obj->baseA[1];
        *pos = dx + *pos;
        pos += 3;
        *pos = dy + *pos;
        break;
    }
}

void obj_slots_update(struct TrackObj *obj)
{
    s16 i;
    s16 pos;
    for (i = 2; i >= 0; i--)
    {
        u8 *cols;
        cols = (u8 *)gColumnTable;
        if ((*((u16 *)(cols + (((2 - i) << 1) + (obj->selector << 3))))) != 0xFFFF)
        {
            if (i != 2)
            {
                if (!(obj->flags[i] & 0x80))
                {
                    pos = obj->baseA[i] + ((obj->velX * obj->scaleA[i]) >> 2);
                    obj->stepA[i] = obj->dstA[i];
                    obj->stepA[i] = obj->stepA[i];
                    obj->stepA[i] = pos - obj->stepA[i];
                    pos = obj->baseB[i] + ((obj->velY * obj->scaleB[i]) >> 2);
                    obj->stepB[i] = obj->dstB[i];
                    obj->stepB[i] = pos - obj->stepB[i];
                }
                else
                {
                    obj->stepA[i] = obj->deltaX;
                    obj->stepB[i] = obj->deltaY;
                }
            }
            if ((obj->stepA[i] != 0) || (obj->stepB[i] != 0))
            {
                scroll_map_slot(obj, (u16)i, obj->stepA[i], obj->stepB[i]);
            }
        }
        else
        {
            obj->posA[i] = *((u16 *)(&obj->camX));
            obj->posB[i] = *((u16 *)(&obj->camY));
            obj->dstA[i] = obj->posA[i];
            obj->dstB[i] = obj->posB[i];
        }
    }

    obj->deltaX = 0;
    obj->stepA[1] = 0;
    obj->stepA[0] = 0;
    obj->deltaY = 0;
    obj->stepB[1] = 0;
    obj->stepB[0] = 0;
}

/* Moves each layer of a track object's scroll. A layer with a layout advances its wave
 * (when its flags say it waves) and clears its step; a layer without one snaps its
 * position and destination to the camera. */
void obj_slots_motion(struct TrackObj *obj)
{
    u16 layer;

    for (layer = 0; layer < 2; layer++)
    {
        u8 *columnTable;
        u16 layout;

        columnTable = (u8 *)gColumnTable;
        layout = *(u16 *)(columnTable + (((2 - layer) << 1) + (obj->selector << 3)));

        if (layout != 0xFFFF)
        {
            u8 *stepXs;
            u8 *stepYs;
            s32 wave;
            u32 ofs;

            wave = obj->flags[layer] & 0x80;
            ofs = layer << 1;
            stepXs = (u8 *)obj->stepA;
            stepYs = (u8 *)obj->stepB;
            if (wave != 0)
            {
                obj->phase[layer] += obj->rate[layer];
                *(s16 *)(stepXs + ofs) = gWaveX[obj->flags[layer] & 0xF] * (obj->phase[layer] >> 2);
                *(s16 *)(stepYs + ofs) = gWaveY[obj->flags[layer] & 0xF] * (obj->phase[layer] >> 2);
                if (*(s16 *)(stepXs + ofs) != 0 || *(s16 *)(stepYs + ofs) != 0)
                {
                    scroll_map_slot(obj, layer, *(s16 *)(stepXs + ofs), *(s16 *)(stepYs + ofs));
                    obj->phase[layer] = 0;
                }
            }
            *(s16 *)(stepXs + ofs) = 0;
            *(s16 *)(stepYs + ofs) = 0;
        }
        else
        {
            obj->posA[layer] = *(u16 *)&obj->camX;
            obj->posB[layer] = *(u16 *)&obj->camY;
            obj->dstA[layer] = obj->posA[layer];
            obj->dstB[layer] = obj->posB[layer];
        }
    }
}

/* Computes the scroll position of each of the two layers from the camera: the layer's base plus the
   camera position times its parallax scale (in quarters). X uses camX, Y uses camY. */
void calc_obj_scaled_pos(struct TrackObj *obj)
{
    u16 layer;

    for (layer = 0; layer < 2; layer++)
    {
        obj->posA[layer] = obj->baseA[layer] + ((obj->camX * obj->scaleA[layer]) >> 2);
        obj->posB[layer] = obj->baseB[layer] + ((obj->camY * obj->scaleB[layer]) >> 2);
    }
}

void load_map_layout(u8 *obj)
{
    struct MapLayers *m = (struct MapLayers *)obj;
    const u8 *layouts = gLayouts;
    u16 layer;
    const u16 *entry;
    const u8 *layout;
    s32 w;
    u8 cols;
    u8 rows;
    u16 x;
    u16 j;
    u16 k;
    u16 n;
    u8 flags;
    u16 tile;
    const u8 *columns;

    for (layer = 0; layer <= 2; layer++)
    {
        entry = (const u16 *)(gColumnTable + (((2 - layer) << 1) + (m->selector << 3)));
        if (*entry != 0xFFFF)
        {
            u16 y;

            layout = layouts + ((const u32 *)gLayouts)[*entry];
            w = layout[0] * 15;
            if ((w & 3) == 0)
                m->stride[layer] = cols = (w >> 2) << 2;
            else
                m->stride[layer] = cols = ((w >> 2) + 1) << 2;
            m->rows[layer] = rows = layout[1] * 10;
            m->lastMapCols = m->mapCols[layer] = layout[0] * 15;
            m->lastMapRows = m->mapRows[layer] = layout[1] * 10;
            m->pixelW[layer] = layout[0] * 15 * 16;
            m->pixelH[layer] = layout[1] * 10 * 16;
            k = 2;
            n = 0;
            for (y = 0; y < rows; y++)
            {
                for (x = 0; x < cols; x += 4)
                {
                    flags = layout[k++];
                    for (j = 0; j < 4; j++)
                    {
                        tile = ((flags & 0xC0) << 2) | layout[k++];
                        m->tilemap[(layer << 11) + n] = tile;
                        flags <<= 2;
                        n++;
                    }
                }
            }
        }
    }
    for (layer = 0; layer <= 1; layer++)
    {
        columns = gColumnTable;
        if (*(const u16 *)(columns + (((2 - layer) << 1) + (m->selector << 3))) == 0xFFFF)
        {
            m->stride[layer] = m->stride[2];
            m->rows[layer] = m->rows[2];
            m->pixelW[layer] = m->pixelW[2];
            m->pixelH[layer] = m->pixelH[2];
            m->mapCols[layer] = m->mapCols[2];
            m->mapRows[layer] = m->mapRows[2];
        }
    }
}

struct MetatileMapObj;

void redraw_map_columns(struct MapLayers *obj)
{
    u16 layer;
    u16 stride;
    u16 ncols;
    u16 nrows;
    s16 col0;
    s16 row0;
    s16 new_var;
    s16 x;
    s16 y;
    s16 col;
    s16 row;
    s32 edge;
    const u8 *columns;
    obj->redrawn579 = 1;
    for (layer = 0; layer <= 2; layer++)
    {
        columns = gColumnTable;
        if ((*((const u16 *)(columns + (((2 - layer) << 1) + (obj->selector << 3))))) == 0xFFFF)
        {
            continue;
        }
        if (obj->layerFlags[layer] & 0x40)
        {
            stride = obj->stride[layer];
            col0 = (obj->scrollX[layer] >> 4) - 1;
            new_var = obj->scrollY[layer] >> 4;
            row0 = new_var - 1;
            ncols = 18;
            nrows = 13;
            for (y = 0; y < nrows; y++)
            {
                for (x = 0; x < ncols; x++)
                {
                    col = x + col0;
                    row = y + row0;
                    while (col < 0)
                    {
                        col += obj->mapCols[layer];
                    }

                    while (row < 0)
                    {
                        row += obj->mapRows[layer];
                    }

                    col = col % obj->mapCols[layer];
                    row = row % obj->mapRows[layer];
                    draw_metatile_2x2((struct MetatileMapObj *)obj, layer, col0 + x, row0 + y,
                                      obj->tilemap[((layer << 11) + (row * stride)) + col]);
                }
            }
        }
        else
        {
            stride = obj->stride[layer];
            col0 = (obj->scrollX[layer] >> 4) - 1;
            row0 = (obj->scrollY[layer] >> 4) - 1;
            ncols = 18;
            nrows = 13;
            edge = obj->scrollX[layer] >> 4;
            if (edge == 0)
            {
                ncols = 17;
                col0++;
            }
            if ((edge + 15) > obj->mapCols[layer])
            {
                ncols--;
            }
            edge = obj->scrollY[layer] >> 4;
            if (edge == 0)
            {
                nrows = 12;
                row0++;
            }
            if ((edge + 10) > obj->mapRows[layer])
            {
                ncols--;
            }
            for (y = 0; y < nrows; y++)
            {
                for (x = 0; x < ncols; x++)
                {
                    draw_metatile_2x2((struct MetatileMapObj *)obj, layer, x + col0, y + row0,
                                      obj->tilemap[(y + row0) * stride + (layer << 11) + x + col0]);
                }
            }
        }
    }
}

/* Copies the current map's tile layers into the map object's buffer (unkA8): layer 1 and layer 2 (0x800 entries
 * each), then layer 3 (0x400 entries) when the area has a layer 3 variant. The layer sets come from the area entry. */
void load_map_tilemap_layers(struct MapObj *obj, u32 mode)
{
    u16 i;
    u8 map;
    const u8 *base;
    const u32 *sets;
    const struct MapLayerPair *layers;
    const u16 *src;
    u8 variant;

    base = (const u8 *)gLayerSets;
    sets = gLayerSets;
    map = gAreaLayerCfg[4];
    layers = (const struct MapLayerPair *)gTblMapLayers;
    src = (const u16 *)(base + sets[layers[map].layer1]);
    for (i = 0; i <= 0x7FF; i++)
    {
        ((u16 *)obj->angle)[i] = src[i];
    }
    src = (const u16 *)(base + sets[((const struct MapLayerPair *)gTblMapLayers)[map].layer2]);
    for (i = 0; i <= 0x7FF; i++)
    {
        ((u16 *)obj->angle)[0x800 + i] = src[i];
    }
    variant = gAreaLayerCfg[0xA];
    if (variant != 0)
    {
        src = (const u16 *)((const u8 *)gLayer3Sets + gLayer3Sets[gLayer3Table[variant].set]);
        for (i = 0; i <= 0x3FF; i++)
        {
            ((u16 *)obj->angle)[0x1000 + i] = src[i];
        }
    }
}

/*
 * Draws metatile `tile` (4 tilemap entries: top-left, top-right, bottom-left, bottom-right) at
 * metatile column col, row row into BG layer `layer` of the map's tilemap buffer. A layer is
 * 64 x 32 tiles (0x800 entries): two 32 x 32 screen blocks side by side, so bit 4 of col picks the
 * right one (+0x400) and the low 4 bits of col and row the place in it.
 */
void draw_metatile_2x2(struct MetatileMapObj *map, u16 layer, s16 col, s16 row, u32 tileArg)
{
    register u32 y asm("r5") = (u16)row;
    u16 tile = tileArg;
    u16(*metatiles)[4] = map->metatiles;
    u16 top;
    u16 bottom;

    if ((col & 0x10) == 0)
    {
        int mask = 0xF;
        int base = layer << 11;
        int ym = y & mask;
        top = base + (ym << 6) + ((col & mask) << 1);
        bottom = base + (((ym << 1) + 1) << 5) + ((col & mask) << 1);
    }
    else
    {
        int mask = 0xF;
        int base = layer << 11;
        int ym = y & mask;
        top = base + (ym << 6) + ((col & mask) << 1) + 0x400;
        bottom = base + (((ym << 1) + 1) << 5) + ((col & mask) << 1) + 0x400;
    }
    map->bgBuf[top] = metatiles[tile][0];
    map->bgBuf[top + 1] = metatiles[tile][1];
    map->bgBuf[bottom] = metatiles[tile][2];
    map->bgBuf[bottom + 1] = metatiles[tile][3];
}

void scroll_map_slot(struct TrackObj *obj, u16 slot, s16 a, s16 b)
{
    u8 wrap = obj->flags[slot] & 0x40;
    s16 oldCol;
    s16 oldRow;
    s16 oldDstCol;
    s16 oldDstRow;
    s16 newCol;
    s16 newDstCol;
    s16 newDstRow;
    s16 newRow;
    s16 i;
    if (!wrap)
    {
        oldCol = ((s16)obj->posA[slot]) >> 4;
        oldRow = ((s16)obj->posB[slot]) >> 4;
        obj->posA[slot] = ((s16)obj->posA[slot]) + a;
        obj->posB[slot] = ((s16)obj->posB[slot]) + b;
        if (((s16)obj->posA[slot]) < 0)
        {
            obj->posA[slot] = 0;
        }
        else if (((s16)obj->posA[slot]) > (obj->widthPx[slot] - 0xF0))
        {
            obj->posA[slot] = obj->widthPx[slot] - 0xF0;
        }
        if (((s16)obj->posB[slot]) < 0)
        {
            obj->posB[slot] = 0;
        }
        else if (((s16)obj->posB[slot]) > (obj->heightPx[slot] - 0xA0))
        {
            obj->posB[slot] = obj->heightPx[slot] - 0xA0;
        }
        newCol = ((s16)obj->posA[slot]) >> 4;
        newRow = ((s16)obj->posB[slot]) >> 4;
        if (newCol > oldCol)
        {
            for (i = oldCol + 1; i <= newCol; i++)
            {
                if (i < (obj->mapCols[slot] - 16))
                {
                    ((void (*)(struct MetatileMapObj *, u16, s16, s16))redraw_metatile_column)(
                        (struct MetatileMapObj *)obj, slot, i + 16, newRow - 1);
                }
            }
        }
        else if (newCol < oldCol)
        {
            for (i = oldCol - 1; i >= newCol; i--)
            {
                if (i > 0)
                {
                    ((void (*)(struct MetatileMapObj *, u16, s16, s16))redraw_metatile_column)(
                        (struct MetatileMapObj *)obj, slot, i - 1, newRow - 1);
                }
            }
        }
        if (newRow > oldRow)
        {
            for (i = oldRow + 1; i <= newRow; i++)
            {
                if (i < (obj->mapRows[slot] - 11))
                {
                    redraw_metatile_row((struct MetatileMapObj *)obj, slot, newCol - 1, i + 11);
                }
            }
        }
        else if (newRow < oldRow)
        {
            for (i = oldRow - 1; i >= newRow; i--)
            {
                if (i > 0)
                {
                    redraw_metatile_row((struct MetatileMapObj *)obj, slot, newCol - 1, i - 1);
                }
            }
        }
        obj->dstA[slot] = obj->posA[slot];
        obj->dstB[slot] = obj->posB[slot];
    }
    else
    {
        oldDstCol = ((s16)obj->dstA[slot]) >> 4;
        oldDstRow = ((s16)obj->dstB[slot]) >> 4;
        obj->dstA[slot] = ((s16)obj->dstA[slot]) + a;
        obj->dstB[slot] = ((s16)obj->dstB[slot]) + b;
        newDstCol = ((s16)obj->dstA[slot]) >> 4;
        newDstRow = ((s16)obj->dstB[slot]) >> 4;
        oldCol = ((s16)obj->posA[slot]) >> 4;
        oldRow = ((s16)obj->posB[slot]) >> 4;
        obj->posA[slot] = ((s16)obj->posA[slot]) + a;
        obj->posB[slot] = ((s16)obj->posB[slot]) + b;
        if (((s16)obj->posA[slot]) < 0)
        {
            obj->posA[slot] += obj->widthPx[slot];
        }
        else if (((s16)obj->posA[slot]) >= obj->widthPx[slot])
        {
            obj->posA[slot] -= obj->widthPx[slot];
        }
        if (((s16)obj->posB[slot]) < 0)
        {
            obj->posB[slot] += obj->heightPx[slot];
        }
        else if (((s16)obj->posB[slot]) >= obj->heightPx[slot])
        {
            obj->posB[slot] -= obj->heightPx[slot];
        }
        newCol = ((s16)obj->posA[slot]) >> 4;
        newRow = ((s16)obj->posB[slot]) >> 4;
        if ((a > 0) && (newDstCol != oldDstCol))
        {
            for (i = 0; i < ((a / 16) + 1); i++)
            {
                redraw_map_column((struct MapLayers *)obj, slot, ((oldCol + 16) + i) % obj->mapCols[slot],
                                  newRow - 1, (oldDstCol + 16) + i, newDstRow - 1);
            }
        }
        else if ((a < 0) && (newDstCol != oldDstCol))
        {
            a = -a;
            for (i = 0; i < ((a / 16) + 1); i++)
            {
                redraw_map_column((struct MapLayers *)obj, slot, ((oldCol - 1) - i) % obj->mapCols[slot],
                                  newRow - 1, (oldDstCol - 1) - i, newDstRow - 1);
            }
        }
        if ((b > 0) && (newDstRow != oldDstRow))
        {
            for (i = 0; i < ((b / 16) + 1); i++)
            {
                ((void (*)(struct MapLayers *, u16, s16, s16, s16, s16))redraw_map_row)(
                    (struct MapLayers *)obj, slot, newCol - 1, ((oldRow + 11) + i) % obj->mapRows[slot],
                    newDstCol - 1, (oldDstRow + i) + 11);
            }
        }
        else if ((b < 0) && (newDstRow != oldDstRow))
        {
            b = -b;
            for (i = 0; i < ((b / 16) + 1); i++)
            {
                ((void (*)(struct MapLayers *, u16, s16, s16, s16, s16))redraw_map_row)(
                    (struct MapLayers *)obj, slot, newCol - 1, ((oldRow - 1) - i) % obj->mapRows[slot],
                    newDstCol - 1, (oldDstRow - i) - 1);
            }
        }
    }
}

struct SysWords
{
    u16 unk0;
    u16 unk2;
};

struct MapStateDD0
{
    u8 bytes[12];
    u16 half[4];
};

extern void *const gSceneDataPtrTable[];
extern const u8 gClassDc68[];
extern const u8 gMapObjLoadClass[];
extern const u8 gTilePtrNone[];
extern const u8 gCollisionGrids[];
extern const u8 gHeapTagObjBuf6c[];
extern const u8 gHeapTagObjBuf74[];
extern const u8 gHeapTagObjBuf68[];
extern const u8 gHeapTagObjBuf70[];
extern const u8 gHeapTagObjBuf78[];
extern u8 gCurAreaEntry[];

/* The track map object (redraw_track_tiles, obj_setup_track_layouts, obj_rebuild_map_tiles): it starts like
   struct MapLayers, and 0x6C and 0x74 hold its buffers. */
struct TrackMapLayers
{
    u8 filler0[0x1E];
    u16 selector;
    u8 filler20[0x26 - 0x20];
    u16 lastMapCols; /* mapCols of the last layer obj_setup_track_layouts loaded */
    u16 lastMapRows;
    u16 stride[3];  /* metatiles per map row of each layer */
    u16 rows[3];    /* mapRows, cut to 8 bits */
    u16 pixelW[3];  /* mapCols * 16 */
    u16 pixelH[3];  /* mapRows * 16 */
    u16 mapCols[3]; /* map width in metatiles */
    u16 mapRows[3]; /* map height in metatiles */
    u16 posA[3];    /* scroll position in pixels (struct TrackObj's posA/posB) */
    u16 posB[3];
    u8 filler5A[0x6C - 0x5A];
    u16 *trackMap;  /* 3 layers of 0x800 entries, cleared by obj_rebuild_map_tiles */
    u8 filler70[4];
    void *unk74;    /* 0x2800-byte buffer, cleared by obj_rebuild_map_tiles */
};

extern const struct SelRecord gSelTable[];
extern const u8 gObjectPalettesA[];
extern const u8 gObjectPalettesB[];
extern const u8 gPalIndexTable[];

/* Redraws the part of one metatile layer's row that is on screen into the BG buffer: the 16-tile
 * block for column col (left or right half of the 32-tile map), two tile rows at row. Sets
 * obj->bgDirty. Does nothing when the layer has no layout for the current selector. */
void redraw_metatile_row(struct MetatileMapObj *obj, u16 slot, s16 col, s16 row)
{
    u16(*metatiles)[4];
    u16 topLeft;
    u16 bottomLeft;
    u16 topRight;
    u16 bottomRight;
    u8 *columnTable;
    u16 stride;
    u16 tileIdx;
    u16 i;
    u16 x;
    s32 signedCol;
    s32 signedRow;
    int colInBlock;
    int rowInBlock;
    s32 rowStart;
    s32 firstIdx;

    metatiles = obj->metatiles;
    obj->bgDirty = 1;
    signedCol = (s16)col;
    colInBlock = signedCol & 0xF;
    signedRow = (s16)row;
    rowInBlock = signedRow & 0xF;
    topLeft = (slot << 11) + (rowInBlock << 6);
    bottomLeft = (slot << 11) + ((rowInBlock * 2 + 1) << 5);
    topRight = ((slot << 11) + (rowInBlock << 6)) + 0x400;
    bottomRight = ((slot << 11) + ((rowInBlock * 2 + 1) << 5)) + 0x400;
    columnTable = (u8 *)gColumnTable;
    if (*(u16 *)(columnTable + (((2 - slot) << 1) + (obj->selector << 3))) == 0xFFFF)
        return;
    stride = obj->layerCols[slot];
    if (signedCol < 0)
        col = 0;
    rowStart = (slot << 11) + signedRow * stride;
    firstIdx = (s16)col + rowStart;
    tileIdx = firstIdx;
    for (i = 0; i < 18; i++)
    {
        x = i + col;
        if (x & 0x10)
        {
            x &= 0xF;
            obj->bgBuf[topRight + (x << 1)] = metatiles[obj->tilemap[tileIdx + i]][0];
            obj->bgBuf[topRight + (x << 1) + 1] = metatiles[obj->tilemap[tileIdx + i]][1];
            obj->bgBuf[bottomRight + (x << 1)] = metatiles[obj->tilemap[tileIdx + i]][2];
            obj->bgBuf[bottomRight + (x << 1) + 1] = metatiles[obj->tilemap[tileIdx + i]][3];
        }
        else
        {
            x &= 0xF;
            obj->bgBuf[topLeft + (x << 1)] = metatiles[obj->tilemap[tileIdx + i]][0];
            obj->bgBuf[topLeft + (x << 1) + 1] = metatiles[obj->tilemap[tileIdx + i]][1];
            obj->bgBuf[bottomLeft + (x << 1)] = metatiles[obj->tilemap[tileIdx + i]][2];
            obj->bgBuf[bottomLeft + (x << 1) + 1] = metatiles[obj->tilemap[tileIdx + i]][3];
        }
    }
}

/* Redraws one metatile layer's column into the BG buffer: the 13 metatile rows from row down (wrapping
   every 16 rows) at column col, in the left or right 16-tile half of the 32-tile map by bit 4 of the
   column. Sets obj->bgDirty. Does nothing when the layer has no layout for the current selector. */
void redraw_metatile_column(struct MetatileMapObj *obj, u16 slot, u16 col, u16 row)
{
    u16(*metatiles)[4];
    u16 leftBase;
    u16 rightBase;
    u8 *columns;
    u16 stride;
    u16 tileIdx;
    u16 i;
    register s32 signedCol asm("r12");
    s32 signedRow;
    int colInBlock;
    u32 rowOfs;
    u32 half;
    u32 dst;
    metatiles = obj->metatiles;
    obj->bgDirty = 1;
    signedCol = (s16)col;
    colInBlock = signedCol & 0xF;
    signedRow = (s16)row;
    leftBase = (slot << 11) + (colInBlock << 1);
    rightBase = ((slot << 11) + (colInBlock << 1)) + 0x400;
    columns = (u8 *)gColumnTable;
    if ((*((u16 *)(columns + (((2 - slot) << 1) + (obj->selector << 3))))) == 0xFFFF)
    {
        return;
    }
    stride = obj->layerCols[slot];
    if (signedRow < 0)
    {
        row = 0;
    }
    tileIdx = ((slot << 11) + (stride * ((s16)row))) + signedCol;
    for (i = 0; i < 13; i++)
    {
        rowOfs = ((i + row) & 0xF) << 6;
        half = signedCol & 0x10;
        if (half)
        {
            half = rightBase;
        }
        else
        {
            half = leftBase;
        }
        dst = half + (rowOfs & 0xFFFFu);
        obj->bgBuf[dst] = metatiles[obj->tilemap[tileIdx]][0];
        obj->bgBuf[dst + 1] = metatiles[obj->tilemap[tileIdx]][1];
        obj->bgBuf[dst + 0x20] = metatiles[obj->tilemap[tileIdx]][2];
        obj->bgBuf[dst + 0x21] = metatiles[obj->tilemap[tileIdx]][3];
        tileIdx += stride;
    }
}

void redraw_map_row(struct MapLayers *obj, u16 slot, u16 col, u16 row, u16 dstCol, u16 dstRow)
{
    u16 stride;
    u16 i;
    u16 n;
    const u8 *cols;
    u16 y;

    obj->redrawn579 = 1;
    cols = gColumnTable;
    if (*(u16 *)(cols + (((2 - slot) << 1) + (obj->selector << 3))) == 0xFFFF)
        return;
    stride = obj->stride[slot];
    if ((s16)row < 0)
    {
        n = obj->mapRows[slot];
        y = n + row;
    }
    else
    {
        if ((s16)row >= obj->mapRows[slot])
            row -= obj->mapRows[slot];
        y = row;
    }
    if ((s16)col < 0)
    {
        n = obj->mapCols[slot];
        col = n + col;
    }
    else if ((s16)col >= obj->mapCols[slot])
        col -= obj->mapCols[slot];
    for (i = 0; i < 18; i++)
    {
        s32 dy = dstRow << 16;
        s32 off = stride * (s16)y;
        s16 x = (s16)(i + col) % obj->mapCols[slot];
        /* This call passes the screen position as full words. */
        ((void (*)(struct MetatileMapObj *, u32, s32, s32, u16))draw_metatile_2x2)(
            (struct MetatileMapObj *)obj, slot, (s16)(i + dstCol), dy >> 16,
            obj->tilemap[(slot << 11) + off + x]);
    }
}

/* Redraws one 2-tile-wide column of a scrolling layer's metatile map, 13 metatiles tall, at screen column dstCol
   from map column col (both wrapped around the layer's size), starting at map row row (the screen row is dstRow).
   Columns the column table marks 0xFFFF are not drawn. Also sets the map's redraw flag. */
void redraw_map_column(struct MapLayers *map, u16 layer, s16 col, s16 row, s16 dstCol, s16 dstRow)
{
    u8 *columnTable;
    u16 layerStride;
    u16 i;
    u16 size;
    s16 mapRow;
    s16 mapCol;

    map->redrawn579 = 1;
    columnTable = (u8 *)gColumnTable;
    if (*(u16 *)(columnTable + (((2 - layer) << 1) + (map->selector << 3))) == 0xFFFF)
        return;
    layerStride = map->stride[layer];
    if ((s16)row < 0)
    {
        size = map->mapRows[layer];
        row = size + row;
    }
    else if ((s16)row >= map->mapRows[layer])
        row -= map->mapRows[layer];
    if ((s16)col < 0)
    {
        size = map->mapCols[layer];
        col = size + col;
    }
    else if ((s16)col >= map->mapCols[layer])
        col -= map->mapCols[layer];
    mapCol = col;
    for (i = 0; i < 13; i++)
    {
        mapRow = (s16)(i + row) % map->mapRows[layer];
        draw_metatile_2x2((struct MetatileMapObj *)map, layer, (s16)dstCol, (s16)(i + dstRow),
                          map->tilemap[(layer << 11) + mapRow * layerStride + mapCol]);
    }
}

// Overwrites one field of the current area entry (gAreaLayerCfg, the IWRAM copy of a
// gAreaEntryTable entry). Fields are numbered 0: byte 0x00, 1-10: bytes 0x02-0x0B,
// 11-14: the u16 halves at 0x0C-0x12, 15: byte 0x14, 16: byte 0x01.
void map_state_set_field_by_index(u32 unused, u8 field, u16 value)
{
    switch (field)
    {
    case 0:
        gAreaLayerCfg[0] = value;
        break;
    case 1:
        gAreaLayerCfg[2] = value;
        break;
    case 2:
        gAreaLayerCfg[3] = value;
        break;
    case 3:
        gAreaLayerCfg[4] = value;
        break;
    case 4:
        gAreaLayerCfg[5] = value;
        break;
    case 5:
        gAreaLayerCfg[6] = value;
        break;
    case 6:
        gAreaLayerCfg[7] = value;
        break;
    case 7:
        gAreaLayerCfg[8] = value;
        break;
    case 8:
        gAreaLayerCfg[9] = value;
        break;
    case 9:
        gAreaLayerCfg[10] = value;
        break;
    case 10:
        gAreaLayerCfg[11] = value;
        break;
    case 11:
        ((struct MapStateDD0 *)gAreaLayerCfg)->half[0] = value;
        break;
    case 12:
        ((struct MapStateDD0 *)gAreaLayerCfg)->half[1] = value;
        break;
    case 13:
        ((struct MapStateDD0 *)gAreaLayerCfg)->half[2] = value;
        break;
    case 14:
        ((struct MapStateDD0 *)gAreaLayerCfg)->half[3] = value;
        break;
    case 15:
        gAreaLayerCfg[20] = value;
        break;
    case 16:
        gAreaLayerCfg[1] = value;
    }
}

/* Sets the scroll target (x, y). The main layer (2) follows the target exactly; the other two
 * layers scroll at their own rate from their base position, clamped to their map size. Then the
 * scroll values are written to the BG offset shadow registers, and the map columns are redrawn. */
void obj_set_scroll_target(struct ScrollObj *obj, u16 x, u16 y)
{
    s16 layer;
    register vu16 *p asm("r3");
    register vu16 *q asm("r1");

    obj->targetX = x;
    obj->targetY = y;
    for (layer = 2; layer >= 0; layer--)
    {
        if (layer != 2 && !(obj->flags[layer] & 0x80))
        {
            obj->camX[layer] = obj->baseX[layer] + ((obj->scrollX[2] * obj->rateX[layer]) >> 2);
            obj->camY[layer] = obj->baseY[layer] + ((obj->scrollY[2] * obj->rateY[layer]) >> 2);
            if (obj->camX[layer] < 0)
                obj->camX[layer] = 0;
            else if (obj->camX[layer] > obj->width[layer] - 0xF0)
                obj->camX[layer] = obj->width[layer] - 0xF0;
            if (obj->camY[layer] < 0)
                obj->camY[layer] = 0;
            else if (obj->camY[layer] > obj->height[layer] - 0xA0)
                obj->camY[layer] = obj->height[layer] - 0xA0;
            obj->scrollX[layer] = obj->camX[layer];
            obj->scrollY[layer] = obj->camY[layer];
        }
        else
        {
            obj->camX[layer] = obj->targetX;
            obj->camY[layer] = obj->targetY;
            obj->scrollX[layer] = obj->targetX;
            obj->scrollY[layer] = obj->targetY;
        }
        obj->unk66[layer] = 0;
        obj->unk6C[layer] = 0;
    }
    p = &gBg1HOfsShadow;
    *p = 0x1FF & obj->scrollX[0];
    p += 2;
    *p = 0x1FF & obj->scrollX[1];
    {
        register vu16 *bg3 asm("r2") = &gBg3HOfsShadow;
        *bg3 = 0x1FF & obj->scrollX[2];
    }
    q = &gBg1VOfsShadow;
    *q = *(u8 *)&obj->scrollY[0];
    q += 2;
    *q = *(u8 *)&obj->scrollY[1];
    q += 2;
    *q = *(u8 *)&obj->scrollY[2];
    redraw_map_columns((struct MapLayers *)obj);
    obj->bgDirty = 1;
}

/*
 * Constructor of the map loader task (class gMapObjLoadClass; obj_free_buffers_and_remove is its
 * destructor). Inserts the task, starts the loading phase at -5 (see obj_load_step), keeps the
 * area index and the extra argument, allocates and clears its three buffers (0x3000 bytes at
 * obj + 0x68, 0x6000 for the tileset graphics at +0x70, 0x200 for the palette at +0x78), copies
 * the area's gAreaEntryTable entry to gCurAreaEntry (bit 15 of the index is a flag) and zeroes
 * the layers' scroll positions at +0x4E..+0x64.
 */
u8 *obj_init_task_and_buffers(u8 *obj, u8 prio, u8 *arg, u16 areaIndex, u16 extra)
{
    u32 zero;
    u32 clear;
    u16 firstPhase;

    task_insert((struct ListNode *)obj, prio, arg);
    *(const u8 **)(obj + 0x18) = gMapObjLoadClass;
    clear = 0;
    firstPhase = -5;
    *(u16 *)(obj + 0x1C) = firstPhase;
    *(u16 *)(obj + 0x1E) = areaIndex;
    *(u16 *)(obj + 0x22) = clear;
    *(u16 *)(obj + 0x24) = clear;
    *(u16 *)(obj + 0x7C) = extra;
    *(void **)(obj + 0x68) = heap_alloc(0x3000, 1, gHeapTagObjBuf68, 0);
    *(void **)(obj + 0x70) = heap_alloc(0x6000, 1, gHeapTagObjBuf70, 0);
    *(void **)(obj + 0x78) = heap_alloc(0x200, 1, gHeapTagObjBuf78, 0);
    /* fill each buffer with zero words (cpu_fast_set: bit 24 = fill, low bits = word count) */
    zero = clear;
    cpu_fast_set(&zero, *(void **)(obj + 0x68), 0x01000000 | (0x3000 / 4));
    zero = clear;
    cpu_fast_set(&zero, *(void **)(obj + 0x70), 0x01000000 | (0x6000 / 4));
    zero = clear;
    cpu_fast_set(&zero, *(void **)(obj + 0x78), 0x01000000 | (0x200 / 4));
    *(struct Block24 *)gCurAreaEntry = *(struct Block24 *)&gAreaEntryTable[*(u16 *)(obj + 0x1E) & 0x7FFF];
    *(u16 *)(obj + 0x52) = clear;
    *(u16 *)(obj + 0x50) = clear;
    *(u16 *)(obj + 0x4E) = clear;
    *(u16 *)(obj + 0x58) = clear;
    *(u16 *)(obj + 0x56) = clear;
    *(u16 *)(obj + 0x54) = clear;
    *(u16 *)(obj + 0x5E) = clear;
    *(u16 *)(obj + 0x5C) = clear;
    *(u16 *)(obj + 0x5A) = clear;
    *(u16 *)(obj + 0x64) = clear;
    *(u16 *)(obj + 0x62) = clear;
    *(u16 *)(obj + 0x60) = clear;
    return obj;
}

/*
 * One step of the map loader's loading phases (the u16 at obj + 0x1C counts up from -5 to 0):
 * -5 copies the area's palette block and requests part 0 of the tileset's graphics into the
 * buffer at obj + 0x70; -4 and -3 wait for the previous copy, then request parts 1 and 2 to
 * +0x2000 and +0x4000; -2 waits for the last one; -1 rebuilds the map's tiles.
 */
void obj_load_step(u8 *obj)
{
    const u8 *gfx;
    const u32 *offsets;
    u32 tileset;
    u32 entry;
    u32 zero;
    u32 state;

    gfx = gTbase;
    offsets = (const u32 *)gfx;
    tileset = gCurAreaEntry[3];
    switch ((s16)(*(u16 *)(obj + 0x1C) + 5))
    {
    case 0:
        obj_copy_rom_block(obj);
        zero = 0;
        gTileUnpackJob[0] = zero;
        {
            register const u8 *list asm("r0") = gLoadList;
            entry = list[tileset * 4];
        }
        if (entry != 0xFF)
        {
            gTileUnpackJob[1] = (u32)(gfx + offsets[entry]);
            gTileUnpackJob[2] = *(u32 *)(obj + 0x70);
            gTileUnpackJob[3] = zero;
            table_register((struct UnpackJob *)gTileUnpackJob);
        }
        (*(u16 *)(obj + 0x1C))++;
        break;
    case 1:
    {
        u32 *req = gTileUnpackJob;

        state = req[0];
        if (state != 0)
            break;
        {
            register const u8 *list asm("r0") = gLoadList;
            u32 i = tileset * 4 + 1;
            entry = *(const u8 *)(i + (u32)list);
        }
        if (entry != 0xFF)
        {
            req[1] = (u32)(gfx + offsets[entry]);
            req[2] = *(u32 *)(obj + 0x70) + 0x2000;
            req[3] = state;
            table_register((struct UnpackJob *)req);
        }
        (*(u16 *)(obj + 0x1C))++;
        break;
    }
    case 2:
    {
        u32 *req = gTileUnpackJob;

        state = req[0];
        if (state != 0)
            break;
        {
            register const u8 *list asm("r0") = gLoadList;
            u32 i = tileset * 4 + 2;
            entry = *(const u8 *)(i + (u32)list);
        }
        if (entry != 0xFF)
        {
            req[1] = (u32)(gfx + offsets[entry]);
            req[2] = *(u32 *)(obj + 0x70) + 0x4000;
            req[3] = state;
            table_register((struct UnpackJob *)req);
        }
        (*(u16 *)(obj + 0x1C))++;
        break;
    }
    case 3:
        if (gTileUnpackJob[0] != 0)
            break;
        (*(u16 *)(obj + 0x1C))++;
        break;
    case 4:
        obj_rebuild_map_tiles(obj);
        (*(u16 *)(obj + 0x1C))++;
        break;
    }
}

/* Redraws the on-screen tiles of each track layer: the 17x13 metatile window around the layer's
 * scroll position, trimmed at the top, left, right and bottom edges of the map, through
 * draw_metatile_pal. Layers without a layout are skipped. */
void redraw_track_tiles(u8 *obj)
{
    struct TrackMapLayers *map = (struct TrackMapLayers *)obj;
    u16 layer;
    u16 stride;
    int rows;
    u16 cols;
    s16 firstCol;
    s16 firstRow;
    s16 col;
    s16 row;
    u8 *columnTable;

    for (layer = 0; layer < 3; layer++)
    {
        columnTable = (u8 *)gColumnTable;
        if (*(u16 *)(columnTable + (((2 - layer) << 1) + (map->selector << 3))) == 0xFFFF)
            continue;
        stride = map->stride[layer];
        firstCol = ((s16)map->posA[layer] >> 4) - 1;
        firstRow = ((s16)map->posB[layer] >> 4) - 1;
        cols = 17;
        rows = 13;
        if (((s16)map->posA[layer] >> 4) == 0)
        {
            cols = 16;
            firstCol++;
        }
        if (((s16)map->posA[layer] >> 4) + 15 > map->mapCols[layer])
            cols--;
        if (((s16)map->posB[layer] >> 4) == 0)
        {
            rows = 12;
            firstRow++;
        }
        if (((s16)map->posB[layer] >> 4) + 10 > map->mapRows[layer])
            cols--;
        for (row = 0; row < rows; row++)
        {
            for (col = 0; col < cols; col++)
            {
                draw_metatile_pal((u8 *)map, layer, (s16)(col + firstCol), (s16)(row + firstRow),
                                  map->trackMap[(row + firstRow) * stride + (layer << 11) + col + firstCol]);
            }
        }
    }
}

/* Draws one metatile (four tiles, 2x2) into the layer's top and bottom tile rows at window cell
   (col, screenRow), with the object's palette in bits 12-15 of each tile. Its tilemap and metatile
   table are at obj + 0x68 and obj + 0x74; the palette number is the u16 at obj + 0x7C. */
void draw_metatile_pal(u8 *obj, u16 layer, s32 col, s32 screenRow, u16 metatileIndex)
{
    u16 topEntry;
    u16 bottomEntry;
    u16 pal;
    u32 tilemap;
    u32 metatiles;
    u16 *top;
    u16 *bottom;
    u16 *metatile;

    metatiles = *(u32 *)(obj + 0x74);
    {
        int mask = 0xF;
        int base = layer << 10;
        int r = screenRow & mask;
        topEntry = base + (r << 6) + ((col & mask) << 1);
        bottomEntry = base + (((r << 1) + 1) << 5) + ((col & mask) << 1);
    }
    pal = *(u16 *)(obj + 0x7C) << 12;
    tilemap = *(u32 *)(obj + 0x68);
    top = (u16 *)(topEntry * 2 + tilemap);
    metatile = (u16 *)(metatileIndex * 8 + metatiles);
    top[0] = pal + metatile[0];
    top[1] = pal + metatile[1];
    bottom = (u16 *)(bottomEntry * 2 + tilemap);
    bottom[0] = pal + metatile[2];
    bottom[1] = pal + metatile[3];
}

/* Fills the track map for the three background layers from the layouts chosen by the
 * selector: each layout gives its size in 15x10-tile blocks and its tiles as 2-bit-extended
 * groups of four. A layer with no layout copies the sizes of layer 2. */
void obj_setup_track_layouts(u8 *obj)
{
    struct TrackMapLayers *m = (struct TrackMapLayers *)obj;
    const u8 *layouts = gLayouts;
    u16 y;
    u16 layer;
    const u16 *entry;
    const u8 *layout;
    s32 map_w;
    u8 stride_cols;
    u8 row_count;
    u16 x;
    u16 j;
    u16 src;
    u16 out_idx;
    u8 flags;
    u16 tile;
    const u8 *col_table;

    for (layer = 0; layer <= 2; layer++)
    {
        entry = (const u16 *)(gColumnTable + (((2 - layer) << 1) + (m->selector << 3)));
        if (*entry != 0xFFFF)
        {
            layout = layouts + ((const u32 *)gLayouts)[*entry];
            map_w = layout[0] * 15;
            if ((map_w & 3) == 0)
                m->stride[layer] = stride_cols = (map_w >> 2) << 2;
            else
                m->stride[layer] = stride_cols = ((map_w >> 2) + 1) << 2;
            m->rows[layer] = row_count = layout[1] * 10;
            m->lastMapCols = m->mapCols[layer] = layout[0] * 15;
            m->lastMapRows = m->mapRows[layer] = layout[1] * 10;
            m->pixelW[layer] = layout[0] * 15 * 16;
            m->pixelH[layer] = layout[1] * 10 * 16;
            src = 2;
            out_idx = 0;
            for (y = 0; y < row_count; y++)
            {
                for (x = 0; x < stride_cols; x += 4)
                {
                    flags = layout[src++];
                    for (j = 0; j < 4; j++)
                    {
                        tile = ((flags & 0xC0) << 2) | layout[src++];
                        m->trackMap[(layer << 11) + out_idx] = tile;
                        flags <<= 2;
                        out_idx++;
                    }
                }
            }
        }
    }
    for (layer = 0; layer <= 1; layer++)
    {
        col_table = gColumnTable;
        if (*(const u16 *)(col_table + (((2 - layer) << 1) + (m->selector << 3))) == 0xFFFF)
        {
            m->stride[layer] = m->stride[2];
            m->rows[layer] = m->rows[2];
            m->pixelW[layer] = m->pixelW[2];
            m->pixelH[layer] = m->pixelH[2];
            m->mapCols[layer] = m->mapCols[2];
            m->mapRows[layer] = m->mapRows[2];
        }
    }
}

/* Copies the two metatile layers of the current map (its gTblMapLayers pair, looked up by gCurAreaEntry[4])
 * into the object's tilemap buffer: layer 1 at the start, layer 2 in the second 0x800 halfwords. */
void copy_map_layers_12(u8 *obj, u32 unused)
{
    u16 i;
    u8 mapId;
    const u8 *setBase;
    const u32 *setOffsets;
    const struct MapLayerPair *layerPairs;
    const u16 *layer;

    setBase = (const u8 *)gLayerSets;
    setOffsets = gLayerSets;
    mapId = gCurAreaEntry[4];
    layerPairs = (const struct MapLayerPair *)gTblMapLayers;
    layer = (const u16 *)(setBase + setOffsets[layerPairs[mapId].layer1]);
    for (i = 0; i <= 0x7FF; i++)
    {
        (*(u16 **)(obj + 0x74))[i] = layer[i];
    }
    layer = (const u16 *)(setBase + setOffsets[((const struct MapLayerPair *)gTblMapLayers)[mapId].layer2]);
    for (i = 0; i <= 0x7FF; i++)
    {
        (*(u16 **)(obj + 0x74))[0x800 + i] = layer[i];
    }
}

extern const u8 gMapPalettesA[];
extern const u8 gMapPalettesB[];
extern const u8 gRomBlockTable[];

/* Copies the current map's BG palette set into the 0x78-byte buffer that obj points to at obj+0x78:
 * gMapPalettesB in link mode, else gMapPalettesA. The set starts with a table of offsets, and the
 * entry is picked by gRomBlockTable[the current area entry's palette byte]. */
void obj_copy_rom_block(u8 *obj)
{
    register const u8 *src asm("r2");
    if (gSys.linkMode != 1)
        goto use_default;
    src = gMapPalettesB;
    goto copy;
use_default:
    src = gMapPalettesA;
copy:
    cpu_fast_set(src + ((const u32 *)src)[gRomBlockTable[gCurAreaEntry[5]]], *(void **)(obj + 0x78), 0x78);
}

/* Rebuilds the map's track and metatile tile buffers: allocates both, clears them to zero, sets up the
 * track layouts, copies the map layers and redraws the track tiles, then frees the two buffers again. */
void obj_rebuild_map_tiles(u8 *obj)
{
    struct TrackMapLayers *map = (struct TrackMapLayers *)obj;
    u32 zero;

    map->trackMap = heap_alloc(0x3000, 1, gHeapTagObjBuf6c, 0);
    map->unk74 = heap_alloc(0x2800, 1, gHeapTagObjBuf74, 0);
    zero = 0;
    cpu_fast_set(&zero, map->trackMap, 0x01000C00);
    zero = 0;
    cpu_fast_set(&zero, map->unk74, 0x01000A00);
    obj_setup_track_layouts(obj);
    copy_map_layers_12(obj, 0);
    redraw_track_tiles(obj);
    if (map->unk74 != 0)
    {
        heap_free_a(map->unk74);
    }
    if (map->trackMap != 0)
    {
        heap_free_a(map->trackMap);
    }
}

/* Destructor of the map loader task (see obj_init_task_and_buffers): clears its class, frees the
   palette (+0x78), tileset graphics (+0x70) and layer buffer (+0x68) if they were allocated, and
   removes the task from the task list. kind is the list kind task_remove takes. */
void obj_free_buffers_and_remove(u8 *obj, u32 kind)
{
    void *buf;

    *(const u8 **)(obj + 0x18) = gMapObjLoadClass;
    buf = *(void **)(obj + 0x78);
    if (buf != 0)
    {
        heap_free_a(buf);
    }
    buf = *(void **)(obj + 0x70);
    if (buf != 0)
    {
        heap_free_a(buf);
    }
    buf = *(void **)(obj + 0x68);
    if (buf != 0)
    {
        heap_free_a(buf);
    }
    task_remove((struct ListNode *)obj, kind);
}

/* Returns byte 1 (unk1) of the gAreaEntryTable entry for area index `areaIdx`; the flag bit of the index
 * is not masked here. */
u8 area_entry_byte1(u32 unused, u16 areaIdx)
{
    return gAreaEntryTable[areaIdx].layout;
}

/* Returns the `area` byte of the gAreaEntryTable entry `idx` (`unused` is the callers' extra argument,
 * ignored). */
u8 area_table_lookup_0805A6EC(u32 unused, u16 idx)
{
    return gAreaEntryTable[idx].area;
}

/* Loads the current area: copies the 24-byte gAreaEntryTable entry areaIdx (the map's index, flag bit
 * cleared) into the IWRAM copy gAreaLayerCfg, which the map code reads for the area's settings. */
void map_obj_draw_load_map_state(struct MapLayers *obj, u16 areaIdx)
{
    *(struct Block24 *)gAreaLayerCfg = *(struct Block24 *)&gAreaEntryTable[areaIdx];
}

/* Returns entry index of the scene data pointer table (gSceneDataPtrTable). */
void *table_083b0dac(u16 index)
{
    return gSceneDataPtrTable[index];
}

/* Counts the gAreaEntryTable entries before the terminator: an entry whose first two bytes are both 0xFF. */
u16 count_area_entries(void)
{
    u32 count = 0;
    const struct AreaEntry *entry = gAreaEntryTable;

    while (entry->area != 0xFF && entry->layout != 0xFF)
    {
        entry++;
        count++;
    }
    return count;
}

/* Copies the scroll values of the object (+0x5A..+0x64) into the scroll shadows that are written to the BG
 * registers each frame: the three x values masked to 9 bits and the three y values as bytes. */
void write_scroll_shadows(u8 *obj)
{
    *(vu16 *)0x02000014 = 0x1FF & *(u16 *)(obj + 0x5A);
    *(vu16 *)0x02000018 = 0x1FF & *(u16 *)(obj + 0x5C);
    gBg3HOfsShadow = 0x1FF & *(u16 *)(obj + 0x5E);
    *(vu16 *)0x02000016 = obj[0x60];
    *(vu16 *)0x0200001A = obj[0x62];
    *(vu16 *)0x0200001E = obj[0x64];
}

static inline struct SysWords *sys_words(void)
{
    return (struct SysWords *)&gSys;
}

/* Copies the current area's palette block into the shadow palette: the B palette set while the
   busy bits (gSys+0x888, bits 1-2) say so, otherwise A. The block is found through the ROM block
   table by the area's byte 5. Then SysWords.unk2 (gSys+2) is set to 0x7FFF. */
void copy_rom_block_fixed_dst(struct MapLoaderObj *obj)
{
    register const u8 *palettes asm("r2");
    if (gSys.linkMode != 1)
        goto use_default;
    palettes = gMapPalettesB;
    goto copy;
use_default:
    palettes = gMapPalettesA;
copy:
    cpu_fast_set(palettes + ((const u32 *)palettes)[gRomBlockTable[gAreaLayerCfg[5]]], gBgPaletteShadow,
                 0x78);
    gSys.bgPalDirty = 0x7FFF;
}

/* Reloads a map object after a map change: writes its scroll shadows, loads the layout and the
 * tilemap layers (mode 0), recalculates its scaled position, then redraws the map columns. */
void obj_reload_map(u8 *obj)
{
    write_scroll_shadows(obj);
    load_map_layout(obj);
    load_map_tilemap_layers((struct MapObj *)obj, 0);
    calc_obj_scaled_pos((struct TrackObj *)obj);
    redraw_map_columns((struct MapLayers *)obj);
}

/* Copies the collision grid chosen by obj's column entry (index at +0x1E) into obj's tile buffer (+0x9C),
 * one row at a time: width at +0x26, height at +0x28. */
void obj_blit_tile_rows(u8 *obj)
{
    const u8 *grids = gCollisionGrids;
    const u8 *columnTable = gColumnTable;
    const u8 *entry;
    const u8 *src;
    s32 row;
    s32 col;

    entry = columnTable + *(u16 *)(obj + 0x1E) * 8;
    src = grids + *(u32 *)(grids + *(u16 *)(entry + 6) * 4);
    for (row = 0; row < *(u16 *)(obj + 0x28); row++)
    {
        for (col = 0; col < *(u16 *)(obj + 0x26); col++)
        {
            *(*(u8 **)(obj + 0x9C) + (row * *(u16 *)(obj + 0x26) + col)) =
                src[row * *(u16 *)(obj + 0x26) + col];
        }
    }
}

extern const u32 *const gRomPtrTableA0[];

/* Copies the map's 256-entry pointer list from ROM into the object's list at +0xA0 (read by
   obj_list_entry). The ROM block is gRomPtrTableA0 entry gAreaLayerCfg[6], the current area's. */
void obj_load_rom_block_a0(u8 *obj)
{
    u8 index = gAreaLayerCfg[6];
    const u32 *const *table = gRomPtrTableA0;
    const u32 *const *entry = &table[index];
    s32 i = 0;
    u32 *volatile *dst = (u32 *volatile *)(obj + 0xA0);
    const u32 *src = *entry;

    do
    {
        (*dst)[i] = *src++;
        i++;
    } while (i < 0x100);
}

/* Copies the track's entry from the two u16 tables at obj+0x36 and obj+0x3C into outA and outB. */
void copy_track_limits(u8 *obj, u16 track, u16 *outA, u16 *outB)
{
    u32 off = track * 2;
    u16 *p = (u16 *)(obj + 0x36);
    u16 *q;
    *outA = *(u16 *)((u8 *)p + off);
    q = (u16 *)(obj + 0x3C);
    *outB = *(u16 *)((u8 *)q + off);
}

/* Returns the address of entry idx (4-byte pointers) of the list at obj+0xA0. */
u32 obj_list_entry(u8 *obj, u8 idx)
{
    return *(u32 *)(obj + 0xA0) + idx * sizeof(u32);
}

/* Returns the table entry for the map cell at (x, y): cells are read from the map's cell buffer
   (+0x9C), and the cell's tile id picks the entry. Cells outside the map width (+0x46) and height
   (+0x4C) return gTilePtrNone. */
u32 tile_ptr_at(u8 *map, s16 x, s16 y)
{
    u16 cellIndex;
    u8 tileId;

    if (x < 0 || x >= *(u16 *)(map + 0x46) || y < 0 || y >= *(u16 *)(map + 0x4C))
    {
        return (u32)gTilePtrNone;
    }
    cellIndex = x + y * *(u16 *)(map + 0x26);
    tileId = *(*(u8 **)(map + 0x9C) + cellIndex);
    return obj_list_entry(map, tileId);
}

/* Returns the tile byte of map cell (x, y): the cell grid at map+0x9C, rows as wide as map+0x26. */
u8 get_obj_grid_byte(u8 *map, s16 x, s16 y)
{
    u16 cellIndex = x + y * *(u16 *)(map + 0x26);
    u8 *cells = *(u8 **)(map + 0x9C);
    return cells[cellIndex];
}

/* Reads one track's entry from the two u16 tables at obj+0x4E and obj+0x54 into *outA and *outB. */
void obj_read_track_entry(u8 *obj, u16 track, u16 *outA, u16 *outB)
{
    u32 off = track * 2;
    u16 *tableA = (u16 *)(obj + 0x4E);
    u16 *tableB;
    *outA = *(u16 *)((u8 *)tableA + off);
    tableB = (u16 *)(obj + 0x54);
    *outB = *(u16 *)((u8 *)tableB + off);
}

/* Clears the first 32 KiB of VRAM (BG character block 0) for a map object: cancels its pending DMA
 * into that block, frees its VRAM staging buffer at +0xA4 if it has one, then zero-fills the block. */
void obj_clear_vram(u8 *obj)
{
    u32 zero;
    void *staging;

    dma_cancel_request(VRAM);
    staging = *(void **)(obj + 0xA4);
    if (staging != 0)
    {
        heap_free_a(staging);
    }
    zero = 0;
    cpu_fast_set(&zero, (void *)VRAM, 0x01002000);
}

/* Empty destroy hook: nothing to free for this object type. */
void stub_nop_destroy_08cddc68(void)
{
}

/* Task destructor for the object whose class is gClassDc68: sets its class, frees the block embedded at
 * obj+0x20 (flag 2), then removes the object from task list `kind`. */
void map_obj_task_destroy(u8 *obj, u32 kind)
{
    *(const u8 **)(obj + 0x18) = gClassDc68;
    free_block_if_bit0(obj + 0x20, 2);
    task_remove((struct ListNode *)obj, kind);
}

/* Sets up a task object of class gClassDc68: inserts it into task list `kind` with `data`, sets its
 * class, and clears the flag byte (+0xA) of the block embedded at obj+0x20. Returns obj. */
u8 *init_vt_08cddc68(u8 *obj, u8 kind, u8 *data)
{
    task_insert((struct ListNode *)obj, kind, data);
    *(const u8 **)(obj + 0x18) = gClassDc68;
    clear_byte_0a(obj + 0x20);
    return obj;
}

extern const u8 gHeapTagMapObjBuf38[];
extern const u8 gHeapTagMapObjBuf3c[];
extern const u8 gHeapTagMapObjBuf44[];
extern const u8 gHeapTagMapObjBuf40[];
extern const u16 gBgShadowBits[];

/* Sets up a map object from its selector's gSelTable entry: its tilemap, chunk, metatile and graphics
 * buffers (allocated and cleared), its base position, and its scale and wave step (waveFlags bits
 * 4-5: 0 gives 4, 1 gives 1, 2 gives 2, 3 gives 8; bits 0-1 make Y or X 4 instead). Its two BG
 * control registers get the shadow bits for the screens in bgBits. */
struct MapLoaderObj *obj_setup_map_object(obj, kind, data, selector, x, y, spriteCtx)
struct MapLoaderObj *obj;
u8 kind;
u8 *data;
u16 selector;
u16 x;
u16 y;
void *spriteCtx;
{
    u32 zero;
    u8 bgIndex0;
    u8 bgIndex1;

    task_insert((struct ListNode *)obj, kind, data);
    obj->desc = (void *)gMapObjDescriptor;
    obj->spriteCtx = spriteCtx;
    obj->tilemap = heap_alloc(0x2000, 1, gHeapTagMapObjBuf38, 0);
    obj->chunks = heap_alloc(0x800, 1, gHeapTagMapObjBuf3c, 0);
    obj->metatiles = heap_alloc(0x800, 1, gHeapTagMapObjBuf44, 0);
    obj->gfx = heap_alloc(0x2000, 1, gHeapTagMapObjBuf40, 0);
    zero = 0;
    cpu_fast_set(&zero, obj->tilemap, 0x01000800);
    zero = 0;
    cpu_fast_set(&zero, obj->chunks, 0x01000200);
    zero = 0;
    cpu_fast_set(&zero, obj->metatiles, 0x01000200);
    zero = 0;
    cpu_fast_set(&zero, obj->gfx, 0x01000800);
    obj->phase = -4;
    obj->selector = selector;
    obj->accX = x;
    obj->accY = y;
    obj->impulseY = 0;
    obj->impulseX = 0;
    obj->baseX = (gSelTable[obj->selector].origin >> 4) << 5;
    obj->baseY = (gSelTable[obj->selector].origin & 0xF) << 4;
    switch (gSelTable[obj->selector].waveFlags & 0x30)
    {
    case 0:
        obj->scaleX = 4;
        obj->scaleY = 4;
        obj->waveStep = 4;
        break;
    case 0x10:
        obj->scaleX = 1;
        obj->scaleY = 1;
        obj->waveStep = 1;
        break;
    case 0x20:
        obj->scaleX = 2;
        obj->scaleY = 2;
        obj->waveStep = 2;
        break;
    case 0x30:
        obj->scaleX = 8;
        obj->scaleY = 8;
        obj->waveStep = 8;
        break;
    }
    if ((gSelTable[obj->selector].waveFlags & 3) == 1)
        obj->scaleY = 4;
    else if ((gSelTable[obj->selector].waveFlags & 3) == 2)
        obj->scaleX = 4;
    obj->wavePhase = 0;
    obj->posX = (((s16)obj->accX * obj->scaleX) >> 2) + obj->baseX;
    obj->posY = (((s16)obj->accY * obj->scaleY) >> 2) + obj->baseY;
    bgIndex0 = gSelTable[obj->selector].bgBits >> 4;
    bgIndex1 = gSelTable[obj->selector].bgBits & 0xF;
    *(vu16 *)0x02000008 = gBgShadowBits[bgIndex0] | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(26));
    *(vu16 *)0x0200000A = gBgShadowBits[bgIndex1] | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(28));
    return obj;
}

extern const u8 gSelAnimGfxParts[];

/* per gSelTable animIndex: the two parts of its graphics in gSelAnimGfxParts */
struct AnimGfxParts
{
    u8 part0;
    u8 part1;
    u8 filler2[2];
};
extern const struct AnimGfxParts gTblAnim[];

/* Map loader object, one step per frame. The first phases DMA the object's graphics into VRAM
 * through the request block gTileUnpackJob (part0 of the animation's graphics, then part1), wait
 * for each transfer to finish, and set up its sprites and animation (phase -1). After that it
 * moves: the impulse is added to the acceleration, and the position follows either the wave
 * table (waveFlags bit 7) or acceleration times scale. Then the animation and the scroll are
 * updated. */
void map_obj_update(struct MapLoaderObj *obj)
{
    const u8 *animGfx;
    const u32 *offsets;
    u8 animIndex;
    u32 status;
    u32 part;

    animGfx = gSelAnimGfxParts;
    offsets = (const u32 *)animGfx;
    animIndex = gSelTable[obj->selector].animIndex;
    switch (obj->phase)
    {
    case -4:
        gTileUnpackJob[0] = 0;
        part = gTblAnim[animIndex].part0;
        part = offsets[part];
        gTileUnpackJob[1] = (u32)(animGfx + part);
        gTileUnpackJob[2] = (u32)obj->gfx;
        gTileUnpackJob[3] = 0;
        table_register((struct UnpackJob *)gTileUnpackJob);
        obj->phase++;
        break;
    case -3:
        status = gTileUnpackJob[0];
        if (status != 0)
            break;
        cpu_fast_set(obj->gfx, (void *)0x06000000, 0x800);
        obj->phase++;
        gTileUnpackJob[0] = status;
        part = gTblAnim[animIndex].part1;
        part = offsets[part];
        gTileUnpackJob[1] = (u32)(animGfx + part);
        gTileUnpackJob[2] = (u32)obj->gfx;
        gTileUnpackJob[3] = status;
        table_register((struct UnpackJob *)gTileUnpackJob);
        break;
    case -2:
        if (gTileUnpackJob[0] != 0)
            break;
        cpu_fast_set(obj->gfx, (void *)0x06002000, 0x800);
        obj->phase++;
        break;
    case -1:
        map_obj_draw((u8 *)obj);
        map_loader_map_obj_setup_sprites(obj);
        map_anim_init(obj);
        obj->phase++;
        break;
    default:
        if (*(u32 *)&obj->impulseX != 0)
        {
            obj->accX += obj->impulseX;
            obj->accY += obj->impulseY;
        }
        if (gSelTable[obj->selector].waveFlags & 0x80)
        {
            obj->wavePhase += obj->waveStep;
            obj->posX +=
                gWaveX[gSelTable[obj->selector].waveFlags & 7] * (obj->wavePhase >> 2) + obj->impulseX;
            obj->posY +=
                gWaveY[gSelTable[obj->selector].waveFlags & 7] * (obj->wavePhase >> 2) + obj->impulseY;
            obj->wavePhase &= 3;
        }
        else
        {
            obj->posX = (((s16)obj->accX * obj->scaleX) >> 2) + obj->baseX;
            obj->posY = (((s16)obj->accY * obj->scaleY) >> 2) + obj->baseY;
        }
        obj->impulseY = 0;
        obj->impulseX = 0;
        map_anim_update(obj);
        map_obj_write_scroll(obj);
        break;
    }
}

/* Shows a map object's screen: writes its BG0/BG1 scroll (x at obj + 0x30/0x32, masked to 0-511;
 * y at obj + 0x34/0x36, masked to 0-255) to the IO register shadows at 0x02000010, loads and blits
 * its chunks and metatiles, copies 0x2000 bytes of tile graphics (obj + 0x38) to VRAM 0x0600D000,
 * then loads the 8 palettes of its gSelTable entry into the palette buffer (from gObjectPalettesA
 * when the gSys + 0x888 mode bits are 1, else gObjectPalettesB) and marks them all to upload. */
void map_obj_draw(u8 *obj)
{
    register const u8 *palettes asm("r5");
    vu16 *bg0Scroll;

    bg0Scroll = &gBg0HOfsShadow;
    *bg0Scroll = 0x1FF & *(u16 *)(obj + 0x30);
    gBg1HOfsShadow = 0x1FF & *(u16 *)(obj + 0x32);
    bg0Scroll += 1;
    *bg0Scroll = 0xFF & *(u16 *)(obj + 0x34);
    gBg1VOfsShadow = 0xFF & *(u16 *)(obj + 0x36);
    map_load_chunks((struct MapLoaderObj *)obj);
    map_load_metatiles((struct MapLoaderObj *)obj);
    map_blit_chunks((struct MapLoaderObj *)obj);
    dma_copy_or_queue(*(void **)(obj + 0x38), (void *)0x0600D000, 0x2000, 0x20, 0);
    if (gSys.linkMode != 1)
        goto use_b;
    palettes = gObjectPalettesA;
    goto copy;
use_b:
    palettes = gObjectPalettesB;
copy:
    /* each palette set starts with a table of offsets from its start */
    cpu_fast_set(palettes +
                     ((const u32 *)palettes)[gPalIndexTable[gSelTable[*(u16 *)(obj + 0x1E)].chunkIndex0]],
                 gBgPaletteShadow, 0x40);
    sys_words()->unk2 = 0x7FFF;
}

/* The map object's per-layer tilemap widths, in metatiles (struct MapLayers.stride in this file). */
struct MapLayerStrides
{
    u8 filler0[0x2A];
    u16 stride[3];
};

extern const u32 gObjectTilesets[];
extern const u32 gMetatileSets[];
extern const u32 gSpriteTable[];
extern void *gBg3LineBufA;
extern void *gBg3LineBufB;
extern const u8 gHeapTagDisplayBufA[];
extern const u8 gHeapTagDisplayBufB[];

extern const struct BgSlotEntry gBgSlotTable[];

extern const void *gAnimListTable[];
struct MenuTable;
extern const u16 gMetatileIndexTable[][2];
extern const u16 gChunkSetTable[][2];

/* A change to the map (gLayer3Table[gAreaLayerCfg[0xA]] lists the map's): tile rectangles put on BG
   layers 0-2 and on layer 3, kept once made by the event flag in the low 15 bits of flags. */
struct Layer3Entry
{
    void *rect0;    /* for map_put_rect, layer 0 (NULL: none) */
    void *rect1;
    void *rect2;
    void *rect3;    /* for put_layer3_rect */
    u16 flags;      /* bits 0-14: event flag LAYER3_FLAG_BASE + n, or LAYER3_NO_FLAG */
    u8 filler12[0x13 - 0x12];
    u8 last;        /* bit 7: the last entry of the list */
    u8 filler14[20 - 0x14];
};

#define LAYER3_NO_FLAG 0x7FFF
#define LAYER3_FLAG_BASE 0x720  /* event flags of the map changes (test_flag / set_flag) */

/* One of the map's 4 tile animations (map_anim_slots_step), 0x98 bytes each from obj + 0x48:
   every durations[frame] frames the next frame's tile rectangles are put on BG layers 0 and 1. */
struct MapTileAnim
{
    u8 active;
    u8 filler1;
    u8 frame;
    u8 timer;
    u8 frameCount;
    u8 filler5;
    u8 durations[16];
    u8 filler16[0x18 - 0x16];
    u16 *rects0[16]; /* map_blit_tile_rect, layer 0 (NULL: none) */
    u16 *rects1[16]; /* layer 1 */
};

struct MapTileAnimView
{
    u8 filler0[0x48];
    struct MapTileAnim anims[4];
};

/* One frame of a tile animation in ROM (map_anim_slots_load). */
struct MapTileAnimFrameDef
{
    u8 duration; /* bit 7: last frame */
    u8 filler1[3];
    u16 *rect0;
    u16 *rect1;
};

/* One tile animation of a map's list in ROM: up to 4, the last one has bit 7 of flags set. */
struct MapTileAnimDef
{
    u8 flags;
    u8 filler1[3];
    const struct MapTileAnimFrameDef *frames;
};

/* The maps' tile animation lists, picked by gSelTable[selector].filler4 (NULL: none). */
extern const struct MapTileAnimDef *const gMapTileAnimTable[];

/* One keyframe of a map's alpha-blend animation, packed in a word. */
struct BlendKeyframe
{
    u32 eva : 5;      /* BLDALPHA first-target coefficient */
    u32 evb : 5;      /* BLDALPHA second-target coefficient */
    u32 duration : 8; /* frames the keyframe is held */
    u32 last : 1;     /* last keyframe of the list (byte 2, bit 2) */
    u32 unused : 13;
};

/* MapLoaderObj.blendFlags */
#define BLEND_ANIM_ACTIVE 0x80
#define BLEND_ANIM_MODE_MASK 3
#define BLEND_ANIM_LOOP 0 /* after the last keyframe start again at the first */
#define BLEND_ANIM_PINGPONG 1 /* walk the keyframes forwards, then backwards */
/* bit of the keyframe's third byte that holds BlendKeyframe.last */
#define BLEND_KEY_LAST_BIT 4

/* gMapEntryTable[gAreaLayerCfg[9]]: the map's alpha-blend animation (map_refresh_entry). */
struct MapBlendEntry
{
    u16 target1 : 6; /* BLDCNT first-target layers */
    u16 target2 : 6; /* BLDCNT second-target layers */
    u16 mode : 4;    /* a BLEND_ANIM_* mode */
    u16 filler2;
    struct BlendKeyframe *keys; /* NULL: the map has none */
};
extern struct MapBlendEntry gMapEntryTable[];

extern const u32 gChunkGrids[];

/* Fills the map loader's chunk buffer for both layers (32 x 16 cells per layer). Each layer copies the
   grid of the chunk the map's chunk set gives it (gChunkSetTable); a layer with no chunk (0xFFFF) is cleared. */
void map_load_chunks(struct MapLoaderObj *loader)
{
    u8 *chunkGrids;
    u8 chunkSet;
    u16 layer;
    u16 row;
    u16 col;

    chunkGrids = (u8 *)gChunkGrids;
    chunkSet = gSelTable[loader->selector].chunkSet;
    for (layer = 0; layer <= 1; layer++)
    {
        u16 chunk = gChunkSetTable[chunkSet][layer];

        if (chunk != 0xFFFF)
        {
            u8 *grid = chunkGrids + gChunkGrids[chunk];

            row = 0;
            do
            {
                col = 0;
                do
                {
                    ((u16 *)loader->chunks)[(row << 5) + ((layer << 9) + col)] = grid[(row << 5) + col];
                    col++;
                } while (col <= 0x1F);
                row++;
            } while (row <= 0xF);
        }
        else
        {
            row = 0;
            do
            {
                col = 0;
                do
                {
                    ((u16 *)loader->chunks)[(row << 5) + ((layer << 9) + col)] = 0;
                    col++;
                } while (col <= 0x1F);
                row++;
            } while (row <= 0xF);
        }
    }
}

void map_blit_chunks(struct MapLoaderObj *obj)
{
    u32 set;
    u32 next;
    u32 nextRow;
    u16 layer;
    u16 row;
    u16 col;

    set = gSelTable[obj->selector].chunkSet;
    layer = 0;
    do
    {
        u16 chunk = gChunkSetTable[set][layer];

        next = layer + 1;
        if (chunk != 0xFFFF)
        {
            row = 0;
            do
            {
                col = 0;
                do
                {
                    map_blit_tile(obj, layer, (s16)col, (s16)row,
                                  *(u16 *)(((row << 5) + (layer << 9) + col) * 2 + (u32)obj->chunks));
                    nextRow = row + 1;
                    col++;
                } while (col <= 0x1F);
                row = nextRow;
            } while ((u16)nextRow <= 0xF);
        }
        layer = next & 0xFFFF;
    } while (layer <= 1);
}

/* Writes metatile `tile` (low 10 bits; four 8x8 tile entries) at metatile column `col`, row `row` of BG
   layer `layer`'s 64x32 tilemap buffer: the top two entries on one tile row, the bottom two on the next.
   Columns 16-31 land in the right-hand 32x32 screen (+0x400 entries). */
void map_blit_tile(struct MapLoaderObj *obj, u16 layer, s16 col, s16 row, u32 tile)
{
    register u32 metaRow asm("r5") = (u16)row;
    u16 topEntry;
    u16 bottomEntry;
    u32 tilemap;
    u32 metatiles;
    u16 *top;
    u16 *bottom;
    u16 *metatile;
    u32 index;

    index = (tile << 22) >> 22;
    metatiles = (u32)obj->metatiles;
    if ((col & 0x10) == 0)
    {
        int mask = 0xF;
        int layerBase = layer << 11;
        int screenRow = metaRow & mask;
        topEntry = layerBase + (screenRow << 6) + ((col & mask) << 1);
        bottomEntry = layerBase + (((screenRow << 1) + 1) << 5) + ((col & mask) << 1);
    }
    else
    {
        int mask = 0xF;
        int layerBase = layer << 11;
        int screenRow = metaRow & mask;
        topEntry = layerBase + (screenRow << 6) + ((col & mask) << 1) + 0x400;
        bottomEntry = layerBase + (((screenRow << 1) + 1) << 5) + ((col & mask) << 1) + 0x400;
    }
    tilemap = (u32)obj->tilemap;
    top = (u16 *)(topEntry * 2 + tilemap);
    metatile = (u16 *)(index * 8 + metatiles);
    top[0] = metatile[0];
    top[1] = metatile[1];
    bottom = (u16 *)(bottomEntry * 2 + tilemap);
    bottom[0] = metatile[2];
    bottom[1] = metatile[3];
}

/* Copies the metatile set picked by the object's selector (gSelTable's metatileIndex, then
   gMetatileIndexTable's set id) into obj->metatiles: 0x400 halfwords. */
void map_load_metatiles(struct MapLoaderObj *obj)
{
    u8 *setsBase = (u8 *)gMetatileSets;
    u8 metatileIndex = gSelTable[obj->selector].metatileIndex;
    u16 setId = gMetatileIndexTable[metatileIndex][0];
    u16 *srcTiles = (u16 *)(setsBase + gMetatileSets[setId]);
    u16 *dstTiles;
    u16 i;

    i = 0;
    dstTiles = obj->metatiles;
    for (; i <= 0x3FF; i++)
        dstTiles[i] = srcTiles[i];
}

/* Sets the one-off push (impulse) added to the object's X and Y motion. */
void map_obj_set_impulse(struct MapLoaderObj *obj, s32 x, s32 y)
{
    obj->impulseX = x;
    obj->impulseY = y;
}

/* Writes the object's scroll to the BG scroll shadows: BG0 x and y from posX and posY (masked to 0-511 and
 * 0-255), BG1 x and y from accX and accY. */
void map_obj_write_scroll(struct MapLoaderObj *obj)
{
    vu16 *p = &gBg0HOfsShadow;

    *p = obj->posX & 0x1FF;
    gBg1HOfsShadow = obj->accX & 0x1FF;
    p++;
    *p = obj->posY & 0xFF;
    gBg1VOfsShadow = obj->accY & 0xFF;
}

/* Tears down a map object: detaches its descriptor, cancels its pending VRAM DMA, frees its
   buffers and removes it from the task list under the given kind. */
void map_loader_map_obj_destroy(struct MapLoaderObj *obj, u32 kind)
{
    obj->desc = (void *)gMapObjDescriptor;
    dma_cancel_request(0x06000000);
    if (obj->gfx != NULL)
        heap_free_a(obj->gfx);
    if (obj->metatiles != NULL)
        heap_free_a(obj->metatiles);
    if (obj->chunks != NULL)
        heap_free_a(obj->chunks);
    if (obj->tilemap != NULL)
        heap_free_a(obj->tilemap);
    task_remove((struct ListNode *)obj, kind);
}

// Loads the map's tile animations into its 4 animation slots from the ROM list picked by the
// selector: every slot is cleared first, then each list entry (up to the one with bit 7 of flags)
// fills its slot with its frame durations and tile rects, and starts it at its first frame.
void map_anim_slots_load(struct MapLoaderObj *obj)
{
    u8 listIndex = gSelTable[obj->selector].filler4;
    const struct MapTileAnimDef *list = gMapTileAnimTable[listIndex];
    const struct MapTileAnimFrameDef *frames;
    u16 i;
    u16 frame;

    for (i = 0; i <= 3; i++)
    {
        ((struct MapTileAnimView *)obj)->anims[i].active = 0;
        ((struct MapTileAnimView *)obj)->anims[i].filler1 = 0;
        ((struct MapTileAnimView *)obj)->anims[i].frame = 0;
        ((struct MapTileAnimView *)obj)->anims[i].timer = 0;
    }
    if (list != NULL)
    {
        i = 0;
        do
        {
            ((struct MapTileAnimView *)obj)->anims[i].active = 0x80;
            ((struct MapTileAnimView *)obj)->anims[i].filler1 = list[i].flags & 0x7F;
            ((struct MapTileAnimView *)obj)->anims[i].frame = 0;
            frames = list[i].frames;
            frame = 0;
            do
            {
                ((struct MapTileAnimView *)obj)->anims[i].durations[frame] = frames[frame].duration & 0x7F;
                ((struct MapTileAnimView *)obj)->anims[i].rects0[frame] = frames[frame].rect0;
                ((struct MapTileAnimView *)obj)->anims[i].rects1[frame] = frames[frame].rect1;
            } while (!(frames[frame++].duration & 0x80));
            ((struct MapTileAnimView *)obj)->anims[i].frameCount = frame;
            ((struct MapTileAnimView *)obj)->anims[i].timer =
                ((struct MapTileAnimView *)obj)->anims[i].durations[0];
        } while (!(list[i++].flags & 0x80));
    }
}

/* Advances the map's 4 tile animations by one frame. An active animation whose timer runs out moves to its
   next frame (wrapping at frameCount), blits that frame's rectangles onto layers 0 and 1 and reloads its
   timer. The tilemap goes to VRAM once if any animation changed. */
void map_anim_slots_step(struct MapLoaderObj *obj)
{
    u8 changed = 0;
    u8 slot;
    u8 frame;

    for (slot = 0; slot <= 3; slot++)
    {
        if (((struct MapTileAnimView *)obj)->anims[slot].active != 0)
        {
            if (--((struct MapTileAnimView *)obj)->anims[slot].timer == 0)
            {
                ((struct MapTileAnimView *)obj)->anims[slot].frame++;
                if (((struct MapTileAnimView *)obj)->anims[slot].frame >=
                    ((struct MapTileAnimView *)obj)->anims[slot].frameCount)
                    ((struct MapTileAnimView *)obj)->anims[slot].frame = 0;
                frame = ((struct MapTileAnimView *)obj)->anims[slot].frame;
                ((struct MapTileAnimView *)obj)->anims[slot].timer =
                    ((struct MapTileAnimView *)obj)->anims[slot].durations[frame];
                if (((struct MapTileAnimView *)obj)->anims[slot].rects0[frame] != NULL)
                    map_blit_tile_rect(obj, 0, ((struct MapTileAnimView *)obj)->anims[slot].rects0[frame]);
                if (((struct MapTileAnimView *)obj)->anims[slot].rects1[frame] != NULL)
                    map_blit_tile_rect(obj, 1, ((struct MapTileAnimView *)obj)->anims[slot].rects1[frame]);
                changed++;
            }
        }
    }
    if (changed)
        dma_copy_or_queue(obj->tilemap, (void *)0x0600D000, 0x2000, 0x20, 0);
}

void map_blit_tile_rect(struct MapLoaderObj *const obj, u16 layer, u16 *rect)
{
    u32 x = rect[0] >> 8;
    u32 y = rect[0] & 0xFF;
    u32 w = rect[1] >> 8;
    u32 h = rect[1] & 0xFF;
    u16 k = 2;
    u8 i;
    u8 j;

    for (i = 0; i < h; i++)
    {
        u16 off = x + ((layer << 9) + ((y + i) << 5));

        for (j = 0; j < w; j++)
        {
            if (rect[k] != 0)
            {
                ((u16 *)obj->chunks)[off + j] = rect[k];
                map_blit_tile(obj, layer, x + j, y + i, ((u16 *)obj->chunks)[off + j]);
            }
            k++;
        }
    }
}

/* map_anim_init / map_anim_update's 16 tile animation slots, from obj + 0x2A8 (up to spriteCtx). */
struct MapAnimSlotsView
{
    u8 filler0[0x2A8];
    struct MapAnimSlot anim[16];
};

void map_anim_update(struct MapLoaderObj *obj)
{
    u8 i;
    u8 state;
    u8 zero;

    if (obj->animLock == 0)
    {
        for (i = 0; i < 0x10; i++)
        {
            switch (((struct MapAnimSlotsView *)obj)->anim[i].state & 0xF0)
            {
            case 0:
                break;
            case 0x10:
                if (--((struct MapAnimSlotsView *)obj)->anim[i].timer == 0)
                    ((struct MapAnimSlotsView *)obj)->anim[i].state =
                        (((struct MapAnimSlotsView *)obj)->anim[i].state & 0xF) + 0x20;
                break;
            case 0x20:
                state = ((struct MapAnimSlotsView *)obj)->anim[i].state & 0xF;
                zero = 0;
                state += 0x10;
                ((struct MapAnimSlotsView *)obj)->anim[i].state = state;
                switch (state & 0xF)
                {
                case 0:
                    if (++((struct MapAnimSlotsView *)obj)->anim[i].index >=
                        ((struct MapAnimSlotsView *)obj)->anim[i].limit)
                        ((struct MapAnimSlotsView *)obj)->anim[i].index = zero;
                    ((struct MapAnimSlotsView *)obj)->anim[i].timer =
                        ((struct MapAnimSlotsView *)obj)
                            ->anim[i]
                            .offsets[((struct MapAnimSlotsView *)obj)->anim[i].index];
                    map_upload_tiles((u32)obj, ((struct MapAnimSlotsView *)obj)->anim[i].value,
                                     ((struct MapAnimSlotsView *)obj)->anim[i].sub,
                                     ((struct MapAnimSlotsView *)obj)
                                         ->anim[i]
                                         .tiles[((struct MapAnimSlotsView *)obj)->anim[i].index]);
                    break;
                case 1:
                    if (((struct MapAnimSlotsView *)obj)->anim[i].flags & 1)
                    {
                        if (--((struct MapAnimSlotsView *)obj)->anim[i].index < 0)
                        {
                            ((struct MapAnimSlotsView *)obj)->anim[i].flags++;
                            ((struct MapAnimSlotsView *)obj)->anim[i].index = 1;
                        }
                    }
                    else
                    {
                        if (++((struct MapAnimSlotsView *)obj)->anim[i].index >=
                            ((struct MapAnimSlotsView *)obj)->anim[i].limit)
                        {
                            ((struct MapAnimSlotsView *)obj)->anim[i].flags++;
                            ((struct MapAnimSlotsView *)obj)->anim[i].index =
                                ((struct MapAnimSlotsView *)obj)->anim[i].limit - 2;
                        }
                    }
                    ((struct MapAnimSlotsView *)obj)->anim[i].timer =
                        ((struct MapAnimSlotsView *)obj)
                            ->anim[i]
                            .offsets[((struct MapAnimSlotsView *)obj)->anim[i].index];
                    map_upload_tiles((u32)obj, ((struct MapAnimSlotsView *)obj)->anim[i].value,
                                     ((struct MapAnimSlotsView *)obj)->anim[i].sub,
                                     ((struct MapAnimSlotsView *)obj)
                                         ->anim[i]
                                         .tiles[((struct MapAnimSlotsView *)obj)->anim[i].index]);
                    break;
                case 2:
                    if (++((struct MapAnimSlotsView *)obj)->anim[i].index >=
                        ((struct MapAnimSlotsView *)obj)->anim[i].limit)
                    {
                        ((struct MapAnimSlotsView *)obj)->anim[i].state = zero;
                    }
                    else
                    {
                        ((struct MapAnimSlotsView *)obj)->anim[i].timer =
                            ((struct MapAnimSlotsView *)obj)
                                ->anim[i]
                                .offsets[((struct MapAnimSlotsView *)obj)->anim[i].index];
                        map_upload_tiles((u32)obj, ((struct MapAnimSlotsView *)obj)->anim[i].value,
                                         ((struct MapAnimSlotsView *)obj)->anim[i].sub,
                                         ((struct MapAnimSlotsView *)obj)
                                             ->anim[i]
                                             .tiles[((struct MapAnimSlotsView *)obj)->anim[i].index]);
                    }
                    break;
                }
                break;
            }
        }
    }
}

/* Clears the map's 16 tile animation slots, then loads the slots of the map's animation list
 * (gAnimListTable, chosen by the selector's entry): each entry sets its slot's state, value,
 * sub-index and per-frame tile and timer lists. The list ends at the entry with bit 7 set. */
void map_anim_init(struct MapLoaderObj *obj)
{
    u8 slot;
    u8 tile;
    u8 frame;
    u8 last;
    const struct MapAnimEntry *anims;

    obj->animLock = 0;
    for (slot = 0; slot <= 0xF; slot++)
    {
        ((struct MapAnimSlotsView *)obj)->anim[slot].state = 0;
        ((struct MapAnimSlotsView *)obj)->anim[slot].value = 0;
        ((struct MapAnimSlotsView *)obj)->anim[slot].sub = 0;
        ((struct MapAnimSlotsView *)obj)->anim[slot].timer = 0;
        ((struct MapAnimSlotsView *)obj)->anim[slot].limit = 0;
        ((struct MapAnimSlotsView *)obj)->anim[slot].index = 0;
        ((struct MapAnimSlotsView *)obj)->anim[slot].flags = 0;
        for (tile = 0; tile <= 0xF; tile++)
        {
            ((struct MapAnimSlotsView *)obj)->anim[slot].tiles[tile] = 0;
            ((struct MapAnimSlotsView *)obj)->anim[slot].offsets[tile] = 0;
        }
    }
    anims = (const struct MapAnimEntry *)gAnimListTable[gSelTable[obj->selector].filler4];
    if (anims != NULL)
    {
        slot = 0;
        do
        {
            u8 flag = anims[slot].flag;

            if (flag & 0x40)
            {
                ((struct MapAnimSlotsView *)obj)->anim[slot].state = 0;
            }
            else
            {
                const struct MapAnimChunk *frames;

                ((struct MapAnimSlotsView *)obj)->anim[slot].state =
                    (((u32)anims[slot].type << 30) >> 30) + 0x20;
                ((struct MapAnimSlotsView *)obj)->anim[slot].value =
                    (*(const u32 *)&anims[slot] >> 10) & 0x3FF;
                ((struct MapAnimSlotsView *)obj)->anim[slot].sub = ((u32)anims[slot].unk2 << 23) >> 27;
                frames = (const struct MapAnimChunk *)anims[slot].chunks;
                tile = 0;
                do
                {
                    frame = tile;
                    ((struct MapAnimSlotsView *)obj)->anim[slot].tiles[frame] = frames[frame].x;
                    ((struct MapAnimSlotsView *)obj)->anim[slot].offsets[frame] = frames[frame].y & 0x7FFF;
                    tile = (u8)(tile + 1);
                } while (!(frames[frame].y & 0x8000));
                ((struct MapAnimSlotsView *)obj)->anim[slot].limit = tile;
                ((struct MapAnimSlotsView *)obj)->anim[slot].index = 0;
                ((struct MapAnimSlotsView *)obj)->anim[slot].flags = 0;
            }
            last = anims[slot++].flag;
        } while (!(last & 0x80));
    }
}

/* One sprite of a map's sprite list (gSpriteTable): up to 4, the last one has SPRITE_ENTRY_LAST. */
struct MapSpriteEntry
{
    u8 flags; /* SPRITE_ENTRY_* */
    u8 arg;   /* passed to sprite_alloc as 0x5000 | arg */
    u16 unk2;
};

#define SPRITE_ENTRY_SKIP 0x40 /* no sprite is allocated for this entry */
#define SPRITE_ENTRY_LAST 0x80 /* last entry of the list */

/* Frees obj's 4 map sprite slots (0xFF), then, when it has a sprite context, allocates a sprite for
 * each entry of the map's sprite list (gSpriteTable, picked by the selector's spriteIndex) that
 * isn't marked SPRITE_ENTRY_SKIP, up to the entry marked SPRITE_ENTRY_LAST. */
void map_loader_map_obj_setup_sprites(struct MapLoaderObj *obj)
{
    struct MapSpriteEntry *list;
    u8 listIndex;
    u8 i;
    u8 cur;

    i = 0;
    do
    {
        obj->spriteSlots[i] |= 0xFF;
        i++;
    } while (i <= 3);

    if (obj->spriteCtx != NULL)
    {
        listIndex = gSelTable[obj->selector].spriteIndex;
        list = (struct MapSpriteEntry *)gSpriteTable[listIndex];
        if (list != NULL)
        {
            i = 0;
            do
            {
                cur = i;
                if ((list[cur].flags & SPRITE_ENTRY_SKIP) == 0)
                {
                    obj->spriteSlots[cur] = sprite_alloc(obj->spriteCtx, 0xFF, (u16)(list[cur].arg | 0x5000),
                                                         0xFF, 0xFFFF, 0xFFFF);
                }
                i = cur + 1;
            } while ((list[cur].flags & SPRITE_ENTRY_LAST) == 0);
        }
    }
}

/* Copies tileCount 4bpp tiles of the tileset at gObjectTilesets[tileset] into BG character VRAM
 * (0x06000000) starting at tile tileSlot. The first argument is unused (callers pass the object). */
void map_upload_tiles(u32 unused, u16 tileSlot, u8 tileCount, u16 tileset)
{
    dma_copy_or_queue((u8 *)gObjectTilesets + gObjectTilesets[tileset],
                      (void *)(0x06000000 + tileSlot * 0x20), tileCount * 0x20, 0x20, 0);
}

void map_anim2_update(struct MapLoaderObj *obj)
{
    u8 i;
    u8 state;
    u8 zero;

    for (i = 0; i < 0x10; i++)
    {
        switch (obj->anim[i].state & 0xF0)
        {
        case 0:
            break;
        case 0x10:
            if (--obj->anim[i].timer == 0)
                obj->anim[i].state = (obj->anim[i].state & 0xF) + 0x20;
            break;
        case 0x20:
            state = obj->anim[i].state & 0xF;
            zero = 0;
            state += 0x10;
            obj->anim[i].state = state;
            switch (state & 0xF)
            {
            case 0:
                if (++obj->anim[i].index >= obj->anim[i].limit)
                    obj->anim[i].index = zero;
                obj->anim[i].timer = obj->anim[i].offsets[obj->anim[i].index];
                map_anim2_upload(obj, obj->anim[i].value, obj->anim[i].sub,
                                 obj->anim[i].tiles[obj->anim[i].index]);
                break;
            case 1:
                if (obj->anim[i].flags & 1)
                {
                    if (--obj->anim[i].index < 0)
                    {
                        obj->anim[i].flags++;
                        obj->anim[i].index = 1;
                    }
                }
                else
                {
                    if (++obj->anim[i].index >= obj->anim[i].limit)
                    {
                        obj->anim[i].flags++;
                        obj->anim[i].index = obj->anim[i].limit - 2;
                    }
                }
                obj->anim[i].timer = obj->anim[i].offsets[obj->anim[i].index];
                map_anim2_upload(obj, obj->anim[i].value, obj->anim[i].sub,
                                 obj->anim[i].tiles[obj->anim[i].index]);
                break;
            case 2:
                if (++obj->anim[i].index >= obj->anim[i].limit)
                {
                    obj->anim[i].state = zero;
                }
                else
                {
                    obj->anim[i].timer = obj->anim[i].offsets[obj->anim[i].index];
                    map_anim2_upload(obj, obj->anim[i].value, obj->anim[i].sub,
                                     obj->anim[i].tiles[obj->anim[i].index]);
                }
                break;
            }
            break;
        }
    }
}

/* Clears the map's 16 tile animation slots, then loads the slots of the map's animation list
   (gAnimListTable, chosen by gAreaLayerCfg[7]): each entry sets its slot's state, value, sub-index
   and per-frame tile and timer lists. An entry with bit 6 set leaves its slot off, and the list ends
   at the entry with bit 7 set. */
void map_anim2_init(struct MapLoaderObj *obj)
{
    u8 i;
    u8 j;
    u8 frame;
    u8 listIndex;
    u8 lastFlag;
    const struct MapAnimEntry *entries;

    for (i = 0; i <= 0xF; i++)
    {
        obj->anim[i].state = 0;
        obj->anim[i].value = 0;
        obj->anim[i].sub = 0;
        obj->anim[i].timer = 0;
        obj->anim[i].limit = 0;
        obj->anim[i].index = 0;
        obj->anim[i].flags = 0;
        for (j = 0; j <= 0xF; j++)
        {
            obj->anim[i].tiles[j] = 0;
            obj->anim[i].offsets[j] = 0;
        }
    }
    listIndex = gAreaLayerCfg[7];
    entries = (const struct MapAnimEntry *)gAnimListTable[listIndex];
    if (entries != NULL)
    {
        i = 0;
        do
        {
            u8 flag = entries[i].flag;

            if (flag & 0x40)
            {
                obj->anim[i].state = 0;
            }
            else
            {
                const struct MapAnimChunk *frames;

                obj->anim[i].state = (((u32)entries[i].type << 30) >> 30) + 0x20;
                obj->anim[i].value = (*(const u32 *)&entries[i] >> 10) & 0x3FF;
                obj->anim[i].sub = ((u32)entries[i].unk2 << 23) >> 27;
                frames = (const struct MapAnimChunk *)entries[i].chunks;
                j = 0;
                do
                {
                    frame = j;
                    obj->anim[i].tiles[frame] = frames[frame].x;
                    obj->anim[i].offsets[frame] = frames[frame].y & 0x7FFF;
                    j = (u8)(j + 1);
                } while (!(frames[frame].y & 0x8000));
                obj->anim[i].limit = j;
                obj->anim[i].index = 0xFF;
                obj->anim[i].flags = 0;
            }
            lastFlag = entries[i++].flag;
        } while (!(lastFlag & 0x80));
    }
}

/* Starts map tile animation animId, an entry of the map's list gAnimListTable[gAreaLayerCfg[7]], in
   the first free one of the 16 animation slots (none free: nothing happens). Copies its frames
   (pairs of tile and offset; bit 15 of the offset marks the last) and rewinds the slot. The
   original tests the "can start" bit (flag bit 6) of list[slot], not of list[animId]; the same
   function is in this file (map_anim2_start_0805E018). */
void map_anim2_start_0805BCCC(struct MapLoaderObj *obj, u16 animId)
{
    u8 slot = 0;
    u8 count;
    u8 frame;

    if (obj->anim[0].state != 0)
    {
        do
        {
            slot = (u8)(slot + 1);
            if (obj->anim[slot].state == 0)
                break;
        } while (slot <= 0xF);
    }

    if (slot <= 0xF)
    {
        u8 variant = gAreaLayerCfg[7];
        const struct MapAnimEntry *list = (const struct MapAnimEntry *)gAnimListTable[variant];

        if (list != NULL)
        {
            u8 flag = list[slot].flag;

            if (flag & 0x40)
            {
                const struct MapAnimChunk *frames;

                /* type bits 0-1: the kind, bits 10-19 of the entry's first word, bits 4-8 of unk2 */
                obj->anim[slot].state = (((u32)list[animId].type << 30) >> 30) + 0x20;
                obj->anim[slot].value = (*(const u32 *)&list[animId] >> 10) & 0x3FF;
                obj->anim[slot].sub = ((u32)list[animId].unk2 << 23) >> 27;

                frames = (const struct MapAnimChunk *)list[animId].chunks;
                count = 0;
                do
                {
                    frame = count;
                    obj->anim[slot].tiles[frame] = frames[frame].x;
                    obj->anim[slot].offsets[frame] = frames[frame].y & 0x7FFF;
                    count = (u8)(count + 1);
                } while (!(frames[frame].y & 0x8000));

                obj->anim[slot].limit = count;
                obj->anim[slot].index = 0;
                obj->anim[slot].flags = 0;
            }
        }
    }
}

/*
 * Reapplies the map's earlier changes when the map loads: walks the current variant's Layer3Entry list
 * (gLayer3Table, up to the entry with `last` bit 7) and calls map_layer3_entry for each entry whose event
 * flag (LAYER3_FLAG_BASE + flags) is set. Entries with LAYER3_NO_FLAG are skipped.
 */
void map_check_layer3(struct MapLoaderObj *obj)
{
    struct Layer3Entry *list;
    u8 variant;
    u8 i;
    u8 cur;
    u32 noFlag;

    variant = gAreaLayerCfg[0xA];
    if (variant != 0)
    {
        list = (struct Layer3Entry *)gLayer3Table[variant].list;
        i = 0;
        noFlag = LAYER3_NO_FLAG;
        do
        {
            u16 flags = list[i].flags;

            if ((noFlag & flags) != noFlag)
            {
                u32 event = (u32)flags << 17;

                if (test_flag(gSaveData + 0x38C, 0, ((event >> 1) + (LAYER3_FLAG_BASE << 16)) >> 16) == 1)
                    map_layer3_entry(obj, i);
            }
            cur = i;
            i = (u8)(cur + 1);
        } while ((list[cur].last & 0x80) == 0);
    }
}

/* Makes change index of the current map's list (gLayer3Table): puts its tile rectangles on BG layers
   0-2 and layer 3, sets layer3Flag579 and layer3Flag599, and sets the change's event flag, so that
   map_check_layer3 makes it again whenever the map is loaded. */
void map_layer3_entry(struct MapLoaderObj *obj, u32 index)
{
    u8 variant;
    u16 entryIndex;
    struct Layer3Entry *entry;
    struct Layer3Entry *list;
    register u16 flags asm("r2");
    u32 event;

    entryIndex = index;
    variant = gAreaLayerCfg[0xA];
    if (variant != 0)
    {
        list = (struct Layer3Entry *)gLayer3Table[variant].list;
        entry = (struct Layer3Entry *)((u32)entryIndex * sizeof(struct Layer3Entry) + (u32)list);
        if (entry->rect0 != NULL)
            map_put_rect(obj, 0, entry->rect0);
        if (entry->rect1 != NULL)
            map_put_rect(obj, 1, entry->rect1);
        if (entry->rect2 != NULL)
            map_put_rect(obj, 2, entry->rect2);
        if (entry->rect3 != NULL)
            put_layer3_rect((u8 *)obj, entry->rect3);
        obj->layer3Flag579 = 1;
        flags = entry->flags;
        if ((flags & LAYER3_NO_FLAG) != LAYER3_NO_FLAG)
        {
            /* LAYER3_FLAG_BASE + (flags & 0x7FFF) */
            event = (u32)flags << 17;
            set_flag(gSaveData + 0x38C, 0, ((event >> 1) + (LAYER3_FLAG_BASE << 16)) >> 16, 1);
        }
        obj->layer3Flag599 = 1;
    }
}

/* Writes the w x h tile block at rect + 2 into layer `layer`'s tilemap at (x, y) (rect[0] = x << 8 | y,
 * rect[1] = w << 8 | h) and redraws each non-zero tile that lies inside the visible window
 * (metatile rows by - 1 .. by + 11, columns bx - 1 .. bx + 16). */
void map_put_rect(struct MapLoaderObj *obj, u16 layer, u16 *rect)
{
    u16 x = rect[0] >> 8;
    u16 y = rect[0] & 0xFF;
    u16 w = rect[1] >> 8;
    u16 h = rect[1] & 0xFF;
    s16 by = ((s16)obj->trackB[layer]) >> 4;
    s16 bx = ((s16)obj->trackA[layer]) >> 4;
    u16 k = 2;
    u8 i;
    u8 j;
    for (i = 0; i < h; i++)
    {
        u16 off = x + ((layer << 11) + ((y + i) * ((struct MapLayerStrides *)obj)->stride[layer]));
        for (j = 0; j < w; j++)
        {
            u16 tile = rect[k];
            if (tile != 0)
            {
                ((u16 *)obj->layerTiles)[off + j] = tile;
                if (((u16 *)obj->layerTiles)[off + j] != 0)
                {
                    if ((y + i) >= (by - 1) && (y + i) <= (by + 11) && (x + j) >= (bx - 1) &&
                        (x + j) <= (bx + 16))
                    {
                        draw_metatile_2x2((struct MetatileMapObj *)obj, layer, x + j, y + i,
                                          ((u16 *)obj->layerTiles)[off + j]);
                    }
                }
            }
            k++;
        }
    }
}

/* Resets the map's alpha-blend animation and loads the one its map entry gives, if any: the first keyframe
   goes into the BLDCNT (gBldCntShadow) and BLDALPHA (gBldAlphaShadow) shadow registers. */
void map_refresh_entry(struct MapLoaderObj *obj)
{
    u8 index;

    obj->blendFlags = 0;
    obj->blendBounces = 0;
    obj->blendBldCnt = 0;
    obj->blendTimer = 0;
    obj->blendFrame = 0;
    obj->blendKeys = NULL;
    gBldAlphaShadow = 0;
    gBldCntShadow = 0;
    index = gAreaLayerCfg[9];
    if (gMapEntryTable[index].keys != NULL)
    {
        obj->blendFlags = gMapEntryTable[index].mode + BLEND_ANIM_ACTIVE;
        obj->blendBldCnt = (gMapEntryTable[index].target2 << 8) + 0x40 + gMapEntryTable[index].target1;
        obj->blendKeys = gMapEntryTable[index].keys;
        obj->blendTimer = obj->blendKeys[0].duration;
        gBldAlphaShadow = (obj->blendKeys[obj->blendFrame].evb << 8) + obj->blendKeys[obj->blendFrame].eva;
        gBldCntShadow = obj->blendBldCnt;
    }
}

/*
 * Runs the map's alpha-blend animation once a frame: when the current keyframe's time is up, moves
 * to the next one (looping, or ping-ponging back and forth) and writes its EVA/EVB to the BLDALPHA
 * shadow (gBldAlphaShadow); the BLDCNT shadow (gBldCntShadow) gets blendBldCnt every frame.
 */
void map_entry_step(struct MapLoaderObj *obj)
{
    if (obj->blendFlags & BLEND_ANIM_ACTIVE)
    {
        u32 timer = obj->blendTimer - 1;

        obj->blendTimer = timer;
        if ((timer << 16) == 0)
        {
            u32 mode = obj->blendFlags & BLEND_ANIM_MODE_MASK;

            if (mode == BLEND_ANIM_PINGPONG)
            {
                /* an odd number of turns: walking backwards */
                if ((mode &= obj->blendBounces) != 0)
                {
                    if (obj->blendFrame == 0)
                    {
                        obj->blendFrame++;
                        obj->blendBounces++;
                    }
                    else
                        obj->blendFrame--;
                }
                else
                {
                    u8 frame = obj->blendFrame;
                    u8 *keyBytes = (u8 *)obj->blendKeys;

                    /* blendKeys[frame].last */
                    if (keyBytes[(frame << 2) + 2] & BLEND_KEY_LAST_BIT)
                    {
                        obj->blendFrame--;
                        obj->blendBounces++;
                    }
                    else
                        obj->blendFrame++;
                }
            }
            else if (mode == BLEND_ANIM_LOOP)
            {
                u8 frame = obj->blendFrame;
                u8 *keyBytes = (u8 *)obj->blendKeys;

                if (keyBytes[(frame << 2) + 2] & BLEND_KEY_LAST_BIT)
                    obj->blendFrame = 0;
                else
                    obj->blendFrame = frame + 1;
            }

            obj->blendTimer = obj->blendKeys[obj->blendFrame].duration;
            gBldAlphaShadow =
                ((obj->blendKeys[obj->blendFrame].evb << 8) + obj->blendKeys[obj->blendFrame].eva);
        }
        gBldCntShadow = obj->blendBldCnt;
    }
}

extern const u16 gMapGradientLineTable[]; /* per map, 3 scanlines: where the BG3 gradient's 3 colours sit */
extern const u8 gMapBg3ScrollClass[];
extern const u8 gTagGrds[];
extern const u8 gTagGrdt[];

/* One colour component of a gradient: from + (to - from) * step / steps. */
static inline s32 gradient_step(s32 from, s32 to, s32 step, s32 steps)
{
    return (s16)from + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((s16)to - (s16)from) * step, (s16)steps);
}

/* Like map_loader_map_obj_setup_sprites for the state sprite slots: frees obj's 4 state sprite slots
 * (0xFF), then, when it has a state sprite context, allocates a sprite for each entry of sprite list
 * gSpriteTable[gAreaLayerCfg[8]] (the current map's) that isn't marked SPRITE_ENTRY_SKIP, up to the
 * entry marked SPRITE_ENTRY_LAST. */
void map_obj_setup_state_sprites(struct MapLoaderObj *obj)
{
    struct MapSpriteEntry *list;
    u8 i;
    u8 cur;
    u8 listIndex;

    i = 0;
    do
    {
        obj->stateSpriteSlots[i] |= 0xFF;
        i++;
    } while (i <= 3);

    if (obj->stateSpriteCtx != NULL)
    {
        listIndex = gAreaLayerCfg[8];
        list = (struct MapSpriteEntry *)gSpriteTable[listIndex];
        if (list != NULL)
        {
            i = 0;
            do
            {
                cur = i;
                if ((list[cur].flags & SPRITE_ENTRY_SKIP) == 0)
                {
                    obj->stateSpriteSlots[cur] = sprite_alloc(
                        obj->stateSpriteCtx, 0xFF, (u16)(list[cur].arg | 0x5000), 0xFF, 0xFFFF, 0xFFFF);
                }
                i = cur + 1;
            } while ((list[cur].flags & SPRITE_ENTRY_LAST) == 0);
        }
    }
}

/* Sets up a BG3 gradient scroll object for a map. Builds the 160-line colour table for the BG3 band
   (gBg3GradientColors, copied to gBg3GradientLines for the HBlank effect): the map's three gradient colours
   (from gMapPalettesA/B, at the scanlines in gMapGradientLineTable) are blended line by line, and the rest of the
   table repeats the last colour. Sets scroll[0x1C] to 1 when the map has a gradient (entry != 0xFF). */
u8 *init_bg3_scroll_obj(u8 *scroll, u8 kind, u8 *arg, u16 mapId)
{
    u16 tableIdx;
    u16 **lineSrc;
    u16 **lineDst;
    register const u8 *paletteSet asm("r3");
    const u16 *palette;
    s32 r0c;
    s32 g0c;
    s32 b0c;
    u16 gradStart;
    u16 seg1Len;
    s32 r1c;
    s32 g1c;
    s32 b1c;
    s32 r2c;
    s32 g2c;
    s32 b2c;
    u16 seg2Len;
    u16 i;
    u16 line;
    s16 r;
    s16 g;
    s16 b;

    task_insert((struct ListNode *)scroll, kind, arg);
    *(const u8 **)(scroll + 0x18) = gMapBg3ScrollClass;
    scroll[0x1C] = 0;
    tableIdx = mapId * 3;
    lineSrc = &gBg3GradientColors;
    *lineSrc = heap_alloc(0x280, 1, gTagGrds, 0);
    lineDst = &gBg3GradientLines;
    *lineDst = heap_alloc(0x280, 0, gTagGrdt, 0);
    if (gMapGradientLineTable[tableIdx] != 0xFF)
    {
        if (gSys.linkMode == 1)
            paletteSet = gMapPalettesB;
        else
            paletteSet = gMapPalettesA;
        palette = (const u16 *)paletteSet +
                  (((const u32 *)paletteSet)[*(gRomBlockTable + gAreaEntryTable[mapId & 0x7FFF].unk5)] >> 1);
        r0c = palette[0] & 0x1F;
        g0c = palette[0] & 0x3E0;
        b0c = palette[0] & 0x7C00;
        r1c = palette[1] & 0x1F;
        g1c = palette[1] & 0x3E0;
        b1c = palette[1] & 0x7C00;
        r2c = palette[2] & 0x1F;
        g2c = palette[2] & 0x3E0;
        b2c = palette[2] & 0x7C00;
        gradStart = gMapGradientLineTable[tableIdx];
        seg1Len = gMapGradientLineTable[tableIdx + 1] - gradStart;
        seg2Len = gMapGradientLineTable[tableIdx + 2] - seg1Len;
        for (i = 0; i < (s16)gradStart; i++)
            gBg3GradientColors[i] = palette[0];
        for (i = 0; i < (s16)seg1Len; i++)
        {
            r = gradient_step(r0c, r1c, i, seg1Len) & 0x1F;
            g = gradient_step(g0c, g1c, i, seg1Len) & 0x3E0;
            b = gradient_step(b0c, b1c, i, seg1Len) & 0x7C00;
            gBg3GradientColors[i + (s16)gradStart] = r | g | b;
        }
        for (i = 0; i < (s16)seg2Len; i++)
        {
            r = gradient_step(r1c, r2c, i, seg2Len) & 0x1F;
            g = gradient_step(g1c, g2c, i, seg2Len) & 0x3E0;
            b = gradient_step(b1c, b2c, i, seg2Len) & 0x7C00;
            gBg3GradientColors[i + (s16)seg1Len + (s16)gradStart] = r | g | b;
        }
        if ((s16)seg1Len + i < 0xA0)
        {
            for (line = i + seg1Len; line < 0xA0; line++)
                gBg3GradientColors[line] = r | g | b;
        }
        for (i = 0; i < 0xA0; i++)
            gBg3GradientLines[i] = gBg3GradientColors[i];
        scroll[0x1C] = 1;
    }
    return scroll;
}

void line_scroll_init(struct MapLoaderObj *obj)
{
    u8 *initFlag = &obj->displayFlag584;
    u8 flag = *initFlag;

    if (flag == 0)
    {
        u32 slot = gAreaLayerCfg[0xB];
        const struct BgSlotEntry *table;
        const struct BgSlotEntry *e;
        u16 i;
        void **lineBufA;
        void **lineBufB;

        slot &= 0x1F;
        table = gBgSlotTable;
        e = &table[slot];
        obj->displayIndex585 = e->index;
        obj->display58A = e->val58A;
        obj->display58C = e->val58C;
        obj->display586 = e->val586;
        obj->display587 = e->val587;
        obj->display588 = e->val588;
        obj->display597 = e->flag;
        obj->display58E = flag;
        *initFlag = 1;
        lineBufA = &gBg3LineBufA;
        *lineBufA = heap_alloc(0x500, 1, gHeapTagDisplayBufA, 0);
        lineBufB = &gBg3LineBufB;
        *lineBufB = heap_alloc(0x500, 0, gHeapTagDisplayBufB, 0);
        for (i = 0; i <= 0x9F; i++)
        {
            ((u16 *)gBg3LineBufA)[i * 2] = ((u16 *)gBg3LineBufB)[i * 2] = obj->dstA[obj->displayIndex585];
            ((u16 *)gBg3LineBufA)[i * 2 + 1] = ((u16 *)gBg3LineBufB)[i * 2 + 1] =
                obj->dstB[obj->displayIndex585];
        }
        update_scanline_offsets((u8 *)obj);
        set_0d80_slot(line_scroll_frame_slot, 0);
    }
}

/*
 * One-time setup of the BG3 line-scroll display for a map loader object (only the first call does anything). It
 * sets the default display fields, allocates the two 0x500-byte line-scroll buffers and fills both with the
 * current scroll targets (dstA/dstB of the display index), updates the scanline offsets, and installs the
 * per-frame line-scroll callback.
 */
void map_obj_init_display(struct MapLoaderObj *obj)
{
    u8 *initFlag = &obj->displayFlag584;
    u8 flag = *initFlag;

    if (flag == 0)
    {
        u8 *index = &obj->displayIndex585;
        u8 two = 2;
        u8 zero;
        u16 i;
        void **lineBufA;
        void **lineBufB;

        *index = two;
        zero = 0;
        obj->display58A = 3;
        obj->display58C = flag;
        obj->display590 = 6;
        obj->display592 = flag;
        obj->display588 = two;
        obj->display596 = 8;
        obj->display58E = flag;
        obj->display594 = flag;
        obj->display597 = 3;
        *initFlag = 1;
        obj->display598 = zero;
        lineBufA = &gBg3LineBufA;
        *lineBufA = heap_alloc(0x500, 1, gHeapTagDisplayBufA, 0);
        lineBufB = &gBg3LineBufB;
        *lineBufB = heap_alloc(0x500, 0, gHeapTagDisplayBufB, 0);
        for (i = 0; i <= 0x9F; i++)
        {
            ((u16 *)gBg3LineBufA)[i * 2] = ((u16 *)gBg3LineBufB)[i * 2] = obj->dstA[obj->displayIndex585];
            ((u16 *)gBg3LineBufA)[i * 2 + 1] = ((u16 *)gBg3LineBufB)[i * 2 + 1] =
                obj->dstB[obj->displayIndex585];
        }
        update_scanline_offsets((u8 *)obj);
        set_0d80_slot(bg3_line_scroll_frame, 0);
    }
}

struct BgViewEntry
{
    u32 unk0;
    const u8 *unk4;
    const u8 *unk8;
    u8 unkC;
    u8 filler1[3];
};
extern const struct BgViewEntry gBgViewTable[];
extern const u8 gHeapTagBgViewSmall[];
extern const u8 gHeapTagBgViewLarge[];

/* Starts the object's line-scroll display the first time it runs: sets the scroll index and limits,
   then fills both line-scroll buffers (gBg3LineBufA / gBg3LineBufB) from the per-layer scroll targets. */
void map_obj_init_display_b(u8 *obj)
{
    struct MapLoaderObj *map = (struct MapLoaderObj *)obj;
    u8 *initFlag = &map->displayFlag584;
    u8 flag = *initFlag;

    if (flag == 0)
    {
        u8 *layerIdx = &map->displayIndex585;
        u8 two = 2;
        u8 zero;
        u16 i;
        void **lineBufA;
        void **lineBufB;

        *layerIdx = two;
        zero = 0;
        map->display58A = 3;
        map->display58C = two;
        map->display590 = 6;
        map->display592 = 4;
        map->display588 = 2;
        map->display596 = 8;
        map->display58E = flag;
        map->display594 = flag;
        map->display597 = 2;
        *initFlag = 1;
        if (map->dstB[*layerIdx] <= 0x97)
        {
            map->display586 = zero;
            map->display587 = -104 - map->dstB[*layerIdx];
        }
        else
        {
            map->display586 = 0xA0;
            map->display587 = zero;
        }
        lineBufA = &gBg3LineBufA;
        *lineBufA = heap_alloc(0x500, 1, gHeapTagDisplayBufA, 0);
        lineBufB = &gBg3LineBufB;
        *lineBufB = heap_alloc(0x500, 0, gHeapTagDisplayBufB, 0);
        for (i = 0; i <= 0x9F; i++)
        {
            ((u16 *)gBg3LineBufA)[i * 2] = ((u16 *)gBg3LineBufB)[i * 2] = map->dstA[map->displayIndex585];
            ((u16 *)gBg3LineBufA)[i * 2 + 1] = ((u16 *)gBg3LineBufB)[i * 2 + 1] =
                map->dstB[map->displayIndex585];
        }
        update_scanline_offsets((u8 *)map);
        set_0d80_slot(bg3_line_scroll_frame, 0);
    }
}

/* One scanline's wave offset: amp * sin((t * freq) & 0xFF), sine in 1/64 steps, result 1/256. */
#define SCAN_WAVE(t, freq, amp) (((gSineTable[((t) * (freq)) & 0xFF] / 64) * (amp)) / 256)

/* Fills the line-scroll buffer (gBg3LineBufA, one u32 per line: BG0 x in the low half, BG1 x in
   the high half) for the map's display. Each line gets the layer's base scroll plus a wave; the
   display mode (display597) picks which layers wave, and the last two modes also set the visible
   line range and grow the wave every few frames. The wave phases then advance for the next frame. */
void update_scanline_offsets(u8 *obj)
{
    struct MapLoaderObj *loader = (struct MapLoaderObj *)obj;
    u32 phaseA;
    u32 phaseB;
    u16 i;
    u8 k;
    u32 *scanlines;
    u32 base;

    base = loader->dstA[loader->displayIndex585] + (loader->dstB[loader->displayIndex585] << 16);
    scanlines = gBg3LineBufA;
    for (k = 0; k <= 0x9F; k++)
        scanlines[k] = base;

    phaseA = loader->display58E >> 2;
    phaseB = loader->display594 >> 2;
    if (loader->display597 == 0)
    {
        for (i = loader->display586; i <= loader->display587; i++)
        {
            ((u16 *)gBg3LineBufA)[i * 2] = loader->dstA[loader->displayIndex585] +
                                           SCAN_WAVE(i + phaseA + loader->dstB[loader->displayIndex585],
                                                     loader->display58A, loader->display58C);
        }
    }
    else if (loader->display597 == 1)
    {
        u16 j;

        for (j = loader->display586; j <= loader->display587; j++)
        {
            ((u16 *)gBg3LineBufA)[j * 2 + 1] = loader->dstB[loader->displayIndex585] +
                                               SCAN_WAVE(j + phaseA + loader->dstB[loader->displayIndex585],
                                                         loader->display58A, loader->display58C);
        }
    }
    else if (loader->display597 == 2)
    {
        if (loader->dstB[loader->displayIndex585] <= 0x97)
        {
            loader->display586 = 0;
            loader->display587 = -104 - loader->dstB[loader->displayIndex585];
        }
        else
        {
            loader->display586 = 0xA0;
            loader->display587 = 0;
        }
        for (i = loader->display586; i <= loader->display587; i++)
        {
            ((u16 *)gBg3LineBufA)[i * 2] = loader->dstA[loader->displayIndex585] +
                                           SCAN_WAVE(i + phaseA + loader->dstB[loader->displayIndex585],
                                                     loader->display58A, loader->display58C);
            ((u16 *)gBg3LineBufA)[i * 2 + 1] = loader->dstB[loader->displayIndex585] +
                                               SCAN_WAVE(i + phaseB + loader->dstB[loader->displayIndex585],
                                                         loader->display590, loader->display592);
        }
    }
    else
    {
        if (loader->dstB[loader->displayIndex585] <= 0x97)
        {
            loader->display586 = 0;
            loader->display587 = -104 - loader->dstB[loader->displayIndex585];
        }
        else
        {
            loader->display586 = 0xA0;
            loader->display587 = 0;
        }
        if (++loader->display598 > 0x1D)
        {
            loader->display598 = 0;
            if (loader->display592 <= 3)
                loader->display592++;
            else if (loader->display58C <= 1)
                loader->display58C++;
        }
        for (i = loader->display586; i <= loader->display587; i++)
        {
            ((u16 *)gBg3LineBufA)[i * 2] = loader->dstA[loader->displayIndex585] +
                                           SCAN_WAVE(i + phaseA + loader->dstB[loader->displayIndex585],
                                                     loader->display58A, loader->display58C);
            ((u16 *)gBg3LineBufA)[i * 2 + 1] = loader->dstB[loader->displayIndex585] +
                                               SCAN_WAVE(i + phaseB + loader->dstB[loader->displayIndex585],
                                                         loader->display590, loader->display592);
        }
    }

    loader->display58E += loader->display588;
    loader->display594 += loader->display596;
}

/* Per-frame BG3 line scroll: sets BG3's first-line offsets, copies the line-scroll buffer
   gBg3LineBufA into the buffer in gBg3LineBufB, and starts HBlank DMA0 to feed BG3HOFS from it
   line by line. */
void bg3_line_scroll_frame(void)
{
    vu16 *bgOffsetRegs = (vu16 *)0x04000014;
    u32 bg3Hofs = (u32)&bgOffsetRegs[4];
    void **lineBufSlot = &gBg3LineBufB;
    u16 *lineBuf = *lineBufSlot;

    bgOffsetRegs[4] = lineBuf[0];
    bgOffsetRegs[5] = lineBuf[1];
    cpu_fast_set(gBg3LineBufA, lineBuf, 0xA0);
    {
        vu32 *dma = (vu32 *)0x040000B0;
        vu16 *cnt = (vu16 *)0x040000BA;

        *cnt = 0;
        dma[0] = (u32)*lineBufSlot + 2;
        dma[1] = bg3Hofs;
        dma[2] = 0xA6400001;
    }
}

/* Per-frame line scroll: writes the first line's BG HOFS/VOFS from the current line-scroll buffer to the
 * BG register picked by the slot table, copies that buffer to the other one, and starts HBlank DMA0 to
 * feed the scroll register from the buffer line by line. */
void line_scroll_frame_slot(void)
{
    u32 index = gAreaLayerCfg[0xB] & 0x1F;
    u32 bgOffset = gBgSlotTable[index].index << 2;
    vu16 *bgHofs = (vu16 *)(0x04000014 + bgOffset);
    void **slot = &gBg3LineBufB;
    u16 *lineTab = *slot;

    *bgHofs = lineTab[0];
    *(vu16 *)(bgOffset + 0x04000016) = lineTab[1];
    cpu_fast_set(gBg3LineBufA, lineTab, 0xA0);
    {
        vu32 *dma = (vu32 *)0x040000B0;
        vu16 *cnt = (vu16 *)0x040000BA;
        *cnt = 0;
        dma[0] = (u32)*slot + 2;
        dma[1] = (u32)bgHofs;
        dma[2] = 0xA6400001;
    }
}

/* Stops the line scroll: turns off HBlank DMA0 (DMA0CNT_H), drops its frame callback, frees both
   line-scroll buffers (gBg3LineBufA / gBg3LineBufB) and clears the object's line-scroll flag. */
void obj_stop_line_scroll(u8 *obj)
{
    *(vu16 *)0x040000BA = 0;
    set_0d80_slot(0, 0);
    if (gBg3LineBufB != NULL)
        heap_free_a(gBg3LineBufB);
    if (gBg3LineBufA != NULL)
        heap_free_a(gBg3LineBufA);
    obj[0x584] = 0;
}

/* Sets BG palette entry 0 from the line-colour buffer, then starts an HBlank-timed, repeating DMA (channel 3)
   that copies the buffer to the BG palette on every scanline, so the palette can change per line. */
void copy_palette_head_dma(void)
{
    vu16 *bgPalette = (vu16 *)0x05000000;
    u16 *lineColours = gBg3GradientLines;

    *bgPalette = *lineColours;
    {
        vu32 *dma = (vu32 *)0x040000B0;
        vu16 *dmaCntH = (vu16 *)0x040000BA;
        *dmaCntH = 0;
        dma[0] = (u32)(lineColours + 1);
        dma[1] = (u32)bgPalette;
        dma[2] = 0xA2400001;
    }
}

/* Empty no-op: does nothing. Fills a function slot that needs a callback which does nothing. */
void stub_nop_2_0805CF74(void)
{
}

/* Destroys a BG3 gradient scroll object (see init_bg3_scroll_obj): clears its class pointer and
   gradient flag, turns off the HBlank DMA and its 0d80 callback slot, frees both gradient buffers
   (the colour table gBg3GradientColors and its HBlank copy gBg3GradientLines), then removes the object's task. */
void map_view_map_obj_destroy(u8 *scroll, u32 taskKind)
{
    *(void **)(scroll + 0x18) = (void *)gMapBg3ScrollClass;
    *(vu16 *)0x040000BA = 0;
    set_0d80_slot(0, 0);
    scroll[0x1C] = 0;
    if (gBg3GradientLines != NULL)
        heap_free_a(gBg3GradientLines);
    if (gBg3GradientColors != NULL)
        heap_free_a(gBg3GradientColors);
    task_remove((struct ListNode *)scroll, taskKind);
}

/* Refreshes one of the map object's state-sprite menu entries (slot 0-3) with the given value, using the
 * menu table the sprites were allocated in. */
void set_state_sprite_value(struct MapLoaderObj *obj, u8 slot, u8 value)
{
    menu_entry_refresh(obj->stateSpriteCtx, obj->stateSpriteSlots[slot], value);
}

/* Allocates the state sprite for one slot of the current map's sprite list
   (gSpriteTable, picked by gAreaLayerCfg[8]) when that slot's entry has bit 6 set.
   The sprite's tile is the entry's second byte with 0x5000 added. */
void create_state_sprite(struct MapLoaderObj *obj, u8 slot)
{
    void *spriteCtx = obj->stateSpriteCtx;

    if (spriteCtx != NULL)
    {
        u8 listIndex = gAreaLayerCfg[8];
        const u8 *list = (const u8 *)gSpriteTable[listIndex];

        if (list != NULL)
        {
            const u8 *item = (const u8 *)(slot * 4 + (u32)list);

            if (item[0] & 0x40)
            {
                u16 tile = item[1] | 0x5000;

                obj->stateSpriteSlots[slot] = sprite_alloc(spriteCtx, 0xFF, tile, 0xFF, 0xFFFF, 0xFFFF);
            }
        }
    }
}

/* Copies a tile rectangle into the map's layer 3 buffer (layerTiles, 0x9C). rect holds x, y, width,
 * height (one byte each), then width * height tile bytes; the buffer's row stride is the u16 at 0x26. */
void put_layer3_rect(u8 *obj, u8 *rect)
{
    u8 left = rect[0];
    u8 top = rect[1];
    u8 width = rect[2];
    u8 height = rect[3];
    u8 row;
    u8 col;
    u16 srcPos = 4;

    for (row = 0; row < height; row++)
    {
        u16 rowStart = (u16)(left + (top + row) * *(u16 *)(obj + 0x26));

        for (col = 0; col < width; col++)
            *(*(u8 **)(obj + 0x9C) + (rowStart + col)) = rect[srcPos++];
    }
}

/* Runs map_layer3_entry for every change in the current map's list whose group (bits 7-14 of
   the entry's groupBits) equals group. The list ends at the entry with bit 15 set. */
void layer3_entries_by_group(u8 *obj, u16 group)
{
    u8 variant = gAreaLayerCfg[0xA];

    if (variant != 0)
    {
        const u8 *list = (const u8 *)gLayer3Table[variant].list;
        u16 index = 0;
        u16 cur;

        do
        {
            cur = index;
            if ((((u32) * (u16 *)(list + cur * 20 + 0x12)) << 17) >> 24 == group)
                map_layer3_entry((struct MapLoaderObj *)obj, cur);
            index = (u16)(index + 1);
        } while ((list[cur * 20 + 0x13] & 0x80) == 0);
    }
}

/* Applies each change of the current map's list (gLayer3Table) whose attr field equals attr.
   attr is the 8-bit value at bits 15-22 of the entry's first word (flags and the byte after it),
   and the walk stops at the entry marked last (bit 7 of byte 0x13). */
void layer3_entries_by_attr(u8 *obj, u16 attr)
{
    u8 variant = gAreaLayerCfg[0xA];

    if (variant != 0)
    {
        const u8 *entries = (const u8 *)gLayer3Table[variant].list;
        u16 i = 0;
        u16 entryIndex;

        do
        {
            entryIndex = i;
            if ((((u32) * (u32 *)(entries + entryIndex * 20 + 0x10)) << 9) >> 24 == attr)
                map_layer3_entry((struct MapLoaderObj *)obj, entryIndex);
            i = (u16)(i + 1);
        } while ((entries[entryIndex * 20 + 0x13] & 0x80) == 0);
    }
}

/* Copies count * 4 halfwords from src into the object's halfword buffer (at 0xA8), starting at
 * entry slot * 4. */
void copy_halfwords_to_obj_buf(u8 *obj, u16 slot, u16 count, u16 *src)
{
    u16 i;

    slot *= 4;
    for (i = 0; i < count * 4; i++)
        ((struct {
            u8 filler0[0xA8];
            u16 *buf;
        } *)obj)
            ->buf[slot + i] = src[i];
}

/* Uploads tileCount tiles of animation frame frameIndex (an offset in gObjectTilesets) to VRAM from tile vramTile.
 * unused is the object pointer the caller passes, not read here. */
void map_anim2_upload(void *unused, u16 vramTile, u8 tileCount, u16 frameIndex)
{
    const u8 *src = (const u8 *)gObjectTilesets + gObjectTilesets[frameIndex];

    dma_copy_or_queue((void *)src, (void *)(0x06004000 + vramTile * 0x20), tileCount * 0x20, 0x20, 0);
}

/* Sets up a background view for a mode: fills the small buffer from the mode's fill word, builds the
   map buffer from the mode's 15x10 pattern (mirrored into the four corners of the 32x20 map), uploads
   both and clears the scroll pair. Returns 1, or 0 when the view is already set up. */
u32 init_bg_view(u8 *obj, u8 mode)
{
    u32 fillValue;
    const u8 *pattern;
    vu16 *scroll;
    u16 x;
    u16 y;
    u16 zero;
    u32 ret;

    if (obj[0xA] != 0)
        return 0;
    *(void **)(obj + 4) = heap_alloc(0x200, 1, gHeapTagBgViewSmall, 0);
    fillValue = gBgViewTable[mode].unk0;
    cpu_fast_set(&fillValue, *(void **)(obj + 4), 0x01000080);
    dma_copy_or_queue(*(void **)(obj + 4), (void *)0x06003E00, 0x200, 0x20, 2);
    *(void **)obj = heap_alloc(0x500, 1, gHeapTagBgViewLarge, 0);
    fillValue = 0;
    cpu_fast_set(&fillValue, *(void **)obj, 0x01000140);
    pattern = gBgViewTable[mode].unk4;
    for (y = 0; y <= 9; y++)
    {
        for (x = 0; x <= 14; x++)
        {
            (*(u16 **)obj)[y * 32 + x] = 0xF1F0 + pattern[y * 15 + x];
            (*(u16 **)obj)[y * 32 + 29 - x] = 0xF5F0 + pattern[y * 15 + x];
            (*(u16 **)obj)[(19 - y) * 32 + x] = 0xF9F0 + pattern[y * 15 + x];
            (*(u16 **)obj)[(19 - y) * 32 + 29 - x] = 0xFDF0 + pattern[y * 15 + x];
        }
    }
    dma_copy_or_queue(*(void **)obj, (void *)0x06003000, 0x500, 0x20, 2);
    gBg0CntShadow = 0x600;
    scroll = &gBg0HOfsShadow;
    *scroll = 0;
    scroll++;
    *scroll = 0;
    zero = 0;
    obj[0xB] = mode;
    *(u16 *)(obj + 8) = zero;
    ret = 1;
    obj[0xA] = ret;
    return ret;
}

// Ends the view transition: frees both buffers and restores the display mode if the view
// changed it (map_obj_free_bufs is the same as a function).
static inline void map_view_free_bufs(u8 *obj)
{
    obj[0xA] = 0;
    if (*(void **)(obj + 4) != NULL)
        heap_free_a(*(void **)(obj + 4));
    if (*(void **)obj != NULL)
        heap_free_a(*(void **)obj);
    if (gBgViewTable[obj[0xB]].unkC != 0)
        gBg0CntShadow = 0x1508;
}

u32 map_view_transition_step(u8 *obj)
{
    const u8 *bits;
    u8 *buf;
    u32 k;
    u32 t;

    if (obj[0xA] == 0)
        return 0;
    bits = gBgViewTable[obj[0xB]].unk8;
    k = 0;
    buf = *(u8 **)(obj + 4);
    do
    {
        u32 step = *(u16 *)(obj + 8);
        u32 next = k + 1;
        if (k <= step)
        {
            u32 n = (u16)(step - k);
            u32 row;
            s32 three;
            u8 j;

            if (n > 0xF)
                n = 0xF;
            j = 0;
            three = 3;
            row = k << 5;
            do
            {
                s32 v = (bits[((j >> 2) << 4) + n] >> ((three & ~j) << 1)) & three;
                switch (v)
                {
                case 0:
                    (*(u8 **)(obj + 4))[row + j] = v;
                    break;
                case 1:
                    (*(u8 **)(obj + 4))[row + j] = 0x90;
                    break;
                case 2:
                    (*(u8 **)(obj + 4))[row + j] = 9;
                    break;
                case 3:
                    (*(u8 **)(obj + 4))[row + j] = 0x99;
                    break;
                }
                j = (u8)(j + 1);
                buf = *(u8 **)(obj + 4);
            } while (j <= 0x1F);
        }
        k = (u16)next;
    } while (k <= 0xF);
    dma_copy_or_queue(buf, (void *)0x06003E00, 0x200, 0x20, t = 0);
    t = *(u16 *)(obj + 8) + 1;
    *(u16 *)(obj + 8) = t;
    if ((u16)t > 0x20)
    {
        map_view_free_bufs(obj);
        return 0;
    }
    return 1;
}

/* Ends a map view transition: clears its active flag, frees its two buffers (at +0 and +4) and,
   if the view's mode changed the display, restores the display mode to 0x1508. */
void map_obj_free_bufs(u8 *view)
{
    view[0xA] = 0;
    if (*(void **)(view + 4) != NULL)
        heap_free_a(*(void **)(view + 4));
    if (*(void **)view != NULL)
        heap_free_a(*(void **)view);
    if (gBgViewTable[view[0xB]].unkC != 0)
        gBg0CntShadow = 0x1508;
}

/* Destructor helper: frees the heap block when bit 0 of the destroy flags is set. */
void free_block_if_bit0(void *block, u32 destroyFlags)
{
    if (destroyFlags & 1)
        heap_free_b(block);
}

/* Clears the flag byte at offset 0xA of a block (the one embedded at obj+0x20 in init_vt_08cddc68) and
 * returns the block. */
u8 *clear_byte_0a(u8 *block)
{
    block[0xA] = 0;
    return block;
}

extern const u8 gMapObjLoaderClass[];
extern const u8 gHeapTagMapBuf94[];
extern const u8 gHeapTagMapBuf98[];
extern const u8 gHeapTagMapBufA8[];
extern const u8 gHeapTagMapBufA4[];

/* Sets up a map loader object: task node, four cleared buffers (heap blocks at +0x94, +0x98, +0xA4, +0xA8),
   the start phase and position, the map state for selector, and the BG0-BG2 control registers. The layer
   order comes from bits 5-6 of gAreaLayerCfg[2]; it picks the priority of BG1, BG2 and BG3. */
struct MapLoaderObj *init_map_obj(struct MapLoaderObj *obj, u8 kind, u32 data, u16 selector, u16 y, u16 x,
                                  u32 extra)
{
    void **buf94;
    void **buf98;
    void **bufA8;
    void **bufA4;
    u32 zero;
    u16 phase;
    u8 layerOrder;
    u16 bg1Priority;
    u16 bg2Priority;
    u16 bg3Priority;

    task_insert((struct ListNode *)obj, kind, (u8 *)data);
    obj->desc = (void *)gMapObjLoaderClass;
    *(u32 *)((u8 *)obj + 0xA3C) = extra;
    buf94 = (void **)((u8 *)obj + 0x94);
    *buf94 = heap_alloc(0x3000, 1, gHeapTagMapBuf94, 0);
    buf98 = (void **)((u8 *)obj + 0x98);
    *buf98 = heap_alloc(0x3000, 1, gHeapTagMapBuf98, 0);
    bufA8 = (void **)((u8 *)obj + 0xA8);
    *bufA8 = heap_alloc(0x2800, 1, gHeapTagMapBufA8, 0);
    bufA4 = (void **)((u8 *)obj + 0xA4);
    *bufA4 = heap_alloc(0x2000, 1, gHeapTagMapBufA4, 0);
    zero = 0;
    cpu_fast_set(&zero, *buf94, 0x01000C00);
    zero = 0;
    cpu_fast_set(&zero, *buf98, 0x01000C00);
    zero = 0;
    cpu_fast_set(&zero, *bufA8, 0x01000A00);
    zero = 0;
    cpu_fast_set(&zero, *bufA4, 0x01000800);
    phase = 0xFFFB;
    *(u16 *)&obj->phase = phase;
    obj->selector = selector;
    obj->impulseY = y;
    obj->baseX = x;
    map_view_load_map_state((struct MapObj *)obj, obj->selector);
    anim_slots_clear(obj);
    layerOrder = gAreaLayerCfg[2] & 0x60;
    bg1Priority = 0;
    bg2Priority = 0;
    bg3Priority = 0;
    switch (layerOrder)
    {
    case 0:
        bg1Priority = 1;
        bg2Priority = 2;
        bg3Priority = 3;
        break;
    case 0x20:
        bg1Priority = 1;
        bg2Priority = 3;
        bg3Priority = 2;
        break;
    case 0x40:
        bg1Priority = 2;
        bg2Priority = 3;
        bg3Priority = 1;
        break;
    }
    *(vu16 *)0x0200000A = bg1Priority | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(0) | BGCNT_CHARBASE(1));
    *(vu16 *)0x0200000C = bg2Priority | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(2) | BGCNT_CHARBASE(1));
    *(vu16 *)0x0200000E = bg3Priority | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(4) | BGCNT_CHARBASE(1));
    return obj;
}

void map_obj_loader_step(struct MapLoaderObj *obj)
{
    const u8 *gfx;
    const u32 *offsets;
    u8 tileset;
    u32 entry;
    u32 zero;
    u32 i;

    gfx = gTbase;
    offsets = (const u32 *)gfx;
    tileset = gAreaLayerCfg[3];
    switch ((s16)(obj->phase + 5))
    {
    case 0:
        ((u8 *)obj)[0xA39] = 1;
        upload_map_palettes((u8 *)obj);
        zero = 0;
        gTileUnpackJob[0] = zero;
        {
            register const u8 *list asm("r1") = gLoadList;

            do
            {
                i = tileset * 4;
                entry = *((const u8 *)(i + (u32)list));
            } while (0);
        }
        if (entry != 0xFF)
        {
            gTileUnpackJob[1] = (u32)(gfx + offsets[entry]);
            gTileUnpackJob[2] = *(u32 *)((u8 *)obj + 0xA4);
            gTileUnpackJob[3] = zero;
            table_register((struct UnpackJob *)gTileUnpackJob);
        }
        obj->phase++;
        break;
    case 1:
    {
        u32 state = gTileUnpackJob[0];

        if (state != 0)
            break;
        {
            const u8 *list = gLoadList;

            if (list[tileset * 4] != 0xFF)
                cpu_fast_set(*(void **)((u8 *)obj + 0xA4), (void *)0x06004000, 0x800);
        }
        gTileUnpackJob[0] = state;
        i = tileset * 4 + 1;
        {
            register const u8 *p asm("r1") = &gLoadList[i];

            entry = *p;
        }
        if (entry != 0xFF)
        {
            gTileUnpackJob[1] = (u32)(gfx + offsets[entry]);
            gTileUnpackJob[2] = *(u32 *)((u8 *)obj + 0xA4);
            gTileUnpackJob[3] = state;
            table_register((struct UnpackJob *)gTileUnpackJob);
        }
        obj->phase++;
        break;
    }
    case 2:
    {
        u32 state = gTileUnpackJob[0];

        if (state != 0)
            break;
        {
            const u8 *list = gLoadList;

            if (list[tileset * 4 + 1] != 0xFF)
                cpu_fast_set(*(void **)((u8 *)obj + 0xA4), (void *)0x06006000, 0x800);
        }
        gTileUnpackJob[0] = state;
        i = tileset * 4 + 2;
        {
            register const u8 *p asm("r1") = &gLoadList[i];

            entry = *p;
        }
        if (entry != 0xFF)
        {
            gTileUnpackJob[1] = (u32)(gfx + offsets[entry]);
            gTileUnpackJob[2] = *(u32 *)((u8 *)obj + 0xA4);
            gTileUnpackJob[3] = state;
            table_register((struct UnpackJob *)gTileUnpackJob);
            obj->phase++;
        }
        else
        {
            obj->phase = -1;
        }
        break;
    }
    case 3:
        if (gTileUnpackJob[0] != 0)
            break;
        {
            const u8 *list = gLoadList;

            if (list[tileset * 4 + 2] != 0xFF)
                cpu_fast_set(*(void **)((u8 *)obj + 0xA4), (void *)0x06008000, 0x800);
        }
        obj->phase++;
        break;
    case 4:
        load_map_view((struct MapObj *)obj);
        anim_slots_load(obj);
        obj->phase++;
        break;
    default:
        map_anim_slots_update((u8 *)obj);
        break;
    }
}

/* Loads the current map's BG palettes (from gMapPalettesB in link mode, else gMapPalettesA; the
   set starts with a table of offsets, picked by gRomBlockTable[gAreaLayerCfg[5]]) into the BG
   palette shadow gBgPaletteShadow. Each of palettes 0-14 is copied only if one of its colours 1-15
   isn't black, so palettes the map leaves empty keep what's there. Then all 15 are marked dirty. */
void upload_map_palettes(u8 *obj)
{
    register const u8 *set asm("r2");
    const u8 *palettes;
    u16 pal;
    u16 color;
    u8 used;

    if (gSys.linkMode != 1) /* not in link mode */
    {
        goto single_player;
    }
    set = gMapPalettesB;
    goto have_set;
single_player:
    set = gMapPalettesA;

have_set:
    palettes = set + ((const u32 *)set)[gRomBlockTable[gAreaLayerCfg[5]]];

    for (pal = 0; pal < 15; pal++)
    {
        /* 16 colours of 2 bytes per palette; colour 0 is transparent */
        used = 0;
        for (color = 1; color < 16; color++)
        {
            if ((palettes[(pal * 32) + (color * 2)] != 0) || (palettes[((pal * 32) + (color * 2)) + 1] != 0))
            {
                used++;
            }
        }

        if (used != 0)
        {
            const u8 *src = palettes + (pal * 32);
            register u8 *shadow asm("r2") = gBgPaletteShadow;
            cpu_fast_set(src, (u8 *)((pal * 32) + (u32)shadow), 32 / 4);
        }
    }

    gSys.bgPalDirty = 0x7FFF;
}

/* For each of the three layers of the selected map (m->selector), reads the layer's layout: its size in blocks of
 * 15 x 10 tiles, and its cells, unpacked from the layout's flag bytes (four cells per flag byte, two high bits
 * each) into m->tilemap. The map's pixel size is stored for each layer. */
void load_layer_columns(u8 *obj)
{
    struct MetatileMapObj *m = (struct MetatileMapObj *)obj;
    const u8 *layouts = gLayouts;
    u16 row;
    u16 layer;
    const u16 *entry;
    const u8 *layout;
    s32 mapW;
    u8 stride;
    u8 mapH;
    u16 col;
    u16 sub;
    u16 src;
    u16 dst;
    u8 hiBits;
    u16 tile;

    for (layer = 0; layer <= 2; layer++)
    {
        entry = (const u16 *)(gColumnTable + (((2 - layer) << 1) + (m->selector << 3)));
        if (*entry != 0xFFFF)
        {
            layout = layouts + ((const u32 *)gLayouts)[*entry];
            mapW = layout[0] * 15;
            if ((mapW & 3) == 0)
                m->layerCols[layer] = stride = (mapW >> 2) << 2;
            else
                m->layerCols[layer] = stride = ((mapW >> 2) + 1) << 2;
            m->rows[layer] = mapH = layout[1] * 10;
            m->lastMapCols = m->mapCols[layer] = layout[0] * 15;
            m->lastMapRows = m->mapRows[layer] = layout[1] * 10;
            m->pixelW[layer] = layout[0] * 15 * 16;
            m->pixelH[layer] = layout[1] * 10 * 16;
            src = 2;
            dst = 0;
            for (row = 0; row < mapH; row++)
            {
                for (col = 0; col < stride; col += 4)
                {
                    hiBits = layout[src++];
                    for (sub = 0; sub < 4; sub++)
                    {
                        tile = ((hiBits & 0xC0) << 2) | layout[src++];
                        m->tilemap[(layer << 11) + dst] = tile;
                        hiBits <<= 2;
                        dst++;
                    }
                }
            }
        }
    }
}

/* Draws the three layers of the map object's 32x16 metatile view. A layer whose column entry for the
   current selector is 0xFFFF has nothing to draw; it is recorded in obj's 0xA5A byte instead. */
void draw_layer_metatiles(u8 *obj)
{
    u16 layer;
    const u8 *columns;
    s16 y;
    s16 x;
    for (layer = 0; layer <= 2; layer++)
    {
        columns = gColumnTable;
        if ((*((u16 *)(columns + (((2 - layer) << 1) + ((*((u16 *)(obj + 0x1E))) << 3))))) != 0xFFFF)
        {
            for (y = 0; y <= 15; y++)
            {
                for (x = 0; x <= 31; x++)
                {
                    u32 i = ((y * 0x30) + (layer << 11)) + x;
                    ((void (*)())blit_metatile)(obj, layer, x, y, (*((u16 **)(obj + 0x98)))[i]);
                }
            }
        }
        else
        {
            obj[0xA5A] = layer;
        }
    }
}

/*
 * Draws metatile `tileArg` (4 tilemap entries: top-left, top-right, bottom-left, bottom-right) at
 * metatile column col, row row into BG layer `layer` of the map's tilemap buffer (obj is a
 * struct MetatileMapObj); the same as draw_metatile_2x2. A layer is 64 x 32 tiles (0x800 entries):
 * two 32 x 32 screen blocks side by side, so bit 4 of col picks the right one (+0x400) and the low
 * 4 bits of col and row the place in it.
 */
void blit_metatile(u8 *obj, u16 layer, s16 col, u16 row, u32 tileArg)
{
    register u32 y asm("r5") = row;
    u16 tile = tileArg;
    u16(*metatiles)[4] = ((struct MetatileMapObj *)obj)->metatiles;
    u16 top;
    u16 bottom;

    if ((col & 0x10) == 0)
    {
        int mask = 0xF;
        int base = layer << 11;
        int ym = y & mask;
        top = base + (ym << 6) + ((col & mask) << 1);
        bottom = base + (((ym << 1) + 1) << 5) + ((col & mask) << 1);
    }
    else
    {
        int mask = 0xF;
        int base = layer << 11;
        int ym = y & mask;
        top = base + (ym << 6) + ((col & mask) << 1) + 0x400;
        bottom = base + (((ym << 1) + 1) << 5) + ((col & mask) << 1) + 0x400;
    }
    ((struct MetatileMapObj *)obj)->bgBuf[top] = metatiles[tile][0];
    ((struct MetatileMapObj *)obj)->bgBuf[top + 1] = metatiles[tile][1];
    ((struct MetatileMapObj *)obj)->bgBuf[bottom] = metatiles[tile][2];
    ((struct MetatileMapObj *)obj)->bgBuf[bottom + 1] = metatiles[tile][3];
}

void map_anim_slots_update(u8 *obj)
{
    struct MapLoaderObj *o = (struct MapLoaderObj *)obj;
    u8 i;
    u8 state;
    u8 zero;

    for (i = 0; i < 0x20; i++)
    {
        switch (o->anim[i].state & 0xF0)
        {
        case 0:
            break;
        case 0x10:
            if (--o->anim[i].timer == 0)
                o->anim[i].state = (o->anim[i].state & 0xF) + 0x20;
            break;
        case 0x20:
            state = o->anim[i].state & 0xF;
            zero = 0;
            state += 0x10;
            o->anim[i].state = state;
            switch (state & 0xF)
            {
            case 0:
                if (++o->anim[i].index >= o->anim[i].limit)
                    o->anim[i].index = zero;
                o->anim[i].timer = o->anim[i].offsets[o->anim[i].index];
                map_anim_upload((struct MapObj *)o, o->anim[i].value, o->anim[i].sub,
                                o->anim[i].tiles[o->anim[i].index]);
                break;
            case 1:
                if (o->anim[i].flags & 1)
                {
                    if (--o->anim[i].index < 0)
                    {
                        o->anim[i].flags++;
                        o->anim[i].index = 1;
                    }
                }
                else
                {
                    if (++o->anim[i].index >= o->anim[i].limit)
                    {
                        o->anim[i].flags++;
                        o->anim[i].index = o->anim[i].limit - 2;
                    }
                }
                o->anim[i].timer = o->anim[i].offsets[o->anim[i].index];
                map_anim_upload((struct MapObj *)o, o->anim[i].value, o->anim[i].sub,
                                o->anim[i].tiles[o->anim[i].index]);
                break;
            case 2:
                if (++o->anim[i].index >= o->anim[i].limit)
                {
                    o->anim[i].state = zero;
                }
                else
                {
                    o->anim[i].timer = o->anim[i].offsets[o->anim[i].index];
                    map_anim_upload((struct MapObj *)o, o->anim[i].value, o->anim[i].sub,
                                    o->anim[i].tiles[o->anim[i].index]);
                }
                break;
            }
            break;
        }
    }
}

// Resets the map animation slots: each slot's state, tile and frame fields and its 16
// frame tile/time pairs go back to zero. The loop bound is 0x20, although anim[] holds
// 16 slots, so the last 16 iterations also zero the struct fields after anim[]; the
// original does this, so it stays.
void anim_slots_clear(struct MapLoaderObj *obj)
{
    u8 i;
    u8 j;

    for (i = 0; i < 0x20; i++)
    {
        obj->anim[i].state = 0;
        obj->anim[i].value = 0;
        obj->anim[i].sub = 0;
        obj->anim[i].timer = 0;
        obj->anim[i].limit = 0;
        obj->anim[i].index = 0;
        obj->anim[i].flags = 0;
        for (j = 0; j < 0x10; j++)
        {
            obj->anim[i].tiles[j] = 0;
            obj->anim[i].offsets[j] = 0;
        }
    }
}

void anim_slots_load(struct MapLoaderObj *obj)
{
    s32 first;
    s32 slot;
    s32 i;
    s32 j;
    u32 last;
    const struct MapAnimEntry *list;

    first = (((u8 *)obj)[0xA5A] & 1) ? 0x10 : 0;
    for (i = 0, slot = first; i <= 0xF; i++, slot++)
    {
        obj->anim[slot].state = 0;
        obj->anim[slot].value = 0;
        obj->anim[slot].sub = 0;
        obj->anim[slot].timer = 0;
        obj->anim[slot].limit = 0;
        obj->anim[slot].index = 0;
        obj->anim[slot].flags = 0;
        for (j = 0; j <= 0xF; j++)
        {
            obj->anim[slot].tiles[j] = 0;
            obj->anim[slot].offsets[j] = 0;
        }
    }
    list = (const struct MapAnimEntry *)gAnimListTable[gAreaLayerCfg[7]];
    if (list != NULL)
    {
        i = 0;
        do
        {
            u8 flag = list[i].flag;

            if (flag & 0x40)
            {
                obj->anim[first].state = 0;
            }
            else
            {
                const struct MapAnimChunk *frames;

                obj->anim[first].state = (((u32)list[i].type << 30) >> 30) + 0x20;
                obj->anim[first].value = (*(const u32 *)&list[i] >> 10) & 0x3FF;
                obj->anim[first].sub = ((u32)list[i].unk2 << 23) >> 27;
                j = 0;
                frames = (const struct MapAnimChunk *)list[i].chunks;
                do
                {
                    obj->anim[first].tiles[j] = frames[j].x;
                    obj->anim[first].offsets[j] = frames[j].y & 0x7FFF;
                } while (!(frames[j++].y & 0x8000));
                obj->anim[first].limit = j;
                obj->anim[first].index = 0xFF;
                obj->anim[first].flags = 0;
            }
            first++;
        } while (!((last = list[i++].flag) & 0x80));
    }
}

// Starts map tile animation entryId of the current map's list (gAnimListTable[gAreaLayerCfg[7]])
// in the first free one of the 16 slots: its VRAM tile, tile count, play mode and the frame list
// (tileset index and duration per frame, the last one marked by bit 15). State 0x20 makes
// map_anim_slots_update upload the first frame. The enable bit (0x40) is read from the entry at the
// slot's index, not entryId's.
void map_anim2_start_0805E018(struct MapLoaderObj *obj, u16 entryId)
{
    u8 slot = 0;
    u8 count;
    u8 n;

    if (obj->anim[0].state != 0)
    {
        do
        {
            slot = (u8)(slot + 1);
            if (obj->anim[slot].state == 0)
                break;
        } while (slot <= 0xF);
    }

    if (slot <= 0xF)
    {
        u8 mapAnims = gAreaLayerCfg[7];
        const struct MapAnimEntry *list = (const struct MapAnimEntry *)gAnimListTable[mapAnims];

        if (list != NULL)
        {
            u8 enable = list[slot].flag;

            if (enable & 0x40)
            {
                const struct MapAnimChunk *frames;

                obj->anim[slot].state = (((u32)list[entryId].type << 30) >> 30) + 0x20;
                obj->anim[slot].value = (*(const u32 *)&list[entryId] >> 10) & 0x3FF;
                obj->anim[slot].sub = ((u32)list[entryId].unk2 << 23) >> 27;

                frames = (const struct MapAnimChunk *)list[entryId].chunks;
                count = 0;
                do
                {
                    n = count;
                    obj->anim[slot].tiles[n] = frames[n].x;
                    obj->anim[slot].offsets[n] = frames[n].y & 0x7FFF;
                    count = (u8)(count + 1);
                } while (!(frames[n].y & 0x8000));

                obj->anim[slot].limit = count;
                obj->anim[slot].index = 0;
                obj->anim[slot].flags = 0;
            }
        }
    }
}

// Queues a DMA of tileCount 32-byte tiles from object tileset `tileset` into VRAM at tile slot tileSlot.
void map_anim_upload(struct MapObj *obj, u16 tileSlot, u8 tileCount, u16 tileset)
{
    dma_copy_or_queue((u8 *)gObjectTilesets + gObjectTilesets[tileset],
                      (void *)(0x06004000 + tileSlot * 0x20), tileCount * 0x20, 0x20, 0);
}

/* Loads the current area: copies the 24-byte gAreaEntryTable entry areaIdx into the IWRAM copy
 * gAreaLayerCfg (the settings the map code reads for the current area). obj is unused. */
void map_view_load_map_state(struct MapObj *obj, u16 areaIdx)
{
    *(struct Block24 *)gAreaLayerCfg = *(struct Block24 *)&gAreaEntryTable[areaIdx];
}

/* Copies the current map's two tile layers from gLayerSets into obj->layerBuf: layer 1 at
 * entry 0, layer 2 at entry 0x800. The map id is the area entry's byte 4. */
void load_layer12_tiles(struct MapObj *obj, u32 unused)
{
    u16 i;
    u8 map_id;
    const u8 *set_base;
    const u32 *set_offsets;
    const struct MapLayerPair *layer_pairs;
    const u16 *tiles;

    set_base = (const u8 *)gLayerSets;
    set_offsets = gLayerSets;
    map_id = gAreaLayerCfg[4];
    layer_pairs = (const struct MapLayerPair *)gTblMapLayers;
    tiles = (const u16 *)(set_base + set_offsets[layer_pairs[map_id].layer1]);
    for (i = 0; i <= 0x7FF; i++)
    {
        ((u16 *)obj->angle)[i] = tiles[i];
    }
    tiles =
        (const u16 *)(set_base + set_offsets[((const struct MapLayerPair *)gTblMapLayers)[map_id].layer2]);
    for (i = 0; i <= 0x7FF; i++)
    {
        ((u16 *)obj->angle)[0x800 + i] = tiles[i];
    }
}

/* Loads the map's layer data and tiles, draws its metatiles, then DMAs the background map to VRAM
 * 0x06000000. */
void load_map_view(struct MapObj *obj)
{
    load_layer_columns((u8 *)obj);
    load_layer12_tiles(obj, 0);
    draw_layer_metatiles((u8 *)obj);
    dma_copy_or_queue(obj->bgMap, (void *)0x06000000, 0x3000, 0x20, 0);
}

/* Starts loading map area sel: the load phase is set to -5 (0xFFFB), then the area's map state is loaded. */
void begin_map_load(struct MapObj *obj, u16 sel)
{
    obj->loadPhase = 0xFFFB;
    obj->loadSel = sel;
    map_view_load_map_state(obj, obj->loadSel);
}

/* Tears down a map object loader: marks its class in the H slot, cancels its pending DMA to VRAM 0x06000000,
 * frees the wait, angle, bgMap and unk98 buffers that are set, and removes the object from its task list. */
void destroy_map_obj_loader(struct MapObj *obj, u32 arg)
{
    /* the loader keeps its class pointer in the H slot */
    obj->posH = (s32)gMapObjLoaderClass;
    dma_cancel_request(0x06000000);
    if (obj->wait != 0)
    {
        heap_free_a((void *)obj->wait);
    }
    if (obj->angle != 0)
    {
        heap_free_a((void *)obj->angle);
    }
    if (obj->unk98 != 0)
    {
        heap_free_a(obj->unk98);
    }
    if (obj->bgMap != 0)
    {
        heap_free_a(obj->bgMap);
    }
    task_remove((struct ListNode *)obj, arg);
}
