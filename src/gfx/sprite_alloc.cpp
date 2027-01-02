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

ObjListHead *gActiveObjList;

/* It has a fixed place in EWRAM, in front of gObjLists. */
#define gFirstSpriteBlock (*(BlockRec *)(EWRAM_END - 0x58))

#define SPRITE_HEAP_SIZE 0x3FFB8 /* all of EWRAM below gObjLists */

#include "data/gfx/sprite_alloc/gSpriteTables_refs.inc"

const SpriteEntry *gSpriteTables[] = {
#include "data/gfx/sprite_alloc/gSpriteTables.inc"
};

#include "data/gfx/sprite_alloc/gAnimSets_refs.inc"

u8 *const *gAnimSets[] = {
#include "data/gfx/sprite_alloc/gAnimSets.inc"
};

#include "data/gfx/sprite_alloc/gTileArchives_refs.inc"

const TileArchive *gTileArchives[] = {
#include "data/gfx/sprite_alloc/gTileArchives.inc"
};

#include "data/gfx/sprite_alloc/gSpritePalettes_refs.inc"

u16 **gSpritePalettes[] = {
#include "data/gfx/sprite_alloc/gSpritePalettes.inc"
};

#include "data/gfx/sprite_alloc/gSpritePalettesBright_refs.inc"

u16 **gSpritePalettesBright[] = {
#include "data/gfx/sprite_alloc/gSpritePalettesBright.inc"
};

#include "data/gfx/sprite_alloc/gSpritePaletteCounts_refs.inc"

u8 *gSpritePaletteCounts[] = {
#include "data/gfx/sprite_alloc/gSpritePaletteCounts.inc"
};

static Sprite *sprite_find_sharer(Sprite *obj, u32 mode);
static void *sprite_block_find(u32 kind, u8 sub, u16 id);
static void sprite_alloc_blocks(Sprite *obj, const u8 *tileSrc, u8 *set, u16 *palettes, s32 tileBytes,
                                s32 mapSize, s32 unpacked, s32 keepsVram);
static void sprite_free_blocks(Sprite *obj);

/* ==========================================================================
 * The sprite list and the sprite heap
 * ========================================================================== */

/* Sets up the sprite list and the sprite heap. The OBJ VRAM below vramEnd, the palettes below firstPalette
 * and the affine matrices below firstAffine are not for sprites. routines: a bit for each drawing routine
 * that is to run from RAM; bit 7: the OAM nodes go into heap pool 0. */
void sprites_init(u16 vramEnd, u8 firstPalette, u8 firstAffine, u8 routines)
{
    ObjListHead *list = &gObjLists;
    BlockRec *block = &gFirstSpriteBlock;

    gActiveObjList = list;
    block->next = NULL;
    block->prev = NULL;
    block->size = SPRITE_HEAP_SIZE;
    block->kind = 0;

    gMemFill(0, list, sizeof(*list));
    list->vramEnd = list->initialVramEnd = vramEnd;
    list->initialPalette = list->firstPalette = firstPalette;
    list->initialAffine = list->firstAffine = firstAffine;
    list->firstBlock = block;

    for (s32 i = 0; i < 16; i++)
        list->palSlots[i] |= OBJ_SLOT_FREE;

    list->oamNodes = new ((routines >> 7) ^ 1, "OAME", 0) OamNode[OAM_NODE_COUNT];
    sprite_routines_init(routines);
    oam_nodes_link(list->oamNodes, OAM_NODE_COUNT);
}

/* ==========================================================================
 * Drawing all sprites for this frame
 * ========================================================================== */

/* Gives every loaded sprite its affine matrices and its place in VRAM for this frame and adds its parts to
 * the OAM nodes. Sprites that look the same share both, if the list's mode says so. */
