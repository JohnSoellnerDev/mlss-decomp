/* The map of the map menu (class MenuMap). */

#include "global.h"
#include "field/map_data.h"
#include "gfx/archive.h"
#include "struct/area_entry.h"
#include "struct/field_map.h"
#include "struct/menu_map.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/unpack_job.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/task.h"

/* ==========================================================================
 * The map menu: setup and loading
 * ========================================================================== */

/* Constructor of the map of the map menu. */
MenuMap::MenuMap(u8 prio, const char *tag, u16 selector, u16 x, u16 y, void *menu) : Task(prio, tag)
{
    this->menu = menu;

    /* buffers for the background, the tilemap, the metatiles and the unpacked tiles */
    bgBuf = new (HEAP_EWRAM, "MAPW", false) u16[MAP_BG_SIZE / sizeof(u16)];
    tilemap = new (HEAP_EWRAM, "MPDW", false) u16[MAP_TILEMAP_SIZE / sizeof(u16)];
    metatiles = new (HEAP_EWRAM, "MPCL", false) u16[MAP_METATILES_SIZE / sizeof(u16[4])][4];
    tileBuf = new (HEAP_EWRAM, "CMPW", false) u8[MAP_TILE_PART_SIZE];

    /* all buffers start empty */
    CpuFastFill(0, bgBuf, MAP_BG_SIZE);
    CpuFastFill(0, tilemap, MAP_TILEMAP_SIZE);
    CpuFastFill(0, metatiles, MAP_METATILES_SIZE);
    CpuFastFill(0, tileBuf, MAP_TILE_PART_SIZE);

    /* loading starts at its first step */
    phase = MAP_PHASE_START;
    this->selector = selector;
    startX = x;
    startY = y;
    load_area(this->selector);
    clear_tile_anims();

    /* Sets up BG1-BG3 for the map's layers, with the priorities the area asks for: 512x256 text BGs with
     * their tilemaps in the first 0x3000 bytes of VRAM and their tiles behind those. */
    u8 layerOrder = gAreaLayerCfg.flags & AREA_LAYER_ORDER;
    u16 bg1Priority = 0;
    u16 bg2Priority = 0;
    u16 bg3Priority = 0;

    /* the layer order of the area sets the priority of the three text backgrounds */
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
    const void *tiles = gMapTilesets;
    const u32 *offsets = gMapTilesets;
    u8 tileset = gAreaLayerCfg.tileset;
    u32 state;

    /* the map loads in steps, one per frame */
    switch (phase)
    {
    case MAP_PHASE_START:
        /* The copy of the tile maps to VRAM is due. */
        *bgDirty = true;
        load_palettes();
        state = UNPACK_DONE;
        gTileUnpackJob.state = state;

        /* the first tile part of the tileset is unpacked, if there is one */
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
        /* the last unpack must be done before the next step */
        if (gTileUnpackJob.state != UNPACK_DONE)
            break;

        const u8 *parts = gMapTilesetParts;

        /* the unpacked part is copied to its place in the tile memory */
        if (parts[tileset * 4] != NO_TILE_PART)
            CpuFastCopy(tileBuf, BG_VRAM + 0x4000 + 0 * MAP_TILE_PART_SIZE, MAP_TILE_PART_SIZE);

        gTileUnpackJob.state = UNPACK_DONE;

        /* the next part is unpacked, if the tileset has one */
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
            CpuFastCopy(tileBuf, BG_VRAM + 0x4000 + 1 * MAP_TILE_PART_SIZE, MAP_TILE_PART_SIZE);

        gTileUnpackJob.state = UNPACK_DONE;

        /* the third part is unpacked next; without one, the layers come now */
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
            CpuFastCopy(tileBuf, BG_VRAM + 0x4000 + 2 * MAP_TILE_PART_SIZE, MAP_TILE_PART_SIZE);

        phase++;
        break;
    }

    case MAP_PHASE_LAYERS:
        /* the layers are drawn, then the tile animations start */
        draw();
        load_tile_anims();
        phase++;
        break;

    default:
        /* once loaded, only the tile animations run */
        step_tile_anims();
        break;
    }
}

/* Loads the palettes of the area. Those that are all black are left out, so that what the menu has there
 * stays. */
