/* The background of a battle (struct BattleBg). */

#include "global.h"
#include "battle/battle_bg.h"
#include "field/map_data.h"
#include "gfx/archive.h"
#include "struct/battle_params.h"
#include "struct/field_map.h"
#include "struct/palette_fader.h"
#include "struct/sys.h"
#include "struct/unpack_job.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/task.h"

#define BATTLE_BG_MAP_SIZE       0x2000
#define BATTLE_BG_TILEMAP_SIZE   (2 * 32 * 16 * sizeof(u16)) /* two layers of 32 x 16 metatiles */
#define BATTLE_BG_METATILES_SIZE (256 * 4 * sizeof(u16))     /* of four tiles */
#define BATTLE_BG_TILE_PART_SIZE 0x2000
#define BATTLE_BG_VRAM           BG_MAP(26)

/* BattleBg.backMode. A layer that drifts takes its direction from the low 3 bits (gDriftX, gDriftY). */
#define BATTLE_BG_ONLY_X 1 /* y moves as fast as the camera */

#define BATTLE_BG_ONLY_Y        2    /* x does */
#define BATTLE_BG_SPEED         0x30 /* how fast BG0 is compared to the camera */
#define BATTLE_BG_SPEED_FULL    0
#define BATTLE_BG_SPEED_QUARTER 0x10
#define BATTLE_BG_SPEED_HALF    0x20
#define BATTLE_BG_SPEED_DOUBLE  0x30
#define BATTLE_BG_DRIFTS        0x80

/* The background of a battle */
struct BattleBg
{
    u8 tileset;      /* gBattleBgTilesetParts */
    u8 metatiles;    /* gBattleBgMetatilePairs */
    u8 palette;      /* gBattleBgPaletteNumbers */
    u8 layouts;      /* gBattleBgLayoutSets */
    u8 anims;        /* gMapTileAnims (and gBattleBgRectAnims) */
    u8 paletteAnims; /* gMapPaletteAnims */
    u8 filler6;

    u8 backMode;   /* how BG0 follows the camera: BATTLE_BG_* */
    u8 backStart;  /* where BG0 starts: x in 32 pixels (high nibble) and y in 16 pixels */
    u8 priorities; /* those of BG0 (high nibble) and BG1, in gBattleBgPriorities */
    u8 fillerA[0x2];
};

/* The two parts of a tileset in gBattleBgTilesets */
struct TilesetParts
{
    u8 part0;
    u8 part1;
    u8 filler2[2];
};

/* One frame of an animation that changes rectangles of the map */
struct MapTileAnimFrameDef
{
    u8 duration; /* bit 7: last frame */
    u8 filler1[3];
    u16 *rect0;
    u16 *rect1;
};

/* One such animation: a list has up to 4, and the last one has bit 7 of flags set. */
struct MapTileAnimDef
{
    u8 flags;
    u8 filler1[3];
    const struct MapTileAnimFrameDef *frames;
};

extern const struct BattleBg gBattleBgs[];
extern const u32 gBattleBgPalettesGbp[];
extern const u32 gBattleBgPalettes[];
extern const u8 gBattleBgPaletteNumbers[];
extern const u16 gBattleBgPriorities[];
extern const u32 gBattleBgTilesets[];
extern const struct TilesetParts gBattleBgTilesetParts[];
extern const u32 gBattleBgMetatileSets[];
extern const u16 gBattleBgMetatilePairs[][2];
extern const u16 gBattleBgLayoutSets[][2];

/* The lists of the rectangle animations, NULL: none */
extern const struct MapTileAnimDef *const gBattleBgRectAnims[];

extern const u32 gBattleBgLayouts[];

/* Constructor of a battle's background. BG1 is the ground, which follows the camera at (x, y), and BG0
 * the layer behind it, which can be slower or faster. */
