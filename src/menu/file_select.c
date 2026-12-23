/* agbcc: -fno-builtin */
/* The screen with the three save slots at the start of the game: play, copy and erase; and the lines of text,
 * tiles and graphics it shares with the save menu. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/battle_draw.h"
#include "gfx/palette_fader.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "gfx/tile_heap.h"
#include "menu/file_select.h"
#include "menu/menu_draw.h"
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

/* FileSelect.task.state */
enum FileSelectState
{
    FILE_SELECT_INIT,
    FILE_SELECT_UNPACK_TILES,
    FILE_SELECT_LOAD_TILES,
    FILE_SELECT_INIT_SPRITES,
    FILE_SELECT_MAKE_SPRITES,
    FILE_SELECT_MAKE_TEXT, /* comes after FILE_SELECT_SET_DISPLAY */
    FILE_SELECT_LOAD_BG,
    FILE_SELECT_LOAD_MAPS = 8,
    FILE_SELECT_SET_DISPLAY,
    FILE_SELECT_WAIT_UNPACK,
    FILE_SELECT_FADE_IN,
    FILE_SELECT_WAIT_FADE_IN,
    FILE_SELECT_CHOOSE,
    FILE_SELECT_WRITE,
    FILE_SELECT_FAILED,
    FILE_SELECT_FADE_OUT = 19,
    FILE_SELECT_CLOSE
};

/* The slot chosen to copy to, and the sprite of a bro in it */
#define COPY_TARGET(obj) ((obj)->freeSlots[(obj)->choice - 1])
#define COPY_TARGET_HERO(obj, bro) ((obj)->heroSprites[COPY_TARGET(obj) * 2 + (bro)])

/* The cursor of the file select screen: on a slot, on a row of its menu, on an answer (1: yes, 0: no) */
#define CURSOR_TO_TAB(obj, n)             \
    {                                     \
        (obj)->cursor->x = (n) * 32 + 32; \
        (obj)->cursor->y = 22;            \
    }
#define CURSOR_TO_ROW(obj)                             \
    {                                                  \
        (obj)->cursor->x = 34;                         \
        (obj)->cursor->y = ((obj)->row - 1) * 12 + 40; \
    }
#define CURSOR_TO_ANSWER(obj, yes)          \
    {                                       \
        (obj)->cursor->x = 46;              \
        (obj)->cursor->y = 96 - (yes) * 13; \
    }

extern const u8 gFileSelectClass[];
extern const u8 gHeapTagFileSelectDraw[];
extern const u8 gHeapTagFileSelectFader[];

/* Opens the file select screen; it fades in from fadeColor. The keys repeat faster while it is open. */
struct FileSelect *file_select_create(struct FileSelect *obj, u8 kind, const u8 *tag, u16 flags)
{
    struct PaletteFader *fader;
    struct Task **drawTask;
    struct PaletteFader **faderSlot;

    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gFileSelectClass;
    obj->fadeColor = flags;
    obj->keys = &gSys.keys[1];
    obj->savedKeyDelay = gSys.keys[1].delay;
    obj->savedKeyInterval = obj->keys->interval;
    obj->keys->delay = 10;
    obj->keys->interval = 8;
    drawTask = &obj->drawTask;
    *drawTask = file_select_draw_task_create(heap_new(sizeof(struct Task), 0, gHeapTagFileSelectDraw, 0), 8,
                                             gHeapTagFileSelectDraw);
    faderSlot = &obj->fader;
    fader = palette_fader_init(heap_new(sizeof(struct PaletteFader), 0, gHeapTagFileSelectFader, 1), 8,
                               gHeapTagFileSelectFader, 8);
    *faderSlot = fader;
    (*drawTask)->parent = &obj->task;
    fader->task.parent = &obj->task;
    frame_update();
    gSys.oamSwap = 1;
    gSys.cpuCopy = 1;
    REG_BUF_DISPCNT = 0;
    return obj;
}

/* Closes the screen. */
void file_select_destroy(struct FileSelect *screen, u32 kind)
{
    screen->task.vtable = gFileSelectClass;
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
    if (screen->textMap != NULL)
        heap_delete_array(screen->textMap);
    if (screen->fader != NULL)
        palette_fader_destroy(screen->fader, 3);
    if (screen->drawTask != NULL)
        task_remove(screen->drawTask, 3);
    task_remove(&screen->task, kind);
}

extern const u8 gHeapTagFileSelectMap[];
extern const u8 gHeapTagFileSelectGfx[];
extern const u8 gHeapTagFileSelectScript[];
extern const u8 gHeapTagFileSelectTitle[];

/* The screen, one frame: loads its graphics step by step, takes the input, erases or copies a slot (one block
 * of the EEPROM per frame) and leaves to the title screen, to the saved game or to a new one. */
