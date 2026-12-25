/* Making, changing and deleting sprites, and their place in VRAM: blocks of tiles, tile maps and palettes,
 * shared where possible. */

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

extern const struct AnimSet *const *const gAnimSets[];
extern u8 *gSpritePaletteCounts[];

/* Takes the bank out of a sprite id that names one. */
#define SPLIT_SPRITE_ID(bank, index)           \
    if (SPRITE_ID_HAS_BANK(index))             \
    {                                          \
        (bank) = SPRITE_ID_BANK((s32)(index)); \
        (index) = SPRITE_ID_NUMBER(index);     \
    }

/* Hides the sprite and gives its palettes back, unless another sprite uses the same ones. */
#define SPRITE_HIDE(obj)                                     \
    {                                                        \
        (obj)->flags.hidden = 1;                             \
        if (sprite_find_sharer(obj, SHARES_PALETTE) == NULL) \
            free_palettes(obj);                              \
    }

/* ==========================================================================
 * Making and changing sprites
 * ========================================================================== */

static inline void free_palettes(struct Sprite *obj)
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

static inline void list_remove(struct ObjListHead *list, struct Sprite *obj)
{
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
}

/* Shows a sprite of the list again, with its palettes. */
void sprite_turn_on(struct Sprite *obj)
{
    s32 result;

    if (obj->flags.hidden)
    {
        obj->flags.hidden = 0;
        obj->flags.mode = ANIM_LOOP;

        if (obj->palettes != NULL)
        {
            result = obj_palettes_load(obj->banks.paletteBank, obj->paletteId, obj->gfx.ownPalette, 1, 1,
                                       &obj->palMask, -1);
            if (result == PALETTES_FOUND)
                obj->loadFlags.palReady = 0;
            else
                obj->loadFlags.palReady = gSys.oamSwap + 1;
        }
    }
}

/* Hides a sprite and takes it off the list; sprite_enlist brings it back. */
void sprite_delist(struct Sprite *obj)
{
    struct ObjListHead *list;

    if (!obj->flags.hidden)
    {
        SPRITE_HIDE(obj)
        list = &gObjLists;
        list_remove(list, obj);
        obj->next = NULL;
        obj->prev = NULL;
        list->count--;
    }
}

static inline void list_append(struct ObjListHead *list, struct Sprite *obj)
{
    if (list->first == NULL)
    {
        list->first = obj;
    }
    else
    {
        obj->next = list->last->next;
        list->last->next = obj;
    }

    obj->prev = list->last;
    list->last = obj;
    list->count++;
}

/* A new sprite stands in the middle of the screen in its own size */
static inline void init_sprite(struct Sprite *obj)
{
    MEM_FILL(0, obj, sizeof *obj);
    obj->oam.sizeFixed = 1;
    obj->x = SCREEN_WIDTH / 2;
    obj->y = SCREEN_HEIGHT / 2;
    obj->scaleX = FIXED(1);
    obj->scaleY = FIXED(1);
    obj->stretchX = FIXED(1);
    obj->stretchY = FIXED(1);
    obj->flags.hidden = 1;
}

/* The palettes of a sprite, on the Game Boy Player the brighter ones if the bank has them */
static inline u16 *sprite_palettes(u32 bank, u32 index)
{
    if (gSys.gbPlayer == 1 && gSpritePalettes[bank] != NULL && !(OBJ_LISTS->mode & LIST_NO_BRIGHT_PALETTES))
        return gSpritePalettesBright[bank][index];
    else
        return gSpritePalettes[bank][index];
}

/* Makes a sprite from entry `index` of a bank's sprite table (or SPRITE_ID, which names its own bank) and
 * appends it to the list; -1 makes an empty one. With withTileMap only the tiles of the current cell are in
 * VRAM. -1 for tiles, vramTiles and mapSize takes as much as the sprite needs, -1 for paletteId its own
 * palettes. */
