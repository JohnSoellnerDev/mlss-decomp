#include "global.h"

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

/* The map object's metatile layers (as struct MetatileMapObj in code_0805799C.c). */
struct MetatileMapObj
{
    u8 filler0[0x1E];
    u16 selector;
    u8 filler20[0x2A - 0x20];
    u16 layerCols[3];
    u8 filler30[0x94 - 0x30];
    u16 *bgBuf;
    u16 *tilemap;
    u8 filler9C[0xA8 - 0x9C];
    u16 (*metatiles)[4];
    u8 fillerAC[0x579 - 0xAC];
    u8 bgDirty;
};

extern const u32 gSceneDataPtrTable[];
extern const struct AreaEntry gAreaEntryTable[];
extern const u8 gClassDc68[];
extern u8 gUnk_03000DD0[];
extern const u8 gMapObjLoadClass[];
extern const u8 gTilePtrNone[];
extern const u8 gColumnTable[];
extern const u8 gCollisionGrids[];
extern const u8 gHeapTagObjBuf6c[];
extern const u8 gHeapTagObjBuf74[];
extern const u8 gHeapTagObjBuf68[];
extern const u8 gHeapTagObjBuf70[];
extern const u8 gHeapTagObjBuf78[];
extern u8 gUnk_03000DE8[];

void task_insert(void *node, u8 kind, u32 data);
void task_remove(void *node, u32 kind);
void free_block_if_bit0(void *ptr, u32 flags);
void clear_byte_0a(void *p);
void load_map_layout(u8 *obj);
void load_map_tilemap_layers(u8 *obj, u32 mode);
void calc_obj_scaled_pos(u8 *obj);
void redraw_map_columns(u8 *obj);
void write_scroll_shadows(u8 *obj);
void copy_map_layers_12(u8 *obj, u32 unused);
void obj_setup_track_layouts(u8 *obj);
void redraw_track_tiles(u8 *obj);
void *heap_alloc(u32 size, u32 mode, const u8 *tag, u32 flags);
void heap_free_a(void *p);
void cpu_fast_set(const void *src, void *dst, u32 control);
u32 dma_cancel_request(u32 dst);
void draw_metatile_2x2(u8 *obj, u32 layer, s32 col, s32 row, u16 tile);

/* The map object's layer sizes as redraw_map_column reads them (struct TrackObj in code_0805799C.c). */
struct MapLayers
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
    u8 filler78[0x98 - 0x78];
    u16 *metatileMap;
};

struct SelRecord
{
    u8 animIndex;
    u8 metatileIndex;
    u8 chunkIndex0;
    u8 chunkSet;
    u8 filler4;
    u8 spriteIndex;
    u8 filler6;
    u8 waveFlags; /* bit 7: the map scrolls in a wave; bits 0-2: gWaveX/gWaveY index; bits 4-5: scale */
    u8 origin;    /* bits 4-7: base x in 32 pixels, bits 0-3: base y in 16 pixels */
    u8 bgBits;    /* bits 4-7, 0-3: gBgShadowBits index of BG0CNT, BG1CNT */
    u8 filler10[2];
};
extern const struct SelRecord gSelTable[];
extern const u8 gObjectPalettesA[];
extern const u8 gObjectPalettesB[];
extern const u8 gPalIndexTable[];
extern u16 gUnk_02000010[];
void map_load_chunks(u8 *obj);
void map_load_metatiles(u8 *obj);
void map_blit_chunks(u8 *obj);
void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);
void map_obj_draw(u8 *obj);

/* Redraws the part of one metatile layer's row that is on screen into the BG buffer: the 16-tile
 * block for column col (left or right half of the 32-tile map), two tile rows at row. Sets
 * obj->bgDirty. Does nothing when the layer has no layout for the current selector. */