void file_select_update(struct FileSelect *obj)
{
    s32 i;
    u8 result;

    switch (obj->task.state)
    {
    case FILE_SELECT_INIT:
        obj->save = gSaveFile;
        obj->row = SAVE_ROW_SLOTS;
        obj->slot = 0;
        obj->choice = 0;
        obj->noFreeSlotTimer = 0;
        obj->action = SAVE_ACTION_NONE;
        obj->timer = 0;
        obj->redraw = 0;
        obj->step = 0;
        obj->slotsUsed = obj->save->slotsUsed;
        file_select_load_infos(obj);
        obj->textMap = heap_new_array(0x800, 1, gHeapTagFileSelectMap, 1);
        obj->task.state = FILE_SELECT_UNPACK_TILES;
        break;
    case FILE_SELECT_UNPACK_TILES:
    {
        gUnpackMode = NULL;
        gSys.palMask = 0;
        obj->packed = menu_gfx_get(MENU_GFX_SAVE_SPRITES, NULL);
        obj->objTilesSize = read_packed_length(obj->packed);
        obj->unpacked = heap_alloc_block(1, obj->objTilesSize, gHeapTagFileSelectGfx);
        gRamDecompressRoutine(obj->packed, obj->unpacked);
        obj->task.state = FILE_SELECT_LOAD_TILES;
        break;
    }
    case FILE_SELECT_LOAD_TILES:
        label_tiles_unpack(obj->unpacked);
        CpuCopy32(obj->unpacked, OBJ_TILES(0x20), obj->objTilesSize);
        heap_free(obj->unpacked);
        obj->task.state = FILE_SELECT_INIT_SPRITES;
        break;
    case FILE_SELECT_INIT_SPRITES:
        sprites_init(obj->objTilesSize + 0x400, 0, 0, 0);
        sprite_load_tiles(5, 0x6005, -1, 1);
        obj->task.state = FILE_SELECT_MAKE_SPRITES;
        break;
    case FILE_SELECT_MAKE_SPRITES:
        file_select_make_sprites(obj);
        if (obj->step == 0)
            obj->task.state = FILE_SELECT_LOAD_BG;
        break;
    case FILE_SELECT_LOAD_BG:
    {
        obj->vramEnd = 0;
        REG_BUF_BG0VOFS = 0;
        REG_BUF_BG0HOFS = 0;
        REG_BUF_BG1HOFS = 0;
        REG_BUF_BG1VOFS = 0;
        REG_BUF_BG2HOFS = REG_BUF_BG2VOFS = 0;
        REG_BUF_BG3VOFS = 0;
        REG_BUF_BG3HOFS = 0;
        obj->packed = menu_gfx_get(MENU_GFX_SAVE_BG, NULL);
        MEM_FILL(0, (void *)(obj->vramEnd + VRAM), 0x8000);
        obj->bgSize = unpack_to(obj->packed, (void *)(obj->vramEnd + VRAM), 0);
        obj->packed = menu_gfx_get(MENU_GFX_SAVE_BG_LANG + gSys.lang, NULL);
        unpack_to(obj->packed, (void *)(obj->vramEnd + VRAM + MENU_LANG_TILES), 0);
        obj->vramEnd += obj->bgSize;
        VRAM_END_ROUND_UP(obj);
        obj->task.state = FILE_SELECT_LOAD_MAPS;
        break;
    }
    case FILE_SELECT_LOAD_MAPS:
        LOAD_TILE_MAP(obj, obj->frameMap, MENU_GFX_SAVE_FRAME_MAP);
        LOAD_TILE_MAP(obj, obj->slotMap, MENU_GFX_SAVE_SLOT_MAP);
        LOAD_TILE_MAP(obj, obj->slotMapArea113, MENU_GFX_SAVE_SLOT_MAP);
        fill_tile_rect((u16 *)(obj->slotMapArea113 + VRAM), 0xA8, 0x40, 5, 7, 0, 0);
        obj->task.state = FILE_SELECT_SET_DISPLAY;
        break;
    case FILE_SELECT_SET_DISPLAY:
    {
        if (gSys.gbPlayer == 0)
            obj->packed = menu_gfx_get(MENU_GFX_SAVE_PALETTES, &obj->bgSize);
        else
            obj->packed = menu_gfx_get(MENU_GFX_SAVE_PALETTES_GBPLAYER, &obj->bgSize);
        CpuCopy32(obj->packed, BG_PALETTE(0), obj->bgSize);
        gSys.bgPalDirty = 0xFFFF;
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(26);
        REG_BUF_BG3CNT = SLOT_MAP_BGCNT(obj->frameMap);
        REG_BUF_BG2CNT = SLOT_MAP_BGCNT(obj->slotMap);
        if (!(obj->slotsUsed & 1))
            obj->dispcnt = DISPLAY_SLOT_MAP;
        else if (obj->area113Slots & 1)
        {
            REG_BUF_BG2CNT = SLOT_MAP_BGCNT(obj->slotMapArea113);
            obj->dispcnt = DISPLAY_SLOT_MAP;
        }
        else
            obj->dispcnt = DISPLAY_BROS;
        obj->task.state = FILE_SELECT_MAKE_TEXT;
        break;
    }
    case FILE_SELECT_MAKE_TEXT:
        if (obj->step == 0)
        {
            text_system_open();
            obj->step = 1;
            break;
        }
        STORE_NEW(obj->script,
                  menu_script_init(heap_new(sizeof(struct MenuScript), 0, gHeapTagFileSelectScript, 0), 7,
                                   gHeapTagFileSelectScript));
        obj->script->task.parent = &obj->task;
        MEM_FILL(0, BG_TILES(2, 0), 0x20);
        obj->tileHeap =
            menu_script_init_text(obj->script, 0, 0xF, 0x06008000, 0x4B00, obj->textMap, 0, 0x7000, 0xF, 1);
        obj->redraw = SAVE_ALLOC_TEXT;
        file_select_draw_text(obj);
        obj->step = 0;
        obj->task.state = FILE_SELECT_WAIT_UNPACK;
        break;
    case FILE_SELECT_WAIT_UNPACK:
        if (gUnpackQueueCount != 0)
            break;
        obj->task.state = FILE_SELECT_FADE_IN;
        obj->redraw = SAVE_REDRAW_TEXT;
        break;
    case FILE_SELECT_FADE_IN:
        if (obj->fading != 1)
            file_select_fade_in(obj);
        obj->task.state = FILE_SELECT_WAIT_FADE_IN;
        break;
    case FILE_SELECT_WAIT_FADE_IN:
        if (file_select_fading(obj))
            break;
        obj->task.state = FILE_SELECT_CHOOSE;
        break;
    case FILE_SELECT_CHOOSE:
        if (obj->action != SAVE_ACTION_NONE)
        {
            if (obj->timer == 0)
                gSys.soundOn = 1;
            if (++obj->timer > 0x14)
            {
                music_resume_players(obj->songMask, obj->songs, 0xFF);
                obj->action = SAVE_ACTION_NONE;
                obj->timer = 0;
            }
        }
        result = file_select_input(obj);
        if (result == 1)
            obj->task.state = FILE_SELECT_WRITE;
        else if (result == 2)
            obj->task.state = FILE_SELECT_FADE_OUT;
        break;
    case FILE_SELECT_WRITE:
        if (obj->timer == 0xFFFF)
        {
            obj->nextBlock = save_slot_write_blocks(obj->nextBlock, 8);
            if (obj->nextBlock == 0xFFFF)
            {
                if (obj->action == SAVE_ACTION_ERASE)
                {
                    for (i = 0; i < 2; i++)
                        sprite_delete(obj->heroSprites[obj->slot * 2 + i]);
                }
                if (obj->action == SAVE_ACTION_COPY)
                {
                    CUR_SAVE_SLOT = COPY_TARGET(obj);
                    obj->slot = COPY_TARGET(obj);
                    save_slot_update(1);
                }
                CUR_SAVE_SLOT = 0;
                obj->slotsUsed = obj->save->slotsUsed;
                obj->save->slots[obj->slot].index = 0xFF;
                obj->row = SAVE_ROW_SLOTS;
                obj->choice = 0;
                obj->redraw = SAVE_REDRAW_TEXT;
                file_select_load_infos(obj);
                obj->dispcnt = DISPLAY_SLOT_MAP;
                REG_BUF_DISPCNT = DISPLAY_SLOT_MAP;
                sound_driver_init();
                gSys.maySleep = 1;
                gSys.resetCombo = 1;
                obj->action = SAVE_ACTION_NONE;
                obj->timer = 0;
                obj->task.state = FILE_SELECT_FAILED;
                break;
            }
            if (obj->nextBlock != SAVE_SLOT_FIRST_BLOCK(CUR_SAVE_SLOT + 1))
                break;
            if (obj->action == SAVE_ACTION_ERASE)
            {
                for (i = 0; i < 2; i++)
                    sprite_delete(obj->heroSprites[obj->slot * 2 + i]);
                CUR_SAVE_SLOT = 0;
                obj->slotsUsed = obj->save->slotsUsed;
                obj->row = SAVE_ROW_SLOTS;
                obj->choice = 0;
                sprite_turn_on(obj->cursor);
                CURSOR_TO_TAB(obj, obj->slot);
                obj->redraw = SAVE_REDRAW_TEXT;
                file_select_load_infos(obj);
                REG_BUF_BG2CNT = SLOT_MAP_BGCNT(obj->slotMap);
                obj->dispcnt = DISPLAY_SLOT_MAP;
                REG_BUF_DISPCNT = DISPLAY_SLOT_MAP;
                sound_driver_init();
                gSys.maySleep = 1;
                gSys.resetCombo = 1;
                obj->action = SAVE_ACTION_LEAVE;
                obj->timer = 0;
            }
            else if (obj->action == SAVE_ACTION_COPY)
            {
                CpuCopy32(&obj->infos[obj->slot], &obj->infos[COPY_TARGET(obj)], 0x1C);
                for (i = 0; i < 2; i++)
                {
                    if (obj->infos[COPY_TARGET(obj)].sprites[i].spriteId != 0 &&
                        (obj->infos[COPY_TARGET(obj)].bros == 2 || obj->infos[COPY_TARGET(obj)].bros == i))
                    {
                        HERO_SPRITE_NEW(COPY_TARGET_HERO(obj, i), obj->infos[COPY_TARGET(obj)].sprites[i]);
                        sprite_turn_on(COPY_TARGET_HERO(obj, i));
                        COPY_TARGET_HERO(obj, i)->x = HERO_SPRITE_X(i);
                        COPY_TARGET_HERO(obj, i)->y = HERO_SPRITE_Y_HIDDEN;
                        SPRITE_HOLD_LAST(COPY_TARGET_HERO(obj, i));
                    }
                    else
                    {
                        MISSING_HERO_SPRITE_NEW(COPY_TARGET_HERO(obj, i), i, 1, &obj->palMask);
                        sprite_turn_on(COPY_TARGET_HERO(obj, i));
                        COPY_TARGET_HERO(obj, i)->x = HERO_SPRITE_X(i);
                        COPY_TARGET_HERO(obj, i)->y = HERO_SPRITE_Y_HIDDEN;
                    }
                    COPY_TARGET_HERO(obj, i)->depth = 0xEFFF;
                    SPRITE_SET_PRIORITIES(COPY_TARGET_HERO(obj, i), 3);
                    SPRITE_PLAIN(COPY_TARGET_HERO(obj, i));
                }
                CUR_SAVE_SLOT = 0;
                obj->slotsUsed = obj->save->slotsUsed;
                obj->row = SAVE_ROW_SLOTS;
                obj->choice = 0;
                sprite_turn_on(obj->cursor);
                CURSOR_TO_TAB(obj, obj->slot);
                obj->redraw = SAVE_REDRAW_TEXT;
                file_select_load_infos(obj);
                sound_driver_init();
                gSys.maySleep = 1;
                gSys.resetCombo = 1;
                obj->action = SAVE_ACTION_LEAVE;
                obj->timer = 0;
            }
            else
                break;
            obj->task.state = FILE_SELECT_CHOOSE;
            break;
        }
        if (++obj->timer > 0x2A)
        {
            if (obj->action == SAVE_ACTION_ERASE)
            {
                obj->timer |= 0xFFFF;
                CUR_SAVE_SLOT = obj->slot;
                save_slot_update(1);
                obj->nextBlock = 0;
                sound_dma_reset();
            }
            else if (obj->action == SAVE_ACTION_COPY)
            {
                obj->timer |= 0xFFFF;
                CUR_SAVE_SLOT = COPY_TARGET(obj);
                CpuCopy16(&obj->save->slots[obj->slot].data, &obj->save->slots[COPY_TARGET(obj)].data,
                          sizeof(struct SaveData));
                save_slot_update(2);
                obj->nextBlock = 0;
                sound_dma_reset();
            }
            gSys.soundOn = 0;
        }
        break;
    case FILE_SELECT_FAILED:
        if (obj->action == SAVE_ACTION_NONE)
        {
            obj->action = SAVE_ACTION_LEAVE;
            gSys.soundOn = 1;
        }
        else if (obj->timer == 0x14)
            music_resume_players(obj->songMask, obj->songs, 0xFF);
        if (++obj->timer <= 0xB4)
            break;
        if (!(obj->keys->pressed & (A_BUTTON | B_BUTTON)))
            break;
        obj->nextBlock = 0;
        obj->timer = 0;
        obj->action = SAVE_ACTION_NONE;
        obj->redraw = SAVE_REDRAW_TEXT;
        sprite_turn_on(obj->cursor);
        CURSOR_TO_TAB(obj, obj->slot);
        obj->task.state = FILE_SELECT_CHOOSE;
        break;
    case FILE_SELECT_FADE_OUT:
        if (obj->action != SAVE_ACTION_NONE)
            file_select_fade_out(obj, 0xFFFF);
        else
            file_select_fade_out(obj, 0);
        obj->task.state = FILE_SELECT_CLOSE;
        break;
    case FILE_SELECT_CLOSE:
    {
        if (file_select_fading(obj))
            break;
        MEM_FILL(0, obj->boxTiles, TEXT_BOX_SIZE);
        tile_heap_free(obj->tileHeap, (u32)(obj->boxTiles - TEXT_VRAM_BASE(obj)));
        MEM_FILL(0, obj->textMap, 0x800);
        BG_PALETTE(0)[0] = 0;
        gSys.bgPalDirty = 1;
        obj->keys->delay = obj->savedKeyDelay;
        obj->keys->interval = obj->savedKeyInterval;
        text_system_close();
        gUnpackMode = decompress_routine_tail;
        if (obj->action != SAVE_ACTION_NONE)
        {
            if (obj != NULL)
                file_select_destroy(obj, 3);
            session_free();
            title_init(heap_new(0xE4, 0, gHeapTagFileSelectTitle, 0), 8, gHeapTagFileSelectTitle, 1);
            break;
        }
        if ((obj->slotsUsed >> obj->slot) & 1)
        {
            CUR_SAVE_SLOT = obj->slot;
            gSaveSlotCtl.bits.fromSave = 1;
            if (obj != NULL)
                file_select_destroy(obj, 3);
            save_slot_load_vars();
            party_load();
            start_play_time(obj->save->slots[CUR_SAVE_SLOT].data.playTime);
            field_start(1);
            break;
        }
        CUR_SAVE_SLOT = obj->slot;
        gSaveSlotCtl.bits.fromSave = 0;
        DmaFill32(3, 0, &obj->save->slots[obj->slot].data, sizeof(struct SaveData));
        if (obj != NULL)
            file_select_destroy(obj, 3);
        party_load();
        party_init();
        field_start(0);
        break;
    }
    }
}

