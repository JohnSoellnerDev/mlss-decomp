/* The options menu with its pages, the box that pops up over a screen, the screen that erases all saved data
 * and the one that says saving failed. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "menu/format_screen.h"
#include "menu/logos.h"
#include "menu/menu_sprites.h"
#include "menu/options_menu.h"
#include "menu/title_screen.h"
#include "minigame/tile_ring.h"
#include "struct/io_shadow.h"
#include "struct/save_file.h"
#include "struct/songs.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/text_obj.h"
#include "struct/text_printer.h"
#include "struct/title_screen.h"
#include "system/dma_queue.h"
#include "system/gbplayer.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/save.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/unpack.h"
#include "text/text_printer.h"

u8 gOptionsBgTiles[] = {
#include "data/menu/options_menu/gOptionsBgTiles.inc"
};

u8 gOptionsMenuTilemap[] = {
#include "data/menu/options_menu/gOptionsMenuTilemap.inc"
};

u8 gOptionsBgPalette[] = {
#include "data/menu/options_menu/gOptionsBgPalette.inc"
};

u8 gOptionsBgPaletteGbPlayer[] = {
#include "data/menu/options_menu/gOptionsBgPaletteGbPlayer.inc"
};

u8 gOptionsObjTiles[] = {
#include "data/menu/options_menu/gOptionsObjTiles.inc"
};

u8 gOptionsObjPalette[] = {
#include "data/menu/options_menu/gOptionsObjPalette.inc"
};

u8 gOptionsObjPaletteGbPlayer[] = {
#include "data/menu/options_menu/gOptionsObjPaletteGbPlayer.inc"
};

u16 gOptionPageSizes[] = {
#include "data/menu/options_menu/gOptionPageSizes.inc"
};

u16 gOptionPageTextY[] = {
#include "data/menu/options_menu/gOptionPageTextY.inc"
};

u16 gOptionsSaveErrorSizes[] = {
#include "data/menu/options_menu/gOptionsSaveErrorSizes.inc"
};

/* x and y for each language */
u16 gOptionsSaveErrorTextPos[] = {
#include "data/menu/options_menu/gOptionsSaveErrorTextPos.inc"
};

#include "data/menu/options_menu/gOptionItemTexts_refs.inc"

/* The options menu */
u8 **gOptionItemTexts[] = {
#include "data/menu/options_menu/gOptionItemTexts.inc"
};

#include "data/menu/options_menu/gOptionPageTexts_refs.inc"

u8 **gOptionPageTexts[] = {
#include "data/menu/options_menu/gOptionPageTexts.inc"
};

u8 gOptionsLanguageX[] = {
#include "data/menu/options_menu/gOptionsLanguageX.inc"
};

u16 gOptionsOnOffTiles[] = {
#include "data/menu/options_menu/gOptionsOnOffTiles.inc"
};

u16 gOptionsTitleTiles[] = {
#include "data/menu/options_menu/gOptionsTitleTiles.inc"
};

/* The format screen */

u16 gFormatCursorX[] = {
#include "data/menu/options_menu/gFormatCursorX.inc"
};

u16 gFormatPageSizes[] = {
#include "data/menu/options_menu/gFormatPageSizes.inc"
};

u16 gFormatTextY[] = {
#include "data/menu/options_menu/gFormatTextY.inc"
};

#include "data/menu/options_menu/gFormatPageTexts_refs.inc"

/* of a page: one text per language */
u8 **gFormatPageTexts[] = {
#include "data/menu/options_menu/gFormatPageTexts.inc"
};

#define FORMAT_TEXT_SIZE 256

/* The save error screen */

u16 gSaveErrorScreenSizes[] = {
#include "data/menu/options_menu/gSaveErrorScreenSizes.inc"
};

#define KEY_LEFT_RIGHT 0x30
#define SAVE_INDEX_END 0x400

/* ==========================================================================
 * The popup windows
 * ========================================================================== */

/* Draws the frame of a popup window, w by h tiles at tile (x, y), into the tile map, copies that to VRAM and
   starts to open the window. */
static void popup_open(PopupWindow *window, u16 *map, u8 x, u8 y, u8 w, u8 h, u16 vram)
{
    /* the map starts empty, then the frame is drawn into it */
    gMemFill(0, map, BG_MAP_SIZE);
    map[y * 32 + x] = 104;
    map[y * 32 + x + w - 1] = 104 | TILEMAP_HFLIP;
    map[(y + h - 1) * 32 + x] = 104 | TILEMAP_VFLIP;
    map[(y + h - 1) * 32 + x + w - 1] = 104 | TILEMAP_HFLIP | TILEMAP_VFLIP;
    u16 *top = &map[y * 32 + x + 1];
    u16 *bottom = &map[(y + h - 1) * 32 + x + 1];

    /* the top and bottom edges */
    for (s32 i = 0; i < w - 2; i++)
    {
        *top++ = 105;
        *bottom++ = 105 | TILEMAP_VFLIP;
    }

    /* the left and right edges */
    u16 *left = &map[(y + 1) * 32 + x];
    u16 *right = &map[(y + 1) * 32 + x + w - 1];

    for (s32 j = 0; j < h - 2; j++)
    {
        *left = 106;
        *right = 106 | TILEMAP_HFLIP;
        left += 32;
        right += 32;
    }

    /* the inside of the frame is filled with one tile */
    for (s32 k = 0; k < h - 2; k++)
    {
        u16 *row = &map[(y + k + 1) * 32 + x + 1];

        for (s32 l = 0; l < w - 2; l++)
            *row++ = 107;
    }

    /* the map goes to VRAM in the next VBlank */
    dma_copy_or_queue(map, BG_VRAM + vram, BG_MAP_SIZE, 32, DMA_NEXT_VBLANK);
    window->closing = 0;
    window->step = 1;
    window->x = x * 8;
    window->y = y * 8;
    window->width = w * 8;
    window->height = h * 8;

    /* window 0 starts as a line in the middle and opens outwards */
    gBgRequestPtr->win0On = 1;
    gBgRequestPtr->win0Right = (w >> 1) + x;
    gBgRequestPtr->win0Left = (w >> 1) + x;
    gBgRequestPtr->win0Bottom = y + (h >> 1);
    gBgRequestPtr->win0Top = y + (h >> 1);

    /* What can be seen in the windows and outside of them, 1 or 0 each */
    gBgRequestPtr->in0Bg0 = 1;
    gBgRequestPtr->in0Bg1 = 1;
    gBgRequestPtr->in0Bg2 = 1;
    gBgRequestPtr->in0Bg3 = 1;
    gBgRequestPtr->in0Obj = 1;
    gBgRequestPtr->in0Eff = 0;

    /* outside the window, background 0 and 1 are hidden */
    gBgRequestPtr->outBg0 = 0;
    gBgRequestPtr->outBg1 = 0;
    gBgRequestPtr->outBg2 = 1;
    gBgRequestPtr->outBg3 = 1;
    gBgRequestPtr->outObj = 1;
    gBgRequestPtr->outEff = 0;
    REG_BUF_DISPCNT |= DISPCNT_BG1_ON;
}

/* One frame of a popup window that opens or closes: window 0 shows it from its middle outwards, step/8 of it.
   Once it is open the whole screen shows again; once it is closed the frame's background is off. */
