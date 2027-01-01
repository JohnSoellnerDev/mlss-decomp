/* The save menu in the game: choosing a slot, writing it block by block, and the copy to it. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/battle_draw.h"
#include "field/room_build.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "menu/file_select.h"
#include "menu/menu_draw.h"
#include "menu/menu_sprites.h"
#include "menu/save_menu.h"
#include "minigame/tile_ring.h"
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
#define SLOT_EMPTY 1

#define SLOT_SAME_NAME  2 /* the old and the new save's areas have names with the same first part, */
#define SLOT_OTHER_NAME 4 /* or names that begin differently */

/* SaveMenu.marioAlone: saves in area 0x113 are shown on a tilemap of their own */
#define OLD_SAVE_IN_113 1

#define NEW_SAVE_IN_113   2
#define SE_NEW_SAVE_SHOWN 0xA2 /* the picture of the old one is covered, then the new one is there */

/* SaveMenu.redraw */
#define SAVE_MENU_REDRAW_TEXT 1

#define SAVE_MENU_FREE_TEXT  2
#define SAVE_MENU_ALLOC_TEXT 3

/* SaveMenu.redrawPart */
#define REDRAW_BOX_AND_NAME 0

#define REDRAW_BOX  1
#define REDRAW_NAME 2

/* The name of the area, uncovered and covered by two pens */
#define NAME_X 32 /* where the names of the area begin */

#define PEN_Y              136
#define PEN_Y_HIDDEN       192
#define SAVE_TIMER_WRITING 0xFF /* SaveMenu.timer: the blocks are being written */

/* Makes the task that draws the menu (not called; SaveMenu() does it itself). */
SaveMenuDrawTask::SaveMenuDrawTask(u8 prio, const char *tag) : Task(prio, tag) {}

/* Opens the save menu. All keys work while it is open and repeat faster. */
SaveMenu::SaveMenu(u32 prio, const char *tag, s32 b) : Task(prio, tag)
{
    keys = &gSys.keys[KEY_SLOT_GAME];
    savedKeyMask = gSys.keyMask;
    gSys.keyMask = KEYS_ALL;

    savedKeyDelay = keys->delay;
    savedKeyInterval = keys->interval;
    keys->delay = 10;
    keys->interval = 8;

    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    frame_update();
    gSys.oamSwap = 1;
    gSys.cpuCopy = 1;

    SaveMenuDrawTask *child = new (HEAP_IWRAM, "TSDR", true) SaveMenuDrawTask(8, "TSDR");
    drawTask = child;
    void *menu = new (HEAP_IWRAM, "FADE", true) PaletteFader(8, "FADE", 8);
    fader = menu;
    drawTask->parent = this;
}

/* ==========================================================================
 * Closing the menu, and the bros shown in it
 * ========================================================================== */

/* Closes the save menu. */
SaveMenu::~SaveMenu()
{
    REG_BUF_DISPCNT = 0;
    REG_BUF_WININ = 0;
    REG_BUF_WINOUT = 0;
    REG_BUF_BLDCNT = 0;
    gSys.oamSwap = 0;
    gSys.oamBank = 0;
    gSys.cpuCopy = 0;

    delete script;
    sprites_free();
    delete[] map;
    delete fader;
    delete drawTask;
}

/* Shows the map of the slot or the bros */
static void show_bros(SaveMenu *menu)
{
    if (menu->marioAlone & NEW_SAVE_IN_113)
    {
        REG_BUF_BG2CNT = BGCNT_SCREENBASE(menu->maps[2] >> 11) | BGCNT_PRIORITY(2);
        menu->dispcnt = DISPLAY_SLOT_MAP;
        REG_BUF_DISPCNT = DISPLAY_SLOT_MAP;
    }
    else
    {
        menu->dispcnt = DISPLAY_BROS;
        REG_BUF_DISPCNT = DISPLAY_BROS;
    }
}

/* ==========================================================================
 * Loading, saving and leaving the save menu
 * ========================================================================== */

/* The save menu, one frame: loads its graphics step by step, takes the input, saves (one block of the EEPROM
 * per frame) while the new area name is written over the old one, and returns to the room or resets the
 * game. */
