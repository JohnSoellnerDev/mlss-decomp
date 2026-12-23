/* The screen that erases all saved data, the one that says saving failed, and the short functions of the
 * options menu. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "menu/format_screen.h"
#include "menu/logos.h"
#include "menu/options_menu.h"
#include "menu/title_screen.h"
#include "minigame/tile_ring.h"
#include "struct/io_shadow.h"
#include "struct/lang_text.h"
#include "struct/menu_sound.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/text_printer.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/save.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/umull_high.h"
#include "system/unpack.h"
#include "text/text_printer.h"

/* The format screen */
extern const u8 gFormatScreenSpriteTaskClass[];
extern const u8 gFormatScreenClass[];
extern const u8 gHeapTagFormatSprites[];
extern const u8 gHeapTagFormatBarMap[];
extern const u8 gHeapTagFormatText[];
extern u16 gFormatCursorX[];
extern u16 gFormatTextY[];
extern u16 gFormatPageSizes[];
extern u8 **gFormatPageTexts[]; /* of a page: one text per language */
extern const u8 gHeapTagFormatNextScene[];

/* What the screens say: offsets for TEXT_IN */
#define TEXT_SAVE_ERROR 0x110DD0 /* "Failed to save MARIO BROS. data" */

/* The save error screen */
extern const u8 gSaveErrorScreenClass[];
extern const u16 gSaveErrorScreenSizes[];

/* Opens the format screen and draws its five pages. */
struct FormatScreen *format_screen_create(struct FormatScreen *screen, u8 prio, const u8 *tag)
{
    u8 *text;
    s32 rowAdd;
    s32 next;
    struct Task *child;
    void *gfx;
    u16 *map;
    u8 *mapPos;
    s32 i;
    s32 page;
    u32 lang;
    u8 *source;
    u32 offset;
    u16 y;
    s16 boxW;
    u16 tile;
    s32 row;
    s32 x;

    task_insert(&screen->task, prio, tag);
    screen->task.vtable = gFormatScreenClass;
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    REG_BUF_BLDY = 16;
    REG_BUF_DISPCNT = 0;
    frame_update();
    gSys.keys[0].interval = 2;
    gSys.oamSwap = 1;
    gSys.cpuCopy = 1;
    if (gSys.lang == LANG_NONE)
        gSys.lang = LANG_FRENCH;
    child = heap_new(sizeof(struct Task), 0, gHeapTagFormatSprites, 0);
    task_insert(child, 8, gHeapTagFormatSprites);
    child->vtable = gFormatScreenSpriteTaskClass;
    screen->oamTask = child;
    child->parent = &screen->task;
    screen->answerNo = 1;
    screen->nextBlock = 0;
    screen->timer = 16;
    screen->windowMap = heap_new_array(0x800, 1, gHeapTagPopupMap, 0);
    gfx = heap_new_array(0x8000, 1, gHeapTagOptionsGfx, 0);
    gRamDecompressRoutine(gOptionsBgTiles, gfx);
    CpuFastCopy(gfx, BG_TILES(0, 0), read_packed_length(gOptionsBgTiles));
    if (gfx != NULL)
        heap_delete_array(gfx);
    map = heap_new_array(0x800, 1, gHeapTagFormatBarMap, 1);
    for (i = 0; i < 16; i++)
        map[0x167 + i] = 0x106C + i;

