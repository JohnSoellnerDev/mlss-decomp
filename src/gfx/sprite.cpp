/* Animations of sprites, and the routines that turn a sprite's picture into OBJs. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gba/oam.h"
#include "gfx/sprite.h"
#include "gfx/sprite_draw.h"
#include "struct/anim_set.h"
#include "struct/canvas.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/unpack_job.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/unpack.h"

void (*gSortOamNodes)(OamNode *first, OamNode *last);
u16 *(*gWriteOamNodes)(OamNode *list, u16 *oam);
void (*gClearOamNodes)(OamNode *nodes, u32 count);

/* The routines that draw the parts of a cell (DrawPartsFn), by the format of the parts */
static DrawPartsFn *gDrawPartsRoutines[PART_FORMAT_COUNT];
/* Bit i set: gDrawPartsRoutines[i] has been copied into its own heap block. */
static u8 gDrawPartsInRam;

#define NO_MATRIX -1

/* The source of obj_affine_set */
struct GfxAffineSrc
{
    s16 sx, sy;
    u16 theta;
    u16 pad;
};

/* Format 0: the three OBJ attributes themselves */
struct PartFormat0
{
    s8 y;
    u8 attr0High; /* bits 0-1: affine mode, 2-3: OBJ mode, 4: mosaic, 5: 256 colors, 6-7: shape */
    u8 x;
    u8 attr1High; /* bit 0: sign of x, 1-5: matrix (or 4-5: mirroring), 6-7: size */
    u8 tile;
    u8 attr2High; /* bits 0-1: high bits of the tile, 2-3: priority, 4-7: palette */
} __attribute__((packed));

/* Format 1 */
struct PartFormat1
{
    s8 dx, dy;
    u8 form; /* bits 0-3: matrix (or 2-3: mirroring), 4-7: palette */
    u8 tile;
    u8 flags; /* bit 0: high bit of the tile, 1: second priority, 2-3: affine mode, 4-5: size, 6-7: shape */
} __attribute__((packed));

/* Formats 2 and 3 */
struct PartFormat2
{
    s8 dx, dy;
    u8 tile;

    /* bits 0-1: palette (format 3: high bit of the tile, second priority), 2-3: mirroring, 4-5: size, 6-7:
     * shape */
    u8 flags;
};

/* PartFormat4.tile of format 4 without the bit that mirrors it */
#define PART4_TILE_MASK 0x7F

/* Formats 4 and 5 */
struct PartFormat4
{
    u8 x;    /* bits 0-5: offset, 6-7: shape */
    u8 y;    /* bits 0-5: offset, 6-7: size */
    u8 tile; /* format 4: bit 7: mirrored left-right */
} __attribute__((packed));

u8 gOamSizeTable[] = {
#include "data/gfx/sprite/gOamSizeTable.inc"
};

/* the drawing routines in the ROM, by the format they draw */
DrawPartsFn *gDrawPartsRomRoutines[] = {
#include "data/gfx/sprite/gDrawPartsRomRoutines.inc"
};

u16 gDrawPartsSizes[] = {
#include "data/gfx/sprite/gDrawPartsSizes.inc"
};

/* Tiles of a cell that follow each other among the set's tiles */
struct TileRun
{
    u16 tile; /* the first one */
    u16 count;
    u16 place; /* of its first tile among those that are copied */
} __attribute__((packed, aligned(2)));

#define TILE_RUNS_MAX 128

/* Affine mode of a part (attribute 0) */
#define AFFINE_OFF 0

#define AFFINE_ON     1
#define AFFINE_DOUBLE 3 /* drawn in a box of twice the size */

/* ==========================================================================
 * Routines that draw sprites, copied to RAM
 * ========================================================================== */

/* Copies the routines that sort and write the OAM nodes to RAM, and those of the drawing routines whose
 * bit is set in mask; the others run from the ROM. */
void sprite_routines_init(u8 mask)
{
    u32 sortSize;
    u32 writeSize;
    u32 clearSize;
    s32 i;

    /* one block in RAM holds the three OAM node routines, one after the other */
    gSortOamNodes = heap_alloc_block(HEAP_IWRAM,
                                     (sortSize = oam_nodes_sort_arm_end - oam_nodes_sort_arm) +
                                         (writeSize = oam_nodes_write_arm_end - oam_nodes_write_arm) +
                                         (clearSize = oam_nodes_clear_arm_end - oam_nodes_clear_arm),
                                     "ANMA");
    CpuCopy32(oam_nodes_sort_arm, gSortOamNodes, sortSize);

    gWriteOamNodes = (void *)((u32)gSortOamNodes + sortSize);
    CpuCopy32(oam_nodes_write_arm, gWriteOamNodes, writeSize);
    gClearOamNodes = (void *)((u32)gWriteOamNodes + writeSize);
    CpuCopy32(oam_nodes_clear_arm, gClearOamNodes, clearSize);
    CpuFill32(0, gDrawPartsRoutines, PART_FORMAT_COUNT * 4);

    for (i = 0; i < PART_FORMAT_COUNT; i++)
    {
        static const char *tags[PART_FORMAT_COUNT] = { "AOSA", "AOSB", "AOSC", "AOSD", "AOSE", "AOSF" };

        if (mask & (1 << i))
        {
            gDrawPartsRoutines[i] = heap_alloc_block(HEAP_IWRAM, gDrawPartsSizes[i], tags[i]);
            CpuCopy32(gDrawPartsRomRoutines[i], gDrawPartsRoutines[i], gDrawPartsSizes[i]);
            gDrawPartsRoutines[i] = (DrawPartsFn *)((u32)gDrawPartsRoutines[i] + THUMB_BIT);
        }
        else
        {
            gDrawPartsRoutines[i] = gDrawPartsRomRoutines[i];
        }
    }

    /* which drawing formats are in RAM is kept for later */
    gDrawPartsInRam = mask;
}

/* Frees the drawing routines that sprite_routines_init copied to RAM. */
void sprite_routines_free(void)
{
    s32 i;

    heap_free(gSortOamNodes);
    gSortOamNodes = NULL;
    gWriteOamNodes = NULL;
    gClearOamNodes = NULL;

    for (i = 0; i < PART_FORMAT_COUNT; i++)
    {
        if (gDrawPartsInRam & (1 << i))
        {
            DrawPartsFn **handler = &gDrawPartsRoutines[i];

            *handler = (DrawPartsFn *)((u32)*handler - THUMB_BIT);
            heap_free(*handler);
            *handler = NULL;
        }
    }

    gDrawPartsInRam = 0;
}

/* ==========================================================================
 * Starting an animation
 * ========================================================================== */

/* Starts animation `id` of a sprite. frame is its first frame; with -1 it starts from the beginning at
 * normal speed, and a sprite that is new gets ready to be drawn. callback is called at the end of the
 * animation. */