struct Quad
{
    u32 w[4];
};

extern const struct Quad gFileSelectCoverX;
extern const struct Quad gFileSelectCoverY;
extern const u8 gFileSelectDrawTaskClass[];

/* The keys, while the slots or the menu of a slot are shown. Returns 1 when a slot is to be erased or copied,
 * 2 when the screen is to be left (action says how). */
u8 file_select_input(struct FileSelect *obj)
{
    s8 *choice;
    s8 *choice2;
    u8 *sel;
    struct Sys *sys;
    s8 bit;
    s32 rowVal;
    s32 i;
    s32 selecting;

    if (obj->noFreeSlotTimer != 0)
    {
        if (++obj->noFreeSlotTimer > 0xB4)
        {
            if ((obj->keys->pressed & (A_BUTTON | B_BUTTON)) != 0)
            {
                obj->noFreeSlotTimer = 0;
                obj->redraw = SAVE_REDRAW_TEXT;
                sprite_turn_on(obj->cursor);
            }
            else if (obj->noFreeSlotTimer > 300)
            {
                obj->noFreeSlotTimer = 0;
                obj->redraw = SAVE_REDRAW_TEXT;
                sprite_turn_on(obj->cursor);
            }
        }
        return 0;
    }
    if (obj->step != 0)
    {
        if (((obj->slotsUsed >> obj->slot) & 1) == 0)
        {
            REG_BUF_BG2CNT = SLOT_MAP_BGCNT_AT(obj->slotMap);
            obj->dispcnt = DISPLAY_SLOT_MAP;
        }
        else if (((obj->area113Slots >> obj->slot) & 1) != 0)
        {
            REG_BUF_BG2CNT = SLOT_MAP_BGCNT_AT(obj->slotMapArea113);
            obj->dispcnt = DISPLAY_SLOT_MAP;
        }
        else
            obj->dispcnt = DISPLAY_BROS;
        REG_BUF_DISPCNT = obj->dispcnt;
        obj->redraw = SAVE_REDRAW_TEXT;
        obj->step = 0;
        return 0;
    }

    if ((obj->keys->pressed & A_BUTTON) != 0)
    {
        if (obj->row != SAVE_ROW_SLOTS)
        {
            choice = &obj->choice;
            if (*choice != 0)
            {
                if ((bit = *choice & SAVE_ASK_ERASE) != 0)
                {
                    if ((*choice & SAVE_ANSWER) != 0)
                    {
                        play_sound(SE_MENU_CONFIRM, -1);
                        obj->redraw = SAVE_REDRAW_TEXT;
                        *choice = SAVE_ASK_ERASE_AGAIN;
                        CURSOR_TO_ANSWER(obj, 0);
                    }
                    else
                    {
                        play_sound(SE_MENU_BACK, -1);
                        *choice = 0;
                        CURSOR_TO_ROW(obj);
                        obj->redraw = SAVE_REDRAW_TEXT;
                    }
                }
                else if ((bit = *choice & SAVE_ASK_ERASE_AGAIN) != 0)
                {
                    if (*choice == (SAVE_ASK_ERASE_AGAIN | 1))
                    {
                        obj->songMask = music_fade_out_players(obj->songs, 0x1E);
                        obj->action = SAVE_ACTION_ERASE;
                        obj->redraw = SAVE_REDRAW_TEXT;
                        obj->timer = 0;
                        play_sound(SE_MENU_CONFIRM, -1);
                        sprite_turn_off(obj->cursor);
                        sys = &gSys;
                        sys->maySleep = 0;
                        sys->resetCombo = 0;
                        return 1;
                    }
                    else
                    {
                        play_sound(SE_MENU_BACK, -1);
                        *choice = 0;
                        CURSOR_TO_ROW(obj);
                        obj->redraw = SAVE_REDRAW_TEXT;
                    }
                }
                else
                {
                    obj->songMask = music_fade_out_players(obj->songs, 0x1E);
                    obj->action = SAVE_ACTION_COPY;
                    obj->redraw = SAVE_REDRAW_TEXT;
                    obj->timer = 0;
                    play_sound(SE_MENU_CONFIRM, -1);
                    sprite_turn_off(obj->cursor);
                    sys = &gSys;
                    sys->maySleep = 0;
                    sys->resetCombo = 0;
                    return 1;
                }
            }
            else
            {
                rowVal = obj->row;
                switch (rowVal - 1)
                {
                case SAVE_ROW_PLAY - 1:
                    play_sound(SE_MENU_CONFIRM, -1);
                    return 2;
                case SAVE_ROW_COPY - 1:
                    if (obj->freeCount == 0)
                    {
                        obj->noFreeSlotTimer = 1;
                        sprite_turn_off(obj->cursor);
                    }
                    else
                    {
                        play_sound(SE_MENU_CONFIRM, -1);
                        *choice = 1;
                        CURSOR_TO_TAB(obj, obj->freeSlots[rowVal - 2]);
                    }
                    obj->redraw = SAVE_REDRAW_TEXT;
                    break;
                case SAVE_ROW_ERASE - 1:
                    play_sound(SE_MENU_CONFIRM, -1);
                    obj->redraw = SAVE_REDRAW_TEXT;
                    *choice = SAVE_ASK_ERASE;
                    CURSOR_TO_ANSWER(obj, 0);
                    break;
                case SAVE_ROW_BACK - 1:
                    play_sound(SE_MENU_BACK, -1);
                    CURSOR_TO_TAB(obj, obj->slot);
                    obj->row = SAVE_ROW_SLOTS;
                    obj->redraw = SAVE_REDRAW_TEXT;
                    break;
                }
            }
        }
        else
        {
            play_sound(SE_MENU_CONFIRM, -1);
            obj->redraw = SAVE_REDRAW_TEXT;
            obj->row = SAVE_ROW_PLAY;
            CURSOR_TO_ROW(obj);
        }
    }
    else if ((obj->keys->pressed & B_BUTTON) != 0)
    {
        if (obj->row != SAVE_ROW_SLOTS)
        {
            play_sound(SE_MENU_BACK, -1);
            if (obj->choice != 0)
            {
                obj->choice = 0;
                CURSOR_TO_ROW(obj);
            }
            else
            {
                obj->row = SAVE_ROW_SLOTS;
                CURSOR_TO_TAB(obj, obj->slot);
            }
            obj->redraw = SAVE_REDRAW_TEXT;
        }
        else
        {
            play_sound(SE_MENU_BACK, -1);
            obj->action = SAVE_ACTION_LEAVE;
            return 2;
        }
    }
    else
    {
        choice2 = &obj->choice;
        selecting = *choice2 & (SAVE_ASK_ERASE | SAVE_ASK_ERASE_AGAIN);
        sel = choice2;
        if (selecting != 0)
        {
            if ((obj->keys->pressed & DPAD_DOWN) != 0)
            {
                if ((*choice2 & SAVE_ANSWER) != 0)
                    *choice2 &= ~SAVE_ANSWER;
                else
                    *choice2 = (*choice2 & ~SAVE_ANSWER) + 1;
                play_sound(SE_MENU_MOVE, -1);
                CURSOR_TO_ANSWER(obj, *sel & SAVE_ANSWER);
            }
            else if ((obj->keys->pressed & DPAD_UP) != 0)
            {
                if ((*choice2 & SAVE_ANSWER) != 0)
                    *choice2 &= ~SAVE_ANSWER;
                else
                    *choice2 = (*choice2 & ~SAVE_ANSWER) + 1;
                play_sound(SE_MENU_MOVE, -1);
                CURSOR_TO_ANSWER(obj, *sel & SAVE_ANSWER);
            }
        }
        else if ((obj->keys->fired & DPAD_LEFT) != 0)
        {
            if (obj->row == SAVE_ROW_SLOTS)
            {
                play_sound(SE_MENU_MOVE, -1);
                if (((obj->slotsUsed >> obj->slot) & 1) != 0)
                {
                    obj->heroSprites[obj->slot * 2]->y = HERO_SPRITE_Y_HIDDEN;
                    obj->heroSprites[obj->slot * 2 + 1]->y = HERO_SPRITE_Y_HIDDEN;
                }
                if (--obj->slot < 0)
                    obj->slot = 2;
                if (((obj->slotsUsed >> obj->slot) & 1) != 0)
                {
                    obj->heroSprites[obj->slot * 2]->y = HERO_SPRITE_Y;
                    obj->heroSprites[obj->slot * 2 + 1]->y = HERO_SPRITE_Y;
                }
                CURSOR_TO_TAB(obj, obj->slot);
                obj->step = 1;
            }
            else if (*choice2 != 0)
            {
                if (obj->freeCount == 2)
                    play_sound(SE_MENU_MOVE, -1);
                if (--*choice2 <= 0)
                    *choice2 = obj->freeCount;
                CURSOR_TO_TAB(obj, obj->freeSlots[*choice2 - 1]);
            }
        }
        else if ((obj->keys->fired & DPAD_RIGHT) != 0)
        {
            if (obj->row == SAVE_ROW_SLOTS)
            {
                play_sound(SE_MENU_MOVE, -1);
                if (((obj->slotsUsed >> obj->slot) & 1) != 0)
                {
                    obj->heroSprites[obj->slot * 2]->y = HERO_SPRITE_Y_HIDDEN;
                    obj->heroSprites[obj->slot * 2 + 1]->y = HERO_SPRITE_Y_HIDDEN;
                }
                if (++obj->slot > 2)
                    obj->slot = 0;
                if (((obj->slotsUsed >> obj->slot) & 1) != 0)
                {
                    for (i = 0; i < 2; i++)
                    {
                        obj->heroSprites[obj->slot * 2]->y = HERO_SPRITE_Y;
                        obj->heroSprites[obj->slot * 2 + 1]->y = HERO_SPRITE_Y;
                    }
                }
                CURSOR_TO_TAB(obj, obj->slot);
                obj->step = 1;
            }
            else if (*choice2 != 0)
            {
                if (obj->freeCount == 2)
                    play_sound(SE_MENU_MOVE, -1);
                if (++*choice2 >= obj->freeCount + 1)
                    *choice2 = 1;
                CURSOR_TO_TAB(obj, obj->freeSlots[*choice2 - 1]);
            }
        }
        else if ((obj->keys->fired & DPAD_UP) != 0)
        {
            if (obj->row != SAVE_ROW_SLOTS && *choice2 == 0)
            {
                play_sound(SE_MENU_MOVE, -1);
                if (((obj->slotsUsed >> obj->slot) & 1) != 0)
                {
                    if (--obj->row <= SAVE_ROW_SLOTS)
                        obj->row = SAVE_ROW_BACK;
                }
                else if (obj->row == SAVE_ROW_PLAY)
                    obj->row = SAVE_ROW_BACK;
                else
                    obj->row = SAVE_ROW_PLAY;
                CURSOR_TO_ROW(obj);
            }
        }
        else if ((obj->keys->fired & DPAD_DOWN) != 0)
        {
            if (obj->row != SAVE_ROW_SLOTS && *choice2 == 0)
            {
                play_sound(SE_MENU_MOVE, -1);
                if (((obj->slotsUsed >> obj->slot) & 1) != 0)
                {
                    if (++obj->row > SAVE_ROW_BACK)
                        obj->row = SAVE_ROW_PLAY;
                }
                else if (obj->row == SAVE_ROW_BACK)
                    obj->row = SAVE_ROW_PLAY;
                else
                    obj->row = SAVE_ROW_BACK;
                CURSOR_TO_ROW(obj);
            }
        }
    }
    return 0;
}

