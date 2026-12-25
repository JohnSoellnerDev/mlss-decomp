/* The save menu in the game: choosing a slot, writing it block by block, and the copy to it. */

#include <string.h>

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/battle_draw.h"
#include "field/room_build.h"
#include "gfx/palette_fader.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "gfx/tile_heap.h"
#include "menu/file_select.h"
#include "menu/menu_draw.h"
#include "menu/menu_sprites.h"
#include "menu/save_menu.h"
#include "minigame/tile_ring.h"
#include "script/menu_script.h"
#include "sound/mixer.h"
#include "struct/menu_sound.h"
#include "struct/palette_fader.h"
#include "struct/party.h"
#include "struct/room.h"
#include "struct/save_file.h"
#include "struct/save_menu.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/text_obj.h"
#include "struct/unpack_job.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/save.h"
#include "system/save_slots.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/unpack.h"
#include "text/get_font.h"
#include "text/text_printer.h"

/* A line ends at a 0 that follows TEXT_COMMAND. */
#define TRACK_LINE_END(text, i) ((text)[i] == 0 && (text)[(i) - 1] == TEXT_COMMAND)

/* SaveMenu.task.state */
enum SaveMenuState
{
    SAVE_MENU_INIT,
    SAVE_MENU_UNPACK_TILES,
    SAVE_MENU_LOAD_TILES,
    SAVE_MENU_INIT_SPRITES,
    SAVE_MENU_MAKE_SPRITES,
    SAVE_MENU_MAKE_TEXT,
    SAVE_MENU_UNPACK_BG,

    SAVE_MENU_LOAD_BG,
    SAVE_MENU_LOAD_MAPS,
    SAVE_MENU_SET_DISPLAY,
    SAVE_MENU_WAIT_UNPACK,
    SAVE_MENU_FADE_IN,
    SAVE_MENU_WAIT_FADE_IN,

    SAVE_MENU_CHOOSE,
    SAVE_MENU_SAVE,
    SAVE_MENU_FAILED,

    SAVE_MENU_FADE_OUT = 18,
    SAVE_MENU_CLOSE
};

/* SaveMenu.row */
enum SaveMenuRow
{
    SAVE_MENU_ROW_SAVE,
    SAVE_MENU_ROW_TITLE, /* back to the title screen: resets the game */
    SAVE_MENU_ROW_BACK
};

#define SAVE_MENU_ROW     0x7F
#define SAVE_MENU_CONFIRM 0x80 /* the question about the row is open */

/* SaveMenu.slotFlags */
#define SLOT_EMPTY      1
#define SLOT_SAME_NAME  2 /* the old and the new save's areas have names with the same first part, */
#define SLOT_OTHER_NAME 4 /* or names that begin differently */

/* SaveMenu.marioAlone: saves in area 0x113 are shown on a tilemap of their own */
#define OLD_SAVE_IN_113 1
#define NEW_SAVE_IN_113 2

#define SE_NEW_SAVE_SHOWN 0xA2 /* the picture of the old one is covered, then the new one is there */

/* SaveMenu.redraw */
#define SAVE_MENU_REDRAW_TEXT 1
#define SAVE_MENU_FREE_TEXT   2
#define SAVE_MENU_ALLOC_TEXT  3

/* SaveMenu.redrawPart */
#define REDRAW_BOX_AND_NAME 0
#define REDRAW_BOX          1
#define REDRAW_NAME         2

#define SAVE_MENU_REDRAW(menu, part)            \
    {                                           \
        (menu)->redraw = SAVE_MENU_REDRAW_TEXT; \
        (menu)->redrawPart = (part);            \
        (menu)->textPos = 0;                    \
    }

/* The name of the area, uncovered and covered by two pens */
#define NAME_X       32 /* where the names of the area begin */
#define PEN_Y        136
#define PEN_Y_HIDDEN 192

#define SAVE_MENU_ANSWER_Y(row) ((row) * 13 + 86)

#define SAVE_TIMER_WRITING 0xFF /* SaveMenu.timer: the blocks are being written */

/* ==========================================================================
 * The task and its input
 * ========================================================================== */

/* The area entry the selected save slot was written in. */
static inline u32 save_area_entry(struct SaveFile *file)
{
    u8 leader = file->slots[CUR_SAVE_SLOT].data.room.leader;

    return file->slots[CUR_SAVE_SLOT].data.room.bros[leader].room;
}

/* Byte i of language track n. */
static inline const u8 *track_at(u8 **tracks, s32 n, s32 i)
{
    return tracks[n] + i;
}

extern const u8 gSaveMenuClass[];
extern const u8 gSaveMenuDrawTaskClass[];
extern const u8 gHeapTagSaveMenuDraw[];
extern const u8 gHeapTagSaveMenuFader[];

/* Opens the save menu. All keys work while it is open and repeat faster. */
void *save_menu_create(struct SaveMenu *obj, u32 prio, const u8 *tag, s32 b)
{
    struct Task *child;
    void *menuMem;
    void *menu;

    task_insert(&obj->task, prio, tag);
    obj->task.vtable = gSaveMenuClass;

    obj->keys = &gSys.keys[1];
    obj->savedKeyMask = gSys.keyMask;
    gSys.keyMask = KEYS_ALL;
    obj->savedKeyDelay = obj->keys->delay;
    obj->savedKeyInterval = obj->keys->interval;
    obj->keys->delay = 10;
    obj->keys->interval = 8;

    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    frame_update();
    gSys.oamSwap = 1;
    gSys.cpuCopy = 1;

    child = heap_new(sizeof(struct Task), 0, gHeapTagSaveMenuDraw, 1);
    task_insert(child, 8, gHeapTagSaveMenuDraw);
    child->vtable = gSaveMenuDrawTaskClass;
    obj->drawTask = child;

    menuMem = heap_new(sizeof(struct PaletteFader), 0, gHeapTagSaveMenuFader, 1);
    menu = palette_fader_init(menuMem, 8, gHeapTagSaveMenuFader, 8);
    obj->fader = menu;
    obj->drawTask->parent = &obj->task;

    return obj;
}

/* Closes the save menu. */
void save_menu_destroy(struct SaveMenu *screen, u32 flags)
{
    screen->task.vtable = gSaveMenuClass;
    REG_BUF_DISPCNT = 0;
    REG_BUF_WININ = 0;
    REG_BUF_WINOUT = 0;
    REG_BUF_BLDCNT = 0;
    gSys.oamSwap = 0;
    gSys.oamBank = 0;
    gSys.cpuCopy = 0;

    if (screen->script != NULL)
        menu_script_destroy(screen->script, 3);

    sprites_free();
    if (screen->map != NULL)
        heap_delete_array(screen->map);
    if (screen->fader != NULL)
        palette_fader_destroy(screen->fader, 3);
    if (screen->drawTask != NULL)
        task_remove(screen->drawTask, 3);
    task_remove(&screen->task, flags);
}