void sprite_set_anim(Sprite *sprite, u32 id, s32 frame, SpriteCallback callback, s32 callbackArg)
{
    u8 *set = sprite->animSet;
    u8 *table;
    u8 *anim;
    u32 counts;
    u32 frameCount;

    table = set - (set[SET_CELLS] | (set[SET_CELLS + 1] << 8));
    counts = set[SET_TILE_COUNT] | (set[SET_TILE_COUNT + 1] << 8);
    sprite->cellTiles = (counts >> 9) + 1;
    sprite->tileCount = (counts & 0x1FF) + 1;
    sprite->colors256 = set[SET_MAX_PARTS] >> 7;
    sprite->maxParts = (set[SET_MAX_PARTS] & SET_MAX_PARTS_MASK) + 1;
    sprite->animCount = set[SET_ANIM_COUNT];

    anim = set + (set[SET_ANIMS + id * 2] | (set[SET_ANIMS + id * 2 + 1] << 8));
    sprite->hold = 0;
    sprite->endMode = ANIM_LOOP;
    sprite->callback = callback;
    sprite->callbackArg = callbackArg;

    /* a new sprite starts at the first frame, hidden until its tiles are there */
    if (frame == -1)
    {
        sprite->frame = 0;
        sprite->animDone = 0;
        sprite->hidden = 1;
        sprite->animSpeed = 16;

        /* a tile map is made from the set now, if there is none yet */
        if (sprite->tileMap != NULL && *sprite->tileMap != TILE_MAP_FILLED)
            sprite_make_tile_map(sprite->tileMap, set);

        /* packed tiles that are not unpacked yet are unpacked now */
        if (sprite->packedTiles != NULL && sprite->tileJob->state == UNPACK_PENDING &&
            (sprite->unpackNow || gUnpackTask != unpack_queue_run))
        {
            s32 size = sprite->tileCount * 32;
            s32 used = read_packed_length(sprite->packedTiles);
            s32 rest = size - used;

            if (rest > 0)
            {
                gMemFill(0, sprite->tiles + used, rest);
                sprite->tileCount = used / 32;
            }

            /* the tiles are unpacked into RAM here, and the sprite is ready */
            gRamDecompressRoutine(sprite->tileJob->src, sprite->tileJob->dst);
            sprite->tileJob->state = UNPACK_DONE;
            sprite->packedTiles = NULL;
            sprite->tilesReady = gSys.oamSwap + 1;
        }

        /* tiles that need no unpacking are ready at once */
        if (sprite->packedTiles == NULL && sprite->tileMap == NULL)
            sprite->tilesReady = gSys.oamSwap + 1;
        if (sprite->palettes != NULL)
            sprite->palReady = gSys.oamSwap + 1;
    }
    else
    {
        sprite->frame = frame;
    }

    frameCount = anim[0];

    /* a frame count of 0 means: this animation is the mirror of another one */
    if (frameCount == 0)
    {
        u32 mirror = anim[1];

        if (mirror & ANIM_FLIP)
        {
            anim = set + (set[SET_ANIMS + (mirror & ANIM_MIRRORED) * 2] |
                          (set[SET_ANIMS + (mirror & ANIM_MIRRORED) * 2 + 1] << 8));
            sprite->flipX = mirror >> 6;
            sprite->flipY = mirror >> 7;
            frameCount = anim[0];
        }
    }

    /* the first cell and its time: the frame's entry in the list */
    s32 pos = sprite->frame * 2 + 1;
    sprite->cell = anim[pos];
    s32 time = anim[pos + 1] << 4;
    s32 step = sprite->animSpeed;
    step = abs(step);
    sprite->frameTime = time + step;

    /* the sprite remembers its animation and where its cell is */
    sprite->anim = id;
    sprite->frameCount = frameCount;
    sprite->animTime = 0;
    sprite->animData = anim;
    sprite->cellData = table + (table[1 + sprite->cell * 2] | (table[2 + sprite->cell * 2] << 8));
    sprite->loaded = 1;
}

/* ==========================================================================
 * The tile map of an animation set
 * ========================================================================== */

/* the bytes of a part in each format */
u8 gPartFormatSizes[] = {
#include "data/gfx/sprite/gPartFormatSizes.inc"
};

/* Makes the tile map of an animation set in out: a 1, then for each cell a row with the place of each of
 * its parts' tiles among the tiles that are copied to VRAM for the cell. After the parts a cell lists
 * these tiles as runs: the first tile (2 bytes) and how many. */
void sprite_make_tile_map(u8 *out, u8 *set)
{
    u8 *table;
    s32 stride;
    s32 cellCount;
    TileRun *runs;

    table = set - (set[SET_CELLS] | (set[SET_CELLS + 1] << 8));
    stride = (set[SET_MAX_PARTS] & SET_MAX_PARTS_MASK) + 1;
    cellCount = table[0];
    runs = new (HEAP_IWRAM, "TINF", false) TileRun[TILE_RUNS_MAX];
    *out++ = TILE_MAP_FILLED;

    /* each cell is one row of the map: the places of its parts' tiles */
    for (s32 cell = 0; cell < cellCount; cell++)
    {
        u8 *parts = table + (table[1 + cell * 2] | (table[2 + cell * 2] << 8));
        s32 partCount = *parts++;

        /* a cell with affine matrices: they come before the parts */
        if (partCount & CELL_HAS_AFFINE)
        {
            partCount &= CELL_COUNT_MASK;
            parts += partCount * AFFINE_SIZE;
            partCount = *parts++;
        }

        /* the format of the parts decides their size; the runs of tiles follow them */
        u32 format = *parts++;
        s32 partSize = gPartFormatSizes[format];
        u8 *tiles = parts + partCount * partSize;
        s32 runCount = *tiles++;
        u16 place = 0;
        TileRun *newRun = runs;
        u8 *nextRow = out + stride;

        /* the runs: each has its first tile, its length and its place in the row */
        for (s32 i = 0; i < runCount; i++, tiles += 3, newRun++)
        {
            newRun->tile = tiles[0] | (tiles[1] << 8);
            newRun->count = tiles[2];
            newRun->place = place;
            place += tiles[2];
        }

        /* each part: its tile, found among the runs */
        for (s32 part = 0; part < partCount; part++, parts += partSize)
        {
            s32 tile;

            switch (format)
            {
            case 0:
            {
                const PartFormat0 *data = (const PartFormat0 *)parts;

                tile = data->tile + ((data->attr2High & 3) << 8);
                break;
            }

            case 1:
            {
                const PartFormat1 *data = (const PartFormat1 *)parts;

                tile = data->tile + ((data->flags & 1) << 8);
                break;
            }

            case 3:
            {
                const PartFormat2 *data = (const PartFormat2 *)parts;

                tile = data->tile + ((data->flags & 1) << 8);
                break;
            }

            case 4:
            {
                const PartFormat4 *data = (const PartFormat4 *)parts;

                tile = data->tile & PART4_TILE_MASK;
                break;
            }

            case 2:
            case 5:
            {
                const PartFormat4 *data = (const PartFormat4 *)parts;

                tile = data->tile;
                break;
            }
            }

            /* the place of the tile in the row: its index among the copied tiles */
            TileRun *run = runs;
            for (s32 j = 0; j < runCount; j++, run++)
            {
                if (tile >= run->tile && tile < run->tile + run->count)
                {
                    out[part] = tile - run->tile + run->place;
                    break;
                }
            }
        }

        /* the next cell gets the next row of the map */
        out = nextRow;
    }

    delete[] runs;
}

/* ==========================================================================
 * Stepping an animation frame by frame
 * ========================================================================== */

/* Lets the animation of a sprite go on by its speed. At the end it starts again, holds its last frame or
 * hides the sprite (enum AnimEnd), and the sprite's callback runs. */
