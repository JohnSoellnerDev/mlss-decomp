/* The screen with the three save slots at the start of the game: play, copy and erase; and the lines of text,
 * tiles and graphics it shares with the save menu. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/battle_draw.h"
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

/* Draws the sprites of the file select screen */
class FileSelectDrawTask : public Task
{
public:
    FileSelectDrawTask(u8 prio, const char *tag);
    virtual void run();
};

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
    SAVE_TEXT_NO,
    SAVE_TEXT_COUNT
};

struct FileSelectTexts
{
    u8 *text[SAVE_TEXT_COUNT];
};

extern struct FileSelectTexts *gFileSelectTexts[];

/* Opens the file select screen; it fades in from fadeColor. The keys repeat faster while it is open. */
FileSelect::FileSelect(u8 prio, const char *tag, u16 flags) : Task(prio, tag)
{
    struct PaletteFader *fader;

    fadeColor = flags;
    keys = &gSys.keys[1];

    savedKeyDelay = gSys.keys[1].delay;
    savedKeyInterval = keys->interval;
    keys->delay = 10;
    keys->interval = 8;

    drawTask = new (0, "TLD", 0) FileSelectDrawTask(8, "TLD");

    fader = this->fader = new (0, "FADE", 1) PaletteFader(8, "FADE", 8);
    drawTask->parent = this;
    fader->parent = this;

    frame_update();
    gSys.oamSwap = 1;
    gSys.cpuCopy = 1;
    REG_BUF_DISPCNT = 0;
}

/* Closes the screen. */
FileSelect::~FileSelect()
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
    delete[] textMap;
    delete fader;
    delete drawTask;
}

/* The screen, one frame: loads its graphics step by step, takes the input, erases or copies a slot (one block
 * of the EEPROM per frame) and leaves to the title screen, to the saved game or to a new one. */
