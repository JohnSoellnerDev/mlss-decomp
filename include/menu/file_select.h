#ifndef GUARD_MENU_FILE_SELECT_H
#define GUARD_MENU_FILE_SELECT_H

#include "global.h"
#include "menu/menu_sprites.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "system/save_slots.h"
#include "text/text_printer.h"

class FileSelect;
struct SaveSlotInfo;
class Task;

#define MENU_LANG_TILES 0x1400 /* offset of the tiles with words */

/* Both screens: the text and the frame, and BG2 with the box of the slot if it isn't in use or shows Mario
 * alone */
#define DISPLAY_BROS     (DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON)
#define DISPLAY_SLOT_MAP (DISPLAY_BROS | DISPCNT_BG2_ON)

#define ROOM_MARIO_ALONE 0x113 /* a slot saved here has a box without Luigi's part */

const u8 *menu_gfx_get(u32 idx, s32 *len_out);
s32 unpack_to(const u8 *src, void *dst, u32 direct);

/* The bros in the box of a slot */
#define HERO_SPRITE_Y        104
#define HERO_SPRITE_Y_HIDDEN 180

/* The two texts, in tiles: the box with the menu and the name of the slot's area */
#define TEXT_BOX_WIDTH   11
#define TEXT_BOX_HEIGHT  11
#define TEXT_BOX_SIZE    (TEXT_BOX_WIDTH * TEXT_BOX_HEIGHT * 32)
#define AREA_NAME_WIDTH  23
#define AREA_NAME_HEIGHT 3
#define AREA_NAME_SIZE   (AREA_NAME_WIDTH * AREA_NAME_HEIGHT * 32)

#define MENU_TEXT_COUNT 14

/* The texts of a menu, in one language */
struct MenuTexts
{
    u8 *text[MENU_TEXT_COUNT];
};

/* The file select screen's texts */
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
    SAVE_TEXT_NO
};

extern MenuTexts *gFileSelectTexts[]; /* per language */

/* The save menu's texts */
enum SaveMenuText
{
    SAVE_MENU_TEXT_ROWS,          /* a text for each SaveMenuRow */
    SAVE_MENU_TEXT_QUESTIONS = 3, /* about the first two rows */
    SAVE_MENU_TEXT_SAVING = 5,
    SAVE_MENU_TEXT_SAVED,
    SAVE_MENU_TEXT_FAILED,
    SAVE_MENU_TEXT_YES,
    SAVE_MENU_TEXT_NO,
    SAVE_MENU_TEXT_NO_SAVE /* in place of the area's name */
};

extern MenuTexts *gSaveMenuTexts[]; /* per language */

extern const u8 gMenuGfx[];

void save_slot_get_info(SaveSlotInfo *info, u8 slotIndex);
void draw_text_line(u8 *base, u8 maxTiles, u16 x, u16 y, u8 *text, u8 palette);
void fill_tile_rect(u16 *map, s32 x, s32 y, s32 width, s32 height, u16 firstTile, u8 flag);
u32 vram_tile_index(u8 *addr);

/* The graphics of the menus in gMenuGfx (menu_gfx_get). _LANG: one entry per language */
enum MenuGfx
{
    MENU_GFX_SPRITES, /* of the pause menu and the shop */
    MENU_GFX_SPRITES_LANG,
    MENU_GFX_SAVE_SPRITES = 6,
    MENU_GFX_LABELS_LANG,

    MENU_GFX_PAUSE_BG = 0xD,
    MENU_GFX_PAUSE_BG_LANG,
    MENU_GFX_PAUSE_PALETTES = 0x13,
    MENU_GFX_PAUSE_PALETTES_GBPLAYER,
    MENU_GFX_SUITCASE_MAP, /* the background of the pause menu */
    MENU_GFX_PASSPORTS_MAP,
    MENU_GFX_EMPTY_MAP,
    MENU_GFX_ITEMS_MARIO_MAP, /* the pages of the pause menu */
    MENU_GFX_ITEMS_LUIGI_MAP,
    MENU_GFX_ITEMS_LIST_MAP,
    MENU_GFX_GEAR_MARIO_MAP,
    MENU_GFX_GEAR_LUIGI_MAP,
    MENU_GFX_GEAR_LIST_MAP,
    MENU_GFX_GEAR_SLOT_MAP,        /* pants */
    MENU_GFX_GEAR_TWO_SLOTS_MAP,   /* and a badge */
    MENU_GFX_GEAR_THREE_SLOTS_MAP, /* and an accessory */
    MENU_GFX_STATUS_MARIO_MAP,
    MENU_GFX_STATUS_MARIO_STATS_MAP,
    MENU_GFX_STATUS_LUIGI_MAP,
    MENU_GFX_STATUS_LUIGI_STATS_MAP,

    MENU_GFX_SAVE_BG,
    MENU_GFX_SAVE_BG_LANG,
    MENU_GFX_SAVE_PALETTES = 0x2B,
    MENU_GFX_SAVE_PALETTES_GBPLAYER,
    MENU_GFX_GAME_OVER_MAP, /* of the background, which is that of the save menu */
    MENU_GFX_SAVE_SLOT_MAP, /* the box of a slot without bros */
    MENU_GFX_FILE_SELECT_MAP,
    MENU_GFX_SAVE_MAP,

    MENU_GFX_SHOP_BG,
    MENU_GFX_SHOP_PALETTES,
    MENU_GFX_SHOP_PALETTES_GBPLAYER,
    MENU_GFX_SHOP_MAPS /* enum ShopMap */
};

#endif /* GUARD_MENU_FILE_SELECT_H */