/* Makes the sprites in three steps: the cursor, the cover (one part per frame), the bros of the slots. */
void file_select_make_sprites(struct FileSelect *obj)
{
    struct Quad coverX;
    struct Quad coverY;
    s32 k;

    coverX = gFileSelectCoverX;
    coverY = gFileSelectCoverY;
    if (obj->step == 0)
    {
        obj_palettes_load(5, 0x6003, 0, 0, 0, &obj->palMask, -1);
        obj->cursor = sprite_new(5, 0x6005, 0, -1, -1, -1, -1);
        sprite_set_anim(obj->cursor, 0, -1, NULL, 0);
        sprite_turn_on(obj->cursor);
        CURSOR_TO_TAB(obj, obj->slot);
        obj->cursor->depth = 0xEFFF;
        SPRITE_SET_PRIORITIES(obj->cursor, 0);
        SPRITE_PLAIN(obj->cursor);
        obj->step = 1;
    }
    else if (obj->step == 1)
    {
        obj->cover[obj->timer] = sprite_new(5, 0x6005, 0, -1, -1, -1, -1);
        sprite_set_anim(obj->cover[obj->timer], obj->timer + 3, -1, NULL, 0);
        MENU_SPRITE_SHOW(obj->cover[obj->timer], coverX.w[obj->timer], coverY.w[obj->timer], 1);
        SPRITE_HOLD_LAST(obj->cover[obj->timer]);
        if (++obj->timer == 4)
            obj->step = 2;
    }
    else
    {
        s32 i;

        for (i = 0; i < 3; i++)
        {
            for (k = 0; k < 2; k++)
            {
                if (obj->infos[i].sprites[k].spriteId != 0 &&
                    (obj->infos[i].bros == 2 || obj->infos[i].bros == k))
                {
                    HERO_SPRITE_NEW(obj->heroSprites[i * 2 + k], obj->infos[i].sprites[k]);
                    MENU_SPRITE_SHOW(obj->heroSprites[i * 2 + k], HERO_SPRITE_X(k),
                                     (i != 0) ? HERO_SPRITE_Y_HIDDEN : HERO_SPRITE_Y, 3);
                    SPRITE_HOLD_LAST(obj->heroSprites[i * 2 + k]);
                }
                else
                {
                    s32 bit = (obj->slotsUsed >> i) & 1;

                    if (bit != 0)
                    {
                        MISSING_HERO_SPRITE_NEW(obj->heroSprites[i * 2 + k], k, 1, &obj->palMask);
                        MENU_SPRITE_SHOW(obj->heroSprites[i * 2 + k], HERO_SPRITE_X(k),
                                         (i != 0) ? HERO_SPRITE_Y_HIDDEN : HERO_SPRITE_Y, 3);
                    }
                    else
                        obj->heroSprites[i * 2 + k] = NULL;
                }
            }
        }
        sprites_step_anims();
        sprites_draw();
        SORT_OAM_NODES();
        obj->step = 0;
        obj->timer = 0;
    }
}

