/* Animations of sprites, and the routines that turn a sprite's picture into OBJs. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/obj_list_head.h"
#include "system/ram_routines.h"
#include "gfx/sprite_parts.h"
#include "system/agb_main.h"
#include "struct/sys.h"
#include "agb/libagbsyscall.h"
#include "struct/canvas.h"

#define ROUTINE_SIZE(start, end) ((u32)(end) - (u32)(start))

/* The ends of the routines, counted from other symbols: the original had names of their own for them. */
#define SORT_ROUTINE_END (canvas_tiles_routine - 0xD4) /* = oam_nodes_write_routine, 0x080008B8 */
#define WRITE_ROUTINE_END (gRamRoutinesRomEnd - 0x200)  /* = oam_nodes_clear_routine, 0x080008F0 */
#define LINK_ROUTINE_END clear_spans_routine             /* 0x08000914 */

/* The source of obj_affine_set */
struct GfxAffineSrc
{
    s16 sx;
    s16 sy;
    u16 theta;
    u16 pad;
};

/* Format 0: the three OBJ attributes themselves */
struct OamPart6
{
    s8 y;
    u8 attr0High; /* bits 0-1: affine mode, 2-3: OBJ mode, 4: mosaic, 5: 256 colours, 6-7: shape */
    u8 x;
    u8 attr1High; /* bit 0: sign of x, 1-5: matrix (or 4-5: mirroring), 6-7: size */
    u8 tile;
    u8 attr2High; /* bits 0-1: high bits of the tile, 2-3: priority, 4-7: palette */
} __attribute__((packed));

/* Format 1 */
struct OamPart5
{
    s8 dx;
    s8 dy;
    u8 form; /* bits 0-3: matrix (or 2-3: mirroring), 4-7: palette */
    u8 tile;
    u8 flags; /* bit 0: high bit of the tile, 1: second priority, 2-3: affine mode, 4-5: size, 6-7: shape */
} __attribute__((packed));

/* Formats 2 and 3 */
struct OamPart
{
    s8 dx;
    s8 dy;
    u8 tile;
    u8 flags; /* bits 0-1: palette (format 3: high bit of the tile, second priority), 2-3: mirroring, 4-5: size,
                 6-7: shape */
};

/* Formats 4 and 5 */
struct OamPart3
{
    u8 x; /* bits 0-5: offset, 6-7: shape */
    u8 y; /* bits 0-5: offset, 6-7: size */
    u8 tile; /* format 4: bit 7: mirrored left-right */
} __attribute__((packed));

extern u8 oam_nodes_sort_routine[];
extern u8 oam_nodes_write_routine[];
extern u8 gHeapTagOamRoutines[];
extern DrawPartsFn *const
    gDrawPartsRomRoutines[]; /* the drawing routines in the ROM, by the format they draw */
extern u16 gDrawPartsSizes[];
extern const u8 *gHeapTagsDrawParts[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst); /* the RAM copy of the decompressor */
extern const u8 gHeapTagTileRuns[];
extern const u8 gPartFormatSizes[];
extern const u8 gOamSizeTable[];

/* Copies the routines that sort and write the OAM nodes to RAM, and those of the drawing routines whose
 * bit is set in mask; the others run from the ROM. */
void sprite_routines_init(u8 mask)
{
    s32 i;

    gSortOamNodes = heap_alloc_block(0,
                                     ROUTINE_SIZE(oam_nodes_sort_routine, SORT_ROUTINE_END) +
                                         ROUTINE_SIZE(oam_nodes_write_routine, WRITE_ROUTINE_END) +
                                         ROUTINE_SIZE(oam_nodes_clear_routine, LINK_ROUTINE_END),
                                     gHeapTagOamRoutines);
    CpuCopy32(oam_nodes_sort_routine, gSortOamNodes, ROUTINE_SIZE(oam_nodes_sort_routine, SORT_ROUTINE_END));
    gWriteOamNodes = (void *)(gSortOamNodes + ROUTINE_SIZE(oam_nodes_sort_routine, SORT_ROUTINE_END));
    CpuCopy32(oam_nodes_write_routine, gWriteOamNodes,
              ROUTINE_SIZE(oam_nodes_write_routine, WRITE_ROUTINE_END));
    gClearOamNodes = (void *)(gWriteOamNodes + ROUTINE_SIZE(oam_nodes_write_routine, WRITE_ROUTINE_END));
    CpuCopy32(oam_nodes_clear_routine, gClearOamNodes,
              ROUTINE_SIZE(oam_nodes_clear_routine, LINK_ROUTINE_END));
    CpuFill32(0, gDrawPartsRoutines, SPRITE_CMD_HANDLER_COUNT * 4);
    for (i = 0; i < SPRITE_CMD_HANDLER_COUNT; i++)
    {
        if ((mask >> i) & 1)
        {
            gDrawPartsRoutines[i] = heap_alloc_block(0, gDrawPartsSizes[i], gHeapTagsDrawParts[i]);
            CpuCopy32(gDrawPartsRomRoutines[i], gDrawPartsRoutines[i], gDrawPartsSizes[i]);
            gDrawPartsRoutines[i] = (DrawPartsFn *)((u8 *)gDrawPartsRoutines[i] + THUMB_BIT);
        }
        else
        {
            gDrawPartsRoutines[i] = gDrawPartsRomRoutines[i];
        }
    }
    gDrawPartsInRam = mask;
}