void SaveMenu::run()
{
    Task *state = parent;

    switch (this->state)
    {
    case SAVE_MENU_INIT:
    {
        s32 i;
        MenuTexts *texts = gSaveMenuTexts[gSys.lang];

        /* the save file in use; nothing is known about the names yet */
        saveFile = gSaveFile;
        marioAlone = 0;
        newNameWidth = 0;
        newNameStart = 0;

        /* an empty slot: there is no old save to show */
        if (((saveFile->slotsUsed >> gSaveSlotCtl.bits.slot) & 1) == 0)
        {
            slotFlags = SLOT_EMPTY;
            gMemFill(0, &slot, sizeof(slot));
            oldNameWidth = 0;
        }
        else
        {
            u8 *text;
            u32 **fonts = get_font(3);

            /* a broken save is shown like an empty slot */
            if (saveFile->slots[gSaveSlotCtl.bits.slot].index == SAVE_SLOT_BROKEN)
            {
                MenuTexts *slotTexts = gSaveMenuTexts[gSys.lang];

                slotFlags = SLOT_EMPTY;
                gMemFill(0, &slot, sizeof(slot));
                slot.area = NO_AREA;
                text = slotTexts->text[SAVE_MENU_TEXT_NO_SAVE];
            }
            else
            {
                /* a readable save: its area name is looked up */
                slotFlags = 0;
                save_slot_get_info(&slot, gSaveSlotCtl.bits.slot);
                if (slot.area == ROOM_MARIO_ALONE)
                    marioAlone |= OLD_SAVE_IN_113;

                text = room_area_name(slot.area);
            }

            oldNameWidth = 0;

            if (text != NULL)
            {
                /* the old name is measured letter by letter, line breaks skipped */
                while (*text != 0)
                {
                    s32 code;

                    do
                    {
                        code = *text++;
                    } while (code == TEXT_COMMAND);

                    s32 font = 0xFF - code;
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

                    /* a space has a fixed width, other letters have their own */
                    if (font == 0 && code == ' ')
                    {
                        oldNameWidth += 2;
                    }
                    else
                    {
                        s32 next = oldNameWidth + 1;

                        oldNameWidth = next + ((fonts[font][code / 8 + 1] >> ((code & 7) << 2)) & 0xF);
                    }
                }

                /* a margin after the name */
                oldNameWidth += 2;
            }
        }

        /* the menu starts on the save row, with nothing saved yet */
        saving = 0;
        this->row = SAVE_MENU_ROW_SAVE;
        choice = 1;
        showNew = 0;
        redraw = 0;

        redrawPart = REDRAW_BOX_AND_NAME;
        textPos = 0;
        win0H = 0;
        nameReady = 0;
        nameWritten = 0;

        nameStep = 0;
        nextBlock = 0;
        fading = 0;
        unused65 = 0;
        unused66 = 4;
        timer = 0;

        /* a map for the texts of the menu */
        map = new (HEAP_EWRAM, "MMSB", true) u16[BG_MAP_SIZE / sizeof(u16)];
        rowY[0] = 46;
        rowY[1] = 59;

        /* each line break in the save text moves the title row down */
        for (i = 0;; i++)
        {
            if (texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_SAVE][i] == 0 &&
                texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_SAVE][i - 1] != TEXT_COMMAND)
                break;
            if (texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_SAVE][i] == 0 &&
                texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_SAVE][i - 1] == TEXT_COMMAND)
                rowY[SAVE_MENU_ROW_TITLE] += 13;
        }

        rowY[SAVE_MENU_ROW_BACK] = rowY[SAVE_MENU_ROW_TITLE] + 13;

        /* each line break in the title text moves the back row down */
        for (i = 0;; i++)
        {
            if (texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_TITLE][i] == 0 &&
                texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_TITLE][i - 1] != TEXT_COMMAND)
                break;
            if (texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_TITLE][i] == 0 &&
                texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_TITLE][i - 1] == TEXT_COMMAND)
                rowY[SAVE_MENU_ROW_BACK] += 13;
        }

        this->state = SAVE_MENU_UNPACK_TILES;
        break;
    }

    case SAVE_MENU_UNPACK_TILES:
        gUnpackTask = NULL;
        gSys.palMask = 0;
        packed = menu_gfx_get(MENU_GFX_SAVE_SPRITES, NULL);
        objTilesSize = read_packed_length(packed);
        unpacked = heap_alloc_block(HEAP_EWRAM, objTilesSize, "WORK");
        gRamDecompressRoutine(packed, unpacked);

        label_tiles_unpack(unpacked);
        this->state = SAVE_MENU_LOAD_TILES;
        break;

    case SAVE_MENU_LOAD_TILES:
        CpuCopy32(unpacked, OBJ_TILES(32), objTilesSize);
        heap_free(unpacked);
        this->state = SAVE_MENU_INIT_SPRITES;
        break;

    case SAVE_MENU_INIT_SPRITES:
        sprites_init(objTilesSize + 32 * TILE_SIZE_4BPP, 0, 0, 0);
        this->state = SAVE_MENU_MAKE_SPRITES;
        break;

    case SAVE_MENU_MAKE_SPRITES:
        make_sprites();
        this->state = SAVE_MENU_MAKE_TEXT;
        break;

    case SAVE_MENU_MAKE_TEXT:
        /* the text engine of the menu, and its tiles in VRAM */
        script = new (HEAP_IWRAM, "TSEV", false) MenuScript(7, "TSEV");
        script->parent = this;
        gMemFill(0, BG_TILES(2, 0), BG_CHAR_SIZE);
        tileHeap = script->init_text(0, 15, VRAM + 2 * BG_CHAR_SIZE, 600 * TILE_SIZE_4BPP, map, 0,
                                     896 * TILE_SIZE_4BPP, 15, 1);
        redraw = SAVE_MENU_ALLOC_TEXT;
        draw_texts();

        this->state = SAVE_MENU_UNPACK_BG;
        break;

    case SAVE_MENU_UNPACK_BG:
        vramEnd = 0;
        packed = menu_gfx_get(MENU_GFX_SAVE_BG, NULL);
        bgSize = read_packed_length(packed);
        unpacked = heap_alloc_block(HEAP_EWRAM, bgSize, "WORK");
        gRamDecompressRoutine(packed, unpacked);
        packed = menu_gfx_get(MENU_GFX_SAVE_BG_LANG + gSys.lang, NULL);
        unpack_to(packed, unpacked + MENU_LANG_TILES, 0);

        this->state = SAVE_MENU_LOAD_BG;
        break;

    case SAVE_MENU_LOAD_BG:
        CpuCopy32(unpacked, BG_VRAM + vramEnd, bgSize);
        heap_free(unpacked);
        vramEnd += bgSize;
        if (MOD(vramEnd, BG_MAP_SIZE) != 0)
            vramEnd = DIV(vramEnd, BG_MAP_SIZE) * BG_MAP_SIZE + BG_MAP_SIZE;

        this->state = SAVE_MENU_LOAD_MAPS;
        break;

    case SAVE_MENU_LOAD_MAPS:
    {
        u8 ids[2] = { MENU_GFX_SAVE_MAP, MENU_GFX_SAVE_SLOT_MAP };
        s32 i;

        /* the maps are unpacked one after another in VRAM */
        for (i = 0; i < 2; i++)
        {
            packed = menu_gfx_get(ids[i], NULL);
            maps[i] = vramEnd;
            gMemFill(0, BG_VRAM + vramEnd, BG_MAP_SIZE);
            bgSize = unpack_to(packed, BG_VRAM + vramEnd, 0);
            vramEnd += bgSize;
            if (MOD(vramEnd, BG_MAP_SIZE) != 0)
                vramEnd = DIV(vramEnd, BG_MAP_SIZE) * BG_MAP_SIZE + BG_MAP_SIZE;
        }

        packed = menu_gfx_get(ids[1], NULL);
        maps[2] = vramEnd;
        gMemFill(0, BG_VRAM + vramEnd, BG_MAP_SIZE);
        bgSize = unpack_to(packed, BG_VRAM + vramEnd, 0);
        vramEnd += bgSize;
        if (MOD(vramEnd, BG_MAP_SIZE) != 0)
            vramEnd = DIV(vramEnd, BG_MAP_SIZE) * BG_MAP_SIZE + BG_MAP_SIZE;

        /* a small box of map 2 is cleared */
        fill_tile_rect((u16 *)(maps[2] + VRAM), 168, 64, 5, 7, 0, 0);
        this->state = SAVE_MENU_SET_DISPLAY;
        break;
    }

    case SAVE_MENU_SET_DISPLAY:
    {
        s32 len;

        /* the Game Boy Player has its own palettes */
        if (gSys.gbPlayer == 0)
            packed = menu_gfx_get(MENU_GFX_SAVE_PALETTES, &len);
        else
            packed = menu_gfx_get(MENU_GFX_SAVE_PALETTES_GBPLAYER, &len);

        CpuCopy32(packed, BG_PALETTE(0), len);
        gSys.bgPalDirty = ALL_PALETTES;

        /* the background scrolls start at zero */
        REG_BUF_BG0VOFS = 0;
        REG_BUF_BG0HOFS = 0;
        REG_BUF_BG2VOFS = 0;
        REG_BUF_BG2HOFS = 0;
        REG_BUF_BG3HOFS = 0;
        REG_BUF_BG3VOFS = 0;

        /* text on BG0, the picture on BG3 */
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(26);
        REG_BUF_BG3CNT = BGCNT_SCREENBASE((maps[0] >> 11) & 0x1F) | BGCNT_PRIORITY(2);
        REG_BUF_WIN0H = WIN_RANGE(NAME_X, NAME_X);
        REG_BUF_WIN0V = WIN_RANGE(128, 144);
        REG_BUF_WININ = (WIN_BG_ALL & ~WIN_BG0) | WIN_OBJ;
        REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;

        /* an old save: its slot map is shown on BG2 */
        if (slotFlags != 0)
        {
            REG_BUF_BG2CNT = BGCNT_SCREENBASE((maps[1] >> 11) & 0x1F) | BGCNT_PRIORITY(2);
            dispcnt = DISPLAY_SLOT_MAP | DISPCNT_WIN0_ON;
        }
        else if (marioAlone != 0)
        {
            REG_BUF_BG2CNT = BGCNT_SCREENBASE((maps[2] >> 11) & 0x1F) | BGCNT_PRIORITY(2);
            dispcnt = DISPLAY_SLOT_MAP | DISPCNT_WIN0_ON;
        }
        else
        {
            dispcnt = DISPLAY_BROS | DISPCNT_WIN0_ON;
        }

        this->state = SAVE_MENU_WAIT_UNPACK;
        break;
    }

    case SAVE_MENU_WAIT_UNPACK:
        if (gUnpackQueueCount != 0)
            break;

        /* the text and the name are drawn once the tiles are unpacked */
        redraw = SAVE_MENU_REDRAW_TEXT;
        redrawPart = REDRAW_BOX_AND_NAME;
        textPos = 0;
        this->state = SAVE_MENU_FADE_IN;
        break;

    case SAVE_MENU_FADE_IN:
        if (fading != 1)
            fade_in();

        this->state = SAVE_MENU_WAIT_FADE_IN;
        break;

    case SAVE_MENU_WAIT_FADE_IN:
        if (is_fading())
            break;

        this->state = SAVE_MENU_CHOOSE;
        break;

    case SAVE_MENU_CHOOSE:
    {
        /* the keys: 1 leaves the menu, 2 starts the save */
        u8 result = input();

        if (result == 1)
        {
            this->state = SAVE_MENU_FADE_OUT;
            break;
        }

        if (result != 2)
            break;

        this->state = SAVE_MENU_SAVE;
        break;
    }

    case SAVE_MENU_SAVE:
        if (saving != 2)
            break;

        /* the pens move one frame, then the name is written */
        step_name();

        /* when the name is written, the cover animation shows the result */
        if (timer == 0)
        {
            s32 i;

            if (nameWritten != 1)
                break;

            if (cover[0]->animDone)
            {
                music_resume_players(songMask, songs, FULL_VOLUME);
                this->state = SAVE_MENU_FADE_OUT;
                break;
            }

            /* at frame 9 of the cover the new bros are shown, once */
            if (cover[0]->frame == 9 && showNew == 0)
            {
                play_sound(SE_NEW_SAVE_SHOWN, -1);
                showNew = 1;

                if (slotFlags & SLOT_EMPTY)
                {
                    show_bros(this);
                    slotFlags = 0;
                }
                else
                {
                    show_bros(this);
                    oldHeroes[0]->y = HERO_SPRITE_Y_HIDDEN;
                    oldHeroes[1]->y = HERO_SPRITE_Y_HIDDEN;
                }

                newHeroes[0]->y = HERO_SPRITE_Y;
                newHeroes[1]->y = HERO_SPRITE_Y;
                redraw = SAVE_MENU_REDRAW_TEXT;
                redrawPart = REDRAW_BOX_AND_NAME;
                textPos = 0;
                break;
            }

            if (!cover[0]->hold)
                break;

            /* sound comes back; the covers run on to the end of their animation */
            gSys.soundOn = 1;
            gSys.maySleep = 1;
            gSys.resetCombo = 1;

            /* BUG: there are only four, cover[4] is never made */
            for (i = 0; i < 5; i++)
            {
                cover[i]->hold = 0;
                cover[i]->endMode = ANIM_HOLD_LAST;
            }
        }
        else if (timer == SAVE_TIMER_WRITING)
        {
            /* the area name must be finished before the save is written */
            if (nameReady == 0)
                break;

            /* the screen is drawn, then eight blocks of the save are written */
            drawTask->run();
            frame_update();

            nextBlock = save_slot_write_blocks(nextBlock, 8);

            /* a failed write marks the slot as broken */
            if (nextBlock == SAVE_BLOCK_FAILED)
            {
                sound_driver_init();
                saveFile->slots[gSaveSlotCtl.bits.slot].index = SAVE_SLOT_BROKEN;
                gSys.maySleep = 1;
                gSys.resetCombo = 1;

                redraw = SAVE_MENU_REDRAW_TEXT;
                redrawPart = REDRAW_BOX_AND_NAME;
                textPos = 0;
                timer = 0;
                REG_BUF_WIN0H = 0;

                this->state = SAVE_MENU_FAILED;
                break;
            }

            /* the last block of the slot is written: the sound comes back */
            if (nextBlock == (gSaveSlotCtl.bits.slot + 1) * SAVE_SLOT_BLOCKS + 2)
            {
                sound_driver_init();
                timer = 0;
            }
        }
        else
        {
            /* the save waits 42 frames, then the sound stops for the writing */
            if (++timer <= 42)
                break;

            timer = SAVE_TIMER_WRITING;
            sound_dma_reset();
            gSys.soundOn = 0;
        }

        break;

    case SAVE_MENU_FAILED:
        /* the pens slide down out of the picture after a failed save */
        if (writer->y < PEN_Y_HIDDEN)
            writer->y += 4;
        if (eraser->y < PEN_Y_HIDDEN)
            eraser->y += 4;
        if (writerDone->y < PEN_Y_HIDDEN)
            writerDone->y += 4;

        /* the sound comes back, and after ten frames the music at half volume */
        if (timer == 0)
            gSys.soundOn = 1;
        else if (timer == 10)
            music_resume_players(songMask, songs, FULL_VOLUME / 2);

        /* the message stays for 180 frames, then A or B leaves */
        if (++timer <= 180)
            break;
        if (!(this->keys->pressed & (A_BUTTON | B_BUTTON)))
            break;

        this->row = SAVE_MENU_ROW_SAVE;
        this->state = SAVE_MENU_FADE_OUT;
        break;

    case SAVE_MENU_FADE_OUT:
        /* leaving to the title fades to white, other rows to the default colour */
        if ((this->row & SAVE_MENU_ROW) == SAVE_MENU_ROW_TITLE)
            fade_out(FADE_WHITE);
        else
            fade_out(0);

        this->state = SAVE_MENU_CLOSE;
        break;

    case SAVE_MENU_CLOSE:
    {
        /* when the fade is over, the keys and the palette are given back */
        if (is_fading())
            break;

        u8 row = this->row & SAVE_MENU_ROW;
        BG_PALETTE(0)[0] = 0;
        gSys.bgPalDirty = 1;
        gSys.keyMask = savedKeyMask;

        /* the keys get back the delay and the interval they had before the menu */
        this->keys->delay = savedKeyDelay;
        this->keys->interval = savedKeyInterval;
        gUnpackTask = unpack_queue_run;
        delete this;

        /* leaving through the title row restarts the game; otherwise the room goes on */
        if (row == SAVE_MENU_ROW_TITLE)
        {
            restart_game();
            break;
        }

        state->resume();
        break;
    }
    }
}

