#ifndef GUARD_MENU_FILE_SELECT_H
#define GUARD_MENU_FILE_SELECT_H

#include "global.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "system/save_slots.h"
#include "text/text_printer.h"

struct FileSelect;
struct SaveSlotInfo;
struct Task;

#define MENU_LANG_TILES 0x1400 /* offset of the tiles with words */

/* Both screens: the text and the frame, and BG2 with the box of the slot if it isn't in use or shows Mario
 * alone */
#define DISPLAY_BROS (DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON)
#define DISPLAY_SLOT_MAP (DISPLAY_BROS | DISPCNT_BG2_ON)

#define ROOM_MARIO_ALONE 0x113 /* a slot saved here has a box without Luigi's part */

/* BG control for the tile map at offset map of VRAM */
#define SLOT_MAP_BGCNT(map) (((map) >> 11) & 0x1F) << 8 | BGCNT_PRIORITY(2)
#define SLOT_MAP_BGCNT_AT(map) ((map) >> 11) << 8 | BGCNT_PRIORITY(2)

/* the next map starts at a multiple of its size */
#define VRAM_END_ROUND_UP(menu)                                            \
    {                                                                      \
        if (MOD((menu)->vramEnd, 0x800) != 0)                              \
            (menu)->vramEnd = DIV((menu)->vramEnd, 0x800) * 0x800 + 0x800; \
    }

const u8 *menu_gfx_get(u32 idx, u32 *len_out);
s32 unpack_to(const u8 *src, void *dst, u32 direct);

/* unpacks tile map `entry` of the menu graphics to the end of the background data, its offset goes to map */
#define LOAD_TILE_MAP(obj, map, entry)                                                \
    {                                                                                 \
        (obj)->packed = menu_gfx_get(entry, NULL);                                    \
        map = (obj)->vramEnd;                                                         \
        MEM_FILL(0, (void *)((obj)->vramEnd + VRAM), 0x800);                          \
        (obj)->bgSize = unpack_to((obj)->packed, (void *)((obj)->vramEnd + VRAM), 0); \
        (obj)->vramEnd += (obj)->bgSize;                                              \
        VRAM_END_ROUND_UP(obj);                                                       \
    }

/* Places a sprite of a menu, drawn with one of the background layers' priorities and moved by nothing else */
#define MENU_SPRITE_SHOW(sprite, posX, posY, prio) \
    {                                              \
        sprite_turn_on(sprite);                    \
        (sprite)->x = (posX);                      \
        (sprite)->y = (posY);                      \
        (sprite)->depth = 0xEFFF;                  \
        SPRITE_SET_PRIORITIES(sprite, prio);       \
        SPRITE_PLAIN(sprite);                      \
    }

/* stays on the last frame of its animation */
#define SPRITE_HOLD_LAST(sprite)               \
    {                                          \
        (sprite)->flags.hold = 1;              \
        (sprite)->flags.mode = ANIM_HOLD_LAST; \
    }

/* The bros in the box of a slot */
#define HERO_SPRITE_X(bro) (188 - (bro) * 40)
#define HERO_SPRITE_Y 104
#define HERO_SPRITE_Y_HIDDEN 180

/* a bro as the sprite record of his party has him */
#define HERO_SPRITE_NEW(sprite, rec)                                 \
    {                                                                \
        sprite = sprite_new(0, (rec).spriteId, 1, -1, -1, -1, -1);   \
        sprite_set_anim(sprite, (rec).record, -1, NULL, 0);          \
        sprite_set_anim(sprite, (rec).record, (rec).frame, NULL, 0); \
    }
/* the picture in the place of a bro who isn't there */
#define MISSING_HERO_SPRITE_NEW(sprite, bro, arg, palMask)   \
    {                                                        \
        obj_palettes_load(5, 0x6002, 0, 0, 0, palMask, -1);  \
        sprite = sprite_new(5, 0x6006, arg, -1, -1, -1, -1); \
        sprite_set_anim(sprite, bro, -1, NULL, 0);           \
    }

/* The two texts, in tiles: the box with the menu and the name of the slot's area */
#define TEXT_BOX_WIDTH 11
#define TEXT_BOX_HEIGHT 11
#define TEXT_BOX_SIZE (TEXT_BOX_WIDTH * TEXT_BOX_HEIGHT * 0x20)
#define AREA_NAME_WIDTH 23
#define AREA_NAME_HEIGHT 3
#define AREA_NAME_SIZE (AREA_NAME_WIDTH * AREA_NAME_HEIGHT * 0x20)

/* The selected save slot, from gSaveSlotCtl. */
#define CUR_SAVE_SLOT (gSaveSlotCtl.bits.slot)

