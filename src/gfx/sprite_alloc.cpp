/* Making, changing and deleting sprites, their order in OAM, and their place in VRAM: blocks of tiles, tile
 * maps and palettes, shared where possible. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "struct/anim_set.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/unpack_job.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/unpack.h"

extern struct BlockRec gFirstSpriteBlock;

#define SPRITE_HEAP_SIZE 0x3FFB8 /* all of EWRAM below gObjLists */

/* Sprite.animSetId as its two bytes, which are compared one by one */
struct IdBytes
{
    u8 low;
    u8 high;
};

extern const struct AnimSet *const *const gAnimSets[];
extern u8 *gSpritePaletteCounts[];

static struct Sprite *sprite_find_sharer(struct Sprite *obj, u32 mode);
static void *sprite_block_find(u32 kind, u8 sub, u16 id);
static void sprite_alloc_blocks(struct Sprite *obj, const u8 *tileSrc, const struct AnimSet *set,
                                u16 *palettes, s32 tileBytes, s32 mapSize, s32 unpacked, s32 keepsVram);
static void sprite_free_blocks(struct Sprite *obj);

/* Sets up the sprite list and the sprite heap. The OBJ VRAM below vramEnd, the palettes below firstPalette
 * and the affine matrices below firstAffine are not for sprites. routines: a bit for each drawing routine
 * that is to run from RAM; bit 7: the OAM nodes go into heap pool 0. */
void sprites_init(u16 vramEnd, u8 firstPalette, u8 firstAffine, u8 routines)
{
    struct ObjListHead *list = &gObjLists;
    struct BlockRec *block = &gFirstSpriteBlock;
    s32 i;

    gActiveObjList = list;
    block->next = NULL;
    block->prev = NULL;
    block->size = SPRITE_HEAP_SIZE;
    block->kind = 0;

    MEM_FILL(0, list, sizeof(*list));
    list->vramEnd = list->initialVramEnd = vramEnd;
    list->initialPalette = list->firstPalette = firstPalette;
    list->initialAffine = list->firstAffine = firstAffine;
    list->firstBlock = block;

    for (i = 0; i < 16; i++)
        list->palSlots[i] |= OBJ_SLOT_FREE;

    list->oamNodes = new ((routines >> 7) ^ 1, "OAME", 0) OamNode[OAM_NODE_COUNT];
    sprite_routines_init(routines);
    oam_nodes_link(list->oamNodes, OAM_NODE_COUNT);
}

/* Gives every loaded sprite its affine matrices and its place in VRAM for this frame and adds its parts to
 * the OAM nodes. Sprites that look the same share both, if the list's mode says so. */