struct Sprite *sprite_new(u32 bank, u32 index, u32 withTileMap, s32 tiles, s32 vramTiles, s32 mapSize,
                          s32 paletteId)
{
    struct ObjListHead *list;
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
        SPLIT_SPRITE_ID(bank, index)
        entry = *SPRITE_ENTRY(bank, index);
        unpacked = entry.unpacked;
        animSetId = entry.animSetId;
        tilesId = entry.tilesId;

        if (paletteId == -1)
        {
            paletteBank = bank;
            paletteId = entry.paletteId;
        }
        else if (SPRITE_ID_HAS_BANK(paletteId))
        {
            paletteBank = SPRITE_ID_BANK(paletteId);
            paletteId = SPRITE_ID_NUMBER(paletteId);
        }
        else
        {
            paletteBank = bank;
        }

        set = gAnimSets[bank][animSetId];
        archive = gTileArchives[bank];
        src = archive->data + *(archive->offsets + tilesId);
        paletteCount = gSpritePaletteCounts[paletteBank][paletteId];
        palettes = sprite_palettes(paletteBank, paletteId);

        if (tiles == -1)
        {
            s32 minTiles = ANIM_SET_TILES(set);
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
        table = ANIM_SET_CELLS(set);
        parts = ANIM_SET_PARTS(set);
        cells = table->count;

        if (mapSize == -1)
            mapSize = parts * cells + 1;
        mapSize = (mapSize + 3) & ~3;

        obj = sprite_block_alloc(BLOCK_SPRITE, sizeof *obj, 0, 0);
        init_sprite(obj);
        obj->loadFlags.paletteCount = paletteCount;
        obj->spriteId = index;
        obj->animSetId = animSetId;
        obj->tilesId = tilesId;
        obj->paletteId = paletteId;
        obj->banks.bank = bank;
        obj->banks.paletteBank = paletteBank;
        obj->vramSize = vramTiles;

        sprite_alloc_blocks(obj, src, set, palettes, tiles, withTileMap == 1 ? mapSize : 0, unpacked, 0);
    }
    else
    {
        obj = sprite_block_alloc(BLOCK_SPRITE, sizeof *obj, 0, 0);
        init_sprite(obj);
        obj->spriteId = SPRITE_ID_NONE;
    }

    list = &gObjLists;
    list_append(list, obj);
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
        if (!obj->flags.hidden)
            SPRITE_HIDE(obj)
        sprite_free_blocks(obj);
    }

    SPLIT_SPRITE_ID(bank, index)
    entry = *SPRITE_ENTRY(bank, index);
    unpacked = entry.unpacked;
    animSetId = entry.animSetId;
    tilesId = entry.tilesId;

    if (paletteId == -1)
    {
        paletteBank = bank;
        paletteId = entry.paletteId;
    }
    else if (SPRITE_ID_HAS_BANK(paletteId))
    {
        paletteBank = SPRITE_ID_BANK(paletteId);
        paletteId = SPRITE_ID_NUMBER(paletteId);
    }
    else
    {
        paletteBank = bank;
    }

    set = gAnimSets[bank][animSetId];
    archive = gTileArchives[bank];
    src = archive->data + *(archive->offsets + tilesId);
    paletteCount = gSpritePaletteCounts[paletteBank][paletteId];
    palettes = sprite_palettes(paletteBank, paletteId);

    if (tiles == -1)
    {
        s32 minTiles = ANIM_SET_TILES(set);
        s32 dataTiles = (unpacked == 0) ? read_packed_length(src) >> 5 : 0;

        tiles = dataTiles;
        if (tiles < minTiles)
            tiles = minTiles;
    }

    if (vramTiles == -1)
        vramTiles = 0;

    tiles <<= 5;
    table = ANIM_SET_CELLS(set);
    parts = ANIM_SET_PARTS(set);
    cells = table->count;

    if (mapSize == -1)
        mapSize = cells * parts + 1;
    mapSize = (mapSize + 3) & ~3;

    obj->flags.mode = ANIM_LOOP;
    obj->loadFlags.paletteCount = paletteCount;
    obj->spriteId = index;
    obj->animSetId = animSetId;
    obj->tilesId = tilesId;
    obj->paletteId = paletteId;
    obj->banks.bank = bank;
    obj->banks.paletteBank = paletteBank;

    sprite_alloc_blocks(obj, src, set, palettes, tiles, withTileMap == 1 ? mapSize : 0, unpacked, 1);
}

