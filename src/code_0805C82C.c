#include "global.h"
// A map tile animation (map_anim2_start_0805E018 starts one, map_anim_slots_update plays it).
struct MapAnimSlot
{
    u8 state;      // 0: free; 0x10: waiting for frameTimer, 0x20: next frame due; low nibble: mode (0 loop, 1 ping-pong, 2 once)
    u8 filler01;
    u16 vramTile;  // first tile it overwrites, from 0x06004000
    u8 tileCount;  // tiles per frame
    u8 frameTimer; // frames left on the current frame
    s8 frameCount;
    s8 curFrame;
    u8 animFlags;  // bit 0: ping-pong running backwards
    u8 filler09;
    u16 frameTiles[16]; // gObjectTilesets index of each frame
    u16 frameTimes[16]; // duration of each frame
    u16 filler4A;
};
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
    u8 filler48[0x5A - 0x48];
    s16 dstA[3]; /* per-layer scroll targets (struct TrackObj's dstA/dstB) */
    s16 dstB[3];
    u8 filler66[0xAC - 0x66];
    struct MapAnimSlot anim[16];
    u8 filler56C[0x579 - 0x56C];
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
};
struct MapAnimEntry
{
    u8 flag;
    u8 type;
    u16 unk2;
    void *chunks;
};
struct MapAnimChunk
{
    u16 x;
    u16 y;
};
struct SysHeadPal
{
    u8 filler0[2];
    u16 palDirty;
};
struct MetatileMapObj
{
    u8 filler0[0x1E];
    u16 selector;
    u8 filler20[0x26 - 0x20];
    u16 lastMapCols;  /* mapCols of the last layer load_layer_columns loaded */
    u16 lastMapRows;
    u16 stride[3];    /* metatiles per map row of each layer (mapCols rounded up to 4) */
    u16 rows[3];      /* mapRows, cut to 8 bits */
    u16 pixelW[3];    /* mapCols * 16 */
    u16 pixelH[3];    /* mapRows * 16 */
    u16 mapCols[3];   /* map width in metatiles */
    u16 mapRows[3];   /* map height in metatiles */
    u8 filler4E[0x94 - 0x4E];
    u16 *bgBuf;
    u16 *tilemap;
    u8 filler9C[0xA8 - 0x9C];
    u16 (*metatiles)[4];
};


void heap_free_b(void *p);
void menu_entry_refresh(void *ctx, u32 id, u32 value);
void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);
void heap_free_a(void *p);
void set_0d80_slot(void (*fn)(void), u32 slot);
void task_remove(void *node, u32 kind);
void cpu_fast_set(const void *src, void *dst, u32 control);
typedef u32 MetatileId;
void blit_metatile(u8 *obj, u16 layer, s16 col, u16 row, MetatileId tileArg);
extern u16 *gUnk_03000E04;
extern void *gUnk_03000E00;
extern void *gUnk_03000E08;
extern void *gUnk_03000E0C;
extern u16 gUnk_02000008;
extern const u32 gObjectTilesets[];
struct BgViewEntry
{
    u32 unk0;
    const u8 *unk4;
    const u8 *unk8;
    u8 unkC;
    u8 filler1[3];
};
extern const struct BgViewEntry gBgViewTable[];
extern const u8 gMapBg3ScrollClass[];
extern const u8 gBgSlotTable[];
extern const u8 gColumnTable[];
extern u8 gSys[];
extern u8 gUnk_02000080[];
extern const u8 gMapPalettesA[];
extern const u8 gMapPalettesB[];
extern const u8 gRomBlockTable[];
extern const u32 gSpriteTable[];
u32 sprite_alloc(void *ctx, u32 a, u32 b, u32 c, u32 d, u32 e);
extern u8 gUnk_03000DD0[];
extern const u32 gLayer3Table[];
void map_layer3_entry(u8 *obj, u32 index);
void update_scanline_offsets();
void bg3_line_scroll_frame(void);
extern const void *gAnimListTable[];
extern const u8 gHeapTagBgViewSmall[];
extern const u8 gHeapTagBgViewLarge[];
extern u16 gUnk_02000010[];
void *heap_alloc(u32 size, u32 mode, const u8 *tag, u32 flags);
extern const u8 gHeapTagDisplayBufA[];
extern const u8 gHeapTagDisplayBufB[];