void sprites_draw(void)
{
    struct ObjListHead *list = &gObjLists;
    struct Sprite *obj = list->first;
    struct Sprite *earlier;
    u16 vramNext;
    u8 affineNext;
    struct OamNode *node;
    s32 sharesAffine;
    s32 sharesTiles;

    list->oamUsed = 0;
    gClearOamNodes(list->oamNodes, OAM_NODE_COUNT);

    if (obj != NULL)
    {
        vramNext = list->vramEnd;
        affineNext = list->firstAffine;
        node = list->oamNodes->next;
        do
        {
            if (obj->loaded)
            {
                if (list->mode & LIST_SHARES_AFFINE)
                {
                    sharesAffine = 0;
                    earlier = list->first;
                    while (earlier != obj)
                    {
                        if (!earlier->hidden && earlier->bank == obj->bank &&
                            ((struct IdBytes *)&earlier->animSetId)->low ==
                                ((struct IdBytes *)&obj->animSetId)->low &&
                            ((struct IdBytes *)&earlier->animSetId)->high ==
                                ((struct IdBytes *)&obj->animSetId)->high &&
                            earlier->cell == obj->cell && earlier->scaleX == obj->scaleX &&
                            earlier->scaleY == obj->scaleY && earlier->stretchX == obj->stretchX &&
                            earlier->stretchY == obj->stretchY && earlier->rotation == obj->rotation &&
                            earlier->flipX == obj->flipX && earlier->flipY == obj->flipY)
                        {
                            sharesAffine = 1;
                            break;
                        }

                        earlier = earlier->next;
                        if (earlier == NULL)
                            break;
                    }

                    if (sharesAffine)
                    {
                        obj->affineSlot = earlier->affineSlot;
                        obj->sharesAffine = 1;
                    }
                    else
                    {
                        obj->affineSlot = affineNext;
                        obj->sharesAffine = 0;
                    }
                }
                else
                {
                    obj->affineSlot = affineNext;
                    obj->sharesAffine = 0;
                }

                sharesTiles = 0;

                if (obj->tileMap != NULL)
                {
                    if (list->mode & LIST_SHARES_TILES)
                    {
                        earlier = list->first;
                        while (earlier != obj)
                        {
                            if (earlier->tileJob->state == UNPACK_DONE && !earlier->hidden &&
                                earlier->bank == obj->bank && earlier->tilesId == obj->tilesId &&
                                earlier->animSetId == obj->animSetId && earlier->cell == obj->cell)
                            {
                                sharesTiles = 1;
                                break;
                            }

                            earlier = earlier->next;
                            if (earlier == NULL)
                                break;
                        }

                        if (sharesTiles)
                        {
                            obj->vramOffset = earlier->vramOffset;
                            obj->sharesTiles = 1;
                        }
                        else
                        {
                            obj->vramOffset = vramNext;
                            obj->sharesTiles = 0;
                        }
                    }
                    else
                    {
                        obj->vramOffset = vramNext;
                        obj->sharesTiles = 0;
                    }
                }

                node = sprite_draw(obj, node, &list->oamUsed);
                affineNext += obj->affineCount;
                if (obj->tileMap != NULL && !sharesTiles)
                    vramNext += obj->vramSize;
            }

            obj = obj->next;
        } while (obj != NULL);

        list->oamCur = node;
    }
}

/* Frees the sprite list and the drawing routines in RAM (opposite of sprites_init). */
void sprites_free(void)
{
    void *buf = gObjLists.oamNodes;

    delete[] buf;
    sprite_routines_free();
    gActiveObjList = NULL;
}

/* Steps the animations of all sprites. One that has ended can hide or free its sprite (Sprite.mode). */
void sprites_step_anims(void)
{
    struct Sprite *obj = gObjLists.first;
    struct Sprite *next;

    while (obj != NULL)
    {
        next = obj->next;

        if (obj->loaded)
        {
            sprite_step_anim(obj);
            if (obj->animDone)
            {
                if (obj->endMode == ANIM_VANISH)
                    sprite_turn_off(obj);
                else if (obj->endMode == ANIM_DELETE)
                    sprite_delete(obj);
            }
        }

        obj = next;
    }
}

/* Hides a sprite and gives back the palettes that nobody else uses. */
static void sprite_hide(struct Sprite *obj)
{
    obj->hidden = 1;
    if (sprite_find_sharer(obj, SHARES_PALETTE) == NULL)
    {
        u16 *slot = gObjLists.palSlots;
        s32 mask = obj->palMask;
        while (mask != 0)
        {
            if ((*slot & PAL_SLOT_AUTO_FREE) && (mask & 1))
                *slot = OBJ_SLOT_FREE;
            slot++;
            mask >>= 1;
        }
    }
}

/* Hides a sprite that stays on the list; sprite_turn_on brings it back. */
void sprite_turn_off(struct Sprite *obj)
{
    if (!obj->hidden)
    {
        sprite_hide(obj);
    }
}

/* Shows a sprite of the list again, with its palettes. */
void sprite_turn_on(struct Sprite *obj)
{
    s32 result;

    if (obj->hidden)
    {
        obj->hidden = 0;
        obj->endMode = ANIM_LOOP;

        if (obj->palettes != NULL)
        {
            result =
                obj_palettes_load(obj->paletteBank, obj->paletteId, obj->ownPalette, 1, 1, &obj->palMask, -1);
            if (result == PALETTES_FOUND)
                obj->palReady = 0;
            else
                obj->palReady = gSys.oamSwap + 1;
        }
    }
}

/* Takes a sprite out of the list. */
static struct ObjListHead *sprite_unlink(struct Sprite *obj)
{
    struct ObjListHead *list;