void redraw_metatile_row(struct MetatileMapObj *obj, u16 slot, u16 col, u16 row)
{
    u16 (*metatiles)[4];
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
  signedCol = (s16) col;
  colInBlock = signedCol & 0xF;
  signedRow = (s16) row;
  leftBase = (slot << 11) + (colInBlock << 1);
  rightBase = ((slot << 11) + (colInBlock << 1)) + 0x400;
  columns = (u8 *) gColumnTable;
  if ((*((u16 *) (columns + (((2 - slot) << 1) + (obj->selector << 3))))) == 0xFFFF)
  {
    return;
  }
  stride = obj->layerCols[slot];
  if (signedRow < 0)
  {
    row = 0;
  }
  tileIdx = ((slot << 11) + (stride * ((s16) row))) + signedCol;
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

    ((u8 *)obj)[0x579] = 1;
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
        draw_metatile_2x2((u8 *)obj, slot, (s16)(i + dstCol), dy >> 16, obj->metatileMap[(slot << 11) + off + x]);
    }
}

void draw_metatile_2x2(u8 *obj, u32 layer, s32 col, s32 row, u16 tile);
/* Redraws one 2-tile-wide column of a scrolling layer's metatile map, 13 metatiles tall, at screen column dstCol
   from map column col (both wrapped around the layer's size), starting at map row row (the screen row is dstRow).
   Columns the column table marks 0xFFFF are not drawn. Also sets the map's redraw flag. */
void redraw_map_column(struct MapLayers *map, u16 layer, u16 col, u16 row, u16 dstCol, u16 dstRow)
{
    u8 *columnTable;
    u16 layerStride;
    u16 i;
    u16 size;
    s16 mapRow;
    s16 mapCol;

    ((u8 *)map)[0x579] = 1;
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
        draw_metatile_2x2((u8 *)map, layer, (s16)dstCol, (s16)(i + dstRow),
            map->metatileMap[(layer << 11) + mapRow * layerStride + mapCol]);
    }
}

// Overwrites one field of the current area entry (gUnk_03000DD0, the IWRAM copy of a
// gAreaEntryTable entry). Fields are numbered 0: byte 0x00, 1-10: bytes 0x02-0x0B,
// 11-14: the u16 halves at 0x0C-0x12, 15: byte 0x14, 16: byte 0x01.
void map_state_set_field_by_index(u32 unused, u8 field, u16 value)
{
    switch (field)
    {
    case 0:
        gUnk_03000DD0[0] = value;
        break;
    case 1:
        gUnk_03000DD0[2] = value;
        break;
    case 2:
        gUnk_03000DD0[3] = value;
        break;
    case 3:
        gUnk_03000DD0[4] = value;
        break;
    case 4:
        gUnk_03000DD0[5] = value;
        break;
    case 5:
        gUnk_03000DD0[6] = value;
        break;
    case 6:
        gUnk_03000DD0[7] = value;
        break;
    case 7:
        gUnk_03000DD0[8] = value;
        break;
    case 8:
        gUnk_03000DD0[9] = value;
        break;
    case 9:
        gUnk_03000DD0[10] = value;
        break;
    case 10:
        gUnk_03000DD0[11] = value;
        break;
    case 11:
        ((struct MapStateDD0 *)gUnk_03000DD0)->half[0] = value;
        break;
    case 12:
        ((struct MapStateDD0 *)gUnk_03000DD0)->half[1] = value;
        break;
    case 13:
        ((struct MapStateDD0 *)gUnk_03000DD0)->half[2] = value;
        break;
    case 14:
        ((struct MapStateDD0 *)gUnk_03000DD0)->half[3] = value;
        break;
    case 15:
        gUnk_03000DD0[20] = value;
        break;
    case 16:
        gUnk_03000DD0[1] = value;
    }
}

extern u16 gUnk_02000014[];
extern u16 gUnk_02000016[];
extern u16 gUnk_0200001C[];

/* The map object's scroll state for its 3 BG layers (index 2 is the main layer). */
struct ScrollObj
{
    u8 filler0[0x22];
    u16 targetX;
    u16 targetY;
    u8 filler26[0x36 - 0x26];
    u16 width[3];
    u16 height[3];
    u8 filler42[0x4E - 0x42];
    s16 camX[3];
    s16 camY[3];
    s16 scrollX[3];
    s16 scrollY[3];
    s16 unk66[3];
    s16 unk6C[3];
    u16 baseX[3];
    u16 baseY[3];
    s16 rateX[3];
    s16 rateY[3];
    u8 flags[3];
    u8 filler8D[0x579 - 0x8D];
    u8 bgDirty;
};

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
    p = gUnk_02000014;
    *p = 0x1FF & obj->scrollX[0];
    p += 2;
    *p = 0x1FF & obj->scrollX[1];
    {
        register vu16 *bg3 asm("r2") = gUnk_0200001C;
        *bg3 = 0x1FF & obj->scrollX[2];
    }
    q = gUnk_02000016;
    *q = *(u8 *)&obj->scrollY[0];
    q += 2;
    *q = *(u8 *)&obj->scrollY[1];
    q += 2;
    *q = *(u8 *)&obj->scrollY[2];
    redraw_map_columns((u8 *)obj);
    obj->bgDirty = 1;
}

