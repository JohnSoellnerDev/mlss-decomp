/* The map of the map menu (struct MenuMap). */

#include "global.h"
#include "field/map_data.h"
#include "gfx/archive.h"
#include "menu/menu_map.h"
#include "struct/area_entry.h"
#include "struct/field_map.h"
#include "struct/menu_map.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/unpack_job.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/task.h"

/* Constructor of the map of the map menu. */
MenuMap::MenuMap(u8 prio, const char *tag, u16 selector, u16 x, u16 y, void *menu) : Task(prio, tag)
{
    this->menu = menu;

    bgBuf = new (1, "MAPW", 0) u16[MAP_BG_SIZE / sizeof(u16)];
    tilemap = new (1, "MPDW", 0) u16[MAP_TILEMAP_SIZE / sizeof(u16)];
    metatiles = new (1, "MPCL", 0) u16[MAP_METATILES_SIZE / sizeof(u16[4])][4];
    tileBuf = new (1, "CMPW", 0) u8[MAP_TILE_PART_SIZE];
    CpuFastFill(0, bgBuf, MAP_BG_SIZE);

    CpuFastFill(0, tilemap, MAP_TILEMAP_SIZE);

    CpuFastFill(0, metatiles, MAP_METATILES_SIZE);

    CpuFastFill(0, tileBuf, MAP_TILE_PART_SIZE);

    phase = MAP_PHASE_START;
    this->selector = selector;
    startX = x;
    startY = y;
    load_area(this->selector);
    clear_tile_anims();

    /* Sets up BG1-BG3 for the this's layers, with the priorities the area asks for: 512x256 text BGs with their tilemaps in the first 0x3000 bytes of VRAM and their tiles behind those. */
    u8 layerOrder = gAreaLayerCfg.flags & AREA_LAYER_ORDER;
    u16 bg1Priority = 0;
    u16 bg2Priority = 0;
    u16 bg3Priority = 0;
    switch (layerOrder)
    {
    case AREA_ORDER_BG1_BG2_BG3:
        bg1Priority = 1;
        bg2Priority = 2;
        bg3Priority = 3;
        break;

    case AREA_ORDER_BG1_BG3_BG2:
        bg1Priority = 1;
        bg2Priority = 3;
        bg3Priority = 2;
        break;

    case AREA_ORDER_BG3_BG1_BG2:
        bg1Priority = 2;
        bg2Priority = 3;
        bg3Priority = 1;
        break;
    }
    REG_BUF_BG1CNT = bg1Priority | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(0) | BGCNT_CHARBASE(1));
    REG_BUF_BG2CNT = bg2Priority | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(2) | BGCNT_CHARBASE(1));
    REG_BUF_BG3CNT = bg3Priority | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(4) | BGCNT_CHARBASE(1));
}

/* One frame of the map: loads it step by step (phase), then runs its tile animations. */
void MenuMap::run()
{
    const u8 *tiles = (const u8 *)gMapTilesets;
    const u32 *offsets = gMapTilesets;
    u8 tileset = gAreaLayerCfg.tileset;

    u32 state;

    switch (phase)
    {
    case MAP_PHASE_START:
        /* The copy of the tile maps to VRAM is due. */
        *bgDirty = true;

        load_palettes();
        state = UNPACK_DONE;
        gTileUnpackJob.state = state;

        if (gMapTilesetParts[tileset * 4] != NO_TILE_PART)
        {
            gTileUnpackJob.src = tiles + offsets[gMapTilesetParts[tileset * 4]];
            gTileUnpackJob.dst = tileBuf;
            gTileUnpackJob.onDone = NULL;
            submit_unpack_job(&gTileUnpackJob);
        }

        phase++;
        break;

    case MAP_PHASE_TILES_1:
    {
        if (gTileUnpackJob.state != UNPACK_DONE)
            break;

        const u8 *parts = gMapTilesetParts;

        if (parts[tileset * 4] != NO_TILE_PART)
            CpuFastCopy(tileBuf, (void *)(VRAM + 0x4000 + 0 * MAP_TILE_PART_SIZE), MAP_TILE_PART_SIZE);

        gTileUnpackJob.state = UNPACK_DONE;

        if (gMapTilesetParts[tileset * 4 + 1] != NO_TILE_PART)
        {
            gTileUnpackJob.src = tiles + offsets[gMapTilesetParts[tileset * 4 + 1]];
            gTileUnpackJob.dst = tileBuf;
            gTileUnpackJob.onDone = NULL;
            submit_unpack_job(&gTileUnpackJob);
        }

        phase++;
        break;
    }

    case MAP_PHASE_TILES_2:
    {
        if (gTileUnpackJob.state != UNPACK_DONE)
            break;

        const u8 *parts = gMapTilesetParts;

        if (parts[tileset * 4 + 1] != NO_TILE_PART)
            CpuFastCopy(tileBuf, (void *)(VRAM + 0x4000 + 1 * MAP_TILE_PART_SIZE), MAP_TILE_PART_SIZE);

        gTileUnpackJob.state = UNPACK_DONE;

        if (gMapTilesetParts[tileset * 4 + 2] != NO_TILE_PART)
        {
            gTileUnpackJob.src = tiles + offsets[gMapTilesetParts[tileset * 4 + 2]];
            gTileUnpackJob.dst = tileBuf;
            gTileUnpackJob.onDone = NULL;
            submit_unpack_job(&gTileUnpackJob);

            phase++;
        }
        else
        {
            phase = MAP_PHASE_LAYERS;
        }
        break;
    }

    case MAP_PHASE_TILES_3:
    {
        if (gTileUnpackJob.state != UNPACK_DONE)
            break;

        const u8 *parts = gMapTilesetParts;

        if (parts[tileset * 4 + 2] != NO_TILE_PART)
            CpuFastCopy(tileBuf, (void *)(VRAM + 0x4000 + 2 * MAP_TILE_PART_SIZE), MAP_TILE_PART_SIZE);
        phase++;
        break;
    }

    case MAP_PHASE_LAYERS:
        draw();
        load_tile_anims();
        phase++;
        break;

    default:
        step_tile_anims();
        break;
    }
}