    list = &gObjLists;
    struct Sprite *prev;
    struct Sprite *next;
    prev = obj->prev;
    if (prev != NULL)
        prev->next = obj->next;
    else
        list->first = obj->next;
    next = obj->next;
    if (next != NULL)
        next->prev = obj->prev;
    else
        list->last = obj->prev;

    return list;
}

/* Hides a sprite and takes it off the list; sprite_enlist brings it back. */
void sprite_delist(struct Sprite *obj)
{
    struct ObjListHead *list;

    if (!obj->hidden)
    {
        sprite_turn_off(obj);

        list = sprite_unlink(obj);

        obj->next = NULL;
        obj->prev = NULL;
        list->count--;
    }
}

/* A new sprite stands in the middle of the screen in its own size. */
static void sprite_init(struct Sprite *obj)
{
    MEM_FILL(0, obj, sizeof *obj);
    obj->sizeFixed = 1;
    obj->x = SCREEN_WIDTH / 2;
    obj->y = SCREEN_HEIGHT / 2;
    obj->scaleX = FIXED(1);
    obj->scaleY = FIXED(1);
    obj->stretchX = FIXED(1);
    obj->stretchY = FIXED(1);
    obj->hidden = 1;
}

/* Puts a sprite at the end of the list */
static void sprite_append(struct Sprite *sprite)
{
    struct ObjListHead *list;

    list = &gObjLists;

    if (list->first == NULL)
        list->first = sprite;
    else
    {
        sprite->next = list->last->next;
        list->last->next = sprite;
    }
    sprite->prev = list->last;
    list->last = sprite;
    list->count++;
}

/* Makes a sprite from entry `index` of a bank's sprite table (or an id that names its own bank) and
 * appends it to the list; -1 makes an empty one. With withTileMap only the tiles of the current cell are in
 * VRAM. -1 for tiles, vramTiles and mapSize takes as much as the sprite needs, -1 for paletteId its own
 * palettes. */
struct Sprite *sprite_new(u32 bank, u32 index, u32 withTileMap, s32 tiles, s32 vramTiles, s32 mapSize,
                          s32 paletteId)
{
    struct Sprite *obj;
    struct SpriteEntry entry;
    u32 unpacked;
    u32 animSetId;
    u32 tilesId;
    u32 paletteBank;
    const struct AnimSet *set;
    const union TileArchive *archive;
    const u8 *src;
    u32 paletteCount;
    u16 *palettes;
    const struct CellTable *table;
    u32 parts;
    u32 cells;

    if (index != -1)
    {
        if ((index & 0xF000) != 0)
        {
            bank = ((s32)index >> 12) - 1;
            index = index & 0xFFF;
        }

        entry = *(const struct SpriteEntry *)(gSpriteTables[bank] + (index << 2));
        unpacked = entry.unpacked;
        animSetId = entry.animSetId;
        tilesId = entry.tilesId;

        if (paletteId == -1)
        {
            paletteBank = bank;
            paletteId = entry.paletteId;
        }
        else if ((paletteId & 0xF000) != 0)
        {
            paletteBank = (paletteId >> 12) - 1;
            paletteId = paletteId & 0xFFF;
        }
        else
        {
            paletteBank = bank;
        }

        set = gAnimSets[bank][animSetId];
        archive = gTileArchives[bank];
        src = archive->data + *(archive->offsets + tilesId);
        paletteCount = gSpritePaletteCounts[paletteBank][paletteId];
        palettes = (gSys.gbPlayer == 1 && gSpritePalettes[paletteBank] != NULL &&
                    !(gObjLists.mode & LIST_NO_BRIGHT_PALETTES))
                       ? gSpritePalettesBright[paletteBank][paletteId]
                       : gSpritePalettes[paletteBank][paletteId];

        if (tiles == -1)
        {
            s32 minTiles = (set->tileCount[0] | ((set->tileCount[1] & 1) << 8)) + 1;
            s32 dataTiles = (unpacked == 0) ? read_packed_length(src) >> 5 : 0;

            tiles = dataTiles;
            if (tiles < minTiles)
                tiles = minTiles;
        }

        if (vramTiles == -1)
        {
            if (withTileMap == 1)
            {
                vramTiles = set->tileMapOffset[1] >> 1;
                vramTiles++;
            }
            else
            {
                vramTiles = tiles;
            }
        }

        tiles <<= 5;
        vramTiles <<= 5;
        table =
            (const struct CellTable *)((const u8 *)set - (set->cellsOffset[0] | (set->cellsOffset[1] << 8)));
        parts = (set->maxParts & 0x7F) + 1;
        cells = table->count;

        if (mapSize == -1)
            mapSize = parts * cells + 1;
        mapSize = (mapSize + 3) & ~3;

        obj = sprite_block_alloc(BLOCK_SPRITE, sizeof *obj, 0, 0);

        sprite_init(obj);

        obj->paletteCount = paletteCount;
        obj->spriteId = index;
        obj->animSetId = animSetId;
        obj->tilesId = tilesId;
        obj->paletteId = paletteId;
        obj->bank = bank;
        obj->paletteBank = paletteBank;
        obj->vramSize = vramTiles;

        sprite_alloc_blocks(obj, src, set, palettes, tiles, withTileMap == 1 ? mapSize : 0, unpacked, 0);
    }
    else
    {
        obj = sprite_block_alloc(BLOCK_SPRITE, sizeof *obj, 0, 0);

        sprite_init(obj);

        obj->spriteId = SPRITE_ID_NONE;
    }

    sprite_append(obj);

    return obj;
}