/* Starts animation `id` of a sprite. frame is its first frame; with -1 it starts from the beginning at
 * normal speed, and a sprite that is new gets ready to be drawn. cb is called at the end of the
 * animation. */
void sprite_set_anim(struct Sprite *sprite, u32 id, s32 frame, SpriteCallback cb, s32 cbArg)
{
    const struct AnimSet *set = sprite->animSet;
    struct CellTable *table;
    u8 *anim;
    u8 *src;
    u32 w;
    u32 first;
    u32 b;
    s32 idx;
    s32 len;
    s32 step;

    table = (struct CellTable *)((u8 *)set - READ_U16(set->cellsOffset));
    w = READ_U16(set->tileCount);
    sprite->cellTiles = (w >> 9) + 1;
    sprite->gfx.bits.tileCount = (u16)(w & 0x1FF) + 1;
    sprite->oam.bits.colors256 = set->maxParts >> 7;
    sprite->maxParts = ANIM_SET_PARTS(set);
    sprite->animCount = set->animCount;
    anim = (u8 *)set + READ_U16(*(set->anims + id));
    sprite->flags.bits.hold = 0;
    sprite->flags.bits.mode = ANIM_LOOP;
    sprite->callback = cb;
    sprite->callbackArg = cbArg;
    if (frame == -1)
    {
        sprite->frame = 0;
        sprite->flags.bits.animDone = 0;
        sprite->flags.bits.hidden = 1;
        sprite->animSpeed = 0x10;
        src = sprite->tileMap;
        if (src != NULL && *src != 1)
            sprite_make_tile_map(src, set);
        if (sprite->packedTiles != NULL && sprite->tileJob->state == UNPACK_PENDING &&
            (sprite->gfx.bits.unpackNow || gUnpackMode != decompress_routine_tail))
        {
            s32 size;
            s32 n;
            s32 d;

            size = sprite->gfx.bits.tileCount << 5;
            n = read_packed_length(sprite->packedTiles);
            d = size - n;
            if (d > 0)
            {
                MEM_FILL(0, sprite->tiles + n, d);
                sprite->gfx.bits.tileCount = n / 0x20;
            }
            gRamDecompressRoutine(sprite->tileJob->src, sprite->tileJob->dst);
            sprite->tileJob->state = UNPACK_DONE;
            sprite->packedTiles = NULL;
            sprite->flags.bits.tilesReady = gSys.oamSwap + 1;
        }
        if (sprite->packedTiles == NULL && sprite->tileMap == NULL)
            sprite->flags.bits.tilesReady = gSys.oamSwap + 1;
        if (sprite->palettes != NULL)
            sprite->loadFlags.bits.palReady = gSys.oamSwap + 1;
    }
    else
    {
        sprite->frame = frame;
    }
    first = anim[0];
    if (first == 0)
    {
        b = anim[1];
        if ((b & ANIM_FLIP) != 0)
        {
            anim = (u8 *)set + READ_U16(*(set->anims + (b & ANIM_MIRRORED)));
            sprite->oam.bits.flipX = b >> 6;
            sprite->oam.bits.flipY = b >> 7;
            first = anim[0];
        }
    }
    idx = ANIM_FRAME(sprite->frame);
    sprite->cell = anim[idx];
    len = anim[idx + 1] << 4;
    step = sprite->animSpeed;
    if (step < 0)
        step = -step;
    sprite->frameTime = len + step;
    sprite->anim = id;
    sprite->frameCount = first;
    sprite->animTime = 0;
    sprite->animData = anim;
    sprite->cellData = (u8 *)table + READ_U16(*(table->cells + sprite->cell));
    sprite->gfx.bits.loaded = 1;
}

/* Makes the tile map of an animation set in out: a 1, then for each cell a row with the place of each of
 * its parts' tiles among the tiles that are copied to VRAM for the cell. After the parts a cell lists
 * these tiles as runs: the first tile (2 bytes) and how many. */
