/* What moves in the map of a room: animated tiles and palettes, changes made by scripts, waves and the colour
 * gradient. */

#include "global.h"
#include "field/field_map.h"
#include "field/field_map_anim.h"
#include "field/map_data.h"
#include "field/room_state.h"
#include "gfx/archive.h"
#include "gfx/palette_fader.h"
#include "script/script_vars.h"
#include "struct/area_entry.h"
#include "struct/field_map.h"
#include "struct/game_vars.h"
#include "struct/ring_wipe.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/task.h"

#define NO_GRADIENT         0xFF
#define WAVE_LINES_SIZE     (SCREEN_HEIGHT * 4)
#define GRADIENT_LINES_SIZE (SCREEN_HEIGHT * 2)

/* The bits of the three components of a colour */
#define RGB_RED   0x1F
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
extern const u8 gHeapTagWaveLines[];
extern const u8 gHeapTagWaveLinesShown[];
extern const struct MapWave gMapWaves[];
extern struct MapBlendEntry gMapBlendAnims[];
extern const u16 gMapGradientLineTable[]; /* 3 lines for each map: where the gradient has its 3 colours */
extern const u8 gMapGradientClass[];
extern const u8 gHeapTagGradientColors[];
extern const u8 gHeapTagGradientLines[];

/* ==========================================================================
 * Animated tiles and changes of the map
 * ========================================================================== */

/* One frame of the tile animations. */
void field_map_step_tile_anims(struct FieldMap *map)
{
    u8 i;

    for (i = 0; i < 16; i++)
        UPDATE_MAP_ANIM(map->anim[i], map, field_map_upload_tiles);
}

/* Starts the tile animations of the map. */
void field_map_load_tile_anims(struct FieldMap *map)
{
    u8 last;
    u8 i;
    u8 j;
    u8 listIndex;
    const struct MapAnimEntry *entries;

    for (i = 0; i < 16; i++)
    {
        CLEAR_MAP_ANIM(map->anim[i], j);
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
                map->anim[i].state = 0;
            }
            else
            {
                START_MAP_ANIM(map->anim[i], entries[i], j, MAP_ANIM_BEFORE_FIRST);
            }

            last = entries[i++].flags;
        } while (!(last & MAP_ANIM_ENTRY_LAST));
    }
}

/* Starts tile animation animId of the map in a free slot. It checks the wrong animation for being one
 * that is started on demand: the one with the number of the slot. */
void field_map_start_tile_anim(struct FieldMap *map, u16 animId)
{
    u8 slot = 0;
    u8 count;

    while (map->anim[slot].state != 0 && slot < 16)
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
                START_MAP_ANIM(map->anim[slot], list[animId], count, 0);
            }
        }
    }
}

/* Makes the changes to the map again whose event flag is set. */
void field_map_repeat_changes(struct FieldMap *map)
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

                if (GAME_FLAG(MAP_CHANGE_FLAG_BASE + flag) == 1)
                    field_map_make_change(map, i);
            }
        } while (!list[i++].last);
    }
}

/* Makes a change to the map and sets its event flag. */
void field_map_make_change(struct FieldMap *map, u16 index)
{
    u8 variant = gAreaLayerCfg.changeSet;

    if (variant != 0)
    {
        const struct MapChange *list = gMapChanges[variant].list;

        if (list[index].rects[0] != NULL)
            field_map_put_rect(map, MAP_BG1, list[index].rects[0]);
        if (list[index].rects[1] != NULL)
            field_map_put_rect(map, MAP_BG2, list[index].rects[1]);
        if (list[index].rects[2] != NULL)
            field_map_put_rect(map, MAP_MAIN, list[index].rects[2]);
        if (list[index].gridRect != NULL)
            field_map_put_grid_rect(map, list[index].gridRect);

        map->bgDirty = 1;

        if (list[index].flag != MAP_CHANGE_NO_FLAG)
        {
            u16 flag = list[index].flag;

            SET_GAME_FLAG(MAP_CHANGE_FLAG_BASE + flag, true);
        }

        map->changed = 1;
    }
}