/* Loads the palettes of the area. Those that are all black are left out, so that what the menu has there
 * stays. */
void MenuMap::load_palettes()
{
    const u8 *set;
    const u32 *offsets;
    const u8 *palettes;
    u16 pal;
    u16 color;

    if (gSys.gbPlayer == 1)
    {
        set = (const u8 *)gMapPalettesGbp;
        offsets = gMapPalettesGbp;
    }
    else
    {
        set = (const u8 *)gMapPalettes;
        offsets = gMapPalettes;
    }

    palettes = set + offsets[gMapPaletteNumbers[gAreaLayerCfg.palette]];

    for (pal = 0; pal < 15; pal++)
    {
        u8 used = 0;

        for (color = 1; color < 16; color++)
        {
            if (palettes[pal * 32 + color * 2] || palettes[pal * 32 + color * 2 + 1])
                used++;
        }

        if (used != 0)
        {
            CpuFastCopy(palettes + pal * 32, BG_PALETTE(pal), PALETTE_SIZE);
        }
    }

    gSys.bgPalDirty = BG_PALETTES_BUT_TEXT;
}

/* Loads the layouts of the map's layers. */
void MenuMap::load_layouts()
{
    const u8 *layouts = (const u8 *)gMapLayouts;
    u16 row;
    u16 layer;

    for (layer = 0; layer <= MAP_MAIN; layer++)
    {
        const u16 *number = (const u16 *)((2 - layer) * 2 + selector * 8 + (u32)gMapLayoutSets);

        if (*number != NO_LAYOUT)
        {
            const u8 *layout = layouts + gMapLayouts[*number];

            /* Unpacks a layout into the tilemap of a this's layer and sets the layer's size. A layout is the number of 15x10 screens across and down and then the metatile numbers, four at a time: a byte with their high bits and the four low bytes. */
            s32 width = layout[0] * 15;
            u8 cols;
            u8 rows;
            u16 src;
            u16 dst;
            u16 col;
            u16 i;

            if ((width & 3) == 0)
                stride[layer] = cols = (width >> 2) << 2;
            else
                stride[layer] = cols = ((width >> 2) + 1) << 2;

            this->rows[layer] = rows = layout[1] * 10;
            gridCols = mapCols[layer] = layout[0] * 15;
            gridRows = mapRows[layer] = layout[1] * 10;
            pixelW[layer] = layout[0] * 15 * 16;
            pixelH[layer] = layout[1] * 10 * 16;

            src = 2;
            dst = 0;
            for (row = 0; row < rows; row++)
            {
                for (col = 0; col < cols; col += 4)
                {
                    u8 high = layout[src++];

                    for (i = 0; i < 4; i++)
                    {
                        u16 tile = ((high & 0xC0) << 2) | layout[src++];

                        tilemap[(layer << 11) + dst] = tile;
                        high <<= 2;
                        dst++;
                    }
                }
            }
        }
    }
}

/* Draws the layers, 32 x 16 metatiles each. */
void MenuMap::draw_layers()
{
    u16 layer;
    s16 y;
    s16 x;

    for (layer = 0; layer <= MAP_MAIN; layer++)
    {
        if (gMapLayoutSets[selector].layers[MAP_MAIN - layer] != NO_LAYOUT)
        {
            for (y = 0; y < 16; y++)
            {
                for (x = 0; x < 32; x++)
                {
                    u32 i = ((y * 48) + (layer << 11)) + x;

                    draw_metatile(layer, x, y, tilemap[i]);
                }
            }
        }
        else
        {
            emptyLayer = layer;
        }
    }
}

