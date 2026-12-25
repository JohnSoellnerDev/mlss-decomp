/* The options menu with its pages, and the box that pops up over a screen. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "menu/format_screen.h"
#include "menu/menu_sprites.h"
#include "menu/options_menu.h"
#include "menu/title_screen.h"
#include "minigame/tile_ring.h"
#include "struct/io_shadow.h"
#include "struct/lang_text.h"
#include "struct/menu_sound.h"
#include "struct/save_file.h"
#include "struct/songs.h"
#include "struct/sys.h"
#include "struct/task.h"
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

extern const u8 gHeapTagOptionsSprites[];
extern const u8 gOptionsObjTiles[];
extern const u8 gOptionsMenuTilemap[];
extern const u8 gOptionsObjPalette[];
extern const u8 gOptionsObjPaletteGbPlayer[];

extern const u16 gOptionsSaveErrorSizes[];
extern const u8 gOptionsSaveErrorTextPos[];
extern const u8 gOptionsLanguageX[];

extern const u16 gOptionsOnOffTiles[];
extern const u16 gOptionsTitleTiles[];

#define TEXT_OPTIONS_SAVE_ERROR 0x110EC0 /* "Settings Save Error" */

/* ==========================================================================
 * Popup windows
 * ========================================================================== */

/* Draws the frame of a popup window, w by h tiles at tile (x, y), into the tile map, copies that to VRAM and
   starts to open the window. */
void popup_open(struct PopupWindow *window, u16 *map, u8 x, u8 y, u8 w, u8 h, u16 vram)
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

    MEM_FILL(0, map, BG_MAP_SIZE);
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
    WINDOW0_SHOWS(1, 1, 1, 1, 1, 0);
    OUTSIDE_SHOWS(0, 0, 1, 1, 1, 0);
    REG_BUF_DISPCNT |= DISPCNT_BG1_ON;
}

/* One frame of a popup window that opens or closes: window 0 shows it from its middle outwards, step/8 of it.
   Once it is open the whole screen shows again; once it is closed the frame's background is off. */
void popup_step(struct PopupWindow *win)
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

/* ==========================================================================
 * The menu
 * ========================================================================== */

/* In tiles */
#define OPTION_PAGE_WIDTH(lang, page)  gOptionPageSizes[(lang) * 6 + (page) * 2]
#define OPTION_PAGE_HEIGHT(lang, page) gOptionPageSizes[(lang) * 6 + (page) * 2 + 1]

static inline void options_menu_place_cursor(struct OptionsMenu *menu)
{
    menu->cursor->x = 40;
    menu->cursor->y = menu->item * 24 + 47;
}

/* One frame of an info page: its popup opens, then the text and the A button appear. */
#define OPTIONS_STEP_PAGE(menu, page)                                                                       \
    {                                                                                                       \
        s8 step;                                                                                            \
                                                                                                            \
        popup_step(&(menu)->window);                                                                        \
        step = (menu)->window.step;                                                                         \
        if (step == 6)                                                                                      \
        {                                                                                                   \
            dma_copy_or_queue((menu)->pageTiles + (page) * OPTION_PAGE_TILES, BG_TILES(1, 1),               \
                              OPTION_PAGE_TILES, 32, DMA_NEXT_VBLANK);                                      \
        }                                                                                                   \
        else if (step == 7)                                                                                 \
        {                                                                                                   \
            dma_copy_or_queue((menu)->pageMaps + (page) * OPTION_PAGE_MAP, BG_MAP(24), OPTION_PAGE_MAP * 2, \
                              32, DMA_NEXT_VBLANK);                                                         \
        }                                                                                                   \
        else if (step == 0)                                                                                 \
        {                                                                                                   \
            (menu)->cursor->x = (menu)->promptX + 6;                                                        \
            (menu)->cursor->y = (menu)->promptY + 7;                                                        \
            REG_BUF_DISPCNT |= DISPCNT_BG0_ON;                                                              \
        }                                                                                                   \
    }