    CpuFastCopy(map, BG_MAP(29), 0x800);
    if (map != NULL)
        heap_delete_array(map);
    sprites_init(0x2000, 8, 0, 0);
    screen->cursor = sprite_new(5, 0x6005, 1, -1, -1, -1, -1);
    sprite_set_anim(screen->cursor, 0, -1, NULL, 0);
    sprite_turn_on(screen->cursor);
    screen->cursor->x = gFormatCursorX[(gSys.lang * 2) + 1];
    screen->cursor->y = 0x5A;
    if (gSys.gbPlayer == 0)
    {
        CpuFastCopy(gOptionsBgPalette, BG_PALETTE(0), 0x1E0);
    }
    else
    {
        CpuFastCopy(gOptionsBgPaletteGbPlayer, BG_PALETTE(0), 0x1E0);
    }
    BG_PALETTE(0)[0] = 0x7FFF;
    gSys.bgPalDirty = 0xFFFF;
    screen->printerCode = heap_new_array((u32)umull_high - (u32)iwram_overlay, 0, gHeapTagPrinterCode, 1);
    text_printer_init(screen->printerCode, gFonts);
    screen->printer = heap_new(sizeof(struct TextPrinter), 0, gHeapTagPrinter, 1);
    screen->textBuf = heap_new_array(5 * FORMAT_PAGE_TILES + 0x1F, 1, gHeapTagTextTiles, 1);
    screen->pageTiles = (void *)ALIGN_UP(screen->textBuf, 32);
    screen->pageMaps = heap_new_array(5 * FORMAT_PAGE_MAP * 2, 1, gHeapTagTextMap, 1);
    CpuFastFill(0, BG_TILES(1, 0), 0x20);
    text = heap_new_array(0x100, 0, gHeapTagFormatText, 0);
    for (page = 0; page < 5; page = next)
    {
        lang = gSys.lang;
        y = gFormatTextY[(lang * 5) + page];
        boxW = gFormatPageSizes[(lang * 10) + (page * 2)];
        source = gFormatPageTexts[page][lang];
        text[0] = 0xFF;
        text[1] = 0x35;
        CpuCopy16(source + 2, text + 2, 0xFE);
        text_printer_setup(screen->printer, screen->pageTiles + (page * FORMAT_PAGE_TILES), boxW, 0, 0, 0, 1,
                           2, 5, 3);
        text_set_string(screen->printer, 0, y, text);
        offset = page * 0x800;
        next = page + 1;
        TEXT_PRINT_ALL(screen->printer);
        mapPos = (u8 *)screen->pageMaps + offset;
        tile = 0xE001;
        for (row = 0; row < 16; row++)
        {
            mapPos += (30 - boxW) / 2 * 2;
            for (x = 0; x < boxW; x++)
            {
                *((u16 *)mapPos) = tile++;
                mapPos += 2;
            }
            rowAdd = (30 - boxW) / 2 * 2 + 4;
            mapPos += rowAdd;
        }
    }

    heap_delete_array(text);
    CpuFastCopy(screen->pageTiles, BG_TILES(1, 1), FORMAT_PAGE_TILES);
    CpuFastCopy(screen->pageMaps, BG_MAP(4), 0x800);
    REG_BUF_BG0CNT = BGCNT_PRIORITY(2) | BGCNT_CHARBASE(1) | BGCNT_SCREENBASE(4);
    REG_BUF_BG1CNT = BGCNT_PRIORITY(2) | BGCNT_CHARBASE(0) | BGCNT_SCREENBASE(28);
    REG_BUF_BG2CNT = BGCNT_PRIORITY(1) | BGCNT_CHARBASE(0) | BGCNT_SCREENBASE(29);
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 0;
    REG_BUF_BG1HOFS = 0;
    REG_BUF_BG1VOFS = 0;
    REG_BUF_BG2HOFS = 0;
    REG_BUF_BG2VOFS = 0;
    format_screen_open_popup(screen, gFormatPageSizes[gSys.lang * 10],
                             gFormatPageSizes[(gSys.lang * 10) + 1]);
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    REG_BUF_BLDY = 0;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_OBJ_ON | DISPCNT_WIN0_ON;
    return screen;
}

void format_screen_destroy(struct FormatScreen *screen, u32 taskKind)
{
    screen->task.vtable = gFormatScreenClass;
    if (screen->oamTask)
        task_remove(screen->oamTask, 3);
    if (screen->windowMap)
        heap_delete_array(screen->windowMap);
    if (screen->textBuf)
        heap_delete_array(screen->textBuf);
    if (screen->pageMaps)
        heap_delete_array(screen->pageMaps);
    if (screen->printerCode)
        heap_delete_array(screen->printerCode);
    heap_delete(screen->printer);
    sprites_free();
    gSys.oamSwap = 0;
    gSys.cpuCopy = 0;
    gSys.oamBank = 0;
    gSys.keys[0].interval = 2;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    task_remove(&screen->task, taskKind);
}

#define KEY_LEFT_RIGHT 0x30
#define NO_SAVE_BLOCK 0xFFFF
#define SAVE_INDEX_END 0x400

/* One frame of the format screen: asks twice, then erases a block of the EEPROM a frame, with a bar that
 * shows how far it is. */