static void popup_step(PopupWindow *win)
{
    if (win->step == 0)
        return;

    /* the box is centered, and its half width grows with the step */
    u8 halfWidth = (win->width * win->step) / 16;
    u8 halfHeight = (win->height * win->step) / 16;
    gBgRequestPtr->win0Right = win->x + (win->width >> 1) + halfWidth;
    gBgRequestPtr->win0Left = ((win->width >> 1) + win->x) - halfWidth;
    gBgRequestPtr->win0Bottom = halfHeight + ((win->height >> 1) + win->y);
    gBgRequestPtr->win0Top = ((win->height >> 1) + win->y) - halfHeight;

    if (!win->closing)
    {
        /* fully open: the window is turned off and the whole screen shows */
        if (win->step == POPUP_STEPS)
        {
            gBgRequestPtr->win0On = 0;
            win->step = 0;
        }
        else
        {
            win->step++;
        }
    }
    else
    {
        /* closed: the window is turned off, and the background layer 1 too */
        if (--win->step == 0)
        {
            gBgRequestPtr->win0On = 0;
            REG_BUF_DISPCNT &= ~DISPCNT_BG1_ON;
        }
    }
}

OptionsMenuSpriteTask::OptionsMenuSpriteTask(u8 prio, const char *tag) : Task(prio, tag) {}

FormatScreenSpriteTask::FormatScreenSpriteTask(u8 prio, const char *tag) : Task(prio, tag) {}

/* ==========================================================================
 * The options menu: setup and its first screen
 * ========================================================================== */

/* Opens the options menu, or only its language window (mode 1) when the game starts for the first time. */
OptionsMenu::OptionsMenu(u8 prio, const char *tag, u32 mode) : Task(prio, tag)
{
    u16 *map;

    /* the screen starts white and fades in */
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    REG_BUF_BLDY = 16;
    REG_BUF_DISPCNT = 0;
    frame_update();
    gSys.keys[KEY_SLOT_PAD].interval = 8;

    /* mode 0: the whole menu; mode 1: only the language window */
    languageOnly = mode;
    gbplayer_link_open();
    oamTask = new (HEAP_IWRAM, "OTDR", false) OptionsMenuSpriteTask(8, "OTDR");
    oamTask->parent = this;

    /* the menu starts on the language item */
    item = OPTION_ITEM_LANGUAGE;
    timer = 16;
    windowMap = new (HEAP_EWRAM, "WINW", false) u16[BG_MAP_SIZE / sizeof(u16)];
    lang = gSys.lang;
    options = gSys.easySleep | (gSys.rumble << 1) | (gSaveFile->opts.autoSleep << 2);
    inputDelay = 0;
    gMemFill(0, &window, sizeof(window));

    /* the tiles are unpacked into a buffer and copied to VRAM */
    u16 *buf = new (HEAP_EWRAM, "CGDW", false) u16[2 * BG_CHAR_SIZE / sizeof(u16)];
    gRamDecompressRoutine(gOptionsBgTiles, buf);
    CpuFastCopy(buf, BG_TILES(0, 0), read_packed_length(gOptionsBgTiles));
    gRamDecompressRoutine(gOptionsObjTiles, buf);
    CpuFastCopy(buf, OBJ_TILES(0), read_packed_length(gOptionsObjTiles));

    if (mode == 0)
    {
        u16 *row;
        s32 count;

        /* the menu's tilemap is the base of the screen */
        CpuFastCopy(gOptionsMenuTilemap, buf, BG_MAP_SIZE);

        /* the boxes of the four items */
        for (row = buf + 160, count = 4; count != 0; count--, row += 3 * 32)
        {
            s32 k;

            row[4] = 1;
            row[32 + 4] = 3;
            row[25] = 1 | TILEMAP_HFLIP;
            row[32 + 25] = 3 | TILEMAP_HFLIP;
            u16 *a = row + 5;

            for (k = 0; k < 20; k++)
            {
                a[k] = 2;
                row[32 + 5 + k] = 17;
            }
        }

        CpuFastCopy(buf, BG_MAP(27), BG_MAP_SIZE);
    }

    /* the unpacking buffer is not needed any more */
    delete[] buf;
    sprites_init(384 * TILE_SIZE_4BPP, 8, 0, 128);

    /* the cursor sprite is created, but shown only in the full menu */
    cursor = sprite_new(5, SPRITE_SAVE_MENU, 1, -1, -1, -1, -1);
    sprite_set_anim(cursor, 0, -1, NULL, 0);

    if (mode == 0)
    {
        sprite_turn_on(cursor);
        cursor->x = 40;
        cursor->y = 47;
    }

    /* the palettes: the normal ones, or those for the Game Boy Player */
    if (gSys.gbPlayer == 0)
    {
        CpuFastCopy(gOptionsObjPalette, OBJ_PALETTE(0), 2 * PALETTE_SIZE);
        CpuFastCopy(gOptionsBgPalette, BG_PALETTE(0), 15 * PALETTE_SIZE);
    }
    else
    {
        CpuFastCopy(gOptionsObjPaletteGbPlayer, OBJ_PALETTE(0), 2 * PALETTE_SIZE);
        CpuFastCopy(gOptionsBgPaletteGbPlayer, BG_PALETTE(0), 15 * PALETTE_SIZE);
    }

    /* the backdrop color is white in the language window */
    if (mode == 1)
    {
        BG_PALETTE(0)[0] = RGB_WHITE;
    }

    /* the palettes are copied to the screen */
    gSys.objPalDirty = ALL_PALETTES;
    gSys.bgPalDirty = ALL_PALETTES;
    printerCode = new (HEAP_IWRAM, "BBWF", true) u8[glyph_routines_end - glyph_routines];
    text_printer_init(printerCode, gFonts);

    /* text is printed with the game's font into a buffer of tiles */
    printer = new (HEAP_IWRAM, "BBWI", true) TextPrinter;
    textBuf = new (HEAP_EWRAM, "BWCW", true) u8[6 * OPTION_PAGE_TILES + 31];
    u8 *aligned = (u8 *)(((u32)textBuf + 31) & ~31);
    itemTiles = aligned;
    pageTiles = aligned + 3 * OPTION_PAGE_TILES;

    /* the tilemaps of the three info pages */
    pageMaps = new (HEAP_EWRAM, "BWSW", true) u16[3 * OPTION_PAGE_MAP];
    u16 *row;
    s32 line;
    s32 k;

    /* the box of each of the four items gets its tiles */
    for (row = pageMaps + 160, line = 0, map = pageMaps; line < 4; line++, row += 3 * 32)
    {
        u16 tile = (line * 64 + 128) | TILEMAP_PALETTE(14);
        u16 *bottom = row + 36;
        u16 *top = row + 4;

        for (k = 0; k < 22; k++, tile++)
        {
            top[k] = tile;
            bottom[k] = tile + 32;
        }
    }

    /* the page tilemap goes to VRAM */
    CpuFastCopy(map, BG_MAP(26), BG_MAP_SIZE);
    CpuFastFill(0, BG_TILES(1, 0), TILE_SIZE_4BPP);
    draw_items(0);
    gMemFill(0, pageTiles, 3 * OPTION_PAGE_TILES);

    /* the info pages are drawn one by one, a frame each */
    for (s32 i = 1; i < 8; i++)
    {
        draw_pages(i);
        frame_update();
    }

    /* the full menu opens the link to the Game Boy Player */
    if (mode == 0)
    {
        gbplayer_link_open();
    }
    else
    {
        popup_open(&window, windowMap, 9, 4, 12, 13, VRAM_OFFSET(BG_MAP(25)));
        langItem = lang;
        state = OPTIONS_LANGUAGE;
    }

    REG_BUF_BG0CNT = BGCNT_PRIORITY(1) | BGCNT_CHARBASE(1) | BGCNT_SCREENBASE(24);
    REG_BUF_BG1CNT = BGCNT_PRIORITY(1) | BGCNT_CHARBASE(0) | BGCNT_SCREENBASE(25);
    REG_BUF_BG2CNT = BGCNT_PRIORITY(3) | BGCNT_CHARBASE(0) | BGCNT_SCREENBASE(26);
    REG_BUF_BG3CNT = BGCNT_PRIORITY(3) | BGCNT_CHARBASE(0) | BGCNT_SCREENBASE(27);

    /* the backgrounds are not scrolled */
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 0;
    REG_BUF_BG1HOFS = 0;
    REG_BUF_BG1VOFS = 0;
    REG_BUF_BG2HOFS = 0;
    REG_BUF_BG2VOFS = 0;
    REG_BUF_BG3HOFS = 0;
    REG_BUF_BG3VOFS = 0;

    /* the full menu plays the file select music */
    if (mode == 0)
    {
        REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
        music_play(0, SONG_FILE_SELECT, -1);
        music_set_volume(0, FULL_VOLUME, 16);
    }
    else
    {
        /* the language window: background 1 and window 0 only */
        REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG1_ON | DISPCNT_OBJ_ON | DISPCNT_WIN0_ON;
        REG_BUF_BLDY = 0;
    }
}