void sprite_make_tile_map(u8 *out, const struct AnimSet *set)
{
    struct CellTable *table;
    s32 stride;
    s32 cellCount;
    u16 *runs;
    u16 *newRun;
    u16 *run;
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

    table = (struct CellTable *)((u8 *)set - READ_U16(set->cellsOffset));
    stride = ANIM_SET_PARTS(set);
    cellCount = table->count;
    runs = heap_new_array(0x300, 0, gHeapTagTileRuns, 0);
    *out++ = 1;
    for (cell = 0; cell < cellCount; cell++)
    {
        parts = (u8 *)table + READ_U16(*(table->cells + cell));
        partCount = *parts++;
        if (partCount & 0x80)
        {
            partCount &= 0x7F;
            parts += partCount * 6;
            partCount = *parts++;
        }
        format = *parts++;
        partSize = gPartFormatSizes[format];
        tiles = parts + partCount * partSize;
        runCount = *tiles++;
        place = 0;
        newRun = runs;
        nextRow = out + stride;
        for (i = 0; i < runCount; i++, tiles += 3, newRun += 3)
        {
            newRun[0] = READ_U16(tiles);
            newRun[1] = tiles[2];
            newRun[2] = place;
            place += tiles[2];
        }
        for (part = 0; part < partCount; part++, parts += partSize)
        {
            switch (format)
            {
            case 0:
                tile = parts[4] + ((parts[5] & 3) << 8);
                break;
            case 1:
                tile = parts[3] + ((parts[4] & 1) << 8);
                break;
            case 3:
                tile = parts[2] + ((parts[3] & 1) << 8);
                break;
            case 4:
                tile = parts[2] & 0x7F;
                break;
            case 2:
            case 5:
                tile = parts[2];
                break;
            }
            run = runs;
            for (j = 0; j < runCount; j++, run += 3)
            {
                if (tile >= run[0] && tile < run[0] + run[1])
                {
                    out[part] = tile - run[0] + run[2];
                    break;
                }
            }
        }
        out = nextRow;
    }
    if (runs != NULL)
        heap_delete_array(runs);
}

static inline SpriteCallback sprite_callback(struct Sprite *s)
{
    return s->callback;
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
    s32 store;
    s32 idx;

    if (!((sprite->tileJob != NULL && sprite->tileJob->state != UNPACK_DONE) ||
          (sprite->tileMap != NULL && *sprite->tileMap != 1) || (sprite->flags.byte & 0x30)))
    {
        wasDone = sprite->flags.bits.animDone;
        sprite->flags.bits.animDone = 0;
        anim = sprite->animData;
        frameCount = sprite->frameCount;
        time = sprite->animTime;
        left = sprite->frameTime;
        frame = sprite->frame;
        cell = sprite->cell;
        step = sprite->animSpeed;
        if (step < 0)
            step = -step;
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
                    sprite->flags.bits.animDone = wasDone ^ 1;
                }
            }
            else
            {
                frame--;
                if (frame < 0)
                {
                    frame = frameCount - 1;
                    time = 0;
                    sprite->flags.bits.animDone = wasDone ^ 1;
                }
            }
            idx = ANIM_FRAME(frame);
            cell = anim[idx];
            left += anim[idx + 1] << 4;
        }
        store = 1;
        if (sprite->flags.bits.animDone)
        {
            if (sprite->flags.bits.mode == ANIM_HOLD_LAST)
            {
                sprite->flags.bits.hold = 1;
                frame = frameCount - 1;
                idx = ANIM_FRAME(frame);
                cell = anim[idx];
                left = 1;
                time = 0;
            }
            else if (sprite->flags.bits.mode == ANIM_VANISH)
            {
                sprite->flags.bits.hidden = 1;
                store = 0;
            }
        }
        if (store)
        {
            struct CellTable *table =
                (struct CellTable *)((u8 *)sprite->animSet - READ_U16(sprite->animSet->cellsOffset));

            sprite->cellData = (u8 *)table + READ_U16(*(table->cells + cell));
            sprite->animTime = time;
            sprite->frameTime = left;
            sprite->frame = frame;
            sprite->cell = cell;
        }
    }
    {
        SpriteCallback cb = sprite_callback(sprite);

        if (cb != NULL && (sprite->gfx.bits.callAlways || (sprite->flags.byte & 0x28) == 8))
            cb(sprite, sprite->callbackArg);
    }
}

typedef s32 (*MathDivFn)(s32 num, s32 den);

/* Writes an affine matrix to OAM, stretched like the sprite. */
static inline void affine_write(struct GfxAffineSrc *aff, s16 *oam, struct Sprite *obj)
{
    s16 shrink;

    obj_affine_set(aff, oam, 1, 8);
    shrink = obj->stretchX;
    if (shrink != 0x100)
    {
        oam[0] = DIV(oam[0] << 8, shrink);
        oam[8] = DIV(oam[8] << 8, shrink);
    }
    shrink = obj->stretchY;
    if (shrink != 0x100)
    {
        oam[4] = DIV(oam[4] << 8, shrink);
        oam[12] = DIV(oam[12] << 8, shrink);
    }
}

/* Loads the sprite's colours into the palettes of its palMask. */
static inline void load_palettes(struct Sprite *obj)
{
    s32 bit = 0;
    s32 mask = obj->palMask;
    u32 j;

    for (j = 0; j < obj->loadFlags.bits.paletteCount; j++)
    {
        while ((u8)(mask ^ 1) & 1)
        {
            bit++;
            mask >>= 1;
        }
        CpuCopy32(obj->palettes + j * 16, OBJ_PALETTE(bit), 0x20);
        gSys.objPalDirty |= 1 << bit;
        bit++;
        mask >>= 1;
    }
}

/* Puts the parts of a sprite's picture into the OAM nodes from `node` on and returns the next free one,
 * after its graphics are unpacked and its tiles and palettes are on their way to VRAM. count is the
 * number of OBJs drawn so far. */