extern void (*gRamDecompressRoutine)(const void *src, void *dst);

/* A text goes on while its byte isn't 0 or follows an 0xFF escape. */
#define TRACK_MORE(text, i) ((text)[i] != 0 || (text)[(i) - 1] == 0xFF)

/* prints a track as far as TRACK_MORE says */
#define PRINT_TRACK(printer, track)            \
    {                                          \
        u32 i;                                 \
        for (i = 0; TRACK_MORE(track, i); i++) \
            text_print_char(printer);          \
    }

/* prints text into the box from line y on */
#define BOX_PRINT(printer, tiles, colour, y, text)                                    \
    {                                                                                 \
        text_printer_setup(printer, tiles, TEXT_BOX_WIDTH, 0, 0, 0, 0, 2, colour, 4); \
        text_set_string(printer, 0, y, text);                                         \
        PRINT_TRACK(printer, text)                                                    \
    }

/* prints a text in one line: line breaks (FF 00) are left out */
#define TEXT_PRINT_LINE(printer)                             \
    do                                                       \
    {                                                        \
        if (printer.text[0] == 0xFF && printer.text[1] == 0) \
            printer.text += 2;                               \
    } while (text_print_char(&printer) != 0)

#define AREA_NAME_PRINT(obj, name)                                                                        \
    {                                                                                                     \
        text_printer_setup(&(obj)->areaPrinter, (obj)->areaTiles, AREA_NAME_WIDTH, 0, 0, 0, 0, 2, 11, 4); \
        text_set_string(&(obj)->areaPrinter, 0, 8, name);                                                 \
        TEXT_PRINT_LINE((obj)->areaPrinter);                                                              \
    }

/* The save menu's texts, per language */
enum SaveMenuText
{
    SAVE_MENU_TEXT_ROWS, /* a text for each SaveMenuRow */
    SAVE_MENU_TEXT_QUESTIONS = 3, /* about the first two rows */
    SAVE_MENU_TEXT_SAVING = 5,
    SAVE_MENU_TEXT_SAVED,
    SAVE_MENU_TEXT_FAILED,
    SAVE_MENU_TEXT_YES,
    SAVE_MENU_TEXT_NO,
    SAVE_MENU_TEXT_NO_SAVE /* in place of the area's name */
};

extern u8 **gSaveMenuTexts[];

/* The width of a character, which the font's table has in 4 bits, one pixel less. */
static inline s32 glyph_width(u32 **fonts, s32 font, s32 ch)
{
    return (fonts[font][ch / 8 + 1] >> ((ch & 7) << 2)) & 0xF;
}

struct FileSelect *file_select_create(struct FileSelect *obj, u8 kind, const u8 *tag, u16 flags);
void file_select_destroy(struct FileSelect *screen, u32 kind);
void file_select_update(struct FileSelect *obj);
u8 file_select_input(struct FileSelect *obj);
void file_select_make_sprites(struct FileSelect *obj);
u16 *file_select_draw_tabs(struct FileSelect *obj, u16 *oam);
void file_select_draw_text(struct FileSelect *obj);
void file_select_load_infos(struct FileSelect *obj);
void file_select_draw(struct FileSelect *obj);
struct Task *file_select_draw_task_create(struct Task *task, u8 kind, const u8 *tag);
bool file_select_fading(struct FileSelect *screen);
void file_select_fade_out(struct FileSelect *obj, u16 colour);
void file_select_fade_in(struct FileSelect *obj);
u16 *file_select_draw_levels(struct FileSelect *obj, u16 *oam);
void save_slot_get_info(struct SaveSlotInfo *info, u8 slotIndex);
void draw_text_line(u8 *base, u8 maxTiles, u16 x, u16 y, u8 *text, u8 palette);
void fill_tile_rect(u16 *map, s32 x, s32 y, s32 width, s32 height, u16 firstTile, u8 flag);
u32 vram_tile_index(u32 addr);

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
    MENU_GFX_SAVE_BG = 0x25,
    MENU_GFX_SAVE_BG_LANG,
    MENU_GFX_SAVE_PALETTES = 0x2B,
    MENU_GFX_SAVE_PALETTES_GBPLAYER,
    MENU_GFX_GAME_OVER_MAP, /* of the background, which is that of the save menu */
    MENU_GFX_SAVE_SLOT_MAP, /* the box of a slot without bros */
    MENU_GFX_SAVE_FRAME_MAP,
    MENU_GFX_SHOP_BG = 0x31,
    MENU_GFX_SHOP_PALETTES,
    MENU_GFX_SHOP_PALETTES_GBPLAYER
};

#endif /* GUARD_MENU_FILE_SELECT_H */