void MenuMap::load_palettes()
{
    const void *set;
    const u32 *offsets;

    /* the Game Boy Player has its own palette table */
    if (gSys.gbPlayer == 1)
    {
        set = gMapPalettesBright;
        offsets = gMapPalettesBright;
    }
    else
    {
        set = gMapPalettes;
        offsets = gMapPalettes;
    }

    const u8 *palettes = set + offsets[gMapPaletteNumbers[gAreaLayerCfg.palette]];

    for (u16 pal = 0; pal < 15; pal++)
    {
        u8 used = 0;

        /* colour 0 is transparent: only colours 1 to 15 decide if a palette is used */
        for (u16 color = 1; color < 16; color++)
        {
            if (palettes[pal * 32 + color * 2] || palettes[pal * 32 + color * 2 + 1])
                used++;
        }

        if (used != 0)
        {
            CpuFastCopy(palettes + pal * 32, BG_PALETTE(pal), PALETTE_SIZE);
        }
    }

    /* the background palettes are sent, but not the text's */
    gSys.bgPalDirty = BG_PALETTES_BUT_TEXT;
}

/* Loads the layouts of the map's layers. */
void MenuMap::load_layouts()
{
    const void *layouts = gMapLayouts;
    u16 row;
    u16 layer;

    /* each of the map's layers in turn */
    for (layer = 0; layer <= MAP_MAIN; layer++)
    {
        /* a layer can be empty: then nothing is loaded */
        if (gMapLayoutSets[selector].layers[MAP_MAIN - layer] != NO_LAYOUT)
        {
            const u8 *layout = layouts + gMapLayouts[gMapLayoutSets[selector].layers[MAP_MAIN - layer]];

            /* A layout is the
             * number of 15x10 screens across and down and then the metatile numbers, four at a time: a byte
             * with their high bits and the four low bytes. */
            s32 width = layout[0] * 15;
            u8 cols, rows;
            u16 src;
            u16 dst;
            u16 col;
            u16 i;

            /* the width is rounded up to whole groups of four tiles */
            if ((width & 3) == 0)
                stride[layer] = cols = (width >> 2) << 2;
            else
                stride[layer] = cols = ((width >> 2) + 1) << 2;

            /* a screen is 15 x 10 blocks of 16 pixels; the layer size follows from the screens */
            this->rows[layer] = rows = layout[1] * 10;
            gridCols = mapCols[layer] = layout[0] * 15;
            gridRows = mapRows[layer] = layout[1] * 10;
            pixelW[layer] = layout[0] * 15 * 16;
            pixelH[layer] = layout[1] * 10 * 16;
            src = 2;
            dst = 0;

            /* the metatile numbers are read row by row, four at a time */
            for (row = 0; row < rows; row++)
            {
                for (col = 0; col < cols; col += 4)
                {
                    /* one byte holds the top bits of the next four numbers */
                    u8 high = layout[src++];

                    for (i = 0; i < 4; i++)
                    {
                        u16 tile = ((high & 0xC0) << 2) | layout[src++];

                        /* each tile goes to its place in the layer */
                        tilemap[(layer << 11) + dst] = tile;
                        high <<= 2;
                        dst++;
                    }
                }
            }
        }
    }
}

/* ==========================================================================
 * Drawing the map's layers
 * ========================================================================== */

