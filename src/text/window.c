/* Screens around the game: the map of the area, the options menu, the screen that erases all save data and the
   notice after a failed save in Mario Bros. The last three show their questions in a popup window. */

#include "global.h"
#include "struct/palette_fader.h"
#include "struct/menu_sound.h"
#include "struct/sys.h"
#include "struct/io_shadow.h"
#include "struct/save_file.h"
#include "struct/lang_text.h"
#include "field/map_loader.h"
#include "menu/menu_objects.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/scene_obj.h"
#include "scene/sprite_nodes.h"
#include "system/agb_main.h"
#include "text/window.h"
#include "scene/scene_overlay.h"
#include "system/save_game.h"
#include "system/ram_routines.h"
#include "text/text_printer.h"
#include "system/umull_high.h"
#include "agb/libagbsyscall.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "struct/task.h"
#include "struct/sprite.h"
#include "struct/field_map.h"

struct Pos16
{
    u16 x;
    u16 y;
};

/* The area map */
extern struct Pos16 gAreaMapArrowPos[];
extern s8 gAreaMapScrollSteps[];
extern u8 gAreaMapClass[];
extern u8 gAreaMapSpriteTaskClass[];
extern u8 gHeapTagAreaMapSprites[];
extern u8 gHeapTagAreaMapFader[];
extern u8 gHeapTagAreaMapMap[];
extern const struct AreaMapEntry gAreaMapTable[];