OptionsMenu::~OptionsMenu()
{
    sprites_free();
    delete oamTask;
    delete[] windowMap;
    delete[] textBuf;
    delete[] pageMaps;

    delete[] printerCode;
    delete printer;
    if (!languageOnly)
        gbplayer_link_close();

    gSys.keys[KEY_SLOT_PAD].interval = 2;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = BLDCNT_TGT1_OBJ;
}

/* Puts the cursor back to the option and closes the window */
static void cursor_back(OptionsMenu *menu)
{
    menu->cursor->x = 40;
    menu->cursor->y = menu->item * 24 + 47;
    gBgRequestPtr->win0On = 1;

    menu->window.closing = 1;
    menu->window.step = POPUP_STEPS - 1;
    REG_BUF_DISPCNT &= ~DISPCNT_BG0_ON;
}

/* ==========================================================================
 * The options menu: each frame and its choices
 * ========================================================================== */

/* One frame of the options menu. It runs the fade, the choice of the items, the language window and the
 * info pages. */
void OptionsMenu::run()
{
    switch (state)
    {
    case OPTIONS_FADE_IN:
        /* the fade from white takes 16 frames */
        timer--;
        REG_BUF_BLDY = timer;
        if (timer == 0)
            state = OPTIONS_SELECT;

        break;

    case OPTIONS_SELECT:
        /* the buttons are ignored until the input delay has run out */
        if (inputDelay > 0)
            inputDelay--;

        /* while the window moves, the pages are drawn step by step */
        if (window.step > 0)
        {
            if (window.step >= 1 && window.step < POPUP_STEPS)
                draw_pages(POPUP_STEPS - window.step);

            popup_step(&window);
            break;
        }

        if (inputDelay != 0)
            break;

        /* A opens the language window, on the language item only */
        if (gSys.keys[KEY_SLOT_PAD].pressed & A_BUTTON)
        {
            if (item != OPTION_ITEM_LANGUAGE)
                break;

            popup_open(&window, windowMap, 9, 4, 12, 13, VRAM_OFFSET(BG_MAP(25)));
            langItem = lang;
            play_sound(SE_MENU_CONFIRM, -1);
            state = OPTIONS_LANGUAGE;
            break;
        }

        /* B saves the settings and closes the menu; if saving fails, an error shows */
        if (gSys.keys[KEY_SLOT_PAD].pressed & B_BUTTON)
        {
            if (save())
            {
                timer = 16;
                music_set_volume(0, 0, 16);
                state = OPTIONS_CLOSE;
                break;
            }

            state = OPTIONS_SAVE_ERROR;
            break;
        }

        /* up and down move the cursor through the items and wrap around */
        if (gSys.keys[KEY_SLOT_PAD].fired & DPAD_UP)
        {
            item--;
            if (item < 0)
                item = OPTION_ITEMS - 1;

            play_sound(SE_MENU_MOVE, -1);
        }
        else if (gSys.keys[KEY_SLOT_PAD].fired & DPAD_DOWN)
        {
            item++;
            if (item >= OPTION_ITEMS)
                item = 0;

            play_sound(SE_MENU_MOVE, -1);
        }

        cursor->y = item * 24 + 47;

        /* left and right open the info page of an item and turn its option on or off */
        switch (item)
        {
        case OPTION_ITEM_LANGUAGE:
            break;

        case OPTION_ITEM_EASY_SLEEP:
            /* option off: left turns it on and opens its info page; option on: right turns it off */
            if (!(options & 1))
            {
                if ((gSys.keys[KEY_SLOT_PAD].pressed & DPAD_LEFT) == 0)
                    break;

                options |= OPTION_EASY_SLEEP;
                open_page(gOptionPageSizes[lang * 6], gOptionPageSizes[lang * 6 + 1]);
                play_sound(SE_MENU_MOVE, -1);
                state = OPTIONS_EASY_SLEEP_INFO;
                break;
            }

            if ((gSys.keys[KEY_SLOT_PAD].pressed & DPAD_RIGHT) == 0)
                break;

            options &= ~OPTION_EASY_SLEEP;
            play_sound(SE_MENU_MOVE, -1);
            break;

        case OPTION_ITEM_RUMBLE:
            /* rumble is only offered with the Game Boy Player */
            if (gSys.gbPlayer != 1)
                break;

            if (!(options & OPTION_RUMBLE))
            {
                if ((gSys.keys[KEY_SLOT_PAD].pressed & DPAD_LEFT) == 0)
                    break;

                options |= OPTION_RUMBLE;
                open_page(gOptionPageSizes[lang * 6 + 2], gOptionPageSizes[lang * 6 + 3]);
                play_sound(SE_MENU_MOVE, -1);
                state = OPTIONS_RUMBLE_INFO;
                break;
            }

            if ((gSys.keys[KEY_SLOT_PAD].pressed & DPAD_RIGHT) == 0)
                break;

            options &= ~OPTION_RUMBLE;
            gSys.rumble = 0;
            play_sound(SE_MENU_MOVE, -1);
            break;

        case OPTION_ITEM_AUTO_SLEEP:
            if (!(options & OPTION_AUTO_SLEEP))
            {
                if ((gSys.keys[KEY_SLOT_PAD].pressed & DPAD_LEFT) == 0)
                    break;

                options |= OPTION_AUTO_SLEEP;
                open_page(gOptionPageSizes[lang * 6 + 4], gOptionPageSizes[lang * 6 + 5]);
                play_sound(SE_MENU_MOVE, -1);
                state = OPTIONS_AUTO_SLEEP_INFO;
                break;
            }

            if ((gSys.keys[KEY_SLOT_PAD].pressed & DPAD_RIGHT) == 0)
                break;

            options &= ~OPTION_AUTO_SLEEP;
            play_sound(SE_MENU_MOVE, -1);
            break;
        }

        break;

    case OPTIONS_LANGUAGE:
        /* A or B closes the language window */
        if (window.step == 0)
        {
            if (gSys.keys[KEY_SLOT_PAD].pressed & (A_BUTTON | B_BUTTON))
            {
                if (!languageOnly)
                {
                    cursor->x = 40;
                    cursor->y = item * 24 + 47;

                    if (gSys.keys[KEY_SLOT_PAD].pressed & A_BUTTON)
                    {
                        lang = langItem;
                        draw_items(1);
                    }

                    gBgRequestPtr->win0On = 1;
                    window.closing = 1;
                    window.step = POPUP_STEPS - 1;

                    play_sound(SE_MENU_CONFIRM, -1);
                    state = OPTIONS_SELECT;
                    break;
                }

                /* the choice is saved; on failure the error shows */
                lang = langItem;

                if (save())
                {
                    gBgRequestPtr->win0On = 1;
                    window.closing = 1;
                    window.step = POPUP_STEPS - 1;
                    state = OPTIONS_CLOSE;
                }
                else
                {
                    state = OPTIONS_SAVE_ERROR;
                }

                play_sound(SE_MENU_CONFIRM, -1);
                sprite_turn_off(cursor);
                break;
            }

            /* up and down move through the languages and wrap around */
            if (gSys.keys[KEY_SLOT_PAD].fired & DPAD_UP)
            {
                if (langItem == 0)
                    langItem = 4;
                else
                    langItem--;

                play_sound(SE_MENU_MOVE, -1);
            }
            else if (gSys.keys[KEY_SLOT_PAD].fired & DPAD_DOWN)
            {
                if (langItem == 4)
                    langItem = 0;
                else
                    langItem++;

                play_sound(SE_MENU_MOVE, -1);
            }

            cursor->y = langItem * 18 + 47;
            break;
        }

        /* the window moves first; the cursor comes back when it has stopped */
        popup_step(&window);
        if (window.step != 0)
            break;

        /* the cursor goes back onto the list of languages */
        cursor->x = 88;
        cursor->y = lang * 18 + 47;
        if (languageOnly)
            sprite_turn_on(cursor);

        break;

    case OPTIONS_EASY_SLEEP_INFO:
        /* the window is open: A closes it and the cursor goes back */
        if (window.step == 0)
        {
            if ((gSys.keys[KEY_SLOT_PAD].pressed & A_BUTTON) == 0)
                break;

            cursor_back(this);
            play_sound(SE_MENU_CONFIRM, -1);
            state = OPTIONS_SELECT;
            break;
        }

        s8 step;
        popup_step(&window);
        step = window.step;

        /* the page's tiles and map are copied to VRAM while the window moves */
        if (step == 6)
        {
            dma_copy_or_queue(pageTiles + 0 * OPTION_PAGE_TILES, BG_TILES(1, 1), OPTION_PAGE_TILES, 32,
                              DMA_NEXT_VBLANK);
        }
        else if (step == 7)
        {
            dma_copy_or_queue(pageMaps + 0 * OPTION_PAGE_MAP, BG_MAP(24), OPTION_PAGE_MAP * 2, 32,
                              DMA_NEXT_VBLANK);
        }
        else if (step == 0)
        {
            /* at rest, the cursor is the A button prompt at the bottom of the page */
            cursor->x = promptX + 6;
            cursor->y = promptY + 7;
            REG_BUF_DISPCNT |= DISPCNT_BG0_ON;
        }

        break;

    case OPTIONS_RUMBLE_INFO:
        /* the window is open: A turns rumble on and closes it */
        if (window.step == 0)
        {
            if ((gSys.keys[KEY_SLOT_PAD].pressed & A_BUTTON) == 0)
                break;

            cursor_back(this);
            gSys.rumble = 1;

            inputDelay = 16;
            rumble_start(0, 16, 0);
            play_sound(SE_MENU_CONFIRM, -1);
            state = OPTIONS_SELECT;
            break;
        }

        popup_step(&window);

        if (window.step == 6)
        {
            dma_copy_or_queue(pageTiles + 1 * OPTION_PAGE_TILES, BG_TILES(1, 1), OPTION_PAGE_TILES, 32,
                              DMA_NEXT_VBLANK);
        }
        else if (window.step == 7)
        {
            dma_copy_or_queue(pageMaps + 1 * OPTION_PAGE_MAP, BG_MAP(24), OPTION_PAGE_MAP * 2, 32,
                              DMA_NEXT_VBLANK);
        }
        else if (window.step == 0)
        {
            cursor->x = promptX + 6;
            cursor->y = promptY + 7;
            REG_BUF_DISPCNT |= DISPCNT_BG0_ON;
        }

        break;

    case OPTIONS_AUTO_SLEEP_INFO:
        if (window.step == 0)
        {
            if ((gSys.keys[KEY_SLOT_PAD].pressed & A_BUTTON) == 0)
                break;

            cursor_back(this);
            play_sound(SE_MENU_CONFIRM, -1);
            state = OPTIONS_SELECT;
            break;
        }

        popup_step(&window);

        if (window.step == 6)
        {
            dma_copy_or_queue(pageTiles + 2 * OPTION_PAGE_TILES, BG_TILES(1, 1), OPTION_PAGE_TILES, 32,
                              DMA_NEXT_VBLANK);
        }
        else if (window.step == 7)
        {
            dma_copy_or_queue(pageMaps + 2 * OPTION_PAGE_MAP, BG_MAP(24), OPTION_PAGE_MAP * 2, 32,
                              DMA_NEXT_VBLANK);
        }
        else if (window.step == 0)
        {
            cursor->x = promptX + 6;
            cursor->y = promptY + 7;
            REG_BUF_DISPCNT |= DISPCNT_BG0_ON;
        }

        break;

    case OPTIONS_SAVE_ERROR:
        /* the error notice is drawn; it waits for a button or a timeout */
        draw_save_error();
        open_save_error();
        timer = 240;
        state = OPTIONS_SAVE_ERROR_WAIT;
        break;

    case OPTIONS_SAVE_ERROR_WAIT:
        /* the error waits for A, B or START, or until its timer runs out */
        if (window.step == 0)
        {
            if (--timer != 0 && (gSys.keys[KEY_SLOT_PAD].pressed & (A_BUTTON | B_BUTTON | START_BUTTON)) == 0)
                break;

            /* the music fades out for the full menu; the language window closes at once */
            if (!languageOnly)
            {
                timer = 16;
                music_set_volume(0, 0, 16);
            }
            else
            {
                gBgRequestPtr->win0On = 1;
                window.closing = 1;
                window.step = POPUP_STEPS - 1;
            }

            state = OPTIONS_CLOSE;
            break;
        }

        popup_step(&window);
        step = window.step;

        if (step == 6)
            dma_copy_or_queue(pageTiles, BG_TILES(1, 1), OPTION_PAGE_TILES, 32, DMA_NEXT_VBLANK);
        else if (step == 7)
            dma_copy_or_queue(pageMaps, BG_MAP(24), OPTION_PAGE_MAP * 2, 32, DMA_NEXT_VBLANK);
        else if (step == 0)
            REG_BUF_DISPCNT |= DISPCNT_BG0_ON;

        break;

    case OPTIONS_CLOSE:
        /* the full menu fades to white, then the title screen opens */
        if (!languageOnly)
        {
            timer--;
            REG_BUF_BLDY = 16 - timer;
            if (timer != 0)
                break;

            delete this;
            new (HEAP_IWRAM, "OPEN", false) TitleScreen(8, "OPEN", TITLE_MENU_OPTIONS + 1);
            return;
        }

        /* the language window closes; then the intro title screen opens */
        popup_step(&window);
        if (window.step != 0)
            break;

        delete this;
        new (HEAP_IWRAM, "OPEN", false) TitleScreen(8, "OPEN", TITLE_WITH_INTRO);
        return;
    }

    /* the sprites move on in every state */
    sprites_step_anims();
}