void FileSelect::run()
{
    s32 i;
    u8 result;

    switch (state)
    {
    case FILE_SELECT_INIT:
        save = gSaveFile;
        row = SAVE_ROW_SLOTS;
        slot = 0;
        choice = 0;
        noFreeSlotTimer = 0;
        action = SAVE_ACTION_NONE;
        timer = 0;
        redraw = 0;
        step = 0;

        slotsUsed = save->slotsUsed;
        load_infos();

        textMap = new (1, "MMSB", 1) u16[BG_MAP_SIZE / 2];

        state = FILE_SELECT_UNPACK_TILES;
        break;

    case FILE_SELECT_UNPACK_TILES:

        gUnpackTask = NULL;
        gSys.palMask = 0;
        packed = menu_gfx_get(MENU_GFX_SAVE_SPRITES, NULL);
        objTilesSize = read_packed_length(packed);
        unpacked = heap_alloc_block(1, objTilesSize, "WORK");
        gRamDecompressRoutine(packed, unpacked);

        state = FILE_SELECT_LOAD_TILES;
        break;

    case FILE_SELECT_LOAD_TILES:
        label_tiles_unpack(unpacked);
        CpuCopy32(unpacked, OBJ_TILES(32), objTilesSize);
        heap_free(unpacked);
        state = FILE_SELECT_INIT_SPRITES;
        break;

    case FILE_SELECT_INIT_SPRITES:
        sprites_init(objTilesSize + 32 * TILE_SIZE_4BPP, 0, 0, 0);
        sprite_load_tiles(5, SPRITE_SAVE_MENU, -1, 1);
        state = FILE_SELECT_MAKE_SPRITES;
        break;

    case FILE_SELECT_MAKE_SPRITES:
        make_sprites();
        if (step == 0)
            state = FILE_SELECT_LOAD_BG;
        break;

    case FILE_SELECT_LOAD_BG:

        vramEnd = 0;

        REG_BUF_BG0VOFS = 0;
        REG_BUF_BG0HOFS = 0;
        REG_BUF_BG1HOFS = 0;
        REG_BUF_BG1VOFS = 0;
        REG_BUF_BG2HOFS = REG_BUF_BG2VOFS = 0;
        REG_BUF_BG3VOFS = 0;
        REG_BUF_BG3HOFS = 0;

        packed = menu_gfx_get(MENU_GFX_SAVE_BG, NULL);
        gMemFill(0, (void *)(vramEnd + VRAM), 2 * BG_CHAR_SIZE);
        bgSize = unpack_to(packed, (void *)(vramEnd + VRAM), 0);
        packed = menu_gfx_get(MENU_GFX_SAVE_BG_LANG + gSys.lang, NULL);
        unpack_to(packed, (void *)(vramEnd + VRAM + MENU_LANG_TILES), 0);
        vramEnd += bgSize;
        if (MOD(vramEnd, BG_MAP_SIZE) != 0)
            vramEnd = DIV(vramEnd, BG_MAP_SIZE) * BG_MAP_SIZE + BG_MAP_SIZE;

        state = FILE_SELECT_LOAD_MAPS;
        break;

    case FILE_SELECT_LOAD_MAPS:

        packed = menu_gfx_get(MENU_GFX_SAVE_FRAME_MAP, NULL);
        frameMap = vramEnd;
        gMemFill(0, (void *)(vramEnd + VRAM), BG_MAP_SIZE);
        bgSize = unpack_to(packed, (void *)(vramEnd + VRAM), 0);
        vramEnd += bgSize;
        if (MOD(vramEnd, BG_MAP_SIZE) != 0)
            vramEnd = DIV(vramEnd, BG_MAP_SIZE) * BG_MAP_SIZE + BG_MAP_SIZE;

        packed = menu_gfx_get(MENU_GFX_SAVE_SLOT_MAP, NULL);
        slotMap = vramEnd;
        gMemFill(0, (void *)(vramEnd + VRAM), BG_MAP_SIZE);
        bgSize = unpack_to(packed, (void *)(vramEnd + VRAM), 0);
        vramEnd += bgSize;
        if (MOD(vramEnd, BG_MAP_SIZE) != 0)
            vramEnd = DIV(vramEnd, BG_MAP_SIZE) * BG_MAP_SIZE + BG_MAP_SIZE;

        packed = menu_gfx_get(MENU_GFX_SAVE_SLOT_MAP, NULL);
        slotMapArea113 = vramEnd;
        gMemFill(0, (void *)(vramEnd + VRAM), BG_MAP_SIZE);
        bgSize = unpack_to(packed, (void *)(vramEnd + VRAM), 0);
        vramEnd += bgSize;
        if (MOD(vramEnd, BG_MAP_SIZE) != 0)
            vramEnd = DIV(vramEnd, BG_MAP_SIZE) * BG_MAP_SIZE + BG_MAP_SIZE;

        fill_tile_rect((u16 *)(slotMapArea113 + VRAM), 168, 64, 5, 7, 0, 0);

        state = FILE_SELECT_SET_DISPLAY;
        break;

    case FILE_SELECT_SET_DISPLAY:

        if (gSys.gbPlayer == 0)
            packed = menu_gfx_get(MENU_GFX_SAVE_PALETTES, &bgSize);
        else
            packed = menu_gfx_get(MENU_GFX_SAVE_PALETTES_GBPLAYER, &bgSize);

        CpuCopy32(packed, BG_PALETTE(0), bgSize);
        gSys.bgPalDirty = ALL_PALETTES;
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(26);
        REG_BUF_BG3CNT = ((frameMap >> 11) & 0x1F) << 8 | BGCNT_PRIORITY(2);
        REG_BUF_BG2CNT = ((slotMap >> 11) & 0x1F) << 8 | BGCNT_PRIORITY(2);

        if ((slotsUsed & 1) == 0)
        {
            dispcnt = DISPLAY_SLOT_MAP;
        }
        else if (area113Slots & 1)
        {
            REG_BUF_BG2CNT = ((slotMapArea113 >> 11) & 0x1F) << 8 | BGCNT_PRIORITY(2);
            dispcnt = DISPLAY_SLOT_MAP;
        }
        else
        {
            dispcnt = DISPLAY_BROS;
        }

        state = FILE_SELECT_MAKE_TEXT;
        break;

    case FILE_SELECT_MAKE_TEXT:
        if (step == 0)
        {
            text_system_open();
            step = 1;
            break;
        }

        script = new (0, "TMEV", 0) MenuScript(7, "TMEV");
        script->parent = this;
        gMemFill(0, BG_TILES(2, 0), TILE_SIZE_4BPP);
        tileHeap = script->init_text(0, 15, VRAM + 2 * BG_CHAR_SIZE, 600 * TILE_SIZE_4BPP, textMap, 0,
                                     896 * TILE_SIZE_4BPP, 15, 1);
        redraw = SAVE_ALLOC_TEXT;
        draw_texts();

        step = 0;
        state = FILE_SELECT_WAIT_UNPACK;
        break;

    case FILE_SELECT_WAIT_UNPACK:
        if (gUnpackQueueCount != 0)
            break;

        state = FILE_SELECT_FADE_IN;
        redraw = SAVE_REDRAW_TEXT;
        break;

    case FILE_SELECT_FADE_IN:
        if (fading != 1)
            fade_in();
        state = FILE_SELECT_WAIT_FADE_IN;
        break;

    case FILE_SELECT_WAIT_FADE_IN:
        if (is_fading())
            break;
        state = FILE_SELECT_CHOOSE;
        break;

    case FILE_SELECT_CHOOSE:
        if (action != SAVE_ACTION_NONE)
        {
            if (timer == 0)
                gSys.soundOn = 1;

            if (++timer > 20)
            {
                music_resume_players(songMask, songs, FULL_VOLUME);
                action = SAVE_ACTION_NONE;
                timer = 0;
            }
        }

        result = input();
        if (result == 1)
            state = FILE_SELECT_WRITE;
        else if (result == 2)
            state = FILE_SELECT_FADE_OUT;
        break;

    case FILE_SELECT_WRITE:
        if (timer == TIMER_WRITES)
        {
            nextBlock = save_slot_write_blocks(nextBlock, 8);
            if (nextBlock == SAVE_BLOCK_FAILED)
            {
                if (action == SAVE_ACTION_ERASE)
                {
                    for (i = 0; i < 2; i++)
                        sprite_delete(heroSprites[slot * 2 + i]);
                }

                if (action == SAVE_ACTION_COPY)
                {
                    gSaveSlotCtl.bits.slot = freeSlots[choice - 1];
                    slot = freeSlots[choice - 1];
                    save_slot_update(SAVE_SLOT_ERASE);
                }

                gSaveSlotCtl.bits.slot = 0;
                slotsUsed = save->slotsUsed;
                save->slots[slot].index = SAVE_SLOT_BROKEN;

                row = SAVE_ROW_SLOTS;
                choice = 0;
                redraw = SAVE_REDRAW_TEXT;
                load_infos();
                dispcnt = DISPLAY_SLOT_MAP;
                REG_BUF_DISPCNT = DISPLAY_SLOT_MAP;

                sound_driver_init();
                gSys.maySleep = 1;
                gSys.resetCombo = 1;
                action = SAVE_ACTION_NONE;
                timer = 0;

                state = FILE_SELECT_FAILED;
                break;
            }

            if (nextBlock != (gSaveSlotCtl.bits.slot + 1) * SAVE_SLOT_BLOCKS + 2)
                break;

            if (action == SAVE_ACTION_ERASE)
            {
                for (i = 0; i < 2; i++)
                    sprite_delete(heroSprites[slot * 2 + i]);

                gSaveSlotCtl.bits.slot = 0;
                slotsUsed = save->slotsUsed;
                row = SAVE_ROW_SLOTS;
                choice = 0;
                sprite_turn_on(cursor);
                cursor->x = slot * 32 + 32;
                cursor->y = 22;

                redraw = SAVE_REDRAW_TEXT;
                load_infos();

                REG_BUF_BG2CNT = ((slotMap >> 11) & 0x1F) << 8 | BGCNT_PRIORITY(2);
                dispcnt = DISPLAY_SLOT_MAP;
                REG_BUF_DISPCNT = DISPLAY_SLOT_MAP;

                sound_driver_init();
                gSys.maySleep = 1;
                gSys.resetCombo = 1;
                action = SAVE_ACTION_LEAVE;
                timer = 0;
            }
            else if (action == SAVE_ACTION_COPY)
            {
                CpuCopy32(&infos[slot], &infos[freeSlots[choice - 1]], sizeof(infos[0]));

                for (i = 0; i < 2; i++)
                {
                    if (infos[freeSlots[choice - 1]].sprites[i].spriteId != 0 &&
                        (infos[freeSlots[choice - 1]].bros == 2 || infos[freeSlots[choice - 1]].bros == i))
                    {
                        heroSprites[freeSlots[choice - 1] * 2 + i] = sprite_new(
                            0, infos[freeSlots[choice - 1]].sprites[i].spriteId, 1, -1, -1, -1, -1);
                        sprite_set_anim(heroSprites[freeSlots[choice - 1] * 2 + i],
                                        infos[freeSlots[choice - 1]].sprites[i].anim, -1, NULL, 0);
                        sprite_set_anim(heroSprites[freeSlots[choice - 1] * 2 + i],
                                        infos[freeSlots[choice - 1]].sprites[i].anim,
                                        infos[freeSlots[choice - 1]].sprites[i].frame, NULL, 0);

                        sprite_turn_on(heroSprites[freeSlots[choice - 1] * 2 + i]);
                        heroSprites[freeSlots[choice - 1] * 2 + i]->x = 188 - i * 40;
                        heroSprites[freeSlots[choice - 1] * 2 + i]->y = HERO_SPRITE_Y_HIDDEN;
                        heroSprites[freeSlots[choice - 1] * 2 + i]->hold = 1;
                        heroSprites[freeSlots[choice - 1] * 2 + i]->endMode = ANIM_HOLD_LAST;
                    }
                    else
                    {
                        obj_palettes_load(5, PALETTES_MENU_BROS, 0, 0, 0, &palMask, -1);
                        heroSprites[freeSlots[choice - 1] * 2 + i] =
                            sprite_new(5, SPRITE_MISSING_BRO, 1, -1, -1, -1, -1);
                        sprite_set_anim(heroSprites[freeSlots[choice - 1] * 2 + i], i, -1, NULL, 0);

                        sprite_turn_on(heroSprites[freeSlots[choice - 1] * 2 + i]);
                        heroSprites[freeSlots[choice - 1] * 2 + i]->x = 188 - i * 40;
                        heroSprites[freeSlots[choice - 1] * 2 + i]->y = HERO_SPRITE_Y_HIDDEN;
                    }

                    heroSprites[freeSlots[choice - 1] * 2 + i]->depth = MENU_SPRITE_DEPTH;

                    heroSprites[freeSlots[choice - 1] * 2 + i]->prio0 = 3;
                    heroSprites[freeSlots[choice - 1] * 2 + i]->prio1 = 3;
                    heroSprites[freeSlots[choice - 1] * 2 + i]->prio2 = 3;
                    heroSprites[freeSlots[choice - 1] * 2 + i]->prio3 = 3;

                    heroSprites[freeSlots[choice - 1] * 2 + i]->affineSlot = 0;
                    heroSprites[freeSlots[choice - 1] * 2 + i]->callAlways = 0;
                    heroSprites[freeSlots[choice - 1] * 2 + i]->unpackNow = 0;
                }

                gSaveSlotCtl.bits.slot = 0;
                slotsUsed = save->slotsUsed;
                row = SAVE_ROW_SLOTS;
                choice = 0;

                sprite_turn_on(cursor);
                cursor->x = slot * 32 + 32;
                cursor->y = 22;

                redraw = SAVE_REDRAW_TEXT;
                load_infos();

                sound_driver_init();
                gSys.maySleep = 1;
                gSys.resetCombo = 1;
                action = SAVE_ACTION_LEAVE;
                timer = 0;
            }
            else
            {
                break;
            }

            state = FILE_SELECT_CHOOSE;
            break;
        }

        if (++timer > 42)
        {
            if (action == SAVE_ACTION_ERASE)
            {
                timer |= TIMER_WRITES;
                gSaveSlotCtl.bits.slot = slot;
                save_slot_update(SAVE_SLOT_ERASE);
                nextBlock = 0;
                sound_dma_reset();
            }
            else if (action == SAVE_ACTION_COPY)
            {
                timer |= TIMER_WRITES;
                gSaveSlotCtl.bits.slot = freeSlots[choice - 1];
                CpuCopy16(&save->slots[slot].data, &save->slots[freeSlots[choice - 1]].data,
                          sizeof(struct SaveData));
                save_slot_update(SAVE_SLOT_REFRESH);
                nextBlock = 0;
                sound_dma_reset();
            }

            gSys.soundOn = 0;
        }
        break;

    case FILE_SELECT_FAILED:
        if (action == SAVE_ACTION_NONE)
        {
            action = SAVE_ACTION_LEAVE;
            gSys.soundOn = 1;
        }
        else if (timer == 20)
        {
            music_resume_players(songMask, songs, FULL_VOLUME);
        }

        if (++timer <= 180)
            break;
        if (!(keys->pressed & (A_BUTTON | B_BUTTON)))
            break;

        nextBlock = 0;
        timer = 0;
        action = SAVE_ACTION_NONE;
        redraw = SAVE_REDRAW_TEXT;
        sprite_turn_on(cursor);
        cursor->x = slot * 32 + 32;
        cursor->y = 22;

        state = FILE_SELECT_CHOOSE;
        break;

    case FILE_SELECT_FADE_OUT:
        if (action != SAVE_ACTION_NONE)
            fade_out(FADE_WHITE);
        else
            fade_out(0);

        state = FILE_SELECT_CLOSE;
        break;

    case FILE_SELECT_CLOSE:

        if (is_fading())
            break;

        gMemFill(0, boxTiles, TEXT_BOX_SIZE);
        tileHeap->release(boxTiles - script->text->state->bufferOffset);
        gMemFill(0, textMap, BG_MAP_SIZE);
        BG_PALETTE(0)[0] = 0;
        gSys.bgPalDirty = 1;
        keys->delay = savedKeyDelay;
        keys->interval = savedKeyInterval;
        text_system_close();
        gUnpackTask = unpack_queue_run;

        if (action != SAVE_ACTION_NONE)
        {
            delete this;
            session_free();
            new (0, "OPEN", 0) TitleScreen(8, "OPEN", TITLE_MENU_PLAY + 1);
            break;
        }

        if (slotsUsed & (1 << slot))
        {
            gSaveSlotCtl.bits.slot = slot;
            gSaveSlotCtl.bits.fromSave = 1;
            delete this;

            save_slot_load_vars();
            party_load();
            start_play_time(save->slots[gSaveSlotCtl.bits.slot].data.playTime);
            field_start(1);
            break;
        }

        gSaveSlotCtl.bits.slot = slot;
        gSaveSlotCtl.bits.fromSave = 0;
        DmaFill32(3, 0, &save->slots[slot].data, sizeof(struct SaveData));
        delete this;

        party_load();
        party_init();
        field_start(0);
        break;
    }
}