/* Opens the options menu, or only its language window (mode 1) when the game starts for the first time. */
struct OptionsMenu *options_menu_create(struct OptionsMenu *menu, u8 prio, const u8 *tag, u32 mode)
{
    struct Task *child;
    s32 i;
    u16 *buf;
    u16 *map;
    u32 aligned;

    task_insert(&menu->task, prio, tag);
    menu->task.vtable = gOptionsMenuClass;

    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    REG_BUF_BLDY = 16;
    REG_BUF_DISPCNT = 0;
    frame_update();
    gSys.keys[0].interval = 8;
    menu->languageOnly = mode;
    gbplayer_link_open();

    child = heap_new(sizeof(struct Task), 0, gHeapTagOptionsSprites, 0);
    task_insert(child, 8, gHeapTagOptionsSprites);
    child->vtable = gOptionsMenuSpriteTaskClass;
    menu->oamTask = child;
    child->parent = &menu->task;

    menu->item = OPTION_ITEM_LANGUAGE;
    menu->timer = 16;
    menu->windowMap = NEW(heap_new_array(BG_MAP_SIZE, 1, gHeapTagPopupMap, 0));
    menu->lang = gSys.lang;
    menu->options = gSys.easySleep | (gSys.rumble << 1) | (gSaveFile->opts.autoSleep << 2);
    menu->inputDelay = 0;
    MEM_FILL(0, &menu->window, sizeof(menu->window));

    buf = heap_new_array(2 * BG_CHAR_SIZE, 1, gHeapTagOptionsGfx, 0);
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

    if (buf != NULL)
        heap_delete_array(buf);

    sprites_init(384 * TILE_SIZE_4BPP, 8, 0, 128);
    menu->cursor = sprite_new(5, SPRITE_SAVE_MENU, 1, -1, -1, -1, -1);
    sprite_set_anim(menu->cursor, 0, -1, NULL, 0);

