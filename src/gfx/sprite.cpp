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

#define NO_MATRIX -1

/* The source of obj_affine_set */
struct GfxAffineSrc
{
    s16 sx;
    s16 sy;
    u16 theta;
    u16 pad;
};

/* Format 0: the three OBJ attributes themselves */
struct PartFormat0
{
    s8 y;
    u8 attr0High; /* bits 0-1: affine mode, 2-3: OBJ mode, 4: mosaic, 5: 256 colours, 6-7: shape */
    u8 x;
    u8 attr1High; /* bit 0: sign of x, 1-5: matrix (or 4-5: mirroring), 6-7: size */
    u8 tile;
    u8 attr2High; /* bits 0-1: high bits of the tile, 2-3: priority, 4-7: palette */
} __attribute__((packed));

/* Format 1 */
struct PartFormat1
{
    s8 dx;
    s8 dy;
    u8 form; /* bits 0-3: matrix (or 2-3: mirroring), 4-7: palette */
    u8 tile;
    u8 flags; /* bit 0: high bit of the tile, 1: second priority, 2-3: affine mode, 4-5: size, 6-7: shape */
} __attribute__((packed));

/* Formats 2 and 3 */
struct PartFormat2
{
    s8 dx;
    s8 dy;
    u8 tile;

    /* bits 0-1: palette (format 3: high bit of the tile, second priority), 2-3: mirroring, 4-5: size, 6-7:
     * shape */
    u8 flags;
};

/* Formats 4 and 5 */
struct PartFormat4
{
    u8 x;    /* bits 0-5: offset, 6-7: shape */
    u8 y;    /* bits 0-5: offset, 6-7: size */
    u8 tile; /* format 4: bit 7: mirrored left-right */
} __attribute__((packed));

extern u8 oam_nodes_sort_arm[];
extern u8 oam_nodes_sort_arm_end[];
extern u8 oam_nodes_write_arm[];
extern u8 oam_nodes_write_arm_end[];
extern u8 oam_nodes_clear_arm[];
extern u8 oam_nodes_clear_arm_end[];

/* the drawing routines in the ROM, by the format they draw */
extern DrawPartsFn *const gDrawPartsRomRoutines[];

extern u16 gDrawPartsSizes[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst); /* the RAM copy of the decompressor */
extern const u8 gPartFormatSizes[];
extern const u8 gOamSizeTable[];

/* Tiles of a cell that follow each other among the set's tiles */
struct TileRun
{
    u16 tile; /* the first one */
    u16 count;
    u16 place; /* of its first tile among those that are copied */
} __attribute__((packed, aligned(2)));

#define TILE_RUNS_MAX 128

static SpriteCallback sprite_callback(struct Sprite *sprite)
{
    return sprite->callback;
}

/* Affine mode of a part (attribute 0) */
#define AFFINE_OFF 0

#define AFFINE_ON     1
#define AFFINE_DOUBLE 3 /* drawn in a box of twice the size */

/* Copies the routines that sort and write the OAM nodes to RAM, and those of the drawing routines whose
 * bit is set in mask; the others run from the ROM. */
void sprite_routines_init(u8 mask)
{
    s32 i;

    gSortOamNodes = heap_alloc_block(0,
                                     (u32)oam_nodes_sort_arm_end - (u32)oam_nodes_sort_arm +
                                         ((u32)oam_nodes_write_arm_end - (u32)oam_nodes_write_arm) +
                                         ((u32)oam_nodes_clear_arm_end - (u32)oam_nodes_clear_arm),
                                     "ANMA");
    CpuCopy32(oam_nodes_sort_arm, gSortOamNodes, (u32)oam_nodes_sort_arm_end - (u32)oam_nodes_sort_arm);
    gWriteOamNodes = (void *)(gSortOamNodes + ((u32)oam_nodes_sort_arm_end - (u32)oam_nodes_sort_arm));
    CpuCopy32(oam_nodes_write_arm, gWriteOamNodes, (u32)oam_nodes_write_arm_end - (u32)oam_nodes_write_arm);
    gClearOamNodes = (void *)(gWriteOamNodes + ((u32)oam_nodes_write_arm_end - (u32)oam_nodes_write_arm));
    CpuCopy32(oam_nodes_clear_arm, gClearOamNodes, (u32)oam_nodes_clear_arm_end - (u32)oam_nodes_clear_arm);

    CpuFill32(0, gDrawPartsRoutines, PART_FORMAT_COUNT * 4);

    for (i = 0; i < PART_FORMAT_COUNT; i++)
    {
        static const char *tags[PART_FORMAT_COUNT] = { "AOSA", "AOSB", "AOSC", "AOSD", "AOSE", "AOSF" };

        if (mask & (1 << i))
        {
            gDrawPartsRoutines[i] = heap_alloc_block(0, gDrawPartsSizes[i], tags[i]);
            CpuCopy32(gDrawPartsRomRoutines[i], gDrawPartsRoutines[i], gDrawPartsSizes[i]);
            gDrawPartsRoutines[i] = (DrawPartsFn *)((u32)gDrawPartsRoutines[i] + THUMB_BIT);
        }
        else
        {
            gDrawPartsRoutines[i] = gDrawPartsRomRoutines[i];
        }
    }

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

            *handler = (DrawPartsFn *)((u8 *)*handler - THUMB_BIT);
            heap_free(*handler);
            *handler = NULL;
        }
    }

    gDrawPartsInRam = 0;
}

