#ifndef GUARD_MENU_MENU_DRAW_H
#define GUARD_MENU_MENU_DRAW_H

#include "global.h"
#include "gfx/model_parts.h"
#include "menu/party_stats.h"
#include "struct/script.h"
#include "struct/text_obj.h"
#include "system/agb_main.h"
#include "system/ram_routines.h"
#include "system/save_game.h"

/* What the pause menu and the shop draw with */

/* Sprite tiles of the menus */
enum MenuTile
{
    TILE_SLASH = 0x49,
    TILE_COLON = 0x4A,
    TILE_ARROW = 0x4C,
    TILE_SAME = 0x4D, /* the stat does not change */
    TILE_LIST_ARROW = 0x67, /* above and (mirrored) below a list that scrolls */
    TILE_RISES = 0x6C, /* the stat gets better */
    TILE_FALLS = 0x6E,
    TILE_HP = 0xC0, /* the names of the stats */
    TILE_BP = 0xC8,
    TILE_POW = 0xD0,
    TILE_DEF = 0xD8,
    TILE_SPEED = 0xE0,
    TILE_STACHE = 0xE8,
    TILE_WORN_BY_MARIO = 0xF0,
    TILE_WORN_BY_LUIGI = 0xF1,
    TILE_PERCENT = 0xF2,
    TILE_MINUS = 0xF3,
    TILE_PLUS = 0xF5,
    TILE_NEW = 0xF7,
    TILE_SHOP_ITEMS = 0x1C8, /* + ItemEntry.shopIcon */
    TILE_ITEMS = 0x1CC, /* + ItemEntry.icon */
    TILE_BADGE = 0x1DA,
    TILE_PANTS = 0x1DA, /* + GearRow.wearers */
    TILE_ACCESSORY = 0x1DE,
    TILE_WEARER = 0x25C, /* the heads of the bros whose stache counts for a price */
    TILE_GEAR_LISTS = 0x260 /* 8 for each kind of gear */
};

/* Flags of draw_number_sprites: bits 0-1 the font */
#define NUMBER_FONT_1 1
#define NUMBER_FONT_2 2 /* in palette 1 */
#define NUMBER_CENTERED 8
#define NUMBER_RIGHT 0x10

/* A 16x16 or 8x8 icon and the 32x16 name of a stat */
#define DRAW_ICON(oam, x, y, tile) draw_sprite(oam, x, y, 0, 0, 0, tile, 2, 2, 0, 0)
#define DRAW_STAT_NAME(oam, x, y, tile) draw_sprite(oam, x, y, 0, 1, 2, tile, 2, 2, 0, 0)

/* The two stats below a list of gear: those which that kind of gear raises */
#define DRAW_GEAR_STATS(oam, name1, value1, name2, value2)                                          \
    oam = DRAW_STAT_NAME(oam, 8, 0x64, name1);                                                      \
    oam = DRAW_STAT_NAME(oam, 0x70, 0x64, name2);                                                   \
    oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, value1, oam, 0x28, 0x64, 3, -1, -1); \
    oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, value2, oam, 0x90, 0x64, 3, -1, -1)

/* Colours of the texts (draw_text) */
enum MenuTextColor
{
    TEXT_NORMAL = 1,
    TEXT_GREYED = 3,
    TEXT_ON_BOX = 5,
    TEXT_GOODS = 9,
    TEXT_GOODS_GREYED = 0xB
};

/* A text of a menu has a buffer (0x20 bytes per tile) that is copied to its tiles in VRAM. An area is the place of a
 * text on the screen: x and y in pixels, width and height in tiles. It is one argument of the macros below, which hand
 * it on to a second macro that takes it as four. */
#define TEXT_AREA_DESCRIPTION 0x10, 0x88, 0x1B, 3 /* at the bottom of the screen */
#define TEXT_AREA_ITEMS 0x30, 8, 0x12, 9
#define TEXT_AREA_GEAR 0x58, 0, 0x11, 0xC
#define TEXT_AREA_GEAR_EFFECTS 0x10, 0x78, 0x1A, 2
#define TEXT_AREA_STATUS_GEAR 8, 0x58, 0xF, 6
#define TEXT_AREA_SHOP_LIST 0x10, 8, 0x12, 0xB
#define TEXT_AREA_SHOP_QUESTION 0x10, 0x68, 0x1A, 4

#define TEXT_SIZE(width, height) ((width) * (height) * 0x20)

/* The tiles in VRAM that belong to a buffer */
#define TEXT_VRAM(menu, buffer) ((buffer) - TEXT_VRAM_BASE(menu))

/* Takes tiles from the menu's heap, clears the text and puts the tiles into the tilemap. */
#define TEXT_ALLOC(menu, buffer, area) TEXT_ALLOC_(menu, buffer, area)
#define TEXT_ALLOC_(menu, buffer, x, y, width, height)                                                 \
    buffer = (u8 *)tile_heap_alloc((menu)->textHeap, TEXT_SIZE(width, height)) + TEXT_VRAM_BASE(menu); \
    MEM_FILL(0, buffer, TEXT_SIZE(width, height));                                                     \
    MEM_FILL(0, TEXT_VRAM(menu, buffer), TEXT_SIZE(width, height));                                    \
    fill_tile_rect((menu)->textMap, x, y, width, height,                                               \
                   vram_tile_index((u32)TEXT_VRAM(menu, buffer)) | 0xE000, 1);

#define TEXT_FREE(menu, buffer, area) TEXT_FREE_(menu, buffer, area)
#define TEXT_FREE_(menu, buffer, x, y, width, height) \
    MEM_FILL(0, buffer, TEXT_SIZE(width, height));    \
    tile_heap_free((menu)->textHeap, (u32)TEXT_VRAM(menu, buffer));

/* Takes the tiles of an area out of the tilemap. */
#define TEXT_UNMAP(menu, area) fill_tile_rect((menu)->textMap, area, 0, 0)

#define TEXT_CLEAR(buffer, area) TEXT_CLEAR_(buffer, area)
#define TEXT_CLEAR_(buffer, x, y, width, height) MEM_FILL(0, buffer, TEXT_SIZE(width, height))

/* Copies the finished text to VRAM. */
#define TEXT_SHOW(menu, buffer, area) TEXT_SHOW_(menu, buffer, area)
#define TEXT_SHOW_(menu, buffer, x, y, width, height) \
    dma_copy_or_queue(buffer, TEXT_VRAM(menu, buffer), TEXT_SIZE(width, height), 0x20, 0)

#endif // GUARD_MENU_MENU_DRAW_H