    if (mode == 0)
    {
        sprite_turn_on(menu->cursor);
        menu->cursor->x = 40;
        menu->cursor->y = 47;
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
    menu->printerCode = NEW(heap_new_array(GLYPH_ROUTINES_SIZE, 0, gHeapTagPrinterCode, 1));
    text_printer_init(menu->printerCode, gFonts);
    menu->printer = NEW(heap_new(sizeof(struct TextPrinter), 0, gHeapTagPrinter, 1));
    menu->textBuf = NEW(heap_new_array(6 * OPTION_PAGE_TILES + 31, 1, gHeapTagTextTiles, 1));
    aligned = ALIGN_UP(menu->textBuf, 32);
    menu->itemTiles = (void *)aligned;
    menu->pageTiles = (void *)(aligned + 3 * OPTION_PAGE_TILES);

    menu->pageMaps = NEW(heap_new_array(3 * OPTION_PAGE_MAP * 2, 1, gHeapTagTextMap, 1));
    {
        u16 *row;
        s32 line;
        s32 k;

        for (row = menu->pageMaps + 160, line = 0, map = menu->pageMaps; line < 4; line++, row += 3 * 32)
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
    }

    CpuFastCopy(map, BG_MAP(26), BG_MAP_SIZE);
    CpuFastFill(0, BG_TILES(1, 0), TILE_SIZE_4BPP);
    options_menu_draw_items(menu, 0);
    MEM_FILL(0, menu->pageTiles, 3 * OPTION_PAGE_TILES);

    for (i = 1; i < 8; i++)
    {
        options_menu_draw_pages(menu, i);
        frame_update();
    }

    if (mode == 0)
    {
        gbplayer_link_open();
    }
    else
    {
        popup_open(&menu->window, menu->windowMap, 9, 4, 12, 13, VRAM_OFFSET(BG_MAP(25)));
        menu->langItem = menu->lang;
        menu->task.state = OPTIONS_LANGUAGE;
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

    return menu;
}

void options_menu_update(struct OptionsMenu *menu)
{
    s8 anim;

    switch (menu->task.state)
    {
    case OPTIONS_FADE_IN:
        menu->timer--;
        REG_BUF_BLDY = menu->timer;
        if (menu->timer == 0)
            menu->task.state = OPTIONS_SELECT;
        break;

    case OPTIONS_SELECT:
        if (menu->inputDelay > 0)
            menu->inputDelay--;

        if (menu->window.step > 0)
        {
            if (menu->window.step >= 1 && menu->window.step < POPUP_STEPS)
                options_menu_draw_pages(menu, POPUP_STEPS - menu->window.step);
            popup_step(&menu->window);
            break;
        }

        if (menu->inputDelay != 0)
            break;

        if (gSys.keys[0].pressed & A_BUTTON)
        {
            if (menu->item != OPTION_ITEM_LANGUAGE)
                break;

            popup_open(&menu->window, menu->windowMap, 9, 4, 12, 13, VRAM_OFFSET(BG_MAP(25)));
            menu->langItem = menu->lang;
            play_sound(SE_MENU_CONFIRM, -1);
            menu->task.state = OPTIONS_LANGUAGE;
            break;
        }

        if (gSys.keys[0].pressed & B_BUTTON)
        {
            if (options_menu_save(menu))
            {
                menu->timer = 16;
                music_set_volume(0, 0, 16);
                menu->task.state = OPTIONS_CLOSE;
                break;
            }

            menu->task.state = OPTIONS_SAVE_ERROR;
            break;
        }

        if (gSys.keys[0].fired & DPAD_UP)
        {
            menu->item--;
            if (menu->item < 0)
                menu->item = OPTION_ITEMS - 1;
            play_sound(SE_MENU_MOVE, -1);
        }
        else if (gSys.keys[0].fired & DPAD_DOWN)
        {
            menu->item++;
            if (menu->item >= OPTION_ITEMS)
                menu->item = 0;
            play_sound(SE_MENU_MOVE, -1);
        }

        menu->cursor->y = menu->item * 24 + 47;

        switch (menu->item)
        {
        case OPTION_ITEM_LANGUAGE:
            break;

        case OPTION_ITEM_EASY_SLEEP:
            if (BIT_IS_CLEAR(menu->options, 0))
            {
                if ((gSys.keys[0].pressed & DPAD_LEFT) == 0)
                    break;

                menu->options |= OPTION_EASY_SLEEP;
                options_menu_open_page(menu, OPTION_PAGE_WIDTH(menu->lang, 0),
                                       OPTION_PAGE_HEIGHT(menu->lang, 0));
                play_sound(SE_MENU_MOVE, -1);
                menu->task.state = OPTIONS_EASY_SLEEP_INFO;
                break;
            }

            if ((gSys.keys[0].pressed & DPAD_RIGHT) == 0)
                break;

            menu->options &= ~OPTION_EASY_SLEEP;
            play_sound(SE_MENU_MOVE, -1);
            break;

        case OPTION_ITEM_RUMBLE:
            if (gSys.gbPlayer != 1)
                break;

            if (!(menu->options & OPTION_RUMBLE))
            {
                if ((gSys.keys[0].pressed & DPAD_LEFT) == 0)
                    break;

                menu->options |= OPTION_RUMBLE;
                options_menu_open_page(menu, OPTION_PAGE_WIDTH(menu->lang, 1),
                                       OPTION_PAGE_HEIGHT(menu->lang, 1));
                play_sound(SE_MENU_MOVE, -1);
                menu->task.state = OPTIONS_RUMBLE_INFO;
                break;
            }

            if ((gSys.keys[0].pressed & DPAD_RIGHT) == 0)
                break;

            menu->options &= ~OPTION_RUMBLE;
            gSys.rumble = 0;
            play_sound(SE_MENU_MOVE, -1);
            break;

        case OPTION_ITEM_AUTO_SLEEP:
            if (!(menu->options & OPTION_AUTO_SLEEP))
            {
                if ((gSys.keys[0].pressed & DPAD_LEFT) == 0)
                    break;

                menu->options |= OPTION_AUTO_SLEEP;
                options_menu_open_page(menu, OPTION_PAGE_WIDTH(menu->lang, 2),
                                       OPTION_PAGE_HEIGHT(menu->lang, 2));
                play_sound(SE_MENU_MOVE, -1);
                menu->task.state = OPTIONS_AUTO_SLEEP_INFO;
                break;
            }

            if ((gSys.keys[0].pressed & DPAD_RIGHT) == 0)
                break;

            menu->options &= ~OPTION_AUTO_SLEEP;
            play_sound(SE_MENU_MOVE, -1);
            break;
        }
        break;

    case OPTIONS_LANGUAGE:
        if (menu->window.step == 0)
        {
            if (gSys.keys[0].pressed & (A_BUTTON | B_BUTTON))
            {
                if (!menu->languageOnly)
                {
                    options_menu_place_cursor(menu);

                    if (gSys.keys[0].pressed & A_BUTTON)
                    {
                        menu->lang = menu->langItem;
                        options_menu_draw_items(menu, 1);
                    }

                    POPUP_CLOSE(menu->window);
                    play_sound(SE_MENU_CONFIRM, -1);
                    menu->task.state = OPTIONS_SELECT;
                    break;
                }

                menu->lang = menu->langItem;

                if (options_menu_save(menu))
                {
                    POPUP_CLOSE(menu->window);
                    menu->task.state = OPTIONS_CLOSE;
                }
                else
                {
                    menu->task.state = OPTIONS_SAVE_ERROR;
                }

                play_sound(SE_MENU_CONFIRM, -1);
                sprite_turn_off(menu->cursor);
                break;
            }

            if (gSys.keys[0].fired & DPAD_UP)
            {
                if (menu->langItem == 0)
                    menu->langItem = 4;
                else
                    menu->langItem--;

                play_sound(SE_MENU_MOVE, -1);
            }
            else if (gSys.keys[0].fired & DPAD_DOWN)
            {
                if (menu->langItem == 4)
                    menu->langItem = 0;
                else
                    menu->langItem++;

                play_sound(SE_MENU_MOVE, -1);
            }

            menu->cursor->y = menu->langItem * 18 + 47;
            break;
        }

        popup_step(&menu->window);
        if (menu->window.step != 0)
            break;

        menu->cursor->x = 88;
        menu->cursor->y = menu->lang * 18 + 47;
        if (menu->languageOnly)
            sprite_turn_on(menu->cursor);
        break;

    case OPTIONS_EASY_SLEEP_INFO:
        if (menu->window.step == 0)
        {
            if ((gSys.keys[0].pressed & A_BUTTON) == 0)
                break;

            options_menu_place_cursor(menu);
            POPUP_CLOSE(menu->window);
            REG_BUF_DISPCNT &= ~DISPCNT_BG0_ON;
            play_sound(SE_MENU_CONFIRM, -1);

            menu->task.state = OPTIONS_SELECT;
            break;
        }

        OPTIONS_STEP_PAGE(menu, 0);
        break;

    case OPTIONS_RUMBLE_INFO:
        if (menu->window.step == 0)
        {
            if ((gSys.keys[0].pressed & A_BUTTON) == 0)
                break;

            options_menu_place_cursor(menu);
            POPUP_CLOSE(menu->window);
            REG_BUF_DISPCNT &= ~DISPCNT_BG0_ON;
            gSys.rumble = 1;
            menu->inputDelay = 16;
            rumble_start(0, 16, 0);
            play_sound(SE_MENU_CONFIRM, -1);

            menu->task.state = OPTIONS_SELECT;
            break;
        }

        OPTIONS_STEP_PAGE(menu, 1);
        break;

    case OPTIONS_AUTO_SLEEP_INFO:
        if (menu->window.step == 0)
        {
            if ((gSys.keys[0].pressed & A_BUTTON) == 0)
                break;

            options_menu_place_cursor(menu);
            POPUP_CLOSE(menu->window);
            REG_BUF_DISPCNT &= ~DISPCNT_BG0_ON;
            play_sound(SE_MENU_CONFIRM, -1);

            menu->task.state = OPTIONS_SELECT;
            break;
        }

        OPTIONS_STEP_PAGE(menu, 2);
        break;

    case OPTIONS_SAVE_ERROR:
        options_menu_draw_save_error(menu);
        options_menu_open_save_error(menu);
        menu->timer = 240;
        menu->task.state = OPTIONS_SAVE_ERROR_WAIT;
        break;

    case OPTIONS_SAVE_ERROR_WAIT:
        if (menu->window.step == 0)
        {
            if (--menu->timer != 0 && (gSys.keys[0].pressed & (A_BUTTON | B_BUTTON | START_BUTTON)) == 0)
                break;

            if (!menu->languageOnly)
            {
                menu->timer = 16;
                music_set_volume(0, 0, 16);
            }
            else
            {
                POPUP_CLOSE(menu->window);
            }

            menu->task.state = OPTIONS_CLOSE;
            break;
        }

        popup_step(&menu->window);
        anim = menu->window.step;
        if (anim == 6)
            dma_copy_or_queue(menu->pageTiles, BG_TILES(1, 1), OPTION_PAGE_TILES, 32, DMA_NEXT_VBLANK);
        else if (anim == 7)
            dma_copy_or_queue(menu->pageMaps, BG_MAP(24), OPTION_PAGE_MAP * 2, 32, DMA_NEXT_VBLANK);
        else if (anim == 0)
            REG_BUF_DISPCNT |= DISPCNT_BG0_ON;
        break;

    case OPTIONS_CLOSE:
        if (!menu->languageOnly)
        {
            menu->timer--;
            REG_BUF_BLDY = 16 - menu->timer;
            if (menu->timer != 0)
                break;

            if (menu != NULL)
                options_menu_free(menu, 3);
            title_init(heap_new(sizeof(struct TitleScreen), 0, gHeapTagTitleScreen, 0), 8,
                       gHeapTagTitleScreen, TITLE_AT_ENTRY(TITLE_MENU_OPTIONS));
            return;
        }

        popup_step(&menu->window);
        if (menu->window.step != 0)
            break;

        if (menu != NULL)
            options_menu_free(menu, 3);
        title_init(heap_new(sizeof(struct TitleScreen), 0, gHeapTagTitleScreen, 0), 8, gHeapTagTitleScreen,
                   TITLE_WITH_INTRO);
        return;
    }

    sprites_step_anims();
}

/* Takes the settings over and saves them. */
bool options_menu_save(struct OptionsMenu *menu)
{
    u32 rumble;

    gSys.lang = menu->lang;
    gSys.easySleep = menu->options & 1;
    rumble = (menu->options >> 1) & 1;
    gSys.rumble = rumble;
    gSaveFile->opts.lang = menu->lang;
    gSaveFile->opts.easySleep = menu->options & 1;
    gSaveFile->opts.rumble = (menu->options >> 1) & 1;
    gSaveFile->opts.autoSleep = (menu->options >> 2) & 1;

    return save_options_write();
}

/* ==========================================================================
 * Drawing
 * ========================================================================== */

/* Draws the menu's four items in the current language; queue: copies them to VRAM in the next VBlank instead
 * of at once. The rumble's item is grey unless the game runs on a Game Boy Player. */
void options_menu_draw_items(struct OptionsMenu *menu, u32 queue)
{
    s32 item;

    MEM_FILL(0, menu->itemTiles, OPTION_ITEM_TILES);

    for (item = 0; item < OPTION_ITEMS; item++)
    {
        if (gSys.gbPlayer != 1 && item == OPTION_ITEM_RUMBLE)
            text_printer_setup(menu->printer, menu->itemTiles, 32, 4, 0, 0, 1, 2, 7, 0);
        else
            text_printer_setup(menu->printer, menu->itemTiles, 32, 4, 0, 0, 1, 2, 5, 0);

        text_set_string(menu->printer, 0, item * 16 + 2, gOptionItemTexts[item][menu->lang] + 2);
        TEXT_PRINT_ALL(menu->printer);
    }

    if (queue)
        dma_copy_or_queue(menu->itemTiles, BG_TILES(0, 128), OPTION_ITEM_TILES, 32, DMA_NEXT_VBLANK);
    else
        CpuFastCopy(menu->itemTiles, BG_TILES(0, 128), OPTION_ITEM_TILES);
}

/* Draws the three info pages, each with a heading and a text. The work can be spread over frames: stage 1
 * clears the pages, 2-7 draw one text each; 0 does all. */
void options_menu_draw_pages(struct OptionsMenu *menu, s32 stage)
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
        MEM_FILL(0, menu->pageTiles, 3 * OPTION_PAGE_TILES);
        MEM_FILL(0, menu->pageMaps, 3 * OPTION_PAGE_MAP * 2);
        if (stage == 1)
            return;
    }

