#ifndef GUARD_MENU_MENU_DRAW_H
#define GUARD_MENU_MENU_DRAW_H

#include "global.h"
#include "gfx/tile_heap.h"
#include "menu/file_select.h"
#include "struct/script.h"
#include "system/dma_queue.h"
#include "system/ram_routines.h"

struct OamAttrs;

/* Sprite tiles of the menus */
enum MenuTile
{
    TILE_SLASH = 0x49,
    TILE_COLON = 0x4A,
    TILE_ARROW = 0x4C,
    TILE_SAME = 0x4D,       /* the stat does not change */
    TILE_LIST_ARROW = 0x67, /* above and (mirrored) below a list that scrolls */
    TILE_RISES = 0x6C,      /* the stat gets better */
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
    TILE_ITEMS = 0x1CC,      /* + ItemEntry.icon */
    TILE_BADGE = 0x1DA,
    TILE_PANTS = 0x1DA, /* + GearRow.wearers */
    TILE_ACCESSORY = 0x1DE,
    TILE_WEARER = 0x25C,    /* the heads of the bros whose stache counts for a price */
    TILE_GEAR_LISTS = 0x260 /* 8 for each kind of gear */
};

/* Flags of draw_number_sprites and draw_number_attrs */
#define NUMBER_FONT_MASK 3
#define NUMBER_FONT_1    1
#define NUMBER_FONT_2    2 /* in palette 1 */
#define NUMBER_PALETTE_4 4
#define NUMBER_CENTERED  8
#define NUMBER_RIGHT     0x10

/* Colours of the texts (draw_text) */
enum MenuTextColor
{
    TEXT_NORMAL = 1,
    TEXT_GREYED = 3,
    TEXT_ON_BOX = 5,
    TEXT_GOODS = 9,
    TEXT_GOODS_GREYED = 0xB
};

u16 *draw_number_sprites(u8 flags, u32 value, u16 *oam, u16 x, u16 y, u16 width, s32 palette, s32 spacing);
u8 draw_number_attrs(u8 flags, s32 value, struct OamAttrs *oam, u16 x, u16 y, u16 width);
u16 *draw_coins_and_time(u16 *oam, u8 hours, u8 minutes, u16 value);
u16 *draw_file_portraits(u16 *oam, u8 member0Active, u8 member1Active);
u16 *draw_file_levels(u16 *oam, u8 first, u8 second, u8 onlyFirst);
u16 *draw_raised_stat(u16 *oam, u8 bro, u8 stat);

u16 *draw_pants_stats(u16 *oam, u8 bro, u8 prevGear, u8 gear, u8 forceDraw);
u16 *draw_badge_stats(u16 *oam, u8 bro, u8 prevGear, u8 gear, u8 forceDraw);
u16 *draw_gear_effects(u16 *oam, u8 oldEffect, u8 newEffect);
void label_tiles_unpack(u8 *buffer);

u16 *draw_sprite(u16 *oam, s16 x, s16 y, u8 mode, u8 shape, u8 size, u16 tile, u8 prio, u8 palette, u8 flipH,
                 u8 flipV);
u16 *oam_write_attrs(u16 *oam, u16 y, u8 affineMode, u8 objMode, u8 mosaic, u8 is8bpp, u8 shape, u16 x,
                     u8 matrixOrFlip, u8 size, u16 tile, u8 priority, u8 palette);

#endif /* GUARD_MENU_MENU_DRAW_H */