/* Gives an existing sprite another entry of the sprite tables; the arguments are those of sprite_new
 * (vramTiles is not used). */
void sprite_change(struct Sprite *obj, u32 bank, u32 index, u32 withTileMap, s32 tiles, s32 vramTiles,
                   s32 mapSize, s32 paletteId)
{
    struct SpriteEntry entry;
    u32 unpacked;
    u32 animSetId;
    u32 tilesId;
    u32 paletteBank;
    const struct AnimSet *set;
    const union TileArchive *archive;
    const u8 *src;
    u32 paletteCount;
    u16 *palettes;
    const struct CellTable *table;
    u32 parts;
    u32 cells;

    if (obj->spriteId != SPRITE_ID_NONE)
    {
        sprite_turn_off(obj);

        sprite_free_blocks(obj);
    }

    if ((index & 0xF000) != 0)
    {
        bank = ((s32)index >> 12) - 1;
        index = index & 0xFFF;
    }

    entry = *(const struct SpriteEntry *)(gSpriteTables[bank] + (index << 2));
    unpacked = entry.unpacked;
    animSetId = entry.animSetId;
    tilesId = entry.tilesId;

    if (paletteId == -1)
    {
        paletteBank = bank;
        paletteId = entry.paletteId;
    }
    else if ((paletteId & 0xF000) != 0)
    {
        paletteBank = (paletteId >> 12) - 1;
        paletteId = paletteId & 0xFFF;
    }
    else
    {
        paletteBank = bank;
    }

    set = gAnimSets[bank][animSetId];
    archive = gTileArchives[bank];
    src = archive->data + *(archive->offsets + tilesId);
    paletteCount = gSpritePaletteCounts[paletteBank][paletteId];
    palettes = (gSys.gbPlayer == 1 && gSpritePalettes[paletteBank] != NULL &&
                !(gObjLists.mode & LIST_NO_BRIGHT_PALETTES))
                   ? gSpritePalettesBright[paletteBank][paletteId]
                   : gSpritePalettes[paletteBank][paletteId];

    if (tiles == -1)
    {
        s32 minTiles = (set->tileCount[0] | ((set->tileCount[1] & 1) << 8)) + 1;
        s32 dataTiles = (unpacked == 0) ? read_packed_length(src) >> 5 : 0;

        tiles = dataTiles;
        if (tiles < minTiles)
            tiles = minTiles;
    }

    if (vramTiles == -1)
        vramTiles = 0;

    tiles <<= 5;
    table = (const struct CellTable *)((const u8 *)set - (set->cellsOffset[0] | (set->cellsOffset[1] << 8)));
    parts = (set->maxParts & 0x7F) + 1;
    cells = table->count;

    if (mapSize == -1)
        mapSize = cells * parts + 1;
    mapSize = (mapSize + 3) & ~3;

    obj->endMode = ANIM_LOOP;
    obj->paletteCount = paletteCount;
    obj->spriteId = index;
    obj->animSetId = animSetId;
    obj->tilesId = tilesId;
    obj->paletteId = paletteId;
    obj->bank = bank;
    obj->paletteBank = paletteBank;

    sprite_alloc_blocks(obj, src, set, palettes, tiles, withTileMap == 1 ? mapSize : 0, unpacked, 1);
}