extern const u8 gHeapTagSaveMenuMap[];
extern const u8 gHeapTagSaveMenuGfx[];
extern const u8 gHeapTagSaveMenuScript[];
extern const u8 gSaveMenuMapEntries[];

/* The save menu, one frame: loads its graphics step by step, takes the input, saves (one block of the EEPROM
 * per frame) while the new area name is written over the old one, and returns to the room or resets the
 * game. */
void save_menu_update(struct SaveMenu *obj)
{
    void *state = obj->task.parent;

    switch (obj->task.state)
    {
    case SAVE_MENU_INIT:
    {
        u8 **tracks;
        u8 **tables;
        u32 **fonts;
        u8 *text;
        s32 code;
        s32 font;
        s32 i;

        tracks = gSaveMenuTexts[gSys.lang];
        obj->saveFile = gSaveFile;
        obj->marioAlone = 0;
        obj->newNameWidth = 0;
        obj->newNameStart = 0;

        if (((obj->saveFile->slotsUsed >> gSaveSlotCtl.bits.slot) & 1) == 0)
        {
            obj->slotFlags = SLOT_EMPTY;
            MEM_FILL(0, &obj->slot, sizeof(obj->slot));
            obj->oldNameWidth = 0;
        }
        else
        {
            fonts = get_font(3);

            if (obj->saveFile->slots[CUR_SAVE_SLOT].index == SAVE_SLOT_BROKEN)
            {
                tables = gSaveMenuTexts[gSys.lang];
                obj->slotFlags = SLOT_EMPTY;
                MEM_FILL(0, &obj->slot, sizeof(obj->slot));
                obj->slot.area = NO_AREA;
                text = tables[SAVE_MENU_TEXT_NO_SAVE];
            }
            else
            {
                obj->slotFlags = 0;
                save_slot_get_info(&obj->slot, CUR_SAVE_SLOT);
                if (obj->slot.area == ROOM_MARIO_ALONE)
                    obj->marioAlone |= OLD_SAVE_IN_113;
                text = room_area_name(obj->slot.area);
            }

            obj->oldNameWidth = 0;

            if (text != NULL)
            {
                while (*text != 0)
                {
                    do
                    {
                        code = *text++;
                    } while (code == TEXT_COMMAND);

                    font = GLYPH_SET(code);
                    if (font > 1)
                    {
                        font = 0;
                    }
                    else
                    {
                        if (fonts[font] == NULL)
                            continue;
                        code = *text++;
                    }

                    if (font == 0 && code == ' ')
                    {
                        obj->oldNameWidth += 2;
                    }
                    else
                    {
                        s32 next = obj->oldNameWidth + 1;

                        obj->oldNameWidth = next + glyph_width(fonts, font, code);
                    }
                }

                obj->oldNameWidth += 2;
            }
        }

        obj->saving = 0;
        obj->row = SAVE_MENU_ROW_SAVE;
        obj->choice = 1;
        obj->showNew = 0;
        obj->redraw = 0;
        obj->redrawPart = REDRAW_BOX_AND_NAME;
        obj->textPos = 0;
        obj->win0H = 0;
        obj->nameReady = 0;
        obj->nameWritten = 0;
        obj->nameStep = 0;
        obj->nextBlock = 0;
        obj->fading = 0;
        obj->unused65 = 0;
        obj->unused66 = 4;
        obj->timer = 0;

        obj->map = NEW(heap_new_array(BG_MAP_SIZE, 1, gHeapTagSaveMenuMap, 1));
        obj->rowY[0] = 46;
        obj->rowY[1] = 59;

        for (i = 0; track_at(tracks, 0, i)[0] != 0 || track_at(tracks, 0, i)[-1] == TEXT_COMMAND; i++)
        {
            if (track_at(tracks, 0, i)[0] == 0 && track_at(tracks, 0, i)[-1] == TEXT_COMMAND)
                obj->rowY[1] += 13;
        }

        obj->rowY[2] = obj->rowY[1] + 13;

        for (i = 0; track_at(tracks, 1, i)[0] != 0 || track_at(tracks, 1, i)[-1] == TEXT_COMMAND; i++)
        {
            if (track_at(tracks, 1, i)[0] == 0 && track_at(tracks, 1, i)[-1] == TEXT_COMMAND)
                obj->rowY[2] += 13;
        }

        obj->task.state = SAVE_MENU_UNPACK_TILES;
        break;
    }

    case SAVE_MENU_UNPACK_TILES:
        gUnpackTask = NULL;
        gSys.palMask = 0;
        obj->packed = menu_gfx_get(MENU_GFX_SAVE_SPRITES, NULL);
        obj->objTilesSize = read_packed_length(obj->packed);
        obj->unpacked = heap_alloc_block(1, obj->objTilesSize, gHeapTagSaveMenuGfx);
        gRamDecompressRoutine(obj->packed, obj->unpacked);
        label_tiles_unpack(obj->unpacked);

        obj->task.state = SAVE_MENU_LOAD_TILES;
        break;

    case SAVE_MENU_LOAD_TILES:
        CpuCopy32(obj->unpacked, OBJ_TILES(32), obj->objTilesSize);
        heap_free(obj->unpacked);
        obj->task.state = SAVE_MENU_INIT_SPRITES;
        break;

    case SAVE_MENU_INIT_SPRITES:
        sprites_init(obj->objTilesSize + 32 * TILE_SIZE_4BPP, 0, 0, 0);
        obj->task.state = SAVE_MENU_MAKE_SPRITES;
        break;

    case SAVE_MENU_MAKE_SPRITES:
        save_menu_make_sprites(obj);
        obj->task.state = SAVE_MENU_MAKE_TEXT;
        break;

    case SAVE_MENU_MAKE_TEXT:

        obj->script = menu_script_init(heap_new(sizeof(struct MenuScript), 0, gHeapTagSaveMenuScript, 0), 7,
                                       gHeapTagSaveMenuScript);
        obj->script->task.parent = &obj->task;
        MEM_FILL(0, BG_TILES(2, 0), BG_CHAR_SIZE);
        obj->tileHeap = menu_script_init_text(obj->script, 0, 15, (u32)BG_TILES(2, 0), 600 * TILE_SIZE_4BPP,
                                              obj->map, 0, 896 * TILE_SIZE_4BPP, 15, 1);
        obj->redraw = SAVE_MENU_ALLOC_TEXT;
        save_menu_draw_text(obj);

        obj->task.state = SAVE_MENU_UNPACK_BG;
        break;

    case SAVE_MENU_UNPACK_BG:
        obj->vramEnd = 0;
        obj->packed = menu_gfx_get(MENU_GFX_SAVE_BG, NULL);
        obj->bgSize = read_packed_length(obj->packed);
        obj->unpacked = heap_alloc_block(1, obj->bgSize, gHeapTagSaveMenuGfx);
        gRamDecompressRoutine(obj->packed, obj->unpacked);
        obj->packed = menu_gfx_get(MENU_GFX_SAVE_BG_LANG + gSys.lang, NULL);
        unpack_to(obj->packed, obj->unpacked + MENU_LANG_TILES, 0);

        obj->task.state = SAVE_MENU_LOAD_BG;
        break;

    case SAVE_MENU_LOAD_BG:
        CpuCopy32(obj->unpacked, (void *)(obj->vramEnd + VRAM), obj->bgSize);
        heap_free(obj->unpacked);
        obj->vramEnd += obj->bgSize;
        VRAM_END_ROUND_UP(obj);

        obj->task.state = SAVE_MENU_LOAD_MAPS;
        break;

    case SAVE_MENU_LOAD_MAPS:
    {
        u8 keys[2];
        s32 i;

        memcpy(keys, gSaveMenuMapEntries + 1, 2);

        for (i = 0; i < 2; i++)
        {
            LOAD_TILE_MAP(obj, obj->maps[i], keys[i]);
        }

        LOAD_TILE_MAP(obj, obj->maps[2], keys[1]);
        fill_tile_rect((u16 *)(obj->maps[2] + VRAM), 168, 64, 5, 7, 0, 0);
        obj->task.state = SAVE_MENU_SET_DISPLAY;
        break;
    }

    case SAVE_MENU_SET_DISPLAY:
    {
        s32 len;

        if (gSys.gbPlayer == 0)
            obj->packed = menu_gfx_get(MENU_GFX_SAVE_PALETTES, &len);
        else
            obj->packed = menu_gfx_get(MENU_GFX_SAVE_PALETTES_GBPLAYER, &len);

        CpuCopy32(obj->packed, BG_PALETTE(0), len);
        gSys.bgPalDirty = ALL_PALETTES;
        REG_BUF_BG0VOFS = 0;
        REG_BUF_BG0HOFS = 0;
        REG_BUF_BG2VOFS = 0;
        REG_BUF_BG2HOFS = 0;
        REG_BUF_BG3HOFS = 0;
        REG_BUF_BG3VOFS = 0;

        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(26);
        REG_BUF_BG3CNT = SLOT_MAP_BGCNT(obj->maps[0]);

        REG_BUF_WIN0H = WIN_RANGE(NAME_X, NAME_X);
        REG_BUF_WIN0V = WIN_RANGE(128, 144);
        REG_BUF_WININ = (WIN_BG_ALL & ~WIN_BG0) | WIN_OBJ;
        REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;

        if (obj->slotFlags != 0)
        {
            REG_BUF_BG2CNT = SLOT_MAP_BGCNT(obj->maps[1]);
            obj->dispcnt = DISPLAY_SLOT_MAP | DISPCNT_WIN0_ON;
        }
        else if (obj->marioAlone != 0)
        {
            REG_BUF_BG2CNT = SLOT_MAP_BGCNT(obj->maps[2]);
            obj->dispcnt = DISPLAY_SLOT_MAP | DISPCNT_WIN0_ON;
        }
        else
        {
            obj->dispcnt = DISPLAY_BROS | DISPCNT_WIN0_ON;
        }

        obj->task.state = SAVE_MENU_WAIT_UNPACK;
        break;
    }

    case SAVE_MENU_WAIT_UNPACK:
        if (gUnpackQueueCount != 0)
            break;

        SAVE_MENU_REDRAW(obj, REDRAW_BOX_AND_NAME);
        obj->task.state = SAVE_MENU_FADE_IN;
        break;

    case SAVE_MENU_FADE_IN:
        if (obj->fading != 1)
            save_menu_fade_in(obj);
        obj->task.state = SAVE_MENU_WAIT_FADE_IN;
        break;

    case SAVE_MENU_WAIT_FADE_IN:
        if (save_menu_fading(obj))
            break;
        obj->task.state = SAVE_MENU_CHOOSE;
        break;

    case SAVE_MENU_CHOOSE:
    {
        u8 result = save_menu_input(obj);

        if (result == 1)
        {
            obj->task.state = SAVE_MENU_FADE_OUT;
            break;
        }

        if (result != 2)
            break;
        obj->task.state = SAVE_MENU_SAVE;
        break;
    }

    case SAVE_MENU_SAVE:
        if (obj->saving != 2)
            break;

        save_menu_step_name(obj);
        if (obj->timer == 0)
        {
            s32 i;

            if (obj->nameWritten != 1)
                break;
            if (obj->cover[0]->flags.animDone)
            {
                music_resume_players(obj->songMask, obj->songs, FULL_VOLUME);
                obj->task.state = SAVE_MENU_FADE_OUT;
                break;
            }

            if (obj->cover[0]->frame == 9 && obj->showNew == 0)
            {
                play_sound(SE_NEW_SAVE_SHOWN, -1);
                obj->showNew = 1;

                if (obj->slotFlags & SLOT_EMPTY)
                {
                    if (obj->marioAlone & NEW_SAVE_IN_113)
                    {
                        REG_BUF_BG2CNT = SLOT_MAP_BGCNT_AT(obj->maps[2]);
                        obj->dispcnt = DISPLAY_SLOT_MAP;
                        REG_BUF_DISPCNT = DISPLAY_SLOT_MAP;
                    }
                    else
                    {
                        obj->dispcnt = DISPLAY_BROS;
                        REG_BUF_DISPCNT = DISPLAY_BROS;
                    }

                    obj->slotFlags = 0;
                }
                else
                {
                    if (obj->marioAlone & NEW_SAVE_IN_113)
                    {
                        REG_BUF_BG2CNT = SLOT_MAP_BGCNT_AT(obj->maps[2]);
                        obj->dispcnt = DISPLAY_SLOT_MAP;
                        REG_BUF_DISPCNT = DISPLAY_SLOT_MAP;
                    }
                    else
                    {
                        obj->dispcnt = DISPLAY_BROS;
                        REG_BUF_DISPCNT = DISPLAY_BROS;
                    }

                    obj->oldHeroes[0]->y = HERO_SPRITE_Y_HIDDEN;
                    obj->oldHeroes[1]->y = HERO_SPRITE_Y_HIDDEN;
                }

                obj->newHeroes[0]->y = HERO_SPRITE_Y;
                obj->newHeroes[1]->y = HERO_SPRITE_Y;
                SAVE_MENU_REDRAW(obj, REDRAW_BOX_AND_NAME);
                break;
            }

            if (!obj->cover[0]->flags.hold)
                break;

            gSys.soundOn = 1;
            gSys.maySleep = 1;
            gSys.resetCombo = 1;

            /* BUG: there are only four, cover[4] is never made */
            for (i = 0; i < 5; i++)
            {
                obj->cover[i]->flags.hold = 0;
                obj->cover[i]->flags.mode = ANIM_HOLD_LAST;
            }
        }
        else if (obj->timer == SAVE_TIMER_WRITING)
        {
            if (obj->nameReady == 0)
                break;

            task_run(obj->drawTask);
            frame_update();

            obj->nextBlock = save_slot_write_blocks(obj->nextBlock, 8);
            if (obj->nextBlock == SAVE_BLOCK_FAILED)
            {
                sound_driver_init();
                obj->saveFile->slots[CUR_SAVE_SLOT].index = SAVE_SLOT_BROKEN;
                gSys.maySleep = 1;
                gSys.resetCombo = 1;
                SAVE_MENU_REDRAW(obj, REDRAW_BOX_AND_NAME);
                obj->timer = 0;
                REG_BUF_WIN0H = 0;

                obj->task.state = SAVE_MENU_FAILED;
                break;
            }

            if (obj->nextBlock == SAVE_SLOT_FIRST_BLOCK(CUR_SAVE_SLOT + 1))
            {
                sound_driver_init();
                obj->timer = 0;
            }
        }
        else
        {
            if (++obj->timer <= 42)
                break;

            obj->timer = SAVE_TIMER_WRITING;
            sound_dma_reset();
            gSys.soundOn = 0;
        }
        break;

    case SAVE_MENU_FAILED:
        if (obj->writer->y < PEN_Y_HIDDEN)
            obj->writer->y += 4;
        if (obj->eraser->y < PEN_Y_HIDDEN)
            obj->eraser->y += 4;
        if (obj->writerDone->y < PEN_Y_HIDDEN)
            obj->writerDone->y += 4;

        if (obj->timer == 0)
            gSys.soundOn = 1;
        else if (obj->timer == 10)
            music_resume_players(obj->songMask, obj->songs, FULL_VOLUME / 2);

        if (++obj->timer <= 180)
            break;
        if (!(obj->keys->pressed & (A_BUTTON | B_BUTTON)))
            break;

        obj->row = SAVE_MENU_ROW_SAVE;
        obj->task.state = SAVE_MENU_FADE_OUT;
        break;

    case SAVE_MENU_FADE_OUT:
        if ((obj->row & SAVE_MENU_ROW) == SAVE_MENU_ROW_TITLE)
            save_menu_fade_out(obj, FADE_WHITE);
        else
            save_menu_fade_out(obj, 0);

        obj->task.state = SAVE_MENU_CLOSE;
        break;

    case SAVE_MENU_CLOSE:
    {
        u8 row;

        if (save_menu_fading(obj))
            break;

        row = obj->row & SAVE_MENU_ROW;
        BG_PALETTE(0)[0] = 0;
        gSys.bgPalDirty = 1;
        gSys.keyMask = obj->savedKeyMask;
        obj->keys->delay = obj->savedKeyDelay;
        obj->keys->interval = obj->savedKeyInterval;
        gUnpackTask = unpack_queue_run;

        if (obj != NULL)
            save_menu_destroy(obj, 3);

        if (row == SAVE_MENU_ROW_TITLE)
        {
            restart_game();
            break;
        }

        task_resume(state);
        break;
    }
    }
}