void sprite_step_anim(Sprite *sprite)
{
    s32 frameCount;
    s32 frame;

    /* the animation stands still while tiles unpack, the map is made, or it is on hold or hidden */
    if (!((sprite->tileJob != NULL && sprite->tileJob->state != UNPACK_DONE) ||
          (sprite->tileMap != NULL && *sprite->tileMap != TILE_MAP_FILLED) || sprite->hold || sprite->hidden))
    {
        s32 left;
        u8 *anim;
        s32 wasDone = sprite->animDone;

        /* the end flag toggles each time the animation wraps round */
        sprite->animDone = 0;
        anim = sprite->animData;
        frameCount = sprite->frameCount;
        s32 time = sprite->animTime;

        /* time runs on by the speed: the frame changes when its time is used up */
        left = sprite->frameTime;
        frame = sprite->frame;
        s32 cell = sprite->cell;
        s32 step = sprite->animSpeed;
        step = abs(step);
        time += step;

        left -= step;
        while (left <= 0)
        {
            /* a positive speed plays the frames forward, a negative one backward */
            if (sprite->animSpeed > 0)
            {
                frame++;
                if (frame >= frameCount)
                {
                    frame = 0;
                    time = 0;
                    sprite->animDone = wasDone ^ 1;
                }
            }
            else
            {
                frame--;
                if (frame < 0)
                {
                    frame = frameCount - 1;
                    time = 0;
                    sprite->animDone = wasDone ^ 1;
                }
            }

            s32 pos = frame * 2 + 1;
            cell = anim[pos];
            left += anim[pos + 1] << 4;
        }

        bool shown = true;

        /* the animation has ended: it holds its last frame or vanishes */
        if (sprite->animDone)
        {
            if (sprite->endMode == ANIM_HOLD_LAST)
            {
                sprite->hold = 1;
                frame = frameCount - 1;
                s32 pos = frame * 2 + 1;
                cell = anim[pos];
                left = 1;
                time = 0;
            }
            else if (sprite->endMode == ANIM_VANISH)
            {
                sprite->hidden = 1;
                shown = false;
            }
        }

        if (shown)
        {
            /* the cell's data, found in the set's table of cells */
            u8 *table =
                sprite->animSet - (sprite->animSet[SET_CELLS] | (sprite->animSet[SET_CELLS + 1] << 8));

            sprite->cellData = table + (table[1 + cell * 2] | (table[2 + cell * 2] << 8));
            sprite->animTime = time;
            sprite->frameTime = left;
            sprite->frame = frame;
            sprite->cell = cell;
        }
    }

    /* the callback runs when the animation has ended, or on every frame if it asks for it */
    const SpriteCallback cb = sprite->callback;
    if (cb != NULL && (sprite->callAlways || (sprite->animDone && !sprite->hidden)))
        cb(sprite, sprite->callbackArg);
}

/* ==========================================================================
 * Drawing a sprite's parts into the OAM
 * ========================================================================== */

/* Puts the parts of a sprite's picture into the OAM nodes from `node` on and returns the next free one,
 * after its graphics are unpacked and its tiles and palettes are on their way to VRAM. drawn is
 * the number of OBJs drawn so far. */
OamNode *sprite_draw(Sprite *sprite, OamNode *node, u8 *drawn)
{
    void *parts;
    GfxAffineSrc spriteAffine;

    /* packed tiles are unpacked in a job; the job's result is used when it is done */
    if (sprite->packedTiles != NULL)
    {
        if (sprite->tileJob->state == UNPACK_PENDING)
        {
            s32 size = sprite->tileCount * 32;
            s32 used = read_packed_length(sprite->packedTiles);
            s32 rest = size - used;

            if (rest > 0)
            {
                CpuFastFill(0, sprite->tiles + used, rest);
                sprite->tileCount = used / 32;
            }

            submit_unpack_job(sprite->tileJob);
        }
        else if (sprite->tileJob->state == UNPACK_DONE)
        {
            sprite->packedTiles = NULL;
            sprite->tilesReady = gSys.oamSwap + 1;
        }
    }

    /* only a sprite whose tiles are unpacked is drawn */
    if (sprite->tileJob == NULL || sprite->tileJob->state == UNPACK_DONE)
    {
        /* a sprite with a tile map is not drawn until the map is made */
        if (sprite->tileMap != NULL)
        {
            if (*sprite->tileMap != TILE_MAP_FILLED)
                return node;

            sprite->vramSize = 0;
        }
        else
        {
            /* the tiles are sent to VRAM at the next vertical blank, once */
            if (sprite->tilesReady != 0)
            {
                if (sprite->tilesReady == 1)
                {
                    dma_copy_or_queue(sprite->tiles, OBJ_TILES(0) + sprite->vramOffset,
                                      sprite->sizeFixed ? sprite->vramSize : sprite->tileCount * 32, 32,
                                      DMA_NEXT_VBLANK);
                }

                sprite->tilesReady--;
            }

            if (sprite->tileMap != NULL)
                sprite->vramSize = 0;
        }

        /* a hidden sprite draws no parts */
        if (!sprite->hidden)
        {
            s32 slot;
            s32 i;
            u8 *tiles;

            /* the affine matrix for each mirroring, or NO_MATRIX */
            s8 slots[4];

            /* the palettes go to the OBJ palettes the sprite uses */
            if (sprite->palReady != 0)
            {
                if (sprite->palReady == 1)
                {
                    s32 bit = 0;
                    s32 mask = sprite->palMask;

                    for (u32 j = 0; j < sprite->paletteCount; j++)
                    {
                        while (!(mask & 1))
                        {
                            bit++;
                            mask >>= 1;
                        }

                        CpuCopy32(sprite->palettes + j * 16, OBJ_PALETTE(bit), PALETTE_SIZE);
                        gSys.objPalDirty |= 1 << bit;
                        bit++;
                        mask >>= 1;
                    }
                }

                sprite->palReady--;
            }

            /* the affine matrices start at the sprite's slot */
            slot = sprite->affineSlot;
            sprite->affineCount = 0;

            /* with a tile map the tile numbers come from the map of this cell */
            if (sprite->tileMap != NULL)
                tiles = sprite->tileMap + (sprite->cell * sprite->maxParts + 1);
            else
                tiles = NULL;

            /* the cell: first its affine matrices (if any), then its parts */
            u8 *cur = sprite->cellData;
            s32 count = *cur++;

            /* the top bit of the count says that the cell has affine matrices */
            if (count & CELL_HAS_AFFINE)
            {
                count &= CELL_COUNT_MASK;

                /* a sprite that shares its matrices with another sprite skips them */
                if (!sprite->sharesAffine)
                {
                    s16 *oam = (s16 *)&gSys.oam[gSys.oamBank][slot * 4].attr3;

                    for (i = 0; i < count; i++, cur += AFFINE_SIZE)
                    {
                        GfxAffineSrc partAffine;
                        s16 scale;
                        s16 value = cur[AFFINE_SCALE_X] | (cur[AFFINE_SCALE_X + 1] << 8);

                        /* the matrix of each part: its scale, turned by the flips, and the rotation */
                        scale = DIV(Q8(1.0) * 256 * 256, sprite->scaleX * value);
                        if (sprite->flipX)
                            scale = -scale;

                        partAffine.sx = scale;
                        value = cur[AFFINE_SCALE_Y] | (cur[AFFINE_SCALE_Y + 1] << 8);
                        scale = DIV(Q8(1.0) * 256 * 256, sprite->scaleY * value);

                        if (sprite->flipY)
                            scale = -scale;
                        partAffine.sy = scale;
                        value = cur[AFFINE_ROTATION] | (cur[AFFINE_ROTATION + 1] << 8);

                        if (sprite->flipX)
                            value = -value;
                        if (sprite->flipY)
                            value = -value;
                        partAffine.theta = sprite->rotation - value;

                        /* Writes an affine matrix to OAM, stretched like the sprite. */
                        s16 shrink;
                        obj_affine_set(&partAffine, oam, 1, 8);

                        /* the sprite's stretch is put into the matrix, in x and y */
                        shrink = sprite->stretchX;
                        if (shrink != 0x100)
                        {
                            oam[0] = DIV(oam[0] << 8, shrink);
                            oam[8] = DIV(oam[8] << 8, shrink);
                        }

                        shrink = sprite->stretchY;
                        if (shrink != 0x100)
                        {
                            oam[4] = DIV(oam[4] << 8, shrink);
                            oam[12] = DIV(oam[12] << 8, shrink);
                        }

                        oam += 16;
                        slot++;
                        sprite->affineCount++;
                    }
                }
                else
                {
                    /* the matrices are the sharing sprite's: only the count is skipped */
                    cur += count * AFFINE_SIZE;
                    slot += count;
                    sprite->affineCount += count;
                }

                count = *cur++;
            }

            /* the format of the parts decides how they are drawn */
            u8 format = *cur++;
            parts = cur;
            *(s32 *)slots = -1; /* NO_MATRIX for all four */

            /* the parts go into the OAM nodes, by the format's routine */
            sprite->oamNodes = node;
            node = gDrawPartsRoutines[format](node, sprite, &parts, count, tiles, slots, slot, drawn);
            cur = parts;

            /* the matrices of the sprite are written into the OAM matrix slots */
            if (!sprite->sharesAffine)
            {
                s16 *matrices = (s16 *)&gSys.oam[gSys.oamBank][0].attr3;

                /* each mirroring of the sprite that has a matrix gets one */
                for (i = 0; i < 4; i++)
                {
                    s16 scale;

                    if (slots[i] == NO_MATRIX)
                        continue;

                    s16 *oam = matrices + slots[i] * 16;
                    scale = sprite->scaleX;
                    if (scale != Q8(1.0))
                        scale = DIV(Q8(1.0) * 256, scale);
                    if ((i & 1) == 1)
                        scale = -scale;

                    spriteAffine.sx = scale;
                    scale = sprite->scaleY;
                    if (scale != Q8(1.0))
                        scale = DIV(Q8(1.0) * 256, scale);
                    if (i & 2)
                        scale = -scale;

                    spriteAffine.sy = scale;
                    spriteAffine.theta = sprite->rotation;

                    /* Writes an affine matrix to OAM, stretched like the sprite. */
                    s16 shrink;
                    obj_affine_set(&spriteAffine, oam, 1, 8);

                    shrink = sprite->stretchX;
                    if (shrink != 0x100)
                    {
                        oam[0] = DIV(oam[0] << 8, shrink);
                        oam[8] = DIV(oam[8] << 8, shrink);
                    }

                    shrink = sprite->stretchY;
                    if (shrink != 0x100)
                    {
                        oam[4] = DIV(oam[4] << 8, shrink);
                        oam[12] = DIV(oam[12] << 8, shrink);
                    }
                }
            }

            /* the cell's tile runs go to VRAM, from this frame's list or the last one */
            if (tiles != NULL)
            {
                u8 *list = gSys.oamSwap ? sprite->dmaList : cur;
                u32 size = 0;
                u32 noDma = sprite->sharesTiles;

                if (list != NULL)
                {
                    s32 runCount = *list++;
                    u32 vram = sprite->vramOffset;

                    for (i = 0; i < runCount; i++, list += 3)
                    {
                        s32 tile = list[0] | ((list[1] & 3) << 8);
                        s32 len = list[2] * 32;

                        /* a sprite that shares its tiles with another one copies none */
                        if (!noDma)
                        {
                            dma_copy_or_queue(sprite->tiles + tile * TILE_SIZE_4BPP, OBJ_TILES(0) + vram, len,
                                              32, DMA_NEXT_VBLANK);
                        }

                        vram += len;
                        size += len;
                    }
                }

                /* the size in VRAM, and the list for the next frame */
                sprite->vramSize = size;
                sprite->dmaList = gSys.oamSwap ? cur : NULL;
            }
        }
    }

    return node;
}