void format_screen_update(struct FormatScreen *screen)
{
    u32 nextIndex;
    struct Sprite *cursor;

    switch (screen->task.state)
    {
    case FORMAT_ASK:
        if (screen->window.step > 0)
        {
            popup_step(&screen->window);
            if (screen->window.step == 0)
            {
                if (screen->window.closing)
                {
                    dma_copy_or_queue(screen->pageTiles + FORMAT_PAGE_TILES, BG_TILES(1, 1),
                                      FORMAT_PAGE_TILES, 0, 0x20);
                    dma_copy_or_queue(screen->pageMaps + FORMAT_PAGE_MAP, BG_MAP(4), FORMAT_PAGE_MAP * 2, 0,
                                      0x20);
                    screen->answerNo = 1;
                    format_screen_open_popup(screen, gFormatPageSizes[gSys.lang * 10 + 2],
                                             gFormatPageSizes[gSys.lang * 10 + 3]);
                    screen->cursor->y = 0x62;
                    screen->task.state = FORMAT_ASK_AGAIN;
                }
            }
        }
        else if (gSys.keys[0].pressed & A_BUTTON)
        {
            POPUP_CLOSE(screen->window);
            play_sound(SE_MENU_CONFIRM, -1);
            if (screen->answerNo)
                screen->task.state = FORMAT_CLOSE;
        }
        else if (gSys.keys[0].pressed & KEY_LEFT_RIGHT)
        {
            screen->answerNo ^= 1;
            play_sound(SE_MENU_MOVE, -1);
        }
        cursor = screen->cursor;
        cursor->x = !screen->answerNo ? gFormatCursorX[gSys.lang * 2] : gFormatCursorX[gSys.lang * 2 + 1];
        break;
    case FORMAT_ASK_AGAIN:
        if (screen->window.step > 0)
        {
            popup_step(&screen->window);
            if (screen->window.step == 1)
            {
                if (screen->window.closing)
                {
                    dma_copy_or_queue(screen->pageTiles + 2 * FORMAT_PAGE_TILES, BG_TILES(1, 1),
                                      FORMAT_PAGE_TILES, 0, 0x20);
                    dma_copy_or_queue(screen->pageMaps + 2 * FORMAT_PAGE_MAP, BG_MAP(4), FORMAT_PAGE_MAP * 2,
                                      0, 0x20);
                }
            }
            if (screen->window.step == 0)
            {
                if (screen->window.closing)
                {
                    format_screen_open_popup(screen, gFormatPageSizes[gSys.lang * 10 + 4],
                                             gFormatPageSizes[gSys.lang * 10 + 5]);
                    gBgRequestPtr->outObj = 1;
                    sprite_turn_off(screen->cursor);
                    screen->task.state = FORMAT_RUN;
                }
            }
        }
        else if (gSys.keys[0].pressed & A_BUTTON)
        {
            POPUP_CLOSE(screen->window);
            play_sound(SE_MENU_CONFIRM, -1);
            if (screen->answerNo)
                screen->task.state = FORMAT_CLOSE;
        }
        else if (gSys.keys[0].pressed & KEY_LEFT_RIGHT)
        {
            screen->answerNo ^= 1;
            play_sound(SE_MENU_MOVE, -1);
        }
        cursor = screen->cursor;
        cursor->x = !screen->answerNo ? gFormatCursorX[gSys.lang * 2] : gFormatCursorX[gSys.lang * 2 + 1];
        break;
    case FORMAT_RUN:
        if (screen->window.step > 0)
        {
            s32 frames;
            struct Sys *sys;

            popup_step(&screen->window);
            frames = screen->window.step;
            if (frames != 0)
                break;
            save_image_format();
            gBgRequestPtr->win1On = 1;
            WINDOW1_EDGES(0x38, frames, 0x38, 0xA0);
            WINDOW1_SHOWS(1, 1, 1, 1, 1, 0);
            OUTSIDE_SHOWS(1, 1, 0, 1, 1, 0);
            REG_BUF_DISPCNT |= DISPCNT_BG2_ON;
            sys = &gSys;
            sys->resetCombo = 0;
            sys->soundOn = 0;
            break;
        }
        nextIndex = save_image_write_blocks(screen->nextBlock, 8);
        if (nextIndex == NO_SAVE_BLOCK)
        {
            struct Sys *sys = &gSys;

            sys->soundOn = 1;
            sys->lang = LANG_NONE;
            sys->easySleep = 0;
            sys->rumble = 0;
            sys->resetCombo = 1;
            dma_copy_or_queue(screen->pageTiles + 4 * FORMAT_PAGE_TILES, BG_TILES(1, 1), FORMAT_PAGE_TILES, 0,
                              0x20);
            dma_copy_or_queue(screen->pageMaps + 4 * FORMAT_PAGE_MAP, BG_MAP(4), FORMAT_PAGE_MAP * 2, 0,
                              0x20);
            screen->timer = 0xF0;
            REG_BUF_DISPCNT &= ~DISPCNT_BG2_ON;
            screen->task.state = FORMAT_FAILED;
            break;
        }
        screen->nextBlock = nextIndex;
        gBgRequestPtr->win1Right = screen->nextBlock / 8 + 0x38;
        if (screen->nextBlock != SAVE_INDEX_END)
            break;
        {
            struct Sys *sys = &gSys;

            sys->soundOn = 1;
            sys->lang = LANG_NONE;
            sys->easySleep = 0;
            sys->rumble = 0;
            sys->resetCombo = 1;
        }
        gBgRequestPtr->win1On = 0;
        dma_copy_or_queue(screen->pageTiles + 3 * FORMAT_PAGE_TILES, BG_TILES(1, 1), FORMAT_PAGE_TILES, 0,
                          0x20);
        dma_copy_or_queue(screen->pageMaps + 3 * FORMAT_PAGE_MAP, BG_MAP(4), FORMAT_PAGE_MAP * 2, 0, 0x20);
        screen->timer = 0xF0;
        screen->task.state = FORMAT_DONE;
        break;
    case FORMAT_DONE:
    case FORMAT_FAILED:
        if (--screen->timer == 0 || (gSys.keys[0].pressed & (A_BUTTON | B_BUTTON | START_BUTTON)))
        {
            gBgRequestPtr->win0On = 1;
            gBgRequestPtr->outBg0 = 0;
            gBgRequestPtr->outBg1 = 0;
            gBgRequestPtr->outBg2 = 0;
            screen->window.closing = 1;
            screen->window.step = 7;
            screen->task.state = FORMAT_CLOSE;
        }
        break;
    case FORMAT_CLOSE:
        popup_step(&screen->window);
        if (screen->window.step != 0)
            break;
        if (screen != NULL)
            format_screen_destroy(screen, 3);
        logos_init(heap_new(0x4C, 0, gHeapTagTitleScreen, 0), 8, gHeapTagFormatNextScene);
        return;
    }
    sprites_step_anims();
}

