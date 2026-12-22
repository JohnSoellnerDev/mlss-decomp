/* Object list slots and data blocks: allocation, lookup, release and the per-frame object update. */

#include "global.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/sprite_nodes.h"
#include "system/agb_main.h"
#include "struct/sys.h"
#include "system/ram_routines.h"
#include "agb/libagbsyscall.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "struct/sprite.h"

/* ObjListHead.palSlots: 16 slot words, OBJ_SLOT_FREE when unused, otherwise the owner's kind
   (bits 10-13) and id (bits 0-9). */
#define OBJ_SLOT_FREE 0xFFFF
#define OBJ_SLOT_KIND(slot) (((slot) >> 10) & 0xF)
#define OBJ_SLOT_ID(slot) ((slot) & 0x3FF)

extern u16 gObjTileBumpPtr;

extern const struct AnimSet *const *const gAnimSets[];
extern u8 *gSpritePaletteCounts[];

/* When the object's refresh flag (flags bit 5) is set, clears it and the object's lo12 field, and if the object
 * has a unk54 link, claims its object slots again. Its lo2 field (loadFlags) is then set from the outcome: 0 when
 * the slot claim reports 2, otherwise 1 plus bit 0 of the system byte at 0x888. */
void sprite_turn_on(struct Sprite *obj)
{
    s32 result;

    if (obj->flags.bits.hidden)
    {
        obj->flags.bits.hidden = 0;
        obj->flags.bits.mode = ANIM_LOOP;
        if (obj->palettes != NULL)
        {
            result = obj_palettes_load(obj->banks.byte >> 4, obj->paletteId, obj->gfx.bits.ownPalette, 1, 1,
                                       &obj->palMask, -1);
            if (result == 2)
                obj->loadFlags.bits.palReady = 0;
            else
            {
                obj->loadFlags.bits.palReady = gSys.oamSwap + 1;
            }
        }
    }
}

/* Removes an object from the object list (gObjLists) on its first release (flag 0x20 marks it done).
   Unless another object still shares its slots (sprite_find_sharer), it also frees the slot entries in gObjSlotTable that
   its slotMask covers. */
void sprite_delist(struct Sprite *obj)
{
    u16 *slotTable;
    s32 slotMask;
    struct ObjListHead *list;
    struct Sprite *prev;
    struct Sprite *next;

    if (!obj->flags.bits.hidden)
    {
        obj->flags.bits.hidden = 1;
        if (sprite_find_sharer(obj, 2) == NULL)
        {
            slotTable = gObjSlotTable;
            slotMask = obj->palMask;
            while (slotMask != 0)
            {
                if ((*slotTable & 0x4000) && (slotMask & 1))
                    *slotTable = OBJ_SLOT_FREE;
                slotTable++;
                slotMask >>= 1;
            }
        }
        list = &gObjLists;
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
        obj->next = NULL;
        obj->prev = NULL;
        list->count--;
    }
}

/* A new sprite stands in the middle of the screen in its own size */
static inline void init_sprite(struct Sprite *obj)
{
    MEM_FILL(0, obj, sizeof *obj);
    obj->oam.bits.sizeFixed = 1;
    obj->x = 0x78;
    obj->y = 0x50;
    obj->scaleX = 0x100;
    obj->scaleY = 0x100;
    obj->stretchX = 0x100;
    obj->stretchY = 0x100;
    obj->flags.bits.hidden = 1;
}

/* The palettes of a sprite: the brighter ones on the Game Boy Player if the bank has them */
static inline u16 *sprite_palettes(u32 bank, u32 index)
{
    if (gSys.gbPlayer == 1 && gSpritePalettes[bank] != NULL && !(OBJ_LISTS->mode & 4))
        return gSpritePalettesBright[bank][index];
    else
        return gSpritePalettes[bank][index];
}