/* Draws a metatile (four tiles) at (col, row) of a layer. */
void MenuMap::draw_metatile(u16 layer, s16 col, s16 row, u16 tile)
{
    u16(*metatiles)[4] = this->metatiles;
    u16 top;
    u16 bottom;

    /* Where a metatile lies in the BG buffer: its upper and its lower two tiles */
    if ((col & 0x10) == 0)
    {
        s16 x = col & 0xF;
        s16 y = row & 0xF;

        top = layer * LAYER_TILES + y * 2 * ROW_TILES + x * 2;
        bottom = layer * LAYER_TILES + (y * 2 + 1) * ROW_TILES + x * 2;
    }
    else
    {
        s16 x = col & 0xF;
        s16 y = row & 0xF;

        top = layer * LAYER_TILES + y * 2 * ROW_TILES + x * 2 + SCREEN_TILES;
        bottom = layer * LAYER_TILES + (y * 2 + 1) * ROW_TILES + x * 2 + SCREEN_TILES;
    }

    bgBuf[top] = metatiles[tile][0];
    bgBuf[top + 1] = metatiles[tile][1];
    bgBuf[bottom] = metatiles[tile][2];
    bgBuf[bottom + 1] = metatiles[tile][3];
}

/* One frame of the tile animations. */
void MenuMap::step_tile_anims()
{
    u8 i;

    for (i = 0; i < 32; i++)
        switch (anim[i].state & 0xF0)
        {
        case 0:
            break;

        case MAP_ANIM_WAITING:
            if (--anim[i].timer == 0)
                anim[i].state = (anim[i].state & 0xF) + MAP_ANIM_NEXT_FRAME;
            break;

        case MAP_ANIM_NEXT_FRAME:
            anim[i].state &= 0xF;
            anim[i].state += MAP_ANIM_WAITING;
            switch (anim[i].state & 0xF)
            {
            case MAP_ANIM_MODE_LOOP:
                if (++anim[i].frame >= anim[i].frameCount)
                    anim[i].frame = 0;
                anim[i].timer = anim[i].durations[anim[i].frame];
                upload_tiles(anim[i].vramTile, anim[i].tileCount, anim[i].tilesets[anim[i].frame]);
                break;

            case MAP_ANIM_MODE_PINGPONG:
                if (anim[i].turns & 1)
                {
                    if (--anim[i].frame < 0)
                    {
                        anim[i].turns++;
                        anim[i].frame = 1;
                    }
                }
                else
                {
                    if (++anim[i].frame >= anim[i].frameCount)
                    {
                        anim[i].turns++;
                        anim[i].frame = anim[i].frameCount - 2;
                    }
                }

                anim[i].timer = anim[i].durations[anim[i].frame];
                upload_tiles(anim[i].vramTile, anim[i].tileCount, anim[i].tilesets[anim[i].frame]);
                break;

            case MAP_ANIM_MODE_ONCE:
                if (++anim[i].frame >= anim[i].frameCount)
                {
                    anim[i].state = 0;
                }
                else
                {
                    anim[i].timer = anim[i].durations[anim[i].frame];
                    upload_tiles(anim[i].vramTile, anim[i].tileCount, anim[i].tilesets[anim[i].frame]);
                }
                break;
            }
            break;
        }
}

/* Stops all tile animations. */
void MenuMap::clear_tile_anims()
{
    u8 i;
    u8 j;

    for (i = 0; i < 32; i++)
    {
        anim[i].state = 0;
        anim[i].vramTile = 0;
        anim[i].tileCount = 0;
        anim[i].timer = 0;
        anim[i].frameCount = 0;
        anim[i].frame = 0;
        anim[i].turns = 0;

        for (j = 0; j < 16; j++)
        {
            anim[i].tilesets[j] = 0;
            anim[i].durations[j] = 0;
        }
    }
}