struct OamNode *sprite_draw(struct Sprite *sprite, struct OamNode *node, u8 *count)
{
    struct GfxAffineSrc affA;
    u8 *cmd;
    struct GfxAffineSrc affB;
    u8 *cur;
    s32 n;
    s32 slot;
    u8 *tiles;
    s32 i;
    u8 op;

    if (sprite->packedTiles != NULL)
    {
        if (sprite->tileJob->state == UNPACK_PENDING)
        {
            s32 size = sprite->gfx.bits.tileCount * 32;
            s32 used = read_packed_length(sprite->packedTiles);
            s32 rest = size - used;

            if (rest > 0)
            {
                CpuFastFill(0, sprite->tiles + used, rest);
                sprite->gfx.bits.tileCount = used / 32;
            }
            submit_unpack_job(sprite->tileJob);
        }
        else if (sprite->tileJob->state == UNPACK_DONE)
        {
            sprite->packedTiles = NULL;
            sprite->flags.bits.tilesReady = gSys.oamSwap + 1;
        }
    }

    if (sprite->tileJob == NULL || sprite->tileJob->state == UNPACK_DONE)
    {
        if (sprite->tileMap != NULL)
        {
            if (*sprite->tileMap != 1)
                return node;
            sprite->vramSize = 0;
        }
        else
        {
            if (sprite->flags.bits.tilesReady != 0)
            {
                if (sprite->flags.bits.tilesReady == 1)
                    dma_copy_or_queue(sprite->tiles, (void *)(0x06010000 + sprite->vramOffset),
                                      sprite->oam.bits.sizeFixed ? sprite->vramSize
                                                                 : sprite->gfx.bits.tileCount * 32,
                                      0x20, 0);
                sprite->flags.bits.tilesReady--;
            }
            if (sprite->tileMap != NULL)
                sprite->vramSize = 0;
        }
        if (!sprite->flags.bits.hidden)
        {
            /* the affine matrix for each mirroring, -1: none */
            s8 slots[4];

            if (sprite->loadFlags.bits.palReady != 0)
            {
                if (sprite->loadFlags.bits.palReady == 1)
                    load_palettes(sprite);
                sprite->loadFlags.bits.palReady--;
            }

            slot = sprite->oam.bits.affineSlot;
            sprite->oam.bits.affineCount = 0;
            if (sprite->tileMap != NULL)
                tiles = sprite->tileMap + (sprite->cell * sprite->maxParts + 1);
            else
                tiles = NULL;

            cur = sprite->cellData;
            n = *cur++;
            if (n & 0x80)
            {
                n &= 0x7F;
                if (!sprite->gfx.bits.sharesAffine)
                {
                    s16 *oam = (s16 *)&gSys.oam[gSys.oamBank][slot * 4].attr3;

                    for (i = 0; i < n; i++, cur += 6)
                    {
                        s16 v;
                        s16 q;
                        u16 a;

                        v = READ_U16(((struct CellAffine *)cur)->scaleX);
                        q = DIV(0x01000000, sprite->scaleX * v);
                        if (sprite->oam.bits.flipX)
                            q = -q;
                        affA.sx = q;
                        v = READ_U16(((struct CellAffine *)cur)->scaleY);
                        q = DIV(0x01000000, sprite->scaleY * v);
                        if (sprite->oam.bits.flipY)
                            q = -q;
                        affA.sy = q;
                        v = READ_U16(((struct CellAffine *)cur)->rotation);
                        if (sprite->oam.bits.flipX)
                            v = -v;
                        if (sprite->oam.bits.flipY)
                            v = -v;
                        a = sprite->rotation - v;
                        affA.theta = a;
                        affine_write(&affA, oam, sprite);
                        oam += 16;
                        slot++;
                        sprite->oam.bits.affineCount++;
                    }
                }
                else
                {
                    cur += n * 6;
                    slot += n;
                    sprite->oam.bits.affineCount += n;
                }
                n = *cur++;
            }

            op = *cur++;

            cmd = cur;
            *(s32 *)slots = -1;
            sprite->oamNodes = node;
            node = gDrawPartsRoutines[op](node, sprite, &cmd, n, tiles, slots, slot, count);
            cur = cmd;

            if (!sprite->gfx.bits.sharesAffine)
            {
                u8 *oamBase = (u8 *)&gSys.oam[gSys.oamBank][0].attr3;

                for (i = 0; i < 4; i++)
                {
                    s16 *oam;
                    s16 pa;
                    s16 pd;

                    if (slots[i] == -1)
                        continue;
                    oam = (s16 *)(oamBase + slots[i] * 32);
                    pa = sprite->scaleX;
                    if (pa != 0x100)
                        pa = DIV(0x10000, pa);
                    if (i & 1)
                        pa = -pa;
                    affB.sx = pa;
                    pd = sprite->scaleY;
                    if (pd != 0x100)
                        pd = DIV(0x10000, pd);
                    if (i & 2)
                        pd = -pd;
                    affB.sy = pd;
                    affB.theta = sprite->rotation;
                    affine_write(&affB, oam, sprite);
                }
            }

            if (tiles != NULL)
            {
                u8 *list = gSys.oamSwap ? sprite->dmaList : cur;
                u32 acc = 0;
                u32 noDma = sprite->gfx.bits.sharesTiles;

                if (list != NULL)
                {
                    s32 cnt = *list++;
                    u32 vram = sprite->vramOffset;

                    for (i = 0; i < cnt; i++, list += 3)
                    {
                        s32 tile = list[0] | ((list[1] & 3) << 8);
                        s32 len = list[2] * 0x20;

                        if (!noDma)
                            dma_copy_or_queue(sprite->tiles + tile * 0x20, (void *)(0x06010000 + vram), len,
                                              0x20, 0);
                        vram += len;
                        acc += len;
                    }
                }
                sprite->vramSize = acc;
                sprite->dmaList = gSys.oamSwap ? cur : NULL;
            }
        }
    }
    return node;
}