/* Adds the width of name up to its next 0 to width (font: 1 for a character after 0xFE, otherwise 0) */
#define ADD_NAME_WIDTH(width)                              \
    while (*name != 0)                                     \
    {                                                      \
        do                                                 \
        {                                                  \
            code = *name++;                                \
        } while (code == TEXT_COMMAND);                    \
                                                           \
        font = GLYPH_SET(code);                            \
        if (font == GLYPH_SET_NONE)                        \
            break;                                         \
                                                           \
        if (font > 1)                                      \
        {                                                  \
            font = 0;                                      \
        }                                                  \
        else                                               \
        {                                                  \
            if (fonts[font] == NULL)                       \
                continue;                                  \
            code = *name++;                                \
        }                                                  \
                                                           \
        if (font == 0 && code == ' ')                      \
        {                                                  \
            width += 2;                                    \
        }                                                  \
        else                                               \
        {                                                  \
            s32 next = width + 1;                          \
                                                           \
            width = next + glyph_width(fonts, font, code); \
        }                                                  \
    }

/* The keys in the menu and in the question about a row. Returns 1 when the menu is to be left, 2 when the
 * game is to be saved: then the save file has the current game already and the pens for the area's name are
 * set up. */
u8 save_menu_input(struct SaveMenu *menu)
{
    void *room = menu->task.parent;
    u32 **fonts;
    u8 *name;
    u8 *oldName;
    s32 code;
    s32 font;
    u8 newChar;
    u8 oldChar;

    if (menu->row & SAVE_MENU_CONFIRM)
    {
        if (menu->keys->pressed & A_BUTTON)
        {
            if (menu->choice != 0)
            {
                play_sound(SE_MENU_BACK, -1);
                menu->row &= SAVE_MENU_ROW;
                menu->cursor->y = menu->rowY[menu->row];
                SAVE_MENU_REDRAW(menu, REDRAW_BOX_AND_NAME);
            }
            else
            {
                fonts = get_font(3);
                if ((menu->saveFile->slotsUsed >> CUR_SAVE_SLOT) & 1)
                    menu->nextBlock = SAVE_SLOT_FIRST_BLOCK(CUR_SAVE_SLOT);

                room_write_save(room);
                save_slot_update(SAVE_SLOT_STORE);
                gSys.maySleep = 0;
                gSys.resetCombo = 0;

                if (save_area_entry(menu->saveFile) == ROOM_MARIO_ALONE)
                    menu->marioAlone |= NEW_SAVE_IN_113;

                name = room_area_name(save_area_entry(menu->saveFile));
                menu->newNameStart = 0;
                menu->newNameWidth = 0;

                if (name != NULL)
                {
                    ADD_NAME_WIDTH(menu->newNameStart);

                    menu->newNameWidth = menu->newNameStart;
                    ADD_NAME_WIDTH(menu->newNameWidth);

                    menu->newNameWidth += 2;
                }

                if (!(menu->slotFlags & SLOT_EMPTY))
                {
                    oldName = room_area_name(menu->slot.area);
                    name = room_area_name(save_area_entry(menu->saveFile));
                    if (oldName != NULL && name != NULL)
                    {
                        if (oldName == name)
                        {
                            menu->slotFlags = 0;
                        }
                        else
                        {
                            while (*name != 0 || *oldName != 0)
                            {
                                do
                                {
                                    newChar = *(name++);
                                } while (newChar == TEXT_COMMAND);

                                do
                                {
                                    oldChar = *(oldName++);
                                } while (oldChar == TEXT_COMMAND);

                                if (newChar == 0 && oldChar == 0)
                                {
                                    menu->slotFlags |= SLOT_SAME_NAME;
                                    break;
                                }

                                if (newChar != oldChar)
                                {
                                    menu->slotFlags |= SLOT_OTHER_NAME;
                                    break;
                                }
                            }
                        }
                    }
                }

                menu->choice = SAVE_CHOICE_MADE;
                menu->timer = 1;
                menu->songMask = music_fade_out_players(menu->songs, 30);
                sprite_turn_off(menu->cursor);
                menu->saving = 2;

                SAVE_MENU_REDRAW(menu, REDRAW_BOX);
                if (menu->slotFlags & SLOT_EMPTY)
                {
                    if (menu->slot.area == NO_AREA)
                    {
                        menu->slot.area = 0;
                        REG_BUF_WIN0H = WIN_RANGE(NAME_X, menu->oldNameWidth + NAME_X);
                        REG_BUF_WIN0V = WIN_RANGE(128, 144);
                        REG_WIN0H = WIN_RANGE(NAME_X, menu->oldNameWidth + NAME_X);
                        REG_WIN0V = WIN_RANGE(128, 144);
                    }
                    else
                    {
                        REG_BUF_WIN0H = WIN_RANGE(NAME_X, menu->newNameWidth + NAME_X);
                        REG_BUF_WIN0V = WIN_RANGE(128, 144);
                        REG_WIN0H = WIN_RANGE(NAME_X, menu->newNameWidth + NAME_X);
                        REG_WIN0V = WIN_RANGE(128, 144);
                    }

                    REG_BUF_WININ = (WIN_BG_ALL & ~WIN_BG0) | WIN_OBJ;
                    REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
                    menu->nameStep = NAME_WRITER_COMES;
                    menu->nameReady = 1;
                }
                else if (menu->slotFlags & (SLOT_SAME_NAME | SLOT_OTHER_NAME))
                {
                    REG_BUF_WIN0H = WIN_RANGE(menu->oldNameWidth + NAME_X, menu->oldNameWidth + NAME_X);
                    REG_BUF_WIN0V = WIN_RANGE(128, 144);
                    REG_BUF_WININ = (WIN_BG_ALL & ~WIN_BG0) | WIN_OBJ;
                    REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
                    menu->eraser->x = menu->oldNameWidth + NAME_X;
                    menu->nameStep = NAME_ERASER_COMES;
                }
                else
                {
                    menu->writer->x = menu->newNameWidth + 40;
                    menu->nameStep = NAME_WRITER_COMES;
                    menu->nameReady = 1;
                }

                play_sound(SE_MENU_CONFIRM, -1);
                return 2;
            }
        }
        else if (menu->keys->pressed & B_BUTTON)
        {
            play_sound(SE_MENU_BACK, -1);
            menu->row &= SAVE_MENU_ROW;
            menu->cursor->y = menu->rowY[menu->row];
            SAVE_MENU_REDRAW(menu, REDRAW_BOX_AND_NAME);
        }
        else if (menu->keys->pressed & DPAD_UP)
        {
            if (menu->choice == 0)
                menu->choice = 1;
            else
                menu->choice--;

            menu->cursor->y = SAVE_MENU_ANSWER_Y(menu->choice);
            play_sound(SE_MENU_MOVE, -1);
        }
        else if (menu->keys->pressed & DPAD_DOWN)
        {
            if (menu->choice == 1)
                menu->choice = 0;
            else
                menu->choice++;

            menu->cursor->y = SAVE_MENU_ANSWER_Y(menu->choice);
            play_sound(SE_MENU_MOVE, -1);
        }
    }
    else
    {
        if (menu->keys->pressed & B_BUTTON)
        {
            play_sound(SE_MENU_BACK, -1);
            menu->row = SAVE_MENU_ROW_BACK;
            return 1;
        }

        if (menu->keys->pressed & A_BUTTON)
        {
            if (menu->row == SAVE_MENU_ROW_BACK)
            {
                play_sound(SE_MENU_BACK, -1);
                return 1;
            }

            menu->row |= SAVE_MENU_CONFIRM;
            menu->choice = 1;
            menu->cursor->y = SAVE_MENU_ANSWER_Y(menu->choice);
            SAVE_MENU_REDRAW(menu, REDRAW_BOX_AND_NAME);
            play_sound(SE_MENU_CONFIRM, -1);
        }
        else if (menu->keys->pressed & DPAD_UP)
        {
            if (menu->row == SAVE_MENU_ROW_SAVE)
                menu->row = SAVE_MENU_ROW_BACK;
            else
                menu->row--;

            menu->cursor->y = menu->rowY[menu->row];
            play_sound(SE_MENU_MOVE, -1);
        }
        else if (menu->keys->pressed & DPAD_DOWN)
        {
            if (menu->row == SAVE_MENU_ROW_BACK)
                menu->row = SAVE_MENU_ROW_SAVE;
            else
                menu->row++;

            menu->cursor->y = menu->rowY[menu->row];
            play_sound(SE_MENU_MOVE, -1);
        }
    }

    return 0;
}