/* Makes a sprite from entry `index` of a bank's sprite table and appends it to the object list. An index
 * above 0xFFF names its own bank (bits 12-15, plus 1); -1 makes an empty sprite. With withTileMap only the
 * tiles of the current cell are in VRAM. -1 for tiles, vramTiles and mapSize takes as much as the sprite needs,
 * -1 for paletteId its own palettes. */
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
    u8 *table;
    u32 parts;
    u32 cells;

    if (index != -1)
    {
        if ((index & 0xF000) != 0)
        {
            bank = ((s32)index >> 12) - 1;
            index &= 0xFFF;
        }
        entry = *SPRITE_ENTRY(bank, index);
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
            paletteId &= 0xFFF;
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
            s32 dataTiles = (unpacked == 0) ? read_varlen_plus1(src) >> 5 : 0;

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
                vramTiles = tiles;
        }
        tiles <<= 5;
        vramTiles <<= 5;
        table = (u8 *)set - READ_U16(set->cellsOffset);
        parts = ANIM_SET_PARTS(set);
        cells = table[0];

        if (mapSize == -1)
            mapSize = parts * cells + 1;
        mapSize = (mapSize + 3) & ~3;
        obj = sprite_block_alloc(BLOCK_SPRITE, sizeof *obj, 0, 0);
        init_sprite(obj);
        obj->loadFlags.bits.paletteCount = paletteCount;
        obj->spriteId = index;
        obj->animSetId = animSetId;
        obj->tilesId = tilesId;
        obj->paletteId = paletteId;
        obj->banks.bits.bank = bank;
        obj->banks.bits.paletteBank = paletteBank;
        obj->vramSize = vramTiles;
        sprite_alloc_blocks(obj, src, set, palettes, tiles, withTileMap == 1 ? mapSize : 0, unpacked, 0);
    }
    else
    {
        obj = sprite_block_alloc(BLOCK_SPRITE, sizeof *obj, 0, 0);
        init_sprite(obj);
        obj->spriteId = 0xFFFF;
    }
    list = &gObjLists;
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
    return obj;
}

/* Gives an existing sprite another entry of the sprite tables; the arguments are those of sprite_new. The
 * blocks and palettes of the old one are given back first. */
void sprite_change(struct Sprite *obj, u32 bank, u32 index, u32 withTileMap, s32 tiles, s32 unused,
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
    u8 *table;
    u32 parts;
    u32 cells;

    if (obj->spriteId != 0xFFFF)
    {
        if (!obj->flags.bits.hidden)
        {
            obj->flags.bits.hidden = 1;
            if (sprite_find_sharer(obj, 2) == NULL)
            {
                u16 *slot = gObjSlotTable;
                s32 mask = obj->palMask;

                while (mask != 0)
                {
                    if ((*slot & 0x4000) && (mask & 1))
                        *slot = 0xFFFF;
                    slot++;
                    mask >>= 1;
                }
            }
        }
        sprite_free_blocks(obj);
    }
    if ((index & 0xF000) != 0)
    {
        bank = ((s32)index >> 12) - 1;
        index &= 0xFFF;
    }
    entry = *SPRITE_ENTRY(bank, index);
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
        paletteId &= 0xFFF;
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
        s32 dataTiles = (unpacked == 0) ? read_varlen_plus1(src) >> 5 : 0;

        tiles = dataTiles;
        if (tiles < minTiles)
            tiles = minTiles;
    }
    if (unused == -1)
        unused = 0;
    tiles <<= 5;
    table = (u8 *)set - READ_U16(set->cellsOffset);
    parts = ANIM_SET_PARTS(set);
    cells = table[0];

    if (mapSize == -1)
        mapSize = cells * parts + 1;
    mapSize = (mapSize + 3) & ~3;
    obj->flags.bits.mode = ANIM_LOOP;
    obj->loadFlags.bits.paletteCount = paletteCount;
    obj->spriteId = index;
    obj->animSetId = animSetId;
    obj->tilesId = tilesId;
    obj->paletteId = paletteId;
    obj->banks.bits.bank = bank;
    obj->banks.bits.paletteBank = paletteBank;
    sprite_alloc_blocks(obj, src, set, palettes, tiles, withTileMap == 1 ? mapSize : 0, unpacked, 1);
}

/* Releases an object: on its first release, frees the object-slot entries it holds (gObjSlotTable) unless another
   object still shares them, then frees its blocks and unlinks it from the object list (gObjLists). */
void sprite_delete(struct Sprite *obj)
{
    u16 *slotTable;
    s32 slotMask;
    struct ObjListHead *list;
    struct Sprite *prev;
    struct Sprite *next;

    if (!obj->flags.bits.hidden)
    {
        obj->flags.bits.hidden = 1;
        if (sprite_find_sharer(obj, 2) == NULL)
        {
            slotTable = gObjSlotTable;
            slotMask = obj->palMask;
            while (slotMask != 0)
            {
                if ((*slotTable & 0x4000) && (slotMask & 1))
                    *slotTable = 0xFFFF;
                slotTable++;
                slotMask >>= 1;
            }
        }
    }
    sprite_free_blocks(obj);
    list = &gObjLists;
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
    sprite_block_free(obj);
    list->count--;
}