/* The keys, while the slots or the menu of a slot are shown. Returns 1 when a slot is to be erased or copied,
 * 2 when the screen is to be left (action says how). */
u8 FileSelect::input()
{
    s8 *sel;
    s32 rowVal;
    s32 i;
    s32 selecting;

    if (noFreeSlotTimer != 0)
    {
        if (++noFreeSlotTimer > 180)
        {
            if ((keys->pressed & (A_BUTTON | B_BUTTON)) != 0)
            {
                noFreeSlotTimer = 0;
                redraw = SAVE_REDRAW_TEXT;
                sprite_turn_on(cursor);
            }
            else if (noFreeSlotTimer > 300)
            {
                noFreeSlotTimer = 0;
                redraw = SAVE_REDRAW_TEXT;
                sprite_turn_on(cursor);
            }
        }

        return 0;
    }

    if (step != 0)
    {
        if (((slotsUsed >> slot) & 1) == 0)
        {
            REG_BUF_BG2CNT = (slotMap >> 11) << 8 | BGCNT_PRIORITY(2);
            dispcnt = DISPLAY_SLOT_MAP;
        }
        else if (((area113Slots >> slot) & 1) != 0)
        {
            REG_BUF_BG2CNT = (slotMapArea113 >> 11) << 8 | BGCNT_PRIORITY(2);
            dispcnt = DISPLAY_SLOT_MAP;
        }
        else
        {
            dispcnt = DISPLAY_BROS;
        }

        REG_BUF_DISPCNT = dispcnt;
        redraw = SAVE_REDRAW_TEXT;
        step = 0;
        return 0;
    }

    if ((keys->pressed & A_BUTTON) != 0)
    {
        if (row != SAVE_ROW_SLOTS)
        {
            if (choice != 0)
            {
                if (choice & SAVE_ASK_ERASE)
                {
                    if ((choice & SAVE_ANSWER) != 0)
                    {
                        play_sound(SE_MENU_CONFIRM, -1);
                        redraw = SAVE_REDRAW_TEXT;
                        choice = SAVE_ASK_ERASE_AGAIN;
                        cursor->x = 46;
                        cursor->y = 96;
                    }
                    else
                    {
                        play_sound(SE_MENU_BACK, -1);
                        choice = 0;
                        cursor->x = 34;
                        cursor->y = (row - 1) * 12 + 40;

                        redraw = SAVE_REDRAW_TEXT;
                    }
                }
                else if (choice & SAVE_ASK_ERASE_AGAIN)
                {
                    if (choice == (SAVE_ASK_ERASE_AGAIN | 1))
                    {
                        songMask = music_fade_out_players(songs, 30);
                        action = SAVE_ACTION_ERASE;
                        redraw = SAVE_REDRAW_TEXT;
                        timer = 0;
                        play_sound(SE_MENU_CONFIRM, -1);
                        sprite_turn_off(cursor);

                        gSys.maySleep = 0;
                        gSys.resetCombo = 0;
                        return 1;
                    }
                    else
                    {
                        play_sound(SE_MENU_BACK, -1);
                        choice = 0;
                        cursor->x = 34;
                        cursor->y = (row - 1) * 12 + 40;

                        redraw = SAVE_REDRAW_TEXT;
                    }
                }
                else
                {
                    songMask = music_fade_out_players(songs, 30);
                    action = SAVE_ACTION_COPY;
                    redraw = SAVE_REDRAW_TEXT;
                    timer = 0;
                    play_sound(SE_MENU_CONFIRM, -1);
                    sprite_turn_off(cursor);

                    gSys.maySleep = 0;
                    gSys.resetCombo = 0;
                    return 1;
                }
            }
            else
            {
                rowVal = row;
                switch (rowVal - 1)
                {
                case SAVE_ROW_PLAY - 1:
                    play_sound(SE_MENU_CONFIRM, -1);
                    return 2;

                case SAVE_ROW_COPY - 1:
                    if (freeCount == 0)
                    {
                        noFreeSlotTimer = 1;
                        sprite_turn_off(cursor);
                    }
                    else
                    {
                        play_sound(SE_MENU_CONFIRM, -1);
                        choice = 1;
                        cursor->x = freeSlots[rowVal - 2] * 32 + 32;
                        cursor->y = 22;
                        /* [0] */
                    }

                    redraw = SAVE_REDRAW_TEXT;
                    break;

                case SAVE_ROW_ERASE - 1:
                    play_sound(SE_MENU_CONFIRM, -1);
                    redraw = SAVE_REDRAW_TEXT;
                    choice = SAVE_ASK_ERASE;
                    cursor->x = 46;
                    cursor->y = 96;

                    break;

                case SAVE_ROW_BACK - 1:
                    play_sound(SE_MENU_BACK, -1);
                    cursor->x = slot * 32 + 32;
                    cursor->y = 22;

                    row = SAVE_ROW_SLOTS;
                    redraw = SAVE_REDRAW_TEXT;
                    break;
                }
            }
        }
        else
        {
            play_sound(SE_MENU_CONFIRM, -1);
            redraw = SAVE_REDRAW_TEXT;
            row = SAVE_ROW_PLAY;
            cursor->x = 34;
            cursor->y = (row - 1) * 12 + 40;
        }
    }
    else if ((keys->pressed & B_BUTTON) != 0)
    {
        if (row != SAVE_ROW_SLOTS)
        {
            play_sound(SE_MENU_BACK, -1);

            if (choice != 0)
            {
                choice = 0;
                cursor->x = 34;
                cursor->y = (row - 1) * 12 + 40;
            }
            else
            {
                row = SAVE_ROW_SLOTS;
                cursor->x = slot * 32 + 32;
                cursor->y = 22;
            }

            redraw = SAVE_REDRAW_TEXT;
        }
        else
        {
            play_sound(SE_MENU_BACK, -1);
            action = SAVE_ACTION_LEAVE;
            return 2;
        }
    }
    else
    {
        selecting = choice & (SAVE_ASK_ERASE | SAVE_ASK_ERASE_AGAIN);
        sel = &choice;

        if (selecting != 0)
        {
            if ((keys->pressed & DPAD_DOWN) != 0)
            {
                if ((choice & SAVE_ANSWER) != 0)
                    choice &= ~SAVE_ANSWER;
                else
                    choice = (choice & ~SAVE_ANSWER) + 1;

                play_sound(SE_MENU_MOVE, -1);
                cursor->x = 46;
                cursor->y = 96 - (*sel & SAVE_ANSWER) * 13;
            }
            else if ((keys->pressed & DPAD_UP) != 0)
            {
                if ((choice & SAVE_ANSWER) != 0)
                    choice &= ~SAVE_ANSWER;
                else
                    choice = (choice & ~SAVE_ANSWER) + 1;

                play_sound(SE_MENU_MOVE, -1);
                cursor->x = 46;
                cursor->y = 96 - (*sel & SAVE_ANSWER) * 13;
            }
        }
        else if ((keys->fired & DPAD_LEFT) != 0)
        {
            if (row == SAVE_ROW_SLOTS)
            {
                play_sound(SE_MENU_MOVE, -1);

                if (((slotsUsed >> slot) & 1) != 0)
                {
                    heroSprites[slot * 2]->y = HERO_SPRITE_Y_HIDDEN;
                    heroSprites[slot * 2 + 1]->y = HERO_SPRITE_Y_HIDDEN;
                }

                if (--slot < 0)
                    slot = 2;
                if (((slotsUsed >> slot) & 1) != 0)
                {
                    heroSprites[slot * 2]->y = HERO_SPRITE_Y;
                    heroSprites[slot * 2 + 1]->y = HERO_SPRITE_Y;
                }

                cursor->x = slot * 32 + 32;
                cursor->y = 22;

                step = 1;
            }
            else if (choice != 0)
            {
                if (freeCount == 2)
                    play_sound(SE_MENU_MOVE, -1);
                if (--choice <= 0)
                    choice = freeCount;
                cursor->x = freeSlots[choice - 1] * 32 + 32;
                cursor->y = 22;
            }
        }
        else if ((keys->fired & DPAD_RIGHT) != 0)
        {
            if (row == SAVE_ROW_SLOTS)
            {
                play_sound(SE_MENU_MOVE, -1);

                if (((slotsUsed >> slot) & 1) != 0)
                {
                    heroSprites[slot * 2]->y = HERO_SPRITE_Y_HIDDEN;
                    heroSprites[slot * 2 + 1]->y = HERO_SPRITE_Y_HIDDEN;
                }

                if (++slot > 2)
                    slot = 0;
                if (((slotsUsed >> slot) & 1) != 0)
                {
                    for (i = 0; i < 2; i++)
                    {
                        heroSprites[slot * 2]->y = HERO_SPRITE_Y;
                        heroSprites[slot * 2 + 1]->y = HERO_SPRITE_Y;
                    }
                }

                cursor->x = slot * 32 + 32;
                cursor->y = 22;

                step = 1;
            }
            else if (choice != 0)
            {
                if (freeCount == 2)
                    play_sound(SE_MENU_MOVE, -1);
                if (++choice >= freeCount + 1)
                    choice = 1;
                cursor->x = freeSlots[choice - 1] * 32 + 32;
                cursor->y = 22;
            }
        }
        else if ((keys->fired & DPAD_UP) != 0)
        {
            if (row != SAVE_ROW_SLOTS && choice == 0)
            {
                play_sound(SE_MENU_MOVE, -1);

                if (((slotsUsed >> slot) & 1) != 0)
                {
                    if (--row <= SAVE_ROW_SLOTS)
                        row = SAVE_ROW_BACK;
                }
                else if (row == SAVE_ROW_PLAY)
                {
                    row = SAVE_ROW_BACK;
                }
                else
                {
                    row = SAVE_ROW_PLAY;
                }

                cursor->x = 34;
                cursor->y = (row - 1) * 12 + 40;
            }
        }
        else if ((keys->fired & DPAD_DOWN) != 0)
        {
            if (row != SAVE_ROW_SLOTS && choice == 0)
            {
                play_sound(SE_MENU_MOVE, -1);

                if (((slotsUsed >> slot) & 1) != 0)
                {
                    if (++row > SAVE_ROW_BACK)
                        row = SAVE_ROW_PLAY;
                }
                else if (row == SAVE_ROW_BACK)
                {
                    row = SAVE_ROW_PLAY;
                }
                else
                {
                    row = SAVE_ROW_BACK;
                }

                cursor->x = 34;
                cursor->y = (row - 1) * 12 + 40;
            }
        }
    }

    return 0;
}