/* Takes the settings over and saves them. */
bool OptionsMenu::save()
{
    gSys.lang = lang;
    gSys.easySleep = options & 1;
    u32 rumble = (options >> 1) & 1;
    gSys.rumble = rumble;

    gSaveFile->opts.lang = lang;
    gSaveFile->opts.easySleep = options & 1;
    gSaveFile->opts.rumble = (options >> 1) & 1;
    gSaveFile->opts.autoSleep = options >> 2;
    return save_options_write();
}

/* Prints the whole text; places in it are left out */
static void print_text(OptionsMenu *menu)
{
    do
    {
        if (menu->printer->text[0] == TEXT_COMMAND && menu->printer->text[1] == TEXT_CODE_PLACE &&
            menu->printer->text[2] == 1)
        {
            menu->printer->text += 3;
        }
    } while (text_print_char(menu->printer) != 0);
}

/* Shows the tiles of a page in the middle of the screen */
static void fill_page_map(u16 *map, s16 width)
{
    u16 tile = 0xE001;

    for (s32 row = 0; row < 16; row++)
    {
        map += (30 - width) / 2;
        for (s32 col = 0; col < width; col++)
            *map++ = tile++;

        map += (30 - width) / 2 + 2;
    }
}

/* Draws the menu's four items in the current language; queue: copies them to VRAM in the next VBlank instead
 * of at once. The rumble's item is gray unless the game runs on a Game Boy Player. */