/* Shared by the options menu, the format screen and the save error screen */
extern const u8 gHeapTagTitleScreen[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern const u8 gHeapTagPopupMap[];
extern const u8 gHeapTagOptionsGfx[];
extern const u8 gHeapTagPrinterCode[];
extern const u8 gHeapTagPrinter[];
extern const u8 gHeapTagTextTiles[];
extern const u8 gHeapTagTextMap[];
extern const u8 gOptionsBgTiles[];
extern const u8 gOptionsBgPalette[];
extern const u8 gOptionsBgPaletteGbPlayer[];

/* The options menu */
extern u8 **gOptionItemTexts[];
extern u8 **gOptionPageTexts[];
extern u16 gOptionPageTextY[];
extern u16 gOptionPageSizes[];
extern const u8 gOptionsMenuClass[];
extern const u8 gOptionsMenuSpriteTaskClass[];
extern const u8 gHeapTagOptionsSprites[];
extern const u8 gHeapTagOptionsGfx[];
extern const u8 gOptionsObjTiles[];
extern const u8 gOptionsMenuTilemap[];
extern const u8 gOptionsObjPalette[];
extern const u8 gOptionsObjPaletteGbPlayer[];
extern const u16 gOptionsSaveErrorSizes[];
extern const u8 gOptionsSaveErrorTextPos[];
extern const u8 gOptionsLanguageX[];
extern const u16 gOptionsOnOffTiles[];
extern const u16 gOptionsTitleTiles[];

/* The format screen */
extern const u8 gFormatScreenSpriteTaskClass[];
extern const u8 gFormatScreenClass[];
extern const u8 gHeapTagFormatSprites[];
extern const u8 gHeapTagFormatBarMap[];
extern const u8 gHeapTagFormatText[];
extern u16 gFormatCursorX[];
extern u16 gFormatTextY[];
extern u16 gFormatPageSizes[];
extern u32 gFormatPageTexts[];
extern const u8 gHeapTagFormatNextScene[];

/* The save error screen */
extern const u8 gSaveErrorScreenClass[];
extern const u16 gSaveErrorScreenSizes[];

/* Opens the map of the area a room belongs to. */
struct AreaMapScreen *area_map_create(struct AreaMapScreen *window, u8 kind, const u8 *tag, u16 room)
{
    const struct AreaMapEntry *entry;
    struct Task *block;
    struct PaletteFader *fader;
    struct FieldMap *map;

    task_insert(&window->task, kind, tag);
    window->task.vtable = gAreaMapClass;
    REG_BUF_DISPCNT = 0;
    gSys.palMask = 0;
    window->room = room;
    window->mapLayout = 0x200;
    window->scrollX = 0;
    window->scrollY = 0;
    window->mapWidth = 0;
    window->mapHeight = 0;
    window->markerX = SCREEN_WIDTH / 2;
    window->markerY = SCREEN_HEIGHT / 2;
    for (entry = gAreaMapTable; entry->room != 0xFFFF; entry++)
    {
        if (entry->room == room)
        {
            window->mapLayout = entry->layout;
            window->markerX = entry->markerX;
            window->markerY = entry->markerY;
            break;
        }
    }
    block = heap_new(sizeof(struct Task), 0, gHeapTagAreaMapSprites, 1);
    task_insert(block, 8, gHeapTagAreaMapSprites);
    block->vtable = gAreaMapSpriteTaskClass;
    window->spriteTask = block;
    block->parent = &window->task;
    task_pause(block);
    fader = menu_obj_init(heap_new(sizeof(struct PaletteFader), 0, gHeapTagAreaMapFader, 0), 8,
                          gHeapTagAreaMapFader, 8);
    window->fader = fader;
    fader->task.parent = &window->task;
    task_pause(&fader->task);
    map = field_map_init(heap_new(sizeof(struct FieldMap), 0, gHeapTagAreaMapMap, 0), 8, gHeapTagAreaMapMap,
                         window->mapLayout, window->scrollX, window->scrollY, window->fader);
    window->map = map;
    map->task.parent = &window->task;
    sprites_init(0x15C0, 0, 1, 0x80);
    return window;
}

static inline void area_map_sprite_task_free(struct Task *task, u32 flags)
{
    task->vtable = gAreaMapSpriteTaskClass;
    task_remove(task, flags);
}

static inline void area_map_free(struct AreaMapScreen *map, u32 flags)
{
    map->task.vtable = gAreaMapClass;
    sprites_free();
    if (map->map != NULL)
        field_map_destroy(map->map, 3);
    if (map->spriteTask != NULL)
        area_map_sprite_task_free(map->spriteTask, 3);
    if (map->fader != NULL)
        menu_obj_free(map->fader, 3);
    task_remove(&map->task, flags);
}

/* Runs the map: once it is loaded, puts the marker in the middle, fades in and scrolls with the d-pad until B is
   pressed. */
void area_map_update(struct AreaMapScreen *window)
{
    struct Sprite **arrows;
    s32 i;
    u32 dir;
    struct Pos16 *points;

    switch (window->task.state)
    {
    case AREA_MAP_LOAD:
        if (window->map->phase != 0)
        {
            break;
        }
        i = 0;
        arrows = window->arrows;
        points = gAreaMapArrowPos;
        for (; i < 4; i++)
        {
            arrows[i] = sprite_new(0, 0x80FE, 1, -1, -1, -1, -1);
            sprite_set_anim(arrows[i], i, -1, NULL, 0);
            arrows[i]->x = points[i].x;
            arrows[i]->y = points[i].y;
        }
        window->marker = sprite_new(0, 0x80FD, 1, -1, -1, -1, -1);
        sprite_set_anim(window->marker, 0, -1, NULL, 0);
        window->marker->priority.bits.prio0 = 2;
        task_resume(window->spriteTask);
        field_map_get_layer_size(window->map, 2, &window->mapWidth, &window->mapHeight);
        window->task.state = AREA_MAP_PLACE;
        break;
    case AREA_MAP_PLACE:
        if (gUnpackQueueCount != 0)
        {
            break;
        }
        task_resume(&window->fader->task);
        sprite_turn_on(window->marker);
        window->scrollX = window->markerX - SCREEN_WIDTH / 2;
        window->scrollY = window->markerY - SCREEN_HEIGHT / 2 - 8;
        area_map_clamp_scroll(window);
        area_map_place_sprites(window);
        window->task.state = AREA_MAP_PALETTES;
        break;
    case AREA_MAP_PALETTES:
        if (window->marker->loadFlags.bits.palReady)
        {
            break;
        }
        gSys.palMask = -1;
        display_start_fade(window->fader, 0, 0, 0x10, 0xFFFF, 0xFFFF, NULL, NULL);
        REG_BUF_DISPCNT =
            DISPCNT_OBJ_ON | DISPCNT_BG3_ON | DISPCNT_BG2_ON | DISPCNT_BG1_ON | DISPCNT_OBJ_1D_MAP;
        window->task.state = AREA_MAP_FADE_IN;
        break;
    case AREA_MAP_FADE_IN:
        if ((u8)display_fade_running(window->fader) == 0)
        {
            window->task.state = AREA_MAP_SCROLL;
        }
        break;
    case AREA_MAP_SCROLL:
        if (gSys.keys[0].pressed & B_BUTTON)
        {
            display_start_fade(window->fader, PALETTE_FADE_OUT, 0, 0x10, 0xFFFF, 0xFFFF, NULL, NULL);
            play_sound(SE_MENU_BACK, -1);
            window->task.state = AREA_MAP_FADE_OUT;
        }
        else
        {
            dir = (gSys.keys[0].held & (DPAD_RIGHT | DPAD_LEFT | DPAD_UP | DPAD_DOWN)) >> 4;
            window->scrollX += gAreaMapScrollSteps[dir * 2];
            window->scrollY += gAreaMapScrollSteps[dir * 2 + 1];
        }
        area_map_clamp_scroll(window);
        area_map_place_sprites(window);
        break;
    case AREA_MAP_FADE_OUT:
        if ((u8)display_fade_running(window->fader) != 0)
        {
            break;
        }
        task_resume(window->task.parent);
        if (window != NULL)
            area_map_free(window, 3);
        break;
    }
    if ((u8)(window->task.state - AREA_MAP_FADE_IN) <= AREA_MAP_FADE_OUT - AREA_MAP_FADE_IN)
    {
        sprites_step_anims();
    }
}

/* Places the marker and shows the arrows at the edges with more map beyond. */
void area_map_place_sprites(struct AreaMapScreen *window)
{
    window->marker->x = window->markerX - window->scrollX;
    window->marker->y = window->markerY - window->scrollY;
    if (window->scrollY == 0)
    {
        sprite_turn_off(window->arrows[0]);
    }
    else
    {
        sprite_turn_on(window->arrows[0]);
    }
    if (window->scrollX == window->mapWidth - SCREEN_WIDTH)
    {
        sprite_turn_off(window->arrows[1]);
    }
    else
    {
        sprite_turn_on(window->arrows[1]);
    }
    if (window->scrollY == window->mapHeight - SCREEN_HEIGHT)
    {
        sprite_turn_off(window->arrows[2]);
    }
    else
    {
        sprite_turn_on(window->arrows[2]);
    }
    if (window->scrollX == 0)
    {
        sprite_turn_off(window->arrows[3]);
    }
    else
    {
        sprite_turn_on(window->arrows[3]);
    }
}

/* The task that writes the sprites */
void area_map_draw_sprites(void)
{
    u16 *oam;

    oam = gSys.oamCur;
    sprites_draw();
    WRITE_OAM_NODES(oam);
    gSys.oamCur = oam;
}

void area_map_clamp_scroll(struct AreaMapScreen *window)
{
    if (window->scrollX < 0)
        window->scrollX = 0;
    else if (window->scrollX > window->mapWidth - SCREEN_WIDTH)
        window->scrollX = window->mapWidth - SCREEN_WIDTH;
    if (window->scrollY < 0)
        window->scrollY = 0;
    else if (window->scrollY > window->mapHeight - SCREEN_HEIGHT)
        window->scrollY = window->mapHeight - SCREEN_HEIGHT;
    field_map_aim_camera(window->map, window->scrollX, window->scrollY);
}

void area_map_destroy(struct AreaMapScreen *window, u32 kind)
{
    area_map_free(window, kind);
}

void area_map_sprite_task_destroy(struct Task *task, u32 flags)
{
    area_map_sprite_task_free(task, flags);
}

struct Task *area_map_sprite_task_create(struct Task *task, u8 prio, const u8 *tag)
{
    task_insert(task, prio, tag);
    task->vtable = gAreaMapSpriteTaskClass;
    return task;
}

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
void popup_step(struct PopupWindow *win)
{
    s32 step;
    s32 next;
    u32 width;
    u8 halfWidth;
    u8 halfHeight;

    if (win->step == 0)
    {
        return;
    }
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

/* Fills a tile map with the tiles of a text (16 rows, from tile 1 on), in the middle of the screen. */
#define CENTRE_TEXT_MAP(map, width)             \
    {                                           \
        u16 tile = 0xE001;                      \
        s32 row;                                \
        s32 col;                                \
                                                \
        for (row = 0; row < 16; row++)          \
        {                                       \
            map += (30 - (width)) / 2;          \
            for (col = 0; col < (width); col++) \
                *map++ = tile++;                \
            map += (30 - (width)) / 2 + 2;      \
        }                                       \
    }

/* Starts the closing of a popup window. */
#define POPUP_CLOSE(window)        \
    {                              \
        gBgRequestPtr->win0On = 1; \
        (window).closing = 1;      \
        (window).step = 7;         \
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

static inline void options_menu_free(struct OptionsMenu *menu, u32 flags)
{
    menu->task.vtable = gOptionsMenuClass;
    sprites_free();
    if (menu->oamTask != NULL)
        task_remove(menu->oamTask, 3);
    if (menu->windowMap != NULL)
        heap_delete_array(menu->windowMap);
    if (menu->textBuf != NULL)
        heap_delete_array(menu->textBuf);
    if (menu->pageMaps != NULL)
        heap_delete_array(menu->pageMaps);
    if (menu->printerCode != NULL)
        heap_delete_array(menu->printerCode);
    heap_delete(menu->printer);
    if (!menu->languageOnly)
        gbplayer_link_close();
    gSys.keys[0].interval = 2;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = BLDCNT_TGT1_OBJ;
    task_remove(&menu->task, flags);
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
    menu->item = 0;
    menu->timer = 16;
    menu->windowMap = heap_new_array(0x800, 1, gHeapTagPopupMap, 0);
    menu->lang = gSys.lang;
    menu->options = gSys.easySleep | (gSys.rumble << 1) | (gSaveImageBuf->opts.autoSleep << 2);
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
    text_printer_init(menu->printerCode, gDriverParams);
    menu->printer = heap_new(sizeof(struct TextPrinter), 0, gHeapTagPrinter, 1);
    menu->textBuf = heap_new_array(6 * OPTION_PAGE_TILES + 0x1F, 1, gHeapTagTextTiles, 1);
    aligned = ((u32)menu->textBuf + 0x1F) & ~0x1F;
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
        music_play(0, 0x1E, -1);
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
            if (menu->item != 0)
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
                menu->item = 3;
            play_sound(SE_MENU_MOVE, -1);
        }
        else if (gSys.keys[0].fired & DPAD_DOWN)
        {
            menu->item++;
            if (menu->item > 3)
                menu->item = 0;
            play_sound(SE_MENU_MOVE, -1);
        }
        menu->cursor->y = menu->item * 24 + 0x2F;
        switch (menu->item)
        {
        case 0:
            break;
        case 1:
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
        case 2:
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
        case 3:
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
            scene_start_task(heap_new(0xE4, 0, gHeapTagTitleScreen, 0), 8, gHeapTagTitleScreen, 3);
            return;
        }
        popup_step(&menu->window);
        if (menu->window.step != 0)
            break;
        if (menu != NULL)
            options_menu_free(menu, 3);
        scene_start_task(heap_new(0xE4, 0, gHeapTagTitleScreen, 0), 8, gHeapTagTitleScreen, 0);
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
    gSaveImageBuf->opts.lang = menu->lang;
    gSaveImageBuf->opts.easySleep = menu->options & 1;
    gSaveImageBuf->opts.rumble = (menu->options >> 1) & 1;
    gSaveImageBuf->opts.autoSleep = (menu->options >> 2) & 1;
    return save_to_eeprom();
}

/* Draws the menu's four items in the current language; queue: copies them to VRAM in the next VBlank instead of
   at once. The rumble's item is grey unless the game runs on a Game Boy Player. */
void options_menu_draw_items(struct OptionsMenu *menu, u32 queue)
{
    s32 item;

    MEM_FILL(0, menu->itemTiles, OPTION_ITEM_TILES);
    for (item = 0; item < 4; item++)
    {
        if (gSys.gbPlayer != 1 && item == 2)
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
    text = ((const struct LangText *)(gText + 0x110EC0))->text[lang];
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
            if ((gSys.gbPlayer != 1) && (i == 1))
            {
                bit = 1;
            }
            else
            {
                bit = ((u8)((menu->options >> i) ^ 1)) & 1;
            }
            oam[0] = x | 0x4000;
            oam[1] = 0x8098;
            oam[2] = ((bit << 12) | 0xC00) | gOptionsOnOffTiles[menu->lang];
            oam += 4;
            if ((gSys.gbPlayer == 1) || (i != 1))
            {
                bit ^= 1;
            }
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

/* Opens the format screen and draws its five pages. */
struct FormatScreen *format_screen_create(struct FormatScreen *screen, u8 prio, const u8 *tag)
{
    u8 *track;
    s32 rowAdd;
    s32 next;
    struct Task *child;
    void *gfx;
    u16 *map;
    u8 *row8;
    s32 i;
    s32 channel;
    u32 lang;
    u32 trackSrc;
    u32 offset;
    u16 voiceId;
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
    {
        gSys.lang = LANG_FRENCH;
    }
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
    {
        map[0x167 + i] = 0x106C + i;
    }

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
    text_printer_init(screen->printerCode, gDriverParams);
    screen->printer = heap_new(sizeof(struct TextPrinter), 0, gHeapTagPrinter, 1);
    screen->textBuf = heap_new_array(5 * FORMAT_PAGE_TILES + 0x1F, 1, gHeapTagTextTiles, 1);
    screen->pageTiles = (void *)(((u32)screen->textBuf + 0x1F) & ~0x1F);
    screen->pageMaps = heap_new_array(5 * FORMAT_PAGE_MAP * 2, 1, gHeapTagTextMap, 1);
    CpuFastFill(0, BG_TILES(1, 0), 0x20);
    track = heap_new_array(0x100, 0, gHeapTagFormatText, 0);
    for (channel = 0; channel < 5; channel = next)
    {
        lang = gSys.lang;
        voiceId = gFormatTextY[(lang * 5) + channel];
        boxW = gFormatPageSizes[(lang * 10) + (channel * 2)];
        trackSrc = ((u32 *)gFormatPageTexts[channel])[lang];
        track[0] = 0xFF;
        track[1] = 0x35;
        CpuCopy16(((u8 *)trackSrc) + 2, track + 2, 0xFE);
        text_printer_setup(screen->printer, screen->pageTiles + (channel * FORMAT_PAGE_TILES), boxW, 0, 0, 0,
                           1, 2, 5, 3);
        text_set_string(screen->printer, 0, voiceId, track);
        offset = channel * 0x800;
        next = channel + 1;
        TEXT_PRINT_ALL(screen->printer);
        row8 = (u8 *)screen->pageMaps + offset;
        tile = 0xE001;
        for (row = 0; row < 16; row++)
        {
            row8 += (30 - boxW) / 2 * 2;
            for (x = 0; x < boxW; x++)
            {
                *((u16 *)row8) = tile++;
                row8 += 2;
            }
            rowAdd = (30 - boxW) / 2 * 2 + 4;
            row8 += rowAdd;
        }
    }

    heap_delete_array(track);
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

/* One frame of the format screen: asks twice, then erases a block of the EEPROM a frame, with a bar that shows
   how far it is. */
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
            init_save_buffer();
            gBgRequestPtr->win1On = 1;
            gBgRequestPtr->win1Right = 0x38;
            gBgRequestPtr->win1Left = 0x38;
            gBgRequestPtr->win1Bottom = 0xA0;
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
            sys = &gSys;
            sys->resetCombo = 0;
            sys->soundOn = 0;
            break;
        }
        nextIndex = save_blocks_write(screen->nextBlock, 8);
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
        scene_create(heap_new(0x4C, 0, gHeapTagTitleScreen, 0), 8, gHeapTagFormatNextScene);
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
    text_printer_init(screen->printerCode, gDriverParams);
    screen->printer = heap_new(sizeof(struct TextPrinter), 0, gHeapTagPrinter, 1);
    screen->textBuf = heap_new_array(0x1001F, 1, gHeapTagTextTiles, 1);
    screen->tiles = (void *)(((u32)screen->textBuf + 0x1F) & ~0x1F);
    screen->map = heap_new_array(0x2000, 1, gHeapTagTextMap, 1);
    CpuFastFill(0, BG_TILES(1, 0), 0x20);
    lang_idx = gSys.lang == LANG_NONE ? 0 : gSys.lang;
    text_ptr = ((const struct LangText *)(gText + 0x110DD0))->text[lang_idx];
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
        scene_start_task(heap_new(0xE4, 0, gHeapTagTitleScreen, 0), 8, gHeapTagTitleScreen, 2);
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
