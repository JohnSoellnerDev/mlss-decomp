#include "global.h"
#include "ram_routines.h"

struct MapAnimSlot
{
    u8 state;
    u8 filler01;
    u16 value;
    u8 sub;
    u8 timer;
    s8 limit;
    s8 index;
    u8 flags;
    u8 filler09;
    u16 tiles[16];
    u16 offsets[16];
    u8 filler4A[0x4C - 0x4A];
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
    u8 filler48[0x4E - 0x48];
    u16 trackA[3];
    u16 trackB[3];
    s16 dstA[3]; /* per-layer scroll targets (as in code_0805C82C.c) */
    s16 dstB[3];
    u8 filler66[0x98 - 0x66];
    void *layerTiles;
    u8 filler9C[0xAC - 0x9C];
    struct MapAnimSlot anim[16];
    u8 blendFlags;      /* BLEND_ANIM_ACTIVE | a BLEND_ANIM_* mode */
    u8 blendBounces;    /* ping-pong: turns so far; odd while walking backwards */
    u8 blendFrame;      /* current keyframe */
    u8 filler56F;
    u16 blendBldCnt;    /* written to the BLDCNT shadow every frame */
    u16 blendTimer;     /* frames left on the current keyframe */
    struct BlendKeyframe *blendKeys;
    u8 filler578;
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

/* The map object's per-layer tilemap widths, in metatiles (struct MapLayers.stride in code_0805970C.c). */
struct MapLayerStrides
{
    u8 filler0[0x2A];
    u16 stride[3];
};

extern u16 gUnk_02000010;
extern u16 gUnk_02000014;
extern u16 gUnk_02000016;
extern u16 gUnk_02000050;
extern u16 gUnk_02000052;
extern const u32 gObjectTilesets[];
extern const u32 gMapObjDescriptor[];
extern const u32 gMetatileSets[];
extern const u32 gSpriteTable[];
extern u8 gUnk_03000DD0[];
void *heap_alloc(u32 size, u32 mode, const u8 *tag, u32 flags);
void update_scanline_offsets();
void set_0d80_slot(void (*fn)(void), u32 slot);
extern void *gUnk_03000E08;
extern void *gUnk_03000E0C;
extern const u8 gHeapTagDisplayBufA[];
extern const u8 gHeapTagDisplayBufB[];

/* gBgSlotTable[gUnk_03000DD0[0xB] & 0x1F]: the line-scroll display setup of a map (line_scroll_init). */
struct BgSlotEntry
{
    u16 index : 2;   /* -> displayIndex585 */
    u16 flag : 1;    /* -> display597 */
    u16 val588 : 4;  /* -> display588 */
    u16 val58C : 4;  /* -> display58C */
    u16 val58A : 5;  /* -> display58A */
    u8 val586;
    u8 val587;
} __attribute__((packed, aligned(2)));

extern const struct BgSlotEntry gBgSlotTable[];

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

extern const void *gAnimListTable[];
u32 sprite_alloc(void *ctx, u32 a, u32 b, u32 c, u32 d, u32 e);
extern const u16 gMetatileIndexTable[][2];
extern const u32 gLayer3Table[][2];
extern const u16 gChunkSetTable[][2];
void map_blit_tile(struct MapLoaderObj *obj, u16 layer, s16 col, s16 row, u32 tile);
extern u8 *gUnk_03000FC0;
u8 test_flag(u8 *table, u8 *tableB, u16 id);
void map_put_rect(struct MapLoaderObj *obj, u16 layer, u16 *rect);
void draw_metatile_2x2(struct MapLoaderObj *obj, u16 layer, s16 col, s16 row, u32 tile);
void put_layer3_rect(struct MapLoaderObj *obj, void *rect);
void set_flag(u8 *flags, u32 a, u32 b, u32 c);

/* A change to the map (gLayer3Table[gUnk_03000DD0[0xA]] lists the map's): tile rectangles put on BG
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

#define LAYER3_NO_FLAG   0x7FFF
#define LAYER3_FLAG_BASE 0x720  /* event flags of the map changes (test_flag / set_flag) */

struct Layer3Flags
{
    u16 event : 15;
    u16 top : 1;
};

struct SelRecord
{
    u8 animIndex;
    u8 metatileIndex;
    u8 chunkIndex0;
    u8 chunkSet;
    u8 filler4;
    u8 spriteIndex;
    u8 filler6[6];
};
extern const struct SelRecord gSelTable[];

void dma_copy_or_queue(void *src, void *dst, u32 len, u32 unit, u32 flags);
void heap_free_a(void *p);
u32 dma_cancel_request(u32 dst);
void task_remove(void *node, u32 kind);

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
extern const struct MapTileAnimDef *const gUnk_083B1A78[];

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
#define BLEND_ANIM_ACTIVE    0x80
#define BLEND_ANIM_MODE_MASK 3
#define BLEND_ANIM_LOOP      0 /* after the last keyframe start again at the first */
#define BLEND_ANIM_PINGPONG  1 /* walk the keyframes forwards, then backwards */
/* bit of the keyframe's third byte that holds BlendKeyframe.last */
#define BLEND_KEY_LAST_BIT   4

/* gMapEntryTable[gUnk_03000DD0[9]]: the map's alpha-blend animation (map_refresh_entry). */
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
                    map_blit_tile(obj, layer, (s16)col, (s16)row, *(u16 *)(((row << 5) + (layer << 9) + col) * 2 + (u32)obj->chunks));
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
void map_obj_set_impulse(struct MapLoaderObj *obj, s16 x, s16 y)
{
    obj->impulseX = x;
    obj->impulseY = y;
}

/* Writes the object's scroll to the BG scroll shadows: BG0 x and y from posX and posY (masked to 0-511 and
 * 0-255), BG1 x and y from accX and accY. */
void map_obj_write_scroll(struct MapLoaderObj *obj)
{
    vu16 *p = &gUnk_02000010;

    *p = obj->posX & 0x1FF;
    gUnk_02000014 = obj->accX & 0x1FF;
    p++;
    *p = obj->posY & 0xFF;
    gUnk_02000016 = obj->accY & 0xFF;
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
    task_remove(obj, kind);
}

// Loads the map's tile animations into its 4 animation slots from the ROM list picked by the
// selector: every slot is cleared first, then each list entry (up to the one with bit 7 of flags)
// fills its slot with its frame durations and tile rects, and starts it at its first frame.
void map_anim_slots_load(struct MapLoaderObj *obj)
{
    u8 listIndex = gSelTable[obj->selector].filler4;
    const struct MapTileAnimDef *list = gUnk_083B1A78[listIndex];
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
            ((struct MapTileAnimView *)obj)->anims[i].timer = ((struct MapTileAnimView *)obj)->anims[i].durations[0];
        } while (!(list[i++].flags & 0x80));
    }
}