/*
 * Constructor of the map loader task (class gMapObjLoadClass; obj_free_buffers_and_remove is its
 * destructor). Inserts the task, starts the loading phase at -5 (see obj_load_step), keeps the
 * area index and the extra argument, allocates and clears its three buffers (0x3000 bytes at
 * obj + 0x68, 0x6000 for the tileset graphics at +0x70, 0x200 for the palette at +0x78), copies
 * the area's gAreaEntryTable entry to gUnk_03000DE8 (bit 15 of the index is a flag) and zeroes
 * the layers' scroll positions at +0x4E..+0x64.
 */
u8 *obj_init_task_and_buffers(u8 *obj, u8 prio, u32 arg, u16 areaIndex, u16 extra)
{
    u32 zero;
    u32 clear;
    u16 firstPhase;

    task_insert(obj, prio, arg);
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
    *(struct Block24 *)gUnk_03000DE8 = *(struct Block24 *)&gAreaEntryTable[*(u16 *)(obj + 0x1E) & 0x7FFF];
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

void obj_copy_rom_block(u8 *obj);
void obj_rebuild_map_tiles(u8 *obj);
/* gTbase: a block of graphics, headed by a table of u32 offsets into it.
 * gLoadList: per tileset (gUnk_03000DE8[3], the area entry's byte 3), 4 indices into gTbase's
 * table, 0xFF for none. */
extern const u8 gTbase[];
extern const u8 gLoadList[];
/* a copy request: [0] state (0 = done, 2 = queued), [1] source, [2] destination, [3] 0 */
extern u32 gUnk_03000DC0[];
/* queues a copy request for the interrupt handler, or runs it at once when none is installed */
void table_register(void *entry);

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
    tileset = gUnk_03000DE8[3];
    switch ((s16)(*(u16 *)(obj + 0x1C) + 5))
    {
    case 0:
        obj_copy_rom_block(obj);
        zero = 0;
        gUnk_03000DC0[0] = zero;
        {
            register const u8 *list asm("r0") = gLoadList;
            entry = list[tileset * 4];
        }
        if (entry != 0xFF)
        {
            gUnk_03000DC0[1] = (u32)(gfx + offsets[entry]);
            gUnk_03000DC0[2] = *(u32 *)(obj + 0x70);
            gUnk_03000DC0[3] = zero;
            table_register(gUnk_03000DC0);
        }
        (*(u16 *)(obj + 0x1C))++;
        break;
    case 1:
    {
        register u32 *req asm("r3") = gUnk_03000DC0;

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
            table_register(req);
        }
        (*(u16 *)(obj + 0x1C))++;
        break;
    }
    case 2:
    {
        register u32 *req asm("r3") = gUnk_03000DC0;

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
            table_register(req);
        }
        (*(u16 *)(obj + 0x1C))++;
        break;
    }
    case 3:
        if (gUnk_03000DC0[0] != 0)
            break;
        (*(u16 *)(obj + 0x1C))++;
        break;
    case 4:
        obj_rebuild_map_tiles(obj);
        (*(u16 *)(obj + 0x1C))++;
        break;
    }
}

void draw_metatile_pal(u8 *obj, u16 row, s32 col, s32 sub, u16 tile);
/* Redraws the on-screen tiles of each track layer: the 17x13 metatile window around the layer's
 * scroll position, trimmed at the top, left, right and bottom edges of the map, through
 * draw_metatile_pal. Layers without a layout are skipped. */
