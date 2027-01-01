/* The lines of text, tiles and graphics that the screens with the save slots share. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/battle_draw.h"
#include "gfx/archive.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "gfx/tile_heap.h"
#include "menu/file_select.h"
#include "menu/menu_draw.h"
#include "menu/menu_sprites.h"
#include "menu/title_screen.h"
#include "minigame/tile_ring.h"
#include "script/menu_script.h"
#include "sound/mixer.h"
#include "struct/file_select.h"
#include "struct/menu_sound.h"
#include "struct/palette_fader.h"
#include "struct/save_file.h"
#include "struct/script.h"
#include "struct/songs.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/text_obj.h"
#include "struct/title_screen.h"
#include "struct/unpack_job.h"
#include "system/dma_queue.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/party.h"
#include "system/ram_routines.h"
#include "system/save.h"
#include "system/save_slots.h"
#include "system/session.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/unpack.h"
#include "text/get_font.h"
#include "text/text_printer.h"
#include "text/text_system.h"

extern const u8 gMenuGfx[];

/* Fills info with what the menus show of a save slot. */
void save_slot_get_info(SaveSlotInfo *info, u8 slotIndex)
{
    SaveFile *save = gSaveFile;

    info->level[0] = save->slots[slotIndex].data.party.bros[PARTY_MARIO].level;
    info->level[1] = save->slots[slotIndex].data.party.bros[PARTY_LUIGI].level;
    info->sprites[0] = *save->slots[slotIndex].data.party.sprites;
    info->sprites[1] = save->slots[slotIndex].data.party.sprites[1];
    info->coins = save->slots[slotIndex].data.party.coins;

    u32 t = DIV(save->slots[slotIndex].data.playTime, 60 * 60 * 60);
    if (t > 99)
    {
        info->minutes = 59;
        info->hours = 99;
    }
    else
    {
        info->hours = t;
        t = DIV(save->slots[slotIndex].data.playTime, 60 * 60);
        info->minutes = MOD(t, 60);
    }

    t = save->slots[slotIndex].data.room.leader;
    info->area = save->slots[slotIndex].data.room.bros[t].room;
    info->bros = (save->slots[slotIndex].data.room.together || save->slots[slotIndex].data.room.switching)
                     ? 2
                     : save->slots[slotIndex].data.room.leader;
}

/* Draws a text in one line at (x, y) of the tiles at base, as far as it fits into maxTiles tiles.
 * TEXT_COMMAND is skipped, 0xFE takes the next character from font 1, if there is one. */
void draw_text_line(u8 *base, u8 maxTiles, u16 x, u16 y, u8 *text, u8 palette)
{
    u32 **fonts = get_font(1);

    y += (fonts[0][0] & 0xF) << 2;
    y++;
    palette &= 0xF;

    while (*text != 0)
    {
        s32 ch;

        /* the text stops where the next letter would not fit in the tiles */
        if (x + 8 > maxTiles * 8)
            break;

        do
        {
            ch = *text++;
        } while (ch == TEXT_COMMAND);

        s32 fontIdx = 0xFF - ch;
        if (fontIdx == GLYPH_SET_NONE)
            break;

        if (fontIdx > 1)
        {
            fontIdx = 0;
        }
        else
        {
            /* a font that is not loaded: the character is left out */
            if (fonts[fontIdx] == NULL)
                continue;

            ch = *text++;
        }

        /* the letter is drawn; the next one starts after its width, with one pixel of space */
        text_draw_glyph((u32 *)base, maxTiles, x, y, fonts[fontIdx], ch, palette, 0);
        s32 nextX = x + 1;
        x = nextX + ((fonts[fontIdx][ch / 8 + 1] >> ((ch & 7) << 2)) & 0xF);
    }
}

/* Entry idx of the menu graphics, a table of offsets with the data behind it, and its length, if len_out is
 * given. */
const u8 *menu_gfx_get(u32 idx, s32 *len_out)
{
    const u8 *entry = ARCHIVE_ENTRY(gMenuGfx, idx);

    if (len_out != NULL)
    {
        const u8 *end = ARCHIVE_ENTRY(gMenuGfx, idx + 1);

        *len_out = end - entry;
    }

    return entry;
}

/* Unpacks src to dst over a block of the heap and returns the unpacked size. With direct the data stays in
 * the new block, which the caller doesn't get (not used). */
s32 unpack_to(const u8 *src, void *dst, u32 direct)
{
    s32 size = read_packed_length(src);

    if (direct != 0)
    {
        dst = heap_alloc_block(1, size, "WORK");
        gRamDecompressRoutine(src, dst);
    }
    else
    {
        void *unpacked = heap_alloc_block(1, size, "WORK");

        gRamDecompressRoutine(src, unpacked);
        CpuCopy32(unpacked, dst, size);
        heap_free(unpacked);
    }

    return size;
}

/* The number of the tile at a VRAM offset within the tile block of BG0. */
u32 vram_tile_index(u8 *addr)
{
    u32 charBase = (REG_BUF_BG0CNT & 0xC) << 12;

    return ((u32)addr - charBase) % (2 * BG_CHAR_SIZE) / TILE_SIZE_4BPP;
}

/* Fills a rectangle of a tile map with numbers counted up from firstTile, or with 0 without flag. The
 * position is in pixels, the size in tiles. */
void fill_tile_rect(u16 *map, s32 x, s32 y, s32 width, s32 height, u16 firstTile, u8 flag)
{
    x >>= 3;
    y >>= 3;
    width += x;

    height += y;
    for (u16 tileY = y; tileY < height; tileY++)
    {
        for (u16 tileX = x; tileX < width; tileX++)
        {
            if (flag == 0)
                (map + tileY * 32)[tileX] = flag;
            else
                (map + tileY * 32)[tileX] = firstTile++;
        }
    }
}