/* The parts of a cell come in six formats, one for each of the drawing routines below. Offsets are
 * from the origin of the sprite. The low bits of the matrix number double as the part's own mirroring (bit 0 left-right, bit 1
 * upside down) when it does not bring a matrix. */

/* The lowest bit of v's low byte is clear. */
static inline u32 low_byte_bit_clear(s32 v)
{
    return ((u8)v ^ 1) & 1;
}

/* Both factors of a pair (scaleX and scaleY, stretchX and stretchY) in one compare */
#define FACTORS(x) (*(u32 *)&(x))
#define FACTORS_ONE 0x01000100

/* Affine mode of a part (attribute 0) */
#define AFFINE_OFF 0
#define AFFINE_ON 1
#define AFFINE_DOUBLE 3 /* drawn in a box of twice the size */

/* Scales a part's offset, so that its sprite still ends up around the same centre. */
#define SCALE_OFFSET(pos, size, scale)              \
    if ((scale) != 0x100)                           \
    {                                               \
        size <<= 8;                                 \
        pos *= (scale);                             \
        pos -= (size - size * (scale) / 0x100) / 2; \
        pos /= 0x100;                               \
        size /= 0x100;                              \
    }

/* Turns a part's offset around the origin of its sprite. */
#define ROTATE_OFFSET(x, y, w, h, angle)                                                       \
    {                                                                                          \
        s16 turn = (angle);                                                                    \
                                                                                               \
        if (turn != 0)                                                                         \
        {                                                                                      \
            s32 halfW = w / 2;                                                                 \
            s32 halfH = h / 2;                                                                 \
            u32 step = (u16)turn >> 8;                                                         \
            s32 centerX = x + halfW;                                                           \
            s32 centerY = y + halfH;                                                           \
                                                                                               \
            x = (centerX * gCosineTable[step] + centerY * gSineTable[step]) / 0x4000 - halfW;  \
            y = (-centerX * gSineTable[step] + centerY * gCosineTable[step]) / 0x4000 - halfH; \
        }                                                                                      \
    }

/* The place of a part on the screen: scaled, mirrored, turned and stretched like its sprite.
 * w and h become those of the box it is drawn in. */
#define PLACE_PART(obj, dx, dy, w, h, affine)        \
    {                                                \
        SCALE_OFFSET(dx, w, (obj)->scaleX)           \
        if ((obj)->oam.bits.flipX)                   \
            dx = -dx - w;                            \
        SCALE_OFFSET(dy, h, (obj)->scaleY)           \
        if ((obj)->oam.bits.flipY)                   \
            dy = -dy - h;                            \
        ROTATE_OFFSET(dx, dy, w, h, (obj)->rotation) \
        if (FACTORS((obj)->stretchX) != FACTORS_ONE) \
        {                                            \
            s32 stretch = (obj)->stretchX;           \
            s32 stretchV;                            \
                                                     \
            dx = dx * stretch / 0x100;               \
            dx -= (w - w * stretch / 0x100) / 2;     \
            stretchV = (obj)->stretchY;              \
            dy = dy * stretchV / 0x100;              \
            dy -= (h - h * stretchV / 0x100) / 2;    \
        }                                            \
        if ((affine) == AFFINE_DOUBLE)               \
        {                                            \
            dx -= w / 2;                             \
            dy -= h / 2;                             \
            w <<= 1;                                 \
            h <<= 1;                                 \
        }                                            \
        dx += (obj)->x;                              \
        dy += (obj)->y;                              \
    }

#define PART_ON_SCREEN(x, y, w, h) ((x) >= -(w) && (x) <= 0xEF && (y) >= -(h) && (y) <= 0x9F)

/* The affine mode of the parts: AFFINE_DOUBLE as soon as the sprite gets larger or is turned */
#define NEEDS_DOUBLE(obj)                                                                \
    (((obj)->rotation != 0 && !(obj)->gfx.bits.noDoubleSize) || (obj)->scaleX > 0x100 || \
     (obj)->scaleY > 0x100 || (obj)->stretchX > 0x100 || (obj)->stretchY > 0x100)

#define FIND_AFFINE_MODE(mode, obj)                 \
    if (NEEDS_DOUBLE(obj))                          \
        mode = AFFINE_DOUBLE;                       \
    else if (FACTORS((obj)->scaleX) != FACTORS_ONE) \
        mode = AFFINE_ON;                           \
    else                                            \
        mode = FACTORS((obj)->stretchX) != FACTORS((obj)->scaleX);

