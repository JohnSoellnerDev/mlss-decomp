#include "global.h"

struct MapPose
{
    u8 filler0[0x4];
    u16 unk4;
    u16 unk6;
    u8 filler8[0x11 - 0x8];
    u8 flip;
    u8 flags;
};

struct MapPart
{
    u8 filler0[0xB4];
    s16 flagB4;
    u8 fillerB6[0xD8 - 0xB6];
    s32 targetX;
    s32 targetY;
    s32 targetH;
};

struct AreaEntry
{
    u8 area;
    u8 unk1;
    u8 filler2[22];
};

struct Block24
{
    u8 bytes[24];
};

struct MapObj
{
    u8 filler0[0x08];
    struct MapPose *pose;
    u8 filler0C[0x10 - 0x0C];
    s32 posX;
    s32 posY;
    s32 posH;
    u16 loadPhase;
    u16 loadSel;
    u8 filler20[0x28 - 0x20];
    struct MapPart *part;
    struct MapObj *owner;
    struct MapObj *sprite;
    u8 filler34[0x38 - 0x34];
    s32 baseX;
    s32 baseY;
    s32 baseH;
    u8 filler44[0x4C - 0x44];
    void (*state)(struct MapObj *);
    u8 filler50[0x68 - 0x50];
    void (*handler68)(struct MapObj *);
    s32 link;
    u8 filler70[0x74 - 0x70];
    u8 tag;
    u8 filler75[0x77 - 0x75];
    u8 bits77;
    u8 mode78;
    u8 flags79;
    s16 motionStart;
    s16 motionSpeed;
    u8 filler7E[0x80 - 0x7E];
    s32 index;
    s32 targetX;
    s32 targetY;
    s32 targetH;
    u8 filler90[0x94 - 0x90];
    void *bgMap;
    void *unk98;
    s32 param9C;
    s32 radius;
    s32 wait;
    u16 *layerBuf;
    u16 timer;
    s16 dx;
    s16 dy;
    s16 dh;
};

void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);

extern const struct AreaEntry gAreaEntryTable[];
extern u8 gUnk_03000DD0[];
extern const u32 gObjectTilesets[];
extern const u8 gMapObjLoaderClass[];
/* gTblMapLayers, per map: the indices into gLayerSets of its layers 1 and 2 */
struct MapLayerPair
{
    u16 layer1;
    u16 layer2;
};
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
        obj->layerBuf[i] = tiles[i];
    }
    tiles = (const u16 *)(set_base + set_offsets[((const struct MapLayerPair *)gTblMapLayers)[map_id].layer2]);
    for (i = 0; i <= 0x7FF; i++)
    {
        obj->layerBuf[0x800 + i] = tiles[i];
    }
}