/* Puts a rectangle of metatiles on a layer (see battle_bg_put_rect) and draws what is on the screen. */
void field_map_put_rect(struct FieldMap *map, u16 layer, u16 *rect)
{
    u16 x = rect[0] >> 8;
    u16 y = rect[0] & 0xFF;
    u16 cols = rect[1] >> 8;
    u16 rows = rect[1] & 0xFF;
    s16 topRow = map->scrollY[layer] >> 4;
    s16 leftCol = map->scrollX[layer] >> 4;
    u16 pos = 2;
    u8 row;
    u8 col;

    for (row = 0; row < rows; row++)
    {
        u16 rowStart = x + ((layer << 11) + ((y + row) * map->stride[layer]));

        for (col = 0; col < cols; col++)
        {
            u16 tile = rect[pos];

            if (tile != 0)
            {
                map->tilemap[rowStart + col] = tile;
                if (map->tilemap[rowStart + col] != 0 && y + row >= topRow - 1 && y + row <= topRow + 11 &&
                    x + col >= leftCol - 1 && x + col <= leftCol + 16)
                {
                    field_map_draw_metatile(map, layer, x + col, y + row, map->tilemap[rowStart + col]);
                }
            }

            pos++;
        }
    }
}

/* ==========================================================================
 * Transparency and palettes
 * ========================================================================== */

/* Starts the animation of the map's transparency, if it has one. */
void field_map_load_blend_anim(struct FieldMap *map)
{
    u8 index;

    map->blendFlags = 0;
    map->blendBounces = 0;
    map->blendBldCnt = 0;
    map->blendTimer = 0;
    map->blendFrame = 0;
    map->blendKeys = NULL;
    REG_BUF_BLDALPHA = 0;
    REG_BUF_BLDCNT = 0;

    index = gAreaLayerCfg.blendAnim;
    if (gMapBlendAnims[index].keys != NULL)
    {
        map->blendFlags = gMapBlendAnims[index].mode + BLEND_ANIM_ACTIVE;
        map->blendBldCnt =
            (gMapBlendAnims[index].target2 << 8) + BLDCNT_EFFECT_BLEND + gMapBlendAnims[index].target1;
        map->blendKeys = gMapBlendAnims[index].keys;
        map->blendTimer = map->blendKeys[0].duration;
        REG_BUF_BLDALPHA = (map->blendKeys[map->blendFrame].evb << 8) + map->blendKeys[map->blendFrame].eva;
        REG_BUF_BLDCNT = map->blendBldCnt;
    }
}

/* One frame of the transparency. */
void field_map_step_blend_anim(struct FieldMap *map)
{
    if (map->blendFlags & BLEND_ANIM_ACTIVE)
    {
        if (--map->blendTimer == 0)
        {
            u8 mode = map->blendFlags & BLEND_ANIM_MODE_MASK;

            if (mode == BLEND_ANIM_PINGPONG)
            {
                if (map->blendBounces & 1)
                {
                    if (map->blendFrame == 0)
                    {
                        map->blendFrame++;
                        map->blendBounces++;
                    }
                    else
                    {
                        map->blendFrame--;
                    }
                }
                else if (map->blendKeys[map->blendFrame].last)
                {
                    map->blendFrame--;
                    map->blendBounces++;
                }
                else
                {
                    map->blendFrame++;
                }
            }
            else if (mode == BLEND_ANIM_LOOP)
            {
                if (map->blendKeys[map->blendFrame].last)
                    map->blendFrame = 0;
                else
                    map->blendFrame++;
            }

            map->blendTimer = map->blendKeys[map->blendFrame].duration;
            REG_BUF_BLDALPHA =
                (map->blendKeys[map->blendFrame].evb << 8) + map->blendKeys[map->blendFrame].eva;
        }

        REG_BUF_BLDCNT = map->blendBldCnt;
    }
}

/* One colour component of a gradient: from + (to - from) * step / steps. */
static inline s32 gradient_step(s32 from, s32 to, s32 step, s32 steps)
{
    return (s16)from + DIV(((s16)to - (s16)from) * step, (s16)steps);
}

/* Starts the palette animations of the map. */
void field_map_start_palette_anims(struct FieldMap *map)
{
    u8 i;

    for (i = 0; i < 4; i++)
        map->paletteAnims[i] = NO_PALETTE_SLOT;

    if (map->fader != NULL)
    {
        u8 listIndex = gAreaLayerCfg.paletteAnims;
        const struct MapPaletteAnim *list = gMapPaletteAnims[listIndex];

        if (list != NULL)
        {
            i = 0;
            do
            {
                if (!(list[i].flags & PALETTE_ANIM_ON_DEMAND))
                    map->paletteAnims[i] = START_PALETTE_ANIM(map, list[i].anim);
            } while (!(list[i++].flags & PALETTE_ANIM_LAST));
        }
    }
}