/* Makes the sprites in three steps: the cursor, the cover (one part per frame), the bros of the slots. */
void FileSelect::make_sprites()
{
    s32 coverX[4] = { 112, 232, 88, 224 };
    s32 coverY[4] = { 104, 136, 104, 80 };
    s32 k;

    if (step == 0)
    {
        obj_palettes_load(5, PALETTES_SAVE_MENU, 0, 0, 0, &palMask, -1);
        cursor = sprite_new(5, SPRITE_SAVE_MENU, 0, -1, -1, -1, -1);
        sprite_set_anim(cursor, SAVE_ANIM_CURSOR, -1, NULL, 0);
        sprite_turn_on(cursor);
        cursor->x = slot * 32 + 32;
        cursor->y = 22;

        cursor->depth = MENU_SPRITE_DEPTH;

        cursor->prio0 = 0;
        cursor->prio1 = 0;
        cursor->prio2 = 0;
        cursor->prio3 = 0;

        cursor->affineSlot = 0;
        cursor->callAlways = 0;
        cursor->unpackNow = 0;

        step = 1;
    }
    else if (step == 1)
    {
        cover[timer] = sprite_new(5, SPRITE_SAVE_MENU, 0, -1, -1, -1, -1);
        sprite_set_anim(cover[timer], SAVE_ANIM_COVER + 1 + timer, -1, NULL, 0);
        sprite_turn_on(cover[timer]);

        cover[timer]->x = coverX[timer];
        cover[timer]->y = coverY[timer];
        cover[timer]->depth = MENU_SPRITE_DEPTH;

        cover[timer]->prio0 = 1;
        cover[timer]->prio1 = 1;
        cover[timer]->prio2 = 1;
        cover[timer]->prio3 = 1;

        cover[timer]->affineSlot = 0;
        cover[timer]->callAlways = 0;
        cover[timer]->unpackNow = 0;

        cover[timer]->hold = 1;
        cover[timer]->endMode = ANIM_HOLD_LAST;

        if (++timer == 4)
            step = 2;
    }
    else
    {
        s32 i;

        for (i = 0; i < 3; i++)
        {
            for (k = 0; k < 2; k++)
            {
                if (infos[i].sprites[k].spriteId != 0 && (infos[i].bros == 2 || infos[i].bros == k))
                {
                    heroSprites[i * 2 + k] = sprite_new(0, infos[i].sprites[k].spriteId, 1, -1, -1, -1, -1);
                    sprite_set_anim(heroSprites[i * 2 + k], infos[i].sprites[k].anim, -1, NULL, 0);
                    sprite_set_anim(heroSprites[i * 2 + k], infos[i].sprites[k].anim,
                                    infos[i].sprites[k].frame, NULL, 0);

                    sprite_turn_on(heroSprites[i * 2 + k]);

                    heroSprites[i * 2 + k]->x = 188 - k * 40;
                    heroSprites[i * 2 + k]->y = (i != 0) ? HERO_SPRITE_Y_HIDDEN : HERO_SPRITE_Y;
                    heroSprites[i * 2 + k]->depth = MENU_SPRITE_DEPTH;

                    heroSprites[i * 2 + k]->prio0 = 3;
                    heroSprites[i * 2 + k]->prio1 = 3;
                    heroSprites[i * 2 + k]->prio2 = 3;
                    heroSprites[i * 2 + k]->prio3 = 3;

                    heroSprites[i * 2 + k]->affineSlot = 0;
                    heroSprites[i * 2 + k]->callAlways = 0;
                    heroSprites[i * 2 + k]->unpackNow = 0;

                    heroSprites[i * 2 + k]->hold = 1;
                    heroSprites[i * 2 + k]->endMode = ANIM_HOLD_LAST;
                }
                else
                {
                    if (((slotsUsed >> i) & 1) == 1)
                    {
                        obj_palettes_load(5, PALETTES_MENU_BROS, 0, 0, 0, &palMask, -1);
                        heroSprites[i * 2 + k] = sprite_new(5, SPRITE_MISSING_BRO, 1, -1, -1, -1, -1);
                        sprite_set_anim(heroSprites[i * 2 + k], k, -1, NULL, 0);

                        sprite_turn_on(heroSprites[i * 2 + k]);

                        heroSprites[i * 2 + k]->x = 188 - k * 40;
                        heroSprites[i * 2 + k]->y = (i != 0) ? HERO_SPRITE_Y_HIDDEN : HERO_SPRITE_Y;
                        heroSprites[i * 2 + k]->depth = MENU_SPRITE_DEPTH;

                        heroSprites[i * 2 + k]->prio0 = 3;
                        heroSprites[i * 2 + k]->prio1 = 3;
                        heroSprites[i * 2 + k]->prio2 = 3;
                        heroSprites[i * 2 + k]->prio3 = 3;

                        heroSprites[i * 2 + k]->affineSlot = 0;
                        heroSprites[i * 2 + k]->callAlways = 0;
                        heroSprites[i * 2 + k]->unpackNow = 0;
                    }
                    else
                    {
                        heroSprites[i * 2 + k] = NULL;
                    }
                }
            }
        }

        sprites_step_anims();
        sprites_draw();
        gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
        step = 0;
        timer = 0;
    }
}