/* Starts the object's line-scroll display the first time it runs: sets the scroll index and limits,
   then fills both line-scroll buffers (gUnk_03000E08 / gUnk_03000E0C) from the per-layer scroll targets. */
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
        lineBufA = &gUnk_03000E08;
        *lineBufA = heap_alloc(0x500, 1, gHeapTagDisplayBufA, 0);
        lineBufB = &gUnk_03000E0C;
        *lineBufB = heap_alloc(0x500, 0, gHeapTagDisplayBufB, 0);
        for (i = 0; i <= 0x9F; i++)
        {
            ((u16 *)gUnk_03000E08)[i * 2] = ((u16 *)gUnk_03000E0C)[i * 2] = map->dstA[map->displayIndex585];
            ((u16 *)gUnk_03000E08)[i * 2 + 1] = ((u16 *)gUnk_03000E0C)[i * 2 + 1] = map->dstB[map->displayIndex585];
        }
        update_scanline_offsets((u8 *)map);
        set_0d80_slot(bg3_line_scroll_frame, 0);
    }
}
extern s16 gSineTable[];

static inline s32 scan_wave(u32 t, u16 freq, u16 amp)
{
    s32 s = gSineTable[(t * freq) & 0xFF];

    if (s < 0)
        s += 0x3F;
    s >>= 6;
    s = s * amp;
    if (s < 0)
        s += 0xFF;
    return s >> 8;
}

/* One scanline's wave offset: amp * sin((t * freq) & 0xFF), sine in 1/64 steps, result 1/256. */
#define SCAN_WAVE(t, freq, amp) (((gSineTable[((t) * (freq)) & 0xFF] / 64) * (amp)) / 256)

static inline u32 scan_idx2(u8 *obj)
{
    return obj[0x585] << 1;
}

static inline s32 scan_base_y(u8 *obj)
{
    return *(s16 *)(obj + 0x60 + scan_idx2(obj));
}

static inline u16 scan_base_x(u8 *obj)
{
    return *(u16 *)(obj + 0x5A + scan_idx2(obj));
}

/* Fills the line-scroll buffer (gUnk_03000E08, one u32 per line: BG0 x in the low half, BG1 x in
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
    scanlines = gUnk_03000E08;
    for (k = 0; k <= 0x9F; k++)
        scanlines[k] = base;

    phaseA = loader->display58E >> 2;
    phaseB = loader->display594 >> 2;
    if (loader->display597 == 0)
    {
        for (i = loader->display586; i <= loader->display587; i++)
        {
            ((u16 *)gUnk_03000E08)[i * 2] = loader->dstA[loader->displayIndex585]
                + SCAN_WAVE(i + phaseA + loader->dstB[loader->displayIndex585], loader->display58A, loader->display58C);
        }
    }
    else if (loader->display597 == 1)
    {
        u16 j;

        for (j = loader->display586; j <= loader->display587; j++)
        {
            ((u16 *)gUnk_03000E08)[j * 2 + 1] = loader->dstB[loader->displayIndex585]
                + SCAN_WAVE(j + phaseA + loader->dstB[loader->displayIndex585], loader->display58A, loader->display58C);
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
            ((u16 *)gUnk_03000E08)[i * 2] = loader->dstA[loader->displayIndex585]
                + SCAN_WAVE(i + phaseA + loader->dstB[loader->displayIndex585], loader->display58A, loader->display58C);
            ((u16 *)gUnk_03000E08)[i * 2 + 1] = loader->dstB[loader->displayIndex585]
                + SCAN_WAVE(i + phaseB + loader->dstB[loader->displayIndex585], loader->display590, loader->display592);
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
            ((u16 *)gUnk_03000E08)[i * 2] = loader->dstA[loader->displayIndex585]
                + SCAN_WAVE(i + phaseA + loader->dstB[loader->displayIndex585], loader->display58A, loader->display58C);
            ((u16 *)gUnk_03000E08)[i * 2 + 1] = loader->dstB[loader->displayIndex585]
                + SCAN_WAVE(i + phaseB + loader->dstB[loader->displayIndex585], loader->display590, loader->display592);
        }
    }

    loader->display58E += loader->display588;
    loader->display594 += loader->display596;
}

/* Per-frame BG3 line scroll: sets BG3's first-line offsets, copies the line-scroll buffer
   gUnk_03000E08 into the buffer in gUnk_03000E0C, and starts HBlank DMA0 to feed BG3HOFS from it
   line by line. */