/* Starts animation `id` of a sprite. frame is its first frame; with -1 it starts from the beginning at
 * normal speed, and a sprite that is new gets ready to be drawn. callback is called at the end of the
 * animation. */
void sprite_set_anim(struct Sprite *sprite, u32 id, s32 frame, SpriteCallback callback, s32 callbackArg)
{
    const struct AnimSet *set = sprite->animSet;
    const struct CellTable *table;
    u8 *anim;
    u8 *tileMap;
    u32 counts;
    u32 frameCount;
    u32 mirror;
    s32 pos;
    s32 time;
    s32 step;

    table = (const struct CellTable *)((const u8 *)set - (set->cellsOffset[0] | (set->cellsOffset[1] << 8)));
    counts = set->tileCount[0] | (set->tileCount[1] << 8);
    sprite->cellTiles = (counts >> 9) + 1;
    sprite->tileCount = (counts & 0x1FF) + 1;
    sprite->colors256 = set->maxParts >> 7;
    sprite->maxParts = (set->maxParts & 0x7F) + 1;
    sprite->animCount = set->animCount;
    anim = (u8 *)set + ((*(set->anims + id))[0] | ((*(set->anims + id))[1] << 8));

    sprite->hold = 0;
    sprite->endMode = ANIM_LOOP;
    sprite->callback = callback;
    sprite->callbackArg = callbackArg;

    if (frame == -1)
    {
        sprite->frame = 0;
        sprite->animDone = 0;
        sprite->hidden = 1;
        sprite->animSpeed = ANIM_SPEED(1);
        tileMap = sprite->tileMap;
        if (tileMap != NULL && *tileMap != TILE_MAP_FILLED)
            sprite_make_tile_map(tileMap, set);

        if (sprite->packedTiles != NULL && sprite->tileJob->state == UNPACK_PENDING &&
            (sprite->unpackNow || gUnpackTask != unpack_queue_run))
        {
            s32 size;
            s32 used;
            s32 rest;

            size = sprite->tileCount * 32;
            used = read_packed_length(sprite->packedTiles);

            rest = size - used;
            if (rest > 0)
            {
                MEM_FILL(0, sprite->tiles + used, rest);
                sprite->tileCount = used / 32;
            }

            gRamDecompressRoutine(sprite->tileJob->src, sprite->tileJob->dst);
            sprite->tileJob->state = UNPACK_DONE;
            sprite->packedTiles = NULL;
            sprite->tilesReady = gSys.oamSwap + 1;
        }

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
    if (frameCount == 0)
    {
        mirror = anim[1];
        if (mirror & ANIM_FLIP)
        {
            anim = (u8 *)set + ((*(set->anims + (mirror & ANIM_MIRRORED)))[0] |
                                ((*(set->anims + (mirror & ANIM_MIRRORED)))[1] << 8));
            sprite->flipX = mirror >> 6;
            sprite->flipY = mirror >> 7;
            frameCount = anim[0];
        }
    }

    pos = sprite->frame * 2 + 1;
    sprite->cell = anim[pos];
    time = anim[pos + 1] << 4;
    step = sprite->animSpeed;
    step = abs(step);
    sprite->frameTime = time + step;

    sprite->anim = id;
    sprite->frameCount = frameCount;
    sprite->animTime = 0;
    sprite->animData = anim;
    sprite->cellData =
        (u8 *)table + ((*(table->cells + sprite->cell))[0] | ((table->cells[sprite->cell])[1] << 8));
    sprite->loaded = 1;
}

/* Makes the tile map of an animation set in out: a 1, then for each cell a row with the place of each of
 * its parts' tiles among the tiles that are copied to VRAM for the cell. After the parts a cell lists
 * these tiles as runs: the first tile (2 bytes) and how many. */
void sprite_make_tile_map(u8 *out, const struct AnimSet *set)
{
    const struct CellTable *table;
    s32 stride;
    s32 cellCount;
    struct TileRun *runs;
    struct TileRun *newRun;
    struct TileRun *run;
    s32 cell;
    s32 part;
    s32 i;
    s32 j;
    u8 *parts;
    u8 *tiles;
    s32 partCount;
    u32 format;
    s32 partSize;
    s32 runCount;
    u8 *nextRow;
    u16 place;
    s32 tile;

    table = (const struct CellTable *)((const u8 *)set - (set->cellsOffset[0] | (set->cellsOffset[1] << 8)));
    stride = (set->maxParts & 0x7F) + 1;

    cellCount = table->count;
    runs = new (0, "TINF", 0) TileRun[TILE_RUNS_MAX];
    *out++ = TILE_MAP_FILLED;
    for (cell = 0; cell < cellCount; cell++)
    {
        parts = (u8 *)table + ((*(table->cells + cell))[0] | ((table->cells[cell])[1] << 8));
        partCount = *parts++;
        if (partCount & 0x80)
        {
            partCount &= 0x7F;
            parts += partCount * sizeof(struct CellAffine);
            partCount = *parts++;
        }

        format = *parts++;
        partSize = gPartFormatSizes[format];
        tiles = parts + partCount * partSize;
        runCount = *tiles++;
        place = 0;
        newRun = runs;
        nextRow = out + stride;

        for (i = 0; i < runCount; i++, tiles += 3, newRun++)
        {
            newRun->tile = tiles[0] | (tiles[1] << 8);
            newRun->count = tiles[2];
            newRun->place = place;
            place += tiles[2];
        }

        for (part = 0; part < partCount; part++, parts += partSize)
        {
            switch (format)
            {
            case 0:
                tile = ((struct PartFormat0 *)parts)->tile +
                       ((((struct PartFormat0 *)parts)->attr2High & 3) << 8);
                break;
            case 1:
                tile =
                    ((struct PartFormat1 *)parts)->tile + ((((struct PartFormat1 *)parts)->flags & 1) << 8);
                break;
            case 3:
                tile =
                    ((struct PartFormat2 *)parts)->tile + ((((struct PartFormat2 *)parts)->flags & 1) << 8);
                break;
            case 4:
                tile = ((struct PartFormat4 *)parts)->tile & 0x7F;
                break;
            case 2:
            case 5:
                tile = ((struct PartFormat4 *)parts)->tile;
                break;
            }

            run = runs;
            for (j = 0; j < runCount; j++, run++)
            {
                if (tile >= run->tile && tile < run->tile + run->count)
                {
                    out[part] = tile - run->tile + run->place;
                    break;
                }
            }
        }

        out = nextRow;
    }

    delete[] runs;
}

/* Lets the animation of a sprite go on by its speed. At the end it starts again, holds its last frame or
 * hides the sprite (enum AnimEnd), and the sprite's callback runs. */
void sprite_step_anim(struct Sprite *sprite)
{
    u8 *anim;
    s32 frameCount;
    s32 frame;
    s32 time;
    s32 left;
    s32 cell;
    s32 step;
    s32 wasDone;
    bool shown;
    s32 pos;

    if (!((sprite->tileJob != NULL && sprite->tileJob->state != UNPACK_DONE) ||
          (sprite->tileMap != NULL && *sprite->tileMap != TILE_MAP_FILLED) || sprite->hold || sprite->hidden))
    {
        wasDone = sprite->animDone;
        sprite->animDone = 0;
        anim = sprite->animData;
        frameCount = sprite->frameCount;
        time = sprite->animTime;
        left = sprite->frameTime;
        frame = sprite->frame;
        cell = sprite->cell;
        step = sprite->animSpeed;
        step = abs(step);

        time += step;
        left -= step;
        while (left <= 0)
        {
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

            pos = frame * 2 + 1;
            cell = anim[pos];
            left += anim[pos + 1] << 4;
        }

        shown = true;

        if (sprite->animDone)
        {
            if (sprite->endMode == ANIM_HOLD_LAST)
            {
                sprite->hold = 1;
                frame = frameCount - 1;
                pos = frame * 2 + 1;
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
            const struct CellTable *table =
                (const struct CellTable *)((const u8 *)sprite->animSet -
                                           (sprite->animSet->cellsOffset[0] |
                                            (sprite->animSet->cellsOffset[1] << 8)));

            sprite->cellData = (u8 *)table + ((*(table->cells + cell))[0] | ((table->cells[cell])[1] << 8));
            sprite->animTime = time;
            sprite->frameTime = left;
            sprite->frame = frame;
            sprite->cell = cell;
        }
    }

    SpriteCallback cb = sprite_callback(sprite);

    if (cb != NULL && (sprite->callAlways || (sprite->animDone && !sprite->hidden)))
        cb(sprite, sprite->callbackArg);
}

/* Puts the parts of a sprite's picture into the OAM nodes from `node` on and returns the next free one,
 * after its graphics are unpacked and its tiles and palettes are on their way to VRAM. drawn is
 * the number of OBJs drawn so far. */
struct OamNode *sprite_draw(struct Sprite *sprite, struct OamNode *node, u8 *drawn)
{
    struct GfxAffineSrc partAffine;
    u8 *parts;
    struct GfxAffineSrc spriteAffine;
    u8 *cur;
    s32 count;
    s32 slot;
    u8 *tiles;
    s32 i;
    u8 format;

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

    if (sprite->tileJob == NULL || sprite->tileJob->state == UNPACK_DONE)
    {
        if (sprite->tileMap != NULL)
        {
            if (*sprite->tileMap != TILE_MAP_FILLED)
                return node;
            sprite->vramSize = 0;
        }
        else
        {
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

        if (!sprite->hidden)
        {
            /* the affine matrix for each mirroring, or NO_MATRIX */
            s8 slots[4];

            if (sprite->palReady != 0)
            {
                if (sprite->palReady == 1)
                {
                    s32 bit = 0;
                    s32 mask = sprite->palMask;
                    u32 j;
                    for (j = 0; j < sprite->paletteCount; j++)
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

            slot = sprite->affineSlot;
            sprite->affineCount = 0;

            if (sprite->tileMap != NULL)
                tiles = sprite->tileMap + (sprite->cell * sprite->maxParts + 1);
            else
                tiles = NULL;

            cur = sprite->cellData;
            count = *cur++;
            if (count & 0x80)
            {
                count &= 0x7F;

                if (!sprite->sharesAffine)
                {
                    s16 *oam = (s16 *)&gSys.oam[gSys.oamBank][slot * 4].attr3;

                    for (i = 0; i < count; i++, cur += sizeof(struct CellAffine))
                    {
                        const struct CellAffine *affine = (const struct CellAffine *)cur;
                        s16 value;
                        s16 scale;

                        value = affine->scaleX[0] | (affine->scaleX[1] << 8);
                        scale = DIV(FIXED(1) * 256 * 256, sprite->scaleX * value);
                        if (sprite->flipX)
                            scale = -scale;
                        partAffine.sx = scale;
                        value = affine->scaleY[0] | (affine->scaleY[1] << 8);
                        scale = DIV(FIXED(1) * 256 * 256, sprite->scaleY * value);

                        if (sprite->flipY)
                            scale = -scale;
                        partAffine.sy = scale;
                        value = affine->rotation[0] | (affine->rotation[1] << 8);

                        if (sprite->flipX)
                            value = -value;
                        if (sprite->flipY)
                            value = -value;
                        partAffine.theta = sprite->rotation - value;

                        /* Writes an affine matrix to OAM, stretched like the sprite. */
                        s16 shrink;
                        obj_affine_set(&partAffine, oam, 1, 8);
                        shrink = sprite->stretchX;
                        if (shrink != FIXED(1))
                        {
                            oam[0] = DIV(oam[0] << 8, shrink);
                            oam[8] = DIV(oam[8] << 8, shrink);
                        }
                        shrink = sprite->stretchY;
                        if (shrink != FIXED(1))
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
                    cur += count * sizeof(struct CellAffine);
                    slot += count;
                    sprite->affineCount += count;
                }

                count = *cur++;
            }

            format = *cur++;
            parts = cur;
            *(s32 *)slots = -1; /* NO_MATRIX for all four */
            sprite->oamNodes = node;
            node = gDrawPartsRoutines[format](node, sprite, &parts, count, tiles, slots, slot, drawn);
            cur = parts;

            if (!sprite->sharesAffine)
            {
                s16 *matrices = (s16 *)&gSys.oam[gSys.oamBank][0].attr3;

                for (i = 0; i < 4; i++)
                {
                    s16 *oam;
                    s16 scale;

                    if (slots[i] == NO_MATRIX)
                        continue;

                    oam = matrices + slots[i] * 16;
                    scale = sprite->scaleX;
                    if (scale != FIXED(1))
                        scale = DIV(FIXED(1) * 256, scale);
                    if ((i & 1) == 1)
                        scale = -scale;
                    spriteAffine.sx = scale;
                    scale = sprite->scaleY;
                    if (scale != FIXED(1))
                        scale = DIV(FIXED(1) * 256, scale);
                    if (i & 2)
                        scale = -scale;
                    spriteAffine.sy = scale;
                    spriteAffine.theta = sprite->rotation;

                    /* Writes an affine matrix to OAM, stretched like the sprite. */
                    s16 shrink;
                    obj_affine_set(&spriteAffine, oam, 1, 8);
                    shrink = sprite->stretchX;
                    if (shrink != FIXED(1))
                    {
                        oam[0] = DIV(oam[0] << 8, shrink);
                        oam[8] = DIV(oam[8] << 8, shrink);
                    }
                    shrink = sprite->stretchY;
                    if (shrink != FIXED(1))
                    {
                        oam[4] = DIV(oam[4] << 8, shrink);
                        oam[12] = DIV(oam[12] << 8, shrink);
                    }
                }
            }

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

                        if (!noDma)
                        {
                            dma_copy_or_queue(sprite->tiles + tile * TILE_SIZE_4BPP, OBJ_TILES(0) + vram, len,
                                              32, DMA_NEXT_VBLANK);
                        }

                        vram += len;
                        size += len;
                    }
                }

                sprite->vramSize = size;
                sprite->dmaList = gSys.oamSwap ? cur : NULL;
            }
        }
    }

    return node;
}

/* The sprite's packed tiles are to be unpacked. */
void sprite_init_unpack_job(struct Sprite *src)
{
    struct UnpackJob *job = src->tileJob;

    job->state = UNPACK_PENDING;
    job->src = src->packedTiles;
    job->dst = src->tiles;
    job->onDone = NULL;
}

/* The palettes in the sprite's palMask, as attribute 2 has them */
static void list_palettes(u16 *palettes, struct Sprite *obj)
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

/* Draws parts of format 0 (see PartFormat0). */
struct OamNode *draw_parts_format0(struct OamNode *node, struct Sprite *obj, u8 **cells, s32 count, u8 *tiles,
                                   s8 *matrices, u32 nextMatrix, u8 *drawn)
{
    u16 palettes[16];
    u8 priorities[4];
    s32 mode;
    struct PartFormat0 *part;
    s32 i;
    s32 partMode;
    s32 affine;
    s32 mirror;
    s32 w, h, dx, dy;
    const u8 *size;
    s32 attr0;
    s32 palette;
    s32 tile;

    list_palettes(palettes, obj);

    if ((obj->rotation != 0 && !obj->noDoubleSize) || obj->scaleX > FIXED(1) || obj->scaleY > FIXED(1) ||
        obj->stretchX > FIXED(1) || obj->stretchY > FIXED(1))
        mode = AFFINE_DOUBLE;
    else if (obj->scaleX != FIXED(1) || obj->scaleY != FIXED(1))
        mode = AFFINE_ON;
    else
        mode = obj->stretchX != obj->scaleX || obj->stretchY != obj->scaleY;

    priorities[0] = obj->prio0;
    priorities[1] = obj->prio1;
    priorities[2] = obj->prio2;
    priorities[3] = obj->prio3;

    part = (struct PartFormat0 *)*cells;

    for (i = 0; i < count; i++, part++)
    {
        partMode = part->attr0High & 3;
        affine = AFFINE_DOUBLE;

        if (mode != AFFINE_DOUBLE)
        {
            affine = mode;
            if (partMode != AFFINE_OFF)
                affine = partMode;
        }

        size = gOamSizeTable + (((part->attr0High >> 6) << 3) + ((part->attr1High >> 6) << 1));
        w = size[0];
        h = size[1];
        dx = part->x;

        if (part->attr1High & 1)
            dx |= ~0xFF;

        dy = part->y;

        if (partMode == AFFINE_DOUBLE)
        {
            dx += w / 2;
            dy += h / 2;
        }

        if (obj->scaleX != FIXED(1))
        {
            w <<= 8;
            dx *= obj->scaleX;
            dx -= (w - w * obj->scaleX / 256) / 2;
            dx /= 256;
            w /= 256;
        }

        if (obj->flipX)
            dx = -dx - w;

        if (obj->scaleY != FIXED(1))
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

        if (obj->stretchX != FIXED(1) || obj->stretchY != FIXED(1))
        {
            s32 stretch = obj->stretchX;
            s32 stretchV;

            dx = dx * stretch / 256;
            dx -= (w - w * stretch / 256) / 2;
            stretchV = obj->stretchY;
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
            s32 prioBits;
            struct OamNode *oam;

            prioBits = priorities[(part->attr2High >> 2) & 3] << 10;
            node->key = (prioBits << 20) | (obj->depth << 14) | (*drawn << 7) | i;
            (*drawn)++;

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

            node->attr3 = 0;
            oam = node;
            if (obj->objMode != 0)
                attr0 = obj->objMode << 10;
            else
                attr0 = (part->attr0High & 0xC) << 8;

            attr0 |= (((part->attr0High & 0xF0) | affine) << 8) | (obj->mosaic << 12);
            attr0 |= dy & 0xFF;
            oam->attr0 = attr0;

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

            palette = part->attr2High >> 4;

            if (tiles == NULL)
                tile = part->tile | ((part->attr2High & 3) << 8);
            else
                tile = *tiles;

            oam->attr2 = prioBits | palettes[palette] | ((obj->vramOffset >> 5) + tile);
            node = node->next;
        }

        if (tiles != NULL)
            tiles++;
    }

    *cells = (u8 *)part;
    return node;
}

/* Draws parts of format 1: smaller, and the sprite decides on the OBJ mode and the mosaic. */
struct OamNode *draw_parts_format1(struct OamNode *node, struct Sprite *obj, u8 **cells, s32 count, u8 *tiles,
                                   s8 *matrices, u32 nextMatrix, u8 *drawn)
{
    u16 palettes[16];
    s32 mode;
    s32 prio;
    struct PartFormat1 *part;
    s32 i;
    s32 partMode;
    s32 affine;
    s32 mirror;
    s32 w, h, dx, dy;
    const u8 *size;
    s32 palette;
    s32 tile;

    list_palettes(palettes, obj);

    if ((obj->rotation != 0 && !obj->noDoubleSize) || obj->scaleX > FIXED(1) || obj->scaleY > FIXED(1) ||
        obj->stretchX > FIXED(1) || obj->stretchY > FIXED(1))
        mode = AFFINE_DOUBLE;
    else if (obj->scaleX != FIXED(1) || obj->scaleY != FIXED(1))
        mode = AFFINE_ON;
    else
        mode = obj->stretchX != obj->scaleX || obj->stretchY != obj->scaleY;

    part = (struct PartFormat1 *)*cells;

    for (i = 0; i < count; i++, part++)
    {
        partMode = (part->flags >> 2) & 3;

        if (mode == AFFINE_DOUBLE)
            affine = AFFINE_DOUBLE;
        else if (partMode != AFFINE_OFF)
            affine = partMode;
        else
            affine = mode;

        size = gOamSizeTable + ((part->flags >> 4) << 1);
        w = size[0];
        h = size[1];
        dx = part->dx;
        dy = part->dy;

        if (partMode == AFFINE_DOUBLE)
        {
            dx += w / 2;
            dy += h / 2;
        }

        if (obj->scaleX != FIXED(1))
        {
            w <<= 8;
            dx *= obj->scaleX;
            dx -= (w - w * obj->scaleX / 256) / 2;
            dx /= 256;
            w /= 256;
        }

        if (obj->flipX)
            dx = -dx - w;

        if (obj->scaleY != FIXED(1))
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

        if (obj->stretchX != FIXED(1) || obj->stretchY != FIXED(1))
        {
            s32 stretch = obj->stretchX;
            s32 stretchV;

            dx = dx * stretch / 256;
            dx -= (w - w * stretch / 256) / 2;
            stretchV = obj->stretchY;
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
            struct OamNode *oam;

            if ((part->flags >> 1) & 1)
                prio = obj->prio1 << 10;
            else
                prio = obj->prio0 << 10;

            node->key = (prio << 20) | (obj->depth << 14) | (*drawn << 7) | i;
            (*drawn)++;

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
            oam = node;
            oam->attr0 = (((u16 *)obj)[8] & 0x3C00) | ((part->flags & 0xC0) << 8) | (affine << 8) | OAM_Y(dy);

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

            palette = part->form >> 4;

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

    *cells = (u8 *)part;
    return node;
}

/* Draws parts of format 2: no matrices of their own, and only the first of the priorities. */
struct OamNode *draw_parts_format2(struct OamNode *node, struct Sprite *obj, u8 **cells, s32 count, u8 *tiles,
                                   s8 *matrices, u32 nextMatrix, u8 *drawn)
{
    u16 palettes[16];
    s32 mode;
    s32 prio;
    struct PartFormat2 *part;
    s32 i;
    u8 flags;
    s32 mirror;
    s32 w, h, dx, dy;
    const u8 *size;
    s32 attr0;
    s32 palette;
    s32 tile;

    list_palettes(palettes, obj);

    if ((obj->rotation != 0 && !obj->noDoubleSize) || obj->scaleX > FIXED(1) || obj->scaleY > FIXED(1) ||
        obj->stretchX > FIXED(1) || obj->stretchY > FIXED(1))
    {
        mode = AFFINE_DOUBLE;
    }
    else
    {
        mode = AFFINE_ON;
        if (obj->rotation == 0 && obj->scaleX == FIXED(1) && obj->scaleY == FIXED(1))
            mode = obj->stretchX != obj->scaleX || obj->stretchY != obj->scaleY;
    }

    prio = obj->prio0 << 10;
    part = (struct PartFormat2 *)*cells;

    for (i = 0; i < count; i++, part++)
    {
        flags = part->flags;
        size = gOamSizeTable + ((flags >> 4) << 1);
        w = size[0];
        h = size[1];
        dx = part->dx;
        dy = part->dy;

        if (obj->scaleX != FIXED(1))
        {
            w <<= 8;
            dx *= obj->scaleX;
            dx -= (w - w * obj->scaleX / 256) / 2;
            dx /= 256;
            w /= 256;
        }

        if (obj->flipX)
            dx = -dx - w;

        if (obj->scaleY != FIXED(1))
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

        if (obj->stretchX != FIXED(1) || obj->stretchY != FIXED(1))
        {
            s32 stretch = obj->stretchX;
            s32 stretchV;

            dx = dx * stretch / 256;
            dx -= (w - w * stretch / 256) / 2;
            stretchV = obj->stretchY;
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
            struct OamNode *oam;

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
            oam = node;
            attr0 = (((u16 *)obj)[8] & 0x3C00) | ((flags & 0xC0) << 8) | (mode << 8) | OAM_Y(dy);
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

            palette = flags & 3;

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

    *cells = (u8 *)part;
    return node;
}

/* Draws parts of format 3: format 2 with a choice of priority instead of the palette. */
struct OamNode *draw_parts_format3(struct OamNode *node, struct Sprite *obj, u8 **cells, s32 count, u8 *tiles,
                                   s8 *matrices, u32 nextMatrix, u8 *drawn)
{
    s32 palette;
    s32 mode;
    s32 prio;
    struct PartFormat2 *part;
    s32 i;
    u32 flags;
    s32 mirror;
    s32 w, h, dx, dy;
    const u8 *size;
    s32 attr0;
    s32 tile;

    s32 mask;

    palette = 0;
    mask = obj->palMask;
    while (!(mask & 1))
    {
        palette++;
        mask >>= 1;
    }

    palette <<= 12;

    if ((obj->rotation != 0 && !obj->noDoubleSize) || obj->scaleX > FIXED(1) || obj->scaleY > FIXED(1) ||
        obj->stretchX > FIXED(1) || obj->stretchY > FIXED(1))
    {
        mode = AFFINE_DOUBLE;
    }
    else
    {
        mode = AFFINE_ON;
        if (obj->rotation == 0 && obj->scaleX == FIXED(1) && obj->scaleY == FIXED(1))
            mode = obj->stretchX != obj->scaleX || obj->stretchY != obj->scaleY;
    }

    part = (struct PartFormat2 *)*cells;

    for (i = 0; i < count; i++, part++)
    {
        flags = part->flags;
        size = gOamSizeTable + ((flags >> 4) << 1);
        w = size[0];
        h = size[1];
        dx = part->dx;
        dy = part->dy;

        if (obj->scaleX != FIXED(1))
        {
            w <<= 8;
            dx *= obj->scaleX;
            dx -= (w - w * obj->scaleX / 256) / 2;
            dx /= 256;
            w /= 256;
        }

        if (obj->flipX)
            dx = -dx - w;

        if (obj->scaleY != FIXED(1))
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

        if (obj->stretchX != FIXED(1) || obj->stretchY != FIXED(1))
        {
            s32 stretch = obj->stretchX;
            s32 stretchV;

            dx = dx * stretch / 256;
            dx -= (w - w * stretch / 256) / 2;
            stretchV = obj->stretchY;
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
            struct OamNode *oam;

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
            oam = node;
            attr0 = (((u16 *)obj)[8] & 0x3C00) | ((flags & 0xC0) << 8) | (mode << 8) | OAM_Y(dy);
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

    *cells = (u8 *)part;
    return node;
}

/* Draws parts of format 4: small offsets, one palette, only mirrored left-right. */
struct OamNode *draw_parts_format4(struct OamNode *node, struct Sprite *obj, u8 **cells, s32 count, u8 *tiles,
                                   s8 *matrices, u32 nextMatrix, u8 *drawn)
{
    s32 palette;
    s32 mode;
    s32 prio;
    struct PartFormat4 *part;
    s32 i;
    u8 x;
    u8 y;
    u8 tileBits;
    s32 w, h, dx, dy;
    s32 offsetSign;
    const u8 *size;
    s32 tile;

    s32 mask;

    palette = 0;
    mask = obj->palMask;
    while (!(mask & 1))
    {
        palette++;
        mask >>= 1;
    }

    palette <<= 12;

    if ((obj->rotation != 0 && !obj->noDoubleSize) || obj->scaleX > FIXED(1) || obj->scaleY > FIXED(1) ||
        obj->stretchX > FIXED(1) || obj->stretchY > FIXED(1))
    {
        mode = AFFINE_DOUBLE;
    }
    else
    {
        mode = AFFINE_ON;
        if (obj->rotation == 0 && obj->scaleX == FIXED(1) && obj->scaleY == FIXED(1))
            mode = obj->stretchX != obj->scaleX || obj->stretchY != obj->scaleY;
    }

    prio = obj->prio0 << 10;

    part = (struct PartFormat4 *)*cells;
    offsetSign = 0x20;
    for (i = 0; i < count; i++, part++)
    {
        x = part->x;
        y = part->y;
        tileBits = part->tile;

        size = gOamSizeTable + (((x >> 6) << 3) + ((y >> 6) << 1));
        w = size[0];
        h = size[1];
        dx = x & 0x3F;
        if (dx & offsetSign)
            dx |= ~0x3F;

        dy = y & 0x3F;
        if (dy & offsetSign)
            dy |= ~0x3F;

        if (obj->scaleX != FIXED(1))
        {
            w <<= 8;
            dx *= obj->scaleX;
            dx -= (w - w * obj->scaleX / 256) / 2;
            dx /= 256;
            w /= 256;
        }

        if (obj->flipX)
            dx = -dx - w;

        if (obj->scaleY != FIXED(1))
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

        if (obj->stretchX != FIXED(1) || obj->stretchY != FIXED(1))
        {
            s32 stretch = obj->stretchX;
            s32 stretchV;

            dx = dx * stretch / 256;
            dx -= (w - w * stretch / 256) / 2;
            stretchV = obj->stretchY;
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
            struct OamNode *oam;
            u32 mirror;

            node->key = (prio << 20) | (obj->depth << 14) | (*drawn << 7) | i;
            (*drawn)++;
            mirror = (tileBits >> 7) ^ (obj->flipX | (obj->flipY << 1));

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
            oam = node;
            oam->attr0 = (((u16 *)obj)[8] & 0x3C00) | ((x & 0xC0) << 8) | (mode << 8) | OAM_Y(dy);

            if (mode != AFFINE_OFF)
                node->attr1 = ((y & 0xC0) << 8) | OAM_MATRIX(matrices[mirror]) | OAM_X(dx);
            else
                node->attr1 = ((y & 0xC0) << 8) | (mirror << 12) | OAM_X(dx);

            if (tiles == NULL)
                tile = tileBits & 0x7F;
            else
                tile = *tiles;

            oam->attr2 = palette | prio | ((obj->vramOffset >> 5) + tile);
            node = node->next;
        }

        if (tiles != NULL)
            tiles++;
    }

    *cells = (u8 *)part;
    return node;
}

/* Draws parts of format 5: format 4 with 256 tiles instead of the mirroring. */
struct OamNode *draw_parts_format5(struct OamNode *node, struct Sprite *obj, u8 **cells, s32 count, u8 *tiles,
                                   s8 *matrices, u32 nextMatrix, u8 *drawn)
{
    s32 palette;
    s32 mode;
    s32 prio;
    struct PartFormat4 *part;
    s32 i;
    u8 x;
    u8 y;
    u8 tileBits;
    s32 w, h, dx, dy;
    s32 offsetSign;
    const u8 *size;
    s32 tile;

    s32 mask;

    palette = 0;
    mask = obj->palMask;
    while (!(mask & 1))
    {
        palette++;
        mask >>= 1;
    }

    palette <<= 12;

    if ((obj->rotation != 0 && !obj->noDoubleSize) || obj->scaleX > FIXED(1) || obj->scaleY > FIXED(1) ||
        obj->stretchX > FIXED(1) || obj->stretchY > FIXED(1))
    {
        mode = AFFINE_DOUBLE;
    }
    else
    {
        mode = AFFINE_ON;
        if (obj->rotation == 0 && obj->scaleX == FIXED(1) && obj->scaleY == FIXED(1))
            mode = obj->stretchX != obj->scaleX || obj->stretchY != obj->scaleY;
    }

    prio = obj->prio0 << 10;

    part = (struct PartFormat4 *)*cells;
    offsetSign = 0x20;
    for (i = 0; i < count; i++, part++)
    {
        x = part->x;
        y = part->y;
        tileBits = part->tile;

        size = gOamSizeTable + (((x >> 6) << 3) + ((y >> 6) << 1));
        w = size[0];
        h = size[1];
        dx = x & 0x3F;
        if (dx & offsetSign)
            dx |= ~0x3F;

        dy = y & 0x3F;
        if (dy & offsetSign)
            dy |= ~0x3F;

        if (obj->scaleX != FIXED(1))
        {
            w <<= 8;
            dx *= obj->scaleX;
            dx -= (w - w * obj->scaleX / 256) / 2;
            dx /= 256;
            w /= 256;
        }

        if (obj->flipX)
            dx = -dx - w;

        if (obj->scaleY != FIXED(1))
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

        if (obj->stretchX != FIXED(1) || obj->stretchY != FIXED(1))
        {
            s32 stretch = obj->stretchX;
            s32 stretchV;

            dx = dx * stretch / 256;
            dx -= (w - w * stretch / 256) / 2;
            stretchV = obj->stretchY;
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
            struct OamNode *oam;
            u32 mirror;

            node->key = (prio << 20) | (obj->depth << 14) | (*drawn << 7) | i;
            (*drawn)++;
            mirror = obj->flipX | (obj->flipY << 1);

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
            oam = node;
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

    *cells = (u8 *)part;
    return node;
}

/* Links the nodes of a buffer into a list. */
void oam_nodes_link(struct OamNode *node, u32 count)
{
    struct OamNode *prev = NULL;

    while (count != 0)
    {
        do
        {
            node->attr3 = OAM_NODE_UNUSED;
            node->key = -1;
            node->prev = prev;
            node->next = node + 1;
            prev = node;
        } while (0);

        count--;
        node++;
    }

    (node - 1)->next = NULL;
}

/* Marks all nodes behind the first one as unused (C version of oam_nodes_clear_arm). */
void oam_nodes_clear(struct OamNode *first, s32 nodeCount)
{
    nodeCount--;
    first->key = 0;

    for (first++; nodeCount != 0; nodeCount--, first++)
        first->attr3 = OAM_NODE_UNUSED;
}

/* Insertion sort of the nodes up to stop by their key (C version of oam_nodes_sort_arm). */
void oam_nodes_sort(struct OamNode *list, struct OamNode *stop)
{
    struct OamNode *node = list->next;
    struct OamNode *left;
    struct OamNode *lastMoved;
    struct OamNode *before;
    struct OamNode *after;

    do
    {
        left = node->prev;
        lastMoved = NULL;
        while (left->key > node->key)
        {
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
        }

        if (lastMoved != NULL)
            node = lastMoved->next;
        else
            node = node->next;
    } while (node != stop);
}

/* Copies the nodes in use after head to the OAM entries from dst on and returns the end. This is the C
 * version of oam_nodes_write_arm, which the game runs from RAM. */
struct OamSlot *oam_nodes_write(struct OamNode *head, struct OamSlot *dst)
{
    struct OamSlot *out = dst;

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