/* Draws the selected slot's coins, play time and bros' faces, and the tabs of the three slots; the selected
 * one is higher. */
u16 *FileSelect::draw_tabs(u16 *oam)
{
    u32 rowY;
    unsigned tile;
    s32 i;
    s32 shape;
    s32 y;

    oam = draw_coins_and_time(oam, infos[slot].hours, infos[slot].minutes, infos[slot].coins);
    oam = draw_file_portraits(oam, infos[slot].sprites[0].otherFace, infos[slot].sprites[1].otherFace);
    for (i = 0; i < 3; i++)
    {
        y = 8;
        rowY = 13;
        tile = 82;
        shape = OAM_SHAPE_WIDE;

        if (slot == i)
        {
            y = 0;
            rowY = 6;
            tile = 66;
            shape = OAM_SHAPE_SQUARE;
        }

        if (((slotsUsed >> i) & 1) == 0)
        {
            oam = draw_sprite(oam, i * 32 + 24, y, 0, shape, 2, tile + 32, 2, 3, 0, 0);
        }
        else
        {
            oam = draw_sprite(oam, i * 32 + 32, rowY, 0, OAM_SHAPE_WIDE, 0, 146 + i * 2, 2, 3, 0, 0);
            oam = draw_sprite(oam, i * 32 + 24, y, 0, shape, 2, tile + 56, 2, 3, 0, 0);
        }
    }

    return oam;
}