/*
 * Finds or makes the block with the unpacked tiles of a sprite (arguments as for sprite_new). There is none
 * if the ROM has them unpacked. A new block is made for as many tiles as the sprite needs (or `tiles`) and
 * its job registered; an existing one is returned only when reuse is set, otherwise NULL.
 */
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

    if ((index & 0xF000) != 0)
    {
        bank = ((s32)index >> 12) - 1;
        index &= 0xFFF;
    }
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
            tiles = read_varlen_plus1(src) >> 5;
            if (tiles < minTiles)
                tiles = minTiles;
        }
        // 32 bytes per 4bpp tile.
        tiles <<= 5;
        bank8 = bank & 0xFF;
        job = sprite_block_find(BLOCK_TILES, bank8, tilesId);
        if (job == NULL)
        {
            job = sprite_block_alloc(BLOCK_TILES, tiles + sizeof *job, bank8, tilesId);
            MEM_FILL(0, job, tiles + sizeof *job);
            job->state = UNPACK_PENDING;
            job->src = src;
            job->dst = job + 1;
            job->unkC = 0;
            submit_unpack_job(job);
        }
        else if (reuse == 0)
            return NULL;
        return job;
    }
    return NULL;
}

/*
 * Finds or makes the tile map of a sprite's animation set (arguments as for sprite_new). A set can have it
 * in the ROM. Otherwise sprite_make_tile_map makes it in a new block; an existing one is returned only when reuse is
 * set, otherwise NULL.
 */
void *sprite_load_tile_map(u32 bank, u32 index, s32 mapSize, u8 reuse)
{
    const struct AnimSet *set;
    void *block;
    u32 animSetId;
    u32 tileMapOffset;

    if ((index & 0xF000) != 0)
    {
        bank = ((s32)index >> 12) - 1;
        index &= 0xFFF;
    }
    animSetId = SPRITE_ENTRY(bank, index)->animSetId;
    set = gAnimSets[bank][animSetId];
    tileMapOffset = READ_U16(set->tileMapOffset);
    if (tileMapOffset == 0)
    {
        u8 *table = (u8 *)set - READ_U16(set->cellsOffset);
        u32 parts = ANIM_SET_PARTS(set);
        u32 cells = table[0];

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
            return NULL;
    }
    else
        block = (u8 *)set - tileMapOffset;
    return block;
}

/* The lowest bit of v's low byte is clear. */
static inline u32 low_byte_bit_clear(s32 v)
{
    return ((u8)v ^ 1) & 1;
}

u32 obj_palettes_load(u32 bank, u32 index, u32 shared, u32 noCopy, u32 flag, void *outMask, s32 slot)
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
        index &= 0xFFF;
    }
    first = list->firstPalette;
    slots = OBJ_LISTS->palSlots;
    for (i = first; i < 16; i++)
    {
        if (slots[i] != OBJ_SLOT_FREE)
        {
            if (slot == -1)
            {
                if (shared == 0)
                {
                    u16 busy = slots[i] & 0x8000;
                    u32 kind = OBJ_SLOT_KIND(slots[i]);
                    u32 id = OBJ_SLOT_ID(slots[i]);

                    if (bank == kind && index == id && busy == 0)
                        found |= 1 << i;
                }
            }
            else if (slot == i)
                return 1;
        }
        else
            freeMask |= 1 << i;
    }
    if (found == 0)
    {
        count = gSpritePaletteCounts[bank][index];
        palettes = sprite_palettes(bank, index);
        if (slot == -1)
            slot = first;
        for (n = 0; n < count; n++)
        {
            u32 key = (shared << 15) | (flag << 14) | (bank << 10) | index;

            while (low_byte_bit_clear(freeMask >> slot))
            {
                slot++;
                if (slot == 16)
                {
                    *(u16 *)outMask = found;
                    return 1;
                }
            }
            found |= 1 << slot;
            slots[slot] = key;
            if (noCopy == 0)
            {
                CpuCopy16(palettes + n * 16, OBJ_PALETTE(slot), 0x20);
                gSys.objPalDirty |= 1 << slot;
            }
            slot++;
        }
        *(u16 *)outMask = found;
        return 0;
    }
    *(u16 *)outMask = found;
    return 2;
}