    for (line = (stage != 0) ? stage - 2 : 0; line <= ((stage != 0) ? stage - 2 : 5); line++)
    {
        page = line / 2;
        lang = menu->lang;
        headingText = gOptionPageTexts[page * 2][lang];
        bodyText = gOptionPageTexts[page * 2 + 1][lang];
        width = OPTION_PAGE_WIDTH(lang, page) - 4;
        height = OPTION_PAGE_HEIGHT(lang, page);
        headingY = gOptionPageTextY[lang * 6 + page * 2];
        bodyY = gOptionPageTextY[lang * 6 + page * 2 + 1];
        topY = SCREEN_HEIGHT / 2 - height * 4;
        margin = ((u8)width & 1) ? 4 : 0;

        isHeading = is_even(line);
        if (isHeading)
        {
            text_printer_setup(menu->printer, menu->pageTiles + page * OPTION_PAGE_TILES, (s16)width, margin,
                               0, 0, 1, 2, 5, 0);
            text_set_string(menu->printer, 0, headingY + topY, headingText + 2);
            TEXT_PRINT_ALL(menu->printer);
            map = menu->pageMaps + page * OPTION_PAGE_MAP;
            CENTRE_TEXT_MAP(map, (s16)width);
        }
        else
        {
            text_printer_setup(menu->printer, menu->pageTiles + page * OPTION_PAGE_TILES, (s16)width, margin,
                               0, 0, 1, 2, 5, 0);
            text_set_string(menu->printer, 0, topY + bodyY, bodyText + 2);
            TEXT_PRINT_ALL(menu->printer);
        }
    }
}