/* ==========================================================================
 * Keys: choosing a row, the question, and saving
 * ========================================================================== */

/* The keys in the menu and in the question about a row. Returns 1 when the menu is to be left, 2 when the
 * game is to be saved: then the save file has the current game already and the pens for the area's name are
 * set up. */
u8 SaveMenu::input()
{
    Room *room = (Room *)parent;

    /* in a question, A answers it and B goes back to the row */
    if (row & SAVE_MENU_CONFIRM)
    {
        if (keys->pressed & A_BUTTON)
        {
            /* No (the default): the question closes, and the row is shown again */
            if (choice != 0)
            {
                play_sound(SE_MENU_BACK, -1);
                row &= SAVE_MENU_ROW;
                cursor->y = rowY[row];

                redraw = SAVE_MENU_REDRAW_TEXT;
                redrawPart = REDRAW_BOX_AND_NAME;
                textPos = 0;
            }
            else
            {
                /* Yes: the current game is saved into the slot */
                u32 **fonts = get_font(3);

                /* an old save in this slot: writing starts at the blocks of the slot */
                if ((saveFile->slotsUsed >> gSaveSlotCtl.bits.slot) & 1)
                    nextBlock = gSaveSlotCtl.bits.slot * SAVE_SLOT_BLOCKS + 2;

                /* the room writes the current game into the save file */
                room->write_save();
                save_slot_update(SAVE_SLOT_STORE);
                gSys.maySleep = 0;
                gSys.resetCombo = 0;

                /* the room the leader is in is where the save is */
                u8 leader = saveFile->slots[gSaveSlotCtl.bits.slot].data.room.leader;

                /* saved while Mario is alone: the map is noted */
                if (saveFile->slots[gSaveSlotCtl.bits.slot].data.room.bros[leader].room == ROOM_MARIO_ALONE)
                    marioAlone |= NEW_SAVE_IN_113;

                /* the name of the area the new save is in */
                leader = saveFile->slots[gSaveSlotCtl.bits.slot].data.room.leader;
                u8 *name =
                    room_area_name(saveFile->slots[gSaveSlotCtl.bits.slot].data.room.bros[leader].room);
                newNameStart = 0;
                newNameWidth = 0;

                if (name != NULL)
                {
                    s32 code;

                    /* the new name is measured letter by letter, as the old one was */
                    while (*name != 0)
                    {
                        do
                        {
                            code = *name++;
                        } while (code == TEXT_COMMAND);

                        s32 font = 0xFF - code;
                        if (font == GLYPH_SET_NONE)
                            break;

                        if (font > 1)
                        {
                            font = 0;
                        }
                        else
                        {
                            if (fonts[font] == NULL)
                                continue;

                            code = *name++;
                        }

                        if (font == 0 && code == ' ')
                        {
                            newNameStart += 2;
                        }
                        else
                        {
                            s32 next = newNameStart + 1;

                            newNameStart = next + ((fonts[font][code / 8 + 1] >> ((code & 7) << 2)) & 0xF);
                        }
                    }

                    newNameWidth = newNameStart;

                    /* the second pass continues from the start: its end is the width */
                    while (*name != 0)
                    {
                        do
                        {
                            code = *name++;
                        } while (code == TEXT_COMMAND);

                        s32 font = 0xFF - code;
                        if (font == GLYPH_SET_NONE)
                            break;

                        if (font > 1)
                        {
                            font = 0;
                        }
                        else
                        {
                            if (fonts[font] == NULL)
                                continue;

                            code = *name++;
                        }

                        if (font == 0 && code == ' ')
                        {
                            newNameWidth += 2;
                        }
                        else
                        {
                            s32 next = newNameWidth + 1;

                            newNameWidth = next + ((fonts[font][code / 8 + 1] >> ((code & 7) << 2)) & 0xF);
                        }
                    }

                    /* a margin after the name */
                    newNameWidth += 2;
                }

                /* an old save: the old and the new area names are compared */
                if ((slotFlags & SLOT_EMPTY) == 0)
                {
                    u8 *oldName = room_area_name(slot.area);

                    leader = saveFile->slots[gSaveSlotCtl.bits.slot].data.room.leader;
                    name =
                        room_area_name(saveFile->slots[gSaveSlotCtl.bits.slot].data.room.bros[leader].room);
                    if (oldName != NULL && name != NULL)
                    {
                        /* the same area: the name does not change, so nothing is erased */
                        if (oldName == name)
                        {
                            slotFlags = 0;
                        }
                        else
                        {
                            /* the names are compared letter by letter until both end */
                            while (*name != 0 || *oldName != 0)
                            {
                                u8 oldChar;
                                s16 newChar;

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
                                    slotFlags |= SLOT_SAME_NAME;
                                    break;
                                }

                                if (newChar != oldChar)
                                {
                                    slotFlags |= SLOT_OTHER_NAME;
                                    break;
                                }
                            }
                        }
                    }
                }

                /* the choice is made: the music fades and the pens start */
                choice = SAVE_CHOICE_MADE;
                timer = 1;
                songMask = music_fade_out_players(songs, 30);
                sprite_turn_off(cursor);
                saving = 2;

                redraw = SAVE_MENU_REDRAW_TEXT;
                redrawPart = REDRAW_BOX;
                textPos = 0;

                /* an empty slot: the new name is written */
                if (slotFlags & SLOT_EMPTY)
                {
                    if (slot.area == NO_AREA)
                    {
                        slot.area = 0;
                        REG_BUF_WIN0H = WIN_RANGE(NAME_X, oldNameWidth + NAME_X);
                        REG_BUF_WIN0V = WIN_RANGE(128, 144);
                        REG_WIN0H = WIN_RANGE(NAME_X, oldNameWidth + NAME_X);
                        REG_WIN0V = WIN_RANGE(128, 144);
                    }
                    else
                    {
                        REG_BUF_WIN0H = WIN_RANGE(NAME_X, newNameWidth + NAME_X);
                        REG_BUF_WIN0V = WIN_RANGE(128, 144);
                        REG_WIN0H = WIN_RANGE(NAME_X, newNameWidth + NAME_X);
                        REG_WIN0V = WIN_RANGE(128, 144);
                    }

                    REG_BUF_WININ = (WIN_BG_ALL & ~WIN_BG0) | WIN_OBJ;
                    REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
                    nameStep = NAME_WRITER_COMES;
                    nameReady = 1;
                }
                else if (slotFlags & (SLOT_SAME_NAME | SLOT_OTHER_NAME))
                {
                    /* the old name is erased first, from its end */
                    REG_BUF_WIN0H = WIN_RANGE(oldNameWidth + NAME_X, oldNameWidth + NAME_X);
                    REG_BUF_WIN0V = WIN_RANGE(128, 144);
                    REG_BUF_WININ = (WIN_BG_ALL & ~WIN_BG0) | WIN_OBJ;
                    REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
                    eraser->x = oldNameWidth + NAME_X;
                    nameStep = NAME_ERASER_COMES;
                }
                else
                {
                    writer->x = newNameWidth + 40;
                    nameStep = NAME_WRITER_COMES;
                    nameReady = 1;
                }

                /* the confirm sound plays, then the save starts */
                play_sound(SE_MENU_CONFIRM, -1);
                return 2;
            }
        }
        else if (keys->pressed & B_BUTTON)
        {
            play_sound(SE_MENU_BACK, -1);
            row &= SAVE_MENU_ROW;
            cursor->y = rowY[row];

            redraw = SAVE_MENU_REDRAW_TEXT;
            redrawPart = REDRAW_BOX_AND_NAME;
            textPos = 0;
        }
        else if (keys->pressed & DPAD_UP)
        {
            /* the cursor wraps between Yes and No */
            if (choice == 0)
                choice = 1;
            else
                choice--;

            cursor->y = choice * 13 + 86;
            play_sound(SE_MENU_MOVE, -1);
        }
        else if (keys->pressed & DPAD_DOWN)
        {
            if (choice == 1)
                choice = 0;
            else
                choice++;

            cursor->y = choice * 13 + 86;
            play_sound(SE_MENU_MOVE, -1);
        }
    }
    else
    {
        /* in the list of rows: B leaves the menu */
        if (keys->pressed & B_BUTTON)
        {
            play_sound(SE_MENU_BACK, -1);
            row = SAVE_MENU_ROW_BACK;
            return 1;
        }

        /* A on a row: the back row leaves, another row asks its question */
        if (keys->pressed & A_BUTTON)
        {
            if (row == SAVE_MENU_ROW_BACK)
            {
                play_sound(SE_MENU_BACK, -1);
                return 1;
            }

            row |= SAVE_MENU_CONFIRM;
            choice = 1;
            cursor->y = choice * 13 + 86;

            redraw = SAVE_MENU_REDRAW_TEXT;
            redrawPart = REDRAW_BOX_AND_NAME;
            textPos = 0;
            play_sound(SE_MENU_CONFIRM, -1);
        }
        else if (keys->pressed & DPAD_UP)
        {
            /* up from the save row wraps to the back row */
            if (row == SAVE_MENU_ROW_SAVE)
                row = SAVE_MENU_ROW_BACK;
            else
                row--;

            cursor->y = rowY[row];
            play_sound(SE_MENU_MOVE, -1);
        }
        else if (keys->pressed & DPAD_DOWN)
        {
            if (row == SAVE_MENU_ROW_BACK)
                row = SAVE_MENU_ROW_SAVE;
            else
                row++;

            cursor->y = rowY[row];
            play_sound(SE_MENU_MOVE, -1);
        }
    }

    return 0;
}

