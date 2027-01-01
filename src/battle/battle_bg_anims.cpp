/* The background of a battle: its moving rectangles, tiles and palettes. */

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

#define BATTLE_BG_VRAM BG_MAP(26)

extern const BattleBg gBattleBgs[];
extern const u8 gBattleBgPaletteNumbers[];
extern const u16 gBattleBgPriorities[];
extern const TilesetParts gBattleBgTilesetParts[];
extern const u16 gBattleBgMetatilePairs[][2];
extern const u16 gBattleBgLayoutSets[][2];

/* The lists of the rectangle animations, NULL: none */
extern const MapTileAnimDef *const gBattleBgRectAnims[];

/* Starts the animations of the background that change rectangles of metatiles. Never used, like
 * BattleBackground::step_rect_anims. */
void BattleBackground::load_rect_anims()
{
    u8 listIndex = gBattleBgs[selector].anims;
    const MapTileAnimDef *list = gBattleBgRectAnims[listIndex];
    u16 i;

    /* the four animation slots are cleared first */
    for (i = 0; i < 4; i++)
    {
        tileAnims[i].active = 0;
        tileAnims[i].type = 0;
        tileAnims[i].frame = 0;
        tileAnims[i].timer = 0;
    }

    if (list != NULL)
    {
        i = 0;
        do
        {
            /* each entry of the list is set up; an entry with the end flag is the last */
            tileAnims[i].active = 0x80;
            tileAnims[i].type = list[i].flags & 0x7F;
            tileAnims[i].frame = 0;

            const MapTileAnimFrameDef *frames = list[i].frames;
            u16 frame = 0;
            do
            {
                tileAnims[i].durations[frame] = frames[frame].duration & 0x7F;
                tileAnims[i].rects0[frame] = frames[frame].rect0;
                tileAnims[i].rects1[frame] = frames[frame].rect1;
            } while (!(frames[frame++].duration & 0x80));

            /* the frame count is kept, and the timer starts with the first frame's length */
            tileAnims[i].frameCount = frame;
            tileAnims[i].timer = tileAnims[i].durations[0];
        } while (!(list[i++].flags & 0x80));
    }
}

/* One frame of these animations. */
void BattleBackground::step_rect_anims()
{
    u8 changed = 0;

    for (u8 slot = 0; slot < 4; slot++)
    {
        if (tileAnims[slot].active != 0 && --tileAnims[slot].timer == 0)
        {
            tileAnims[slot].frame++;
            if (tileAnims[slot].frame >= tileAnims[slot].frameCount)
                tileAnims[slot].frame = 0;

            u8 frame = tileAnims[slot].frame;
            tileAnims[slot].timer = tileAnims[slot].durations[frame];
            if (tileAnims[slot].rects0[frame] != NULL)
                put_rect(0, tileAnims[slot].rects0[frame]);
            if (tileAnims[slot].rects1[frame] != NULL)
                put_rect(1, tileAnims[slot].rects1[frame]);

            changed++;
        }
    }

    if (changed)
        dma_copy_or_queue(bgBuf, BATTLE_BG_VRAM, BATTLE_BG_MAP_SIZE, 32, DMA_NEXT_VBLANK);
}

/* Puts a rectangle of metatiles on a layer: its place (x and y in a byte each), its size, then the
 * numbers. A 0 leaves what is there. */
void BattleBackground::put_rect(u16 layer, u16 *rect)
{
    u32 x = rect[0] >> 8;
    u32 y = rect[0] & 0xFF;
    u32 cols = rect[1] >> 8;
    u32 rows = rect[1] & 0xFF;
    u16 pos = 2;

    for (u8 row = 0; row < rows; row++)
    {
        u16 rowStart = x + ((layer << 9) + (y + row) * 32);

        for (u8 col = 0; col < cols; col++)
        {
            if (rect[pos] != 0)
            {
                tilemap[rowStart + col] = rect[pos];
                draw_metatile(layer, x + col, y + row, tilemap[rowStart + col]);
            }

            pos++;
        }
    }
}