/* ==========================================================================
 * Waves and the colour gradient
 * ========================================================================== */

/* Constructor of the gradient behind a map: colour 0 of the background for each line, blended from the
 * first three colours of the map's palettes. lowerLines is too long, as upperLines is
 * subtracted from a line and not from a length. Never used. */
struct GradientTask *map_gradient_init(struct GradientTask *gradient, u8 prio, const u8 *tag, u16 mapId)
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

    task_insert(&gradient->task, prio, tag);
    gradient->task.vtable = gMapGradientClass;
    gradient->active = 0;
    lineIndex = mapId * 3;
    gGradientColors = NEW(heap_new_array(2 * GRADIENT_LINES_SIZE, 1, gHeapTagGradientColors, 0));
    gGradientLines = NEW(heap_new_array(2 * GRADIENT_LINES_SIZE, 0, gHeapTagGradientLines, 0));

    if (gMapGradientLineTable[lineIndex] != NO_GRADIENT)
    {
        PICK_PALETTES(palettes, offsets, gMapPalettes, gMapPalettesGbp);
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

        gradient->active = 1;
    }

    return gradient;
}

/* The buffers for the waves, still without any, and the first frame of them; i counts the lines. */
#define INIT_WAVE_LINES(map, i)                                                                    \
    {                                                                                              \
        gWaveLines = NEW(heap_new_array(2 * WAVE_LINES_SIZE, 1, gHeapTagWaveLines, 0));            \
        gWaveLinesShown = NEW(heap_new_array(2 * WAVE_LINES_SIZE, 0, gHeapTagWaveLinesShown, 0));  \
        for (i = 0; i < SCREEN_HEIGHT; i++)                                                        \
        {                                                                                          \
            gWaveLines[i * 2] = gWaveLinesShown[i * 2] = (map)->screenX[(map)->waveLayer];         \
            gWaveLines[i * 2 + 1] = gWaveLinesShown[i * 2 + 1] = (map)->screenY[(map)->waveLayer]; \
        }                                                                                          \
                                                                                                   \
        field_map_step_waves(map);                                                                 \
    }

/* Lets the lines of a layer wave as the area says (gMapWaves). Never used. */
void field_map_start_waves(struct FieldMap *map)
{
    if (map->lineScrollOn == 0)
    {
        u16 i;
        u32 slot = gAreaLayerCfg.lineScroll;
        const struct MapWave *table;

        slot &= 0x1F;

        table = gMapWaves;
        map->waveLayer = table[slot].layer;
        map->waveFreq = table[slot].freq;
        map->waveAmp = table[slot].amp;
        map->waveTop = table[slot].top;
        map->waveBottom = table[slot].bottom;
        map->waveSpeed = table[slot].speed;
        map->waveMode = table[slot].mode;
        map->wavePhase = 0;

        map->lineScrollOn = 1;
        INIT_WAVE_LINES(map, i);
        set_vblank_handler(waves_vblank, 0);
    }
}

/* Lets the main layer wave above line 152 of the map, more and more. */
void field_map_start_growing_waves(struct FieldMap *map)
{
    if (map->lineScrollOn == 0)
    {
        u16 i;

        map->waveLayer = MAP_MAIN;
        map->waveFreq = 3;
        map->waveAmp = 0;
        map->waveFreqY = 6;
        map->waveAmpY = 0;
        map->waveSpeed = 2;
        map->waveSpeedY = 8;

        map->wavePhase = 0;
        map->wavePhaseY = 0;
        map->waveMode = WAVE_BOTH_GROWING;
        map->lineScrollOn = 1;
        map->waveGrowTimer = 0;

        INIT_WAVE_LINES(map, i);
        set_vblank_handler(waves_vblank_bg3, 0);
    }
}

/* The waves end at this line of the map. */
#define WAVES_END 152

/* Finds the lines of the screen that are above it. */
#define FIND_WAVING_LINES(map)                                      \
    if (map->screenY[map->waveLayer] < WAVES_END)                   \
    {                                                               \
        map->waveTop = 0;                                           \
        map->waveBottom = WAVES_END - map->screenY[map->waveLayer]; \
    }                                                               \
    else                                                            \
    {                                                               \
        map->waveTop = SCREEN_HEIGHT;                               \
        map->waveBottom = 0;                                        \
    }

