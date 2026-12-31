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
#include "struct/menu_sound.h"
#include "struct/save_file.h"
#include "struct/songs.h"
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

/* The options menu */
extern u8 **gOptionItemTexts[];

extern u8 **gOptionPageTexts[];
extern u16 gOptionPageTextY[];
extern u16 gOptionPageSizes[];
extern const u8 gOptionsObjTiles[];
extern const u8 gOptionsMenuTilemap[];
extern const u8 gOptionsObjPalette[];
extern const u8 gOptionsObjPaletteGbPlayer[];
extern const u16 gOptionsSaveErrorSizes[];
extern const u8 gOptionsSaveErrorTextPos[];
extern const u8 gOptionsLanguageX[];
extern const u16 gOptionsOnOffTiles[];
extern const u16 gOptionsTitleTiles[];

extern u8 *const gTextOptionsSaveError[]; /* "Settings Save Error" */

/* The format screen */

extern u16 gFormatCursorX[];
extern u16 gFormatTextY[];
extern u16 gFormatPageSizes[];
extern u8 **gFormatPageTexts[]; /* of a page: one text per language */

#define FORMAT_TEXT_SIZE 256

/* What the screens say */
extern u8 *const gTextSaveError[]; /* "Failed to save MARIO BROS. data" */

/* The save error screen */

extern const u16 gSaveErrorScreenSizes[];

#define KEY_LEFT_RIGHT 0x30
#define SAVE_INDEX_END 0x400

/* Draws the frame of a popup window, w by h tiles at tile (x, y), into the tile map, copies that to VRAM and
   starts to open the window. */
