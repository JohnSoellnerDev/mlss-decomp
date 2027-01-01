/* What moves in the map of a room: animated tiles and palettes, changes made by scripts, waves and the colour
 * gradient. */

#include "global.h"
#include "field/field_map.h"
#include "field/field_map_anim.h"
#include "field/map_data.h"
#include "field/room_state.h"
#include "gfx/archive.h"
#include "script/script_vars.h"
#include "struct/area_entry.h"
#include "struct/field_map.h"
#include "struct/game_vars.h"
#include "struct/palette_fader.h"
#include "struct/ring_wipe.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/task.h"

u16 *gGradientColors;
u16 *gGradientLines;

#define NO_GRADIENT         0xFF
#define WAVE_LINES_SIZE     (SCREEN_HEIGHT * 4)
#define GRADIENT_LINES_SIZE (SCREEN_HEIGHT * 2)

/* The bits of the three components of a colour */
#define RGB_RED 0x1F

#define RGB_GREEN 0x3E0

/* The waves of a map whose screen lines move (AreaEntry.lineScroll) */
struct MapWave
{
    u16 layer : 2;
    u16 mode  : 1; /* WAVE_HORIZONTAL or WAVE_VERTICAL */
    u16 speed : 4;
    u16 amp   : 4;
    u16 freq  : 5;
    u8 top; /* the lines that wave */
    u8 bottom;
} __attribute__((packed, aligned(2)));

/* The alpha-blend animation of a map (AreaEntry.blendAnim) */
struct MapBlendEntry
{
    u16 target1 : 6; /* BLDCNT first-target layers */
    u16 target2 : 6; /* BLDCNT second-target layers */
    u16 mode    : 4; /* a BLEND_ANIM_* mode */
    u16 filler2;
    BlendKeyframe *keys; /* NULL: the map has none */
};

/* The scroll position (x, y) of the layer that waves on each of the 160 lines of the screen */
static u16 *gWaveLines;

static u16 *gWaveLinesShown; /* the copy for the frame on the screen */
static u32 sUnused;          /* nothing uses it */
extern const MapWave gMapWaves[];
extern MapBlendEntry gMapBlendAnims[];
extern const u16 gMapGradientLineTable[]; /* 3 lines for each map: where the gradient has its 3 colours */

/* The waves end at this line of the map. */
#define WAVES_END 152

static void waves_vblank(void);
static void waves_vblank_bg3(void);