/* ==========================================================================
 * The sprites of the menu: cursor, pens, covers, bros
 * ========================================================================== */

/* Makes the cursor, the two pens, the cover, and the bros of the old save and of the current game. */
void SaveMenu::make_sprites()
{
    Room *room = (Room *)parent;
    s32 coverX[5] = { 200, 120, 232, 96 };
    s32 coverY[5] = { 128, 24, 136, 24 };

    /* the cursor is a sprite of the menu, at the row it is on */
    obj_palettes_load(5, PALETTES_SAVE_MENU, 0, 0, 0, &slotMask, -1);
    cursor = sprite_new(5, SPRITE_SAVE_MENU, 0, -1, -1, -1, -1);
    sprite_set_anim(cursor, SAVE_ANIM_CURSOR, -1, NULL, 0);
    sprite_turn_on(cursor);
    cursor->x = 36;
    cursor->y = rowY[row];

    /* the cursor is drawn with the menu's depth and priorities */
    cursor->prio0 = 0;
    cursor->prio1 = 0;
    cursor->prio2 = 0;
    cursor->prio3 = 0;
    cursor->depth = MENU_SPRITE_DEPTH;
    cursor->affineSlot = 0;
    cursor->callAlways = 0;
    cursor->unpackNow = 0;

    /* the writer pen: hidden under the box until it is used */
    writer = sprite_new(5, SPRITE_SAVE_MENU, 0, -1, -1, -1, -1);
    sprite_set_anim(writer, SAVE_ANIM_WRITER, -1, NULL, 0);
    sprite_turn_on(writer);
    writer->x = NAME_X;
    writer->y = PEN_Y_HIDDEN;
    writer->depth = MENU_SPRITE_DEPTH;

    writer->prio0 = 0;
    writer->prio1 = 0;
    writer->prio2 = 0;
    writer->prio3 = 0;
    writer->affineSlot = 0;
    writer->callAlways = 0;
    writer->unpackNow = 0;
    writer->hold = 1;

    /* the eraser pen, also hidden until it is used */
    eraser = sprite_new(5, SPRITE_SAVE_MENU, 0, -1, -1, -1, -1);
    sprite_set_anim(eraser, SAVE_ANIM_ERASER, -1, NULL, 0);
    sprite_turn_on(eraser);
    eraser->x = NAME_X;
    eraser->y = PEN_Y_HIDDEN;
    eraser->depth = MENU_SPRITE_DEPTH;

    eraser->prio0 = 0;
    eraser->prio1 = 0;
    eraser->prio2 = 0;
    eraser->prio3 = 0;
    eraser->affineSlot = 0;
    eraser->callAlways = 0;
    eraser->unpackNow = 0;
    eraser->hold = 1;

    /* the pen that writes the last letter; it leaves afterwards */
    writerDone = sprite_new(5, SPRITE_SAVE_MENU, 0, -1, -1, -1, -1);
    sprite_set_anim(writerDone, SAVE_ANIM_WRITER_DONE, -1, NULL, 0);
    sprite_turn_on(writerDone);
    writerDone->x = NAME_X;
    writerDone->y = PEN_Y_HIDDEN;
    writerDone->depth = MENU_SPRITE_DEPTH;

    writerDone->prio0 = 0;
    writerDone->prio1 = 0;
    writerDone->prio2 = 0;
    writerDone->prio3 = 0;
    writerDone->affineSlot = 0;
    writerDone->callAlways = 0;
    writerDone->unpackNow = 0;
    writerDone->hold = 1;

    /* four covers hide the bros until the new save is shown */
    for (s32 i = 0; i < 4; i++)
    {
        cover[i] = sprite_new(5, SPRITE_SAVE_MENU, 0, -1, -1, -1, -1);
        sprite_set_anim(cover[i], SAVE_ANIM_COVER + i, -1, NULL, 0);
        sprite_turn_on(cover[i]);
        cover[i]->x = coverX[i];
        cover[i]->y = coverY[i];
        cover[i]->depth = MENU_SPRITE_DEPTH;

        if (i == 0)
        {
            cover[i]->prio0 = 0;
            cover[i]->prio1 = 0;
            cover[i]->prio2 = 0;
            cover[i]->prio3 = 0;
        }
        else
        {
            cover[i]->prio0 = 1;
            cover[i]->prio1 = 1;
            cover[i]->prio2 = 1;
            cover[i]->prio3 = 1;
        }

        cover[i]->affineSlot = 0;
        cover[i]->callAlways = 0;
        cover[i]->unpackNow = 0;
        cover[i]->hold = 1;
        cover[i]->endMode = ANIM_HOLD_LAST;
    }

    /* the bros of the old save, if there is one */
    if ((slotFlags & SLOT_EMPTY) == 0)
    {
        s32 k;

        /* each old bro: his own sprite, or the missing-bro picture */
        for (k = 0; k < 2; k++)
        {
            if (slot.sprites[k].spriteId != 0 && (slot.bros == 2 || slot.bros == k))
            {
                obj_palettes_load(0, sprite_entry(0, slot.sprites[k].spriteId)->paletteId, 0, 0, 0, &slotMask,
                                  -1);

                oldHeroes[k] = sprite_new(0, slot.sprites[k].spriteId, 1, -1, -1, -1, -1);
                sprite_set_anim(oldHeroes[k], slot.sprites[k].anim, -1, NULL, 0);
                sprite_set_anim(oldHeroes[k], slot.sprites[k].anim, slot.sprites[k].frame, NULL, 0);
                sprite_turn_on(oldHeroes[k]);

                oldHeroes[k]->x = 188 - k * 40;
                oldHeroes[k]->y = HERO_SPRITE_Y;
                oldHeroes[k]->depth = MENU_SPRITE_DEPTH;
                oldHeroes[k]->prio0 = 3;
                oldHeroes[k]->prio1 = 3;
                oldHeroes[k]->prio2 = 3;
                oldHeroes[k]->prio3 = 3;

                oldHeroes[k]->affineSlot = 0;
                oldHeroes[k]->callAlways = 0;
                oldHeroes[k]->unpackNow = 0;
                oldHeroes[k]->hold = 1;
                oldHeroes[k]->endMode = ANIM_HOLD_LAST;
            }
            else
            {
                obj_palettes_load(5, PALETTES_MENU_BROS, 0, 0, 0, &slotMask, -1);
                oldHeroes[k] = sprite_new(5, SPRITE_MISSING_BRO, 0, -1, -1, -1, -1);
                sprite_set_anim(oldHeroes[k], k, -1, NULL, 0);
                sprite_turn_on(oldHeroes[k]);
                oldHeroes[k]->x = 188 - k * 40;
                oldHeroes[k]->y = HERO_SPRITE_Y;
                oldHeroes[k]->depth = MENU_SPRITE_DEPTH;

                oldHeroes[k]->prio0 = 3;
                oldHeroes[k]->prio1 = 3;
                oldHeroes[k]->prio2 = 3;
                oldHeroes[k]->prio3 = 3;
                oldHeroes[k]->affineSlot = 0;
                oldHeroes[k]->callAlways = 0;
                oldHeroes[k]->unpackNow = 0;
            }
        }
    }

    s32 k;

    /* each bro: the missing-bro picture if he is not shown here */
    for (k = 0; k < 2; k++)
    {
        if (gPartySpriteRecs[k].spriteId == 0 || (!room->together && !room->switching && room->leader != k))
        {
            obj_palettes_load(5, PALETTES_MENU_BROS, 0, 0, 0, &slotMask, -1);
            newHeroes[k] = sprite_new(5, SPRITE_MISSING_BRO, 0, -1, -1, -1, -1);
            sprite_set_anim(newHeroes[k], k, -1, NULL, 0);
            sprite_turn_on(newHeroes[k]);
            newHeroes[k]->x = 188 - k * 40;
            newHeroes[k]->y = HERO_SPRITE_Y_HIDDEN;
            newHeroes[k]->depth = MENU_SPRITE_DEPTH;

            newHeroes[k]->prio0 = 3;
            newHeroes[k]->prio1 = 3;
            newHeroes[k]->prio2 = 3;
            newHeroes[k]->prio3 = 3;
            newHeroes[k]->affineSlot = 0;
            newHeroes[k]->callAlways = 0;
            newHeroes[k]->unpackNow = 0;
        }
        else
        {
            obj_palettes_load(0, sprite_entry(0, gPartySpriteRecs[k].spriteId)->paletteId, 0, 0, 0, &slotMask,
                              -1);

            newHeroes[k] = sprite_new(0, gPartySpriteRecs[k].spriteId, 1, -1, -1, -1, -1);
            sprite_set_anim(newHeroes[k], gPartySpriteRecs[k].anim, -1, NULL, 0);
            sprite_set_anim(newHeroes[k], gPartySpriteRecs[k].anim, gPartySpriteRecs[k].frame, NULL, 0);
            sprite_turn_on(newHeroes[k]);

            newHeroes[k]->x = 188 - k * 40;
            newHeroes[k]->y = HERO_SPRITE_Y_HIDDEN;
            newHeroes[k]->depth = MENU_SPRITE_DEPTH;
            newHeroes[k]->prio0 = 3;
            newHeroes[k]->prio1 = 3;
            newHeroes[k]->prio2 = 3;
            newHeroes[k]->prio3 = 3;

            newHeroes[k]->affineSlot = 0;
            newHeroes[k]->callAlways = 0;
            newHeroes[k]->unpackNow = 0;
            newHeroes[k]->hold = 1;
            newHeroes[k]->endMode = ANIM_HOLD_LAST;
        }
    }

    /* the sprites are placed and drawn once before the first frame */
    sprites_step_anims();
    sprites_draw();
    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
}