/* Draws "Settings Save Error" over the first info page. */
void options_menu_draw_save_error(struct OptionsMenu *menu)
{
    u32 lang;
    u16 yOffset;
    s16 boxWidth;
    const u8 *x;
    u16 y;
    u8 *text;
    u16 *map;

    MEM_FILL(0, menu->pageTiles, OPTION_PAGE_TILES);
    MEM_FILL(0, menu->pageMaps, OPTION_PAGE_MAP * 2);
    lang = menu->lang;
    boxWidth = gOptionsSaveErrorSizes[lang * 2];

    /* gOptionsSaveErrorTextPos: a pair of u16, x and y, for each language */
    yOffset = (lang * 2 + 1) * 2;
    x = &gOptionsSaveErrorTextPos[lang * 4];
    y = *(u16 *)(gOptionsSaveErrorTextPos + yOffset);
    text = TEXT_IN(lang, TEXT_OPTIONS_SAVE_ERROR);

    text_printer_setup(menu->printer, menu->pageTiles, boxWidth, *x, 0, 0, 1, 2, 5, 3);
    text_set_string(menu->printer, 0, y + 1, text + 2);
    TEXT_PRINT_ALL(menu->printer);
    map = menu->pageMaps;
    CENTRE_TEXT_MAP(map, boxWidth);
}