/* Frees every slot from list->unk04 on that belongs to (group, id); returns a mask of the freed
   slots (bit i = slot i). Same as obj_palettes_free. */
static inline u16 free_slots_matching(struct ObjListHead *list, u32 group, u32 id)
{
    u16 *slots;
    u16 *p;
    u16 mask;
    s32 i;
    u32 kindField;
    u32 idField;

    slots = list->palSlots;
    mask = 0;
    for (i = list->firstPalette; i < 16; i++)
    {
        p = &slots[i];
        if (*p != OBJ_SLOT_FREE)
        {
            kindField = OBJ_SLOT_KIND(*p);
            idField = OBJ_SLOT_ID(*p);
            if (group == kindField && id == idField)
            {
                *p = OBJ_SLOT_FREE;
                mask |= 1 << i;
            }
        }
    }
    return mask;
}

/* Frees slot `slotIndex` of the object list together with every other slot (from list->unk04 on)
   owned by the same kind and id. Returns the mask of freed slots, or 0 if the slot was free. */
u16 obj_palettes_free_at(u32 slotIndex)
{
    struct ObjListHead *list;
    u16 *slots;
    u32 kind;
    u32 id;
    u16 freedMask;

    list = &gObjLists;
    slots = list->palSlots;
    freedMask = 0;
    if (slots[slotIndex] != OBJ_SLOT_FREE)
    {
        kind = OBJ_SLOT_KIND(slots[slotIndex]);
        id = OBJ_SLOT_ID(slots[slotIndex]);
        freedMask = free_slots_matching(list, kind, id);
    }
    return freedMask;
}

/* Looks for another object in the list (gObjLists) that shares something with `obj`, so a
 * resource is freed only when its last user goes. mode 2: a shown object without a palette of
 * its own that has the same paletteId and palette bank. Other modes need the same bank, and then: 0 the
 * same tilesId, 1 the same animSetId, 3 the same vramOffset, 4 the same tilesId and no tileMap.
 * Returns the object found, or 0. */
struct Sprite *sprite_find_sharer(struct Sprite *obj, u32 mode)
{
    struct Sprite *other;

    other = gObjLists.first;
    if (other == NULL)
        return NULL;
    if (mode == 2)
    {
        do
        {
            if (other != obj && !other->flags.bits.hidden && !other->gfx.bits.ownPalette &&
                (*(u32 *)&other->paletteId & 0x00F0FFFF) == (*(u32 *)&obj->paletteId & 0x00F0FFFF))
                return other;
            other = other->next;
        } while (other != NULL);
        return NULL;
    }
    do
    {
        if (other != obj && other->banks.bits.bank == obj->banks.bits.bank &&
            ((mode == 0 && other->tilesId == obj->tilesId) ||
             (mode == 1 && other->animSetId == obj->animSetId) ||
             (mode == 3 && other->vramOffset == obj->vramOffset) ||
             (mode == 4 && other->tilesId == obj->tilesId && other->tileMap == NULL)))
            return other;
        other = other->next;
    } while (other != NULL);
    return NULL;
}

static inline void *find_block_kind(u32 kind, u8 sub, u16 id)
{
    struct BlockRec *rec = gObjLists.firstBlock;

    do
    {
        if (rec->kind == kind && rec->sub == sub && rec->id == id)
            return (u8 *)rec - (rec->size - 0x10);
        rec = rec->next;
    } while (rec != NULL);
    return NULL;
}

/* Gives obj its tiles and its tile map. Both are shared with another sprite that has the same (find_block_kind),
 * else a block is made; the ROM can have the tiles unpacked and the tile map ready. Without a tile map all the
 * tiles get a fixed place in VRAM: the one of a sprite with the same tiles or the next free one
 * (gObjTileBumpPtr), unless noRange is set. */