static void popup_open(struct PopupWindow *window, u16 *map, u8 x, u8 y, u8 w, u8 h, u16 vram)
{
    s32 i;
    s32 j;
    s32 k;
    s32 l;
    u16 *top;
    u16 *bottom;
    u16 *left;
    u16 *right;
    u16 *row;

    gMemFill(0, map, BG_MAP_SIZE);
    map[y * 32 + x] = 104;
    map[y * 32 + x + w - 1] = 104 | TILEMAP_HFLIP;
    map[(y + h - 1) * 32 + x] = 104 | TILEMAP_VFLIP;
    map[(y + h - 1) * 32 + x + w - 1] = 104 | TILEMAP_HFLIP | TILEMAP_VFLIP;

    top = &map[y * 32 + x + 1];
    bottom = &map[(y + h - 1) * 32 + x + 1];
    for (i = 0; i < w - 2; i++)
    {
        *top++ = 105;
        *bottom++ = 105 | TILEMAP_VFLIP;
    }

    left = &map[(y + 1) * 32 + x];
    right = &map[(y + 1) * 32 + x + w - 1];
    for (j = 0; j < h - 2; j++)
    {
        *left = 106;
        *right = 106 | TILEMAP_HFLIP;
        left += 32;
        right += 32;
    }

    for (k = 0; k < h - 2; k++)
    {
        row = &map[(y + k + 1) * 32 + x + 1];
        for (l = 0; l < w - 2; l++)
            *row++ = 107;
    }

    dma_copy_or_queue(map, (void *)(VRAM + vram), BG_MAP_SIZE, 32, DMA_NEXT_VBLANK);

    window->closing = 0;
    window->step = 1;
    window->x = x * 8;
    window->y = y * 8;
    window->width = w * 8;
    window->height = h * 8;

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
static void popup_step(struct PopupWindow *win)
{
    u8 halfWidth;
    u8 halfHeight;

    if (win->step == 0)
        return;

    halfWidth = (win->width * win->step) / 16;
    halfHeight = (win->height * win->step) / 16;

    gBgRequestPtr->win0Right = win->x + (win->width >> 1) + halfWidth;
    gBgRequestPtr->win0Left = ((win->width >> 1) + win->x) - halfWidth;
    gBgRequestPtr->win0Bottom = halfHeight + ((win->height >> 1) + win->y);
    gBgRequestPtr->win0Top = ((win->height >> 1) + win->y) - halfHeight;

    if (!win->closing)
    {
        if (win->step == POPUP_STEPS)
        {
            gBgRequestPtr->win0On = 0;
            win->step = 0;
        }
        else
        {
            win->step = win->step + 1;
        }
    }
    else
    {
        if (--win->step == 0)
        {
            gBgRequestPtr->win0On = 0;
            REG_BUF_DISPCNT &= ~DISPCNT_BG1_ON;
        }
    }
}

OptionsMenuSpriteTask::OptionsMenuSpriteTask(u8 prio, const char *tag) : Task(prio, tag) {}

FormatScreenSpriteTask::FormatScreenSpriteTask(u8 prio, const char *tag) : Task(prio, tag) {}

/* Opens the options menu, or only its language window (mode 1) when the game starts for the first time. */
OptionsMenu::OptionsMenu(u8 prio, const char *tag, u32 mode) : Task(prio, tag)
{
    s32 i;
    u16 *buf;
    u16 *map;
    u32 aligned;

    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    REG_BUF_BLDY = 16;
    REG_BUF_DISPCNT = 0;
    frame_update();
    gSys.keys[0].interval = 8;
    languageOnly = mode;
    gbplayer_link_open();

    oamTask = new (0, "OTDR", 0) OptionsMenuSpriteTask(8, "OTDR");
    oamTask->parent = this;

    item = OPTION_ITEM_LANGUAGE;
    timer = 16;
    windowMap = new (1, "WINW", 0) u16[BG_MAP_SIZE / sizeof(u16)];
    lang = gSys.lang;
    options = gSys.easySleep | (gSys.rumble << 1) | (gSaveFile->opts.autoSleep << 2);
    inputDelay = 0;
    gMemFill(0, &window, sizeof(window));

    buf = new (1, "CGDW", 0) u16[2 * BG_CHAR_SIZE / sizeof(u16)];
    gRamDecompressRoutine(gOptionsBgTiles, buf);
    CpuFastCopy(buf, BG_TILES(0, 0), read_packed_length(gOptionsBgTiles));
    gRamDecompressRoutine(gOptionsObjTiles, buf);
    CpuFastCopy(buf, OBJ_TILES(0), read_packed_length(gOptionsObjTiles));

    if (mode == 0)
    {
        u16 *row;
        s32 count;

        CpuFastCopy(gOptionsMenuTilemap, buf, BG_MAP_SIZE);

        /* the boxes of the four items */
        for (row = buf + 160, count = 4; count != 0; count--, row += 3 * 32)
        {
            u16 *a;
            s32 k;

            row[4] = 1;
            row[32 + 4] = 3;

            row[25] = 1 | TILEMAP_HFLIP;
            row[32 + 25] = 3 | TILEMAP_HFLIP;
            a = row + 5;
            for (k = 0; k < 20; k++)
            {
                a[k] = 2;
                row[32 + 5 + k] = 17;
            }
        }

        CpuFastCopy(buf, BG_MAP(27), BG_MAP_SIZE);
    }

    delete[] buf;

    sprites_init(384 * TILE_SIZE_4BPP, 8, 0, 128);
    cursor = sprite_new(5, SPRITE_SAVE_MENU, 1, -1, -1, -1, -1);
    sprite_set_anim(cursor, 0, -1, NULL, 0);

    if (mode == 0)
    {
        sprite_turn_on(cursor);
        cursor->x = 40;
        cursor->y = 47;
    }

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

    if (mode == 1)
    {
        BG_PALETTE(0)[0] = RGB_WHITE;
    }

    gSys.objPalDirty = ALL_PALETTES;
    gSys.bgPalDirty = ALL_PALETTES;
    printerCode = new (0, "BBWF", 1) u8[glyph_routines_end - glyph_routines];
    text_printer_init(printerCode, gFonts);
    printer = new (0, "BBWI", 1) TextPrinter;
    textBuf = new (1, "BWCW", 1) u8[6 * OPTION_PAGE_TILES + 31];
    aligned = ((u32)textBuf + 31) & ~31;
    itemTiles = aligned;
    pageTiles = aligned + 3 * OPTION_PAGE_TILES;

    pageMaps = new (1, "BWSW", 1) u16[3 * OPTION_PAGE_MAP];
    u16 *row;
    s32 line;
    s32 k;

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

    CpuFastCopy(map, BG_MAP(26), BG_MAP_SIZE);
    CpuFastFill(0, BG_TILES(1, 0), TILE_SIZE_4BPP);
    draw_items(0);
    gMemFill(0, pageTiles, 3 * OPTION_PAGE_TILES);

    for (i = 1; i < 8; i++)
    {
        draw_pages(i);
        frame_update();
    }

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

    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 0;
    REG_BUF_BG1HOFS = 0;
    REG_BUF_BG1VOFS = 0;
    REG_BUF_BG2HOFS = 0;
    REG_BUF_BG2VOFS = 0;
    REG_BUF_BG3HOFS = 0;
    REG_BUF_BG3VOFS = 0;

    if (mode == 0)
    {
        REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
        music_play(0, SONG_FILE_SELECT, -1);
        music_set_volume(0, FULL_VOLUME, 16);
    }
    else
    {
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
    gSys.keys[0].interval = 2;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = BLDCNT_TGT1_OBJ;
}

/* Puts the cursor back to the option and closes the window */
static void cursor_back(struct OptionsMenu *menu)
{
    menu->cursor->x = 40;
    menu->cursor->y = menu->item * 24 + 47;

    gBgRequestPtr->win0On = 1;
    menu->window.closing = 1;
    menu->window.step = POPUP_STEPS - 1;

    REG_BUF_DISPCNT &= ~DISPCNT_BG0_ON;
}

void OptionsMenu::run()
{
    s8 anim;

    switch (state)
    {
    case OPTIONS_FADE_IN:
        timer--;
        REG_BUF_BLDY = timer;
        if (timer == 0)
            state = OPTIONS_SELECT;
        break;

    case OPTIONS_SELECT:
        if (inputDelay > 0)
            inputDelay--;

        if (window.step > 0)
        {
            if (window.step >= 1 && window.step < POPUP_STEPS)
                draw_pages(POPUP_STEPS - window.step);
            popup_step(&window);
            break;
        }

        if (inputDelay != 0)
            break;

        if (gSys.keys[0].pressed & A_BUTTON)
        {
            if (item != OPTION_ITEM_LANGUAGE)
                break;

            popup_open(&window, windowMap, 9, 4, 12, 13, VRAM_OFFSET(BG_MAP(25)));
            langItem = lang;
            play_sound(SE_MENU_CONFIRM, -1);
            state = OPTIONS_LANGUAGE;
            break;
        }

        if (gSys.keys[0].pressed & B_BUTTON)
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

        if (gSys.keys[0].fired & DPAD_UP)
        {
            item--;
            if (item < 0)
                item = OPTION_ITEMS - 1;
            play_sound(SE_MENU_MOVE, -1);
        }
        else if (gSys.keys[0].fired & DPAD_DOWN)
        {
            item++;
            if (item >= OPTION_ITEMS)
                item = 0;
            play_sound(SE_MENU_MOVE, -1);
        }

        cursor->y = item * 24 + 47;

        switch (item)
        {
        case OPTION_ITEM_LANGUAGE:
            break;

        case OPTION_ITEM_EASY_SLEEP:
            if (!(options & 1))
            {
                if ((gSys.keys[0].pressed & DPAD_LEFT) == 0)
                    break;

                options |= OPTION_EASY_SLEEP;
                open_page(gOptionPageSizes[lang * 6], gOptionPageSizes[lang * 6 + 1]);
                play_sound(SE_MENU_MOVE, -1);
                state = OPTIONS_EASY_SLEEP_INFO;
                break;
            }

            if ((gSys.keys[0].pressed & DPAD_RIGHT) == 0)
                break;

            options &= ~OPTION_EASY_SLEEP;
            play_sound(SE_MENU_MOVE, -1);
            break;

        case OPTION_ITEM_RUMBLE:
            if (gSys.gbPlayer != 1)
                break;

            if (!(options & OPTION_RUMBLE))
            {
                if ((gSys.keys[0].pressed & DPAD_LEFT) == 0)
                    break;

                options |= OPTION_RUMBLE;
                open_page(gOptionPageSizes[lang * 6 + 2], gOptionPageSizes[lang * 6 + 3]);
                play_sound(SE_MENU_MOVE, -1);
                state = OPTIONS_RUMBLE_INFO;
                break;
            }

            if ((gSys.keys[0].pressed & DPAD_RIGHT) == 0)
                break;

            options &= ~OPTION_RUMBLE;
            gSys.rumble = 0;
            play_sound(SE_MENU_MOVE, -1);
            break;

        case OPTION_ITEM_AUTO_SLEEP:
            if (!(options & OPTION_AUTO_SLEEP))
            {
                if ((gSys.keys[0].pressed & DPAD_LEFT) == 0)
                    break;

                options |= OPTION_AUTO_SLEEP;
                open_page(gOptionPageSizes[lang * 6 + 4], gOptionPageSizes[lang * 6 + 5]);
                play_sound(SE_MENU_MOVE, -1);
                state = OPTIONS_AUTO_SLEEP_INFO;
                break;
            }

            if ((gSys.keys[0].pressed & DPAD_RIGHT) == 0)
                break;

            options &= ~OPTION_AUTO_SLEEP;
            play_sound(SE_MENU_MOVE, -1);
            break;
        }
        break;

    case OPTIONS_LANGUAGE:
        if (window.step == 0)
        {
            if (gSys.keys[0].pressed & (A_BUTTON | B_BUTTON))
            {
                if (!languageOnly)
                {
                    cursor->x = 40;
                    cursor->y = item * 24 + 47;

                    if (gSys.keys[0].pressed & A_BUTTON)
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

            if (gSys.keys[0].fired & DPAD_UP)
            {
                if (langItem == 0)
                    langItem = 4;
                else
                    langItem--;

                play_sound(SE_MENU_MOVE, -1);
            }
            else if (gSys.keys[0].fired & DPAD_DOWN)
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

        popup_step(&window);
        if (window.step != 0)
            break;

        cursor->x = 88;
        cursor->y = lang * 18 + 47;
        if (languageOnly)
            sprite_turn_on(cursor);
        break;

    case OPTIONS_EASY_SLEEP_INFO:
        if (window.step == 0)
        {
            if ((gSys.keys[0].pressed & A_BUTTON) == 0)
                break;

            cursor_back(this);
            play_sound(SE_MENU_CONFIRM, -1);

            state = OPTIONS_SELECT;
            break;
        }

        s8 step;

        popup_step(&window);
        step = window.step;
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
            cursor->x = promptX + 6;
            cursor->y = promptY + 7;
            REG_BUF_DISPCNT |= DISPCNT_BG0_ON;
        }

        break;

    case OPTIONS_RUMBLE_INFO:
        if (window.step == 0)
        {
            if ((gSys.keys[0].pressed & A_BUTTON) == 0)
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
            if ((gSys.keys[0].pressed & A_BUTTON) == 0)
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
        draw_save_error();
        open_save_error();
        timer = 240;
        state = OPTIONS_SAVE_ERROR_WAIT;
        break;

    case OPTIONS_SAVE_ERROR_WAIT:
        if (window.step == 0)
        {
            if (--timer != 0 && (gSys.keys[0].pressed & (A_BUTTON | B_BUTTON | START_BUTTON)) == 0)
                break;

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
        anim = window.step;
        if (anim == 6)
            dma_copy_or_queue(pageTiles, BG_TILES(1, 1), OPTION_PAGE_TILES, 32, DMA_NEXT_VBLANK);
        else if (anim == 7)
            dma_copy_or_queue(pageMaps, BG_MAP(24), OPTION_PAGE_MAP * 2, 32, DMA_NEXT_VBLANK);
        else if (anim == 0)
            REG_BUF_DISPCNT |= DISPCNT_BG0_ON;
        break;

    case OPTIONS_CLOSE:
        if (!languageOnly)
        {
            timer--;
            REG_BUF_BLDY = 16 - timer;
            if (timer != 0)
                break;

            delete this;

            new (0, "OPEN", 0) TitleScreen(8, "OPEN", TITLE_MENU_OPTIONS + 1);
            return;
        }

        popup_step(&window);
        if (window.step != 0)
            break;

        delete this;

        new (0, "OPEN", 0) TitleScreen(8, "OPEN", TITLE_WITH_INTRO);
        return;
    }

    sprites_step_anims();
}

/* Takes the settings over and saves them. */
bool OptionsMenu::save()
{
    u32 rumble;

    gSys.lang = lang;
    gSys.easySleep = options & 1;
    rumble = (options >> 1) & 1;
    gSys.rumble = rumble;
    gSaveFile->opts.lang = lang;
    gSaveFile->opts.easySleep = options & 1;
    gSaveFile->opts.rumble = (options >> 1) & 1;
    gSaveFile->opts.autoSleep = options >> 2;

    return save_options_write();
}

/* Prints the whole text; places in it are left out */
static void print_text(struct OptionsMenu *menu)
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

/* Draws the menu's four items in the current language; queue: copies them to VRAM in the next VBlank instead
 * of at once. The rumble's item is grey unless the game runs on a Game Boy Player. */
void OptionsMenu::draw_items(u32 queue)
{
    s32 item;

    gMemFill(0, itemTiles, OPTION_ITEM_TILES);

    for (item = 0; item < OPTION_ITEMS; item++)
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

/* Draws the three info pages, each with a heading and a text. The work can be spread over frames: stage 1
 * clears the pages, 2-7 draw one text each; 0 does all. */
void OptionsMenu::draw_pages(s32 stage)
{
    s32 line;
    s32 page;
    u32 lang;
    u8 *headingText;
    u8 *bodyText;
    u16 width;
    s16 height;
    u16 headingY;
    u16 bodyY;
    u16 topY;
    u32 margin;
    u8 isHeading;
    u16 *map;

    if (stage <= 1)
    {
        gMemFill(0, pageTiles, 3 * OPTION_PAGE_TILES);
        gMemFill(0, pageMaps, 3 * OPTION_PAGE_MAP * 2);
        if (stage == 1)
            return;
    }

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
        margin = ((u8)width & 1) ? 4 : 0;

        isHeading = !(line & 1);
        if (isHeading)
        {
            text_printer_setup(printer, pageTiles + page * OPTION_PAGE_TILES, (s16)width, margin, 0, 0, 1, 2,
                               5, 0);
            text_set_string(printer, 0, headingY + topY, headingText + 2);

            print_text(this);
            map = pageMaps + page * OPTION_PAGE_MAP;

            u16 tile = 0xE001;
            s32 row;
            s32 col;

            for (row = 0; row < 16; row++)
            {
                map += (30 - (s16)width) / 2;
                for (col = 0; col < (s16)width; col++)
                    *map++ = tile++;

                map += (30 - (s16)width) / 2 + 2;
            }
        }
        else
        {
            text_printer_setup(printer, pageTiles + page * OPTION_PAGE_TILES, (s16)width, margin, 0, 0, 1, 2,
                               5, 0);
            text_set_string(printer, 0, topY + bodyY, bodyText + 2);

            print_text(this);
        }
    }
}

/* Draws "Settings Save Error" over the first info page. */
void OptionsMenu::draw_save_error()
{
    u32 lang;
    u16 yOffset;
    s16 boxWidth;
    const u8 *x;
    u16 y;
    u8 *text;
    u16 *map;

    gMemFill(0, pageTiles, OPTION_PAGE_TILES);
    gMemFill(0, pageMaps, OPTION_PAGE_MAP * 2);
    lang = this->lang;
    boxWidth = gOptionsSaveErrorSizes[lang * 2];

    /* gOptionsSaveErrorTextPos: a pair of u16, x and y, for each language */
    yOffset = (lang * 2 + 1) * 2;
    x = &gOptionsSaveErrorTextPos[lang * 4];
    y = *(u16 *)(gOptionsSaveErrorTextPos + yOffset);
    text = gTextOptionsSaveError[lang];

    text_printer_setup(printer, pageTiles, boxWidth, *x, 0, 0, 1, 2, 5, 3);
    text_set_string(printer, 0, y + 1, text + 2);

    print_text(this);
    map = pageMaps;

    u16 tile = 0xE001;
    s32 row;
    s32 col;

    for (row = 0; row < 16; row++)
    {
        map += (30 - boxWidth) / 2;
        for (col = 0; col < boxWidth; col++)
            *map++ = tile++;

        map += (30 - boxWidth) / 2 + 2;
    }
}

void OptionsMenu::open_save_error()
{
    s8 lang;
    u8 w;
    u8 h;
    u8 x;
    u8 y;

    lang = this->lang;
    w = gOptionsSaveErrorSizes[lang * 2];
    lang = this->lang;
    h = gOptionsSaveErrorSizes[lang * 2 + 1];
    x = 15 - w / 2;
    y = 10 - h / 2;
    popup_open(&window, windowMap, x, y, w, h, VRAM_OFFSET(BG_MAP(25)));
}

/* The task that writes the sprites: the A button of an info page or the flags of the languages, then the
   headings, the chosen language and the buttons "on" and "off". */
void OptionsMenuSpriteTask::run()
{
    struct OptionsMenu *menu = (struct OptionsMenu *)parent;
    u16 *oam = gSys.oamCur;
    u8 y = 64;
    s32 i;
    u16 palette;

    if (menu->window.step == 0)
    {
        switch (menu->state)
        {
        case OPTIONS_EASY_SLEEP_INFO:
        case OPTIONS_RUMBLE_INFO:
        case OPTIONS_AUTO_SLEEP_INFO:

            oam[0] = menu->promptY | OAM_WIDE;
            oam[1] = menu->promptX | OAM_SIZE(2);
            oam[2] = 120;
            oam += 4;

            break;

        case OPTIONS_LANGUAGE:
            for (i = 0; i < 5; i++)
            {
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

        for (i = 0; i < 3; i++, y += 24)
        {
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

/* Opens the format screen and draws its five pages. */
FormatScreen::FormatScreen(u8 prio, const char *tag) : Task(prio, tag)
{
    u8 *text;
    void *gfx;
    u16 *map;
    s32 i;
    s32 page;
    u32 lang;
    u8 *source;
    u16 y;
    s16 boxW;

    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    REG_BUF_BLDY = 16;
    REG_BUF_DISPCNT = 0;
    frame_update();
    gSys.keys[0].interval = 2;
    gSys.oamSwap = 1;
    gSys.cpuCopy = 1;

    if (gSys.lang == LANG_NONE)
        gSys.lang = LANG_FRENCH;

    oamTask = new (0, "BIDR", 0) FormatScreenSpriteTask(8, "BIDR");
    oamTask->parent = this;

    answerNo = 1;
    nextBlock = 0;
    timer = 16;
    windowMap = new (1, "WINW", 0) u16[BG_MAP_SIZE / sizeof(u16)];

    gfx = new (1, "CGDW", 0) u16[2 * BG_CHAR_SIZE / sizeof(u16)];
    gRamDecompressRoutine(gOptionsBgTiles, gfx);
    CpuFastCopy(gfx, BG_TILES(0, 0), read_packed_length(gOptionsBgTiles));
    delete[] gfx;

    map = new (1, "SCDW", 1) u16[BG_MAP_SIZE / sizeof(u16)];
    for (i = 0; i < 16; i++)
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

    BG_PALETTE(0)[0] = RGB_WHITE;
    gSys.bgPalDirty = ALL_PALETTES;
    printerCode = new (0, "BBWF", 1) u8[glyph_routines_end - glyph_routines];
    text_printer_init(printerCode, gFonts);
    printer = new (0, "BBWI", 1) TextPrinter;
    textBuf = new (1, "BWCW", 1) u8[5 * FORMAT_PAGE_TILES + 31];
    pageTiles = ((u32)textBuf + 31) & ~31;
    pageMaps = new (1, "BWSW", 1) u16[5 * FORMAT_PAGE_MAP];
    CpuFastFill(0, BG_TILES(1, 0), TILE_SIZE_4BPP);

    text = new (0, "STRW", 0) u8[FORMAT_TEXT_SIZE];
    for (page = 0; page < 5; page++)
    {
        lang = gSys.lang;
        y = gFormatTextY[(lang * 5) + page];
        boxW = gFormatPageSizes[(lang * 10) + (page * 2)];
        source = gFormatPageTexts[page][lang];

        text[0] = TEXT_COMMAND;
        text[1] = 0x35;
        CpuCopy16(source + 2, text + 2, FORMAT_TEXT_SIZE - 2);
        text_printer_setup(printer, pageTiles + (page * FORMAT_PAGE_TILES), boxW, 0, 0, 0, 1, 2, 5, 3);
        text_set_string(printer, 0, y, text);

        do
        {
            if (printer->text[0] == TEXT_COMMAND && printer->text[1] == TEXT_CODE_PLACE &&
                printer->text[2] == 1)
            {
                printer->text += 3;
            }
        } while (text_print_char(printer) != 0);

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
    open_popup(gFormatPageSizes[gSys.lang * 10], gFormatPageSizes[(gSys.lang * 10) + 1]);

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
    gSys.keys[0].interval = 2;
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
    case FORMAT_ASK:
        if (window.step > 0)
        {
            popup_step(&window);
            if (window.step == 0)
            {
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
        else if (gSys.keys[0].pressed & A_BUTTON)
        {
            gBgRequestPtr->win0On = 1;
            window.closing = 1;
            window.step = POPUP_STEPS - 1;

            play_sound(SE_MENU_CONFIRM, -1);
            if (answerNo)
                state = FORMAT_CLOSE;
        }
        else if (gSys.keys[0].pressed & KEY_LEFT_RIGHT)
        {
            answerNo ^= 1;
            play_sound(SE_MENU_MOVE, -1);
        }

        cursor->x = !answerNo ? gFormatCursorX[gSys.lang * 2] : gFormatCursorX[gSys.lang * 2 + 1];
        break;

    case FORMAT_ASK_AGAIN:
        if (window.step > 0)
        {
            popup_step(&window);
            if (window.step == 1)
            {
                if (window.closing)
                {
                    dma_copy_or_queue(pageTiles + 2 * FORMAT_PAGE_TILES, BG_TILES(1, 1), FORMAT_PAGE_TILES, 0,
                                      32);
                    dma_copy_or_queue(pageMaps + 2 * FORMAT_PAGE_MAP, BG_MAP(4), FORMAT_PAGE_MAP * 2, 0, 32);
                }
            }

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
        else if (gSys.keys[0].pressed & A_BUTTON)
        {
            gBgRequestPtr->win0On = 1;
            window.closing = 1;
            window.step = POPUP_STEPS - 1;

            play_sound(SE_MENU_CONFIRM, -1);
            if (answerNo)
                state = FORMAT_CLOSE;
        }
        else if (gSys.keys[0].pressed & KEY_LEFT_RIGHT)
        {
            answerNo ^= 1;
            play_sound(SE_MENU_MOVE, -1);
        }

        cursor->x = !answerNo ? gFormatCursorX[gSys.lang * 2] : gFormatCursorX[gSys.lang * 2 + 1];
        break;

    case FORMAT_RUN:
        if (window.step > 0)
        {
            s32 frames;

            popup_step(&window);
            frames = window.step;
            if (frames != 0)
                break;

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

        nextIndex = save_image_write_blocks(nextBlock, 8);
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

        nextBlock = nextIndex;
        gBgRequestPtr->win1Right = nextBlock / 8 + 56;
        if (nextBlock != SAVE_INDEX_END)
            break;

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
        if (--timer == 0 || (gSys.keys[0].pressed & (A_BUTTON | B_BUTTON | START_BUTTON)))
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

    case FORMAT_CLOSE:
        popup_step(&window);
        if (window.step != 0)
            break;

        delete this;
        new (0, "OPEN", 0) Logos(8, "COMP");
        return;
    }

    sprites_step_anims();
}

/* Opens the popup of an info page, w by h tiles, in the middle of the screen; the A button sits at its bottom
   edge. */
void OptionsMenu::open_page(s32 w, s32 h)
{
    u8 left;
    u8 top;

    left = 15 - w / 2;
    top = 10 - h / 2;
    popup_open(&window, windowMap, left, top, w, h, VRAM_OFFSET(BG_MAP(25)));
    promptX = (left << 3) + (w << 2) - 16;
    promptY = ((top + h) << 3) - 22;
}

/* Opens a popup of width by height tiles in the middle of the screen. */
void FormatScreen::open_popup(s32 width, s32 height)
{
    u32 left;
    u32 top;

    left = 15 - width / 2;
    top = 10 - height / 2;
    popup_open(&window, windowMap, left, top, width, height, TILEMAP_PALETTE(14));
    gBgRequestPtr->outObj = 1;
}

/* The task that writes the sprites */
void FormatScreenSpriteTask::run()
{
    u16 *oam;

    oam = gSys.oamCur;
    sprites_draw();
    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
    oam = gWriteOamNodes(gObjLists.oamNodes, oam);

    gSys.oamCur = oam;
}

SaveErrorScreen::SaveErrorScreen(u32 prio, const char *tag) : Task(prio & 0xFF, tag)
{
    void *tiles;
    u32 lang_idx;
    u8 *text_ptr;
    u16 box_w;
    u16 *map;

    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    REG_BUF_BLDY = 16;
    REG_BUF_DISPCNT = 0;
    frame_update();
    timer = 240;
    windowMap = new (1, "WINW", 0) u16[BG_MAP_SIZE / sizeof(u16)];

    tiles = new (1, "CGDW", 0) u16[2 * BG_CHAR_SIZE / sizeof(u16)];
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

    printerCode = new (0, "BBWF", 1) u8[glyph_routines_end - glyph_routines];
    text_printer_init(printerCode, gFonts);
    printer = new (0, "BBWI", 1) TextPrinter;
    textBuf = new (1, "BWCW", 1) u8[4 * BG_CHAR_SIZE + 31];
    this->tiles = ((u32)textBuf + 31) & ~31;
    this->map = new (1, "BWSW", 1) u16[4 * BG_MAP_SIZE / sizeof(u16)];
    CpuFastFill(0, BG_TILES(1, 0), TILE_SIZE_4BPP);

    lang_idx = gSys.lang == LANG_NONE ? 0 : gSys.lang;
    text_ptr = gTextSaveError[lang_idx];
    box_w = gSaveErrorScreenSizes[gSys.lang * 2];
    text_printer_setup(printer, this->tiles, box_w, 0, 0, 0, 1, 2, 5, 0);
    text_set_string(printer, 0, 72, text_ptr + 2);

    do
    {
        if (printer->text[0] == TEXT_COMMAND && printer->text[1] == TEXT_CODE_PLACE && printer->text[2] == 1)
        {
            printer->text += 3;
        }
    } while (text_print_char(printer) != 0);
    map = this->map;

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

    CpuFastCopy(this->tiles, BG_TILES(1, 1), BG_CHAR_SIZE);
    CpuFastCopy(this->map, BG_MAP(4), BG_MAP_SIZE);

    REG_BUF_BG0CNT = BGCNT_PRIORITY(2) | BGCNT_CHARBASE(1) | BGCNT_SCREENBASE(4);
    REG_BUF_BG1CNT = BGCNT_PRIORITY(2) | BGCNT_CHARBASE(0) | BGCNT_SCREENBASE(28);
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 0;
    REG_BUF_BG1HOFS = 0;
    REG_BUF_BG1VOFS = 0;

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

        if (--timer != 0 && (gSys.keys[0].pressed & (A_BUTTON | B_BUTTON | START_BUTTON)) == 0)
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

        new (0, "OPEN", 0) TitleScreen(8, "OPEN", TITLE_MENU_MARIO_BROS + 1);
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