/* ==========================================================================
 * Unpacking the tiles and palettes of sprites
 * ========================================================================== */

/* The sprite's packed tiles are to be unpacked. */
void sprite_init_unpack_job(Sprite *src)
{
    UnpackJob *job = src->tileJob;

    job->state = UNPACK_PENDING;
    job->src = src->packedTiles;
    job->dst = src->tiles;
    job->onDone = NULL;
}

/* The palettes in the sprite's palMask, as attribute 2 has them */
static void list_palettes(u16 *palettes, Sprite *obj)
{
    s32 i = 0;
    s32 mask = obj->palMask;

    while (mask != 0)
    {
        if (mask & 1)
        {
            *palettes = i << 12;
            palettes++;
        }

        i++;
        mask >>= 1;
    }
}

/* ==========================================================================
 * Drawing the parts: the six formats
 * ========================================================================== */

/* Draws parts of format 0 (see PartFormat0). */
OamNode *draw_parts_format0(OamNode *node, Sprite *obj, void **cells, s32 count, u8 *tiles, s8 *matrices,
                            u32 nextMatrix, u8 *drawn)
{
    u16 palettes[16];
    u8 priorities[4];
    s32 mode;
    PartFormat0 *part;
    s32 i;
    s32 w, h, dx, dy;
    const u8 *size;

    /* the palettes the sprite uses, in its palette order */
    list_palettes(palettes, obj);

    /* the mode: turned or enlarged sprites use matrices, with double size */
    if ((obj->rotation != 0 && !obj->noDoubleSize) || obj->scaleX > Q8(1.0) || obj->scaleY > Q8(1.0) ||
        obj->stretchX > Q8(1.0) || obj->stretchY > Q8(1.0))
        mode = AFFINE_DOUBLE;
    else if (obj->scaleX != Q8(1.0) || obj->scaleY != Q8(1.0))
        mode = AFFINE_ON;
    else
        mode = obj->stretchX != obj->scaleX || obj->stretchY != obj->scaleY;

    /* the four priorities the parts can choose from */
    priorities[0] = obj->prio0;
    priorities[1] = obj->prio1;
    priorities[2] = obj->prio2;
    priorities[3] = obj->prio3;

    part = *cells;
    for (i = 0; i < count; i++, part++)
    {
        s32 partMode = part->attr0High & 3;
        s32 affine = AFFINE_DOUBLE;

        /* a part with its own mode keeps it, unless the whole sprite is double size */
        if (mode != AFFINE_DOUBLE)
        {
            affine = mode;
            if (partMode != AFFINE_OFF)
                affine = partMode;
        }

        /* the size of the part, from its shape and size bits */
        size = gOamSizeTable + ((part->attr0High >> 6) * 8 + (part->attr1High >> 6) * 2);
        w = size[0];
        h = size[1];
        dx = part->x;

        /* a sign bit makes the offset negative */
        if (part->attr1High & 1)
            dx |= ~0xFF;

        dy = part->y;

        /* a double-size part moves by half its size, so it stays in place when doubled */
        if (partMode == AFFINE_DOUBLE)
        {
            dx += w / 2;
            dy += h / 2;
        }

        /* the sprite's zoom moves and scales the part, around the middle */
        if (obj->scaleX != Q8(1.0))
        {
            w <<= 8;
            dx *= obj->scaleX;
            dx -= (w - w * obj->scaleX / 256) / 2;
            dx /= 256;
            w /= 256;
        }

        if (obj->flipX)
            dx = -dx - w;

        if (obj->scaleY != Q8(1.0))
        {
            h <<= 8;
            dy *= obj->scaleY;
            dy -= (h - h * obj->scaleY / 256) / 2;
            dy /= 256;
            h /= 256;
        }

        if (obj->flipY)
            dy = -dy - h;

        /* Turns a part's offset around the origin of its sprite. */
        s16 turn = obj->rotation;
        if (turn != 0)
        {
            s32 halfW = w / 2;
            s32 halfH = h / 2;
            u8 step = turn >> 8;
            s32 centerX = dx + halfW;
            s32 centerY = dy + halfH;
            dx = (centerX * gCosineTable[step] + centerY * gSineTable[step]) / SINE_ONE - halfW;
            dy = (-centerX * gSineTable[step] + centerY * gCosineTable[step]) / SINE_ONE - halfH;
        }

        /* stretching moves the parts with the stretch of the sprite */
        if (obj->stretchX != Q8(1.0) || obj->stretchY != Q8(1.0))
        {
            s32 stretch = obj->stretchX;

            dx = dx * stretch / 256;
            dx -= (w - w * stretch / 256) / 2;
            s32 stretchV = obj->stretchY;
            dy = dy * stretchV / 256;
            dy -= (h - h * stretchV / 256) / 2;
        }

        /* double size: the box is twice as big, around the same middle */
        if (affine == AFFINE_DOUBLE)
        {
            dx -= w / 2;
            dy -= h / 2;
            w <<= 1;
            h <<= 1;
        }

        /* the sprite's own position is added */
        dx += obj->x;
        dy += obj->y;

        /* only parts that are at least partly on the screen are drawn */
        if (dx >= -w && dx <= SCREEN_WIDTH - 1 && dy >= -h && dy <= SCREEN_HEIGHT - 1)
        {
            s32 tile;
            s32 attr0;
            s32 mirror;
            s32 prioBits = priorities[(part->attr2High >> 2) & 3] << 10;

            /* the sort key: priority, depth, then the order of the parts */
            node->key = (prioBits << 20) | (obj->depth << 14) | (*drawn << 7) | i;
            (*drawn)++;

            /* a part that takes the sprite's matrix gets a matrix slot for its mirroring, once */
            if (affine != AFFINE_OFF && partMode == AFFINE_OFF)
            {
                mirror = ((part->attr1High >> 4) & 3) ^ (obj->flipX | (obj->flipY << 1));
                if (matrices[mirror] == NO_MATRIX)
                {
                    matrices[mirror] = nextMatrix;
                    nextMatrix++;
                    obj->affineCount++;
                }
            }

            /* the OBJ entry: shape, mode and y, then size, x, tile and palette */
            node->attr3 = 0;
            OamNode *oam = node;

            /* the OBJ mode is the sprite's if it has one, else the part's */
            if (obj->objMode != 0)
                attr0 = obj->objMode << 10;
            else
                attr0 = (part->attr0High & 0xC) << 8;

            attr0 |= (((part->attr0High & 0xF0) | affine) << 8) | (obj->mosaic << 12);
            attr0 |= dy & 0xFF;
            oam->attr0 = attr0;

            /* a turned or zoomed part uses its matrix; the others are mirrored by flip bits */
            if (affine != AFFINE_OFF)
            {
                s32 sizeBits = (part->attr1High & 0xC0) << 8;
                s32 xBits = OAM_X(dx);
                s32 matrixBits;

                if (partMode == AFFINE_OFF)
                    matrixBits = matrices[mirror] << 9;
                else
                    matrixBits = (obj->affineSlot + ((part->attr1High & 0x3E) >> 1)) << 9;

                oam->attr1 = matrixBits | sizeBits | xBits;
            }
            else
            {
                oam->attr1 = (((part->attr1High & 0xC0) | ((part->attr1High & 0x10) ^ (obj->flipX << 4)) |
                               ((part->attr1High & 0x20) ^ (obj->flipY << 5)))
                              << 8) |
                             OAM_X(dx);
            }

            s32 palette = part->attr2High >> 4;

            /* the tile: the part's own, or the next one of the sprite's tile list */
            if (tiles == NULL)
                tile = part->tile | ((part->attr2High & 3) << 8);
            else
                tile = *tiles;

            oam->attr2 = prioBits | palettes[palette] | ((obj->vramOffset >> 5) + tile);
            node = node->next;
        }

        /* the tile list moves on to the next part */
        if (tiles != NULL)
            tiles++;
    }

    *cells = part;
    return node;
}