/* ==========================================================================
 * Drawing
 * ========================================================================== */

/* Five sprite coordinates (the save menu's four slot markers use the first four). */
struct Quint
{
    u32 w[5];
};

extern const struct Quint gSaveMenuCoverX;
extern const struct Quint gSaveMenuCoverY;

/* Makes the cursor, the two pens, the cover, and the bros of the old save and of the current game. */
void save_menu_make_sprites(struct SaveMenu *obj)
{
    struct Room *room;
    struct Quint coverX;
    struct Quint coverY;
    s32 i;

    room = (struct Room *)obj->task.parent;
    coverX = gSaveMenuCoverX;
    coverY = gSaveMenuCoverY;
    obj_palettes_load(5, PALETTES_SAVE_MENU, 0, 0, 0, &obj->slotMask, -1);

    obj->cursor = sprite_new(5, SPRITE_SAVE_MENU, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->cursor, SAVE_ANIM_CURSOR, -1, NULL, 0);
    sprite_turn_on(obj->cursor);
    obj->cursor->x = 36;
    obj->cursor->y = obj->rowY[obj->row];
    SPRITE_SET_PRIORITIES(obj->cursor, 0);
    obj->cursor->depth = MENU_SPRITE_DEPTH;
    SPRITE_PLAIN(obj->cursor);

    obj->writer = sprite_new(5, SPRITE_SAVE_MENU, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->writer, SAVE_ANIM_WRITER, -1, NULL, 0);
    MENU_SPRITE_SHOW(obj->writer, NAME_X, PEN_Y_HIDDEN, 0);
    obj->writer->flags.hold = 1;

    obj->eraser = sprite_new(5, SPRITE_SAVE_MENU, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->eraser, SAVE_ANIM_ERASER, -1, NULL, 0);
    MENU_SPRITE_SHOW(obj->eraser, NAME_X, PEN_Y_HIDDEN, 0);
    obj->eraser->flags.hold = 1;

    obj->writerDone = sprite_new(5, SPRITE_SAVE_MENU, 0, -1, -1, -1, -1);
    sprite_set_anim(obj->writerDone, SAVE_ANIM_WRITER_DONE, -1, NULL, 0);
    MENU_SPRITE_SHOW(obj->writerDone, NAME_X, PEN_Y_HIDDEN, 0);
    obj->writerDone->flags.hold = 1;

    for (i = 0; i < 4; i++)
    {
        obj->cover[i] = sprite_new(5, SPRITE_SAVE_MENU, 0, -1, -1, -1, -1);
        sprite_set_anim(obj->cover[i], SAVE_ANIM_COVER + i, -1, NULL, 0);
        sprite_turn_on(obj->cover[i]);
        obj->cover[i]->x = coverX.w[i];
        obj->cover[i]->y = coverY.w[i];
        obj->cover[i]->depth = MENU_SPRITE_DEPTH;

        if (i == 0)
        {
            SPRITE_SET_PRIORITIES(obj->cover[i], 0);
        }
        else
        {
            SPRITE_SET_PRIORITIES(obj->cover[i], 1);
        }

        SPRITE_PLAIN(obj->cover[i]);
        SPRITE_HOLD_LAST(obj->cover[i]);
    }

    if (!(obj->slotFlags & SLOT_EMPTY))
    {
        s32 k;

        for (k = 0; k < 2; k++)
        {
            if (obj->slot.sprites[k].spriteId != 0 && (obj->slot.bros == 2 || obj->slot.bros == k))
            {
                obj_palettes_load(0, sprite_entry(0, obj->slot.sprites[k].spriteId)->paletteId, 0, 0, 0,
                                  &obj->slotMask, -1);
                HERO_SPRITE_NEW(obj->oldHeroes[k], obj->slot.sprites[k]);
                MENU_SPRITE_SHOW(obj->oldHeroes[k], HERO_SPRITE_X(k), HERO_SPRITE_Y, 3);
                SPRITE_HOLD_LAST(obj->oldHeroes[k]);
            }
            else
            {
                MISSING_HERO_SPRITE_NEW(obj->oldHeroes[k], k, 0, &obj->slotMask);
                MENU_SPRITE_SHOW(obj->oldHeroes[k], HERO_SPRITE_X(k), HERO_SPRITE_Y, 3);
            }
        }
    }

    {
        s32 k;

        for (k = 0; k < 2; k++)
        {
            if (gPartySpriteRecs[k].spriteId == 0 ||
                (!room->together && !room->switching && room->leader != k))
            {
                MISSING_HERO_SPRITE_NEW(obj->newHeroes[k], k, 0, &obj->slotMask);
                MENU_SPRITE_SHOW(obj->newHeroes[k], HERO_SPRITE_X(k), HERO_SPRITE_Y_HIDDEN, 3);
            }
            else
            {
                obj_palettes_load(0, sprite_entry(0, gPartySpriteRecs[k].spriteId)->paletteId, 0, 0, 0,
                                  &obj->slotMask, -1);
                HERO_SPRITE_NEW(obj->newHeroes[k], gPartySpriteRecs[k]);
                MENU_SPRITE_SHOW(obj->newHeroes[k], HERO_SPRITE_X(k), HERO_SPRITE_Y_HIDDEN, 3);
                SPRITE_HOLD_LAST(obj->newHeroes[k]);
            }
        }
    }

    sprites_step_anims();
    sprites_draw();
    SORT_OAM_NODES();
}