/* Frees a sprite and everything only it uses. */
void sprite_delete(struct Sprite *obj)
{
    struct ObjListHead *list;

    sprite_turn_off(obj);

    sprite_free_blocks(obj);
    list = sprite_unlink(obj);

    sprite_block_free(obj);
    list->count--;
}

/* Unpacks the tiles of a sprite ahead of time (arguments as for sprite_new) and returns the job. NULL if the
 * ROM has them unpacked, or if they are there already and reuse is not set. */
struct UnpackJob *sprite_load_tiles(u32 bank, u32 index, s32 tiles, u8 reuse)
{
    u32 animSetId;
    u32 tilesId;
    s32 minTiles;
    const struct AnimSet *set;
    const union TileArchive *archive;
    const u8 *src;
    struct UnpackJob *job;

    if ((index & 0xF000) != 0)
    {
        bank = ((s32)index >> 12) - 1;
        index = index & 0xFFF;
    }

    const struct SpriteEntry *entry = (const struct SpriteEntry *)(gSpriteTables[bank] + (index << 2));
    if (!entry->unpacked)
    {
        animSetId = entry->animSetId;
        tilesId = entry->tilesId;
        set = gAnimSets[bank][animSetId];
        archive = gTileArchives[bank];
        src = archive->data + *(archive->offsets + tilesId);

        if (tiles == -1)
        {
            minTiles = (set->tileCount[0] | ((set->tileCount[1] & 1) << 8)) + 1;
            tiles = read_packed_length(src) >> 5;
            if (tiles < minTiles)
                tiles = minTiles;
        }

        tiles <<= 5; /* bytes */

        job = sprite_block_find(BLOCK_TILES, bank, tilesId);
        if (job == NULL)
        {
            job = sprite_block_alloc(BLOCK_TILES, tiles + sizeof *job, bank, tilesId);
            MEM_FILL(0, job, tiles + sizeof *job);
            job->state = UNPACK_PENDING;
            job->src = src;
            job->dst = job + 1;
            job->onDone = NULL;
            submit_unpack_job(job);
        }
        else if (reuse == 0)
        {
            return NULL;
        }

        return job;
    }

    return NULL;
}

/* Makes the tile map of a sprite's animation set ahead of time (arguments as for sprite_new), if the ROM
 * does not have it. NULL if it is there already and reuse is not set. */
void *sprite_load_tile_map(u32 bank, u32 index, s32 mapSize, u8 reuse)
{
    const struct AnimSet *set;
    void *block;
    u32 animSetId;
    u32 tileMapOffset;

    if ((index & 0xF000) != 0)
    {
        bank = ((s32)index >> 12) - 1;
        index = index & 0xFFF;
    }

    animSetId = ((const struct SpriteEntry *)(gSpriteTables[bank] + (index << 2)))->animSetId;
    set = gAnimSets[bank][animSetId];

    tileMapOffset = set->tileMapOffset[0] | (set->tileMapOffset[1] << 8);
    if (tileMapOffset == 0)
    {
        const struct CellTable *table =
            (const struct CellTable *)((const u8 *)set - (set->cellsOffset[0] | (set->cellsOffset[1] << 8)));
        u32 parts = (set->maxParts & 0x7F) + 1;
        u16 cells = table->count;

        if (mapSize == -1)
            mapSize = parts * cells + 1;
        mapSize = (mapSize + 3) & ~3;

        block = sprite_block_find(BLOCK_TILE_MAP, bank & 0xFF, animSetId);
        if (block == NULL)
        {
            block = sprite_block_alloc(BLOCK_TILE_MAP, mapSize, bank & 0xFF, animSetId);
            sprite_make_tile_map(block, set);
        }
        else if (reuse == 0)
        {
            return NULL;
        }
    }
    else
    {
        block = (u8 *)set - tileMapOffset;
    }

    return block;
}