/* The same with the waves at their full height from the start. */
void field_map_start_full_waves(struct FieldMap *map)
{
    if (map->lineScrollOn == 0)
    {
        u16 i;

        map->waveLayer = MAP_MAIN;
        map->waveFreq = 3;
        map->waveAmp = 2;
        map->waveFreqY = 6;
        map->waveAmpY = 4;
        map->waveSpeed = 2;
        map->waveSpeedY = 8;

        map->wavePhase = 0;
        map->wavePhaseY = 0;
        map->waveMode = WAVE_BOTH;
        map->lineScrollOn = 1;

        FIND_WAVING_LINES(map);
        INIT_WAVE_LINES(map, i);
        set_vblank_handler(waves_vblank_bg3, 0);
    }
}

/* How far `line` of the screen is moved (gSineTable goes up to 0x4000) */
#define WAVE_AT(map, line, freq, amp) ((SINE(((line) + map->screenY[map->waveLayer]) * (freq)) * (amp)) / 256)

/* Works the waves out for the next frame. */
void field_map_step_waves(struct FieldMap *map)
{
    u32 still = map->screenX[map->waveLayer] + (map->screenY[map->waveLayer] << 16);
    u32 *lines = (u32 *)gWaveLines;
    u32 phase;
    u32 phaseY;
    u16 i;
    u8 line;

    for (line = 0; line < SCREEN_HEIGHT; line++)
        lines[line] = still;

    phase = map->wavePhase >> 2;
    phaseY = map->wavePhaseY >> 2;

    if (map->waveMode == WAVE_HORIZONTAL)
    {
        for (i = map->waveTop; i <= map->waveBottom; i++)
        {
            gWaveLines[i * 2] =
                map->screenX[map->waveLayer] + WAVE_AT(map, i + phase, map->waveFreq, map->waveAmp);
        }
    }
    else if (map->waveMode == WAVE_VERTICAL)
    {
        u16 j;

        for (j = map->waveTop; j <= map->waveBottom; j++)
        {
            gWaveLines[j * 2 + 1] =
                map->screenY[map->waveLayer] + WAVE_AT(map, j + phase, map->waveFreq, map->waveAmp);
        }
    }
    else if (map->waveMode == WAVE_BOTH)
    {
        FIND_WAVING_LINES(map);

        for (i = map->waveTop; i <= map->waveBottom; i++)
        {
            gWaveLines[i * 2] =
                map->screenX[map->waveLayer] + WAVE_AT(map, i + phase, map->waveFreq, map->waveAmp);
            gWaveLines[i * 2 + 1] =
                map->screenY[map->waveLayer] + WAVE_AT(map, i + phaseY, map->waveFreqY, map->waveAmpY);
        }
    }
    else
    {
        FIND_WAVING_LINES(map);

        if (++map->waveGrowTimer >= 30)
        {
            map->waveGrowTimer = 0;
            if (map->waveAmpY < 4)
                map->waveAmpY++;
            else if (map->waveAmp < 2)
                map->waveAmp++;
        }

        for (i = map->waveTop; i <= map->waveBottom; i++)
        {
            gWaveLines[i * 2] =
                map->screenX[map->waveLayer] + WAVE_AT(map, i + phase, map->waveFreq, map->waveAmp);
            gWaveLines[i * 2 + 1] =
                map->screenY[map->waveLayer] + WAVE_AT(map, i + phaseY, map->waveFreqY, map->waveAmpY);
        }
    }

    map->wavePhase += map->waveSpeed;
    map->wavePhaseY += map->waveSpeedY;
}

/* At the VBlank: sets HBlank DMA up that scrolls BG3 line by line. */
void waves_vblank_bg3(void)
{
    vu16 *bgOffsets = (vu16 *)REG_ADDR_BG1HOFS;
    u32 bg3Offset = (u32)&bgOffsets[4];

    bgOffsets[4] = gWaveLinesShown[0];
    bgOffsets[5] = gWaveLinesShown[1];
    CpuFastCopy(gWaveLines, gWaveLinesShown, WAVE_LINES_SIZE);
    DMA_START(0, gWaveLinesShown + 1, bg3Offset, DMA_EACH_HBLANK(DMA_32BIT | DMA_DEST_FIXED, 1));
}