/* Draws the coins, the play time and the faces of the bros, of the new save if it is shown, otherwise of the
 * old one. */
u16 *save_menu_draw_info(struct SaveMenu *view, u16 *oam)
{
    u8 hours;
    u8 minutes;

    if (view->showNew != 0)
    {
        u32 t;

        t = UDIV(view->saveFile->slots[CUR_SAVE_SLOT].data.playTime, 60 * 60 * 60);
        if (t > 99)
        {
            minutes = 59;
            hours = 99;
        }
        else
        {
            hours = t;
            t = UDIV(view->saveFile->slots[CUR_SAVE_SLOT].data.playTime, 60 * 60);
            minutes = UMOD(t, 60);
        }

        oam = draw_coins_and_time(oam, hours, minutes, view->saveFile->slots[CUR_SAVE_SLOT].data.party.coins);
        oam = draw_file_portraits(oam, view->saveFile->slots[CUR_SAVE_SLOT].data.party.sprites[0].otherFace,
                                  view->saveFile->slots[CUR_SAVE_SLOT].data.party.sprites[1].otherFace);
    }
    else
    {
        oam = draw_coins_and_time(oam, view->slot.hours, view->slot.minutes, view->slot.coins);
        oam = draw_file_portraits(oam, view->slot.sprites[0].otherFace, view->slot.sprites[1].otherFace);
    }

    return oam;
}