/* Puts the palettes of a sprite palette into OBJ palettes: from `slot` on, with -1 wherever there is room.
 * If they are there already they are shared, unless `own` is set. noCopy: only the slots are taken. outMask
 * gets the OBJ palettes used. */
u32 obj_palettes_load(u32 bank, u32 index, u32 own, u32 noCopy, u32 autoFree, u16 *outMask, s32 slot)
{
    struct ObjListHead *list;
    u16 freeMask;
    u16 found;
    u32 first;
    s32 i;
    s32 count;
    u16 *palettes;
    s32 n;
    u16 *slots;

    list = &gObjLists;
    freeMask = 0;
    found = 0;

    if ((index & 0xF000) != 0)
    {
        bank = ((s32)index >> 12) - 1;
        index = index & 0xFFF;
    }

    slots = list->palSlots;
    first = list->firstPalette;
    for (i = first; i < 16; i++)
    {
        if (slots[i] != OBJ_SLOT_FREE)
        {
            if (slot == -1)
            {
                if (own == 0)
                {
                    u16 slotOwned = slots[i] & PAL_SLOT_OWN;
                    u32 slotBank = (slots[i] >> 10) & 0xF;
                    u32 slotId = slots[i] & 0x3FF;

                    if (bank == slotBank && index == slotId && slotOwned == 0)
                        found |= 1 << i;
                }
            }
            else if (slot == i)
            {
                return PALETTES_NO_ROOM;
            }
        }
        else
        {
            freeMask |= 1 << i;
        }
    }

    if (found == 0)
    {
        count = gSpritePaletteCounts[bank][index];
        palettes = (gSys.gbPlayer == 1 && gSpritePalettes[bank] != NULL &&
                    !(gObjLists.mode & LIST_NO_BRIGHT_PALETTES))
                       ? gSpritePalettesBright[bank][index]
                       : gSpritePalettes[bank][index];
        if (slot == -1)
            slot = first;
        for (n = 0; n < count; n++)
        {
            u32 key = (own << 15) | (autoFree << 14) | (bank << 10) | index;

            while (!(freeMask & (1 << slot)))
            {
                slot++;
                if (slot == 16)
                {
                    *outMask = found;
                    return PALETTES_NO_ROOM;
                }
            }

            found |= 1 << slot;
            slots[slot] = key;

            if (noCopy == 0)
            {
                CpuCopy16(palettes + n * 16, OBJ_PALETTE(slot), PALETTE_SIZE);
                gSys.objPalDirty |= 1 << slot;
            }

            slot++;
        }

        *outMask = found;
        return PALETTES_LOADED;
    }

    *outMask = found;
    return PALETTES_FOUND;
}

/* Puts a hidden sprite back on the list and shows it. */
void sprite_enlist(struct Sprite *obj)
{
    if (obj->hidden)
    {
        if (obj->prev == obj->next)
        {
            sprite_append(obj);
        }

        sprite_turn_on(obj);
    }
}

/* The entry of a sprite in the tables (id as for sprite_new). */
struct SpriteEntry *sprite_entry(u32 bank, u32 index)
{
    if ((index & 0xF000) != 0)
    {
        bank = ((s32)index >> 12) - 1;
        index = index & 0xFFF;
    }

    return (struct SpriteEntry *)(gSpriteTables[bank] + (index << 2));
}

/* Frees the OBJ palettes that hold palette `id` of `bank`; returns their mask. */
u16 obj_palettes_free(u32 bank, u32 id)
{
    struct ObjListHead *list = &gObjLists;
    u16 *slots;
    u16 mask;
    s32 i;
    u32 slotBank;
    u32 slotId;
    slots = list->palSlots;
    mask = 0;
    for (i = list->firstPalette; i < 16; i++)
    {
        if (slots[i] != OBJ_SLOT_FREE)
        {
            slotBank = (slots[i] >> 10) & 0xF;
            slotId = slots[i] & 0x3FF;
            if (bank == slotBank && id == slotId)
            {
                slots[i] = OBJ_SLOT_FREE;
                mask |= 1 << i;
            }
        }
    }
    return mask;
}