/* One frame of the tile animations, unless they are stopped. */
void BattleBackground::step_tile_anims()
{
    /* the animations stop while the lock is set */
    if (animLock == 0)
    {
        /* each of the 16 slots counts down, then shows its next frame */
        for (u8 i = 0; i < 16; i++)
            switch (anim[i].state & 0xF0)
            {
            case 0:
                break;

            /* waiting for the time of the frame to run out */
            case MAP_ANIM_WAITING:
                if (--anim[i].timer == 0)
                    anim[i].state = (anim[i].state & 0xF) + MAP_ANIM_NEXT_FRAME;

                break;

            /* the next frame is due: the slot goes back to waiting and shows its frame */
            case MAP_ANIM_NEXT_FRAME:
                anim[i].state &= 0xF;
                anim[i].state += MAP_ANIM_WAITING;

                switch (anim[i].state & 0xF)
                {
                /* loop: starts again at the first frame */
                case MAP_ANIM_MODE_LOOP:
                    if (++anim[i].frame >= anim[i].frameCount)
                        anim[i].frame = 0;

                    anim[i].timer = anim[i].durations[anim[i].frame];
                    upload_tiles(anim[i].vramTile, anim[i].tileCount, anim[i].tilesets[anim[i].frame]);
                    break;

                /* ping-pong: forward, then backward, and so on */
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

                /* once: the animation stops after its last frame */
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
}

/* Copies the tiles of an animation's frame to VRAM. */
void BattleBackground::upload_tiles(u16 tileSlot, u8 tileCount, u16 tileset)
{
    const void *archive = gMapAnimTiles;
    const u8 *bytes = archive;
    const u32 *offsets = archive;

    dma_copy_or_queue(bytes + offsets[tileset], BG_VRAM + tileSlot * TILE_SIZE_4BPP,
                      tileCount * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
}

/* Starts the tile animations of the background. */
void BattleBackground::load_tile_anims()
{
    u8 slot;
    u8 tile;

    animLock = 0;

    /* all 16 slots start empty */
    for (slot = 0; slot < 16; slot++)
    {
        anim[slot].state = 0;
        anim[slot].vramTile = 0;
        anim[slot].tileCount = 0;
        anim[slot].timer = 0;
        anim[slot].frameCount = 0;
        anim[slot].frame = 0;
        anim[slot].turns = 0;

        for (tile = 0; tile < 16; tile++)
        {
            anim[slot].tilesets[tile] = 0;
            anim[slot].durations[tile] = 0;
        }
    }

    /* the animation list of this background, if it has one */
    const MapAnimEntry *anims = gMapTileAnims[gBattleBgs[selector].anims];
    if (anims != NULL)
    {
        u8 last;

        slot = 0;
        do
        {
            /* on-demand slots do not start by themselves */
            u8 flags = anims[slot].flags;

            if (flags & MAP_ANIM_ENTRY_ON_DEMAND)
            {
                anim[slot].state = 0;
            }
            else
            {
                /* the others start at once, in the mode of their entry */
                anim[slot].state = anims[slot].mode + MAP_ANIM_NEXT_FRAME;
                anim[slot].vramTile = anims[slot].vramTile;
                anim[slot].tileCount = anims[slot].tileCount;

                /* the frames with their tile sets and durations; the last frame has a flag */
                const MapAnimFrame *frames = anims[slot].frames;
                tile = 0;
                do
                {
                    anim[slot].tilesets[tile] = frames[tile].tileset;
                    anim[slot].durations[tile] = frames[tile].duration & ~MAP_ANIM_FRAME_LAST;
                } while (!(frames[tile++].duration & MAP_ANIM_FRAME_LAST));

                anim[slot].frameCount = tile;
                anim[slot].frame = 0;
                anim[slot].turns = 0;
            }

            /* the list ends at the entry with the last flag */
            last = anims[slot++].flags;
        } while (!(last & MAP_ANIM_ENTRY_LAST));
    }
}

/* Starts the palette animations of the background. */
void BattleBackground::start_palette_anims()
{
    u8 i;

    for (i = 0; i < 4; i++)
        paletteAnims[i] = NO_PALETTE_SLOT;

    if (fader != NULL)
    {
        u8 listIndex = gBattleBgs[selector].paletteAnims;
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