void bg3_line_scroll_frame(void)
{
    vu16 *bgOffsetRegs = (vu16 *)0x04000014;
    u32 bg3Hofs = (u32)&bgOffsetRegs[4];
    void **lineBufSlot = &gUnk_03000E0C;
    u16 *lineBuf = *lineBufSlot;

    bgOffsetRegs[4] = lineBuf[0];
    bgOffsetRegs[5] = lineBuf[1];
    cpu_fast_set(gUnk_03000E08, lineBuf, 0xA0);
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
    u32 index = gUnk_03000DD0[0xB] & 0x1F;
    u32 bgOffset = ((u32)gBgSlotTable[index << 2] << 30) >> 28;
    vu16 *bgHofs = (vu16 *)(0x04000014 + bgOffset);
    void **slot = &gUnk_03000E0C;
    u16 *lineTab = *slot;

    *bgHofs = lineTab[0];
    *(vu16 *)(bgOffset + 0x04000016) = lineTab[1];
    cpu_fast_set(gUnk_03000E08, lineTab, 0xA0);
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
   line-scroll buffers (gUnk_03000E08 / gUnk_03000E0C) and clears the object's line-scroll flag. */
void obj_stop_line_scroll(u8 *obj)
{
    *(vu16 *)0x040000BA = 0;
    set_0d80_slot(0, 0);
    if (gUnk_03000E0C != NULL)
        heap_free_a(gUnk_03000E0C);
    if (gUnk_03000E08 != NULL)
        heap_free_a(gUnk_03000E08);
    obj[0x584] = 0;
}

/* Sets BG palette entry 0 from the line-colour buffer, then starts an HBlank-timed, repeating DMA (channel 3)
   that copies the buffer to the BG palette on every scanline, so the palette can change per line. */
void copy_palette_head_dma(void)
{
    vu16 *bgPalette = (vu16 *)0x05000000;
    u16 *lineColours = gUnk_03000E04;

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
   (the colour table gUnk_03000E00 and its HBlank copy gUnk_03000E04), then removes the object's task. */
void map_view_map_obj_destroy(u8 *scroll, u32 taskKind)
{
    *(void **)(scroll + 0x18) = (void *)gMapBg3ScrollClass;
    *(vu16 *)0x040000BA = 0;
    set_0d80_slot(0, 0);
    scroll[0x1C] = 0;
    if (gUnk_03000E04 != NULL)
        heap_free_a(gUnk_03000E04);
    if (gUnk_03000E00 != NULL)
        heap_free_a(gUnk_03000E00);
    task_remove(scroll, taskKind);
}

/* Refreshes one of the map object's state-sprite menu entries (slot 0-3) with the given value, using the menu table the sprites were allocated in. */
void set_state_sprite_value(struct MapLoaderObj *obj, u8 slot, u8 value)
{
    menu_entry_refresh(obj->stateSpriteCtx, obj->stateSpriteSlots[slot], value);
}

/* Allocates the state sprite for one slot of the current map's sprite list
   (gSpriteTable, picked by gUnk_03000DD0[8]) when that slot's entry has bit 6 set.
   The sprite's tile is the entry's second byte with 0x5000 added. */
void create_state_sprite(struct MapLoaderObj *obj, u8 slot)
{
    void *spriteCtx = obj->stateSpriteCtx;

    if (spriteCtx != NULL)
    {
        u8 listIndex = gUnk_03000DD0[8];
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
    u8 variant = gUnk_03000DD0[0xA];

    if (variant != 0)
    {
        const u8 *list = (const u8 *)gLayer3Table[variant * 2];
        u16 index = 0;
        u16 cur;

        do
        {
            cur = index;
            if ((((u32)*(u16 *)(list + cur * 20 + 0x12)) << 17) >> 24 == group)
                map_layer3_entry(obj, cur);
            index = (u16)(index + 1);
        } while ((list[cur * 20 + 0x13] & 0x80) == 0);
    }
}

/* Applies each change of the current map's list (gLayer3Table) whose attr field equals attr.
   attr is the 8-bit value at bits 15-22 of the entry's first word (flags and the byte after it),
   and the walk stops at the entry marked last (bit 7 of byte 0x13). */
void layer3_entries_by_attr(u8 *obj, u16 attr)
{
    u8 variant = gUnk_03000DD0[0xA];

    if (variant != 0)
    {
        const u8 *entries = (const u8 *)gLayer3Table[variant * 2];
        u16 i = 0;
        u16 entryIndex;

        do
        {
            entryIndex = i;
            if ((((u32)*(u32 *)(entries + entryIndex * 20 + 0x10)) << 9) >> 24 == attr)
                map_layer3_entry(obj, entryIndex);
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
        ((struct { u8 filler0[0xA8]; u16 *buf; } *)obj)->buf[slot + i] = src[i];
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
    u16 *scroll;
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
    gUnk_02000008 = 0x600;
    scroll = gUnk_02000010;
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
        gUnk_02000008 = 0x1508;
}

NONMATCH("asm/code_0805C82C/map_view_transition_step.s", u32 map_view_transition_step(u8 *obj))
{
  const u8 *bits;
  u8 *buf;
  u32 k;
  if (obj[0xA] == 0)
  {
    return 0;
  }
  bits = gBgViewTable[obj[0xB]].unk8;
  if (((!obj) && (!obj)) && (!obj))
  {
  }
  k = 0;
  buf = *((u8 **) (obj + 4));
  do
  {
    u32 step = *((u16 *) (obj + 8));
    u32 next = k + 1;
    if (k <= step)
    {
      u32 n = (u16) (step - k);
      u32 row;
      s32 three;
      u8 j;
      if (n > 0xF)
      {
        n = 0xF;
      }
      j = 0;
      three = 3;
      row = k << 5;
      do
      {
        s32 v = (bits[(((j >> 1) >> 1) << 4) + n] >> ((three & (~j)) << 1)) & three;
        switch (v)
        {
          case 0:
            *((*((u8 **) (obj + 4))) + (row + j)) = v;
            break;

          case 1:
            *((*((u8 **) (obj + 4))) + (row + j)) = 0x90;
            if (1)
          {
            break;
          }

          case 2:
            *((*((u8 **) (obj + 4))) + (row + j)) = 9;
            break;

          case 3:
            *((*((u8 **) (obj + 4))) + (row + j)) = 0x99;
            break;

        }

        j = (u8) (j + 1);
        buf = *((u8 **) (obj + 4));
      }
      while ((j - 1) < 0x1F);
    }
    k = (u16) next;
  }
  while (k <= 0xF);
  dma_copy_or_queue(buf, (void *) 0x06003E00, 0x200, 0x20, 0);
  {
    u32 step = (*((u16 *) (obj + 8))) + 1;
    *((u16 *) (obj + 8)) = step;
    if (((u16) step) > 0x20)
    {
      obj[0xA] = 0;
      if ((*((void **) (obj + 4))) != NULL)
      {
        heap_free_a(*((void **) (obj + 4)));
      }
      if ((*((void **) obj)) != NULL)
      {
        heap_free_a(*((void **) obj));
      }
      if (gBgViewTable[obj[0xB]].unkC != 0)
      {
        gUnk_02000008 = 0x1508;
      }
      return 0;
    }
  }
  return 1;
}
END_NONMATCH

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
        gUnk_02000008 = 0x1508;
}

/* Destructor helper: frees the heap block when bit 0 of the destroy flags is set. */
void free_block_if_bit0(void *block, u32 destroyFlags)
{
    if (destroyFlags & 1)
        heap_free_b(block);
}

/* Clears the flag byte at offset 0xA of a block (the one embedded at obj+0x20 in init_vt_08cddc68). */
void clear_byte_0a(u8 *block)
{
    block[0xA] = 0;
}

void task_insert(void *node, u8 kind, ...);
void map_view_load_map_state(struct MapLoaderObj *obj, u16 sel);
void anim_slots_clear(struct MapLoaderObj *obj);
extern const u8 gMapObjLoaderClass[];
extern const u8 gHeapTagMapBuf94[];
extern const u8 gHeapTagMapBuf98[];
extern const u8 gHeapTagMapBufA8[];
extern const u8 gHeapTagMapBufA4[];
extern u8 gUnk_0200000A[];
/* Sets up a map loader object: task node, four cleared buffers (heap blocks at +0x94, +0x98, +0xA4, +0xA8),
   the start phase and position, the map state for selector, and the BG0-BG2 control registers. The layer
   order comes from bits 5-6 of gUnk_03000DD0[2]; it picks the priority of BG1, BG2 and BG3. */
struct MapLoaderObj *init_map_obj(struct MapLoaderObj *obj, u8 kind, u32 data, u16 selector, u16 y, u16 x, u32 extra)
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

    task_insert(obj, kind, data);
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
    map_view_load_map_state(obj, obj->selector);
    anim_slots_clear(obj);
    layerOrder = gUnk_03000DD0[2] & 0x60;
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
    {
        register vu16 *bgCnt asm("r1") = (vu16 *)gUnk_0200000A;

        *bgCnt++ = bg1Priority | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(0) | BGCNT_CHARBASE(1));
        *bgCnt++ = bg2Priority | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(2) | BGCNT_CHARBASE(1));
        *bgCnt = bg3Priority | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(4) | BGCNT_CHARBASE(1));
    }
    return obj;
}


