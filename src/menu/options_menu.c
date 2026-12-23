/* The options menu with its pages, and the box that pops up over a screen. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "menu/format_screen.h"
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
#include "system/dma_queue.h"
#include "system/gbplayer.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/save.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/umull_high.h"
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

/* Draws the frame of a popup window, w by h tiles at tile (x, y), into the tile map, copies that to VRAM and
   starts to open the window. */
void popup_open(struct PopupWindow *window, u16 *map, u8 x, u8 y, s32 wArg, s32 hArg, s32 vramArg)
{
    u8 w = wArg;
    u8 h = hArg;
    u16 vram = vramArg;
    s32 i;
    s32 j;
    s32 k;
    s32 l;
    u16 *top;
    u16 *bottom;
    u16 *left;
    u16 *right;
    u16 *row;

    MEM_FILL(0, map, 0x800);
    map[y * 32 + x] = 0x68;
    map[y * 32 + x + w - 1] = 0x468;
    map[(y + h - 1) * 32 + x] = 0x868;
    map[(y + h - 1) * 32 + x + w - 1] = 0xC68;
    top = &map[y * 32 + x + 1];
    bottom = &map[(y + h - 1) * 32 + x + 1];
    for (i = 0; i < w - 2; i++)
    {
        *top++ = 0x69;
        *bottom++ = 0x869;
    }
    left = &map[(y + 1) * 32 + x];
    right = &map[(y + 1) * 32 + x + w - 1];
    for (j = 0; j < h - 2; j++)
    {
        *left = 0x6A;
        *right = 0x46A;
        left += 32;
        right += 32;
    }
    for (k = 0; k < h - 2; k++)
    {
        row = &map[(y + k + 1) * 32 + x + 1];
        for (l = 0; l < w - 2; l++)
            *row++ = 0x6B;
    }
    dma_copy_or_queue(map, (void *)(VRAM + vram), 0x800, 0x20, 0);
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
    s32 step;
    s32 next;
    u32 width;
    u8 halfWidth;
    u8 halfHeight;

    if (win->step == 0)
        return;
    width = win->width;
    step = win->step;
    halfWidth = (s32)(width * step) / 16;
    halfHeight = (win->height * step) / 16;

    gBgRequestPtr->win0Right = halfWidth + ((width >> 1) + win->x);
    gBgRequestPtr->win0Left = ((win->width >> 1) + win->x) - halfWidth;
    gBgRequestPtr->win0Bottom = halfHeight + ((win->height >> 1) + win->y);
    gBgRequestPtr->win0Top = ((win->height >> 1) + win->y) - halfHeight;

    if (!win->closing)
    {
        if (win->step == 8)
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
        next = (u8)win->step - 1;
        win->step = next;
        if ((next << 24) == 0)
        {
            gBgRequestPtr->win0On = 0;
            REG_BUF_DISPCNT &= ~DISPCNT_BG1_ON;
        }
    }
}

/* In tiles */
#define OPTION_PAGE_WIDTH(lang, page) gOptionPageSizes[(lang) * 6 + (page) * 2]
#define OPTION_PAGE_HEIGHT(lang, page) gOptionPageSizes[(lang) * 6 + (page) * 2 + 1]

static inline void options_menu_place_cursor(struct OptionsMenu *menu)
{
    menu->cursor->x = 0x28;
    menu->cursor->y = menu->item * 24 + 0x2F;
}