/* Frees the OBJ palettes that hold the same sprite palette as `slotIndex`; returns their mask. */
u16 obj_palettes_free_at(u32 slotIndex)
{
    struct ObjListHead *list;
    u16 *slots;
    u32 bank;
    u32 id;
    u16 freedMask;

    list = &gObjLists;
    slots = list->palSlots;
    freedMask = 0;

    if (slots[slotIndex] != OBJ_SLOT_FREE)
    {
        bank = (slots[slotIndex] >> 10) & 0xF;
        id = slots[slotIndex] & 0x3FF;
        freedMask = obj_palettes_free(bank, id);
    }

    return freedMask;
}

/* Finds another sprite that shares something with this one (enum SpriteShare), so that it is freed only with
 * its last user. */
static struct Sprite *sprite_find_sharer(struct Sprite *obj, u32 mode)
{
    struct Sprite *other;

    other = gObjLists.first;
    if (other == NULL)
        return NULL;

    if (mode == SHARES_PALETTE)
    {
        do
        {
            if (other != obj && !other->hidden && !other->ownPalette && other->paletteId == obj->paletteId &&
                other->paletteBank == obj->paletteBank)
            {
                return other;
            }

            other = other->next;
        } while (other != NULL);

        return NULL;
    }

    do
    {
        if (other != obj && other->bank == obj->bank &&
            ((mode == SHARES_TILES && other->tilesId == obj->tilesId) ||
             (mode == SHARES_TILE_MAP && other->animSetId == obj->animSetId) ||
             (mode == SHARES_VRAM && other->vramOffset == obj->vramOffset) ||
             (mode == SHARES_FIXED_VRAM && other->tilesId == obj->tilesId && other->tileMap == NULL)))
        {
            return other;
        }

        other = other->next;
    } while (other != NULL);

    return NULL;
}

/* Finds the block of a kind with this bank and id. */
static void *sprite_block_find(u32 kind, u8 sub, u16 id)
{
    struct BlockRec *rec = gObjLists.firstBlock;

    do
    {
        if (rec->kind == kind && rec->sub == sub && rec->id == id)
            return (u8 *)rec - (rec->size - sizeof(struct BlockRec));
        rec = rec->next;
    } while (rec != NULL);

    return NULL;
}

/* Gives a sprite its tiles and tile map: those of another sprite with the same ones, or new blocks; the ROM
 * can have the tiles unpacked and the map ready. Without a tile map all its tiles get a fixed place in VRAM,
 * unless it keeps the one it has. */
static void sprite_alloc_blocks(struct Sprite *obj, const u8 *tileSrc, const struct AnimSet *set,
                                u16 *palettes, s32 tileBytes, s32 mapSize, s32 unpacked, s32 keepsVram)
{
    struct UnpackJob *job;
    u8 *tileMap;
    u32 tileMapOffset;
    struct Sprite *sharer;

    if (!unpacked)
    {
        job = sprite_block_find(BLOCK_TILES, obj->bank, obj->tilesId);
        if (job == NULL)
        {
            struct UnpackJob *newJob =
                sprite_block_alloc(BLOCK_TILES, tileBytes + sizeof *newJob, obj->bank, obj->tilesId);

            obj->tileJob = newJob;
            obj->packedTiles = tileSrc;
            obj->tiles = (u8 *)(newJob + 1);
            sprite_init_unpack_job(obj);
            obj->ownsTiles = 1;
        }
        else
        {
            obj->tileJob = job;
            obj->packedTiles = job->src;
            obj->tiles = (u8 *)(job + 1);
            obj->ownsTiles = 0;
        }
    }
    else
    {
        obj->tiles = (u8 *)tileSrc;
        obj->tileJob = NULL;
        obj->packedTiles = NULL;
    }

    if (mapSize != 0)
    {
        tileMapOffset = set->tileMapOffset[0] | (set->tileMapOffset[1] << 8);
        if (tileMapOffset == 0)
        {
            tileMap = sprite_block_find(BLOCK_TILE_MAP, obj->bank, obj->animSetId);
            if (tileMap == NULL)
            {
                tileMap = sprite_block_alloc(BLOCK_TILE_MAP, mapSize, obj->bank, obj->animSetId);
                obj->ownsTileMap = 1;
            }
            else
            {
                obj->ownsTileMap = 0;
            }
        }
        else
        {
            tileMap = (u8 *)set - tileMapOffset;
        }

        obj->tileMap = tileMap;
    }
    else if (keepsVram == 0)
    {
        sharer = sprite_find_sharer(obj, SHARES_FIXED_VRAM);
        if (sharer == NULL)
        {
            u16 *vramEnd = &gObjLists.vramEnd;

            obj->vramOffset = *vramEnd;
            *vramEnd = obj->vramOffset + tileBytes;
        }
        else
        {
            obj->vramOffset = sharer->vramOffset;
        }

        obj->tileMap = NULL;
    }

    obj->animSet = set;
    obj->palettes = palettes;
    obj->dmaList = NULL;
}