void OptionsMenu::draw_items(u32 queue)
{
    gMemFill(0, itemTiles, OPTION_ITEM_TILES);

    for (s32 item = 0; item < OPTION_ITEMS; item++)
    {
        if (gSys.gbPlayer != 1 && item == OPTION_ITEM_RUMBLE)
            text_printer_setup(printer, itemTiles, 32, 4, 0, 0, 1, 2, 7, 0);
        else
            text_printer_setup(printer, itemTiles, 32, 4, 0, 0, 1, 2, 5, 0);

        text_set_string(printer, 0, item * 16 + 2, gOptionItemTexts[item][lang] + 2);
        print_text(this);
    }

    if (queue)
        dma_copy_or_queue(itemTiles, BG_TILES(0, 128), OPTION_ITEM_TILES, 32, DMA_NEXT_VBLANK);
    else
        CpuFastCopy(itemTiles, BG_TILES(0, 128), OPTION_ITEM_TILES);
}

/* ==========================================================================
 * The three info pages of the options
 * ========================================================================== */

/* Draws the three info pages, each with a heading and a text. The work can be spread over frames: stage 1
 * clears the pages, 2-7 draw one text each; 0 does all. */
void OptionsMenu::draw_pages(s32 stage)
{
    s32 line;
    s32 page;
    u32 lang;
    u8 *headingText;
    u8 *bodyText;
    s16 width, height;
    u16 headingY;
    u16 bodyY;
    u16 topY;
    u32 margin;
    u16 *map;

    /* the first stages clear the pages */
    if (stage <= 1)
    {
        gMemFill(0, pageTiles, 3 * OPTION_PAGE_TILES);
        gMemFill(0, pageMaps, 3 * OPTION_PAGE_MAP * 2);
        if (stage == 1)
            return;
    }

    /* the texts: a heading and a body for each of the three pages */
    for (line = (stage != 0) ? stage - 2 : 0; line <= ((stage != 0) ? stage - 2 : 5); line++)
    {
        page = line / 2;
        lang = this->lang;
        headingText = gOptionPageTexts[page * 2][lang];
        bodyText = gOptionPageTexts[page * 2 + 1][lang];
        width = gOptionPageSizes[lang * 6 + page * 2] - 4;

        height = gOptionPageSizes[lang * 6 + page * 2 + 1];
        headingY = gOptionPageTextY[lang * 6 + page * 2];
        bodyY = gOptionPageTextY[lang * 6 + page * 2 + 1];
        topY = SCREEN_HEIGHT / 2 - height * 4;
        margin = !(width & 1) ? 0 : 4;

        /* even lines: the heading, then the page's map is filled */
        if (!(line & 1))
        {
            text_printer_setup(printer, pageTiles + page * OPTION_PAGE_TILES, width, margin, 0, 0, 1, 2, 5,
                               0);
            text_set_string(printer, 0, headingY + topY, headingText + 2);

            print_text(this);
            map = pageMaps + page * OPTION_PAGE_MAP;
            fill_page_map(map, width);
        }
        else
        {
            /* odd lines: the body text below the heading */
            text_printer_setup(printer, pageTiles + page * OPTION_PAGE_TILES, width, margin, 0, 0, 1, 2, 5,
                               0);
            text_set_string(printer, 0, topY + bodyY, bodyText + 2);
            print_text(this);
        }
    }
}

/* Draws "Settings Save Error" over the first info page. */
void OptionsMenu::draw_save_error()
{
    gMemFill(0, pageTiles, OPTION_PAGE_TILES);
    gMemFill(0, pageMaps, OPTION_PAGE_MAP * 2);
    u32 lang = this->lang;
    s16 boxWidth = gOptionsSaveErrorSizes[lang * 2];
    s16 boxHeight = gOptionsSaveErrorSizes[lang * 2 + 1]; /* not used */
    u16 x = gOptionsSaveErrorTextPos[lang * 2];
    u16 y = gOptionsSaveErrorTextPos[lang * 2 + 1];
    u8 *text = gTextOptionsSaveError[lang];

    text_printer_setup(printer, pageTiles, boxWidth, x, 0, 0, 1, 2, 5, 3);
    text_set_string(printer, 0, y + 1, text + 2);
    print_text(this);
    fill_page_map(pageMaps, boxWidth);
}

void OptionsMenu::open_save_error()
{
    s8 lang = this->lang;
    u8 w = gOptionsSaveErrorSizes[lang * 2];

    lang = this->lang;
    u8 h = gOptionsSaveErrorSizes[lang * 2 + 1];
    u8 x = 15 - w / 2;
    u8 y = 10 - h / 2;
    popup_open(&window, windowMap, x, y, w, h, VRAM_OFFSET(BG_MAP(25)));
}

/* ==========================================================================
 * Sprites of the options menu
 * ========================================================================== */

/* The task that writes the sprites: the A button of an info page or the flags of the languages, then the
   headings, the chosen language and the buttons "on" and "off". */
void OptionsMenuSpriteTask::run()
{
    OptionsMenu *menu = (OptionsMenu *)parent;
    u16 *oam = gSys.oamCur;
    u8 y = 64;

    if (menu->window.step == 0)
    {
        switch (menu->state)
        {
        case OPTIONS_EASY_SLEEP_INFO:
        case OPTIONS_RUMBLE_INFO:
        case OPTIONS_AUTO_SLEEP_INFO:
            /* the A button prompt at the bottom of an info page */
            oam[0] = menu->promptY | OAM_WIDE;
            oam[1] = menu->promptX | OAM_SIZE(2);
            oam[2] = 120;
            oam += 4;
            break;

        case OPTIONS_LANGUAGE:
            for (s32 i = 0; i < 5; i++)
            {
                /* the flags of the five languages, two sprites each */
                oam[0] = (40 + i * 18) | OAM_WIDE;
                oam[1] = 88 | OAM_SIZE(2);
                oam[2] = i * 16 + 40;
                oam += 4;
                oam[0] = (40 + i * 18) | OAM_WIDE;
                oam[1] = 120 | OAM_SIZE(2);
                oam[2] = i * 16 + 48;
                oam += 4;
            }

            break;
        }
    }

    sprites_draw();
    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
    oam = gWriteOamNodes(gObjLists.oamNodes, oam);

    if (!menu->languageOnly)
    {
        /* the chosen language, with its flag */
        oam[0] = 40 | OAM_WIDE;
        oam[1] = gOptionsLanguageX[menu->lang] | OAM_SIZE(2);
        oam[2] = (menu->lang * 16 + 40) | OAM_PRIORITY(3);
        oam += 4;

        u32 x;
        oam[0] = 40 | OAM_WIDE;
        x = gOptionsLanguageX[menu->lang] + 32;
        oam[1] = x | OAM_SIZE(2);
        oam[2] = (menu->lang * 16 + 48) | OAM_PRIORITY(3);
        oam += 4;

        /* the three settings, each with its on and off buttons */
        for (s32 i = 0; i < 3; i++, y += 24)
        {
            u16 palette;

            if (gSys.gbPlayer != 1 && i == 1)
                palette = 1;
            else
                palette = !(menu->options & (1 << i));

            oam[0] = y | OAM_WIDE;
            oam[1] = 152 | OAM_SIZE(2);
            oam[2] = OAM_PALETTE(palette) | OAM_PRIORITY(3) | gOptionsOnOffTiles[menu->lang];
            oam += 4;

            if (gSys.gbPlayer == 1 || i != 1)
                palette ^= 1;

            oam[0] = y | OAM_WIDE;
            oam[1] = 176 | OAM_SIZE(2);
            oam[2] = OAM_PALETTE(palette) | OAM_PRIORITY(3) | (gOptionsOnOffTiles[menu->lang] + 8);
            oam += 4;
        }

        /* the headings of the page, at the top */
        oam[0] = 82 | OAM_WIDE;
        oam[1] = 32 | OAM_SIZE(1);
        oam[2] = OAM_PRIORITY(3) | 32;
        oam += 4;
        oam[0] = 82 | OAM_WIDE;
        oam[1] = 64 | OAM_SIZE(1);

        oam[2] = OAM_PRIORITY(3) | 36;
        oam += 4;
        oam[0] = 106 | OAM_WIDE;
        oam[1] = 32 | OAM_SIZE(1);
        oam[2] = OAM_PRIORITY(3) | 192;
        oam += 4;

        oam[0] = 106 | OAM_WIDE;
        oam[1] = 64 | OAM_SIZE(1);
        oam[2] = OAM_PRIORITY(3) | 196;
        oam += 4;

        /* the title of the options menu */
        oam[0] = OAM_WIDE;
        oam[1] = 16 | OAM_SIZE(2);

        oam[2] = OAM_PALETTE(1) | OAM_PRIORITY(3) | gOptionsTitleTiles[menu->lang];
        oam += 4;
        oam[0] = OAM_WIDE;
        oam[1] = 48 | OAM_SIZE(2);
        oam[2] = OAM_PALETTE(1) | OAM_PRIORITY(3) | (gOptionsTitleTiles[menu->lang] + 8);
        oam += 4;
    }

    gSys.oamCur = oam;
}