void redraw_track_tiles(u8 *obj)
{
    struct MapLayers *map = (struct MapLayers *)obj;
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

/* gTblMapLayers, per map: the indices into gLayerSets of its layers 1 and 2 */
struct MapLayerPair
{
    u16 layer1;
    u16 layer2;
};
extern const u16 gTblMapLayers[];
extern const u32 gLayerSets[];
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

extern const u8 gLayouts[];
/* Fills the track map for the three background layers from the layouts chosen by the
 * selector: each layout gives its size in 15x10-tile blocks and its tiles as 2-bit-extended
 * groups of four. A layer with no layout copies the sizes of layer 2. */
void obj_setup_track_layouts(u8 *obj)
{
    struct MapLayers *m = (struct MapLayers *)obj;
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

/* Copies the two metatile layers of the current map (its gTblMapLayers pair, looked up by gUnk_03000DE8[4])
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
    mapId = gUnk_03000DE8[4];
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

extern u8 gSys[];
extern const u8 gMapPalettesA[];
extern const u8 gMapPalettesB[];

static inline const u8 *map_palette_set(void)
{
    if ((gSys[0x888] & 6) == 2)
        return gMapPalettesB;
    return gMapPalettesA;
}
extern const u8 gRomBlockTable[];
extern u8 gUnk_03000DE8[];
/* Copies the current map's BG palette set into the 0x78-byte buffer that obj points to at obj+0x78:
 * gMapPalettesB in link mode, else gMapPalettesA. The set starts with a table of offsets, and the
 * entry is picked by gRomBlockTable[the current area entry's palette byte]. */
void obj_copy_rom_block(u8 *obj)
{
    register const u8 *src asm("r2");
    if ((gSys[0x888] & 6) != 2)
        goto use_default;
    src = gMapPalettesB;
    goto copy;
use_default:
    src = gMapPalettesA;
copy:
    cpu_fast_set(src + ((const u32 *)src)[gRomBlockTable[gUnk_03000DE8[5]]], *(void **)(obj + 0x78), 0x78);
}

/* Rebuilds the map's track and metatile tile buffers: allocates both, clears them to zero, sets up the
 * track layouts, copies the map layers and redraws the track tiles, then frees the two buffers again. */
void obj_rebuild_map_tiles(u8 *obj)
{
    struct MapLayers *map = (struct MapLayers *)obj;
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
    task_remove(obj, kind);
}

/* Returns byte 1 (unk1) of the gAreaEntryTable entry for area index `areaIdx`; the flag bit of the index is not masked here. */
u8 area_entry_byte1(u32 unused, u16 areaIdx)
{
    return gAreaEntryTable[areaIdx].unk1;
}

/* Returns the `area` byte of the gAreaEntryTable entry `idx` (`unused` is the callers' extra argument, ignored). */
u8 area_table_lookup_0805A6EC(u32 unused, u16 idx)
{
    return gAreaEntryTable[idx].area;
}

/* Loads the current area: copies the 24-byte gAreaEntryTable entry areaIdx (the map's index, flag bit
 * cleared) into the IWRAM copy gUnk_03000DD0, which the map code reads for the area's settings. */
void map_obj_draw_load_map_state(u32 unused, u16 areaIdx)
{
    *(struct Block24 *)gUnk_03000DD0 = *(struct Block24 *)&gAreaEntryTable[areaIdx];
}

/* Returns entry index of the scene data pointer table (gSceneDataPtrTable). */
u32 table_083b0dac(u16 index)
{
    return gSceneDataPtrTable[index];
}

/* Counts the gAreaEntryTable entries before the terminator: an entry whose first two bytes are both 0xFF. */
u16 count_area_entries(void)
{
    u32 count = 0;
    const struct AreaEntry *entry = gAreaEntryTable;

    while (entry->area != 0xFF && entry->unk1 != 0xFF)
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
    vu16 *hofs;
    register vu16 *vofs asm("r1");

    hofs = gUnk_02000014;
    *hofs = 0x1FF & *(u16 *)(obj + 0x5A);
    hofs += 2;
    *hofs = 0x1FF & *(u16 *)(obj + 0x5C);
    *(vu16 *)gUnk_0200001C = 0x1FF & *(u16 *)(obj + 0x5E);
    vofs = gUnk_02000016;
    *vofs = obj[0x60];
    vofs += 2;
    *vofs = obj[0x62];
    vofs += 2;
    *vofs = obj[0x64];
}

extern u8 gUnk_02000080[];
static inline struct SysWords *sys_words(void)
{
    return (struct SysWords *)gSys;
}

/* Copies the current area's palette block into the shadow palette: the B palette set while the
   busy bits (gSys+0x888, bits 1-2) say so, otherwise A. The block is found through the ROM block
   table by the area's byte 5. Then SysWords.unk2 (gSys+2) is set to 0x7FFF. */
void copy_rom_block_fixed_dst(void)
{
    register const u8 *palettes asm("r2");
    if ((gSys[0x888] & 6) != 2)
        goto use_default;
    palettes = gMapPalettesB;
    goto copy;
use_default:
    palettes = gMapPalettesA;
copy:
    cpu_fast_set(palettes + ((const u32 *)palettes)[gRomBlockTable[gUnk_03000DD0[5]]], gUnk_02000080, 0x78);
    ((struct SysWords *)gSys)->unk2 = 0x7FFF;
}

/* Reloads a map object after a map change: writes its scroll shadows, loads the layout and the
 * tilemap layers (mode 0), recalculates its scaled position, then redraws the map columns. */
void obj_reload_map(u8 *obj)
{
    write_scroll_shadows(obj);
    load_map_layout(obj);
    load_map_tilemap_layers(obj, 0);
    calc_obj_scaled_pos(obj);
    redraw_map_columns(obj);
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
            *(*(u8 **)(obj + 0x9C) + (row * *(u16 *)(obj + 0x26) + col)) = src[row * *(u16 *)(obj + 0x26) + col];
        }
    }
}