/* The question about the chosen row. The address is added up by hand: texts[...] has the operands the
 * other way round. */
#define QUESTION_TEXT(view, texts) \
    *(u8 **)((u32)(texts) + ((((view)->row & SAVE_MENU_ROW) + SAVE_MENU_TEXT_QUESTIONS) << 2))

/* prints a row of the menu and adds its line breaks to lines (p is not used) */
#define BOX_PRINT_ROW(view, n, y, texts, lines)                                                          \
    {                                                                                                    \
        u32 i;                                                                                           \
                                                                                                         \
        text_printer_setup(&(view)->printers[n], (view)->boxTiles, TEXT_BOX_WIDTH, 0, 0, 0, 0, 2, 5, 4); \
        text_set_string(&(view)->printers[n], 0, y, (texts)[SAVE_MENU_TEXT_ROWS + (n)]);                 \
                                                                                                         \
        for (i = 0;; i++)                                                                                \
        {                                                                                                \
            u8 *p;                                                                                       \
                                                                                                         \
            if (!TRACK_MORE((texts)[SAVE_MENU_TEXT_ROWS + (n)], i))                                      \
                break;                                                                                   \
                                                                                                         \
            if (TRACK_LINE_END((texts)[SAVE_MENU_TEXT_ROWS + (n)], i))                                   \
                (lines)++;                                                                               \
            text_print_char(&(view)->printers[n]);                                                       \
        }                                                                                                \
    }

/* Redraws, frees or allocates the two texts, as redraw and redrawPart say. While the game is saved the text
 * in the box appears two lines per frame. */