/* ==========================================================================
 * The format screen: setup
 * ========================================================================== */

/* Opens the format screen and draws its five pages. */
FormatScreen::FormatScreen(u8 prio, const char *tag) : Task(prio, tag)
{
    /* the screen fades in from white */
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    REG_BUF_BLDY = 16;
    REG_BUF_DISPCNT = 0;
    frame_update();
    gSys.keys[KEY_SLOT_PAD].interval = 2;
    gSys.oamSwap = 1;
    gSys.cpuCopy = 1;

    /* without a language yet, the screen uses French */
    if (gSys.lang == LANG_NONE)
        gSys.lang = LANG_FRENCH;

    /* the sprites of the screen */
    oamTask = new (HEAP_IWRAM, "BIDR", false) FormatScreenSpriteTask(8, "BIDR");
    oamTask->parent = this;
    answerNo = 1;
    nextBlock = 0;
    timer = 16;
    windowMap = new (HEAP_EWRAM, "WINW", false) u16[BG_MAP_SIZE / sizeof(u16)];

    /* the background tiles are unpacked and copied to VRAM */
    void *gfx = new (HEAP_EWRAM, "CGDW", false) u16[2 * BG_CHAR_SIZE / sizeof(u16)];
    gRamDecompressRoutine(gOptionsBgTiles, gfx);
    CpuFastCopy(gfx, BG_TILES(0, 0), read_packed_length(gOptionsBgTiles));
    delete[] gfx;
    u16 *map = new (HEAP_EWRAM, "SCDW", true) u16[BG_MAP_SIZE / sizeof(u16)];

    for (s32 i = 0; i < 16; i++)
        map[11 * 32 + 7 + i] = (TILEMAP_PALETTE(1) | 108) + i;

    CpuFastCopy(map, BG_MAP(29), BG_MAP_SIZE);
    delete[] map;

    sprites_init(256 * TILE_SIZE_4BPP, 8, 0, 0);
    cursor = sprite_new(5, SPRITE_SAVE_MENU, 1, -1, -1, -1, -1);
    sprite_set_anim(cursor, 0, -1, NULL, 0);
    sprite_turn_on(cursor);
    cursor->x = gFormatCursorX[(gSys.lang * 2) + 1];
    cursor->y = 90;

    if (gSys.gbPlayer == 0)
    {
        CpuFastCopy(gOptionsBgPalette, BG_PALETTE(0), 15 * PALETTE_SIZE);
    }
    else
    {
        CpuFastCopy(gOptionsBgPaletteGbPlayer, BG_PALETTE(0), 15 * PALETTE_SIZE);
    }

    /* the backdrop is white */
    BG_PALETTE(0)[0] = RGB_WHITE;
    gSys.bgPalDirty = ALL_PALETTES;
    printerCode = new (HEAP_IWRAM, "BBWF", true) u8[glyph_routines_end - glyph_routines];
    text_printer_init(printerCode, gFonts);

    printer = new (HEAP_IWRAM, "BBWI", true) TextPrinter;

    /* five pages of text, each with its own tiles and map */
    textBuf = new (HEAP_EWRAM, "BWCW", true) u8[5 * FORMAT_PAGE_TILES + 31];
    pageTiles = (u8 *)(((u32)textBuf + 31) & ~31);
    pageMaps = new (HEAP_EWRAM, "BWSW", true) u16[5 * FORMAT_PAGE_MAP];
    CpuFastFill(0, BG_TILES(1, 0), TILE_SIZE_4BPP);
    u8 *text = new (HEAP_IWRAM, "STRW", false) u8[FORMAT_TEXT_SIZE];

    /* the five pages of the screen, one by one */
    for (s32 page = 0; page < 5; page++)
    {
        u32 lang = gSys.lang;
        u16 y = gFormatTextY[lang * 5 + page];
        s16 boxW = gFormatPageSizes[lang * 10 + page * 2];
        u8 *source = gFormatPageTexts[page][lang];

        text[0] = TEXT_COMMAND;
        text[1] = 0x35;
        CpuCopy16(source + 2, text + 2, FORMAT_TEXT_SIZE - 2);
        text_printer_setup(printer, pageTiles + (page * FORMAT_PAGE_TILES), boxW, 0, 0, 0, 1, 2, 5, 3);
        text_set_string(printer, 0, y, text);

        /* place markers in the text are skipped; the rest is printed */
        do
        {
            if (printer->text[0] == TEXT_COMMAND && printer->text[1] == TEXT_CODE_PLACE &&
                printer->text[2] == 1)
            {
                printer->text += 3;
            }
        } while (text_print_char(printer) != 0);

        /* the page's map: a box of 16 rows, centered on the screen */
        map = pageMaps + page * FORMAT_PAGE_MAP;
        u16 tile = 0xE001;
        s32 row;
        s32 col;

        for (row = 0; row < 16; row++)
        {
            map += (30 - boxW) / 2;
            for (col = 0; col < boxW; col++)
                *map++ = tile++;

            map += (30 - boxW) / 2 + 2;
        }
    }

    /* the text is not needed any more */
    delete[] text;
    CpuFastCopy(pageTiles, BG_TILES(1, 1), FORMAT_PAGE_TILES);
    CpuFastCopy(pageMaps, BG_MAP(4), BG_MAP_SIZE);
    REG_BUF_BG0CNT = BGCNT_PRIORITY(2) | BGCNT_CHARBASE(1) | BGCNT_SCREENBASE(4);
    REG_BUF_BG1CNT = BGCNT_PRIORITY(2) | BGCNT_CHARBASE(0) | BGCNT_SCREENBASE(28);
    REG_BUF_BG2CNT = BGCNT_PRIORITY(1) | BGCNT_CHARBASE(0) | BGCNT_SCREENBASE(29);

    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 0;
    REG_BUF_BG1HOFS = 0;
    REG_BUF_BG1VOFS = 0;
    REG_BUF_BG2HOFS = 0;
    REG_BUF_BG2VOFS = 0;

    /* the first page opens in a popup window */
    open_popup(gFormatPageSizes[gSys.lang * 10], gFormatPageSizes[(gSys.lang * 10) + 1]);

    /* the fade is off: the screen is fully shown */
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    REG_BUF_BLDY = 0;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_OBJ_ON | DISPCNT_WIN0_ON;
}