/* Draws the layers, 32 x 16 metatiles each. */
void MenuMap::draw_layers()
{
    for (u16 layer = 0; layer <= MAP_MAIN; layer++)
    {
        if (gMapLayoutSets[selector].layers[MAP_MAIN - layer] != NO_LAYOUT)
        {
            for (s16 y = 0; y < 16; y++)
            {
                for (s16 x = 0; x < 32; x++)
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
    u16 top, bottom;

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

/* ==========================================================================
 * Tile animations of the map
 * ========================================================================== */

/* One frame of the tile animations. */
void MenuMap::step_tile_anims()
{
    for (u8 i = 0; i < 32; i++)
        switch (anim[i].state & 0xF0)
        {
        case 0:
            break;

        case MAP_ANIM_WAITING:
            /* the timer counts down, then the next frame is due */
            if (--anim[i].timer == 0)
                anim[i].state = (anim[i].state & 0xF) + MAP_ANIM_NEXT_FRAME;

            break;

        case MAP_ANIM_NEXT_FRAME:
            /* the slot keeps its mode and waits again */
            anim[i].state &= 0xF;
            anim[i].state += MAP_ANIM_WAITING;

            /* the next frame depends on the mode of the slot */
            switch (anim[i].state & 0xF)
            {
            /* the frames repeat from the first one */
            case MAP_ANIM_MODE_LOOP:
                if (++anim[i].frame >= anim[i].frameCount)
                    anim[i].frame = 0;

                anim[i].timer = anim[i].durations[anim[i].frame];
                upload_tiles(anim[i].vramTile, anim[i].tileCount, anim[i].tilesets[anim[i].frame]);
                break;

            /* back and forth: the frames are played one way, then the other */
            case MAP_ANIM_MODE_PINGPONG:
                /* on odd turns the frames go backwards, on even ones forwards */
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

            /* the frames play once; then the slot is switched off */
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
    for (u8 i = 0; i < 32; i++)
    {
        anim[i].state = 0;
        anim[i].vramTile = 0;
        anim[i].tileCount = 0;
        anim[i].timer = 0;
        anim[i].frameCount = 0;
        anim[i].frame = 0;
        anim[i].turns = 0;

        for (u8 j = 0; j < 16; j++)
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
    s32 slot;
    s32 i;
    s32 j;

    /* the slots of this part are cleared */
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

    const MapAnimEntry *list = gMapTileAnims[gAreaLayerCfg.tileAnims];

    /* an area without animations has no list */
    if (list != NULL)
    {
        u32 last;

        /* the list goes on until an entry is marked last */
        i = 0;
        do
        {
            u8 flags = list[i].flags;

            /* an on-demand animation stays off until the game starts it */
            if (flags & MAP_ANIM_ENTRY_ON_DEMAND)
            {
                anim[first].state = 0;
            }
            else
            {
                /* the animation starts in its mode, before its first frame */
                anim[first].state = list[i].mode + MAP_ANIM_NEXT_FRAME;
                anim[first].vramTile = list[i].vramTile;
                anim[first].tileCount = list[i].tileCount;

                /* the frames: tile set and duration; the last frame is marked */
                const MapAnimFrame *frames = list[i].frames;
                j = 0;

                /* the frames up to the one marked last are copied */
                do
                {
                    anim[first].tilesets[j] = frames[j].tileset;
                    anim[first].durations[j] = frames[j].duration & ~MAP_ANIM_FRAME_LAST;
                } while (!(frames[j++].duration & MAP_ANIM_FRAME_LAST));

                anim[first].frameCount = j;
                anim[first].frame = MAP_ANIM_BEFORE_FIRST;
                anim[first].turns = 0;
            }

            /* the next entry gets the next slot */
            first++;
        } while (!((last = list[i++].flags) & MAP_ANIM_ENTRY_LAST));
    }
}

/* Starts tile animation entryId, with the same mistake as FieldMap::start_tile_anim. */
void MenuMap::start_tile_anim(u16 entryId)
{
    u8 slot = 0;

    /* the first animation slot that is free */
    while (anim[slot].state != 0 && slot < 16)
        slot++;

    if (slot < 16)
    {
        u8 mapAnims = gAreaLayerCfg.tileAnims;
        const MapAnimEntry *list = gMapTileAnims[mapAnims];

        if (list != NULL)
        {
            u8 flags = list[slot].flags;

            /* only an animation marked as on demand starts */
            if (flags & MAP_ANIM_ENTRY_ON_DEMAND)
            {
                anim[slot].state = list[entryId].mode + MAP_ANIM_NEXT_FRAME;
                anim[slot].vramTile = list[entryId].vramTile;
                anim[slot].tileCount = list[entryId].tileCount;

                /* the frames of the entry are copied up to the one marked as the last */
                const MapAnimFrame *frames = list[entryId].frames;
                u8 count = 0;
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
    dma_cancel_request(BG_VRAM);
    delete[] tileBuf;
    delete[] metatiles;
    delete[] tilemap;
    delete[] bgBuf;
}

/* ==========================================================================
 * Changing the map and loading its data
 * ========================================================================== */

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
    const void *sets = gMapMetatileSets;
    const u32 *offsets = gMapMetatileSets;
    u8 pair = gAreaLayerCfg.metatileSet;
    const u16 *src = sets + offsets[gMapMetatilePairs[pair].low];
    u16 i;

    for (i = 0; i < METATILE_SET_SIZE; i++)
        metatiles[0][i] = src[i];

    src = sets + offsets[gMapMetatilePairs[pair].high];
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

    dma_copy_or_queue(bytes + offsets[tileset], BG_VRAM + 0x4000 + tileSlot * TILE_SIZE_4BPP,
                      tileCount * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
}