/* Draws parts of format 1: smaller, and the sprite decides on the OBJ mode and the mosaic. */
OamNode *draw_parts_format1(OamNode *node, Sprite *obj, void **cells, s32 count, u8 *tiles, s8 *matrices,
                            u32 nextMatrix, u8 *drawn)
{
    u16 palettes[16];
    s32 mode;
    PartFormat1 *part;
    s32 i;
    s32 partMode;
    s32 w, h, dx, dy;

    list_palettes(palettes, obj);

    if ((obj->rotation != 0 && !obj->noDoubleSize) || obj->scaleX > Q8(1.0) || obj->scaleY > Q8(1.0) ||
        obj->stretchX > Q8(1.0) || obj->stretchY > Q8(1.0))
        mode = AFFINE_DOUBLE;
    else if (obj->scaleX != Q8(1.0) || obj->scaleY != Q8(1.0))
        mode = AFFINE_ON;
    else
        mode = obj->stretchX != obj->scaleX || obj->stretchY != obj->scaleY;

    part = *cells;
    for (i = 0; i < count; i++, part++)
    {
        s32 affine;

        /* the part's own mode, in its flags */
        partMode = (part->flags >> 2) & 3;

        if (mode == AFFINE_DOUBLE)
            affine = AFFINE_DOUBLE;
        else if (partMode != AFFINE_OFF)
            affine = partMode;
        else
            affine = mode;

        /* the size of the part, from its size bits */
        const u8 *size = gOamSizeTable + (part->flags >> 4) * 2;
        w = size[0];
        h = size[1];
        dx = part->dx;
        dy = part->dy;

        /* a double-size part moves by half its size, as in format 0 */
        if (partMode == AFFINE_DOUBLE)
        {
            dx += w / 2;
            dy += h / 2;
        }

        if (obj->scaleX != Q8(1.0))
        {
            w <<= 8;
            dx *= obj->scaleX;
            dx -= (w - w * obj->scaleX / 256) / 2;
            dx /= 256;
            w /= 256;
        }

        if (obj->flipX)
            dx = -dx - w;

        if (obj->scaleY != Q8(1.0))
        {
            h <<= 8;
            dy *= obj->scaleY;
            dy -= (h - h * obj->scaleY / 256) / 2;
            dy /= 256;
            h /= 256;
        }

        if (obj->flipY)
            dy = -dy - h;

        /* Turns a part's offset around the origin of its sprite. */
        s16 turn = obj->rotation;
        if (turn != 0)
        {
            s32 halfW = w / 2;
            s32 halfH = h / 2;
            u8 step = turn >> 8;
            s32 centerX = dx + halfW;
            s32 centerY = dy + halfH;
            dx = (centerX * gCosineTable[step] + centerY * gSineTable[step]) / SINE_ONE - halfW;
            dy = (-centerX * gSineTable[step] + centerY * gCosineTable[step]) / SINE_ONE - halfH;
        }

        if (obj->stretchX != Q8(1.0) || obj->stretchY != Q8(1.0))
        {
            s32 stretch = obj->stretchX;

            dx = dx * stretch / 256;
            dx -= (w - w * stretch / 256) / 2;
            s32 stretchV = obj->stretchY;
            dy = dy * stretchV / 256;
            dy -= (h - h * stretchV / 256) / 2;
        }

        if (affine == AFFINE_DOUBLE)
        {
            dx -= w / 2;
            dy -= h / 2;
            w <<= 1;
            h <<= 1;
        }

        dx += obj->x;
        dy += obj->y;
        if (dx >= -w && dx <= SCREEN_WIDTH - 1 && dy >= -h && dy <= SCREEN_HEIGHT - 1)
        {
            s32 tile;
            s32 prio;
            s32 mirror;

            /* the part's priority bit picks one of the two priorities */
            if ((part->flags >> 1) & 1)
                prio = obj->prio1 << 10;
            else
                prio = obj->prio0 << 10;

            /* the sort key: priority, depth, then the order of the parts */
            node->key = (prio << 20) | (obj->depth << 14) | (*drawn << 7) | i;
            (*drawn)++;

            /* a part that takes the sprite's matrix gets a matrix slot for its mirroring, once */
            if (affine != AFFINE_OFF && partMode == AFFINE_OFF)
            {
                mirror = ((part->form >> 2) & 3) ^ (obj->flipX | (obj->flipY << 1));
                if (matrices[mirror] == NO_MATRIX)
                {
                    matrices[mirror] = nextMatrix;
                    nextMatrix++;
                    obj->affineCount++;
                }
            }

            node->attr3 = 0;
            OamNode *oam = node;
            oam->attr0 = (((u16 *)obj)[8] & 0x3C00) | ((part->flags & 0xC0) << 8) | (affine << 8) | OAM_Y(dy);

            /* turned parts get a matrix; the others are flipped */
            if (affine != AFFINE_OFF)
            {
                s32 sizeBits = (part->flags & 0x30) << 10;
                s32 xBits = OAM_X(dx);
                s32 matrix;

                if (partMode == AFFINE_OFF)
                    matrix = matrices[mirror];
                else
                    matrix = obj->affineSlot + (part->form & 0xF);

                oam->attr1 = OAM_MATRIX(matrix) | sizeBits | xBits;
            }
            else
            {
                s32 sizeBits = part->flags & 0x30;
                s32 flipBits = (part->form & 4) ^ (obj->flipX << 2);

                flipBits |= (part->form & 8) ^ (obj->flipY << 3);
                node->attr1 = ((sizeBits | flipBits) << 10) | OAM_X(dx);
            }

            s32 palette = part->form >> 4;

            /* the tile: the part's own, or from the sprite's tile list */
            if (tiles == NULL)
                tile = part->tile | ((part->flags & 1) << 8);
            else
                tile = *tiles;

            oam->attr2 = prio | palettes[palette] | ((obj->vramOffset >> 5) + tile);
            node = node->next;
        }

        if (tiles != NULL)
            tiles++;
    }

    *cells = part;
    return node;
}