FormatScreen::~FormatScreen()
{
    delete oamTask;
    if (windowMap)
        delete[] windowMap;
    if (textBuf)
        delete[] textBuf;

    if (pageMaps)
        delete[] pageMaps;
    if (printerCode)
        delete[] printerCode;

    delete printer;
    sprites_free();
    gSys.oamSwap = 0;
    gSys.cpuCopy = 0;
    gSys.oamBank = 0;
    gSys.keys[KEY_SLOT_PAD].interval = 2;

    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
}

/* One frame of the format screen: asks twice, then erases a block of the EEPROM a frame, with a bar that
 * shows how far it is. */
void FormatScreen::run()
{
    u32 nextIndex;

    switch (state)
    {
    /* the first question: A and left or right choose the answer */
    case FORMAT_ASK:
        /* while the popup moves, the choice waits */
        if (window.step > 0)
        {
            popup_step(&window);

            if (window.step == 0)
            {
                /* the first question closed: the popup asks again */
                if (window.closing)
                {
                    dma_copy_or_queue(pageTiles + 1 * FORMAT_PAGE_TILES, BG_TILES(1, 1), FORMAT_PAGE_TILES, 0,
                                      32);
                    dma_copy_or_queue(pageMaps + 1 * FORMAT_PAGE_MAP, BG_MAP(4), FORMAT_PAGE_MAP * 2, 0, 32);

                    answerNo = 1;
                    open_popup(gFormatPageSizes[gSys.lang * 10 + 2], gFormatPageSizes[gSys.lang * 10 + 3]);
                    cursor->y = 98;
                    state = FORMAT_ASK_AGAIN;
                }
            }
        }
        else if (gSys.keys[KEY_SLOT_PAD].pressed & A_BUTTON)
        {
            /* A closes the question: with No the screen closes, with Yes it asks again */
            gBgRequestPtr->win0On = 1;
            window.closing = 1;
            window.step = POPUP_STEPS - 1;

            play_sound(SE_MENU_CONFIRM, -1);
            if (answerNo)
                state = FORMAT_CLOSE;
        }
        else if (gSys.keys[KEY_SLOT_PAD].pressed & KEY_LEFT_RIGHT)
        {
            answerNo ^= 1;
            play_sound(SE_MENU_MOVE, -1);
        }

        /* the cursor sits under the chosen answer */
        cursor->x = !answerNo ? gFormatCursorX[gSys.lang * 2] : gFormatCursorX[gSys.lang * 2 + 1];
        break;

    case FORMAT_ASK_AGAIN:
        if (window.step > 0)
        {
            popup_step(&window);

            /* the popup closes and the page of the question is replaced */
            if (window.step == 1)
            {
                if (window.closing)
                {
                    dma_copy_or_queue(pageTiles + 2 * FORMAT_PAGE_TILES, BG_TILES(1, 1), FORMAT_PAGE_TILES, 0,
                                      32);
                    dma_copy_or_queue(pageMaps + 2 * FORMAT_PAGE_MAP, BG_MAP(4), FORMAT_PAGE_MAP * 2, 0, 32);
                }
            }

            /* the popup closed: the final text opens, then the erase begins */
            if (window.step == 0)
            {
                if (window.closing)
                {
                    open_popup(gFormatPageSizes[gSys.lang * 10 + 4], gFormatPageSizes[gSys.lang * 10 + 5]);
                    gBgRequestPtr->outObj = 1;
                    sprite_turn_off(cursor);
                    state = FORMAT_RUN;
                }
            }
        }
        else if (gSys.keys[KEY_SLOT_PAD].pressed & A_BUTTON)
        {
            gBgRequestPtr->win0On = 1;
            window.closing = 1;
            window.step = POPUP_STEPS - 1;

            play_sound(SE_MENU_CONFIRM, -1);
            if (answerNo)
                state = FORMAT_CLOSE;
        }
        else if (gSys.keys[KEY_SLOT_PAD].pressed & KEY_LEFT_RIGHT)
        {
            answerNo ^= 1;
            play_sound(SE_MENU_MOVE, -1);
        }

        cursor->x = !answerNo ? gFormatCursorX[gSys.lang * 2] : gFormatCursorX[gSys.lang * 2 + 1];
        break;

    /* while the popup opens, nothing is erased yet */
    case FORMAT_RUN:
        if (window.step > 0)
        {
            popup_step(&window);
            s32 frames = window.step;
            if (frames != 0)
                break;

            /* the save is set up, and a bar window shows the progress */
            save_image_format();
            gBgRequestPtr->win1On = 1;
            gBgRequestPtr->win1Right = 56;
            gBgRequestPtr->win1Left = 56;
            gBgRequestPtr->win1Bottom = 160;
            gBgRequestPtr->win1Top = frames;

            gBgRequestPtr->in1Bg0 = 1;
            gBgRequestPtr->in1Bg1 = 1;
            gBgRequestPtr->in1Bg2 = 1;
            gBgRequestPtr->in1Bg3 = 1;
            gBgRequestPtr->in1Obj = 1;
            gBgRequestPtr->in1Eff = 0;

            gBgRequestPtr->outBg0 = 1;
            gBgRequestPtr->outBg1 = 1;
            gBgRequestPtr->outBg2 = 0;
            gBgRequestPtr->outBg3 = 1;
            gBgRequestPtr->outObj = 1;
            gBgRequestPtr->outEff = 0;

            REG_BUF_DISPCNT |= DISPCNT_BG2_ON;
            gSys.resetCombo = 0;
            gSys.soundOn = 0;
            break;
        }

        /* the next eight blocks of the save are erased */
        nextIndex = save_image_write_blocks(nextBlock, 8);

        /* a failed block: the settings are reset, and the failure is shown */
        if (nextIndex == SAVE_BLOCK_FAILED)
        {
            gSys.soundOn = 1;
            gSys.lang = LANG_NONE;
            gSys.easySleep = 0;
            gSys.rumble = 0;
            gSys.resetCombo = 1;

            dma_copy_or_queue(pageTiles + 4 * FORMAT_PAGE_TILES, BG_TILES(1, 1), FORMAT_PAGE_TILES, 0, 32);
            dma_copy_or_queue(pageMaps + 4 * FORMAT_PAGE_MAP, BG_MAP(4), FORMAT_PAGE_MAP * 2, 0, 32);
            timer = 240;
            REG_BUF_DISPCNT &= ~DISPCNT_BG2_ON;
            state = FORMAT_FAILED;
            break;
        }

        /* the bar grows with the blocks done */
        nextBlock = nextIndex;
        gBgRequestPtr->win1Right = nextBlock / 8 + 56;
        if (nextBlock != SAVE_INDEX_END)
            break;

        /* all blocks are erased: the sound comes back and the settings are reset */
        gSys.soundOn = 1;
        gSys.lang = LANG_NONE;
        gSys.easySleep = 0;
        gSys.rumble = 0;
        gSys.resetCombo = 1;

        gBgRequestPtr->win1On = 0;
        dma_copy_or_queue(pageTiles + 3 * FORMAT_PAGE_TILES, BG_TILES(1, 1), FORMAT_PAGE_TILES, 0, 32);
        dma_copy_or_queue(pageMaps + 3 * FORMAT_PAGE_MAP, BG_MAP(4), FORMAT_PAGE_MAP * 2, 0, 32);

        timer = 240;
        state = FORMAT_DONE;
        break;

    case FORMAT_DONE:
    case FORMAT_FAILED:
        /* the result stays for 240 frames or until a button is pressed */
        if (--timer == 0 || (gSys.keys[KEY_SLOT_PAD].pressed & (A_BUTTON | B_BUTTON | START_BUTTON)))
        {
            gBgRequestPtr->win0On = 1;
            gBgRequestPtr->outBg0 = 0;
            gBgRequestPtr->outBg1 = 0;
            gBgRequestPtr->outBg2 = 0;

            window.closing = 1;
            window.step = POPUP_STEPS - 1;
            state = FORMAT_CLOSE;
        }

        break;

    /* the popup closes, then the logos screen opens */
    case FORMAT_CLOSE:
        popup_step(&window);
        if (window.step != 0)
            break;

        delete this;
        new (HEAP_IWRAM, "OPEN", false) Logos(8, "COMP");
        return;
    }

    sprites_step_anims();
}

