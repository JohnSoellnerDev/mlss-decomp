#include "global.h"
#include "structs.h"
#include "struct/area_entry.h"
#include "struct/map_obj.h"

void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);

extern const struct AreaEntry gAreaEntryTable[];
extern u8 gUnk_03000DD0[];
extern const u32 gObjectTilesets[];
extern const u8 gMapObjLoaderClass[];
extern const u16 gTblMapLayers[];
extern const u32 gLayerSets[];
extern const s16 gCosineTable[];
extern const s16 gSineTable[];

// Queues a DMA of tileCount 32-byte tiles from object tileset `tileset` into VRAM at tile slot tileSlot.
void map_anim_upload(struct MapObj *obj, u16 tileSlot, u8 tileCount, u16 tileset)
{
    dma_copy_or_queue((u8 *)gObjectTilesets + gObjectTilesets[tileset], (void *)(0x06004000 + tileSlot * 0x20), tileCount * 0x20, 0x20, 0);
}

/* Loads the current area: copies the 24-byte gAreaEntryTable entry areaIdx into the IWRAM copy
 * gUnk_03000DD0 (the settings the map code reads for the current area). obj is unused. */
void map_view_load_map_state(struct MapObj *obj, u16 areaIdx)
{
    *(struct Block24 *)gUnk_03000DD0 = *(struct Block24 *)&gAreaEntryTable[areaIdx];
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
    map_id = gUnk_03000DD0[4];
    layer_pairs = (const struct MapLayerPair *)gTblMapLayers;
    tiles = (const u16 *)(set_base + set_offsets[layer_pairs[map_id].layer1]);
    for (i = 0; i <= 0x7FF; i++)
    {
        ((u16 *)obj->angle)[i] = tiles[i];
    }
    tiles = (const u16 *)(set_base + set_offsets[((const struct MapLayerPair *)gTblMapLayers)[map_id].layer2]);
    for (i = 0; i <= 0x7FF; i++)
    {
        ((u16 *)obj->angle)[0x800 + i] = tiles[i];
    }
}