/* The same for the layer that gMapWaves names. */
void waves_vblank(void)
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

/* Ends the waves. */
void field_map_stop_waves(struct FieldMap *map)
{
    REG_DMA0CNT_H = 0;
    set_vblank_handler(NULL, 0);
    if (gWaveLinesShown != NULL)
        heap_delete_array(gWaveLinesShown);
    if (gWaveLines != NULL)
        heap_delete_array(gWaveLines);
    map->lineScrollOn = 0;
}

/* At the VBlank: sets HBlank DMA up that changes colour 0 line by line. */
void map_gradient_vblank(void)
{
    BACKDROP_COLOR = *gGradientLines;
    DMA_START(0, gGradientLines + 1, BG_PLTT, DMA_EACH_HBLANK(DMA_DEST_FIXED, 1));
}

/* The task's step: nothing to do. */
void map_gradient_nop(void)
{
}

/* Destructor of a map's gradient. */
void map_gradient_destroy(struct GradientTask *gradient, u32 flags)
{
    gradient->task.vtable = gMapGradientClass;
    REG_DMA0CNT_H = 0;
    set_vblank_handler(NULL, 0);
    gradient->active = 0;

    if (gGradientLines != NULL)
        heap_delete_array(gGradientLines);
    if (gGradientColors != NULL)
        heap_delete_array(gGradientColors);
    task_remove(&gradient->task, flags);
}

/* ==========================================================================
 * Palette animations
 * ========================================================================== */

/* Stops a palette animation. restore set: the palette gets its old colours back. */
void field_map_stop_palette_anim(struct FieldMap *map, u8 slot, u8 restore)
{
    palette_anim_stop(map->fader, map->paletteAnims[slot], restore);
}

/* Starts a palette animation that is started on demand. */
void field_map_start_palette_anim(struct FieldMap *map, u8 slot)
{
    if (map->fader != NULL)
    {
        u8 listIndex = gAreaLayerCfg.paletteAnims;
        const struct MapPaletteAnim *list = gMapPaletteAnims[listIndex];

        if (list != NULL && list[slot].flags & PALETTE_ANIM_ON_DEMAND)
            map->paletteAnims[slot] = START_PALETTE_ANIM(map, list[slot].anim);
    }
}

/* ==========================================================================
 * Changes of the map
 * ========================================================================== */

/* Changes a rectangle of the collision grid: x, y, width and height, then the numbers of the tiles. */
void field_map_put_grid_rect(struct FieldMap *map, u8 *rect)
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
        u16 rowStart = left + (top + row) * map->gridCols;

        for (col = 0; col < width; col++)
            map->grid[(rowStart + col)] = rect[srcPos++];
    }
}

/* Makes all changes of a group. */
void field_map_make_change_group(struct FieldMap *map, u16 group)
{
    u8 variant = gAreaLayerCfg.changeSet;

    if (variant != 0)
    {
        const struct MapChange *list = gMapChanges[variant].list;
        u16 index = 0;

        do
        {
            if (list[index].group == group)
                field_map_make_change(map, index);
        } while (!list[index++].last);
    }
}

/* Makes all changes with an id. */
void field_map_make_changes_by_id(struct FieldMap *map, u16 id)
{
    u8 variant = gAreaLayerCfg.changeSet;

    if (variant != 0)
    {
        const struct MapChange *list = gMapChanges[variant].list;
        u16 index = 0;

        do
        {
            if (list[index].id == id)
                field_map_make_change(map, index);
        } while (!list[index++].last);
    }
}

/* Replaces `count` metatiles from number `first` on. Never used. */
void field_map_set_metatiles(struct FieldMap *map, u16 first, u16 count, u16 *src)
{
    u16 i;

    first *= 4;
    for (i = 0; i < count * 4; i++)
        map->metatiles[0][first + i] = src[i];
}

/* Copies the tiles of an animation's frame to VRAM. */
void field_map_upload_tiles(struct FieldMap *unused, u16 vramTile, u8 tileCount, u16 frameIndex)
{
    dma_copy_or_queue(archive_entry(gMapAnimTiles, frameIndex), MAP_TILE_VRAM(vramTile),
                      tileCount * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
}
