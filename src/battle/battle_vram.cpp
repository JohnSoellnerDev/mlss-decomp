/* What a battle loads for an attack, an item or an effect: sprites, tiles and tile maps. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_map.h"
#include "battle/battle_screen.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/battle_task.h"
#include "battle/battle_vram.h"
#include "battle/status.h"
#include "battle/tile_window.h"
#include "battle/turn.h"
#include "effect/battle_effects.h"
#include "gba/oam.h"
#include "gfx/archive.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/mt19937.h"
#include "script/battle_script.h"
#include "script/battle_threads.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_params.h"
#include "struct/battle_work.h"
#include "struct/bros_attack.h"
#include "struct/emote.h"
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/palette_fader.h"
#include "struct/part_template.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/tile_window.h"
#include "struct/unpack_job.h"
#include "struct/world.h"
#include "system/dma_queue.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/interwork_glue.h"
#include "system/ram_routines.h"
#include "system/task.h"
#include "system/unpack.h"

/* Resource ids (sprite_load_tile_map): bits 12-15 pick the bank ((id >> 12) - 1), bits 0-11 the entry. */
#define RES_BANK_MASK 0xF000

/* In a preload list: ends the resource groups; single resource ids follow. */
#define PRELOAD_GROUPS_END 0xFFFF

/* Makes the sprites of the battlers, the fixed actors and the pool of actors, all hidden. */
void battle_create_sprites(void)
{
    struct ActorPart *parts;
    struct Actor *objs;
    s32 i;

    parts = gWorkBuf->parts;
    for (i = 0; i < 8; i++)
    {
        struct Sprite *sprite = sprite_new(0, -1, 1, -1, -1, -1, -1);

        sprite->ownPalette = 1;
        parts[i].sprite = sprite;
        parts[i].body.sprite = sprite;
        sprite_list_remove(sprite);
    }

    objs = gWorkBuf->fixedObjs;
    for (i = 0; i < 8; i++)
    {
        struct Sprite *sprite = sprite_new(0, -1, 1, -1, -1, -1, -1);

        objs[i].sprite = sprite;
        sprite_list_remove(sprite);
    }

    objs = gWorkBuf->objPool;
    for (i = 0; i < 16; i++)
    {
        struct Sprite *sprite = sprite_new(0, -1, 1, -1, -1, -1, -1);

        objs[i].sprite = sprite;
        sprite_list_remove(sprite);
    }
}

/* Once a frame: copies the OBJ palettes the fader changed, moves the topmost tile upload on by a step
 * (unpacking, then copying), and sees whether anything is being unpacked. startLine is not used. */