extern const u32 *const gRomPtrTableA0[];
/* Copies the map's 256-entry pointer list from ROM into the object's list at +0xA0 (read by
   obj_list_entry). The ROM block is gRomPtrTableA0 entry gUnk_03000DD0[6], the current area's. */
void obj_load_rom_block_a0(u8 *obj)
{
    u8 index = gUnk_03000DD0[6];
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
void sub_0805A9C4(u8 *obj, u16 track, u16 *outA, u16 *outB)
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
void sub_0805AA20(u8 *obj, u32 kind)
{
    *(const u8 **)(obj + 0x18) = gClassDc68;
    free_block_if_bit0(obj + 0x20, 2);
    task_remove(obj, kind);
}

/* Sets up a task object of class gClassDc68: inserts it into task list `kind` with `data`, sets its
 * class, and clears the flag byte (+0xA) of the block embedded at obj+0x20. Returns obj. */
u8 *init_vt_08cddc68(u8 *obj, u8 kind, u32 data)
{
    task_insert(obj, kind, data);
    *(const u8 **)(obj + 0x18) = gClassDc68;
    clear_byte_0a(obj + 0x20);
    return obj;
}

/* The map loader object as map_obj_update sees it (struct MapLoaderObj in code_0805AF28.c). */
struct MapLoaderObj
{
    u8 filler0[0x18];
    void *desc;
    s16 phase;
    u16 selector;
    s16 impulseX;
    s16 impulseY;
    s16 baseX;
    s16 baseY;
    s16 scaleX;
    s16 scaleY;
    u8 filler2C[0x2D - 0x2C];
    u8 wavePhase;
    u8 waveStep;
    u8 filler2F[0x30 - 0x2F];
    u16 posX;
    u16 accX;
    u16 posY;
    u16 accY;
    void *tilemap;
    void *chunks;
    void *gfx;
    void *metatiles;
    u8 filler48[0x768 - 0x48];
    void *spriteCtx;
};

extern const u32 gMapObjDescriptor[];
extern const u8 gHeapTagMapObjBuf38[];
extern const u8 gHeapTagMapObjBuf3c[];
extern const u8 gHeapTagMapObjBuf44[];
extern const u8 gHeapTagMapObjBuf40[];
extern const u16 gBgShadowBits[];
extern u16 gUnk_02000008[];

/* Sets up a map object from its selector's gSelTable entry: its tilemap, chunk, metatile and graphics
 * buffers (allocated and cleared), its base position, and its scale and wave step (waveFlags bits
 * 4-5: 0 gives 4, 1 gives 1, 2 gives 2, 3 gives 8; bits 0-1 make Y or X 4 instead). Its two BG
 * control registers get the shadow bits for the screens in bgBits. */
struct MapLoaderObj *obj_setup_map_object(struct MapLoaderObj *obj, u8 kind, u32 data, u16 selector, u16 x, u16 y, void *spriteCtx)
{
    u32 zero;
    u8 bgIndex0;
    u8 bgIndex1;

    task_insert(obj, kind, data);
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
    {
        register vu16 *bgCnt asm("r4") = gUnk_02000008;

        *bgCnt++ = gBgShadowBits[bgIndex0] | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(26));
        *bgCnt = gBgShadowBits[bgIndex1] | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(28));
    }
    return obj;
}