static inline void save_error_screen_free(struct SaveErrorScreen *screen, u32 flags)
{
    screen->task.vtable = gSaveErrorScreenClass;
    if (screen->windowMap != NULL)
        heap_delete_array(screen->windowMap);
    if (screen->textBuf != NULL)
        heap_delete_array(screen->textBuf);
    if (screen->map != NULL)
        heap_delete_array(screen->map);
    if (screen->printerCode != NULL)
        heap_delete_array(screen->printerCode);
    heap_delete(screen->printer);
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    task_remove(&screen->task, flags);
}

struct SaveErrorScreen *save_error_screen_create(struct SaveErrorScreen *screen, u32 kind, const u8 *tag)
{
    void *tiles;
    u32 lang_idx;
    u8 *text_ptr;
    u16 box_w;
    u16 *map;

    task_insert(&screen->task, kind & 0xFF, tag);
    screen->task.vtable = gSaveErrorScreenClass;
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    REG_BUF_BLDY = 16;
    REG_BUF_DISPCNT = 0;
    frame_update();
    screen->timer = 0xF0;
    screen->windowMap = heap_new_array(0x800, 1, gHeapTagPopupMap, 0);
    tiles = heap_new_array(0x8000, 1, gHeapTagOptionsGfx, 0);
    gRamDecompressRoutine(gOptionsBgTiles, tiles);
    CpuFastCopy(tiles, BG_TILES(0, 0), read_packed_length(gOptionsBgTiles));
    if (tiles != NULL)
        heap_delete_array(tiles);
    if (gSys.gbPlayer == 0)
    {
        CpuFastCopy(gOptionsBgPalette, BG_PALETTE(0), 0x1E0);
    }
    else
    {
        CpuFastCopy(gOptionsBgPaletteGbPlayer, BG_PALETTE(0), 0x1E0);
    }
    BG_PALETTE(0)[0] = 0x7FFF;
    gSys.bgPalDirty = 0xFFFF;
    screen->printerCode = heap_new_array((u32)umull_high - (u32)iwram_overlay, 0, gHeapTagPrinterCode, 1);
    text_printer_init(screen->printerCode, gFonts);
    screen->printer = heap_new(sizeof(struct TextPrinter), 0, gHeapTagPrinter, 1);
    screen->textBuf = heap_new_array(0x1001F, 1, gHeapTagTextTiles, 1);
    screen->tiles = (void *)ALIGN_UP(screen->textBuf, 32);
    screen->map = heap_new_array(0x2000, 1, gHeapTagTextMap, 1);
    CpuFastFill(0, BG_TILES(1, 0), 0x20);
    lang_idx = gSys.lang == LANG_NONE ? 0 : gSys.lang;
    text_ptr = TEXT_IN(lang_idx, TEXT_SAVE_ERROR);
    box_w = gSaveErrorScreenSizes[gSys.lang * 2];
    text_printer_setup(screen->printer, screen->tiles, box_w, 0, 0, 0, 1, 2, 5, 0);
    text_set_string(screen->printer, 0, 0x48, text_ptr + 2);
    TEXT_PRINT_ALL(screen->printer);
    map = screen->map;
    CENTRE_TEXT_MAP(map, box_w);
    CpuFastCopy(screen->tiles, BG_TILES(1, 1), 0x4000);
    CpuFastCopy(screen->map, BG_MAP(4), 0x800);
    REG_BUF_BG0CNT = BGCNT_PRIORITY(2) | BGCNT_CHARBASE(1) | BGCNT_SCREENBASE(4);
    REG_BUF_BG1CNT = BGCNT_PRIORITY(2) | BGCNT_CHARBASE(0) | BGCNT_SCREENBASE(28);
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 0;
    REG_BUF_BG1HOFS = 0;
    REG_BUF_BG1VOFS = 0;
    save_error_screen_open_popup(screen);
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    REG_BUF_BLDY = 0;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_OBJ_ON | DISPCNT_WIN0_ON;
    return screen;
}