void battle_update_vram(u8 startLine)
{
    u32 dirty;
    u16 *palDst;
    u16 *palSrc;
    struct DispEntry *upload;
    s32 state;
    s32 i;

    if (gWorld->fader->fade_state() != PALETTE_FADE_NONE)
    {
        /* the OBJ palettes */
        dirty = (gSys.palMask >> 16) & gSys.objPalDirty & gWorld->usedPalettes;
        palDst = OBJ_PALETTE(0);
        palSrc = &gWorld->fader->palettes[16 * 16];
        while (dirty != 0)
        {
            if ((dirty & 1) != 0)
            {
                MEM_COPY(palDst, palSrc, PALETTE_SIZE);
            }

            dirty >>= 1;
            palDst += 16;
            palSrc += 16;
        }
    }

    gWorld->usedPalettes = 0;
    upload = gWorld->uploadTop;
    if (upload != NULL)
    {
        state = upload->job.state;
        if (state != UNPACK_DONE)
        {
            if (state == UNPACK_PENDING)
                submit_unpack_job(&upload->job);
        }
        else
        {
            switch (upload->mode)
            {
            case UPLOAD_CPU:
                MEM_COPY((u8 *)upload->job.dst + upload->srcOffset, upload->dst,
                         upload->tiles * TILE_SIZE_4BPP);
                break;
            case UPLOAD_DMA: /* at the next VBlank */
                dma_copy_or_queue((u8 *)upload->job.dst + upload->srcOffset, upload->dst,
                                  upload->tiles * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
                break;
            case UPLOAD_NONE:
                break;
            }

            if (upload == gWorkBuf->uploads)
                gWorld->uploadTop = NULL;
            else
                gWorld->uploadTop--;
        }
    }

    gWorld->unpackBusy = 0;

    for (i = 0; i < 32; i++)
    {
        if (gUnpackQueue[i] != NULL)
        {
            gWorld->unpackBusy = 1;
            break;
        }
    }
}

/* Loads the tile map of a sprite, unless it is in one of the banks that have none. */
static void load_listed_tile_map(u32 id)
{
    u32 bank = id & RES_BANK_MASK;

    if (bank != 0x2000 && bank != 0xB000 && bank != 0x4000 && bank != 0x7000)
        sprite_load_tile_map(0, id, -1, 1);
}

/* Loads the tile maps of a list: effects up to PRELOAD_GROUPS_END, then sprites up to 0. */
void load_listed_tile_maps(u16 *list)
{
    s32 count;
    const u16 *group;
    u16 code;

    if (list == NULL)
        return;

    code = *list++;
    if (code == 0)
        return;

    while (code != PRELOAD_GROUPS_END)
    {
        group = fx_script_sprites(&count, code);
        while (count--)
        {
            u16 id = group[count];

            if (id != 0)
                load_listed_tile_map(id);
        }

        code = *list++;
        if (code == 0)
            return;
    }

    for (;;)
    {
        u16 id = *list++;

        if (id == 0)
            return;
        load_listed_tile_map(id);
    }
}

/* Whether tiles are still being unpacked. */
bool is_unpacking(void)
{
    if (gWorld->unpackBusy)
        return true;
    return false;
}

/* Loads the tiles of a sprite, unless they are there. */
void load_sprite_tiles(u32 key)
{
    struct BlockListEntry *entry;
    u32 block;

    if (key != 0)
    {
        for (entry = &gWorkBuf->blocks[47]; entry->id != 0; entry--)
        {
            if (entry->id == key)
                return;
        }

        block = sprite_load_tiles(0, key, -1, 0);

        if (block != 0)
        {
            if (block < ROM_START)
            {
                entry->id = key;
                entry->block = (void *)block;
            }
        }
    }
}

/* Loads the tile map of a sprite, unless its kind has none. */
void load_sprite_tile_map(u32 code)
{
    if (code != 0)
    {
        if ((code & RES_BANK_MASK) != 0x2000 && (code & RES_BANK_MASK) != 0xB000 &&
            (code & RES_BANK_MASK) != 0x4000 && (code & RES_BANK_MASK) != 0x7000)
            sprite_load_tile_map(0, code, -1, 1);
    }
}

/* What is loaded now stays when release_added_tiles runs. Returns true, and does nothing, while something is
 * being unpacked. */
bool mark_loaded_tiles(void)
{
    struct BlockListEntry *freeEntry;

    if (gWorld->unpackBusy)
        return true;

    freeEntry = &gWorkBuf->blocks[47];
    while (freeEntry->id != 0)
        freeEntry--;

    gWorld->loadedBlocks = freeEntry;
    return false;
}

/* Releases the tiles of one sprite if they were loaded since mark_loaded_tiles. Returns whether they
 * were. */
bool release_sprite_tiles(u32 code)
{
    struct BlockListEntry *entry;
    struct BlockListEntry *head = gWorld->loadedBlocks;

    if (head != NULL)
    {
        for (entry = head; entry->id != 0; entry--)
        {
            if (entry->id == code)
            {
                struct BlockListEntry *prev;

                sprite_block_free(entry->block);
                while (entry->id != 0)
                {
                    prev = entry - 1;
                    entry->id = prev->id;
                    entry->block = prev->block;
                    entry = prev;
                }

                return true;
            }
        }
    }

    return false;
}

s32 always_true(void)
{
    return 1;
}

/* Releases the tiles loaded since mark_loaded_tiles. */
void release_added_tiles(void)
{
    struct BlockListEntry *entry = gWorld->loadedBlocks;

    if (entry != NULL && entry->id != 0)
    {
        do
        {
            if (entry->block != NULL)
                sprite_block_free(entry->block);

            entry->id = 0;
            entry->block = NULL;
            entry--;
        } while (entry->id != 0);
    }
}

/* Loads the tile maps of all sprites an effect script uses. */
void load_effect_tile_maps(u16 code)
{
    s32 count;
    const u16 *table;

    table = fx_script_sprites(&count, code);
    count--;
    while (count != -1)
    {
        u32 item = table[count];

        load_sprite_tile_map(item);

        count--;
    }
}

/* Loads the tiles of all sprites an effect script uses. */
void load_effect_sprites(u16 code)
{
    s32 index;
    u16 id;
    const u16 *table = fx_script_sprites(&index, code);

    for (index--; index != -1; index--)
    {
        id = table[index];
        load_sprite_tiles(id);
    }
}

/* Unpacks tiles and copies them to VRAM: `packed` goes to `unpackBuf` (NULL: World.tileBank), and from
 * srcOffset on to `dst` in the way `mode` says. With UPLOAD_NONE it is unpacked straight to `dst`. A
 * negative size means all of it. */
void queue_tile_upload(u32 mode, void *packed, void *dst, s32 size, void *unpackBuf, u32 srcOffset)
{
    struct DispEntry *entry;

    gWorld->uploadTop = gWorld->uploadTop != NULL ? gWorld->uploadTop + 1 : gWorkBuf->uploads;
    entry = gWorld->uploadTop;
    entry->mode = mode;
    entry->dst = dst;
    entry->srcOffset = srcOffset;
    entry->tiles = (size < 0 ? read_packed_length(packed) : size) >> 5;
    entry->job.src = packed;

    if (mode != UPLOAD_NONE)
    {
        if (unpackBuf == NULL)
            entry->job.dst = gWorld->tileBank;
        else
            entry->job.dst = unpackBuf;
    }
    else
    {
        entry->job.dst = dst;
    }

    entry->job.state = UNPACK_PENDING;
}