/* ==========================================================================
 * Texts and info of the menu
 * ========================================================================== */

/* Draws the coins, the play time and the faces of the bros, of the new save if it is shown, otherwise of the
 * old one. */
u16 *SaveMenu::draw_info(u16 *oam)
{
    if (showNew != 0)
    {
        u8 minutes;
        u8 hours;

        /* the play time counts frames, 60 to the second: t is the number of hours */
        u32 t = DIV(saveFile->slots[gSaveSlotCtl.bits.slot].data.playTime, 60 * 60 * 60);

        /* from 100 hours on the time stays at 99 hours and 59 minutes */
        if (t > 99)
        {
            minutes = 59;
            hours = 99;
        }
        else
        {
            /* under 100 hours: the hours, and the minutes of the hour from the play time */
            hours = t;
            t = DIV(saveFile->slots[gSaveSlotCtl.bits.slot].data.playTime, 60 * 60);
            minutes = MOD(t, 60);
        }

        oam = draw_coins_and_time(oam, hours, minutes,
                                  saveFile->slots[gSaveSlotCtl.bits.slot].data.party.coins);
        oam =
            draw_file_portraits(oam, saveFile->slots[gSaveSlotCtl.bits.slot].data.party.sprites[0].otherFace,
                                saveFile->slots[gSaveSlotCtl.bits.slot].data.party.sprites[1].otherFace);
    }
    else
    {
        oam = draw_coins_and_time(oam, slot.hours, slot.minutes, slot.coins);
        oam = draw_file_portraits(oam, slot.sprites[0].otherFace, slot.sprites[1].otherFace);
    }

    return oam;
}