void upload_map_palettes(u8 *obj);
void anim_slots_load(struct MapLoaderObj *obj);
void map_anim_slots_update(u8 *obj);
extern const u8 gTbase[];
extern const u8 gLoadList[];
extern u32 gUnk_03000DC0[];
void table_register(void *entry);
void load_map_view(struct MapLoaderObj *obj);
NONMATCH("asm/code_0805C82C/map_obj_loader_step.s", void map_obj_loader_step(struct MapLoaderObj *obj))
{
    const u8 *gfx;
    const u32 *offsets;
    u8 tileset;
    u32 entry;
    u32 zero;
    u32 i;

    gfx = gTbase;
    offsets = (const u32 *)gfx;
    tileset = gUnk_03000DD0[3];
    switch ((s16)(obj->phase + 5))
    {
    case 0:
        ((u8 *)obj)[0xA39] = 1;
        upload_map_palettes((u8 *)obj);
        zero = 0;
        gUnk_03000DC0[0] = zero;
        entry = gLoadList[i = tileset * 4];
        if (entry != 0xFF)
        {
            gUnk_03000DC0[1] = (u32)(gfx + offsets[entry]);
            gUnk_03000DC0[2] = *(u32 *)((u8 *)obj + 0xA4);
            gUnk_03000DC0[3] = zero;
            table_register(gUnk_03000DC0);
        }
        obj->phase++;
        break;
    case 1:
    {
        u32 state = gUnk_03000DC0[0];

        if (state != 0)
            break;
        {
            const u8 *list = gLoadList;

            if (list[tileset * 4] != 0xFF)
                cpu_fast_set(*(void **)((u8 *)obj + 0xA4), (void *)0x06004000, 0x800);
        }
        gUnk_03000DC0[0] = state;
        i = tileset * 4 + 1;
        entry = gLoadList[i];
        if (entry != 0xFF)
        {
            gUnk_03000DC0[1] = (u32)(gfx + offsets[entry]);
            gUnk_03000DC0[2] = *(u32 *)((u8 *)obj + 0xA4);
            gUnk_03000DC0[3] = state;
            table_register(gUnk_03000DC0);
        }
        obj->phase++;
        break;
    }
    case 2:
    {
        u32 state = gUnk_03000DC0[0];

        if (state != 0)
            break;
        {
            const u8 *list = gLoadList;

            if (list[tileset * 4 + 1] != 0xFF)
                cpu_fast_set(*(void **)((u8 *)obj + 0xA4), (void *)0x06006000, 0x800);
        }
        gUnk_03000DC0[0] = state;
        i = tileset * 4 + 2;
        entry = gLoadList[i];
        if (entry != 0xFF)
        {
            gUnk_03000DC0[1] = (u32)(gfx + offsets[entry]);
            gUnk_03000DC0[2] = *(u32 *)((u8 *)obj + 0xA4);
            gUnk_03000DC0[3] = state;
            table_register(gUnk_03000DC0);
            obj->phase++;
        }
        else
        {
            obj->phase = -1;
        }
        break;
    }
    case 3:
        if (gUnk_03000DC0[0] != 0)
            break;
        {
            const u8 *list = gLoadList;

            if (list[tileset * 4 + 2] != 0xFF)
                cpu_fast_set(*(void **)((u8 *)obj + 0xA4), (void *)0x06008000, 0x800);
        }
        obj->phase++;
        break;
    case 4:
        load_map_view(obj);
        anim_slots_load(obj);
        obj->phase++;
        break;
    default:
        map_anim_slots_update((u8 *)obj);
        break;
    }
}
END_NONMATCH