/* Draws the selected slot's play time, coins and HP, and the tabs of the three slots; the selected one is
 * higher. */
u16 *file_select_draw_tabs(struct FileSelect *obj, u16 *oam)
{
    u32 rowY;
    unsigned tile;
    s32 i;
    s32 shape;
    s32 y;

    oam = draw_coins_and_time(oam, obj->infos[obj->slot].hours, obj->infos[obj->slot].minutes,
                              obj->infos[obj->slot].coins);
    oam =
        draw_file_portraits(oam, obj->infos[obj->slot].sprites[0].hud, obj->infos[obj->slot].sprites[1].hud);
    for (i = 0; i < 3; i++)
    {
        y = 8;
        rowY = 0xD;
        tile = 0x52;
        shape = 1;
        if (obj->slot == i)
        {
            y = 0;
            rowY = 6;
            tile = 0x42;
            shape = 0;
        }
        if (((obj->slotsUsed >> i) & 1) == 0)
        {
            oam = draw_sprite(oam, i * 0x20 + 0x18, y, 0, shape, 2, tile + 0x20, 2, 3, 0, 0);
        }
        else
        {
            oam = draw_sprite(oam, i * 0x20 + 0x20, rowY, 0, 1, 0, (u16)(0x92 + i * 2), 2, 3, 0, 0);
            oam = draw_sprite(oam, i * 0x20 + 0x18, y, 0, shape, 2, (u16)(tile + 0x38), 2, 3, 0, 0);
        }
    }
    return oam;
}