/* Redraws, frees or allocates the two texts, as redraw and redrawPart say. While the game is saved the text
 * in the box appears two lines per frame. */
void SaveMenu::draw_texts()
{
    u32 mode = redraw;

    if (mode == SAVE_MENU_REDRAW_TEXT)
    {
        u8 *area = NULL;
        MenuTexts *texts = gSaveMenuTexts[gSys.lang];

        /* the box is drawn unless only the name changed */
        if (redrawPart != REDRAW_NAME)
        {
            /* a new text starts with an empty box */
            if (textPos == 0)
                gMemFill(0, boxTiles, TEXT_BOX_SIZE);

            /* a failed save: the box says so */
            if (nextBlock == SAVE_BLOCK_FAILED)
            {
                text_printer_setup(&printers[0], boxTiles, TEXT_BOX_WIDTH, 0, 0, 0, 0, 2, 9, 4);
                text_set_string(&printers[0], 0, 11, texts->text[SAVE_MENU_TEXT_FAILED]);

                for (u32 i = 0; texts->text[SAVE_MENU_TEXT_FAILED][i] != 0 ||
                                texts->text[SAVE_MENU_TEXT_FAILED][i - 1] == TEXT_COMMAND;
                     i++)
                {
                    text_print_char(&printers[0]);
                }
            }
            else if (choice & SAVE_CHOICE_MADE)
            {
                /* the save is done: the box says that the game is saved */
                if (saving == 2 && timer == 0)
                {
                    text_printer_setup(&printers[0], boxTiles, TEXT_BOX_WIDTH, 0, 0, 0, 0, 2, 5, 4);
                    text_set_string(&printers[0], 0, 11, texts->text[SAVE_MENU_TEXT_SAVED]);
                    u32 i;

                    for (i = 0; texts->text[SAVE_MENU_TEXT_SAVED][i] != 0 ||
                                texts->text[SAVE_MENU_TEXT_SAVED][i - 1] == TEXT_COMMAND;
                         i++)
                        text_print_char(&printers[0]);
                }
                else
                {
                    s32 count = 0;
                    u32 i;

                    if (textPos == 0)
                    {
                        text_printer_setup(&printers[0], boxTiles, TEXT_BOX_WIDTH, 0, 0, 0, 0, 2, 5, 4);
                        text_set_string(&printers[0], 0, 11, texts->text[SAVE_MENU_TEXT_SAVING]);
                    }

                    /* the saving text goes on from where the last frame stopped */
                    i = textPos;

                    for (;;)
                    {
                        if (!(texts->text[SAVE_MENU_TEXT_SAVING][i] != 0 ||
                              texts->text[SAVE_MENU_TEXT_SAVING][i - 1] == TEXT_COMMAND))
                        {
                            textPos = 0;
                            break;
                        }

                        /* this frame stops before the third line break: two lines per frame */
                        if (texts->text[SAVE_MENU_TEXT_SAVING][i] == 0 &&
                            texts->text[SAVE_MENU_TEXT_SAVING][i - 1] == TEXT_COMMAND && ++count == 3)
                            break;

                        text_print_char(&printers[0]);
                        i++;
                        textPos++;
                    }
                }
            }
            else if (row & SAVE_MENU_CONFIRM)
            {
                text_printer_setup(&printers[0], boxTiles, TEXT_BOX_WIDTH, 0, 0, 0, 0, 2, 5, 4);
                text_set_string(&printers[0], 0, 11,
                                texts->text[(row & SAVE_MENU_ROW) + SAVE_MENU_TEXT_QUESTIONS]);

                for (u32 i = 0;
                     texts->text[(row & SAVE_MENU_ROW) + SAVE_MENU_TEXT_QUESTIONS][i] != 0 ||
                     texts->text[(row & SAVE_MENU_ROW) + SAVE_MENU_TEXT_QUESTIONS][i - 1] == TEXT_COMMAND;
                     i++)
                {
                    text_print_char(&printers[0]);
                }

                /* the answers Yes and No under the question */
                draw_text(boxTiles, TEXT_BOX_WIDTH, 0, 50, texts->text[SAVE_MENU_TEXT_YES], TEXT_ON_BOX);
                draw_text(boxTiles, TEXT_BOX_WIDTH, 0, 63, texts->text[SAVE_MENU_TEXT_NO], TEXT_ON_BOX);
            }
            else
            {
                /* the three rows are drawn one below the other, counting their lines */
                s32 lines = 0;

                /* the save row first: its text, and the count of its lines */
                text_printer_setup(&printers[SAVE_MENU_ROW_SAVE], boxTiles, TEXT_BOX_WIDTH, 0, 0, 0, 0, 2, 5,
                                   4);
                text_set_string(&printers[SAVE_MENU_ROW_SAVE], 0, 11,
                                texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_SAVE]);

                for (u32 i = 0;; i++)
                {
                    if (texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_SAVE][i] == 0 &&
                        texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_SAVE][i - 1] != TEXT_COMMAND)
                        break;
                    if (texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_SAVE][i] == 0 &&
                        texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_SAVE][i - 1] == TEXT_COMMAND)
                        lines++;

                    text_print_char(&printers[SAVE_MENU_ROW_SAVE]);
                }

                /* the title row starts below the lines above it */
                text_printer_setup(&printers[SAVE_MENU_ROW_TITLE], boxTiles, TEXT_BOX_WIDTH, 0, 0, 0, 0, 2, 5,
                                   4);
                text_set_string(&printers[SAVE_MENU_ROW_TITLE], 0, lines * 13 + 24,
                                texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_TITLE]);

                for (u32 i = 0;; i++)
                {
                    if (texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_TITLE][i] == 0 &&
                        texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_TITLE][i - 1] != TEXT_COMMAND)
                        break;
                    if (texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_TITLE][i] == 0 &&
                        texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_TITLE][i - 1] == TEXT_COMMAND)
                        lines++;

                    text_print_char(&printers[SAVE_MENU_ROW_TITLE]);
                }

                /* the back row starts below the title row */
                text_printer_setup(&printers[SAVE_MENU_ROW_BACK], boxTiles, TEXT_BOX_WIDTH, 0, 0, 0, 0, 2, 5,
                                   4);
                text_set_string(&printers[SAVE_MENU_ROW_BACK], 0, lines * 13 + 37,
                                texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_BACK]);

                for (u32 i = 0;; i++)
                {
                    if (texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_BACK][i] == 0 &&
                        texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_BACK][i - 1] != TEXT_COMMAND)
                        break;
                    if (texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_BACK][i] == 0 &&
                        texts->text[SAVE_MENU_TEXT_ROWS + SAVE_MENU_ROW_BACK][i - 1] == TEXT_COMMAND)
                        lines++;

                    text_print_char(&printers[SAVE_MENU_ROW_BACK]);
                }
            }

            /* the box goes to the screen once the whole text is drawn */
            if (textPos == 0)
                MEM_COPY(boxTiles, boxTiles - script->text->state->bufferOffset, TEXT_BOX_SIZE);
        }

        /* the name is drawn unless only the box changed */
        if (redrawPart != REDRAW_BOX)
        {
            /* a pending window size is applied now */
            if (win0H != 0)
            {
                REG_BUF_WIN0H = win0H;
                win0H = 0;
                nameReady = 1;
            }

            /* the tiles of the name are cleared before the new name */
            gMemFill(0, areaTiles, AREA_NAME_SIZE);

            /* a failed save, or no old area: the text says there is no save */
            if (nextBlock == SAVE_BLOCK_FAILED || slot.area == NO_AREA)
            {
                area = texts->text[SAVE_MENU_TEXT_NO_SAVE];
            }
            else if (nameStep == NAME_WRITER_COMES || nameWritten != 0)
            {
                /* the new area name: the area of the leader of the new save */
                u8 leader = saveFile->slots[gSaveSlotCtl.bits.slot].data.room.leader;

                area = room_area_name(saveFile->slots[gSaveSlotCtl.bits.slot].data.room.bros[leader].room);
                nameReady = 1;
            }
            else if ((slotFlags & SLOT_EMPTY) == 0)
            {
                area = room_area_name(slot.area);
            }

            /* a name is printed into its tiles */
            if (area != NULL)
            {
                text_printer_setup(&areaPrinter, areaTiles, AREA_NAME_WIDTH, 0, 0, 0, 0, 2, 11, 4);
                text_set_string(&areaPrinter, 0, 8, area);

                /* prints a text in one line: line breaks (FF 00) are left out */
                do
                {
                    if (areaPrinter.text[0] == TEXT_COMMAND && areaPrinter.text[1] == 0)
                        areaPrinter.text += 2;
                } while (text_print_char(&areaPrinter) != 0);
            }

            /* the name's tiles go to the screen */
            MEM_COPY(areaTiles, areaTiles - script->text->state->bufferOffset, AREA_NAME_SIZE);
            redrawPart = REDRAW_BOX_AND_NAME;
        }
    }
    else if (mode == SAVE_MENU_FREE_TEXT)
    {
        gMemFill(0, boxTiles, TEXT_BOX_SIZE);
        tileHeap->release(boxTiles - script->text->state->bufferOffset);
        gMemFill(0, areaTiles, AREA_NAME_SIZE);
        tileHeap->release(areaTiles - script->text->state->bufferOffset);
        gMemFill(0, map, BG_MAP_SIZE);
    }
    else if (mode == SAVE_MENU_ALLOC_TEXT)
    {
        /* room for the box and the name is taken from the tile heap */
        boxTiles = tileHeap->alloc(TEXT_BOX_SIZE) + script->text->state->bufferOffset;
        gMemFill(0, boxTiles, TEXT_BOX_SIZE);
        fill_tile_rect(map, 32, 32, TEXT_BOX_WIDTH, TEXT_BOX_HEIGHT,
                       vram_tile_index(boxTiles - script->text->state->bufferOffset) | TILEMAP_PALETTE(14),
                       1);

        areaTiles = tileHeap->alloc(AREA_NAME_SIZE) + script->text->state->bufferOffset;
        gMemFill(0, areaTiles, AREA_NAME_SIZE);
        fill_tile_rect(map, 32, 120, AREA_NAME_WIDTH, 3,
                       vram_tile_index(areaTiles - script->text->state->bufferOffset) | TILEMAP_PALETTE(14),
                       1);
    }

    if (textPos == 0)
    {
        /* if the name is still to draw, it comes next */
        if (redrawPart == 0)
            redraw = 0;
        else
            redrawPart = REDRAW_NAME;
    }

    /* the text map goes to the screen */
    MEM_COPY(map, BG_MAP(26), BG_MAP_SIZE);
}