static inline const u8 *map_palette_set(void)
{
    if ((gSys[0x888] & 6) == 2)
        return gMapPalettesB;
    return gMapPalettesA;
}

/* Loads the current map's BG palettes (from gMapPalettesB in link mode, else gMapPalettesA; the
   set starts with a table of offsets, picked by gRomBlockTable[gUnk_03000DD0[5]]) into the BG
   palette shadow gUnk_02000080. Each of palettes 0-14 is copied only if one of its colours 1-15
   isn't black, so palettes the map leaves empty keep what's there. Then all 15 are marked dirty. */
void upload_map_palettes(u8 *obj)
{
  register const u8 *set asm("r2");
  const u8 *palettes;
  u16 pal;
  u16 color;
  u8 used;

  if ((gSys[0x888] & 6) != 2) /* not in link mode */
  {
    goto single_player;
  }
  set = gMapPalettesB;
  goto have_set;
single_player:
  set = gMapPalettesA;

have_set:
  palettes = set + ((const u32 *)set)[gRomBlockTable[gUnk_03000DD0[5]]];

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
      register u8 *shadow asm("r2") = gUnk_02000080;
      cpu_fast_set(src, (u8 *)((pal * 32) + (u32)shadow), 32 / 4);
    }
  }

  ((struct SysHeadPal *)gSys)->palDirty = 0x7FFF;
}