/* The file select screen's texts, per language */
enum FileSelectText
{
    SAVE_TEXT_ROWS, /* the slot's menu, a text for each FileSelectRow */
    SAVE_TEXT_COPY_TO = 6,
    SAVE_TEXT_COPYING,
    SAVE_TEXT_NO_FREE_SLOT,
    SAVE_TEXT_ERASE,
    SAVE_TEXT_ERASE_AGAIN,
    SAVE_TEXT_ERASING,
    SAVE_TEXT_YES,
    SAVE_TEXT_NO
};

extern u8 **gFileSelectTexts[];

/* Redraws, frees or allocates the two texts, as redraw says. */
void file_select_draw_text(struct FileSelect *obj)
{
    u32 mode = obj->redraw;
    u8 **tbl;
    u8 idx;

    if (mode == SAVE_REDRAW_TEXT)
    {
        tbl = gFileSelectTexts[gSys.lang];
        MEM_FILL(0, obj->boxTiles, TEXT_BOX_SIZE);
        if (obj->action >= SAVE_ACTION_COPY)
        {
            idx = ((obj->action & mode) << 2) + SAVE_TEXT_COPYING; /* or SAVE_TEXT_ERASING */
            BOX_PRINT(&obj->boxPrinter, obj->boxTiles, 5, 4, tbl[idx])
        }
        else if (obj->noFreeSlotTimer != 0)
        {
            BOX_PRINT(&obj->boxPrinter, obj->boxTiles, 9, 4, tbl[SAVE_TEXT_NO_FREE_SLOT])
        }
        else if (obj->nextBlock == 0xFFFF)
        {
            u8 **tblB = gSaveMenuTexts[gSys.lang];
            u32 i;

            text_printer_setup(&obj->boxPrinter, obj->boxTiles, TEXT_BOX_WIDTH, 0, 0, 0, 0, 2, 9, 4);
            text_set_string(&obj->boxPrinter, 0, 0xB, tblB[SAVE_MENU_TEXT_FAILED]);
            for (i = 0; tbl[SAVE_TEXT_COPYING][i] != 0 || tblB[SAVE_MENU_TEXT_FAILED][i - 1] == 0xFF; i++)
                text_print_char(&obj->boxPrinter);
        }
        else
        {
            s8 bit;

            if ((bit = obj->choice & SAVE_ASK_ERASE_AGAIN) != 0)
            {
                BOX_PRINT(&obj->boxPrinter, obj->boxTiles, 9, 4, tbl[SAVE_TEXT_ERASE_AGAIN])
                draw_text(obj->boxTiles, TEXT_BOX_WIDTH, 0xC, 0x30, tbl[SAVE_TEXT_YES], 5);
                draw_text(obj->boxTiles, TEXT_BOX_WIDTH, 0xC, 0x3C, tbl[SAVE_TEXT_NO], 5);
            }
            else if ((bit = obj->choice & SAVE_ASK_ERASE) != 0)
            {
                BOX_PRINT(&obj->boxPrinter, obj->boxTiles, 5, 4, tbl[SAVE_TEXT_ERASE])
                draw_text(obj->boxTiles, TEXT_BOX_WIDTH, 0xC, 0x30, tbl[SAVE_TEXT_YES], 5);
                draw_text(obj->boxTiles, TEXT_BOX_WIDTH, 0xC, 0x3C, tbl[SAVE_TEXT_NO], 5);
            }
            else if (obj->choice != 0)
            {
                BOX_PRINT(&obj->boxPrinter, obj->boxTiles, 5, 4, tbl[SAVE_TEXT_COPY_TO])
            }
            else
            {
                s32 row;

                for (row = 0; row <= 3; row++)
                {
                    if (((obj->slotsUsed >> obj->slot) & 1) != 0 || row == 0 || row == 3)
                        draw_text(obj->boxTiles, TEXT_BOX_WIDTH, 0, row * 12 + 4, tbl[SAVE_TEXT_ROWS + row],
                                  5);
                }
            }
        }

        /* common tail of the mode 1 path */
        dma_copy_or_queue(obj->boxTiles, obj->boxTiles - TEXT_VRAM_BASE(obj), TEXT_BOX_SIZE, 0x20, 0);
        MEM_FILL(0, obj->areaTiles, AREA_NAME_SIZE);
        if (obj->infos[obj->slot].area == 0xFFFF)
        {
            u8 **tblB = gSaveMenuTexts[gSys.lang];

            AREA_NAME_PRINT(obj, tblB[SAVE_MENU_TEXT_NO_SAVE]);
        }
        else if ((obj->slotsUsed >> obj->slot) & 1)
        {
            AREA_NAME_PRINT(obj, room_area_name(obj->infos[obj->slot].area));
        }
        dma_copy_or_queue(obj->areaTiles, obj->areaTiles - TEXT_VRAM_BASE(obj), AREA_NAME_SIZE, 0x20, 0);
    }
    else if (mode == SAVE_FREE_TEXT)
    {
        MEM_FILL(0, obj->boxTiles, TEXT_BOX_SIZE);
        tile_heap_free(obj->tileHeap, (u32)(obj->boxTiles - TEXT_VRAM_BASE(obj)));
        MEM_FILL(0, obj->areaTiles, AREA_NAME_SIZE);
        tile_heap_free(obj->tileHeap, (u32)(obj->areaTiles - TEXT_VRAM_BASE(obj)));
        MEM_FILL(0, obj->textMap, 0x800);
    }
    else if (mode == SAVE_ALLOC_TEXT)
    {
        obj->boxTiles = (u8 *)tile_heap_alloc(obj->tileHeap, TEXT_BOX_SIZE) + TEXT_VRAM_BASE(obj);
        MEM_FILL(0, obj->boxTiles, TEXT_BOX_SIZE);
        fill_tile_rect(obj->textMap, 0x20, 0x20, TEXT_BOX_WIDTH, TEXT_BOX_HEIGHT,
                       vram_tile_index((u32)(obj->boxTiles - TEXT_VRAM_BASE(obj))) | 0xE000, 1);
        obj->areaTiles = (u8 *)tile_heap_alloc(obj->tileHeap, AREA_NAME_SIZE) + TEXT_VRAM_BASE(obj);
        MEM_FILL(0, obj->areaTiles, AREA_NAME_SIZE);
        fill_tile_rect(obj->textMap, 0x20, 0x78, AREA_NAME_WIDTH, mode,
                       vram_tile_index((u32)(obj->areaTiles - TEXT_VRAM_BASE(obj))) | 0xE000, 1);
    }

    obj->redraw = 0;
    MEM_COPY(obj->textMap, BG_MAP(26), 0x800);
}