/* ==========================================================================
 * The pens that write and erase the area name
 * ========================================================================== */

/* Moves the pens, one frame: the eraser covers the old name as far as it differs (steps 5-7), the writer
 * uncovers the new one (steps 1-4). */
void SaveMenu::step_name()
{
    s32 pos;

    switch (nameStep)
    {
    /* the writer comes up to the line of the name */
    case NAME_WRITER_COMES:
        if (writer->y > PEN_Y)
        {
            writer->y -= 4;
            if (writer->y > PEN_Y)
                break;
        }

        /* the name changes: the writer writes it; else the name is done at once */
        if (slotFlags != 0)
        {
            nameStep = NAME_WRITE;
            writer->y = PEN_Y;
            writer->hold = 0;
        }
        else
        {
            nameWritten = 1;
            nameStep = NAME_WRITER_RESTS;
            writer->y = PEN_Y_HIDDEN;
            writer->hold = 1;

            writerDone->x = writer->x;
            writerDone->y = PEN_Y;
            writerDone->hold = 0;
        }

        break;

    case NAME_WRITE:
        /* the writer moves right one step a frame, the window shows the letters it passes */
        if (writer->x < newNameWidth + 40)
        {
            writer->x += 1;

            if (writer->x < newNameWidth + NAME_X)
                REG_BUF_WIN0H = WIN_RANGE(writer->x, newNameWidth + NAME_X);
            else
                REG_BUF_WIN0H = WIN_RANGE(newNameWidth + NAME_X, newNameWidth + NAME_X);

            break;
        }

        nameWritten = 1;
        writer->x = newNameWidth + 40;

        /* the writer waits while the save goes on */
        if (timer != 0)
        {
            nameStep = NAME_WRITER_RESTS;
            writer->y = PEN_Y_HIDDEN;
            writer->hold = 1;

            writerDone->x = writer->x;
            writerDone->y = PEN_Y;
            writerDone->hold = 0;
        }
        else
        {
            writer->y = PEN_Y_HIDDEN;
            writer->hold = 1;
            writerDone->x = writer->x;
            writerDone->y = PEN_Y;
            writerDone->hold = 1;
            nameStep = NAME_WRITER_LEAVES;
        }

        break;

    case NAME_WRITER_RESTS:
        if (timer == 0)
        {
            nameStep = NAME_WRITER_LEAVES;
            writerDone->hold = 1;
        }

        break;

    case NAME_WRITER_LEAVES:
        /* the finished pen goes down out of the picture */
        if (writerDone->y < PEN_Y_HIDDEN)
        {
            writerDone->y += 4;
        }
        else
        {
            nameStep = NAME_WRITER_LEAVES;
            writerDone->y = PEN_Y_HIDDEN;
        }

        break;

    case NAME_ERASER_COMES:
        /* the eraser comes up to the line of the name */
        if (eraser->y > PEN_Y)
        {
            eraser->y -= 4;
            if (eraser->y > PEN_Y)
                break;
        }

        /* the eraser moves along the old name */
        nameStep = NAME_ERASE;
        eraser->y = PEN_Y;
        eraser->hold = 0;
        break;

    case NAME_ERASE:
        pos = eraser->animTime;
        if (pos < 0)
            pos = 0;

        /* the same name: the eraser moves left from the end of the old name to where the new one starts */
        if (slotFlags & SLOT_SAME_NAME)
        {
            if (newNameStart + NAME_X < eraser->x)
            {
                eraser->x--;
                REG_BUF_WIN0H = WIN_RANGE(eraser->x, oldNameWidth + NAME_X);
            }
            else if (eraser->x <= newNameStart + NAME_X)
            {
                nameStep = NAME_ERASER_LEAVES;
                eraser->x = newNameStart + NAME_X;
                eraser->hold = 1;
            }
        }
        else if (slotFlags & SLOT_OTHER_NAME)
        {
            if (eraser->x > NAME_X)
            {
                eraser->x--;
                REG_BUF_WIN0H = WIN_RANGE(eraser->x, oldNameWidth + NAME_X);
            }
            else
            {
                nameStep = NAME_ERASER_LEAVES;
                eraser->x = NAME_X;
                eraser->hold = 1;
            }
        }

        break;

    case NAME_ERASER_LEAVES:
        if (eraser->y < PEN_Y_HIDDEN)
        {
            eraser->y += 4;
            if (eraser->y < PEN_Y_HIDDEN)
                break;
        }

        writer->x = eraser->x;
        eraser->y = PEN_Y_HIDDEN;

        /* the window covers the part that both names share */
        if (slotFlags & SLOT_SAME_NAME)
        {
            if (oldNameWidth < newNameWidth)
            {
                REG_WIN0H = WIN_RANGE(newNameStart + NAME_X, newNameWidth + NAME_X);
                REG_BUF_WIN0H = WIN_RANGE(newNameStart + NAME_X, newNameWidth + NAME_X);
            }
            else
            {
                REG_WIN0H = WIN_RANGE(newNameStart + NAME_X, oldNameWidth + NAME_X);
                REG_BUF_WIN0H = WIN_RANGE(newNameStart + NAME_X, oldNameWidth + NAME_X);
            }
        }
        else if (slotFlags & SLOT_OTHER_NAME)
        {
            if (oldNameWidth < newNameWidth)
            {
                REG_WIN0H = WIN_RANGE(NAME_X, newNameWidth + NAME_X);
                REG_BUF_WIN0H = WIN_RANGE(NAME_X, newNameWidth + NAME_X);
            }
            else
            {
                REG_WIN0H = WIN_RANGE(NAME_X, oldNameWidth + NAME_X);
                REG_BUF_WIN0H = WIN_RANGE(NAME_X, oldNameWidth + NAME_X);
            }
        }

    /* the old name is gone: the writer comes for the new one */
    case NAME_ERASED:
        nameStep = NAME_WRITER_COMES;
        redraw = SAVE_MENU_REDRAW_TEXT;
        redrawPart = REDRAW_BOX;
        textPos = 0;
        break;
    }
}