/* Draws parts of format 2: no matrices of their own, and only the first of the priorities. */
OamNode *draw_parts_format2(OamNode *node, Sprite *obj, void **cells, s32 count, u8 *tiles, s8 *matrices,
                            u32 nextMatrix, u8 *drawn)
{
    u16 palettes[16];
    s32 mode;
    s32 prio;
    PartFormat2 *part;
    s32 i;
    s32 w, h, dx, dy;

    list_palettes(palettes, obj);

    if ((obj->rotation != 0 && !obj->noDoubleSize) || obj->scaleX > Q8(1.0) || obj->scaleY > Q8(1.0) ||
        obj->stretchX > Q8(1.0) || obj->stretchY > Q8(1.0))
    {
        mode = AFFINE_DOUBLE;
    }
    else
    {
        mode = AFFINE_ON;
        if (obj->rotation == 0 && obj->scaleX == Q8(1.0) && obj->scaleY == Q8(1.0))
            mode = obj->stretchX != obj->scaleX || obj->stretchY != obj->scaleY;
    }

    /* format 2 has one priority for all its parts */
    prio = obj->prio0 << 10;

    part = *cells;
    for (i = 0; i < count; i++, part++)
    {
        u8 flags = part->flags;
        const u8 *size = gOamSizeTable + (flags >> 4) * 2;

        w = size[0];
        h = size[1];
        dx = part->dx;
        dy = part->dy;

        if (obj->scaleX != Q8(1.0))
        {
            w <<= 8;
            dx *= obj->scaleX;
            dx -= (w - w * obj->scaleX / 256) / 2;
            dx /= 256;
            w /= 256;
        }

        if (obj->flipX)
            dx = -dx - w;

        if (obj->scaleY != Q8(1.0))
        {
            h <<= 8;
            dy *= obj->scaleY;
            dy -= (h - h * obj->scaleY / 256) / 2;
            dy /= 256;
            h /= 256;
        }

        if (obj->flipY)
            dy = -dy - h;

        /* Turns a part's offset around the origin of its sprite. */
        s16 turn = obj->rotation;
        if (turn != 0)
        {
            s32 halfW = w / 2;
            s32 halfH = h / 2;
            u8 step = turn >> 8;
            s32 centerX = dx + halfW;
            s32 centerY = dy + halfH;
            dx = (centerX * gCosineTable[step] + centerY * gSineTable[step]) / SINE_ONE - halfW;
            dy = (-centerX * gSineTable[step] + centerY * gCosineTable[step]) / SINE_ONE - halfH;
        }

        if (obj->stretchX != Q8(1.0) || obj->stretchY != Q8(1.0))
        {
            s32 stretch = obj->stretchX;

            dx = dx * stretch / 256;
            dx -= (w - w * stretch / 256) / 2;
            s32 stretchV = obj->stretchY;
            dy = dy * stretchV / 256;
            dy -= (h - h * stretchV / 256) / 2;
        }

        if (mode == AFFINE_DOUBLE)
        {
            dx -= w / 2;
            dy -= h / 2;
            w <<= 1;
            h <<= 1;
        }

        dx += obj->x;
        dy += obj->y;
        if (dx >= -w && dx <= SCREEN_WIDTH - 1 && dy >= -h && dy <= SCREEN_HEIGHT - 1)
        {
            s32 tile;
            s32 mirror;

            /* the sort key: the one priority, depth, then the order of the parts */
            node->key = (prio << 20) | (obj->depth << 14) | (*drawn << 7) | i;
            (*drawn)++;

            /* with matrices, the part gets a matrix slot for its mirroring, once */
            if (mode != AFFINE_OFF)
            {
                u8 form = flags >> 2;

                mirror = (form & 3) ^ (obj->flipX | (obj->flipY << 1));
                if (matrices[mirror] == NO_MATRIX)
                {
                    matrices[mirror] = nextMatrix;
                    nextMatrix++;
                    obj->affineCount++;
                }
            }

            node->attr3 = 0;
            OamNode *oam = node;
            s32 attr0 = (((u16 *)obj)[8] & 0x3C00) | ((flags & 0xC0) << 8) | (mode << 8) | OAM_Y(dy);
            oam->attr0 = attr0;

            /* the matrix, or the flips, go into attr1 */
            if (mode != AFFINE_OFF)
            {
                s32 bits = ((flags & 0x30) << 10) | (matrices[mirror] << 9);

                node->attr1 = bits | OAM_X(dx);
            }
            else
            {
                s32 bits = ((flags & 0x3C) ^ ((obj->flipX << 2) | (obj->flipY << 3))) << 10;

                node->attr1 = bits | OAM_X(dx);
            }

            /* the palette of format 2 is the low bits of its flags */
            s32 palette = flags & 3;

            if (tiles == NULL)
                tile = part->tile;
            else
                tile = *tiles;

            oam->attr2 = prio | palettes[palette] | ((obj->vramOffset >> 5) + tile);
            node = node->next;
        }

        if (tiles != NULL)
            tiles++;
    }

    *cells = part;
    return node;
}