/* Collects what the slots show and which of them are free. */
void file_select_load_infos(struct FileSelect *obj)
{
    s32 k;

    obj->freeCount = 0;
    obj->area113Slots = 0;
    for (k = 0; k <= 2; k++)
    {
        s32 visible = (obj->slotsUsed >> k) & 1;
        u8 *count = &obj->freeCount;

        if (visible == 0)
        {
            obj->freeSlots[*count] = k;
            (*count)++;
            CpuFill16(0, &obj->infos[k], 0x1C);
            obj->infos[k].minutes = 0;
            if (obj->save->slots[k].index == 0xFF)
                obj->infos[k].area = 0xFFFF;
        }
        else
        {
            save_slot_get_info(&obj->infos[k], k);
            if (obj->infos[k].area == ROOM_MARIO_ALONE)
                obj->area113Slots |= 1 << k;
        }
    }
}

/* The draw task of the screen: the texts if they changed, the levels of the selected slot, the sprites and
 * the tabs. */
void file_select_draw(struct FileSelect *obj)
{
    u16 *oam = gSys.oamCur;
    struct FileSelect *menu = (struct FileSelect *)obj->task.parent;

    if (menu->task.state > FILE_SELECT_INIT_SPRITES)
    {
        u8 usedSlots;
        s8 slot;

        if (menu->redraw != 0)
            file_select_draw_text(menu);
        usedSlots = menu->slotsUsed;
        slot = menu->slot;
        if ((usedSlots >> slot) & 1)
        {
            u8 level0 = menu->infos[slot].level[0];
            u8 level1 = menu->infos[slot].level[1];
            u8 *secondShown = &menu->area113Slots;

            oam = draw_file_levels(oam, level0, level1, (1 << slot) & *secondShown);
        }
        sprites_step_anims();
        sprites_draw();
        WRITE_OAM_NODES(oam);
        oam = file_select_draw_tabs(menu, oam);
        gSys.oamCur = oam;
    }
}

/* Makes the task that draws the screen. */
struct Task *file_select_draw_task_create(struct Task *task, u8 kind, const u8 *tag)
{
    task_insert(task, kind, tag);
    task->vtable = gFileSelectDrawTaskClass;
    return task;
}