void options_menu_open_save_error(struct OptionsMenu *menu)
{
    u32 bits = ((u8 *)&menu->item)[-1] << 28; /* menu->lang in the top three */
    u8 w = gOptionsSaveErrorSizes[(bits >> 29) * 2];
    u8 h = gOptionsSaveErrorSizes[((u8)(bits >> 28) >> 1) * 2 + 1];
    u8 x = 15 - w / 2, y = 10 - h / 2;

    popup_open(&menu->window, menu->windowMap, x, y, w, h, VRAM_OFFSET(BG_MAP(25)));
}

#define LANGUAGE_TILES(lang) ((lang) * 16 + 40)

/* Writes a wide sprite, 32x8 (size 1) or 32x16 (size 2) pixels, and goes on to the next OAM entry */
#define PUT_WIDE_SPRITE(oam, x, y, size, tile, prio, palette) \
    {                                                         \
        (oam)[0] = (y) | 1 << 14;                             \
        (oam)[1] = (x) | (size) << 14;                        \
        (oam)[2] = (palette) << 12 | (prio) << 10 | (tile);   \
        (oam) += 4;                                           \
    }

/* The task that writes the sprites: the A button of an info page or the flags of the languages, then the
   headings, the chosen language and the buttons "on" and "off". */
void options_menu_draw_sprites(struct Task *task)
{
    struct OptionsMenu *menu = (struct OptionsMenu *)task->parent;
    u16 *oam = gSys.oamCur;
    u8 y = 64;
    s32 i;
    u16 palette;

    if (menu->window.step == 0)
    {
        switch (menu->task.state)
        {
        case OPTIONS_EASY_SLEEP_INFO:
        case OPTIONS_RUMBLE_INFO:
        case OPTIONS_AUTO_SLEEP_INFO:
            PUT_WIDE_SPRITE(oam, menu->promptX, menu->promptY, 2, 120, 0, 0);
            break;

        case OPTIONS_LANGUAGE:
            for (i = 0; i < 5; i++)
            {
                PUT_WIDE_SPRITE(oam, 88, 40 + i * 18, 2, LANGUAGE_TILES(i), 0, 0);
                PUT_WIDE_SPRITE(oam, 120, 40 + i * 18, 2, LANGUAGE_TILES(i) + 8, 0, 0);
            }
            break;
        }
    }

    sprites_draw();
    WRITE_OAM_NODES(oam);

    if (!menu->languageOnly)
    {
        PUT_WIDE_SPRITE(oam, gOptionsLanguageX[menu->lang], 40, 2, LANGUAGE_TILES(menu->lang), 3, 0);
        PUT_WIDE_SPRITE(oam, (u16)(gOptionsLanguageX[menu->lang] + 32), 40, 2, LANGUAGE_TILES(menu->lang) + 8,
                        3, 0);

        for (i = 0; i < 3; i++, y += 24)
        {
            if (gSys.gbPlayer != 1 && i == 1)
                palette = 1;
            else
                palette = BIT_IS_CLEAR(menu->options, i);

            PUT_WIDE_SPRITE(oam, 152, y, 2, gOptionsOnOffTiles[menu->lang], 3, palette);
            if (gSys.gbPlayer == 1 || i != 1)
                palette ^= 1;
            PUT_WIDE_SPRITE(oam, 176, y, 2, gOptionsOnOffTiles[menu->lang] + 8, 3, palette);
        }

        PUT_WIDE_SPRITE(oam, 32, 82, 1, 32, 3, 0);
        PUT_WIDE_SPRITE(oam, 64, 82, 1, 36, 3, 0);
        PUT_WIDE_SPRITE(oam, 32, 106, 1, 192, 3, 0);
        PUT_WIDE_SPRITE(oam, 64, 106, 1, 196, 3, 0);
        PUT_WIDE_SPRITE(oam, 16, 0, 2, gOptionsTitleTiles[menu->lang], 3, 1);
        PUT_WIDE_SPRITE(oam, 48, 0, 2, gOptionsTitleTiles[menu->lang] + 8, 3, 1);
    }

    gSys.oamCur = oam;
}