/* Draws parts of format 3: format 2 with a choice of priority instead of the palette. */
OamNode *draw_parts_format3(OamNode *node, Sprite *obj, void **cells, s32 count, u8 *tiles, s8 *matrices,
                            u32 nextMatrix, u8 *drawn)
{
    s32 palette;
    s32 mode;
    s32 prio;
    PartFormat2 *part;
    s32 w, h, dx, dy;

    palette = 0;

    /* the number of the first palette the sprite uses: the lowest bit of palMask */
    s32 mask = obj->palMask;
    while (!(mask & 1))
    {
        palette++;
        mask >>= 1;
    }

    /* the palette goes into bits 12 to 15 of the tile attribute */
    palette <<= 12;

    if ((obj->rotation != 0 && !obj->noDoubleSize) || obj->scaleX > Q8(1.0) || obj->scaleY > Q8(1.0) ||
        obj->stretchX > Q8(1.0) || obj->stretchY > Q8(1.0))
    {
        mode = AFFINE_DOUBLE;
    }
    else
    {
        mode = AFFINE_ON;
        if (obj->rotation == 0 && obj->scaleX == Q8(1.0) && obj->scaleY == Q8(1.0))
            mode = obj->stretchX != obj->scaleX || obj->stretchY != obj->scaleY;
    }

    part = *cells;
    for (s32 i = 0; i < count; i++, part++)
    {
        u32 flags = part->flags;
        const u8 *size = gOamSizeTable + (flags >> 4) * 2;

        w = size[0];
        h = size[1];
        dx = part->dx;
        dy = part->dy;

        if (obj->scaleX != Q8(1.0))
        {
            w <<= 8;
            dx *= obj->scaleX;
            dx -= (w - w * obj->scaleX / 256) / 2;
            dx /= 256;
            w /= 256;
        }

        if (obj->flipX)
            dx = -dx - w;

        if (obj->scaleY != Q8(1.0))
        {
            h <<= 8;
            dy *= obj->scaleY;
            dy -= (h - h * obj->scaleY / 256) / 2;
            dy /= 256;
            h /= 256;
        }

        if (obj->flipY)
            dy = -dy - h;

        /* Turns a part's offset around the origin of its sprite. */
        s16 turn = obj->rotation;
        if (turn != 0)
        {
            s32 halfW = w / 2;
            s32 halfH = h / 2;
            u8 step = turn >> 8;
            s32 centerX = dx + halfW;
            s32 centerY = dy + halfH;
            dx = (centerX * gCosineTable[step] + centerY * gSineTable[step]) / SINE_ONE - halfW;
            dy = (-centerX * gSineTable[step] + centerY * gCosineTable[step]) / SINE_ONE - halfH;
        }

        if (obj->stretchX != Q8(1.0) || obj->stretchY != Q8(1.0))
        {
            s32 stretch = obj->stretchX;

            dx = dx * stretch / 256;
            dx -= (w - w * stretch / 256) / 2;
            s32 stretchV = obj->stretchY;
            dy = dy * stretchV / 256;
            dy -= (h - h * stretchV / 256) / 2;
        }

        if (mode == AFFINE_DOUBLE)
        {
            dx -= w / 2;
            dy -= h / 2;
            w <<= 1;
            h <<= 1;
        }

        dx += obj->x;
        dy += obj->y;
        if (dx >= -w && dx <= SCREEN_WIDTH - 1 && dy >= -h && dy <= SCREEN_HEIGHT - 1)
        {
            s32 tile;
            s32 mirror;

            if ((flags >> 1) & 1)
                prio = obj->prio1 << 10;
            else
                prio = obj->prio0 << 10;

            node->key = (prio << 20) | (obj->depth << 14) | (*drawn << 7) | i;
            (*drawn)++;

            if (mode != AFFINE_OFF)
            {
                u8 form = flags >> 2;

                mirror = (form & 3) ^ (obj->flipX | (obj->flipY << 1));
                if (matrices[mirror] == NO_MATRIX)
                {
                    matrices[mirror] = nextMatrix;
                    nextMatrix++;
                    obj->affineCount++;
                }
            }

            node->attr3 = 0;
            OamNode *oam = node;
            s32 attr0 = (((u16 *)obj)[8] & 0x3C00) | ((flags & 0xC0) << 8) | (mode << 8) | OAM_Y(dy);
            oam->attr0 = attr0;

            if (mode != AFFINE_OFF)
            {
                s32 bits = ((flags & 0x30) << 10) | (matrices[mirror] << 9);

                node->attr1 = bits | OAM_X(dx);
            }
            else
            {
                s32 bits = ((flags & 0x3C) ^ ((obj->flipX << 2) | (obj->flipY << 3))) << 10;

                node->attr1 = bits | OAM_X(dx);
            }

            if (tiles == NULL)
                tile = part->tile | ((flags & 1) << 8);
            else
                tile = *tiles;

            oam->attr2 = prio | palette | ((obj->vramOffset >> 5) + tile);
            node = node->next;
        }

        if (tiles != NULL)
            tiles++;
    }

    *cells = part;
    return node;
}

/* Draws parts of format 4: small offsets, one palette, only mirrored left-right. */
OamNode *draw_parts_format4(OamNode *node, Sprite *obj, void **cells, s32 count, u8 *tiles, s8 *matrices,
                            u32 nextMatrix, u8 *drawn)
{
    s32 palette;
    s32 mode;
    s32 prio;
    PartFormat4 *part;
    s32 w, h, dx, dy;

    palette = 0;

    /* format 4 has one palette: the first one the sprite uses */
    s32 mask = obj->palMask;
    while (!(mask & 1))
    {
        palette++;
        mask >>= 1;
    }

    palette <<= 12;

    if ((obj->rotation != 0 && !obj->noDoubleSize) || obj->scaleX > Q8(1.0) || obj->scaleY > Q8(1.0) ||
        obj->stretchX > Q8(1.0) || obj->stretchY > Q8(1.0))
    {
        mode = AFFINE_DOUBLE;
    }
    else
    {
        mode = AFFINE_ON;
        if (obj->rotation == 0 && obj->scaleX == Q8(1.0) && obj->scaleY == Q8(1.0))
            mode = obj->stretchX != obj->scaleX || obj->stretchY != obj->scaleY;
    }

    prio = obj->prio0 << 10;
    part = *cells;
    s32 offsetSign = 0x20;

    for (s32 i = 0; i < count; i++, part++)
    {
        /* the top two bits of x and y choose the size; the rest is the offset */
        u8 x = part->x;
        u8 y = part->y;
        u8 tileBits = part->tile;
        const u8 *size = gOamSizeTable + ((x >> 6) * 8 + (y >> 6) * 2);

        w = size[0];
        h = size[1];

        /* the offset is 6 bits, and negative when its sign bit is set */
        dx = x & 0x3F;
        if (dx & offsetSign)
            dx |= ~0x3F;

        dy = y & 0x3F;
        if (dy & offsetSign)
            dy |= ~0x3F;

        if (obj->scaleX != Q8(1.0))
        {
            w <<= 8;
            dx *= obj->scaleX;
            dx -= (w - w * obj->scaleX / 256) / 2;
            dx /= 256;
            w /= 256;
        }

        if (obj->flipX)
            dx = -dx - w;

        if (obj->scaleY != Q8(1.0))
        {
            h <<= 8;
            dy *= obj->scaleY;
            dy -= (h - h * obj->scaleY / 256) / 2;
            dy /= 256;
            h /= 256;
        }

        if (obj->flipY)
            dy = -dy - h;

        /* Turns a part's offset around the origin of its sprite. */
        s16 turn = obj->rotation;
        if (turn != 0)
        {
            s32 halfW = w / 2;
            s32 halfH = h / 2;
            u8 step = turn >> 8;
            s32 centerX = dx + halfW;
            s32 centerY = dy + halfH;
            dx = (centerX * gCosineTable[step] + centerY * gSineTable[step]) / SINE_ONE - halfW;
            dy = (-centerX * gSineTable[step] + centerY * gCosineTable[step]) / SINE_ONE - halfH;
        }

        if (obj->stretchX != Q8(1.0) || obj->stretchY != Q8(1.0))
        {
            s32 stretch = obj->stretchX;

            dx = dx * stretch / 256;
            dx -= (w - w * stretch / 256) / 2;
            s32 stretchV = obj->stretchY;
            dy = dy * stretchV / 256;
            dy -= (h - h * stretchV / 256) / 2;
        }

        if (mode == AFFINE_DOUBLE)
        {
            dx -= w / 2;
            dy -= h / 2;
            w <<= 1;
            h <<= 1;
        }

        dx += obj->x;
        dy += obj->y;
        if (dx >= -w && dx <= SCREEN_WIDTH - 1 && dy >= -h && dy <= SCREEN_HEIGHT - 1)
        {
            s32 tile;

            /* the sort key; the mirroring comes from the top bit of the tile */
            node->key = (prio << 20) | (obj->depth << 14) | (*drawn << 7) | i;
            (*drawn)++;
            u32 mirror = (tileBits >> 7) ^ (obj->flipX | (obj->flipY << 1));

            if (mode != AFFINE_OFF)
            {
                if (matrices[mirror] == NO_MATRIX)
                {
                    matrices[mirror] = nextMatrix;
                    nextMatrix++;
                    obj->affineCount++;
                }
            }

            node->attr3 = 0;
            OamNode *oam = node;
            oam->attr0 = (((u16 *)obj)[8] & 0x3C00) | ((x & 0xC0) << 8) | (mode << 8) | OAM_Y(dy);

            /* the mirroring is a matrix, or flip bits, as in format 0 */
            if (mode != AFFINE_OFF)
                node->attr1 = ((y & 0xC0) << 8) | OAM_MATRIX(matrices[mirror]) | OAM_X(dx);
            else
                node->attr1 = ((y & 0xC0) << 8) | (mirror << 12) | OAM_X(dx);

            if (tiles == NULL)
                tile = tileBits & PART4_TILE_MASK;
            else
                tile = *tiles;

            oam->attr2 = palette | prio | ((obj->vramOffset >> 5) + tile);
            node = node->next;
        }

        if (tiles != NULL)
            tiles++;
    }

    *cells = part;
    return node;
}