/* Opens the popup of an info page, w by h tiles, in the middle of the screen; the A button sits at its bottom
   edge. */
void OptionsMenu::open_page(s32 w, s32 h)
{
    u8 left = 15 - w / 2;
    u8 top = 10 - h / 2;

    popup_open(&window, windowMap, left, top, w, h, VRAM_OFFSET(BG_MAP(25)));
    promptX = left * 8 + w * 4 - 16;
    promptY = (top + h) * 8 - 22;
}

/* Opens a popup of width by height tiles in the middle of the screen. */
void FormatScreen::open_popup(s32 width, s32 height)
{
    u32 left = 15 - width / 2;
    u32 top = 10 - height / 2;

    popup_open(&window, windowMap, left, top, width, height, TILEMAP_PALETTE(14));
    gBgRequestPtr->outObj = 1;
}

/* The task that writes the sprites */
void FormatScreenSpriteTask::run()
{
    u16 *oam = gSys.oamCur;

    sprites_draw();
    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
    oam = gWriteOamNodes(gObjLists.oamNodes, oam);
    gSys.oamCur = oam;
}

/* Opens the save error notice: the text is printed into a popup window, which fades in from white. */
SaveErrorScreen::SaveErrorScreen(u32 prio, const char *tag) : Task(prio & 0xFF, tag)
{
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    REG_BUF_BLDY = 16;
    REG_BUF_DISPCNT = 0;
    frame_update();
    timer = 240;
    windowMap = new (HEAP_EWRAM, "WINW", false) u16[BG_MAP_SIZE / sizeof(u16)];

    void *tiles = new (HEAP_EWRAM, "CGDW", false) u16[2 * BG_CHAR_SIZE / sizeof(u16)];
    gRamDecompressRoutine(gOptionsBgTiles, tiles);
    CpuFastCopy(tiles, BG_TILES(0, 0), read_packed_length(gOptionsBgTiles));
    delete[] tiles;

    if (gSys.gbPlayer == 0)
    {
        CpuFastCopy(gOptionsBgPalette, BG_PALETTE(0), 15 * PALETTE_SIZE);
    }
    else
    {
        CpuFastCopy(gOptionsBgPaletteGbPlayer, BG_PALETTE(0), 15 * PALETTE_SIZE);
    }

    BG_PALETTE(0)[0] = RGB_WHITE;
    gSys.bgPalDirty = ALL_PALETTES;
    printerCode = new (HEAP_IWRAM, "BBWF", true) u8[glyph_routines_end - glyph_routines];
    text_printer_init(printerCode, gFonts);

    printer = new (HEAP_IWRAM, "BBWI", true) TextPrinter;
    textBuf = new (HEAP_EWRAM, "BWCW", true) u8[4 * BG_CHAR_SIZE + 31];
    this->tiles = (u8 *)(((u32)textBuf + 31) & ~31);
    this->map = new (HEAP_EWRAM, "BWSW", true) u16[4 * BG_MAP_SIZE / sizeof(u16)];
    CpuFastFill(0, BG_TILES(1, 0), TILE_SIZE_4BPP);

    /* without a language, the first language's text is used */
    u32 lang_idx = gSys.lang == LANG_NONE ? 0 : gSys.lang;
    u8 *text_ptr = gTextSaveError[lang_idx];
    u16 box_w = gSaveErrorScreenSizes[gSys.lang * 2];
    text_printer_setup(printer, this->tiles, box_w, 0, 0, 0, 1, 2, 5, 0);
    text_set_string(printer, 0, 72, text_ptr + 2);

    /* place markers are skipped, then the text is printed */
    do
    {
        if (printer->text[0] == TEXT_COMMAND && printer->text[1] == TEXT_CODE_PLACE && printer->text[2] == 1)
        {
            printer->text += 3;
        }
    } while (text_print_char(printer) != 0);

    /* the box of the text, centered, 16 rows high */
    u16 *map = this->map;
    u16 tile = 0xE001;
    s32 row;
    s32 col;

    for (row = 0; row < 16; row++)
    {
        map += (30 - box_w) / 2;
        for (col = 0; col < box_w; col++)
            *map++ = tile++;

        map += (30 - box_w) / 2 + 2;
    }

    /* the tiles and the map go to VRAM */
    CpuFastCopy(this->tiles, BG_TILES(1, 1), BG_CHAR_SIZE);
    CpuFastCopy(this->map, BG_MAP(4), BG_MAP_SIZE);

    REG_BUF_BG0CNT = BGCNT_PRIORITY(2) | BGCNT_CHARBASE(1) | BGCNT_SCREENBASE(4);
    REG_BUF_BG1CNT = BGCNT_PRIORITY(2) | BGCNT_CHARBASE(0) | BGCNT_SCREENBASE(28);
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 0;
    REG_BUF_BG1HOFS = 0;
    REG_BUF_BG1VOFS = 0;

    /* the notice opens in its popup window */
    open_popup();
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    REG_BUF_BLDY = 0;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_OBJ_ON | DISPCNT_WIN0_ON;
}

SaveErrorScreen::~SaveErrorScreen()
{
    delete[] windowMap;
    delete[] textBuf;
    delete[] map;
    delete[] printerCode;
    delete printer;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
}

/* The notice closes by itself after four seconds or with a button; then the title comes up. */
void SaveErrorScreen::run()
{
    switch (state)
    {
    case SAVE_ERROR_SHOW:
        if (window.step > 0)
        {
            popup_step(&window);
            break;
        }

        if (--timer != 0 && (gSys.keys[KEY_SLOT_PAD].pressed & (A_BUTTON | B_BUTTON | START_BUTTON)) == 0)
            break;

        gBgRequestPtr->win0On = 1;
        window.closing = 1;
        window.step = POPUP_STEPS - 1;
        state = SAVE_ERROR_CLOSE;
        break;

    case SAVE_ERROR_CLOSE:
        popup_step(&window);
        if (window.step != 0)
            break;

        delete this;
        new (HEAP_IWRAM, "OPEN", false) TitleScreen(8, "OPEN", TITLE_MENU_MARIO_BROS + 1);
        break;
    }
}

void SaveErrorScreen::open_popup()
{
    u8 w = gSaveErrorScreenSizes[gSys.lang * 2];
    u8 h = gSaveErrorScreenSizes[gSys.lang * 2 + 1];
    u8 x = 15 - w / 2, y = 10 - h / 2;

    popup_open(&window, windowMap, x, y, w, h, TILEMAP_PALETTE(14));
    gBgRequestPtr->outObj = 1;
}