void save_menu_draw_text(struct SaveMenu *view)
{
    u32 mode = view->redraw;

    if (mode == SAVE_MENU_REDRAW_TEXT)
    {
        u8 *area = NULL;
        u8 **tbl = gSaveMenuTexts[gSys.lang];

        if (view->redrawPart != REDRAW_NAME)
        {
            if (view->textPos == 0)
                MEM_FILL(0, view->boxTiles, TEXT_BOX_SIZE);
            if (view->nextBlock == SAVE_BLOCK_FAILED)
            {
                BOX_PRINT(&view->printers[0], view->boxTiles, 9, 11, tbl[SAVE_MENU_TEXT_FAILED])
            }
            else if (view->choice & SAVE_CHOICE_MADE)
            {
                if (view->saving == 2 && view->timer == 0)
                {
                    BOX_PRINT(&view->printers[0], view->boxTiles, 5, 11, tbl[SAVE_MENU_TEXT_SAVED])
                }
                else
                {
                    s32 count = 0;
                    u32 i;

                    if (view->textPos == 0)
                    {
                        text_printer_setup(&view->printers[0], view->boxTiles, TEXT_BOX_WIDTH, 0, 0, 0, 0, 2,
                                           5, 4);
                        text_set_string(&view->printers[0], 0, 11, tbl[SAVE_MENU_TEXT_SAVING]);
                    }

                    i = view->textPos;
                    for (;;)
                    {
                        if (!TRACK_MORE(tbl[SAVE_MENU_TEXT_SAVING], i))
                        {
                            view->textPos = 0;
                            break;
                        }

                        if (TRACK_LINE_END(tbl[SAVE_MENU_TEXT_SAVING], i) && ++count == 3)
                            break;

                        text_print_char(&view->printers[0]);
                        i++;
                        view->textPos++;
                    }
                }
            }
            else if (view->row & SAVE_MENU_CONFIRM)
            {
                text_printer_setup(&view->printers[0], view->boxTiles, TEXT_BOX_WIDTH, 0, 0, 0, 0, 2, 5, 4);
                text_set_string(&view->printers[0], 0, 11, QUESTION_TEXT(view, tbl));
                PRINT_TRACK(&view->printers[0], QUESTION_TEXT(view, tbl))

                draw_text(view->boxTiles, TEXT_BOX_WIDTH, 0, 50, tbl[SAVE_MENU_TEXT_YES], TEXT_ON_BOX);
                draw_text(view->boxTiles, TEXT_BOX_WIDTH, 0, 63, tbl[SAVE_MENU_TEXT_NO], TEXT_ON_BOX);
            }
            else
            {
                s32 lines = 0;

                BOX_PRINT_ROW(view, SAVE_MENU_ROW_SAVE, 11, tbl, lines)
                BOX_PRINT_ROW(view, SAVE_MENU_ROW_TITLE, lines * 13 + 24, tbl, lines)
                BOX_PRINT_ROW(view, SAVE_MENU_ROW_BACK, lines * 13 + 37, tbl, lines)
            }

            if (view->textPos == 0)
                MEM_COPY(view->boxTiles, view->boxTiles - TEXT_VRAM_BASE(view), TEXT_BOX_SIZE);
        }

        if (view->redrawPart != REDRAW_BOX)
        {
            if (view->win0H != 0)
            {
                REG_BUF_WIN0H = view->win0H;
                view->win0H = 0;
                view->nameReady = 1;
            }

            MEM_FILL(0, view->areaTiles, AREA_NAME_SIZE);
            if (view->nextBlock == SAVE_BLOCK_FAILED || view->slot.area == NO_AREA)
            {
                area = tbl[SAVE_MENU_TEXT_NO_SAVE];
            }
            else if (view->nameStep == NAME_WRITER_COMES || view->nameWritten != 0)
            {
                area = room_area_name(save_area_entry(view->saveFile));
                view->nameReady = 1;
            }
            else if (!(view->slotFlags & SLOT_EMPTY))
            {
                area = room_area_name(view->slot.area);
            }

            if (area != NULL)
            {
                AREA_NAME_PRINT(view, area);
            }

            MEM_COPY(view->areaTiles, view->areaTiles - TEXT_VRAM_BASE(view), AREA_NAME_SIZE);
            view->redrawPart = REDRAW_BOX_AND_NAME;
        }
    }
    else if (mode == SAVE_MENU_FREE_TEXT)
    {
        MEM_FILL(0, view->boxTiles, TEXT_BOX_SIZE);
        tile_heap_free(view->tileHeap, (u32)(view->boxTiles - TEXT_VRAM_BASE(view)));

        MEM_FILL(0, view->areaTiles, AREA_NAME_SIZE);
        tile_heap_free(view->tileHeap, (u32)(view->areaTiles - TEXT_VRAM_BASE(view)));
        MEM_FILL(0, view->map, BG_MAP_SIZE);
    }
    else if (mode == SAVE_MENU_ALLOC_TEXT)
    {
        view->boxTiles = (u8 *)tile_heap_alloc(view->tileHeap, TEXT_BOX_SIZE) + TEXT_VRAM_BASE(view);
        MEM_FILL(0, view->boxTiles, TEXT_BOX_SIZE);
        fill_tile_rect(view->map, 32, 32, TEXT_BOX_WIDTH, TEXT_BOX_HEIGHT,
                       vram_tile_index((u32)(view->boxTiles - TEXT_VRAM_BASE(view))) | TILEMAP_PALETTE(14),
                       1);

        view->areaTiles = (u8 *)tile_heap_alloc(view->tileHeap, AREA_NAME_SIZE) + TEXT_VRAM_BASE(view);
        MEM_FILL(0, view->areaTiles, AREA_NAME_SIZE);
        fill_tile_rect(view->map, 32, 120, AREA_NAME_WIDTH, 3,
                       vram_tile_index((u32)(view->areaTiles - TEXT_VRAM_BASE(view))) | TILEMAP_PALETTE(14),
                       1);
    }

    if (view->textPos == 0)
    {
        if (view->redrawPart == 0)
            view->redraw = 0;
        else
            view->redrawPart = REDRAW_NAME;
    }

    MEM_COPY(view->map, BG_MAP(26), BG_MAP_SIZE);
}

/* Moves the pens, one frame: the eraser covers the old name as far as it differs (steps 5-7), the writer
 * uncovers the new one (steps 1-4). */