void map_blit_tile_rect(struct MapLoaderObj *obj, u16 layer, u16 *rect);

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
                if (((struct MapTileAnimView *)obj)->anims[slot].frame >= ((struct MapTileAnimView *)obj)->anims[slot].frameCount)
                    ((struct MapTileAnimView *)obj)->anims[slot].frame = 0;
                frame = ((struct MapTileAnimView *)obj)->anims[slot].frame;
                ((struct MapTileAnimView *)obj)->anims[slot].timer = ((struct MapTileAnimView *)obj)->anims[slot].durations[frame];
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

void map_upload_tiles(u32 unused, u16 slot, u8 count, u16 index);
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
                    ((struct MapAnimSlotsView *)obj)->anim[i].state = (((struct MapAnimSlotsView *)obj)->anim[i].state & 0xF) + 0x20;
                break;
            case 0x20:
                state = ((struct MapAnimSlotsView *)obj)->anim[i].state & 0xF;
                zero = 0;
                state += 0x10;
                ((struct MapAnimSlotsView *)obj)->anim[i].state = state;
                switch (state & 0xF)
                {
                case 0:
                    if (++((struct MapAnimSlotsView *)obj)->anim[i].index >= ((struct MapAnimSlotsView *)obj)->anim[i].limit)
                        ((struct MapAnimSlotsView *)obj)->anim[i].index = zero;
                    ((struct MapAnimSlotsView *)obj)->anim[i].timer = ((struct MapAnimSlotsView *)obj)->anim[i].offsets[((struct MapAnimSlotsView *)obj)->anim[i].index];
                    map_upload_tiles((u32)obj, ((struct MapAnimSlotsView *)obj)->anim[i].value, ((struct MapAnimSlotsView *)obj)->anim[i].sub, ((struct MapAnimSlotsView *)obj)->anim[i].tiles[((struct MapAnimSlotsView *)obj)->anim[i].index]);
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
                        if (++((struct MapAnimSlotsView *)obj)->anim[i].index >= ((struct MapAnimSlotsView *)obj)->anim[i].limit)
                        {
                            ((struct MapAnimSlotsView *)obj)->anim[i].flags++;
                            ((struct MapAnimSlotsView *)obj)->anim[i].index = ((struct MapAnimSlotsView *)obj)->anim[i].limit - 2;
                        }
                    }
                    ((struct MapAnimSlotsView *)obj)->anim[i].timer = ((struct MapAnimSlotsView *)obj)->anim[i].offsets[((struct MapAnimSlotsView *)obj)->anim[i].index];
                    map_upload_tiles((u32)obj, ((struct MapAnimSlotsView *)obj)->anim[i].value, ((struct MapAnimSlotsView *)obj)->anim[i].sub, ((struct MapAnimSlotsView *)obj)->anim[i].tiles[((struct MapAnimSlotsView *)obj)->anim[i].index]);
                    break;
                case 2:
                    if (++((struct MapAnimSlotsView *)obj)->anim[i].index >= ((struct MapAnimSlotsView *)obj)->anim[i].limit)
                    {
                        ((struct MapAnimSlotsView *)obj)->anim[i].state = zero;
                    }
                    else
                    {
                        ((struct MapAnimSlotsView *)obj)->anim[i].timer = ((struct MapAnimSlotsView *)obj)->anim[i].offsets[((struct MapAnimSlotsView *)obj)->anim[i].index];
                        map_upload_tiles((u32)obj, ((struct MapAnimSlotsView *)obj)->anim[i].value, ((struct MapAnimSlotsView *)obj)->anim[i].sub, ((struct MapAnimSlotsView *)obj)->anim[i].tiles[((struct MapAnimSlotsView *)obj)->anim[i].index]);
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

                ((struct MapAnimSlotsView *)obj)->anim[slot].state = (((u32)anims[slot].type << 30) >> 30) + 0x20;
                ((struct MapAnimSlotsView *)obj)->anim[slot].value = (*(const u32 *)&anims[slot] >> 10) & 0x3FF;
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
struct SpriteEntry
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
    struct SpriteEntry *list;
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
        list = (struct SpriteEntry *)gSpriteTable[listIndex];
        if (list != NULL)
        {
            i = 0;
            do
            {
                cur = i;
                if ((list[cur].flags & SPRITE_ENTRY_SKIP) == 0)
                {
                    obj->spriteSlots[cur] = sprite_alloc(obj->spriteCtx, 0xFF, (u16)(list[cur].arg | 0x5000), 0xFF, 0xFFFF, 0xFFFF);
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
    dma_copy_or_queue((u8 *)gObjectTilesets + gObjectTilesets[tileset], (void *)(0x06000000 + tileSlot * 0x20), tileCount * 0x20, 0x20, 0);
}

void map_anim2_upload(void *unused, u16 slot, u8 count, u16 index);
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
                map_anim2_upload(obj, obj->anim[i].value, obj->anim[i].sub, obj->anim[i].tiles[obj->anim[i].index]);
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
                map_anim2_upload(obj, obj->anim[i].value, obj->anim[i].sub, obj->anim[i].tiles[obj->anim[i].index]);
                break;
            case 2:
                if (++obj->anim[i].index >= obj->anim[i].limit)
                {
                    obj->anim[i].state = zero;
                }
                else
                {
                    obj->anim[i].timer = obj->anim[i].offsets[obj->anim[i].index];
                    map_anim2_upload(obj, obj->anim[i].value, obj->anim[i].sub, obj->anim[i].tiles[obj->anim[i].index]);
                }
                break;
            }
            break;
        }
    }
}