/* Draws parts of format 5: format 4 with 256 tiles instead of the mirroring. */
OamNode *draw_parts_format5(OamNode *node, Sprite *obj, void **cells, s32 count, u8 *tiles, s8 *matrices,
                            u32 nextMatrix, u8 *drawn)
{
    s32 palette;
    s32 mode;
    s32 prio;
    PartFormat4 *part;
    s32 w, h, dx, dy;

    palette = 0;

    s32 mask = obj->palMask;
    while (!(mask & 1))
    {
        palette++;
        mask >>= 1;
    }

    palette <<= 12;

    if ((obj->rotation != 0 && !obj->noDoubleSize) || obj->scaleX > Q8(1.0) || obj->scaleY > Q8(1.0) ||
        obj->stretchX > Q8(1.0) || obj->stretchY > Q8(1.0))
    {
        mode = AFFINE_DOUBLE;
    }
    else
    {
        mode = AFFINE_ON;
        if (obj->rotation == 0 && obj->scaleX == Q8(1.0) && obj->scaleY == Q8(1.0))
            mode = obj->stretchX != obj->scaleX || obj->stretchY != obj->scaleY;
    }

    prio = obj->prio0 << 10;
    part = *cells;
    s32 offsetSign = 0x20;

    for (s32 i = 0; i < count; i++, part++)
    {
        u8 x = part->x;
        u8 y = part->y;
        u8 tileBits = part->tile;
        const u8 *size = gOamSizeTable + ((x >> 6) * 8 + (y >> 6) * 2);

        w = size[0];
        h = size[1];
        dx = x & 0x3F;
        if (dx & offsetSign)
            dx |= ~0x3F;

        dy = y & 0x3F;
        if (dy & offsetSign)
            dy |= ~0x3F;

        if (obj->scaleX != Q8(1.0))
        {
            w <<= 8;
            dx *= obj->scaleX;
            dx -= (w - w * obj->scaleX / 256) / 2;
            dx /= 256;
            w /= 256;
        }

        if (obj->flipX)
            dx = -dx - w;

        if (obj->scaleY != Q8(1.0))
        {
            h <<= 8;
            dy *= obj->scaleY;
            dy -= (h - h * obj->scaleY / 256) / 2;
            dy /= 256;
            h /= 256;
        }

        if (obj->flipY)
            dy = -dy - h;

        /* Turns a part's offset around the origin of its sprite. */
        s16 turn = obj->rotation;
        if (turn != 0)
        {
            s32 halfW = w / 2;
            s32 halfH = h / 2;
            u8 step = turn >> 8;
            s32 centerX = dx + halfW;
            s32 centerY = dy + halfH;
            dx = (centerX * gCosineTable[step] + centerY * gSineTable[step]) / SINE_ONE - halfW;
            dy = (-centerX * gSineTable[step] + centerY * gCosineTable[step]) / SINE_ONE - halfH;
        }

        if (obj->stretchX != Q8(1.0) || obj->stretchY != Q8(1.0))
        {
            s32 stretch = obj->stretchX;

            dx = dx * stretch / 256;
            dx -= (w - w * stretch / 256) / 2;
            s32 stretchV = obj->stretchY;
            dy = dy * stretchV / 256;
            dy -= (h - h * stretchV / 256) / 2;
        }

        if (mode == AFFINE_DOUBLE)
        {
            dx -= w / 2;
            dy -= h / 2;
            w <<= 1;
            h <<= 1;
        }

        dx += obj->x;
        dy += obj->y;
        if (dx >= -w && dx <= SCREEN_WIDTH - 1 && dy >= -h && dy <= SCREEN_HEIGHT - 1)
        {
            s32 tile;

            /* the sort key; here the mirroring comes from the sprite's flips only */
            node->key = (prio << 20) | (obj->depth << 14) | (*drawn << 7) | i;
            (*drawn)++;
            u32 mirror = obj->flipX | (obj->flipY << 1);

            if (mode != AFFINE_OFF)
            {
                if (matrices[mirror] == NO_MATRIX)
                {
                    matrices[mirror] = nextMatrix;
                    nextMatrix++;
                    obj->affineCount++;
                }
            }

            node->attr3 = 0;
            OamNode *oam = node;
            oam->attr0 = (((u16 *)obj)[8] & 0x3C00) | ((x & 0xC0) << 8) | (mode << 8) | OAM_Y(dy);

            if (mode != AFFINE_OFF)
                node->attr1 = ((y & 0xC0) << 8) | OAM_MATRIX(matrices[mirror]) | OAM_X(dx);
            else
                node->attr1 = ((y & 0xC0) << 8) | (mirror << 12) | OAM_X(dx);

            if (tiles == NULL)
                tile = tileBits;
            else
                tile = *tiles;

            oam->attr2 = palette | prio | ((obj->vramOffset >> 5) + tile);
            node = node->next;
        }

        if (tiles != NULL)
            tiles++;
    }

    *cells = part;
    return node;
}

/* ==========================================================================
 * Lists of OAM nodes: link, clear, sort, write
 * ========================================================================== */

/* Links the nodes of a buffer into a list. */
void oam_nodes_link(OamNode *node, u32 count)
{
    OamNode *prev = NULL;
    OamNode *next = node + 1;

    while (count != 0)
    {
        node->attr3 = OAM_NODE_UNUSED;
        node->key = -1;
        node->prev = prev;
        node->next = next;
        prev = node;

        count--;
        node++;
        next++;
    }

    (node - 1)->next = NULL;
}

/* Marks all nodes behind the first one as unused (C version of oam_nodes_clear_arm). */
void oam_nodes_clear(OamNode *first, s32 nodeCount)
{
    nodeCount--;
    first->key = 0;
    for (first++; nodeCount != 0; nodeCount--, first++)
        first->attr3 = OAM_NODE_UNUSED;
}

/* Insertion sort of the nodes up to stop by their key (C version of oam_nodes_sort_arm). */
void oam_nodes_sort(OamNode *list, OamNode *stop)
{
    OamNode *node = list->next;
    OamNode *lastMoved;
    OamNode *before;

    /* each node after the first is taken in turn and moved left to its place */
    do
    {
        OamNode *left;

        left = node->prev;
        lastMoved = NULL;

        u32 leftKey = left->key;
        u32 key = node->key;

        /* the node moves left past every node with a larger key */
        while (leftKey > key)
        {
            OamNode *after;

            before = left->prev;
            after = node->next;
            before->next = node;
            after->prev = left;

            node->prev = before;
            left->prev = node;
            left->next = after;

            node->next = left;
            lastMoved = left;
            left = node->prev;
            leftKey = left->key;
        }

        /* the next node to take comes after the last one moved, else after this one */
        if (lastMoved != NULL)
            node = lastMoved->next;
        else
            node = node->next;
    } while (node != stop);
}

/* Copies the nodes in use after head to the OAM entries from dst on and returns the end. This is the C
 * version of oam_nodes_write_arm, which the game runs from RAM. */
OamSlot *oam_nodes_write(OamNode *head, OamSlot *dst)
{
    OamSlot *out = dst;

    while ((head = head->next) != NULL)
    {
        if (head->attr3 == 0)
        {
            u32 attr01 = *(u32 *)&head->attr0;
            u16 attr2 = head->attr2;

            out->attr01 = attr01;
            out->attr2.half = attr2;
            out++;
        }
    }

    return out;
}