BattleBackground::BattleBackground(u8 prio, const char *tag, u16 selector, s16 x, s16 y,
                                   struct PaletteFader *fader)
    : Task(prio, tag)
{
    u8 backPriority;
    u8 groundPriority;

    this->fader = fader;

    bgBuf = new (1, "BBMW", 0) u16[BATTLE_BG_MAP_SIZE / sizeof(u16)];
    tilemap = new (1, "BBMD", 0) u16[BATTLE_BG_TILEMAP_SIZE / sizeof(u16)];
    metatiles = new (1, "BBCL", 0) u16[BATTLE_BG_METATILES_SIZE / sizeof(u16[4])][4];
    tileBuf = new (1, "BBCM", 0) u8[BATTLE_BG_TILE_PART_SIZE];
    CpuFastFill(0, bgBuf, BATTLE_BG_MAP_SIZE);

    CpuFastFill(0, tilemap, BATTLE_BG_TILEMAP_SIZE);

    CpuFastFill(0, metatiles, BATTLE_BG_METATILES_SIZE);

    CpuFastFill(0, tileBuf, BATTLE_BG_TILE_PART_SIZE);

    phase = MAP_PHASE_TILES_1;
    this->selector = selector;
    groundX = x;
    groundY = y;
    moveY = 0;
    moveX = 0;
    baseX = (gBattleBgs[this->selector].backStart >> 4) << 5;
    baseY = (gBattleBgs[this->selector].backStart & 0xF) << 4;

    switch (gBattleBgs[this->selector].backMode & BATTLE_BG_SPEED)
    {
    case BATTLE_BG_SPEED_FULL:
        scaleX = 4;
        scaleY = 4;
        driftRate = 4;
        break;

    case BATTLE_BG_SPEED_QUARTER:
        scaleX = 1;
        scaleY = 1;
        driftRate = 1;
        break;

    case BATTLE_BG_SPEED_HALF:
        scaleX = 2;
        scaleY = 2;
        driftRate = 2;
        break;

    case BATTLE_BG_SPEED_DOUBLE:
        scaleX = 8;
        scaleY = 8;
        driftRate = 8;
        break;
    }

    if ((gBattleBgs[this->selector].backMode & 3) == BATTLE_BG_ONLY_X)
        scaleY = 4;
    else if ((gBattleBgs[this->selector].backMode & 3) == BATTLE_BG_ONLY_Y)
        scaleX = 4;

    driftPhase = 0;
    backX = ((groundX * scaleX) >> 2) + baseX;
    backY = ((groundY * scaleY) >> 2) + baseY;
    backPriority = gBattleBgs[this->selector].priorities >> 4;
    groundPriority = gBattleBgs[this->selector].priorities & 0xF;
    REG_BUF_BG0CNT = gBattleBgPriorities[backPriority] | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(26));
    REG_BUF_BG1CNT = gBattleBgPriorities[groundPriority] | (BGCNT_TXT512x256 | BGCNT_SCREENBASE(28));
}

/* One frame of the background: loads it step by step (phase), then moves the camera by what
 * BattleBackground::move has asked for and runs the animations. */
void BattleBackground::run()
{
    const u32 *offsets = gBattleBgTilesets;
    u8 tileset = gBattleBgs[selector].tileset;
    u32 part;

    switch (phase)
    {
    case MAP_PHASE_TILES_1:
        gTileUnpackJob.state = UNPACK_DONE;
        part = gBattleBgTilesetParts[tileset].part0;
        part = offsets[part];

        gTileUnpackJob.src = (const u8 *)gBattleBgTilesets + part;
        gTileUnpackJob.dst = tileBuf;
        gTileUnpackJob.onDone = NULL;
        submit_unpack_job(&gTileUnpackJob);

        phase++;
        break;

    case MAP_PHASE_TILES_2:
        if (gTileUnpackJob.state != UNPACK_DONE)
            break;

        CpuFastCopy(tileBuf, BG_TILES(0, 0), BATTLE_BG_TILE_PART_SIZE);
        phase++;
        gTileUnpackJob.state = UNPACK_DONE;
        part = gBattleBgTilesetParts[tileset].part1;
        part = offsets[part];

        gTileUnpackJob.src = (const u8 *)gBattleBgTilesets + part;
        gTileUnpackJob.dst = tileBuf;
        gTileUnpackJob.onDone = NULL;
        submit_unpack_job(&gTileUnpackJob);

        break;

    case MAP_PHASE_TILES_3:
        if (gTileUnpackJob.state != UNPACK_DONE)
            break;

        CpuFastCopy(tileBuf, (void *)(VRAM + BATTLE_BG_TILE_PART_SIZE), BATTLE_BG_TILE_PART_SIZE);
        phase++;
        break;

    case MAP_PHASE_LAYERS:
        draw();
        start_palette_anims();
        load_tile_anims();
        phase++;
        break;

    default:
        if (moveX != 0 || moveY != 0)
        {
            groundX += moveX;
            groundY += moveY;
        }

        if (gBattleBgs[selector].backMode & BATTLE_BG_DRIFTS)
        {
            driftPhase += driftRate;
            backX += gDriftX[gBattleBgs[selector].backMode & 7] * (driftPhase >> 2) + moveX;
            backY += gDriftY[gBattleBgs[selector].backMode & 7] * (driftPhase >> 2) + moveY;
            driftPhase &= 3;
        }
        else
        {
            backX = ((groundX * scaleX) >> 2) + baseX;
            backY = ((groundY * scaleY) >> 2) + baseY;
        }

        moveY = 0;
        moveX = 0;
        step_tile_anims();
        write_scroll();
        break;
    }
}