/* FIND_AFFINE_MODE that also makes the parts of a turned sprite affine */
#define FIND_AFFINE_MODE_TURNED(mode, obj)                                 \
    if (NEEDS_DOUBLE(obj))                                                 \
        mode = AFFINE_DOUBLE;                                              \
    else                                                                   \
    {                                                                      \
        mode = AFFINE_ON;                                                  \
        if ((obj)->rotation == 0 && FACTORS((obj)->scaleX) == FACTORS_ONE) \
            mode = FACTORS((obj)->stretchX) != FACTORS((obj)->scaleX);     \
    }

/* Gives a mirroring (bit 0 left-right, bit 1 upside down) its affine matrix, if it has none yet. */
#define CLAIM_AFFINE_SLOT(obj, slots, mirror, next) \
    if ((slots)[mirror] == -1)                      \
    {                                               \
        (slots)[mirror] = next;                     \
        next++;                                     \
        (obj)->oam.bits.affineCount++;              \
    }

/* attribute 2 palettes that the parts choose from: the ones in the sprite's palMask */
static inline void collect_palettes(u16 *slots, struct Sprite *obj)
{
    u16 *slot = slots;
    s32 i = 0;
    s32 mask = obj->palMask;

    while (mask != 0)
    {
        if (mask & 1)
        {
            *slot = i << 12;
            slot++;
        }
        i++;
        mask >>= 1;
    }
}

/* The same for sprites with a single palette */
#define FIND_ONLY_PALETTE(palette, obj)  \
    {                                    \
        s32 mask;                        \
                                         \
        palette = 0;                     \
        mask = (obj)->palMask;           \
        while (low_byte_bit_clear(mask)) \
        {                                \
            palette++;                   \
            mask >>= 1;                  \
        }                                \
        palette <<= 12;                  \
    }