void sprite_alloc_blocks(struct Sprite *obj, const u8 *tileSrc, const struct AnimSet *set, u16 *palettes,
                         s32 tileBytes, s32 mapSize, s32 unpacked, s32 noRange)
{
    struct UnpackJob *job;
    u8 *tileMap;
    u32 tileMapOffset;
    struct Sprite *sharer;

    if (!unpacked)
    {
        job = find_block_kind(BLOCK_TILES, obj->banks.bits.bank, obj->tilesId);
        if (job == NULL)
        {
            struct UnpackJob *newJob = sprite_block_alloc(BLOCK_TILES, tileBytes + sizeof *newJob,
                                                          obj->banks.bits.bank, obj->tilesId);

            obj->tileJob = newJob;
            obj->packedTiles = tileSrc;
            obj->tiles = (u8 *)(newJob + 1);
            sprite_init_unpack_job(obj);
            obj->loadFlags.bits.ownsTiles = 1;
        }
        else
        {
            obj->tileJob = job;
            obj->packedTiles = job->src;
            obj->tiles = (u8 *)(job + 1);
            obj->loadFlags.bits.ownsTiles = 0;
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
            tileMap = find_block_kind(BLOCK_TILE_MAP, obj->banks.bits.bank, obj->animSetId);
            if (tileMap == NULL)
            {
                tileMap = sprite_block_alloc(BLOCK_TILE_MAP, mapSize, obj->banks.bits.bank, obj->animSetId);
                obj->loadFlags.bits.ownsTileMap = 1;
            }
            else
                obj->loadFlags.bits.ownsTileMap = 0;
        }
        else
            tileMap = (u8 *)set - tileMapOffset;
        obj->tileMap = tileMap;
    }
    else if (noRange == 0)
    {
        sharer = sprite_find_sharer(obj, 4);
        if (sharer == NULL)
        {
            obj->vramOffset = gObjTileBumpPtr;
            gObjTileBumpPtr += tileBytes;
        }
        else
            obj->vramOffset = sharer->vramOffset;
        obj->tileMap = NULL;
    }
    obj->animSet = set;
    obj->palettes = palettes;
    obj->dmaList = NULL;
}

/* Frees obj's blocks as it goes: a block it owns (block48, block44) is freed unless another object
 * shares it (sprite_find_sharer), which then becomes its owner. block44 above 0x07FFFFFF is in ROM and
 * never freed. With no block44, obj took its range from the top of the list's bump allocator
 * (rangeEnd), which is given back if obj's range is the topmost one and nobody else uses it. */
void sprite_free_blocks(struct Sprite *obj)
{
    struct Sprite *sharer;
    struct ObjListHead *list;

    if (obj->tileJob != NULL && obj->loadFlags.bits.ownsTiles)
    {
        sharer = sprite_find_sharer(obj, 0);
        if (sharer == NULL)
            sprite_block_free(obj->tileJob);
        else
            sharer->loadFlags.bits.ownsTiles = 1;
    }
    if (obj->tileMap != NULL)
    {
        if ((u32)obj->tileMap <= 0x07FFFFFF && obj->loadFlags.bits.ownsTileMap)
        {
            sharer = sprite_find_sharer(obj, 1);
            if (sharer == NULL)
                sprite_block_free(obj->tileMap);
            else
                sharer->loadFlags.bits.ownsTileMap = 1;
        }
    }
    else
    {
        list = &gObjLists;
        if (obj->vramOffset + obj->vramSize == list->vramEnd && sprite_find_sharer(obj, 3) == NULL)
            list->vramEnd -= obj->vramSize;
    }
}

/* First-fit allocator over the block list in gObjLists: finds a free block (kind 0) big enough for a
 * 16-byte-aligned payload plus its 0x10-byte header, splits off the rest when it is large enough, marks the
 * block as kind/sub/id and clears the start of the payload for kinds 2 and 3. Returns the payload, or NULL. */