/* Destructor of a battle's background. */
BattleBackground::~BattleBackground()
{
    dma_cancel_request(VRAM);
    delete[] tileBuf;
    delete[] metatiles;
    delete[] tilemap;
    delete[] bgBuf;
}

/* Writes the scroll position of the layers for the next VBlank. */
void BattleBackground::write_scroll()
{
    REG_BUF_BG0HOFS = backX & 0x1FF;
    REG_BUF_BG1HOFS = groundX & 0x1FF;
    REG_BUF_BG0VOFS = backY & 0xFF;
    REG_BUF_BG1VOFS = groundY & 0xFF;
}

/* Loads the layers and palettes of the background and draws them. */
void BattleBackground::draw()
{
    const u8 *palettes;
    const u32 *offsets;

    write_scroll();
    load_layouts();
    load_metatiles();
    draw_layers();
    dma_copy_or_queue(bgBuf, BATTLE_BG_VRAM, BATTLE_BG_MAP_SIZE, 32, DMA_NEXT_VBLANK);

    if (gSys.gbPlayer == 1)
    {
        palettes = (const u8 *)gBattleBgPalettesGbp;
        offsets = gBattleBgPalettesGbp;
    }
    else
    {
        palettes = (const u8 *)gBattleBgPalettes;
        offsets = gBattleBgPalettes;
    }

    CpuFastCopy(palettes + offsets[gBattleBgPaletteNumbers[gBattleBgs[selector].palette]], BG_PALETTE(0),
                8 * 32);
    gSys.bgPalDirty = BG_PALETTES_BUT_TEXT;
}

/* Loads the layouts of the two layers, 32 x 16 metatiles each. A layer without one is empty. */
void BattleBackground::load_layouts()
{
    const u8 *layouts = (const u8 *)gBattleBgLayouts;
    u8 set = gBattleBgs[selector].layouts;
    u16 layer;
    u16 row;
    u16 col;

    for (layer = 0; layer <= 1; layer++)
    {
        u16 layout = gBattleBgLayoutSets[set][layer];

        if (layout != NO_LAYOUT)
        {
            const u8 *grid = layouts + gBattleBgLayouts[layout];

            for (row = 0; row < 16; row++)
            {
                for (col = 0; col < 32; col++)
                    tilemap[(row << 5) + ((layer << 9) + col)] = grid[(row << 5) + col];
            }
        }
        else
        {
            for (row = 0; row < 16; row++)
            {
                for (col = 0; col < 32; col++)
                    tilemap[(row << 5) + ((layer << 9) + col)] = 0;
            }
        }
    }
}

/* Draws the layers. */
void BattleBackground::draw_layers()
{
    u8 layoutSet = gBattleBgs[selector].layouts;
    u16 layer;
    u16 row;
    u16 col;

    for (layer = 0; layer < 2; layer++)
    {
        if (gBattleBgLayoutSets[layoutSet][layer] != NO_LAYOUT)
        {
            for (row = 0; row < 16; row++)
            {
                for (col = 0; col < 32; col++)
                {
                    draw_metatile(layer, col, row, tilemap[(row << 5) + (layer << 9) + col]);
                }
            }
        }
    }
}

/* Draws a metatile (four tiles) at (col, row) of a layer. */
void BattleBackground::draw_metatile(u16 layer, s16 col, s16 row, u16 tile)
{
    u16(*metatiles)[4];
    u16 top;
    u16 bottom;

    tile = TILEMAP_TILE(tile);
    metatiles = this->metatiles;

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

/* Lets the camera move by (x, y) pixels in the next step. */
void BattleBackground::move(s32 x, s32 y)
{
    moveX = x;
    moveY = y;
}

/* Loads the metatiles of the background. */
void BattleBackground::load_metatiles()
{
    const u8 *sets = (const u8 *)gBattleBgMetatileSets;
    u8 pair = gBattleBgs[selector].metatiles;
    const u16 *src = (const void *)(sets + gBattleBgMetatileSets[gBattleBgMetatilePairs[pair][0]]);
    u16 i;

    for (i = 0; i < METATILE_SET_SIZE / 2; i++)
        metatiles[0][i] = src[i];
}