/* Redraws, frees or allocates the two texts, as redraw says. */
void FileSelect::draw_texts()
{
    u32 mode = redraw;
    struct FileSelectTexts *texts;
    u8 idx;

    if (mode == SAVE_REDRAW_TEXT)
    {
        texts = gFileSelectTexts[gSys.lang];
        gMemFill(0, boxTiles, TEXT_BOX_SIZE);
        if (action >= SAVE_ACTION_COPY)
        {
            idx = ((action & mode) << 2) + SAVE_TEXT_COPYING; /* or SAVE_TEXT_ERASING */

            text_printer_setup(&boxPrinter, boxTiles, TEXT_BOX_WIDTH, 0, 0, 0, 0, 2, 5, 4);
            text_set_string(&boxPrinter, 0, 4, texts->text[idx]);

            u32 i;
            for (i = 0; texts->text[idx][i] != 0 || texts->text[idx][i - 1] == TEXT_COMMAND; i++)
                text_print_char(&boxPrinter);
        }
        else if (noFreeSlotTimer != 0)
        {
            text_printer_setup(&boxPrinter, boxTiles, TEXT_BOX_WIDTH, 0, 0, 0, 0, 2, 9, 4);
            text_set_string(&boxPrinter, 0, 4, texts->text[SAVE_TEXT_NO_FREE_SLOT]);

            u32 i;
            for (i = 0; texts->text[SAVE_TEXT_NO_FREE_SLOT][i] != 0 ||
                        texts->text[SAVE_TEXT_NO_FREE_SLOT][i - 1] == TEXT_COMMAND;
                 i++)
                text_print_char(&boxPrinter);
        }
        else if (nextBlock == SAVE_BLOCK_FAILED)
        {
            struct SaveMenuTexts *menuTexts = gSaveMenuTexts[gSys.lang];
            u32 i;

            text_printer_setup(&boxPrinter, boxTiles, TEXT_BOX_WIDTH, 0, 0, 0, 0, 2, 9, 4);
            text_set_string(&boxPrinter, 0, 11, menuTexts->text[SAVE_MENU_TEXT_FAILED]);

            /* BUG: the end is looked for in the other table */
            for (i = 0; texts->text[SAVE_TEXT_COPYING][i] != 0 ||
                        menuTexts->text[SAVE_MENU_TEXT_FAILED][i - 1] == TEXT_COMMAND;
                 i++)
            {
                text_print_char(&boxPrinter);
            }
        }
        else
        {
            if (choice & SAVE_ASK_ERASE_AGAIN)
            {
                text_printer_setup(&boxPrinter, boxTiles, TEXT_BOX_WIDTH, 0, 0, 0, 0, 2, 9, 4);
                text_set_string(&boxPrinter, 0, 4, texts->text[SAVE_TEXT_ERASE_AGAIN]);

                u32 i;
                for (i = 0; texts->text[SAVE_TEXT_ERASE_AGAIN][i] != 0 ||
                            texts->text[SAVE_TEXT_ERASE_AGAIN][i - 1] == TEXT_COMMAND;
                     i++)
                    text_print_char(&boxPrinter);

                draw_text(boxTiles, TEXT_BOX_WIDTH, 12, 48, texts->text[SAVE_TEXT_YES], TEXT_ON_BOX);
                draw_text(boxTiles, TEXT_BOX_WIDTH, 12, 60, texts->text[SAVE_TEXT_NO], TEXT_ON_BOX);
            }
            else if (choice & SAVE_ASK_ERASE)
            {
                text_printer_setup(&boxPrinter, boxTiles, TEXT_BOX_WIDTH, 0, 0, 0, 0, 2, 5, 4);
                text_set_string(&boxPrinter, 0, 4, texts->text[SAVE_TEXT_ERASE]);

                u32 i;
                for (i = 0; texts->text[SAVE_TEXT_ERASE][i] != 0 ||
                            texts->text[SAVE_TEXT_ERASE][i - 1] == TEXT_COMMAND;
                     i++)
                    text_print_char(&boxPrinter);

                draw_text(boxTiles, TEXT_BOX_WIDTH, 12, 48, texts->text[SAVE_TEXT_YES], TEXT_ON_BOX);
                draw_text(boxTiles, TEXT_BOX_WIDTH, 12, 60, texts->text[SAVE_TEXT_NO], TEXT_ON_BOX);
            }
            else if (choice != 0)
            {
                text_printer_setup(&boxPrinter, boxTiles, TEXT_BOX_WIDTH, 0, 0, 0, 0, 2, 5, 4);
                text_set_string(&boxPrinter, 0, 4, texts->text[SAVE_TEXT_COPY_TO]);

                u32 i;
                for (i = 0; texts->text[SAVE_TEXT_COPY_TO][i] != 0 ||
                            texts->text[SAVE_TEXT_COPY_TO][i - 1] == TEXT_COMMAND;
                     i++)
                    text_print_char(&boxPrinter);
            }
            else
            {
                s32 row;

                for (row = 0; row <= 3; row++)
                {
                    if (((slotsUsed >> slot) & 1) != 0 || row == 0 || row == 3)
                    {
                        draw_text(boxTiles, TEXT_BOX_WIDTH, 0, row * 12 + 4,
                                  texts->text[SAVE_TEXT_ROWS + row], TEXT_ON_BOX);
                    }
                }
            }
        }

        dma_copy_or_queue(boxTiles, boxTiles - script->text->state->bufferOffset, TEXT_BOX_SIZE, 32,
                          DMA_NEXT_VBLANK);
        gMemFill(0, areaTiles, AREA_NAME_SIZE);
        if (infos[slot].area == NO_AREA)
        {
            struct SaveMenuTexts *menuTexts = gSaveMenuTexts[gSys.lang];

            text_printer_setup(&areaPrinter, areaTiles, AREA_NAME_WIDTH, 0, 0, 0, 0, 2, 11, 4);
            text_set_string(&areaPrinter, 0, 8, menuTexts->text[SAVE_MENU_TEXT_NO_SAVE]);

            /* prints a text in one line: line breaks (FF 00) are left out */
            do
            {
                if (areaPrinter.text[0] == TEXT_COMMAND && areaPrinter.text[1] == 0)
                    areaPrinter.text += 2;
            } while (text_print_char(&areaPrinter) != 0);
        }
        else if ((slotsUsed >> slot) & 1)
        {
            text_printer_setup(&areaPrinter, areaTiles, AREA_NAME_WIDTH, 0, 0, 0, 0, 2, 11, 4);
            text_set_string(&areaPrinter, 0, 8, room_area_name(infos[slot].area));

            /* prints a text in one line: line breaks (FF 00) are left out */
            do
            {
                if (areaPrinter.text[0] == TEXT_COMMAND && areaPrinter.text[1] == 0)
                    areaPrinter.text += 2;
            } while (text_print_char(&areaPrinter) != 0);
        }

        dma_copy_or_queue(areaTiles, areaTiles - script->text->state->bufferOffset, AREA_NAME_SIZE, 32,
                          DMA_NEXT_VBLANK);
    }
    else if (mode == SAVE_FREE_TEXT)
    {
        gMemFill(0, boxTiles, TEXT_BOX_SIZE);
        tileHeap->release(boxTiles - script->text->state->bufferOffset);

        gMemFill(0, areaTiles, AREA_NAME_SIZE);
        tileHeap->release(areaTiles - script->text->state->bufferOffset);
        gMemFill(0, textMap, BG_MAP_SIZE);
    }
    else if (mode == SAVE_ALLOC_TEXT)
    {
        boxTiles = tileHeap->alloc(TEXT_BOX_SIZE) + script->text->state->bufferOffset;
        gMemFill(0, boxTiles, TEXT_BOX_SIZE);
        fill_tile_rect(textMap, 32, 32, TEXT_BOX_WIDTH, TEXT_BOX_HEIGHT,
                       vram_tile_index(boxTiles - script->text->state->bufferOffset) | TILEMAP_PALETTE(14),
                       1);

        areaTiles = tileHeap->alloc(AREA_NAME_SIZE) + script->text->state->bufferOffset;
        gMemFill(0, areaTiles, AREA_NAME_SIZE);
        fill_tile_rect(textMap, 32, 120, AREA_NAME_WIDTH, AREA_NAME_HEIGHT,
                       vram_tile_index(areaTiles - script->text->state->bufferOffset) | TILEMAP_PALETTE(14),
                       1);
    }

    redraw = 0;
    MEM_COPY(textMap, BG_MAP(26), BG_MAP_SIZE);
}