void sprites_draw(void)
{
    ObjListHead *list = &gObjLists;
    Sprite *obj = list->first;

    /* every frame the OAM is drawn again from the start */
    list->oamUsed = 0;
    gClearOamNodes(list->oamNodes, OAM_NODE_COUNT);

    if (obj != NULL)
    {
        u16 vramNext = list->vramEnd;
        u8 affineNext = list->firstAffine;
        OamNode *node = list->oamNodes->next;

        do
        {
            /* a sprite whose animation is not loaded yet is not drawn */
            if (obj->loaded)
            {
                /* look-alike sprites may share one set of affine matrices */
                if (list->mode & LIST_SHARES_AFFINE)
                {
                    s32 sharesAffine = 0;
                    Sprite *earlier = list->first;

                    while (earlier != obj)
                    {
                        if (!earlier->hidden && earlier->bank == obj->bank &&
                            earlier->animSetId == obj->animSetId &&
                            earlier->animSetId == obj->animSetId && /* twice, as in the original */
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

                s32 sharesTiles = 0;

                /* with a tile map, look-alike sprites may share their tiles in VRAM */
                if (obj->tileMap != NULL)
                {
                    if (list->mode & LIST_SHARES_TILES)
                    {
                        Sprite *earlier = list->first;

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

                /* the parts go into the OAM; the next sprite starts where this one ends */
                node = sprite_draw(obj, node, &list->oamUsed);
                affineNext += obj->affineCount;

                /* a sprite that shares its tiles uses no more VRAM */
                if (obj->tileMap != NULL && !sharesTiles)
                    vramNext += obj->vramSize;
            }

            obj = obj->next;
        } while (obj != NULL);

        list->oamCur = node;
    }
}

/* ==========================================================================
 * Sprite list: steps, hiding and linking
 * ========================================================================== */

/* Frees the sprite list and the drawing routines in RAM (opposite of sprites_init). */
void sprites_free(void)
{
    void *buf = gObjLists.oamNodes;

    delete[] buf;
    sprite_routines_free();
    gActiveObjList = NULL;
}

/* Steps the animations of all sprites. One that has ended can hide or free its sprite (Sprite.endMode). */
void sprites_step_anims(void)
{
    Sprite *obj = gObjLists.first;

    while (obj != NULL)
    {
        Sprite *next = obj->next;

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
static void sprite_hide(Sprite *obj)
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
void sprite_turn_off(Sprite *obj)
{
    if (!obj->hidden)
    {
        sprite_hide(obj);
    }
}

/* Shows a sprite of the list again, with its palettes. */
void sprite_turn_on(Sprite *obj)
{
    if (obj->hidden)
    {
        obj->hidden = 0;
        obj->endMode = ANIM_LOOP;

        if (obj->palettes != NULL)
        {
            s32 result;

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
static ObjListHead *sprite_unlink(Sprite *obj)
{
    ObjListHead *list;

    list = &gObjLists;
    Sprite *next;

    if (obj->prev != NULL)
        obj->prev->next = obj->next;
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
void sprite_delist(Sprite *obj)
{
    if (!obj->hidden)
    {
        sprite_turn_off(obj);
        ObjListHead *list = sprite_unlink(obj);
        obj->next = NULL;
        obj->prev = NULL;
        list->count--;
    }
}

/* A new sprite stands in the middle of the screen in its own size. */
static void sprite_init(Sprite *obj)
{
    gMemFill(0, obj, sizeof *obj);
    obj->sizeFixed = 1;
    obj->x = SCREEN_WIDTH / 2;
    obj->y = SCREEN_HEIGHT / 2;
    obj->scaleX = Q8(1.0);
    obj->scaleY = Q8(1.0);
    obj->stretchX = Q8(1.0);
    obj->stretchY = Q8(1.0);
    obj->hidden = 1;
}

/* Puts a sprite at the end of the list */
static void sprite_append(Sprite *sprite)
{
    ObjListHead *list;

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

/* ==========================================================================
 * Making and changing sprites
 * ========================================================================== */

/* Makes a sprite from entry `index` of a bank's sprite table (or an id that names its own bank) and
 * appends it to the list; -1 makes an empty one. With withTileMap only the tiles of the current cell are in
 * VRAM. -1 for tiles, vramTiles and mapSize takes as much as the sprite needs, -1 for paletteId its own
 * palettes. */
Sprite *sprite_new(u32 bank, s32 index, u32 withTileMap, s32 tiles, s32 vramTiles, s32 mapSize, s32 paletteId)
{
    Sprite *obj;

    if (index != -1)
    {
        u32 unpacked;
        u32 animSetId;
        u32 tilesId;
        u32 paletteBank;

        /* an index with bits 12 to 15 names its own bank (bank + 1) */
        if ((index & 0xF000) != 0)
        {
            bank = (index >> 12) - 1;
            index &= 0xFFF;
        }

        /* the table entry gives the animation set, the tiles and the palette */
        const SpriteEntry *entry = &gSpriteTables[bank][index];
        unpacked = entry->unpacked;
        animSetId = entry->animSetId;
        tilesId = entry->tilesId;

        /* without a palette id the sprite's own palette is used */
        if (paletteId == -1)
        {
            paletteBank = bank;
            paletteId = entry->paletteId;
        }
        else if ((paletteId & 0xF000) != 0)
        {
            paletteBank = (paletteId >> 12) - 1;
            paletteId &= 0xFFF;
        }
        else
        {
            paletteBank = bank;
        }

        /* the animation set and the tile archive of the bank */
        u8 *set = gAnimSets[bank][animSetId];
        const TileArchive *archive = gTileArchives[bank];
        const u8 *src = archive->data + *(archive->offsets + tilesId);
        u32 paletteCount = gSpritePaletteCounts[paletteBank][paletteId];
        u16 *palettes = (gSys.gbPlayer == 1 && gSpritePalettes[paletteBank] != NULL &&
                         !(gObjLists.mode & LIST_NO_BRIGHT_PALETTES))
                            ? gSpritePalettesBright[paletteBank][paletteId]
                            : gSpritePalettes[paletteBank][paletteId];

        /* -1 tiles: the size of the packed data, but at least what the set needs */
        if (tiles == -1)
        {
            s32 minTiles = (set[SET_TILE_COUNT] | ((set[SET_TILE_COUNT + 1] & 1) << 8)) + 1;
            s32 dataTiles = (unpacked == 0) ? read_packed_length(src) >> 5 : 0;

            tiles = dataTiles;
            if (tiles < minTiles)
                tiles = minTiles;
        }

        /* with a tile map, VRAM holds the tiles of one cell only */
        if (vramTiles == -1)
        {
            if (withTileMap == 1)
            {
                /* A bug: the tiles of a cell are in SET_TILE_COUNT + 1. */
                vramTiles = set[SET_TILE_MAP + 1] >> 1;
                vramTiles++;
            }
            else
            {
                vramTiles = tiles;
            }
        }

        /* the tile counts become bytes, 32 per tile */
        tiles <<= 5;
        vramTiles <<= 5;
        u8 *table = set - (set[SET_CELLS] | (set[SET_CELLS + 1] << 8));
        u32 parts = (set[SET_MAX_PARTS] & SET_MAX_PARTS_MASK) + 1;
        u32 cells = table[0];

        /* the tile map: a flag, and one byte per part of every cell */
        if (mapSize == -1)
            mapSize = parts * cells + 1;

        /* the map is padded to whole words */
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
void sprite_change(Sprite *obj, u32 bank, s32 index, u32 withTileMap, s32 tiles, s32 vramTiles, s32 mapSize,
                   s32 paletteId)
{
    u32 unpacked;
    u32 animSetId;
    u32 tilesId;
    u32 paletteBank;

    /* an existing sprite is hidden and gives up its blocks first */
    if (obj->spriteId != SPRITE_ID_NONE)
    {
        sprite_turn_off(obj);
        sprite_free_blocks(obj);
    }

    if ((index & 0xF000) != 0)
    {
        bank = (index >> 12) - 1;
        index &= 0xFFF;
    }

    /* the table entry gives the animation set, the tiles and the palette */
    const SpriteEntry *entry = &gSpriteTables[bank][index];
    unpacked = entry->unpacked;
    animSetId = entry->animSetId;
    tilesId = entry->tilesId;

    /* without a palette id the sprite's own palette is used */
    if (paletteId == -1)
    {
        paletteBank = bank;
        paletteId = entry->paletteId;
    }
    else if ((paletteId & 0xF000) != 0)
    {
        paletteBank = (paletteId >> 12) - 1;
        paletteId &= 0xFFF;
    }
    else
    {
        paletteBank = bank;
    }

    u8 *set = gAnimSets[bank][animSetId];
    const TileArchive *archive = gTileArchives[bank];
    const u8 *src = archive->data + *(archive->offsets + tilesId);
    u32 paletteCount = gSpritePaletteCounts[paletteBank][paletteId];
    u16 *palettes = (gSys.gbPlayer == 1 && gSpritePalettes[paletteBank] != NULL &&
                     !(gObjLists.mode & LIST_NO_BRIGHT_PALETTES))
                        ? gSpritePalettesBright[paletteBank][paletteId]
                        : gSpritePalettes[paletteBank][paletteId];

    /* -1 tiles: the size of the packed data, but at least what the set needs */
    if (tiles == -1)
    {
        s32 minTiles = (set[SET_TILE_COUNT] | ((set[SET_TILE_COUNT + 1] & 1) << 8)) + 1;
        s32 dataTiles = (unpacked == 0) ? read_packed_length(src) >> 5 : 0;

        tiles = dataTiles;
        if (tiles < minTiles)
            tiles = minTiles;
    }

    if (vramTiles == -1)
        vramTiles = 0;

    /* the tile counts become bytes, 32 per tile */
    tiles <<= 5;
    u8 *table = set - (set[SET_CELLS] | (set[SET_CELLS + 1] << 8));
    u32 parts = (set[SET_MAX_PARTS] & SET_MAX_PARTS_MASK) + 1;
    u32 cells = table[0];

    /* the tile map: one byte per part of every cell, and a flag */
    if (mapSize == -1)
        mapSize = cells * parts + 1;
    mapSize = (mapSize + 3) & ~3;

    /* the sprite's animation loops again, and it gets the new entry */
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
void sprite_delete(Sprite *obj)
{
    sprite_turn_off(obj);
    sprite_free_blocks(obj);
    ObjListHead *list = sprite_unlink(obj);
    sprite_block_free(obj);
    list->count--;
}

/* ==========================================================================
 * Unpacking tiles and palettes ahead of time
 * ========================================================================== */

/* Unpacks the tiles of a sprite ahead of time (arguments as for sprite_new) and returns the job. NULL if the
 * ROM has them unpacked, or if they are there already and reuse is not set. */
UnpackJob *sprite_load_tiles(u32 bank, s32 index, s32 tiles, u8 reuse)
{
    UnpackJob *job;

    if ((index & 0xF000) != 0)
    {
        bank = (index >> 12) - 1;
        index &= 0xFFF;
    }

    const SpriteEntry *entry = &gSpriteTables[bank][index];

    /* tiles that the ROM has unpacked already need no job */
    if (!entry->unpacked)
    {
        u32 animSetId = entry->animSetId;
        u32 tilesId = entry->tilesId;
        u8 *set = gAnimSets[bank][animSetId];
        const TileArchive *archive = gTileArchives[bank];
        const u8 *src = archive->data + *(archive->offsets + tilesId);

        /* -1 tiles: the size of the packed data, but at least what the set needs */
        if (tiles == -1)
        {
            s32 minTiles = (set[SET_TILE_COUNT] | ((set[SET_TILE_COUNT + 1] & 1) << 8)) + 1;

            tiles = read_packed_length(src) >> 5;
            if (tiles < minTiles)
                tiles = minTiles;
        }

        tiles <<= 5; /* bytes */

        /* the job is shared when another sprite has the same tiles */
        job = sprite_block_find(BLOCK_TILES, bank, tilesId);
        if (job == NULL)
        {
            job = sprite_block_alloc(BLOCK_TILES, tiles + sizeof *job, bank, tilesId);
            gMemFill(0, job, tiles + sizeof *job);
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
void *sprite_load_tile_map(u32 bank, s32 index, s32 mapSize, u8 reuse)
{
    void *block;

    /* an index with the bank in its top bits: bank and index are split */
    if ((index & 0xF000) != 0)
    {
        bank = (index >> 12) - 1;
        index &= 0xFFF;
    }

    const SpriteEntry *entry = &gSpriteTables[bank][index];
    u32 animSetId = entry->animSetId;

    u8 *set = gAnimSets[bank][animSetId];
    u32 tileMapOffset = set[SET_TILE_MAP] | (set[SET_TILE_MAP + 1] << 8);

    /* the ROM has no tile map for this set: one is made in RAM */
    if (tileMapOffset == 0)
    {
        u8 *table = set - (set[SET_CELLS] | (set[SET_CELLS + 1] << 8));
        u32 parts = (set[SET_MAX_PARTS] & SET_MAX_PARTS_MASK) + 1;
        u16 cells = table[0];

        if (mapSize == -1)
            mapSize = parts * cells + 1;
        mapSize = (mapSize + 3) & ~3;

        /* a tile map of the same set may be in RAM already */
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
        block = set - tileMapOffset;
    }

    return block;
}

/* Puts the palettes of a sprite palette into OBJ palettes: from `slot` on, with -1 wherever there is room.
 * If they are there already they are shared, unless `own` is set. noCopy: only the slots are taken. outMask
 * gets the OBJ palettes used. */
u32 obj_palettes_load(u32 bank, s32 index, u32 own, u32 noCopy, u32 autoFree, u16 *outMask, s32 slot)
{
    ObjListHead *list = &gObjLists;
    u16 freeMask = 0;
    u16 found = 0;

    if ((index & 0xF000) != 0)
    {
        bank = (index >> 12) - 1;
        index &= 0xFFF;
    }

    u16 *slots = list->palSlots;

    u32 first = list->firstPalette;

    /* a palette that is loaded already is shared, unless the caller wants its own */
    for (s32 i = first; i < 16; i++)
    {
        if (slots[i] != OBJ_SLOT_FREE)
        {
            /* no fixed slot: a palette that is loaded already is found for sharing */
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

    /* nothing is shared: the palettes are loaded into free slots */
    if (found == 0)
    {
        s32 count = gSpritePaletteCounts[bank][index];
        u16 *palettes = (gSys.gbPlayer == 1 && gSpritePalettes[bank] != NULL &&
                         !(gObjLists.mode & LIST_NO_BRIGHT_PALETTES))
                            ? gSpritePalettesBright[bank][index]
                            : gSpritePalettes[bank][index];

        /* without a slot the palettes start at the first one of the list */
        if (slot == -1)
            slot = first;

        /* each palette of the sprite goes into the next free slot */
        for (s32 n = 0; n < count; n++)
        {
            u32 key = (own << 15) | (autoFree << 14) | (bank << 10) | index;

            /* the next free slot; when there is none left, there is no room */
            while (!(freeMask & (1 << slot)))
            {
                slot++;
                if (slot == 16)
                {
                    *outMask = found;
                    return PALETTES_NO_ROOM;
                }
            }

            /* the slot gets the key: owner, auto free, bank and index */
            found |= 1 << slot;
            slots[slot] = key;

            /* the colors are copied unless the caller only takes the slots */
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

/* ==========================================================================
 * Freeing palettes and finding shared sprites
 * ========================================================================== */

/* Puts a hidden sprite back on the list and shows it. */
void sprite_enlist(Sprite *obj)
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
const SpriteEntry *sprite_entry(u32 bank, s32 index)
{
    if ((index & 0xF000) != 0)
    {
        bank = (index >> 12) - 1;
        index &= 0xFFF;
    }

    return &gSpriteTables[bank][index];
}

/* Frees the OBJ palettes that hold palette `id` of `bank`; returns their mask. */
u16 obj_palettes_free(u32 bank, u32 id)
{
    ObjListHead *list = &gObjLists;
    u16 mask;
    u16 *slots = list->palSlots;

    mask = 0;

    for (s32 i = list->firstPalette; i < 16; i++)
    {
        if (slots[i] != OBJ_SLOT_FREE)
        {
            u32 slotBank = (slots[i] >> 10) & 0xF;
            u32 slotId = slots[i] & 0x3FF;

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
    u16 freedMask;
    ObjListHead *list = &gObjLists;
    u16 *slots = list->palSlots;

    freedMask = 0;

    if (slots[slotIndex] != OBJ_SLOT_FREE)
    {
        u32 bank = (slots[slotIndex] >> 10) & 0xF;
        u32 id = slots[slotIndex] & 0x3FF;

        freedMask = obj_palettes_free(bank, id);
    }

    return freedMask;
}

/* Finds another sprite that shares something with this one (enum SpriteShare), so that it is freed only with
 * its last user. */
static Sprite *sprite_find_sharer(Sprite *obj, u32 mode)
{
    Sprite *other;

    other = gObjLists.first;
    if (other == NULL)
        return NULL;

    /* a palette is shared by sprites with the same palette and bank, unless they have their own */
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

    /* the other modes look at the tiles, the tile map or the place in VRAM */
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
    BlockRec *rec = gObjLists.firstBlock;

    do
    {
        if (rec->kind == kind && rec->sub == sub && rec->id == id)
            return (u8 *)rec - (rec->size - sizeof(BlockRec));

        rec = rec->next;
    } while (rec != NULL);

    return NULL;
}

/* ==========================================================================
 * Tiles and tile maps of a sprite
 * ========================================================================== */

/* Gives a sprite its tiles and tile map: those of another sprite with the same ones, or new blocks; the ROM
 * can have the tiles unpacked and the map ready. Without a tile map all its tiles get a fixed place in VRAM,
 * unless it keeps the one it has. */
static void sprite_alloc_blocks(Sprite *obj, const u8 *tileSrc, u8 *set, u16 *palettes, s32 tileBytes,
                                s32 mapSize, s32 unpacked, s32 keepsVram)
{
    /* packed tiles: a job unpacks them, or the job of a sprite with the same tiles is used */
    if (!unpacked)
    {
        /* tiles that another sprite has already are shared */
        UnpackJob *job = sprite_block_find(BLOCK_TILES, obj->bank, obj->tilesId);

        if (job == NULL)
        {
            /* new tiles: a block holds the unpack job and room for the tiles, unpacked later */
            UnpackJob *newJob =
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

    /* a sprite with a tile map: the map is in the ROM, or is made in RAM */
    if (mapSize != 0)
    {
        u8 *tileMap;
        u32 tileMapOffset = set[SET_TILE_MAP] | (set[SET_TILE_MAP + 1] << 8);

        /* no map in the ROM: one is made in RAM, shared with sprites of the same set */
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
            tileMap = set - tileMapOffset;
        }

        obj->tileMap = tileMap;
    }
    else if (keepsVram == 0)
    {
        /* a sprite without a map has a fixed place in VRAM, shared if another sprite has one */
        Sprite *sharer = sprite_find_sharer(obj, SHARES_FIXED_VRAM);

        if (sharer == NULL)
        {
            /* the next free place in VRAM is taken by the tiles */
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

    /* the sprite keeps its set, its palettes and no DMA list yet */
    obj->animSet = set;
    obj->palettes = palettes;
    obj->dmaList = NULL;
}

/* Frees the tiles and the tile map a sprite made; if another sprite shares them, they are now that one's.
 * Its fixed place in VRAM is free again if it was the last one. */
static void sprite_free_blocks(Sprite *obj)
{
    /* the tiles are freed with the last sprite that uses them */
    if (obj->tileJob != NULL && obj->ownsTiles)
    {
        Sprite *sharer = sprite_find_sharer(obj, SHARES_TILES);

        if (sharer == NULL)
            sprite_block_free(obj->tileJob);
        else
            sharer->ownsTiles = 1;
    }

    /* a tile map in RAM is freed the same way; one in the ROM is never freed */
    if (obj->tileMap != NULL)
    {
        if ((u32)obj->tileMap < ROM_START && obj->ownsTileMap)
        {
            Sprite *sharer = sprite_find_sharer(obj, SHARES_TILE_MAP);

            if (sharer == NULL)
                sprite_block_free(obj->tileMap);
            else
                sharer->ownsTileMap = 1;
        }
    }
    else
    {
        ObjListHead *list = &gObjLists;

        if (obj->vramOffset + obj->vramSize == list->vramEnd && sprite_find_sharer(obj, SHARES_VRAM) == NULL)
            list->vramEnd -= obj->vramSize;
    }
}

/* ==========================================================================
 * The sprite heap: blocks, allocated and freed
 * ========================================================================== */

/* Frees a block of the sprite heap and joins it with free neighbors. */
void sprite_block_free(void *node)
{
    if (node != NULL)
    {
        BlockRec *rec = ((BlockRec *)node - 1)->prev; /* from the record of the block below */
        BlockRec *prev = rec->prev;
        BlockRec *next = rec->next;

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
void *sprite_block_alloc(s32 kind, s32 size, u8 sub, u16 id)
{
    BlockRec *block = gObjLists.firstBlock;
    u8 *payload;

    /* sizes are rounded up to 16 bytes, and the record is added */
    size += 15;

    size &= ~15;
    size += sizeof(BlockRec);
    do
    {
        s32 blockSize = block->size;

        if (block->kind == BLOCK_FREE && blockSize >= size)
        {
            /* a block that is much bigger is split: the rest stays free */
            if (blockSize >= size + sizeof(BlockRec))
            {
                BlockRec *rest = (BlockRec *)((u8 *)block - size);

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

            /* the block is marked with its kind, owner and id */
            block->kind = kind;
            block->sub = sub;
            block->id = id;
            payload = (u8 *)block - (block->size - sizeof(BlockRec));

            /* a new tile map is empty (0) until it is made */
            switch (kind)
            {
            case BLOCK_SPRITE:
                break;
            case BLOCK_TILES:
                ((UnpackJob *)payload)->state = UNPACK_DONE;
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