/* Draws parts of format 0 (see OamPart6). */
struct OamNode *draw_parts_format0(struct OamNode *node, struct Sprite *obj, u8 **cells, s32 count, u8 *tiles,
                                   s8 *matrices, u32 nextMatrix, u8 *drawn)
{
    u16 palettes[16];
    u8 priorities[4];
    s32 mode;
    struct OamPart6 *part;
    s32 i;
    s32 partMode;
    s32 affine;
    s32 mirror;
    s32 w, h, dx, dy;
    const u8 *size;
    s32 attr0;
    s32 palette;
    s32 tile;

    collect_palettes(palettes, obj);
    FIND_AFFINE_MODE(mode, obj)

    priorities[0] = obj->priority.bits.prio0;
    priorities[1] = obj->priority.bits.prio1;
    priorities[2] = obj->priority.bits.prio2;
    priorities[3] = obj->priority.bits.prio3;

    part = (struct OamPart6 *)*cells;

    for (i = 0; i < count; i++, part++)
    {
        union
        {
            u8 v;
        } __attribute__((packed)) f1;

        partMode = part->attr0High & 3;
        affine = AFFINE_DOUBLE;
        f1.v = part->attr0High;
        if (mode != AFFINE_DOUBLE)
        {
            affine = mode;
            if (partMode != AFFINE_OFF)
                affine = partMode;
        }
        size = gOamSizeTable + (((f1.v >> 6) << 3) + ((part->attr1High >> 6) << 1));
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

        PLACE_PART(obj, dx, dy, w, h, affine)
        if (PART_ON_SCREEN(dx, dy, w, h))
        {
            s32 prioBits;
            struct OamNode *oam;

            prioBits = priorities[(part->attr2High >> 2) & 3] << 10;
            node->key = (prioBits << 20) | (obj->depth << 14) | (*drawn << 7) | i;
            (*drawn)++;

            if (affine != AFFINE_OFF && partMode == AFFINE_OFF)
            {
                mirror = ((part->attr1High >> 4) & 3) ^ (obj->oam.bits.flipX | (obj->oam.bits.flipY << 1));
                CLAIM_AFFINE_SLOT(obj, matrices, mirror, nextMatrix)
            }

            node->attr3 = 0;
            oam = node;
            if (obj->oam.bits.objMode != 0)
            {
                attr0 = obj->oam.bits.objMode << 10;
                f1.v = part->attr0High;
            }
            else
            {
                f1.v = part->attr0High;
                attr0 = (f1.v & 0xC) << 8;
            }
            attr0 |= (((f1.v & 0xF0) | affine) << 8) | (obj->oam.bits.mosaic << 12);
            attr0 |= dy & 0xFF;
            oam->attr0 = attr0;

            if (affine != AFFINE_OFF)
            {
                s32 sizeBits = (part->attr1High & 0xC0) << 8;
                s32 x9 = dx & 0x1FF;
                s32 rot;

                if (partMode == AFFINE_OFF)
                    rot = matrices[mirror] << 9;
                else
                    rot = (obj->oam.bits.affineSlot + ((part->attr1High & 0x3E) >> 1)) << 9;
                oam->attr1 = rot | sizeBits | x9;
            }
            else
            {
                s32 v = (part->attr1High & 0xC0) | ((part->attr1High & 0x10) ^ (obj->oam.bits.flipX << 4));

                oam->attr1 =
                    ((v | ((part->attr1High & 0x20) ^ (obj->oam.bits.flipY << 5))) << 8) | (dx & 0x1FF);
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
    struct OamPart5 *part;
    s32 i;
    s32 partMode;
    s32 affine;
    s32 mirror;
    s32 w, h, dx, dy;
    const u8 *size;
    s32 palette;
    s32 tile;

    collect_palettes(palettes, obj);
    FIND_AFFINE_MODE(mode, obj)

    part = (struct OamPart5 *)*cells;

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

        PLACE_PART(obj, dx, dy, w, h, affine)
        if (PART_ON_SCREEN(dx, dy, w, h))
        {
            struct OamNode *oam;

            if ((part->flags >> 1) & 1)
                prio = obj->priority.bits.prio1 << 10;
            else
                prio = ((u32)obj->priority.byte << 30) >> 20;
            node->key = (prio << 20) | (obj->depth << 14) | (*drawn << 7) | i;
            (*drawn)++;

            if (affine != AFFINE_OFF && partMode == AFFINE_OFF)
            {
                mirror = ((part->form >> 2) & 3) ^ (obj->oam.bits.flipX | (obj->oam.bits.flipY << 1));
                CLAIM_AFFINE_SLOT(obj, matrices, mirror, nextMatrix)
            }

            node->attr3 = 0;
            oam = node;
            oam->attr0 = (obj->oam.half & 0x3C00) | ((part->flags & 0xC0) << 8) | (affine << 8) | (dy & 0xFF);

            if (affine != AFFINE_OFF)
            {
                s32 sizeBits = (part->flags & 0x30) << 10;
                s32 xLow = dx & 0x1FF;
                s32 rot;

                if (partMode == AFFINE_OFF)
                    rot = matrices[mirror];
                else
                    rot = obj->oam.bits.affineSlot + (part->form & 0xF);
                oam->attr1 = (rot << 9) | sizeBits | xLow;
            }
            else
            {
                s32 sizeBits = part->flags & 0x30;
                s32 hvFlags = (part->form & 4) ^ (obj->oam.bits.flipX << 2);

                hvFlags |= (part->form & 8) ^ (obj->oam.bits.flipY << 3);
                node->attr1 = ((sizeBits | hvFlags) << 10) | (dx & 0x1FF);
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
    struct OamPart *part;
    s32 i;
    u32 flags;
    s32 mirror;
    s32 w, h, dx, dy;
    const u8 *size;
    s32 attr0;
    s32 palette;
    s32 tile;

    collect_palettes(palettes, obj);
    FIND_AFFINE_MODE_TURNED(mode, obj)

    prio = obj->priority.bits.prio0 << 10;
    part = (struct OamPart *)*cells;

    for (i = 0; i < count; i++, part++)
    {
        flags = part->flags;
        size = gOamSizeTable + ((flags >> 4) << 1);
        w = size[0];
        h = size[1];
        dx = part->dx;
        dy = part->dy;

        PLACE_PART(obj, dx, dy, w, h, mode)
        if (PART_ON_SCREEN(dx, dy, w, h))
        {
            struct OamNode *oam;

            node->key = (prio << 20) | (obj->depth << 14) | (*drawn << 7) | i;
            (*drawn)++;

            if (mode != AFFINE_OFF)
            {
                u8 form = flags >> 2;

                mirror = (form & 3) ^ (obj->oam.bits.flipX | (obj->oam.bits.flipY << 1));
                CLAIM_AFFINE_SLOT(obj, matrices, mirror, nextMatrix)
            }

            node->attr3 = 0;
            oam = node;
            attr0 = (obj->oam.half & 0x3C00) | ((flags & 0xC0) << 8) | (mode << 8) | (dy & 0xFF);
            oam->attr0 = attr0;

            if (mode != AFFINE_OFF)
            {
                s32 v = ((flags & 0x30) << 10) | (matrices[mirror] << 9);

                node->attr1 = v | (dx & 0x1FF);
            }
            else
            {
                s32 v = ((flags & 0x3C) ^ ((obj->oam.bits.flipX << 2) | (obj->oam.bits.flipY << 3))) << 10;

                node->attr1 = v | (dx & 0x1FF);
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
    struct OamPart *part;
    s32 i;
    u32 flags;
    s32 mirror;
    s32 w, h, dx, dy;
    const u8 *size;
    s32 attr0;
    s32 tile;

    FIND_ONLY_PALETTE(palette, obj)
    FIND_AFFINE_MODE_TURNED(mode, obj)

    part = (struct OamPart *)*cells;

    for (i = 0; i < count; i++, part++)
    {
        flags = part->flags;
        size = gOamSizeTable + ((flags >> 4) << 1);
        w = size[0];
        h = size[1];
        dx = part->dx;
        dy = part->dy;

        PLACE_PART(obj, dx, dy, w, h, mode)
        if (PART_ON_SCREEN(dx, dy, w, h))
        {
            struct OamNode *oam;

            if ((flags >> 1) & 1)
                prio = obj->priority.bits.prio1 << 10;
            else
                prio = obj->priority.bits.prio0 << 10;
            node->key = (prio << 20) | (obj->depth << 14) | (*drawn << 7) | i;
            (*drawn)++;

            if (mode != AFFINE_OFF)
            {
                u8 form = flags >> 2;

                mirror = (form & 3) ^ (obj->oam.bits.flipX | (obj->oam.bits.flipY << 1));
                CLAIM_AFFINE_SLOT(obj, matrices, mirror, nextMatrix)
            }

            node->attr3 = 0;
            oam = node;
            attr0 = (obj->oam.half & 0x3C00) | ((flags & 0xC0) << 8) | (mode << 8) | (dy & 0xFF);
            oam->attr0 = attr0;

            if (mode != AFFINE_OFF)
            {
                s32 v = ((flags & 0x30) << 10) | (matrices[mirror] << 9);

                node->attr1 = v | (dx & 0x1FF);
            }
            else
            {
                s32 v = ((flags & 0x3C) ^ ((obj->oam.bits.flipX << 2) | (obj->oam.bits.flipY << 3))) << 10;

                node->attr1 = v | (dx & 0x1FF);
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
    struct OamPart3 *part;
    s32 i;
    u8 x;
    u8 y;
    u8 tileBits;
    s32 w, h, dx, dy;
    s32 offMask;
    s32 offSign;
    const u8 *size;
    s32 tile;

    FIND_ONLY_PALETTE(palette, obj)
    FIND_AFFINE_MODE_TURNED(mode, obj)
    prio = obj->priority.bits.prio0 << 10;
    part = (struct OamPart3 *)*cells;
    offMask = 0x3F;
    offSign = 0x20;
    for (i = 0; i < count; i++, part++)
    {
        x = part->x;
        y = part->y;
        tileBits = part->tile;
        size = gOamSizeTable + (((x >> 6) << 3) + ((y >> 6) << 1));
        w = size[0];
        h = size[1];
        dx = x & offMask;
        if (dx & offSign)
            dx |= ~0x3F;
        dy = y & offMask;
        if (dy & offSign)
            dy |= ~0x3F;
        PLACE_PART(obj, dx, dy, w, h, mode)
        if (PART_ON_SCREEN(dx, dy, w, h))
        {
            struct OamNode *oam;
            u32 mirror;

            node->key = (prio << 20) | (obj->depth << 14) | (*drawn << 7) | i;
            (*drawn)++;
            mirror = (tileBits >> 7) ^ (obj->oam.bits.flipX | (obj->oam.bits.flipY << 1));
            if (mode != AFFINE_OFF)
            {
                CLAIM_AFFINE_SLOT(obj, matrices, mirror, nextMatrix)
            }
            node->attr3 = 0;
            oam = node;
            oam->attr0 = (obj->oam.half & 0x3C00) | ((x & 0xC0) << 8) | (mode << 8) | (dy & 0xFF);
            if (mode != AFFINE_OFF)
                node->attr1 = ((y & 0xC0) << 8) | (matrices[mirror] << 9) | (dx & 0x1FF);
            else
                node->attr1 = ((y & 0xC0) << 8) | (mirror << 12) | (dx & 0x1FF);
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
    struct OamPart3 *part;
    s32 i;
    u8 x;
    u8 y;
    u8 tileBits;
    s32 w, h, dx, dy;
    s32 offMask;
    s32 offSign;
    const u8 *size;
    s32 tile;

    FIND_ONLY_PALETTE(palette, obj)
    FIND_AFFINE_MODE_TURNED(mode, obj)
    prio = obj->priority.bits.prio0 << 10;
    part = (struct OamPart3 *)*cells;
    offMask = 0x3F;
    offSign = 0x20;
    for (i = 0; i < count; i++, part++)
    {
        x = part->x;
        y = part->y;
        tileBits = part->tile;
        size = gOamSizeTable + (((x >> 6) << 3) + ((y >> 6) << 1));
        w = size[0];
        h = size[1];
        dx = x & offMask;
        if (dx & offSign)
            dx |= ~0x3F;
        dy = y & offMask;
        if (dy & offSign)
            dy |= ~0x3F;
        PLACE_PART(obj, dx, dy, w, h, mode)
        if (PART_ON_SCREEN(dx, dy, w, h))
        {
            struct OamNode *oam;
            u32 mirror;

            node->key = (prio << 20) | (obj->depth << 14) | (*drawn << 7) | i;
            (*drawn)++;
            mirror = obj->oam.bits.flipX | (obj->oam.bits.flipY << 1);
            if (mode != AFFINE_OFF)
            {
                CLAIM_AFFINE_SLOT(obj, matrices, mirror, nextMatrix)
            }
            node->attr3 = 0;
            oam = node;
            oam->attr0 = (obj->oam.half & 0x3C00) | ((x & 0xC0) << 8) | (mode << 8) | (dy & 0xFF);
            if (mode != AFFINE_OFF)
                node->attr1 = ((y & 0xC0) << 8) | (matrices[mirror] << 9) | (dx & 0x1FF);
            else
                node->attr1 = ((y & 0xC0) << 8) | (mirror << 12) | (dx & 0x1FF);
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