/* Collects what the slots show and which of them are free. */
void FileSelect::load_infos()
{
    s32 k;

    freeCount = 0;
    area113Slots = 0;

    for (k = 0; k <= 2; k++)
    {
        s32 visible = (slotsUsed >> k) & 1;

        if (visible == 0)
        {
            freeSlots[freeCount] = k;
            freeCount++;
            CpuFill16(0, &infos[k], sizeof(infos[0]));
            infos[k].minutes = 0;

            if (save->slots[k].index == SAVE_SLOT_BROKEN)
                infos[k].area = NO_AREA;
        }
        else
        {
            save_slot_get_info(&infos[k], k);
            if (infos[k].area == ROOM_MARIO_ALONE)
                area113Slots |= 1 << k;
        }
    }
}

/* Draws the levels of the bros in the selected slot (not called; FileSelectDrawTask::run has the same
 * lines). */
u16 *FileSelect::draw_levels(u16 *oam)
{
    return draw_file_levels(oam, infos[slot].level[0], infos[slot].level[1], area113Slots & (1 << slot));
}

/* The draw task of the screen: the texts if they changed, the levels of the selected slot, the sprites and
 * the tabs. */
void FileSelectDrawTask::run()
{
    u16 *oam = gSys.oamCur;
    struct FileSelect *menu = (struct FileSelect *)parent;

    if (menu->state > FILE_SELECT_INIT_SPRITES)
    {
        if (menu->redraw != 0)
            menu->draw_texts();

        if (menu->slotsUsed & (1 << menu->slot))
            oam = menu->draw_levels(oam);

        sprites_step_anims();
        sprites_draw();
        gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
        oam = gWriteOamNodes(gObjLists.oamNodes, oam);

        oam = menu->draw_tabs(oam);
        gSys.oamCur = oam;
    }
}

/* Shows the screen and starts its music. */
void FileSelect::fade_in()
{
    gSys.palMask = -1;
    fader->fade_start(PALETTE_FADE_IN, fadeColor, 16, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
    music_play(0, SONG_FILE_SELECT, 0);
    music_set_volume(0, FULL_VOLUME, 16);
    REG_BUF_DISPCNT = dispcnt;
    fading = 1;
}

/* Fades the screen to a colour and the music to silence. */
void FileSelect::fade_out(u16 colour)
{
    fader->fade_start(PALETTE_FADE_OUT, colour, 16, ALL_PALETTES, ALL_PALETTES, NULL, NULL);
    music_set_volume(0, 0, 16);
    fading = 1;
}

/* Whether the screen still fades in or out. */
bool FileSelect::is_fading()
{
    if (fader->fade_state() == PALETTE_FADE_NONE)
    {
        fading = 0;
        return false;
    }

    return true;
}

/* Makes the task that draws the screen. */
FileSelectDrawTask::FileSelectDrawTask(u8 prio, const char *tag) : Task(prio, tag) {}