/* One frame of the tile animations. */
void FieldMap::step_tile_anims()
{
    u8 i;

    for (i = 0; i < 16; i++)
        switch (anim[i].state & 0xF0)
        {
        case 0:
            break;

        /* the picture stays until its time is over */
        case MAP_ANIM_WAITING:
            if (--anim[i].timer == 0)
                anim[i].state = (anim[i].state & 0xF) + MAP_ANIM_NEXT_FRAME;

            break;

        /* the next picture, by the way the animation runs */
        case MAP_ANIM_NEXT_FRAME:
            anim[i].state &= 0xF;
            anim[i].state += MAP_ANIM_WAITING;

            switch (anim[i].state & 0xF)
            {
            /* after the last one comes the first */
            case MAP_ANIM_MODE_LOOP:
                if (++anim[i].frame >= anim[i].frameCount)
                    anim[i].frame = 0;

                anim[i].timer = anim[i].durations[anim[i].frame];
                upload_tiles(anim[i].vramTile, anim[i].tileCount, anim[i].tilesets[anim[i].frame]);
                break;

            /* forwards and backwards in turn */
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

            /* it ends with the last one */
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

/* ==========================================================================
 * The tile animations of the map
 * ========================================================================== */

/* Copies the tiles of an animation's frame to VRAM. */
void FieldMap::upload_tiles(u16 vramTile, u8 tileCount, u16 frameIndex)
{
    const void *archive = gMapAnimTiles;
    const u8 *bytes = archive;
    const u32 *offsets = archive;

    dma_copy_or_queue(bytes + offsets[frameIndex], BG_VRAM + 0x4000 + vramTile * TILE_SIZE_4BPP,
                      tileCount * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
}

/* Starts the tile animations of the map. */
void FieldMap::load_tile_anims()
{
    u8 i;
    u8 j;
    u8 listIndex;
    const MapAnimEntry *entries;

    /* the 16 animation slots are cleared */
    for (i = 0; i < 16; i++)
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

    /* the area names its list of animations */
    listIndex = gAreaLayerCfg.tileAnims;
    entries = gMapTileAnims[listIndex];

    /* an area without a list has no tile animations */
    if (entries != NULL)
    {
        u8 last;

        /* each entry of the list is read, until the last one */
        i = 0;
        do
        {
            u8 flags = entries[i].flags;

            /* an animation started on demand only waits for its call */
            if (flags & MAP_ANIM_ENTRY_ON_DEMAND)
            {
                anim[i].state = 0;
            }
            else
            {
                /* otherwise it starts with the next frame */
                anim[i].state = entries[i].mode + MAP_ANIM_NEXT_FRAME;
                anim[i].vramTile = entries[i].vramTile;
                anim[i].tileCount = entries[i].tileCount;

                /* the frames: each has a tileset and a duration, and the last one is marked */
                const MapAnimFrame *frames = entries[i].frames;
                j = 0;
                do
                {
                    anim[i].tilesets[j] = frames[j].tileset;
                    anim[i].durations[j] = frames[j].duration & ~MAP_ANIM_FRAME_LAST;
                } while (!(frames[j++].duration & MAP_ANIM_FRAME_LAST));

                /* the number of frames is counted up to the last one */
                anim[i].frameCount = j;
                anim[i].frame = MAP_ANIM_BEFORE_FIRST;
                anim[i].turns = 0;
            }

            /* the loop ends at the last entry */
            last = entries[i++].flags;
        } while (!(last & MAP_ANIM_ENTRY_LAST));
    }
}

/* Starts tile animation animId of the map in a free slot. It checks the wrong animation for being one
 * that is started on demand: the one with the number of the slot. */
void FieldMap::start_tile_anim(u16 animId)
{
    u8 slot = 0;

    /* the first free slot is used; with none free, nothing starts */
    while (anim[slot].state != 0 && slot < 16)
        slot++;

    if (slot < 16)
    {
        u8 variant = gAreaLayerCfg.tileAnims;
        const MapAnimEntry *list = gMapTileAnims[variant];

        if (list != NULL)
        {
            u8 flags = list[slot].flags;

            /* only a slot marked on demand is started here */
            if (flags & MAP_ANIM_ENTRY_ON_DEMAND)
            {
                u8 count;
                const MapAnimFrame *frames;

                anim[slot].state = list[animId].mode + MAP_ANIM_NEXT_FRAME;
                anim[slot].vramTile = list[animId].vramTile;
                anim[slot].tileCount = list[animId].tileCount;

                frames = list[animId].frames;
                count = 0;

                /* each frame's tileset and duration are copied; the last frame is marked by a flag */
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

/* Makes the changes to the map again whose event flag is set. */
void FieldMap::repeat_changes()
{
    u8 variant = gAreaLayerCfg.changeSet;

    if (variant != 0)
    {
        const MapChange *list = gMapChanges[variant].list;
        u8 i = 0;

        do
        {
            if (list[i].flag != MAP_CHANGE_NO_FLAG)
            {
                u16 flag = list[i].flag;

                if (test_flag(gGameVars->roomFlags, NULL, MAP_CHANGE_FLAG_BASE + flag) == 1)
                    make_change(i);
            }
        } while (!list[i++].last);
    }
}

/* ==========================================================================
 * Changes to the map's metatiles and grid
 * ========================================================================== */

/* Makes a change to the map and sets its event flag. */
void FieldMap::make_change(u16 index)
{
    u8 variant = gAreaLayerCfg.changeSet;

    if (variant != 0)
    {
        const MapChange *list = gMapChanges[variant].list;

        if (list[index].rects[0] != NULL)
            put_rect(MAP_BG1, list[index].rects[0]);
        if (list[index].rects[1] != NULL)
            put_rect(MAP_BG2, list[index].rects[1]);
        if (list[index].rects[2] != NULL)
            put_rect(MAP_MAIN, list[index].rects[2]);
        if (list[index].gridRect != NULL)
            put_grid_rect(list[index].gridRect);

        bgDirty[0] = 1;

        if (list[index].flag != MAP_CHANGE_NO_FLAG)
        {
            u16 flag = list[index].flag;

            set_flag(gGameVars->roomFlags, NULL, MAP_CHANGE_FLAG_BASE + flag, true);
        }

        changed = 1;
    }
}

/* Puts a rectangle of metatiles on a layer (see BattleBackground::put_rect) and draws what is on the screen. */
void FieldMap::put_rect(u16 layer, u16 *rect)
{
    u16 x = rect[0] >> 8;
    u16 y = rect[0] & 0xFF;
    u16 cols = rect[1] >> 8;
    u16 rows = rect[1] & 0xFF;
    s16 topRow = scrollY[layer] >> 4;
    s16 leftCol = scrollX[layer] >> 4;
    u16 pos = 2;
    u8 row;
    u8 col;

    for (row = 0; row < rows; row++)
    {
        u16 rowStart = x + ((layer << 11) + ((y + row) * stride[layer]));

        for (col = 0; col < cols; col++)
        {
            u16 tile = rect[pos];

            /* a tile 0 leaves the map as it is */
            if (tile != 0)
            {
                tilemap[rowStart + col] = tile;

                /* a tile that is on the screen, with a margin of one tile, is drawn now */
                if (tilemap[rowStart + col] != 0 && y + row >= topRow - 1 && y + row <= topRow + 11 &&
                    x + col >= leftCol - 1 && x + col <= leftCol + 16)
                {
                    draw_metatile(layer, x + col, y + row, tilemap[rowStart + col]);
                }
            }

            pos++;
        }
    }
}

/* ==========================================================================
 * The transparency and palette animations
 * ========================================================================== */

/* Starts the animation of the map's transparency, if it has one. */
void FieldMap::load_blend_anim()
{
    u8 index;

    blendFlags = 0;
    blendBounces = 0;
    blendBldCnt = 0;
    blendTimer = 0;
    blendFrame = 0;
    blendKeys = NULL;
    REG_BUF_BLDALPHA = 0;
    REG_BUF_BLDCNT = 0;

    index = gAreaLayerCfg.blendAnim;
    if (gMapBlendAnims[index].keys != NULL)
    {
        blendFlags = gMapBlendAnims[index].mode + BLEND_ANIM_ACTIVE;
        blendBldCnt =
            (gMapBlendAnims[index].target2 * 256) + BLDCNT_EFFECT_BLEND + gMapBlendAnims[index].target1;
        blendKeys = gMapBlendAnims[index].keys;
        blendTimer = blendKeys[0].duration;
        REG_BUF_BLDALPHA = (blendKeys[blendFrame].evb << 8) + blendKeys[blendFrame].eva;
        REG_BUF_BLDCNT = blendBldCnt;
    }
}

/* One frame of the transparency. */
void FieldMap::step_blend_anim()
{
    if (blendFlags & BLEND_ANIM_ACTIVE)
    {
        /* when the timer runs out, the next key of the transparency is shown */
        if (--blendTimer == 0)
        {
            u8 mode = blendFlags & BLEND_ANIM_MODE_MASK;

            /* ping-pong: it runs forwards and turns round at each end */
            if (mode == BLEND_ANIM_PINGPONG)
            {
                if (blendBounces & 1)
                {
                    if (blendFrame == 0)
                    {
                        blendFrame++;
                        blendBounces++;
                    }
                    else
                    {
                        blendFrame--;
                    }
                }
                else if (blendKeys[blendFrame].last)
                {
                    blendFrame--;
                    blendBounces++;
                }
                else
                {
                    blendFrame++;
                }
            }
            else if (mode == BLEND_ANIM_LOOP)
            {
                if (blendKeys[blendFrame].last)
                    blendFrame = 0;
                else
                    blendFrame++;
            }

            /* the key sets how long it stays, and its blend values */
            blendTimer = blendKeys[blendFrame].duration;
            REG_BUF_BLDALPHA = (blendKeys[blendFrame].evb << 8) + blendKeys[blendFrame].eva;
        }

        /* the blend mode goes to the screen buffer */
        REG_BUF_BLDCNT = blendBldCnt;
    }
}

/* Starts the palette animations of the map. */
void FieldMap::start_palette_anims()
{
    u8 i;

    for (i = 0; i < 4; i++)
        paletteAnims[i] = NO_PALETTE_SLOT;

    if (fader != NULL)
    {
        u8 listIndex = gAreaLayerCfg.paletteAnims;
        const MapPaletteAnim *list = gMapPaletteAnims[listIndex];

        if (list != NULL)
        {
            i = 0;
            do
            {
                if (!(list[i].flags & PALETTE_ANIM_ON_DEMAND))
                    paletteAnims[i] = fader->anim_start(NO_PALETTE_SLOT, list[i].anim | 0x5000, OWN_PALETTE,
                                                        ALL_PALETTES, ALL_PALETTES);
            } while (!(list[i++].flags & PALETTE_ANIM_LAST));
        }
    }
}

/* Replaces `count` metatiles from number `first` on. Never used. */
void FieldMap::set_metatiles(u16 first, u16 count, u16 *src)
{
    u16 i;

    first *= 4;
    for (i = 0; i < count * 4; i++)
        metatiles[0][first + i] = src[i];
}

/* Makes all changes with an id. */
void FieldMap::make_changes_by_id(u16 id)
{
    u8 variant = gAreaLayerCfg.changeSet;

    if (variant != 0)
    {
        const MapChange *list = gMapChanges[variant].list;
        u16 index = 0;

        do
        {
            if (list[index].id == id)
                make_change(index);
        } while (!list[index++].last);
    }
}

/* Makes all changes of a group. */
void FieldMap::make_change_group(u16 group)
{
    u8 variant = gAreaLayerCfg.changeSet;

    if (variant != 0)
    {
        const MapChange *list = gMapChanges[variant].list;
        u16 index = 0;

        do
        {
            if (list[index].group == group)
                make_change(index);
        } while (!list[index++].last);
    }
}

/* Changes a rectangle of the collision grid: x, y, width and height, then the numbers of the tiles. */
void FieldMap::put_grid_rect(u8 *rect)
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
        u16 rowStart = left + (top + row) * gridCols;

        for (col = 0; col < width; col++)
            grid[(rowStart + col)] = rect[srcPos++];
    }
}

/* Starts a palette animation that is started on demand. */
void FieldMap::start_palette_anim(u8 slot)
{
    if (fader != NULL)
    {
        u8 listIndex = gAreaLayerCfg.paletteAnims;
        const MapPaletteAnim *list = gMapPaletteAnims[listIndex];

        if (list != NULL && list[slot].flags & PALETTE_ANIM_ON_DEMAND)
            paletteAnims[slot] = fader->anim_start(NO_PALETTE_SLOT, list[slot].anim | 0x5000, OWN_PALETTE,
                                                   ALL_PALETTES, ALL_PALETTES);
    }
}

/* Stops a palette animation. restore set: the palette gets its old colours back. */
void FieldMap::stop_palette_anim(u8 slot, u8 restore)
{
    fader->anim_stop(paletteAnims[slot], restore);
}

/* ==========================================================================
 * The gradient behind a map
 * ========================================================================== */

/* Constructor of the gradient behind a map: colour 0 of the background for each line, blended from the
 * first three colours of the map's palettes. lowerLines is too long, as upperLines is
 * subtracted from a line and not from a length. Never used. */
GradientTask::GradientTask(u8 prio, const char *tag, u16 mapId) : Task(prio, tag)
{
    s16 topGreen;

    /* no gradient unless the map has one */
    active = 0;
    u16 lineIndex = mapId * 3;
    gGradientColors = new (1, "GRDS", 0) u16[2 * GRADIENT_LINES_SIZE / sizeof(u16)];
    gGradientLines = new (0, "GRDT", 0) u16[2 * GRADIENT_LINES_SIZE / sizeof(u16)];

    /* the map has a gradient: its colours are worked out */
    if (gMapGradientLineTable[lineIndex] != NO_GRADIENT)
    {
        s16 topBlue;
        s16 start;
        s16 upperLines;
        s16 blue;
        s16 green;
        s16 red;
        u16 i;
        const u32 *offsets;
        const u32 *palettes;

        /* on the Game Boy Player the palettes for it are used */
        if (gSys.gbPlayer == 1)
        {
            palettes = gMapPalettesGbp;
            offsets = gMapPalettesGbp;
        }
        else
        {
            palettes = gMapPalettes;
            offsets = gMapPalettes;
        }

        /* the palette of the map: its first three colours are blended */
        const u16 *palette = (const u16 *)palettes +
                             (offsets[*(gMapPaletteNumbers + gAreaEntryTable[mapId & 0x7FFF].palette)] >> 1);
        s16 topRed = palette[0] & RGB_RED;
        topGreen = palette[0] & RGB_GREEN;
        topBlue = palette[0] & RGB_BLUE;
        s16 middleRed = palette[1] & RGB_RED;

        s16 middleGreen = palette[1] & RGB_GREEN;
        s16 middleBlue = palette[1] & RGB_BLUE;
        s16 bottomRed = palette[2] & RGB_RED;
        s16 bottomGreen = palette[2] & RGB_GREEN;
        s16 bottomBlue = palette[2] & RGB_BLUE;

        /* the lines of the gradient: where it starts and how many lines each blend has */
        start = gMapGradientLineTable[lineIndex];
        upperLines = gMapGradientLineTable[lineIndex + 1] - start;
        s16 lowerLines = gMapGradientLineTable[lineIndex + 2] - upperLines;

        /* the lines above the gradient have the top colour */
        for (i = 0; i < start; i++)
            gGradientColors[i] = palette[0];

        /* the upper part blends from the top colour to the middle colour */
        for (i = 0; i < upperLines; i++)
        {
            red = (topRed + DIV((middleRed - topRed) * i, upperLines)) & RGB_RED;
            green = (topGreen + DIV((middleGreen - topGreen) * i, upperLines)) & RGB_GREEN;
            blue = (topBlue + DIV((middleBlue - topBlue) * i, upperLines)) & RGB_BLUE;
            gGradientColors[i + start] = red | green | blue;
        }

        /* the lower part blends from the middle colour to the bottom colour */
        for (i = 0; i < lowerLines; i++)
        {
            red = (middleRed + DIV((bottomRed - middleRed) * i, lowerLines)) & RGB_RED;
            green = (middleGreen + DIV((bottomGreen - middleGreen) * i, lowerLines)) & RGB_GREEN;
            blue = (middleBlue + DIV((bottomBlue - middleBlue) * i, lowerLines)) & RGB_BLUE;
            gGradientColors[i + upperLines + start] = red | green | blue;
        }

        /* the lines below the gradient have the last colour */
        if (upperLines + i < SCREEN_HEIGHT)
        {
            for (u16 line = i + upperLines; line < SCREEN_HEIGHT; line++)
                gGradientColors[line] = red | green | blue;
        }

        /* the lines start with the colours of the gradient */
        for (i = 0; i < SCREEN_HEIGHT; i++)
            gGradientLines[i] = gGradientColors[i];

        /* the gradient is on */
        active = 1;
    }
}

/* Destructor of a map's gradient. */
GradientTask::~GradientTask()
{
    REG_DMA0CNT_H = 0;
    set_vblank_handler(NULL, 0);
    active = 0;
    delete[] gGradientLines;
    delete[] gGradientColors;
}

/* The task's step: nothing to do. */
void GradientTask::run() {}

/* At the VBlank: sets HBlank DMA up that changes colour 0 line by line. */
void map_gradient_vblank(void)
{
    BACKDROP_COLOR = *gGradientLines;
    DMA_START(0, gGradientLines + 1, BG_PLTT, DMA_EACH_HBLANK(DMA_DEST_FIXED, 1));
}

/* ==========================================================================
 * The waves that move the lines of a layer
 * ========================================================================== */

/* Lets the lines of a layer wave as the area says (gMapWaves). Never used. */
void FieldMap::start_waves()
{
    if (lineScrollOn == 0)
    {
        u16 i;
        u32 slot = gAreaLayerCfg.lineScroll;
        const MapWave *table;

        slot &= 0x1F;
        table = gMapWaves;
        waveLayer = table[slot].layer;
        waveFreq = table[slot].freq;
        waveAmp = table[slot].amp;

        waveTop = table[slot].top;
        waveBottom = table[slot].bottom;
        waveSpeed = table[slot].speed;
        waveMode = table[slot].mode;
        wavePhase = 0;
        lineScrollOn = 1;

        /* The buffers for the waves, still without any, and the first frame of them; i counts the lines. */
        gWaveLines = new (1, "RSTS", 0) u16[2 * WAVE_LINES_SIZE / sizeof(u16)];
        gWaveLinesShown = new (0, "RSTT", 0) u16[2 * WAVE_LINES_SIZE / sizeof(u16)];

        for (i = 0; i < SCREEN_HEIGHT; i++)
        {
            gWaveLines[i * 2] = gWaveLinesShown[i * 2] = screenX[waveLayer];
            gWaveLines[i * 2 + 1] = gWaveLinesShown[i * 2 + 1] = screenY[waveLayer];
        }

        step_waves();
        set_vblank_handler(waves_vblank, 0);
    }
}

/* Lets the main layer wave above line 152 of the map, more and more. */
void FieldMap::start_growing_waves()
{
    if (lineScrollOn == 0)
    {
        u16 i;

        waveLayer = MAP_MAIN;
        waveFreq = 3;
        waveAmp = 0;
        waveFreqY = 6;
        waveAmpY = 0;
        waveSpeed = 2;
        waveSpeedY = 8;

        wavePhase = 0;
        wavePhaseY = 0;
        waveMode = WAVE_BOTH_GROWING;
        lineScrollOn = 1;
        waveGrowTimer = 0;

        /* The buffers for the waves, still without any, and the first frame of them; i counts the lines. */
        gWaveLines = new (1, "RSTS", 0) u16[2 * WAVE_LINES_SIZE / sizeof(u16)];
        gWaveLinesShown = new (0, "RSTT", 0) u16[2 * WAVE_LINES_SIZE / sizeof(u16)];

        for (i = 0; i < SCREEN_HEIGHT; i++)
        {
            gWaveLines[i * 2] = gWaveLinesShown[i * 2] = screenX[waveLayer];
            gWaveLines[i * 2 + 1] = gWaveLinesShown[i * 2 + 1] = screenY[waveLayer];
        }

        step_waves();
        set_vblank_handler(waves_vblank_bg3, 0);
    }
}

/* The same with the waves at their full height from the start. */
void FieldMap::start_full_waves()
{
    if (lineScrollOn == 0)
    {
        u16 i;

        waveLayer = MAP_MAIN;
        waveFreq = 3;
        waveAmp = 2;
        waveFreqY = 6;
        waveAmpY = 4;
        waveSpeed = 2;
        waveSpeedY = 8;

        wavePhase = 0;
        wavePhaseY = 0;
        waveMode = WAVE_BOTH;
        lineScrollOn = 1;

        if (screenY[waveLayer] < WAVES_END)
        {
            waveTop = 0;
            waveBottom = WAVES_END - screenY[waveLayer];
        }
        else
        {
            waveTop = SCREEN_HEIGHT;
            waveBottom = 0;
        }

        /* The buffers for the waves, still without any, and the first frame of them; i counts the lines. */
        gWaveLines = new (1, "RSTS", 0) u16[2 * WAVE_LINES_SIZE / sizeof(u16)];
        gWaveLinesShown = new (0, "RSTT", 0) u16[2 * WAVE_LINES_SIZE / sizeof(u16)];

        for (i = 0; i < SCREEN_HEIGHT; i++)
        {
            gWaveLines[i * 2] = gWaveLinesShown[i * 2] = screenX[waveLayer];
            gWaveLines[i * 2 + 1] = gWaveLinesShown[i * 2 + 1] = screenY[waveLayer];
        }

        step_waves();
        set_vblank_handler(waves_vblank_bg3, 0);
    }
}

/* Works the waves out for the next frame. */
void FieldMap::step_waves()
{
    u32 still = screenX[waveLayer] + (screenY[waveLayer] << 16);
    u32 *lines = (u32 *)gWaveLines;
    u32 phaseY;
    u16 i;
    u8 line;

    /* every line starts still, at the layer's scroll position */
    for (line = 0; line < SCREEN_HEIGHT; line++)
        lines[line] = still;

    /* the phase of the wave for this frame */
    u32 phase = wavePhase >> 2;
    phaseY = wavePhaseY >> 2;

    /* horizontal waves: the lines move sideways */
    if (waveMode == WAVE_HORIZONTAL)
    {
        for (i = waveTop; i <= waveBottom; i++)
        {
            gWaveLines[i * 2] =
                screenX[waveLayer] +
                (gSineTable[((i + phase + screenY[waveLayer]) * waveFreq) & 0xFF] / 64 * waveAmp) / 256;
        }
    }
    else if (waveMode == WAVE_VERTICAL)
    {
        u16 j;

        /* vertical waves: the lines move up and down */
        for (j = waveTop; j <= waveBottom; j++)
        {
            gWaveLines[j * 2 + 1] =
                screenY[waveLayer] +
                (gSineTable[((j + phase + screenY[waveLayer]) * waveFreq) & 0xFF] / 64 * waveAmp) / 256;
        }
    }
    else if (waveMode == WAVE_BOTH)
    {
        /* the waves cover the lines from the top down to the wave end; otherwise there are none */
        if (screenY[waveLayer] < WAVES_END)
        {
            waveTop = 0;
            waveBottom = WAVES_END - screenY[waveLayer];
        }
        else
        {
            waveTop = SCREEN_HEIGHT;
            waveBottom = 0;
        }

        /* each line is shifted sideways and up and down */
        for (i = waveTop; i <= waveBottom; i++)
        {
            gWaveLines[i * 2] =
                screenX[waveLayer] +
                (gSineTable[((i + phase + screenY[waveLayer]) * waveFreq) & 0xFF] / 64 * waveAmp) / 256;
            gWaveLines[i * 2 + 1] =
                screenY[waveLayer] +
                (gSineTable[((i + phaseY + screenY[waveLayer]) * waveFreqY) & 0xFF] / 64 * waveAmpY) / 256;
        }
    }
    else
    {
        /* the same range of lines as above */
        if (screenY[waveLayer] < WAVES_END)
        {
            waveTop = 0;
            waveBottom = WAVES_END - screenY[waveLayer];
        }
        else
        {
            waveTop = SCREEN_HEIGHT;
            waveBottom = 0;
        }

        /* every 30 frames the wave grows: first its height, then its width */
        if (++waveGrowTimer >= 30)
        {
            waveGrowTimer = 0;

            if (waveAmpY < 4)
                waveAmpY++;
            else if (waveAmp < 2)
                waveAmp++;
        }

        for (i = waveTop; i <= waveBottom; i++)
        {
            gWaveLines[i * 2] =
                screenX[waveLayer] +
                (gSineTable[((i + phase + screenY[waveLayer]) * waveFreq) & 0xFF] / 64 * waveAmp) / 256;
            gWaveLines[i * 2 + 1] =
                screenY[waveLayer] +
                (gSineTable[((i + phaseY + screenY[waveLayer]) * waveFreqY) & 0xFF] / 64 * waveAmpY) / 256;
        }
    }

    /* the waves move on for the next frame */
    wavePhase += waveSpeed;
    wavePhaseY += waveSpeedY;
}

/* Ends the waves. */
void FieldMap::stop_waves()
{
    REG_DMA0CNT_H = 0;
    set_vblank_handler(NULL, 0);
    delete[] gWaveLinesShown;
    delete[] gWaveLines;
    lineScrollOn = 0;
}

/* The same for the layer that gMapWaves names. */
static void waves_vblank(void)
{
    u32 index = gAreaLayerCfg.lineScroll & 0x1F;
    u32 layer = gMapWaves[index].layer; /* 0: BG1 */
    vu16 *hofs = &(&REG_BG1HOFS)[layer * 2];
    u16 *lines = gWaveLinesShown;

    *hofs = lines[0];
    (&REG_BG1VOFS)[layer * 2] = lines[1];
    CpuFastCopy(gWaveLines, lines, WAVE_LINES_SIZE);
    DMA_START(0, gWaveLinesShown + 1, hofs, DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_FIXED, 1));
}

/* At the VBlank: sets HBlank DMA up that scrolls BG3 line by line. */
static void waves_vblank_bg3(void)
{
    vu16 *bgOffsets = (vu16 *)REG_ADDR_BG1HOFS;
    u32 bg3Offset = (u32)&bgOffsets[4];

    bgOffsets[4] = gWaveLinesShown[0];
    bgOffsets[5] = gWaveLinesShown[1];
    CpuFastCopy(gWaveLines, gWaveLinesShown, WAVE_LINES_SIZE);
    DMA_START(0, gWaveLinesShown + 1, bg3Offset, DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_FIXED, 1));
}