/* One frame of an info page: its popup opens, then the text and the A button appear. */
#define OPTIONS_STEP_PAGE(menu, page)                                                                       \
    {                                                                                                       \
        s8 step;                                                                                            \
                                                                                                            \
        popup_step(&(menu)->window);                                                                        \
        step = (menu)->window.step;                                                                         \
        if (step == 6)                                                                                      \
            dma_copy_or_queue((menu)->pageTiles + (page) * OPTION_PAGE_TILES, BG_TILES(1, 1),               \
                              OPTION_PAGE_TILES, 0x20, 0);                                                  \
        else if (step == 7)                                                                                 \
            dma_copy_or_queue((menu)->pageMaps + (page) * OPTION_PAGE_MAP, BG_MAP(24), OPTION_PAGE_MAP * 2, \
                              0x20, 0);                                                                     \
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
    menu->windowMap = heap_new_array(0x800, 1, gHeapTagPopupMap, 0);
    menu->lang = gSys.lang;
    menu->options = gSys.easySleep | (gSys.rumble << 1) | (gSaveFile->opts.autoSleep << 2);
    menu->inputDelay = 0;
    MEM_FILL(0, &menu->window, sizeof(menu->window));
    buf = heap_new_array(0x8000, 1, gHeapTagOptionsGfx, 0);
    gRamDecompressRoutine(gOptionsBgTiles, buf);
    CpuFastCopy(buf, BG_TILES(0, 0), read_packed_length(gOptionsBgTiles));
    gRamDecompressRoutine(gOptionsObjTiles, buf);
    CpuFastCopy(buf, OBJ_TILES(0), read_packed_length(gOptionsObjTiles));
    if (mode == 0)
    {
        u16 *row;
        s32 count;

        CpuFastCopy(gOptionsMenuTilemap, buf, 0x800);
        /* the boxes of the four items */
        for (row = buf + 0xA0, count = 4; count != 0; count--, row += 0x60)
        {
            u16 *a;
            u16 *b;
            s32 k;

            row[4] = 1;
            row[0x24] = 3;
            row[0x19] = 0x401;
            row[0x39] = 0x403;
            b = row + 0x25;
            a = row + 5;
            for (k = 0; k < 20; k++)
            {
                a[k] = 2;
                b[k] = 0x11;
            }
        }

        CpuFastCopy(buf, BG_MAP(27), 0x800);
    }
    if (buf != NULL)
        heap_delete_array(buf);
    sprites_init(0x3000, 8, 0, 0x80);
    menu->cursor = sprite_new(5, 0x6005, 1, -1, -1, -1, -1);
    sprite_set_anim(menu->cursor, 0, -1, NULL, 0);
    if (mode == 0)
    {
        sprite_turn_on(menu->cursor);
        menu->cursor->x = 0x28;
        menu->cursor->y = 0x2F;
    }
    if (gSys.gbPlayer == 0)
    {
        CpuFastCopy(gOptionsObjPalette, OBJ_PALETTE(0), 0x40);
        CpuFastCopy(gOptionsBgPalette, BG_PALETTE(0), 0x1E0);
    }
    else
    {
        CpuFastCopy(gOptionsObjPaletteGbPlayer, OBJ_PALETTE(0), 0x40);
        CpuFastCopy(gOptionsBgPaletteGbPlayer, BG_PALETTE(0), 0x1E0);
    }
    if (mode == 1)
    {
        BG_PALETTE(0)[0] = 0x7FFF;
    }
    gSys.objPalDirty = 0xFFFF;
    gSys.bgPalDirty = 0xFFFF;
    menu->printerCode = heap_new_array((u32)umull_high - (u32)iwram_overlay, 0, gHeapTagPrinterCode, 1);
    text_printer_init(menu->printerCode, gFonts);
    menu->printer = heap_new(sizeof(struct TextPrinter), 0, gHeapTagPrinter, 1);
    menu->textBuf = heap_new_array(6 * OPTION_PAGE_TILES + 0x1F, 1, gHeapTagTextTiles, 1);
    aligned = ALIGN_UP(menu->textBuf, 32);
    menu->itemTiles = (void *)aligned;
    menu->pageTiles = (void *)(aligned + 3 * OPTION_PAGE_TILES);
    menu->pageMaps = heap_new_array(3 * OPTION_PAGE_MAP * 2, 1, gHeapTagTextMap, 1);
    {
        u16 *row;
        s32 line;
        s32 k;

        for (row = menu->pageMaps + 0xA0, line = 0, map = menu->pageMaps; line < 4; line++, row += 0x60)
        {
            u16 tile = (line * 0x40 + 0x80) | 0xE000;

            u16 *bottom = row + 0x24;
            u16 *top = row + 4;

            for (k = 0; k < 22; k++, tile++)
            {
                top[k] = tile;
                bottom[k] = tile + 0x20;
            }
        }
    }
    CpuFastCopy(map, BG_MAP(26), 0x800);
    CpuFastFill(0, BG_TILES(1, 0), 0x20);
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
        popup_open(&menu->window, menu->windowMap, 9, 4, 0xC, 0xD, 0xC800);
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
        music_set_volume(0, 0xFF, 0x10);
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
            if ((u8)(menu->window.step - 1) <= 6)
                options_menu_draw_pages(menu, 8 - menu->window.step);
            popup_step(&menu->window);
            break;
        }
        if (menu->inputDelay != 0)
            break;
        if (gSys.keys[0].pressed & A_BUTTON)
        {
            if (menu->item != OPTION_ITEM_LANGUAGE)
                break;
            popup_open(&menu->window, menu->windowMap, 9, 4, 0xC, 0xD, 0xC800);
            menu->langItem = menu->lang;
            play_sound(SE_MENU_CONFIRM, -1);
            menu->task.state = OPTIONS_LANGUAGE;
            break;
        }
        if (gSys.keys[0].pressed & B_BUTTON)
        {
            if ((u8)options_menu_save(menu))
            {
                menu->timer = 0x10;
                music_set_volume(0, 0, 0x10);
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
        menu->cursor->y = menu->item * 24 + 0x2F;
        switch (menu->item)
        {
        case OPTION_ITEM_LANGUAGE:
            break;
        case OPTION_ITEM_EASY_SLEEP:
            if ((menu->options ^ 1) & 1)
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
                if ((u8)options_menu_save(menu))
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
            menu->cursor->y = menu->langItem * 18 + 0x2F;
            break;
        }
        popup_step(&menu->window);
        if (menu->window.step != 0)
            break;
        menu->cursor->x = 0x58;
        menu->cursor->y = menu->lang * 18 + 0x2F;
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
            menu->inputDelay = 0x10;
            rumble_start(0, 0x10, 0);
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
        menu->timer = 0xF0;
        menu->task.state = OPTIONS_SAVE_ERROR_WAIT;
        break;

    case OPTIONS_SAVE_ERROR_WAIT:
        if (menu->window.step == 0)
        {
            if (--menu->timer != 0 && (gSys.keys[0].pressed & (A_BUTTON | B_BUTTON | START_BUTTON)) == 0)
                break;
            if (!menu->languageOnly)
            {
                menu->timer = 0x10;
                music_set_volume(0, 0, 0x10);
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
            dma_copy_or_queue(menu->pageTiles, BG_TILES(1, 1), OPTION_PAGE_TILES, 0x20, 0);
        else if (anim == 7)
            dma_copy_or_queue(menu->pageMaps, BG_MAP(24), OPTION_PAGE_MAP * 2, 0x20, 0);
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
            title_init(heap_new(0xE4, 0, gHeapTagTitleScreen, 0), 8, gHeapTagTitleScreen, 3);
            return;
        }
        popup_step(&menu->window);
        if (menu->window.step != 0)
            break;
        if (menu != NULL)
            options_menu_free(menu, 3);
        title_init(heap_new(0xE4, 0, gHeapTagTitleScreen, 0), 8, gHeapTagTitleScreen, 0);
        return;
    }
    sprites_step_anims();
}

/* Takes the settings over and saves them. */
u32 options_menu_save(struct OptionsMenu *menu)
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

/* Draws the menu's four items in the current language; queue: copies them to VRAM in the next VBlank instead of
   at once. The rumble's item is grey unless the game runs on a Game Boy Player. */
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
        dma_copy_or_queue(menu->itemTiles, BG_TILES(0, 0x80), OPTION_ITEM_TILES, 0x20, 0);
    else
        CpuFastCopy(menu->itemTiles, BG_TILES(0, 0x80), OPTION_ITEM_TILES);
}