/* The notice closes by itself after four seconds or with a button; then the title comes up. */
void save_error_screen_update(struct SaveErrorScreen *screen)
{
    switch (screen->task.state)
    {
    case SAVE_ERROR_SHOW:
        if (screen->window.step > 0)
        {
            popup_step(&screen->window);
            break;
        }
        if (--screen->timer != 0 && (gSys.keys[0].pressed & (A_BUTTON | B_BUTTON | START_BUTTON)) == 0)
            break;
        POPUP_CLOSE(screen->window);
        screen->task.state = SAVE_ERROR_CLOSE;
        break;
    case SAVE_ERROR_CLOSE:
        popup_step(&screen->window);
        if (screen->window.step != 0)
            break;
        if (screen != NULL)
            save_error_screen_free(screen, 3);
        title_init(heap_new(0xE4, 0, gHeapTagTitleScreen, 0), 8, gHeapTagTitleScreen, 2);
        break;
    }
}

void save_error_screen_open_popup(struct SaveErrorScreen *screen)
{
    u8 w = gSaveErrorScreenSizes[gSys.lang * 2];
    u8 h = gSaveErrorScreenSizes[gSys.lang * 2 + 1];
    u8 x = 15 - w / 2, y = 10 - h / 2;

    popup_open(&screen->window, screen->windowMap, x, y, w, h, 0xE000);
    gBgRequestPtr->outObj = 1;
}

void save_error_screen_destroy(struct SaveErrorScreen *screen, u32 flags)
{
    save_error_screen_free(screen, flags);
}

/* The task that writes the sprites */
void format_screen_draw_sprites(void)
{
    u16 *oam;

    oam = gSys.oamCur;
    sprites_draw();
    WRITE_OAM_NODES(oam);
    gSys.oamCur = oam;
}

/* Opens a popup of width by height tiles in the middle of the screen. */
void format_screen_open_popup(struct FormatScreen *screen, s32 width, s32 height)
{
    u32 left;
    u32 top;

    left = 0xF - width / 2;
    top = 0xA - height / 2;
    popup_open(&screen->window, screen->windowMap, left, top, (u8)width, (u8)height, 0xE000);
    gBgRequestPtr->outObj = 1;
}

/* Opens the popup of an info page, w by h tiles, in the middle of the screen; the A button sits at its bottom
   edge. */
void options_menu_open_page(struct OptionsMenu *menu, s32 w, s32 h)
{
    u8 left;
    u8 top;

    left = 0xF - w / 2;
    top = 0xA - h / 2;
    popup_open(&menu->window, menu->windowMap, left, top, (u8)w, (u8)h, 0xC800);
    menu->promptX = (left << 3) + (w << 2) - 0x10;
    menu->promptY = ((top + h) << 3) - 0x16;
}

void options_menu_destroy(struct OptionsMenu *menu, u32 taskKind)
{
    options_menu_free(menu, taskKind);
}

struct Task *format_screen_sprite_task_create(struct Task *obj, u8 prio, const u8 *tag)
{
    task_insert(obj, prio, tag);
    obj->vtable = gFormatScreenSpriteTaskClass;
    return obj;
}

struct Task *options_menu_sprite_task_create(struct Task *obj, u8 prio, const u8 *tag)
{
    task_insert(obj, prio, tag);
    obj->vtable = gOptionsMenuSpriteTaskClass;
    return obj;
}