void save_menu_step_name(struct SaveMenu *view)
{
    s32 pos;

    switch (view->nameStep)
    {
    case NAME_WRITER_COMES:
        if (view->writer->y > PEN_Y)
        {
            view->writer->y -= 4;
            if (view->writer->y > PEN_Y)
                break;
        }

        if (view->slotFlags != 0)
        {
            view->nameStep = NAME_WRITE;
            view->writer->y = PEN_Y;
            view->writer->flags.hold = 0;
        }
        else
        {
            view->nameWritten = 1;
            view->nameStep = NAME_WRITER_RESTS;
            view->writer->y = PEN_Y_HIDDEN;
            view->writer->flags.hold = 1;

            view->writerDone->x = view->writer->x;
            view->writerDone->y = PEN_Y;
            view->writerDone->flags.hold = 0;
        }
        break;

    case NAME_WRITE:
        if (view->writer->x < view->newNameWidth + 40)
        {
            view->writer->x += 1;
            if (view->writer->x < view->newNameWidth + NAME_X)
                REG_BUF_WIN0H = WIN_RANGE(view->writer->x, view->newNameWidth + NAME_X);
            else
                REG_BUF_WIN0H = WIN_RANGE(view->newNameWidth + NAME_X, view->newNameWidth + NAME_X);
            break;
        }

        view->nameWritten = 1;
        view->writer->x = view->newNameWidth + 40;

        if (view->timer != 0)
        {
            view->nameStep = NAME_WRITER_RESTS;
            view->writer->y = PEN_Y_HIDDEN;
            view->writer->flags.hold = 1;
            view->writerDone->x = view->writer->x;
            view->writerDone->y = PEN_Y;
            view->writerDone->flags.hold = 0;
        }
        else
        {
            view->writer->y = PEN_Y_HIDDEN;
            view->writer->flags.hold = 1;
            view->writerDone->x = view->writer->x;
            view->writerDone->y = PEN_Y;
            view->writerDone->flags.hold = 1;
            view->nameStep = NAME_WRITER_LEAVES;
        }
        break;

    case NAME_WRITER_RESTS:
        if (view->timer == 0)
        {
            view->nameStep = NAME_WRITER_LEAVES;
            view->writerDone->flags.hold = 1;
        }
        break;

    case NAME_WRITER_LEAVES:
        if (view->writerDone->y < PEN_Y_HIDDEN)
        {
            view->writerDone->y += 4;
        }
        else
        {
            view->nameStep = NAME_WRITER_LEAVES;
            view->writerDone->y = PEN_Y_HIDDEN;
        }
        break;

    case NAME_ERASER_COMES:
        if (view->eraser->y > PEN_Y)
        {
            view->eraser->y -= 4;
            if (view->eraser->y > PEN_Y)
                break;
        }

        view->nameStep = NAME_ERASE;
        view->eraser->y = PEN_Y;
        view->eraser->flags.hold = 0;
        break;

    case NAME_ERASE:
        pos = view->eraser->animTime;
        if (pos < 0)
            pos = 0;

        if (view->slotFlags & SLOT_SAME_NAME)
        {
            if (view->newNameStart + NAME_X < view->eraser->x)
            {
                view->eraser->x--;
                REG_BUF_WIN0H = WIN_RANGE(view->eraser->x, view->oldNameWidth + NAME_X);
            }
            else if (view->eraser->x <= view->newNameStart + NAME_X)
            {
                view->nameStep = NAME_ERASER_LEAVES;
                view->eraser->x = view->newNameStart + NAME_X;
                view->eraser->flags.hold = 1;
            }
        }
        else if (view->slotFlags & SLOT_OTHER_NAME)
        {
            if (view->eraser->x > NAME_X)
            {
                view->eraser->x--;
                REG_BUF_WIN0H = WIN_RANGE(view->eraser->x, view->oldNameWidth + NAME_X);
            }
            else
            {
                view->nameStep = NAME_ERASER_LEAVES;
                view->eraser->x = NAME_X;
                view->eraser->flags.hold = 1;
            }
        }
        break;

    case NAME_ERASER_LEAVES:
        if (view->eraser->y < PEN_Y_HIDDEN)
        {
            view->eraser->y += 4;
            if (view->eraser->y < PEN_Y_HIDDEN)
                break;
        }

        view->writer->x = view->eraser->x;
        view->eraser->y = PEN_Y_HIDDEN;

        if (view->slotFlags & SLOT_SAME_NAME)
        {
            if (view->oldNameWidth < view->newNameWidth)
            {
                REG_WIN0H = WIN_RANGE(view->newNameStart + NAME_X, view->newNameWidth + NAME_X);
                REG_BUF_WIN0H = WIN_RANGE(view->newNameStart + NAME_X, view->newNameWidth + NAME_X);
            }
            else
            {
                REG_WIN0H = WIN_RANGE(view->newNameStart + NAME_X, view->oldNameWidth + NAME_X);
                REG_BUF_WIN0H = WIN_RANGE(view->newNameStart + NAME_X, view->oldNameWidth + NAME_X);
            }
        }
        else if (view->slotFlags & SLOT_OTHER_NAME)
        {
            if (view->oldNameWidth < view->newNameWidth)
            {
                REG_WIN0H = WIN_RANGE(NAME_X, view->newNameWidth + NAME_X);
                REG_BUF_WIN0H = WIN_RANGE(NAME_X, view->newNameWidth + NAME_X);
            }
            else
            {
                REG_WIN0H = WIN_RANGE(NAME_X, view->oldNameWidth + NAME_X);
                REG_BUF_WIN0H = WIN_RANGE(NAME_X, view->oldNameWidth + NAME_X);
            }
        }

    case NAME_ERASED:
        view->nameStep = NAME_WRITER_COMES;
        SAVE_MENU_REDRAW(view, REDRAW_BOX);
        break;
    }
}

/* The draw task of the menu: the texts if they changed, the levels, the sprites and the info. */
void save_menu_draw(struct Task *task)
{
    struct SaveMenu *view = (struct SaveMenu *)task->parent;
    u16 *oam = gSys.oamCur;

    if (view->task.state > SAVE_MENU_MAKE_SPRITES)
    {
        if (view->redraw != 0)
            save_menu_draw_text(view);

        if (!gSys.oamHold)
        {
            if (!(view->slotFlags & SLOT_EMPTY))
            {
                u8 first;
                u8 second;
                u16 *next;

                if (view->showNew != 0)
                {
                    first = gParty->bros[PARTY_MARIO].level;
                    second = gParty->bros[PARTY_LUIGI].level;
                    next = draw_file_levels(oam, first, second, NEW_SAVE_IN_113 & view->marioAlone);
                }
                else
                {
                    first = view->slot.level[0];
                    second = view->slot.level[1];
                    next = draw_file_levels(oam, first, second, OLD_SAVE_IN_113 & view->marioAlone);
                }

                oam = next;
            }

            sprites_step_anims();
            sprites_draw();
            WRITE_OAM_NODES(oam);
            oam = save_menu_draw_info(view, oam);
            gSys.oamCur = oam;
        }
    }
}

/* ==========================================================================
 * Fades, levels and the draw task
 * ========================================================================== */

/* Whether the menu still fades in or out. */
bool save_menu_fading(struct SaveMenu *obj)
{
    if (palette_fade_state(obj->fader) == PALETTE_FADE_NONE)
    {
        obj->fading = 0;
        return false;
    }

    return true;
}

/* Fades the menu to a colour. */
void save_menu_fade_out(struct SaveMenu *obj, u16 colour)
{
    palette_fade_start(obj->fader, PALETTE_FADE_OUT, colour, 8, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
    obj->fading = 1;
}

/* Shows the menu. */
void save_menu_fade_in(struct SaveMenu *obj)
{
    gSys.palMask = -1;
    palette_fade_start(obj->fader, PALETTE_FADE_IN, RGB_BLACK, 8, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
    REG_BUF_DISPCNT = obj->dispcnt;
    obj->fading = 1;
}

/* Draws the levels of the bros (not called; save_menu_draw has the same lines). */
u16 *save_menu_draw_levels(struct SaveMenu *view, u16 *oam)
{
    u8 first;
    u8 second;

    if (view->showNew != 0)
    {
        first = gParty->bros[PARTY_MARIO].level;
        second = gParty->bros[PARTY_LUIGI].level;
        oam = draw_file_levels(oam, first, second, NEW_SAVE_IN_113 & view->marioAlone);
    }
    else
    {
        first = view->slot.level[0];
        second = view->slot.level[1];
        oam = draw_file_levels(oam, first, second, OLD_SAVE_IN_113 & view->marioAlone);
    }

    return oam;
}

/* Makes the task that draws the menu (not called; save_menu_create does it itself). */
void *save_menu_draw_task_create(struct Task *obj, u8 prio, const u8 *tag)
{
    task_insert(obj, prio, tag);
    obj->vtable = gSaveMenuDrawTaskClass;
    return obj;
}