/* Whether the screen still fades in or out. */
u8 file_select_fading(struct FileSelect *screen)
{
    u32 result;
    u8 running = palette_fade_state(screen->fader);

    if (running != 0)
        result = 1;
    else
    {
        screen->fading = running;
        result = 0;
    }
    return result;
}

/* Fades the screen to a colour and the music to silence. */
void file_select_fade_out(struct FileSelect *obj, u16 colour)
{
    palette_fade_start(obj->fader, PALETTE_FADE_OUT, colour, 0x10, 0xFFFF, 0xFFFF, NULL, NULL);
    music_set_volume(0, 0, 0x10);
    obj->fading = 1;
}

/* Shows the screen and starts its music. */
void file_select_fade_in(struct FileSelect *obj)
{
    gSys.palMask = -1;
    palette_fade_start(obj->fader, 0, obj->fadeColor, 0x10, 0xFFFF, 0xFFFF, NULL, NULL);
    music_play(0, SONG_FILE_SELECT, 0);
    music_set_volume(0, 0xFF, 0x10);
    REG_BUF_DISPCNT = obj->dispcnt;
    obj->fading = 1;
}

/* Draws the levels of the bros in the selected slot (not called; file_select_draw has the same lines). */
u16 *file_select_draw_levels(struct FileSelect *obj, u16 *oam)
{
    s8 idx = obj->slot;
    u8 a1 = obj->infos[idx].level[0];
    u8 a2 = obj->infos[idx].level[1];
    u8 *flags = &obj->area113Slots;
    return draw_file_levels(oam, a1, a2, (1 << idx) & *flags);
}

/* Fills info with what the menus show of a save slot. */
void save_slot_get_info(struct SaveSlotInfo *info, u8 slotIndex)
{
    struct SaveFile *save = gSaveFile;
    u32 t;

    info->level[0] = save->slots[slotIndex].data.party.bros[0].level;
    info->level[1] = save->slots[slotIndex].data.party.bros[1].level;
    info->sprites[0] = *save->slots[slotIndex].data.party.sprites;
    info->sprites[1] = *(save->slots[slotIndex].data.party.sprites + 1);
    info->coins = save->slots[slotIndex].data.party.coins;
    t = UDIV(save->slots[slotIndex].data.playTime, 60 * 60 * 60);
    if (t > 99)
    {
        info->minutes = 59;
        info->hours = 99;
    }
    else
    {
        info->hours = t;
        t = UDIV(save->slots[slotIndex].data.playTime, 60 * 60);
        info->minutes = UMOD(t, 60);
    }
    t = save->slots[slotIndex].data.room.leader;
    info->area = save->slots[slotIndex].data.room.bros[t].room;
    info->bros = (save->slots[slotIndex].data.room.together || save->slots[slotIndex].data.room.switching)
                     ? 2
                     : save->slots[slotIndex].data.room.leader;
}

/* Draws a text in one line at (x, y) of the tiles at base, as far as it fits into maxTiles tiles. 0xFF is
 * skipped, 0xFE takes the next character from font 1, if there is one. */
void draw_text_line(u8 *base, u8 maxTiles, u16 x, u16 y, u8 *text, u8 palette)
{
    u32 **fonts;
    s32 ch;
    s32 fontIdx;
    s32 nextX;

    fonts = get_font(1);
    y = ((fonts[0][0] & 0xF) << 2) + y;
    y++;
    palette &= 0xF;
    while (*text != 0)
    {
        if (x + 8 > maxTiles * 8)
            break;
        do
        {
            ch = *text++;
        } while (ch == 0xFF);
        fontIdx = 0xFF - ch;
        if (fontIdx == 0xFF)
            break;
        if (fontIdx > 1)
            fontIdx = 0;
        else
        {
            if (fonts[fontIdx] == NULL)
                continue;
            ch = *text++;
        }
        text_draw_glyph((u32 *)base, maxTiles, x, y, fonts[fontIdx], ch, palette, 0);
        nextX = x + 1;
        x = nextX + glyph_width(fonts, fontIdx, ch);
    }
}

extern const u8 gMenuGfx[];
extern const u8 gHeapTagUnpack[];

/* Fills a rectangle of a tile map with numbers counted up from firstTile, or with 0 without flag. The
 * position is in pixels, the size in tiles. */
void fill_tile_rect(u16 *map, s32 x, s32 y, s32 width, s32 height, u16 firstTile, u8 flag)
{
    u16 tileY;
    u16 tileX;

    x >>= 3;
    y >>= 3;
    width += x;
    height += y;
    tileY = y;
    while (tileY < height)
    {
        s32 nextTileY;

        tileX = x;
        nextTileY = tileY + 1;
        if (tileX < width)
        {
            u16 *rowStart = (u16 *)((tileY << 6) + (u32)map);

            do
            {
                if (flag == 0)
                    rowStart[tileX] = flag;
                else
                    rowStart[tileX] = firstTile++;
                tileX++;
            } while (tileX < width);
        }
        tileY = nextTileY;
    }
}

/* The number of the tile at a VRAM offset within the tile block of BG0. */
u32 vram_tile_index(u32 addr)
{
    u32 charBase = (REG_BUF_BG0CNT & 0xC) << 12;
    return ((addr - charBase) << 17) >> 22;
}

/* Unpacks src to dst over a block of the heap and returns the unpacked size. With direct the data stays in
 * the new block, which the caller doesn't get (not used). */
s32 unpack_to(const u8 *src, void *dst, u32 direct)
{
    s32 size = read_packed_length(src);
    u32 copyBytes;

    if (direct != 0)
    {
        dst = heap_alloc_block(1, size, gHeapTagUnpack);
        gRamDecompressRoutine(src, dst);
        return size;
    }
    else
    {
        void *unpacked = heap_alloc_block(1, size, gHeapTagUnpack);

        gRamDecompressRoutine(src, unpacked);
        copyBytes = size;
        if (size < 0)
            copyBytes = size + 3;
        CpuCopy32(unpacked, dst, copyBytes);
        heap_free(unpacked);
    }
    return size;
}

/* Entry idx of the menu graphics, a table of offsets with the data behind it, and its length, if len_out is
 * given. */
const u8 *menu_gfx_get(u32 idx, u32 *len_out)
{
    u32 off = idx << 2;
    u32 base = (u32)gMenuGfx;
    u32 entry = *(u32 *)(base + off) + base;

    if (len_out != NULL)
    {
        u32 base4 = base + 4;

        *len_out = *(u32 *)(base4 + off) + base - entry;
    }
    return (const u8 *)entry;
}