void *sprite_block_alloc(s32 kind, u32 payloadSize, u8 sub, u16 id)
{
    struct BlockRec *block = gObjLists.firstBlock;
    struct BlockRec *freeBlk;
    struct BlockRec *nextBlk;
    u8 *payload;
    s32 blockSize;

    payloadSize += 0xF;
    payloadSize &= ~0xF;
    payloadSize += 0x10;
    do
    {
        blockSize = block->size;
        if (block->kind == BLOCK_FREE && blockSize >= (s32)payloadSize)
        {
            if (blockSize >= payloadSize + 0x10)
            {
                freeBlk = (struct BlockRec *)((u8 *)block - payloadSize);
                freeBlk->prev = block;
                nextBlk = block->next;
                freeBlk->next = nextBlk;
                if (nextBlk != NULL)
                    nextBlk->prev = freeBlk;
                freeBlk->size = block->size - payloadSize;
                freeBlk->kind = BLOCK_FREE;
                block->next = freeBlk;
                block->size = payloadSize;
            }
            else
            {
                block->size = blockSize;
            }
            block->kind = kind;
            block->sub = sub;
            block->id = id;
            payload = (u8 *)block - (block->size - 0x10);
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

/* Frees the block whose payload is node: marks it free and merges it with the free block after
   it and the free block before it, when there are any. */
void sprite_block_free(void *node)
{
    struct BlockRec *rec;
    struct BlockRec *prev;
    struct BlockRec *next;
    struct BlockRec *after;

    if (node != NULL)
    {
        rec = *(struct BlockRec **)(node - 0x10);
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

/* Finds the heap block with list kind `kind`, bank `sub` and index `id` (see sprite_block_alloc) and
   returns its payload, or NULL when there is none. The payload sits below the block's header. */
void *sprite_block_find(u32 kind, u8 sub, u16 id)
{
    struct BlockRec *block = gObjLists.firstBlock;

    do
    {
        if (block->kind == kind && block->sub == sub && block->id == id)
            return (u8 *)block - (block->size - 0x10);
        block = block->next;
    } while (block != NULL);
    return NULL;
}

/* Frees every slot of the object list (from list->unk04 on) owned by this kind and id, and returns
   the mask of the freed slots (bit i = slot i). */
u16 obj_palettes_free(u32 kind, u32 id)
{
    return free_slots_matching(&gObjLists, kind, id);
}

/* Returns the address of entry `index` of ROM table `bank` (4-byte entries). An index with bits 12-15
   set, like a sprite id 0x2xxx, names its own bank instead: bank = (index >> 12) - 1, and index
   keeps its low 12 bits. */
struct SpriteEntry *sprite_entry(u32 bank, u32 index)
{
    if (index & 0xF000)
    {
        bank = ((s32)index >> 12) - 1;
        index &= 0xFFF;
    }
    return (struct SpriteEntry *)SPRITE_ENTRY(bank, index);
}

/* Queues an object whose refresh flag (OBJ_FLAG_REFRESH) is set: if it is not in the object list
   yet, it is appended to the end of gObjLists, then its sprite is refreshed (sprite_turn_on). */
void sprite_enlist(struct Sprite *obj)
{
    struct ObjListHead *list;

    if (obj->flags.bits.hidden)
    {
        if (obj->prev == obj->next)
        {
            list = &gObjLists;
            if (list->first == NULL)
                list->first = obj;
            else
            {
                obj->next = (*(struct Sprite *volatile *)&list->last)->next;
                list->last->next = obj;
            }
            obj->prev = list->last;
            list->last = obj;
            list->count++;
        }
        sprite_turn_on(obj);
    }
}

/* Releases an object: on its first release (flags bit 5 marks it), frees the object-slot entries it holds in
 * gObjSlotTable. Nothing is freed while another object still shares the slots (sprite_find_sharer). Each entry under
 * the object's slotMask that has bit 14 set is set to 0xFFFF. */
void sprite_turn_off(struct Sprite *obj)
{
    u16 *slot;
    s32 mask;

    if (!obj->flags.bits.hidden)
    {
        obj->flags.bits.hidden = 1;
        if (sprite_find_sharer(obj, 2) == NULL)
        {
            slot = gObjSlotTable;
            mask = obj->palMask;
            while (mask != 0)
            {
                if ((*slot & 0x4000) && (mask & 1))
                    *slot = 0xFFFF;
                slot++;
                mask >>= 1;
            }
        }
    }
}

/* Runs one frame for every object in the global object list. Active objects step their sprite;
   one that's marked finished is released according to its kind (slot-based or the 131C kind). The
   next pointer is read first, since the object may be freed. */
void sprites_step_anims(void)
{
    struct Sprite *obj = gObjLists.first;
    struct Sprite *next;
    u32 kind;

    while (obj != NULL)
    {
        next = obj->next;
        if (obj->gfx.bits.loaded)
        {
            sprite_step_anim(obj);
            if (obj->flags.bits.animDone)
            {
                kind = obj->flags.byte & 6;
                if (kind == 4)
                    sprite_turn_off(obj);
                else if (kind == 6)
                    sprite_delete(obj);
            }
        }
        obj = next;
    }
}