/* Frees a sprite and everything only it uses. */
void sprite_delete(struct Sprite *obj)
{
    struct ObjListHead *list;

    if (!obj->flags.hidden)
        SPRITE_HIDE(obj)

    sprite_free_blocks(obj);
    list = &gObjLists;
    list_remove(list, obj);
    sprite_block_free(obj);
    list->count--;
}

/* ==========================================================================
 * Tiles loaded ahead of time
 * ========================================================================== */

/* Unpacks the tiles of a sprite ahead of time (arguments as for sprite_new) and returns the job. NULL if the
 * ROM has them unpacked, or if they are there already and reuse is not set. */
struct UnpackJob *sprite_load_tiles(u32 bank, u32 index, s32 tiles, u8 reuse)
{
    struct SpriteEntry entry;
    u32 animSetId;
    u32 tilesId;
    s32 minTiles;
    u8 bank8;
    const struct AnimSet *set;
    const union TileArchive *archive;
    const u8 *src;
    struct UnpackJob *job;

    SPLIT_SPRITE_ID(bank, index)
    entry = *SPRITE_ENTRY(bank, index);
    if (!entry.unpacked)
    {
        animSetId = entry.animSetId;
        tilesId = entry.tilesId;
        set = gAnimSets[bank][animSetId];
        archive = gTileArchives[bank];
        src = archive->data + *(archive->offsets + tilesId);

        if (tiles == -1)
        {
            minTiles = ANIM_SET_TILES(set);
            tiles = read_packed_length(src) >> 5;
            if (tiles < minTiles)
                tiles = minTiles;
        }

        tiles <<= 5; /* bytes */
        bank8 = bank & 0xFF;

        job = sprite_block_find(BLOCK_TILES, bank8, tilesId);
        if (job == NULL)
        {
            job = sprite_block_alloc(BLOCK_TILES, tiles + sizeof *job, bank8, tilesId);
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

    SPLIT_SPRITE_ID(bank, index)
    animSetId = SPRITE_ENTRY(bank, index)->animSetId;
    set = gAnimSets[bank][animSetId];

    tileMapOffset = READ_U16(set->tileMapOffset);
    if (tileMapOffset == 0)
    {
        const struct CellTable *table = ANIM_SET_CELLS(set);
        u32 parts = ANIM_SET_PARTS(set);
        u32 cells = table->count;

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

/* ==========================================================================
 * Palettes
 * ========================================================================== */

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
    SPLIT_SPRITE_ID(bank, index)

    first = list->firstPalette;
    slots = OBJ_LISTS->palSlots;
    for (i = first; i < 16; i++)
    {
        if (slots[i] != OBJ_SLOT_FREE)
        {
            if (slot == -1)
            {
                if (own == 0)
                {
                    u16 slotOwned = slots[i] & PAL_SLOT_OWN;
                    u32 slotBank = PAL_SLOT_BANK(slots[i]);
                    u32 slotId = PAL_SLOT_ID(slots[i]);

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
        palettes = sprite_palettes(bank, index);
        if (slot == -1)
            slot = first;
        for (n = 0; n < count; n++)
        {
            u32 key = (own << 15) | (autoFree << 14) | (bank << 10) | index;

            while (BIT_IS_CLEAR(freeMask, slot))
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

/* Frees the slots that hold palette `id` of `bank` and returns their mask. */
static inline u16 free_palette_slots(struct ObjListHead *list, u32 bank, u32 id)
{
    u16 *slots;
    u16 *p;
    u16 mask;
    s32 i;
    u32 slotBank;
    u32 slotId;

    slots = list->palSlots;
    mask = 0;
    for (i = list->firstPalette; i < 16; i++)
    {
        p = &slots[i];
        if (*p != OBJ_SLOT_FREE)
        {
            slotBank = PAL_SLOT_BANK(*p);
            slotId = PAL_SLOT_ID(*p);
            if (bank == slotBank && id == slotId)
            {
                *p = OBJ_SLOT_FREE;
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
        bank = PAL_SLOT_BANK(slots[slotIndex]);
        id = PAL_SLOT_ID(slots[slotIndex]);
        freedMask = free_palette_slots(list, bank, id);
    }

    return freedMask;
}

/* ==========================================================================
 * Shared tiles and blocks of VRAM
 * ========================================================================== */

/* Finds another sprite that shares something with this one (enum SpriteShare), so that it is freed only with
 * its last user. */
struct Sprite *sprite_find_sharer(struct Sprite *obj, u32 mode)
{
    struct Sprite *other;

    other = gObjLists.first;
    if (other == NULL)
        return NULL;

    if (mode == SHARES_PALETTE)
    {
        do
        {
            if (other != obj && !other->flags.hidden && !other->gfx.ownPalette &&
                other->paletteId == obj->paletteId && other->banks.paletteBank == obj->banks.paletteBank)
            {
                return other;
            }

            other = other->next;
        } while (other != NULL);

        return NULL;
    }

    do
    {
        if (other != obj && other->banks.bank == obj->banks.bank &&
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

/* The record `size` bytes below another one, and the payload of a block */
#define BLOCK_BELOW(block, size) ((struct BlockRec *)((u8 *)(block) - (size)))
#define BLOCK_PAYLOAD(block)     ((u8 *)(block) - ((block)->size - sizeof(struct BlockRec)))

static inline void *find_block_kind(u32 kind, u8 sub, u16 id)
{
    struct BlockRec *rec = gObjLists.firstBlock;

    do
    {
        if (rec->kind == kind && rec->sub == sub && rec->id == id)
            return BLOCK_PAYLOAD(rec);
        rec = rec->next;
    } while (rec != NULL);

    return NULL;
}

/* Gives a sprite its tiles and tile map: those of another sprite with the same ones, or new blocks; the ROM
 * can have the tiles unpacked and the map ready. Without a tile map all its tiles get a fixed place in VRAM,
 * unless it keeps the one it has. */
void sprite_alloc_blocks(struct Sprite *obj, const u8 *tileSrc, const struct AnimSet *set, u16 *palettes,
                         s32 tileBytes, s32 mapSize, s32 unpacked, s32 keepsVram)
{
    struct UnpackJob *job;
    u8 *tileMap;
    u32 tileMapOffset;
    struct Sprite *sharer;

    if (!unpacked)
    {
        job = find_block_kind(BLOCK_TILES, obj->banks.bank, obj->tilesId);
        if (job == NULL)
        {
            struct UnpackJob *newJob =
                sprite_block_alloc(BLOCK_TILES, tileBytes + sizeof *newJob, obj->banks.bank, obj->tilesId);

            obj->tileJob = newJob;
            obj->packedTiles = tileSrc;
            obj->tiles = (u8 *)(newJob + 1);
            sprite_init_unpack_job(obj);
            obj->loadFlags.ownsTiles = 1;
        }
        else
        {
            obj->tileJob = job;
            obj->packedTiles = job->src;
            obj->tiles = (u8 *)(job + 1);
            obj->loadFlags.ownsTiles = 0;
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
        tileMapOffset = READ_U16(set->tileMapOffset);
        if (tileMapOffset == 0)
        {
            tileMap = find_block_kind(BLOCK_TILE_MAP, obj->banks.bank, obj->animSetId);
            if (tileMap == NULL)
            {
                tileMap = sprite_block_alloc(BLOCK_TILE_MAP, mapSize, obj->banks.bank, obj->animSetId);
                obj->loadFlags.ownsTileMap = 1;
            }
            else
            {
                obj->loadFlags.ownsTileMap = 0;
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
            *vramEnd += tileBytes;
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
void sprite_free_blocks(struct Sprite *obj)
{
    struct Sprite *sharer;
    struct ObjListHead *list;

    if (obj->tileJob != NULL && obj->loadFlags.ownsTiles)
    {
        sharer = sprite_find_sharer(obj, SHARES_TILES);
        if (sharer == NULL)
            sprite_block_free(obj->tileJob);
        else
            sharer->loadFlags.ownsTiles = 1;
    }

    if (obj->tileMap != NULL)
    {
        if ((u32)obj->tileMap < ROM_START && obj->loadFlags.ownsTileMap)
        {
            sharer = sprite_find_sharer(obj, SHARES_TILE_MAP);
            if (sharer == NULL)
                sprite_block_free(obj->tileMap);
            else
                sharer->loadFlags.ownsTileMap = 1;
        }
    }
    else
    {
        list = &gObjLists;
        if (obj->vramOffset + obj->vramSize == list->vramEnd && sprite_find_sharer(obj, SHARES_VRAM) == NULL)
            list->vramEnd -= obj->vramSize;
    }
}

/* Takes the first free block that is big enough from the sprite heap, which grows downwards from gObjLists:
 * each record lies above its payload. */
void *sprite_block_alloc(s32 kind, u32 size, u8 sub, u16 id)
{
    struct BlockRec *block = gObjLists.firstBlock;
    struct BlockRec *rest;
    struct BlockRec *next;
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
                rest = BLOCK_BELOW(block, size);
                rest->prev = block;
                next = block->next;
                rest->next = next;
                if (next != NULL)
                    next->prev = rest;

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
            payload = BLOCK_PAYLOAD(block);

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

/* Frees a block of the sprite heap and joins it with free neighbours. */
void sprite_block_free(void *node)
{
    struct BlockRec *rec;
    struct BlockRec *prev;
    struct BlockRec *next;
    struct BlockRec *after;

    if (node != NULL)
    {
        rec = ((struct BlockRec *)node - 1)->prev; /* from the record of the block below */
        prev = rec->prev;

        next = rec->next;
        rec->kind = BLOCK_FREE;
        if (next != NULL && next->kind == BLOCK_FREE)
        {
            rec->size += next->size;
            after = next->next;
            rec->next = after;

            if (after != NULL)
                after->prev = rec;
        }

        if (prev != NULL && prev->kind == BLOCK_FREE)
        {
            prev->size += rec->size;
            after = rec->next;
            prev->next = after;

            if (after != NULL)
                after->prev = prev;
        }
    }
}

/* Finds the block of a kind with this bank and id. */
void *sprite_block_find(u32 kind, u8 sub, u16 id)
{
    return find_block_kind(kind, sub, id);
}

/* Frees the OBJ palettes that hold palette `id` of `bank`; returns their mask. */
u16 obj_palettes_free(u32 bank, u32 id)
{
    return free_palette_slots(&gObjLists, bank, id);
}

/* ==========================================================================
 * The list of the sprites
 * ========================================================================== */

/* The entry of a sprite in the tables (id as for sprite_new). */
struct SpriteEntry *sprite_entry(u32 bank, u32 index)
{
    SPLIT_SPRITE_ID(bank, index)
    return (struct SpriteEntry *)SPRITE_ENTRY(bank, index);
}

/* Puts a hidden sprite back on the list and shows it. */
void sprite_enlist(struct Sprite *obj)
{
    struct ObjListHead *list;

    if (obj->flags.hidden)
    {
        if (obj->prev == obj->next)
        {
            list = OBJ_LISTS;
            list_append(list, obj);
        }

        sprite_turn_on(obj);
    }
}

/* Hides a sprite that stays on the list; sprite_turn_on brings it back. */
void sprite_turn_off(struct Sprite *obj)
{
    if (!obj->flags.hidden)
        SPRITE_HIDE(obj)
}

/* Steps the animations of all sprites. One that has ended can hide or free its sprite (Sprite.flags.mode). */
void sprites_step_anims(void)
{
    struct Sprite *obj = gObjLists.first;
    struct Sprite *next;

    while (obj != NULL)
    {
        next = obj->next;

        if (obj->gfx.loaded)
        {
            sprite_step_anim(obj);
            if (obj->flags.animDone)
            {
                if (obj->flags.mode == ANIM_VANISH)
                    sprite_turn_off(obj);
                else if (obj->flags.mode == ANIM_DELETE)
                    sprite_delete(obj);
            }
        }

        obj = next;
    }
}

/* Frees the sprite list and the drawing routines in RAM (opposite of sprites_init). */
void sprites_free(void)
{
    void *buf = gObjLists.oamNodes;

    if (buf != NULL)
        heap_delete_array(buf);
    sprite_routines_free();
    gModelCtx = NULL;
}