/* Starts the tile animations of the map, in the second 16 slots if BG2 has no layout. */
void MenuMap::load_tile_anims()
{
    s32 first = (emptyLayer & 1) ? 16 : 0;
    u32 last;
    s32 slot;
    s32 i;
    s32 j;
    const struct MapAnimEntry *list;

    for (i = 0, slot = first; i < 16; i++, slot++)
    {
        anim[slot].state = 0;
        anim[slot].vramTile = 0;
        anim[slot].tileCount = 0;
        anim[slot].timer = 0;
        anim[slot].frameCount = 0;
        anim[slot].frame = 0;
        anim[slot].turns = 0;

        for (j = 0; j < 16; j++)
        {
            anim[slot].tilesets[j] = 0;
            anim[slot].durations[j] = 0;
        }
    }

    list = gMapTileAnims[gAreaLayerCfg.tileAnims];
    if (list != NULL)
    {
        i = 0;
        do
        {
            u8 flags = list[i].flags;

            if (flags & MAP_ANIM_ENTRY_ON_DEMAND)
            {
                anim[first].state = 0;
            }
            else
            {
                const struct MapAnimFrame *frames;

                anim[first].state = list[i].mode + MAP_ANIM_NEXT_FRAME;
                anim[first].vramTile = list[i].vramTile;
                anim[first].tileCount = list[i].tileCount;

                frames = list[i].frames;
                j = 0;
                do
                {
                    anim[first].tilesets[j] = frames[j].tileset;
                    anim[first].durations[j] = frames[j].duration & ~MAP_ANIM_FRAME_LAST;
                } while (!(frames[j++].duration & MAP_ANIM_FRAME_LAST));

                anim[first].frameCount = j;
                anim[first].frame = MAP_ANIM_BEFORE_FIRST;
                anim[first].turns = 0;
            }

            first++;
        } while (!((last = list[i++].flags) & MAP_ANIM_ENTRY_LAST));
    }
}

/* Starts tile animation entryId, with the same mistake as FieldMap::start_tile_anim. */
void MenuMap::start_tile_anim(u16 entryId)
{
    u8 slot = 0;
    u8 count;

    while (anim[slot].state != 0 && slot < 16)
        slot++;

    if (slot < 16)
    {
        u8 mapAnims = gAreaLayerCfg.tileAnims;
        const struct MapAnimEntry *list = gMapTileAnims[mapAnims];

        if (list != NULL)
        {
            u8 flags = list[slot].flags;

            if (flags & MAP_ANIM_ENTRY_ON_DEMAND)
            {
                const struct MapAnimFrame *frames;

                anim[slot].state = list[entryId].mode + MAP_ANIM_NEXT_FRAME;
                anim[slot].vramTile = list[entryId].vramTile;
                anim[slot].tileCount = list[entryId].tileCount;

                frames = list[entryId].frames;
                count = 0;
                do
                {
                    anim[slot].tilesets[count] = frames[count].tileset;
                    anim[slot].durations[count] = frames[count].duration & ~MAP_ANIM_FRAME_LAST;
                } while (!(frames[count++].duration & MAP_ANIM_FRAME_LAST));

                anim[slot].frameCount = count;
                anim[slot].frame = 0;
                anim[slot].turns = 0;
            }
        }
    }
}

/* Destructor of the map. */
MenuMap::~MenuMap()
{
    dma_cancel_request(VRAM);
    delete[] tileBuf;
    delete[] metatiles;
    delete[] tilemap;
    delete[] bgBuf;
}

/* Changes to another map: it is loaded from the start again. */
void MenuMap::change(u16 selector)
{
    phase = MAP_PHASE_START;
    this->selector = selector;
    load_area(this->selector);
}

/* Loads the layers of the map and draws them. */
void MenuMap::draw()
{
    load_layouts();
    load_metatiles(0);
    draw_layers();
    dma_copy_or_queue(bgBuf, BG_MAP(0), MAP_BG_SIZE, 32, DMA_NEXT_VBLANK);
}

/* Loads the metatiles of the map. */
void MenuMap::load_metatiles(u32 unused)
{
    const u8 *sets = (const u8 *)gMapMetatileSets;
    const u32 *offsets = gMapMetatileSets;
    u8 pair = gAreaLayerCfg.metatileSet;
    const u16 *src = (const void *)(sets + offsets[gMapMetatilePairs[pair].low]);
    u16 i;

    for (i = 0; i < METATILE_SET_SIZE; i++)
        metatiles[0][i] = src[i];

    src = (const void *)(sets + offsets[gMapMetatilePairs[pair].high]);
    for (i = 0; i < METATILE_SET_SIZE; i++)
        metatiles[0][METATILE_SET_SIZE + i] = src[i];
}

/* Makes an area the current one. */
void MenuMap::load_area(u16 areaIdx)
{
    gAreaLayerCfg = gAreaEntryTable[areaIdx];
}

/* Copies the tiles of an animation's frame to VRAM. */
void MenuMap::upload_tiles(u16 tileSlot, u8 tileCount, u16 tileset)
{
    const void *archive = gMapAnimTiles;
    const u8 *bytes = archive;
    const u32 *offsets = archive;
    dma_copy_or_queue(bytes + offsets[tileset], (void *)(VRAM + 0x4000 + tileSlot * TILE_SIZE_4BPP),
                      tileCount * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
}