/* Frees the tiles and the tile map a sprite made; if another sprite shares them, they are now that one's.
 * Its fixed place in VRAM is free again if it was the last one. */
static void sprite_free_blocks(struct Sprite *obj)
{
    struct Sprite *sharer;
    struct ObjListHead *list;

    if (obj->tileJob != NULL && obj->ownsTiles)
    {
        sharer = sprite_find_sharer(obj, SHARES_TILES);
        if (sharer == NULL)
            sprite_block_free(obj->tileJob);
        else
            sharer->ownsTiles = 1;
    }

    if (obj->tileMap != NULL)
    {
        if ((u32)obj->tileMap < ROM_START && obj->ownsTileMap)
        {
            sharer = sprite_find_sharer(obj, SHARES_TILE_MAP);
            if (sharer == NULL)
                sprite_block_free(obj->tileMap);
            else
                sharer->ownsTileMap = 1;
        }
    }
    else
    {
        list = &gObjLists;
        if (obj->vramOffset + obj->vramSize == list->vramEnd && sprite_find_sharer(obj, SHARES_VRAM) == NULL)
            list->vramEnd -= obj->vramSize;
    }
}

/* Frees a block of the sprite heap and joins it with free neighbours. */
void sprite_block_free(void *node)
{
    struct BlockRec *rec;
    struct BlockRec *prev;
    struct BlockRec *next;

    if (node != NULL)
    {
        rec = ((struct BlockRec *)node - 1)->prev; /* from the record of the block below */
        prev = rec->prev;

        next = rec->next;
        rec->kind = BLOCK_FREE;
        if (next != NULL && next->kind == BLOCK_FREE)
        {
            rec->size += next->size;
            rec->next = next->next;
            if (rec->next != NULL)
                rec->next->prev = rec;
        }

        if (prev != NULL && prev->kind == BLOCK_FREE)
        {
            prev->size += rec->size;
            prev->next = rec->next;
            if (prev->next != NULL)
                prev->next->prev = prev;
        }
    }
}

/* Takes the first free block that is big enough from the sprite heap, which grows downwards from gObjLists:
 * each record lies above its payload. */
void *sprite_block_alloc(s32 kind, u32 size, u8 sub, u16 id)
{
    struct BlockRec *block = gObjLists.firstBlock;
    struct BlockRec *rest;
    u8 *payload;
    s32 blockSize;

    size += 15;
    size &= ~15;
    size += sizeof(struct BlockRec);
    do
    {
        blockSize = block->size;
        if (block->kind == BLOCK_FREE && blockSize >= (s32)size)
        {
            if (blockSize >= size + sizeof(struct BlockRec))
            {
                rest = (struct BlockRec *)((u8 *)block - size);
                rest->prev = block;
                rest->next = block->next;
                if (rest->next != NULL)
                    rest->next->prev = rest;

                rest->size = block->size - size;
                rest->kind = BLOCK_FREE;
                block->next = rest;
                block->size = size;
            }
            else
            {
                block->size = blockSize;
            }

            block->kind = kind;
            block->sub = sub;
            block->id = id;
            payload = (u8 *)block - (block->size - sizeof(struct BlockRec));

            switch (kind)
            {
            case BLOCK_SPRITE:
                break;
            case BLOCK_TILES:
                ((struct UnpackJob *)payload)->state = UNPACK_DONE;
                break;
            case BLOCK_TILE_MAP:
                *payload = 0;
                break;
            }

            return payload;
        }

        block = block->next;
    } while (block != NULL);

    return NULL;
}