/* Draws the three info pages, each with a heading and a text. The work can be spread over frames: stage 1 clears
   the pages, 2-7 draw one text each; 0 does all. */
void options_menu_draw_pages(struct OptionsMenu *menu, s32 stage)
{
    s32 line;
    s32 page;
    u32 lang;
    u8 *top_text;
    u8 *bottom_text;
    u16 width;
    s16 height;
    u16 top_tile;
    u16 bottom_tile;
    u16 y_off;
    u32 margin;
    u8 is_top;
    u16 *map_dst;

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
        top_text = gOptionPageTexts[page * 2][lang];
        bottom_text = gOptionPageTexts[page * 2 + 1][lang];
        width = OPTION_PAGE_WIDTH(lang, page) - 4;
        height = OPTION_PAGE_HEIGHT(lang, page);
        top_tile = gOptionPageTextY[lang * 6 + page * 2];
        bottom_tile = gOptionPageTextY[lang * 6 + page * 2 + 1];
        y_off = SCREEN_HEIGHT / 2 - height * 4;
        margin = ((u8)width & 1) ? 4 : 0;
        is_top = (line ^ 1) & 1;
        if (is_top)
        {
            text_printer_setup(menu->printer, menu->pageTiles + page * OPTION_PAGE_TILES, (s16)width, margin,
                               0, 0, 1, 2, 5, 0);
            text_set_string(menu->printer, 0, top_tile + y_off, top_text + 2);
            TEXT_PRINT_ALL(menu->printer);
            map_dst = menu->pageMaps + page * OPTION_PAGE_MAP;
            CENTRE_TEXT_MAP(map_dst, (s16)width);
        }
        else
        {
            text_printer_setup(menu->printer, menu->pageTiles + page * OPTION_PAGE_TILES, (s16)width, margin,
                               0, 0, 1, 2, 5, 0);
            text_set_string(menu->printer, 0, y_off + bottom_tile, bottom_text + 2);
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
    const u8 *margin;
    u16 y;
    u8 *text;
    u16 *map;

    MEM_FILL(0, menu->pageTiles, OPTION_PAGE_TILES);
    MEM_FILL(0, menu->pageMaps, OPTION_PAGE_MAP * 2);
    lang = menu->lang;
    boxWidth = gOptionsSaveErrorSizes[lang * 2];
    yOffset = (lang * 2 + 1) * 2;
    margin = &gOptionsSaveErrorTextPos[lang * 4];
    y = *(u16 *)(gOptionsSaveErrorTextPos + yOffset);
    text = TEXT_IN(lang, TEXT_OPTIONS_SAVE_ERROR);
    text_printer_setup(menu->printer, menu->pageTiles, boxWidth, *margin, 0, 0, 1, 2, 5, 3);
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

    popup_open(&menu->window, menu->windowMap, x, y, w, h, 0xC800);
}

/* The task that writes the sprites: the A button of an info page or the flags of the languages, then the
   headings, the chosen language and the buttons "on" and "off". */
void options_menu_draw_sprites(struct Task *task)
{
    struct OptionsMenu *menu;
    u16 *oam;
    u8 x;
    s32 i;
    u16 bit;

    menu = (struct OptionsMenu *)task->parent;
    oam = gSys.oamCur;
    x = 0x40;
    if (menu->window.step == 0)
    {
        switch (menu->task.state)
        {
        case OPTIONS_EASY_SLEEP_INFO:
        case OPTIONS_RUMBLE_INFO:
        case OPTIONS_AUTO_SLEEP_INFO:
            oam[0] = menu->promptY | 0x4000;
            oam[1] = menu->promptX | 0x8000;
            oam[2] = 0x78;
            oam += 4;
            break;

        case OPTIONS_LANGUAGE:
            for (i = 0; i < 5; i++)
            {
                oam[0] = (0x28 + (i * 0x12)) | 0x4000;
                oam[1] = 0x8058;
                oam[2] = 0x28 + (i * 0x10);
                oam += 4;
                oam[0] = (0x28 + (i * 0x12)) | 0x4000;
                oam[1] = 0x8078;
                oam[2] = 0x30 + (i * 0x10);
                oam += 4;
            }
            break;
        }
    }
    sprites_draw();
    WRITE_OAM_NODES(oam);
    if (!menu->languageOnly)
    {
        oam[0] = 0x4028;
        oam[1] = gOptionsLanguageX[menu->lang] | 0x8000;
        oam[2] = ((menu->lang * 16) + 0x28) | 0xC00;
        oam += 4;
        oam[0] = 0x4028;
        oam[1] = ((u16)(gOptionsLanguageX[menu->lang] + 0x20)) | 0x8000;
        oam[2] = ((menu->lang * 16) + 0x30) | 0xC00;
        oam += 4;
        for (i = 0; i < 3; i++, x += 0x18)
        {
            if (gSys.gbPlayer != 1 && i == 1)
                bit = 1;
            else
                bit = ((u8)((menu->options >> i) ^ 1)) & 1;
            oam[0] = x | 0x4000;
            oam[1] = 0x8098;
            oam[2] = ((bit << 12) | 0xC00) | gOptionsOnOffTiles[menu->lang];
            oam += 4;
            if (gSys.gbPlayer == 1 || i != 1)
                bit ^= 1;
            oam[0] = x | 0x4000;
            oam[1] = 0x80B0;
            oam[2] = ((bit << 12) | 0xC00) | (gOptionsOnOffTiles[menu->lang] + 8);
            oam += 4;
        }

        oam[0] = 0x4052;
        oam[1] = 0x4020;
        oam[2] = 0xC20;
        oam += 4;
        oam[0] = 0x4052;
        oam[1] = 0x4040;
        oam[2] = 0xC24;
        oam += 4;
        oam[0] = 0x406A;
        oam[1] = 0x4020;
        oam[2] = 0xCC0;
        oam += 4;
        oam[0] = 0x406A;
        oam[1] = 0x4040;
        oam[2] = 0xCC4;
        oam += 4;
        oam[0] = 0x4000;
        oam[1] = 0x8010;
        oam[2] = gOptionsTitleTiles[menu->lang] | 0x1C00;
        oam += 4;
        oam[0] = 0x4000;
        oam[1] = 0x8030;
        oam[2] = (gOptionsTitleTiles[menu->lang] + 8) | 0x1C00;
        oam += 4;
    }
    gSys.oamCur = oam;
}