extern const u8 gLayouts[];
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
                m->stride[layer] = stride = (mapW >> 2) << 2;
            else
                m->stride[layer] = stride = ((mapW >> 2) + 1) << 2;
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
    if ((*((u16 *) (columns + (((2 - layer) << 1) + ((*((u16 *) (obj + 0x1E))) << 3))))) != 0xFFFF)
    {
      for (y = 0; y <= 15; y++)
      {
        for (x = 0; x <= 31; x++)
        {
          u32 i = ((y * 0x30) + (layer << 11)) + x;
          ((void (*)()) blit_metatile)(obj, layer, x, y, (*((u16 **) (obj + 0x98)))[i]);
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
void blit_metatile(u8 *obj, u16 layer, s16 col, u16 row, MetatileId tileArg)
{
    register u32 y asm("r5") = row;
    u16 tile = tileArg;
    u16 (*metatiles)[4] = ((struct MetatileMapObj *)obj)->metatiles;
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
void map_anim_upload(struct MapLoaderObj *obj, u16 slot, u8 count, u16 index);
NONMATCH("asm/code_0805C82C/map_anim_slots_update.s", void map_anim_slots_update(u8 *obj))
{
    struct MapLoaderObj *o = (struct MapLoaderObj *)obj;
    u8 i;
    u8 state;

    for (i = 0; i < 0x20; i++)
    {
        switch (o->anim[i].state & 0xF0)
        {
        case 0:
            break;
        case 0x10:
            if (--o->anim[i].frameTimer == 0)
                o->anim[i].state = (o->anim[i].state & 0xF) + 0x20;
            break;
        case 0x20:
            state = (o->anim[i].state & 0xF) + 0x10;
            o->anim[i].state = state;
            switch (state & 0xF)
            {
            case 0:
                if (++o->anim[i].curFrame >= o->anim[i].frameCount)
                    o->anim[i].curFrame = 0;
                o->anim[i].frameTimer = o->anim[i].frameTimes[o->anim[i].curFrame];
                map_anim_upload(o, o->anim[i].vramTile, o->anim[i].tileCount, o->anim[i].frameTiles[o->anim[i].curFrame]);
                break;
            case 1:
                if (o->anim[i].animFlags & 1)
                {
                    if (--o->anim[i].curFrame < 0)
                    {
                        o->anim[i].animFlags++;
                        o->anim[i].curFrame = 1;
                    }
                }
                else
                {
                    if (++o->anim[i].curFrame >= o->anim[i].frameCount)
                    {
                        o->anim[i].animFlags++;
                        o->anim[i].curFrame = o->anim[i].frameCount - 2;
                    }
                }
                o->anim[i].frameTimer = o->anim[i].frameTimes[o->anim[i].curFrame];
                map_anim_upload(o, o->anim[i].vramTile, o->anim[i].tileCount, o->anim[i].frameTiles[o->anim[i].curFrame]);
                break;
            case 2:
                if (++o->anim[i].curFrame >= o->anim[i].frameCount)
                {
                    o->anim[i].state = 0;
                }
                else
                {
                    o->anim[i].frameTimer = o->anim[i].frameTimes[o->anim[i].curFrame];
                    map_anim_upload(o, o->anim[i].vramTile, o->anim[i].tileCount, o->anim[i].frameTiles[o->anim[i].curFrame]);
                }
                break;
            }
            break;
        }
    }
}
END_NONMATCH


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
        obj->anim[i].vramTile = 0;
        obj->anim[i].tileCount = 0;
        obj->anim[i].frameTimer = 0;
        obj->anim[i].frameCount = 0;
        obj->anim[i].curFrame = 0;
        obj->anim[i].animFlags = 0;
        for (j = 0; j < 0x10; j++)
        {
            obj->anim[i].frameTiles[j] = 0;
            obj->anim[i].frameTimes[j] = 0;
        }
    }
}

NONMATCH("asm/code_0805C82C/anim_slots_load.s", void anim_slots_load(struct MapLoaderObj *obj))
{
    s32 first;
    s32 slot;
    s32 i;
    s32 j;
    const struct MapAnimEntry *list;

    first = (((u8 *)obj)[0xA5A] & 1) ? 0x10 : 0;
    for (i = 0, slot = first; i <= 0xF; i++, slot++)
    {
        obj->anim[slot].state = 0;
        obj->anim[slot].vramTile = 0;
        obj->anim[slot].tileCount = 0;
        obj->anim[slot].frameTimer = 0;
        obj->anim[slot].frameCount = 0;
        obj->anim[slot].curFrame = 0;
        obj->anim[slot].animFlags = 0;
        for (j = 0; j <= 0xF; j++)
        {
            obj->anim[slot].frameTiles[j] = 0;
            obj->anim[slot].frameTimes[j] = 0;
        }
    }
    list = (const struct MapAnimEntry *)gAnimListTable[gUnk_03000DD0[7]];
    if (list != NULL)
    {
        i = 0;
        do
        {
            if (list[i].flag & 0x40)
            {
                obj->anim[first].state = 0;
            }
            else
            {
                const struct MapAnimChunk *frames;
                s32 count;

                obj->anim[first].state = (((u32)list[i].type << 30) >> 30) + 0x20;
                obj->anim[first].vramTile = (*(const u32 *)&list[i] >> 10) & 0x3FF;
                obj->anim[first].tileCount = ((u32)list[i].unk2 << 23) >> 27;
                count = 0;
                frames = (const struct MapAnimChunk *)list[i].chunks;
                do
                {
                    obj->anim[first].frameTiles[count] = frames[count].x;
                    obj->anim[first].frameTimes[count] = frames[count].y & 0x7FFF;
                } while (!(frames[count++].y & 0x8000));
                obj->anim[first].frameCount = count;
                obj->anim[first].curFrame = 0xFF;
                obj->anim[first].animFlags = 0;
            }
            first++;
        } while (!(list[i++].flag & 0x80));
    }
}
END_NONMATCH


extern const void *gAnimListTable[];
// Starts map tile animation entryId of the current map's list (gAnimListTable[gUnk_03000DD0[7]])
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
        u8 mapAnims = gUnk_03000DD0[7];
        const struct MapAnimEntry *list = (const struct MapAnimEntry *)gAnimListTable[mapAnims];

        if (list != NULL)
        {
            u8 enable = list[slot].flag;

            if (enable & 0x40)
            {
                const struct MapAnimChunk *frames;

                obj->anim[slot].state = (((u32)list[entryId].type << 30) >> 30) + 0x20;
                obj->anim[slot].vramTile = (*(const u32 *)&list[entryId] >> 10) & 0x3FF;
                obj->anim[slot].tileCount = ((u32)list[entryId].unk2 << 23) >> 27;

                frames = (const struct MapAnimChunk *)list[entryId].chunks;
                count = 0;
                do
                {
                    n = count;
                    obj->anim[slot].frameTiles[n] = frames[n].x;
                    obj->anim[slot].frameTimes[n] = frames[n].y & 0x7FFF;
                    count = (u8)(count + 1);
                } while (!(frames[n].y & 0x8000));

                obj->anim[slot].frameCount = count;
                obj->anim[slot].curFrame = 0;
                obj->anim[slot].animFlags = 0;
            }
        }
    }
}