extern const u8 gUnk_089FDA28[];
/* per gSelTable animIndex: the two parts of its graphics in gUnk_089FDA28 */
struct AnimGfxParts
{
    u8 part0;
    u8 part1;
    u8 filler2[2];
};
extern const struct AnimGfxParts gTblAnim[];
extern s16 gWaveX[];
extern s16 gWaveY[];
void map_loader_map_obj_setup_sprites(struct MapLoaderObj *obj);
void map_anim_init(struct MapLoaderObj *obj);
void map_anim_update(struct MapLoaderObj *obj);
void map_obj_write_scroll(struct MapLoaderObj *obj);
/* Map loader object, one step per frame. The first phases DMA the object's graphics into VRAM
 * through the request block gUnk_03000DC0 (part0 of the animation's graphics, then part1), wait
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

    animGfx = gUnk_089FDA28;
    offsets = (const u32 *)animGfx;
    animIndex = gSelTable[obj->selector].animIndex;
    switch (obj->phase)
    {
    case -4:
        gUnk_03000DC0[0] = 0;
        part = gTblAnim[animIndex].part0;
        part = offsets[part];
        gUnk_03000DC0[1] = (u32)(animGfx + part);
        gUnk_03000DC0[2] = (u32)obj->gfx;
        gUnk_03000DC0[3] = 0;
        table_register(gUnk_03000DC0);
        obj->phase++;
        break;
    case -3:
        status = gUnk_03000DC0[0];
        if (status != 0)
            break;
        cpu_fast_set(obj->gfx, (void *)0x06000000, 0x800);
        obj->phase++;
        gUnk_03000DC0[0] = status;
        part = gTblAnim[animIndex].part1;
        part = offsets[part];
        gUnk_03000DC0[1] = (u32)(animGfx + part);
        gUnk_03000DC0[2] = (u32)obj->gfx;
        gUnk_03000DC0[3] = status;
        table_register(gUnk_03000DC0);
        break;
    case -2:
        if (gUnk_03000DC0[0] != 0)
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
            obj->posX += gWaveX[gSelTable[obj->selector].waveFlags & 7] * (obj->wavePhase >> 2) + obj->impulseX;
            obj->posY += gWaveY[gSelTable[obj->selector].waveFlags & 7] * (obj->wavePhase >> 2) + obj->impulseY;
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

    bg0Scroll = gUnk_02000010;
    *bg0Scroll = 0x1FF & *(u16 *)(obj + 0x30);
    *(vu16 *)gUnk_02000014 = 0x1FF & *(u16 *)(obj + 0x32);
    bg0Scroll += 1;
    *bg0Scroll = 0xFF & *(u16 *)(obj + 0x34);
    *(vu16 *)gUnk_02000016 = 0xFF & *(u16 *)(obj + 0x36);
    map_load_chunks(obj);
    map_load_metatiles(obj);
    map_blit_chunks(obj);
    dma_copy_or_queue(*(void **)(obj + 0x38), (void *)0x0600D000, 0x2000, 0x20, 0);
    if ((gSys[0x888] & 6) != 2)
        goto use_b;
    palettes = gObjectPalettesA;
    goto copy;
use_b:
    palettes = gObjectPalettesB;
copy:
    /* each palette set starts with a table of offsets from its start */
    cpu_fast_set(palettes + ((const u32 *)palettes)[gPalIndexTable[gSelTable[*(u16 *)(obj + 0x1E)].chunkIndex0]], gUnk_02000080, 0x40);
    sys_words()->unk2 = 0x7FFF;
}
