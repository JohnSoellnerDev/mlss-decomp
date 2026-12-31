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
    struct BlendKeyframe *keys; /* NULL: the map has none */
};

/* The scroll position (x, y) of the layer that waves on each of the 160 lines of the screen */
extern u16 *gWaveLines;

extern u16 *gWaveLinesShown; /* the copy for the frame on the screen */
extern const struct MapWave gMapWaves[];
extern struct MapBlendEntry gMapBlendAnims[];
extern const u16 gMapGradientLineTable[]; /* 3 lines for each map: where the gradient has its 3 colours */

/* One colour component of a gradient: from + (to - from) * step / steps. */
static s32 gradient_step(s32 from, s32 to, s32 step, s32 steps)
{
    return (s16)from + DIV(((s16)to - (s16)from) * step, (s16)steps);
}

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

/* Copies the tiles of an animation's frame to VRAM. */
void FieldMap::upload_tiles(u16 vramTile, u8 tileCount, u16 frameIndex)
{
    const void *archive = gMapAnimTiles;
    const u8 *bytes = archive;
    const u32 *offsets = archive;
    dma_copy_or_queue(bytes + offsets[frameIndex], (void *)(VRAM + 0x4000 + vramTile * TILE_SIZE_4BPP),
                      tileCount * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
}

/* Starts the tile animations of the map. */
void FieldMap::load_tile_anims()
{
    u8 last;
    u8 i;
    u8 j;
    u8 listIndex;
    const struct MapAnimEntry *entries;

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

    listIndex = gAreaLayerCfg.tileAnims;
    entries = gMapTileAnims[listIndex];
    if (entries != NULL)
    {
        i = 0;
        do
        {
            u8 flags = entries[i].flags;

            if (flags & MAP_ANIM_ENTRY_ON_DEMAND)
            {
                anim[i].state = 0;
            }
            else
            {
                const struct MapAnimFrame *frames;

                anim[i].state = entries[i].mode + MAP_ANIM_NEXT_FRAME;
                anim[i].vramTile = entries[i].vramTile;
                anim[i].tileCount = entries[i].tileCount;

                frames = entries[i].frames;
                j = 0;
                do
                {
                    anim[i].tilesets[j] = frames[j].tileset;
                    anim[i].durations[j] = frames[j].duration & ~MAP_ANIM_FRAME_LAST;
                } while (!(frames[j++].duration & MAP_ANIM_FRAME_LAST));

                anim[i].frameCount = j;
                anim[i].frame = MAP_ANIM_BEFORE_FIRST;
                anim[i].turns = 0;
            }

            last = entries[i++].flags;
        } while (!(last & MAP_ANIM_ENTRY_LAST));
    }
}

/* Starts tile animation animId of the map in a free slot. It checks the wrong animation for being one
 * that is started on demand: the one with the number of the slot. */
void FieldMap::start_tile_anim(u16 animId)
{
    u8 slot = 0;
    u8 count;

    while (anim[slot].state != 0 && slot < 16)
        slot++;

    if (slot < 16)
    {
        u8 variant = gAreaLayerCfg.tileAnims;
        const struct MapAnimEntry *list = gMapTileAnims[variant];

        if (list != NULL)
        {
            u8 flags = list[slot].flags;

            if (flags & MAP_ANIM_ENTRY_ON_DEMAND)
            {
                const struct MapAnimFrame *frames;

                anim[slot].state = list[animId].mode + MAP_ANIM_NEXT_FRAME;
                anim[slot].vramTile = list[animId].vramTile;
                anim[slot].tileCount = list[animId].tileCount;

                frames = list[animId].frames;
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

/* Makes the changes to the map again whose event flag is set. */
void FieldMap::repeat_changes()
{
    u8 variant = gAreaLayerCfg.changeSet;

    if (variant != 0)
    {
        const struct MapChange *list = gMapChanges[variant].list;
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

/* Makes a change to the map and sets its event flag. */
void FieldMap::make_change(u16 index)
{
    u8 variant = gAreaLayerCfg.changeSet;

    if (variant != 0)
    {
        const struct MapChange *list = gMapChanges[variant].list;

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

            if (tile != 0)
            {
                tilemap[rowStart + col] = tile;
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
            (gMapBlendAnims[index].target2 << 8) + BLDCNT_EFFECT_BLEND + gMapBlendAnims[index].target1;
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
        if (--blendTimer == 0)
        {
            u8 mode = blendFlags & BLEND_ANIM_MODE_MASK;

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

            blendTimer = blendKeys[blendFrame].duration;
            REG_BUF_BLDALPHA = (blendKeys[blendFrame].evb << 8) + blendKeys[blendFrame].eva;
        }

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
        const struct MapPaletteAnim *list = gMapPaletteAnims[listIndex];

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
        const struct MapChange *list = gMapChanges[variant].list;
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
        const struct MapChange *list = gMapChanges[variant].list;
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
        const struct MapPaletteAnim *list = gMapPaletteAnims[listIndex];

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

/* Constructor of the gradient behind a map: colour 0 of the background for each line, blended from the
 * first three colours of the map's palettes. lowerLines is too long, as upperLines is
 * subtracted from a line and not from a length. Never used. */
GradientTask::GradientTask(u8 prio, const char *tag, u16 mapId) : Task(prio, tag)
{
    u16 lineIndex;
    const u8 *palettes;
    const u32 *offsets;
    const u16 *palette;
    s32 topRed;
    s32 topGreen;
    s32 topBlue;
    s16 start;
    u16 upperLines;
    s32 middleRed;
    s32 middleGreen;
    s32 middleBlue;
    s32 bottomRed;
    s32 bottomGreen;
    s32 bottomBlue;
    u16 lowerLines;
    u16 i;
    u16 line;
    s16 red;
    s16 green;
    s16 blue;

    active = 0;
    lineIndex = mapId * 3;
    gGradientColors = new (1, "GRDS", 0) u16[2 * GRADIENT_LINES_SIZE / sizeof(u16)];
    gGradientLines = new (0, "GRDT", 0) u16[2 * GRADIENT_LINES_SIZE / sizeof(u16)];

    if (gMapGradientLineTable[lineIndex] != NO_GRADIENT)
    {
        if (gSys.gbPlayer == 1)
        {
            palettes = (const u8 *)gMapPalettesGbp;
            offsets = gMapPalettesGbp;
        }
        else
        {
            palettes = (const u8 *)gMapPalettes;
            offsets = gMapPalettes;
        }

        palette = (const u16 *)palettes +
                  (offsets[*(gMapPaletteNumbers + gAreaEntryTable[mapId & 0x7FFF].palette)] >> 1);

        topRed = palette[0] & RGB_RED;
        topGreen = palette[0] & RGB_GREEN;
        topBlue = palette[0] & RGB_BLUE;
        middleRed = palette[1] & RGB_RED;
        middleGreen = palette[1] & RGB_GREEN;
        middleBlue = palette[1] & RGB_BLUE;
        bottomRed = palette[2] & RGB_RED;
        bottomGreen = palette[2] & RGB_GREEN;
        bottomBlue = palette[2] & RGB_BLUE;

        start = gMapGradientLineTable[lineIndex];
        upperLines = gMapGradientLineTable[lineIndex + 1] - start;
        lowerLines = gMapGradientLineTable[lineIndex + 2] - upperLines;

        for (i = 0; i < start; i++)
            gGradientColors[i] = palette[0];

        for (i = 0; i < (s16)upperLines; i++)
        {
            red = gradient_step(topRed, middleRed, i, upperLines) & RGB_RED;
            green = gradient_step(topGreen, middleGreen, i, upperLines) & RGB_GREEN;
            blue = gradient_step(topBlue, middleBlue, i, upperLines) & RGB_BLUE;
            gGradientColors[i + start] = red | green | blue;
        }

        for (i = 0; i < (s16)lowerLines; i++)
        {
            red = gradient_step(middleRed, bottomRed, i, lowerLines) & RGB_RED;
            green = gradient_step(middleGreen, bottomGreen, i, lowerLines) & RGB_GREEN;
            blue = gradient_step(middleBlue, bottomBlue, i, lowerLines) & RGB_BLUE;
            gGradientColors[i + (s16)upperLines + start] = red | green | blue;
        }

        if ((s16)upperLines + i < SCREEN_HEIGHT)
        {
            for (line = i + upperLines; line < SCREEN_HEIGHT; line++)
                gGradientColors[line] = red | green | blue;
        }

        for (i = 0; i < SCREEN_HEIGHT; i++)
            gGradientLines[i] = gGradientColors[i];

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

/* Lets the lines of a layer wave as the area says (gMapWaves). Never used. */
void FieldMap::start_waves()
{
    if (lineScrollOn == 0)
    {
        u16 i;
        u32 slot = gAreaLayerCfg.lineScroll;
        const struct MapWave *table;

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
    u32 phase;
    u32 phaseY;
    u16 i;
    u8 line;

    for (line = 0; line < SCREEN_HEIGHT; line++)
        lines[line] = still;

    phase = wavePhase >> 2;
    phaseY = wavePhaseY >> 2;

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

        for (j = waveTop; j <= waveBottom; j++)
        {
            gWaveLines[j * 2 + 1] =
                screenY[waveLayer] +
                (gSineTable[((j + phase + screenY[waveLayer]) * waveFreq) & 0xFF] / 64 * waveAmp) / 256;
        }
    }
    else if (waveMode == WAVE_BOTH)
    {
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