/* ==========================================================================
 * Drawing the menu every frame
 * ========================================================================== */

/* Draws the levels of the bros (not called; SaveMenuDrawTask::run has the same lines). */
u16 *SaveMenu::draw_levels(u16 *oam)
{
    if (showNew != 0)
    {
        u8 first = gParty->bros[PARTY_MARIO].level;
        u8 second = gParty->bros[PARTY_LUIGI].level;

        oam = draw_file_levels(oam, first, second, NEW_SAVE_IN_113 & marioAlone);
    }
    else
    {
        u8 first = slot.level[0];
        u8 second = slot.level[1];

        oam = draw_file_levels(oam, first, second, OLD_SAVE_IN_113 & marioAlone);
    }

    return oam;
}

/* The draw task of the menu: the texts if they changed, the levels, the sprites and the info. */
void SaveMenuDrawTask::run()
{
    SaveMenu *view = (SaveMenu *)parent;
    u16 *oam = gSys.oamCur;

    if (view->state > SAVE_MENU_MAKE_SPRITES)
    {
        if (view->redraw != 0)
            view->draw_texts();

        if (!gSys.oamHold)
        {
            if ((view->slotFlags & SLOT_EMPTY) == 0)
                oam = view->draw_levels(oam);

            sprites_step_anims();
            sprites_draw();
            gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
            oam = gWriteOamNodes(gObjLists.oamNodes, oam);
            oam = view->draw_info(oam);
            gSys.oamCur = oam;
        }
    }
}

/* ==========================================================================
 * Fading the menu in and out
 * ========================================================================== */

/* Shows the menu. */
void SaveMenu::fade_in()
{
    gSys.palMask = -1;
    fader->fade_start(PALETTE_FADE_IN, RGB_BLACK, 8, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
    REG_BUF_DISPCNT = dispcnt;
    fading = 1;
}

/* Fades the menu to a colour. */
void SaveMenu::fade_out(u16 colour)
{
    fader->fade_start(PALETTE_FADE_OUT, colour, 8, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
    fading = 1;
}

/* Whether the menu still fades in or out. */
bool SaveMenu::is_fading()
{
    if (fader->fade_state() == PALETTE_FADE_NONE)
    {
        fading = 0;
        return false;
    }

    return true;
}