/* Clears the map's 16 tile animation slots, then loads the slots of the map's animation list
   (gAnimListTable, chosen by gUnk_03000DD0[7]): each entry sets its slot's state, value, sub-index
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
    listIndex = gUnk_03000DD0[7];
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

/* Starts map tile animation animId, an entry of the map's list gAnimListTable[gUnk_03000DD0[7]], in
   the first free one of the 16 animation slots (none free: nothing happens). Copies its frames
   (pairs of tile and offset; bit 15 of the offset marks the last) and rewinds the slot. The
   original tests the "can start" bit (flag bit 6) of list[slot], not of list[animId]; the same
   function is in code_0805C82C (map_anim2_start_0805E018). */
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
        u8 variant = gUnk_03000DD0[7];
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

void map_layer3_entry(struct MapLoaderObj *obj, u32 index);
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

    variant = gUnk_03000DD0[0xA];
    if (variant != 0)
    {
        list = (struct Layer3Entry *)gLayer3Table[variant][0];
        i = 0;
        noFlag = LAYER3_NO_FLAG;
        do
        {
            u16 flags = list[i].flags;

            if ((noFlag & flags) != noFlag)
            {
                u32 event = (u32)flags << 17;

                if (test_flag(gUnk_03000FC0 + 0x38C, 0, ((event >> 1) + (LAYER3_FLAG_BASE << 16)) >> 16) == 1)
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
    variant = gUnk_03000DD0[0xA];
    if (variant != 0)
    {
        list = (struct Layer3Entry *)gLayer3Table[variant][0];
        entry = (struct Layer3Entry *)((u32)entryIndex * sizeof(struct Layer3Entry) + (u32)list);
        if (entry->rect0 != NULL)
            map_put_rect(obj, 0, entry->rect0);
        if (entry->rect1 != NULL)
            map_put_rect(obj, 1, entry->rect1);
        if (entry->rect2 != NULL)
            map_put_rect(obj, 2, entry->rect2);
        if (entry->rect3 != NULL)
            put_layer3_rect(obj, entry->rect3);
        obj->layer3Flag579 = 1;
        flags = entry->flags;
        if ((flags & LAYER3_NO_FLAG) != LAYER3_NO_FLAG)
        {
            /* LAYER3_FLAG_BASE + (flags & 0x7FFF) */
            event = (u32)flags << 17;
            set_flag(gUnk_03000FC0 + 0x38C, 0, ((event >> 1) + (LAYER3_FLAG_BASE << 16)) >> 16, 1);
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
  s16 by = ((s16) obj->trackB[layer]) >> 4;
  s16 bx = ((s16) obj->trackA[layer]) >> 4;
  u16 k = 2;
  u8 i;
  u8 j;
  for (i = 0; i < h; i++)
  {
    u16 off = x + ((layer << 11) + ((y + i) * ((struct MapLayerStrides *) obj)->stride[layer]));
    for (j = 0; j < w; j++)
    {
      u16 tile = rect[k];
      if (tile != 0)
      {
        ((u16 *) obj->layerTiles)[off + j] = tile;
        if (((u16 *) obj->layerTiles)[off + j] != 0)
        {
          if ((y + i) >= (by - 1) && (y + i) <= (by + 11) && (x + j) >= (bx - 1) && (x + j) <= (bx + 16))
          {
            draw_metatile_2x2(obj, layer, x + j, y + i, ((u16 *) obj->layerTiles)[off + j]);
          }
        }
      }
      k++;
    }
  }
}

/* Resets the map's alpha-blend animation and loads the one its map entry gives, if any: the first keyframe
   goes into the BLDCNT (gUnk_02000050) and BLDALPHA (gUnk_02000052) shadow registers. */
void map_refresh_entry(struct MapLoaderObj *obj)
{
    u8 index;

    obj->blendFlags = 0;
    obj->blendBounces = 0;
    obj->blendBldCnt = 0;
    obj->blendTimer = 0;
    obj->blendFrame = 0;
    obj->blendKeys = NULL;
    gUnk_02000052 = 0;
    gUnk_02000050 = 0;
    index = gUnk_03000DD0[9];
    if (gMapEntryTable[index].keys != NULL)
    {
        obj->blendFlags = gMapEntryTable[index].mode + BLEND_ANIM_ACTIVE;
        obj->blendBldCnt = (gMapEntryTable[index].target2 << 8) + 0x40 + gMapEntryTable[index].target1;
        obj->blendKeys = gMapEntryTable[index].keys;
        obj->blendTimer = obj->blendKeys[0].duration;
        gUnk_02000052 = (obj->blendKeys[obj->blendFrame].evb << 8) + obj->blendKeys[obj->blendFrame].eva;
        gUnk_02000050 = obj->blendBldCnt;
    }
}

/*
 * Runs the map's alpha-blend animation once a frame: when the current keyframe's time is up, moves
 * to the next one (looping, or ping-ponging back and forth) and writes its EVA/EVB to the BLDALPHA
 * shadow (gUnk_02000052); the BLDCNT shadow (gUnk_02000050) gets blendBldCnt every frame.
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
            gUnk_02000052 = ((obj->blendKeys[obj->blendFrame].evb << 8) + obj->blendKeys[obj->blendFrame].eva);
        }
        gUnk_02000050 = obj->blendBldCnt;
    }
}

/* gAreaEntryTable[map & 0x7FFF]: 24 bytes per map (as in code_0805970C.c). */
struct AreaEntry
{
    u8 area;
    u8 unk1;
    u8 filler2[3];
    u8 unk5; /* the map's BG palette set, through gRomBlockTable */
    u8 filler6[18];
};

extern const struct AreaEntry gAreaEntryTable[];
extern const u8 gRomBlockTable[];
extern const u8 gMapPalettesA[];
extern const u8 gMapPalettesB[];
extern const u16 gUnk_083B9384[]; /* per map, 3 scanlines: where the BG3 gradient's 3 colours sit */
extern u16 *gUnk_03000E00;
extern u16 *gUnk_03000E04;
extern const u8 gMapBg3ScrollClass[];
extern const u8 gTagGrds[];
extern const u8 gTagGrdt[];
extern u8 gSys[];
void task_insert(void *node, u8 kind, ...);

#include "ram_routines.h"

/* One colour component of a gradient: from + (to - from) * step / steps. */
static inline s32 gradient_step(s32 from, s32 to, s32 step, s32 steps)
{
    return (s16)from + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((s16)to - (s16)from) * step, (s16)steps);
}

/* Like map_loader_map_obj_setup_sprites for the state sprite slots: frees obj's 4 state sprite slots
 * (0xFF), then, when it has a state sprite context, allocates a sprite for each entry of sprite list
 * gSpriteTable[gUnk_03000DD0[8]] (the current map's) that isn't marked SPRITE_ENTRY_SKIP, up to the
 * entry marked SPRITE_ENTRY_LAST. */
void map_obj_setup_state_sprites(struct MapLoaderObj *obj)
{
    struct SpriteEntry *list;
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
        listIndex = gUnk_03000DD0[8];
        list = (struct SpriteEntry *)gSpriteTable[listIndex];
        if (list != NULL)
        {
            i = 0;
            do
            {
                cur = i;
                if ((list[cur].flags & SPRITE_ENTRY_SKIP) == 0)
                {
                    obj->stateSpriteSlots[cur] = sprite_alloc(obj->stateSpriteCtx, 0xFF, (u16)(list[cur].arg | 0x5000), 0xFF, 0xFFFF, 0xFFFF);
                }
                i = cur + 1;
            } while ((list[cur].flags & SPRITE_ENTRY_LAST) == 0);
        }
    }
}

/* Sets up a BG3 gradient scroll object for a map. Builds the 160-line colour table for the BG3 band
   (gUnk_03000E00, copied to gUnk_03000E04 for the HBlank effect): the map's three gradient colours
   (from gMapPalettesA/B, at the scanlines in gUnk_083B9384) are blended line by line, and the rest of the
   table repeats the last colour. Sets scroll[0x1C] to 1 when the map has a gradient (entry != 0xFF). */
u8 *init_bg3_scroll_obj(u8 *scroll, u8 kind, u32 arg, u16 mapId)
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

    task_insert(scroll, kind);
    *(const u8 **)(scroll + 0x18) = gMapBg3ScrollClass;
    scroll[0x1C] = 0;
    tableIdx = mapId * 3;
    lineSrc = &gUnk_03000E00;
    *lineSrc = heap_alloc(0x280, 1, gTagGrds, 0);
    lineDst = &gUnk_03000E04;
    *lineDst = heap_alloc(0x280, 0, gTagGrdt, 0);
    if (gUnk_083B9384[tableIdx] != 0xFF)
    {
        if ((gSys[0x888] & 6) == 2)
            paletteSet = gMapPalettesB;
        else
            paletteSet = gMapPalettesA;
        palette = (const u16 *)paletteSet + (((const u32 *)paletteSet)[*(gRomBlockTable + gAreaEntryTable[mapId & 0x7FFF].unk5)] >> 1);
        r0c = palette[0] & 0x1F;
        g0c = palette[0] & 0x3E0;
        b0c = palette[0] & 0x7C00;
        r1c = palette[1] & 0x1F;
        g1c = palette[1] & 0x3E0;
        b1c = palette[1] & 0x7C00;
        r2c = palette[2] & 0x1F;
        g2c = palette[2] & 0x3E0;
        b2c = palette[2] & 0x7C00;
        gradStart = gUnk_083B9384[tableIdx];
        seg1Len = gUnk_083B9384[tableIdx + 1] - gradStart;
        seg2Len = gUnk_083B9384[tableIdx + 2] - seg1Len;
        for (i = 0; i < (s16)gradStart; i++)
            gUnk_03000E00[i] = palette[0];
        for (i = 0; i < (s16)seg1Len; i++)
        {
            r = gradient_step(r0c, r1c, i, seg1Len) & 0x1F;
            g = gradient_step(g0c, g1c, i, seg1Len) & 0x3E0;
            b = gradient_step(b0c, b1c, i, seg1Len) & 0x7C00;
            gUnk_03000E00[i + (s16)gradStart] = r | g | b;
        }
        for (i = 0; i < (s16)seg2Len; i++)
        {
            r = gradient_step(r1c, r2c, i, seg2Len) & 0x1F;
            g = gradient_step(g1c, g2c, i, seg2Len) & 0x3E0;
            b = gradient_step(b1c, b2c, i, seg2Len) & 0x7C00;
            gUnk_03000E00[i + (s16)seg1Len + (s16)gradStart] = r | g | b;
        }
        if ((s16)seg1Len + i < 0xA0)
        {
            for (line = i + seg1Len; line < 0xA0; line++)
                gUnk_03000E00[line] = r | g | b;
        }
        for (i = 0; i < 0xA0; i++)
            gUnk_03000E04[i] = gUnk_03000E00[i];
        scroll[0x1C] = 1;
    }
    return scroll;
}

void line_scroll_frame_slot(void);
void line_scroll_init(struct MapLoaderObj *obj)
{
    u8 *initFlag = &obj->displayFlag584;
    u8 flag = *initFlag;

    if (flag == 0)
    {
        u32 slot = gUnk_03000DD0[0xB];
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
        lineBufA = &gUnk_03000E08;
        *lineBufA = heap_alloc(0x500, 1, gHeapTagDisplayBufA, 0);
        lineBufB = &gUnk_03000E0C;
        *lineBufB = heap_alloc(0x500, 0, gHeapTagDisplayBufB, 0);
        for (i = 0; i <= 0x9F; i++)
        {
            ((u16 *)gUnk_03000E08)[i * 2] = ((u16 *)gUnk_03000E0C)[i * 2] = obj->dstA[obj->displayIndex585];
            ((u16 *)gUnk_03000E08)[i * 2 + 1] = ((u16 *)gUnk_03000E0C)[i * 2 + 1] = obj->dstB[obj->displayIndex585];
        }
        update_scanline_offsets(obj);
        set_0d80_slot(line_scroll_frame_slot, 0);
    }
}

extern void *gUnk_03000E08;
extern void *gUnk_03000E0C;
extern const u8 gHeapTagDisplayBufA[];
extern const u8 gHeapTagDisplayBufB[];
void *heap_alloc(u32 size, u32 mode, const u8 *tag, u32 flags);
void update_scanline_offsets();
void set_0d80_slot(void (*fn)(void), u32 slot);
void bg3_line_scroll_frame(void);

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
        lineBufA = &gUnk_03000E08;
        *lineBufA = heap_alloc(0x500, 1, gHeapTagDisplayBufA, 0);
        lineBufB = &gUnk_03000E0C;
        *lineBufB = heap_alloc(0x500, 0, gHeapTagDisplayBufB, 0);
        for (i = 0; i <= 0x9F; i++)
        {
            ((u16 *)gUnk_03000E08)[i * 2] = ((u16 *)gUnk_03000E0C)[i * 2] = obj->dstA[obj->displayIndex585];
            ((u16 *)gUnk_03000E08)[i * 2 + 1] = ((u16 *)gUnk_03000E0C)[i * 2 + 1] = obj->dstB[obj->displayIndex585];
        }
        update_scanline_offsets(obj);
        set_0d80_slot(bg3_line_scroll_frame, 0);
    }
}
