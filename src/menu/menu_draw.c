/* What the menus draw alike: numbers, coins and time, portraits, levels, the stats with another piece of gear
 * on, single sprites; and how the pause menu is opened. */

#include <string.h>

#include "global.h"
#include "gba/oam.h"
#include "math/fixed.h"
#include "menu/file_select.h"
#include "menu/menu_draw.h"
#include "menu/pause_menu.h"
#include "menu/save_menu.h"
#include "struct/items.h"
#include "struct/party.h"
#include "struct/pause_menu.h"
#include "struct/save_menu.h"
#include "struct/sys.h"
#include "system/heap.h"
#include "system/ram_routines.h"

/* One OAM entry, as draw_number_attrs writes it */
struct OamAttrs
{
    u32 y          : 8;
    u32 affineMode : 2;
    u32 objMode    : 2;
    u32 mosaic     : 1;
    u32 bpp        : 1;
    u32 shape      : 2;

    u32 x         : 9;
    u32 matrixNum : 5;
    u32 size      : 2;

    u16 tileNum    : 10;
    u16 priority   : 2;
    u16 paletteNum : 4;
    u16 affineParam;
};

/* The first tile of each font (draw_number_sprites) */
struct DigitTileBases
{
    u32 tile[3];
};

extern const struct DigitTileBases gDigitTileBases;
extern const u8 gSpriteHeights[];

/* draw_sprite, inline */
static inline u16 *draw_sprite_inline(u16 *oam, s16 x, s16 y, u8 mode, u8 shape, u8 size, u16 tile, u8 prio,
                                      u8 palette, u8 flipH, u8 flipV)
{
    u8 heights[3][4];
    u16 attrY;
    u16 attrX;
    u8 flip;

    memcpy(heights, gSpriteHeights, sizeof(heights));
    if (y < 0 && y < heights[shape][size])
        return oam;

    attrY = y & 0xFF;
    attrX = OAM_X(x);
    flip = flipV << 4 | flipH << 3;
    oam[0] = attrY | (shape << 14 | mode << 10);
    oam[1] = attrX | (size << 14 | flip << 9);
    oam[2] = (palette << 12 | prio << 10) | tile;
    oam += 4;
    return oam;
}

/* oam_write_attrs, inline */
static inline u16 *oam_write_attrs_inline(u16 *oam, u16 y, u8 affineMode, u8 objMode, u8 mosaic, u8 is8bpp,
                                          u8 shape, u16 x, u8 matrixOrFlip, u8 size, u16 tile, u8 priority,
                                          u8 palette)
{
    oam[0] = y | (shape << 14 | is8bpp << 13 | mosaic << 12 | objMode << 10 | affineMode << 8);
    oam[1] = x | (size << 14 | matrixOrFlip << 9);
    oam[2] = tile | (palette << 12 | priority << 10);
    return oam + 4;
}

/* Draws a number, one sprite per digit, in a field of width digits (NUMBER_CENTERED, NUMBER_RIGHT). spacing
 * is the distance of the digits (-1: 8 pixels), palette -1 the one of the font. */
u16 *draw_number_sprites(u8 flags, u32 value, u16 *oam, u16 x, u16 y, u16 width, s32 palette, s32 spacing)
{
    u16 count = decimal_digits(value);
    u8 step;
    s32 i;

    if (spacing == -1)
        step = 8;
    else
        step = spacing;

    for (i = 0; i < count; i++)
    {
        s32 place = 1;
        struct DigitTileBases bases = gDigitTileBases;
        u16 px = x + i * step;
        s32 j;
        u16 tile;
        u8 pal;

        if (width != count)
        {
            switch (flags & (NUMBER_CENTERED | NUMBER_RIGHT))
            {
            case NUMBER_RIGHT:
                px += (width - count) * step;
                break;
            case NUMBER_CENTERED:
                px += ((width - count) * step) >> 1;
                break;
            }
        }

        for (j = 0; j < count - i - 1; j++)
            place *= 10;

        tile = bases.tile[flags & NUMBER_FONT_MASK] + DIV(value, place) * 2 + 32;
        value -= DIV(value, place) * place;

        if (palette != -1)
        {
            pal = palette;
        }
        else if (flags & NUMBER_PALETTE_4)
        {
            pal = 4;
        }
        else
        {
            u8 font2 = flags & NUMBER_FONT_2;

            pal = font2 != 0;
        }

        oam = oam_write_attrs_inline(oam, y, 0, 0, 0, 0, OAM_SHAPE_TALL, px, 0, 0, tile, 1, pal);
    }

    return oam;
}

/* Draws a number like draw_number_sprites, with fixed colours and distances. Returns how many digits it
 * has. */
u8 draw_number_attrs(u8 flags, s32 value, struct OamAttrs *oam, u16 x, u16 y, u16 width)
{
    u16 digits;
    s32 i;
    u8 digitWidth = 8;

    digits = decimal_digits(value);
    for (i = 0; i < digits; i++)
    {
        s32 placeValue = 1;
        s32 j;

        oam->y = y;
        oam->objMode = 0;
        oam->bpp = 0;
        oam->shape = OAM_SHAPE_TALL;
        oam->x = x + i * digitWidth;

        if (width != digits)
        {
            switch (flags & (NUMBER_CENTERED | NUMBER_RIGHT))
            {
            case NUMBER_RIGHT:
                oam->x += (width - digits) * 8;
                break;
            case NUMBER_CENTERED:
                oam->x += ((width - digits) * 8) >> 1;
                break;
            }
        }

        oam->size = 0;

        for (j = 0; j < digits - i - 1; j++)
            placeValue *= 10;

        if (flags & NUMBER_FONT_1)
            oam->tileNum = DIV(value, placeValue) * 2 + 53;
        else
            oam->tileNum = DIV(value, placeValue) * 2 + 33;

        value -= DIV(value, placeValue) * placeValue;
        oam->priority = 1;

        if (flags & NUMBER_PALETTE_4)
            oam->paletteNum = 4;
        else
            oam->paletteNum = 0;

        oam++;
    }

    return digits;
}

/* Draws the coins and the play time of a file. */
u16 *draw_coins_and_time(u16 *oam, u8 hours, u8 minutes, u16 value)
{
    oam = draw_number_sprites(NUMBER_RIGHT, value, oam, 136, 40, 4, -1, 7);

    if (hours > 99)
    {
        oam = draw_number_sprites(NUMBER_FONT_2, 99, oam, 186, 40, 1, -1, -1);
    }
    else
    {
        if (hours < 10)
            oam = draw_number_sprites(NUMBER_FONT_2, 0, oam, 186, 40, 1, -1, -1);
        oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_2, hours, oam, 186, 40, 2, -1, 6);
    }

    if (minutes > 59)
    {
        oam = draw_number_sprites(NUMBER_FONT_2, 59, oam, 200, 40, 1, -1, -1);
    }
    else
    {
        if (minutes < 10)
            oam = draw_number_sprites(NUMBER_FONT_2, 0, oam, 200, 40, 1, -1, -1);
        oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_2, minutes, oam, 200, 40, 2, -1, 6);
    }

    oam = draw_sprite_inline(oam, 197, 40, 0, OAM_SHAPE_TALL, 0, TILE_COLON, 2, 1, 0, 0);
    oam = draw_sprite_inline(oam, 124, 32, 0, OAM_SHAPE_WIDE, 3, 172, 2, 1, 0, 0);
    oam = draw_sprite_inline(oam, 188, 32, 0, OAM_SHAPE_SQUARE, 2, 204, 2, 1, 0, 0);
    return oam;
}

/* Draws the faces of the bros in a file; a flag says that he looks different (other tiles and colours). */
u16 *draw_file_portraits(u16 *oam, u8 member0Active, u8 member1Active)
{
    u16 tiles[2] = { member0Active ? 212 : 192, member1Active ? 212 : 192 };
    u8 pals[2] = { member0Active ? 3 : 2, member1Active ? 3 : 2 };
    s32 i;

    for (i = 0; i < 2; i++)
    {
        oam = draw_sprite_inline(oam, 172 - (i * 40), 68, 0, OAM_SHAPE_SQUARE, 2, tiles[i] + 32, 3, pals[i],
                                 0, 0);
        oam = draw_sprite_inline(oam, 172 - (i * 40), 100, 0, OAM_SHAPE_WIDE, 1, tiles[i] + 48, 3, pals[i], 0,
                                 0);
    }

    return oam;
}

/* Draws the levels of the bros in a file, or only the first one. */
u16 *draw_file_levels(u16 *oam, u8 first, u8 second, u8 onlyFirst)
{
    u8 values[2];
    s32 i;

    values[0] = first;
    values[1] = second;
    for (i = 0; i < 2; i++)
    {
        if (i != 0 && onlyFirst)
            break;

        oam = draw_sprite_inline(oam, 160 - i * 40, 96, 0, OAM_SHAPE_WIDE, 1, 152, 0, 0, 0, 0);
        oam = draw_number_sprites(NUMBER_RIGHT, values[i], oam, 185 - i * 40, 89, 2, -1, -1);
    }

    return oam;
}

/* Draws a stat that the gear raises, with an arrow up. */
u16 *draw_raised_stat(u16 *oam, u8 bro, u8 stat)
{
    s32 x = (((stat - GEAR_STAT_MAX_HP) & 2) >> 1) * 104;

    switch (stat)
    {
    case GEAR_STAT_MAX_HP:
        oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].maxHp, oam, x + 72, 100, 3, -1, -1);
        break;
    case GEAR_STAT_DEF:
        oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].def, oam, x + 72, 100, 3, -1, -1);
        break;
    case GEAR_STAT_MAX_BP:
        oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].maxBp, oam, x + 72, 100, 3, -1, -1);
        break;
    case GEAR_STAT_POW:
        oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].pow, oam, x + 72, 100, 3, -1, -1);
        break;
    }

    oam = draw_sprite_inline(oam, x + 64, 100, 0, OAM_SHAPE_TALL, 0, TILE_RISES, 2, 2, 0, 0);
    return oam;
}

/* What a stat is with a gear on, at most 999 */
#define STAT_WITH_GEAR(value, gear, stat, base) \
    if ((gear).stat1 == (stat))                 \
        (value) = (base) + (gear).amount1;      \
    else if ((gear).stat2 == (stat))            \
        (value) = (base) + (gear).amount2;      \
    else                                        \
        (value) = (base);                       \
                                                \
    if ((value) > STAT_MAX)                     \
    (value) = STAT_MAX

/* Draws the new value of a stat, with an arrow in front that says whether it gets better. */
#define DRAW_NEW_STAT(oam, x, value, current)                                                     \
    {                                                                                             \
        oam = draw_number_sprites(NUMBER_CENTERED, value, oam, (x) + 8, 100, 3, -1, -1);          \
                                                                                                  \
        if ((current) < (value))                                                                  \
            oam = draw_sprite_inline(oam, x, 100, 0, OAM_SHAPE_TALL, 0, TILE_RISES, 2, 2, 0, 0);  \
        else if ((current) > (value))                                                             \
            oam = draw_sprite_inline(oam, x, 100, 0, OAM_SHAPE_TALL, 0, TILE_FALLS, 2, 2, 0, 0);  \
        else                                                                                      \
            oam = draw_sprite_inline(oam, x, 108, 0, OAM_SHAPE_SQUARE, 0, TILE_SAME, 2, 0, 0, 0); \
    }

/* Draws what HP and DEF the bro would have with other pants, and what else they do. Nothing if he cannot have
 * them: the other bro wears the only ones (unless forceDraw), or they do not fit him. */
u16 *draw_pants_stats(u16 *oam, u8 bro, u8 prevGear, u8 gear, u8 forceDraw)
{
    s32 value;

    if (gParty->pantsCount[gear] == 1 && gParty->bros[bro ^ 1].gear[WORN_PANTS] == gear && !forceDraw)
        return oam;
    if (((gPantsTable[gear].wearers >> bro) & 1) == 0)
        return oam;

    STAT_WITH_GEAR(value, gPantsTable[gear], GEAR_STAT_MAX_HP, gParty->bros[bro].maxHpBase);
    if (value != 0)
        DRAW_NEW_STAT(oam, 64, value, gParty->bros[bro].maxHp)

    STAT_WITH_GEAR(value, gPantsTable[gear], GEAR_STAT_DEF, gParty->bros[bro].defBase);
    if (value != 0)
        DRAW_NEW_STAT(oam, 168, value, gParty->bros[bro].def)

    oam = draw_gear_effects(oam, gPantsTable[prevGear].stat2, gPantsTable[gear].stat2);
    return oam;
}

extern const u8 gHeapTagPauseMenu[];
extern const u8 gHeapTagSaveMenu[];

/* Draws what BP and POW the bro would have with another badge, and what else it does. Nothing if the other
 * bro wears the only one (unless forceDraw). */
u16 *draw_badge_stats(u16 *oam, u8 bro, u8 prevGear, u8 gear, u8 forceDraw)
{
    s32 value;

    if (gParty->badgeCount[gear] == 1 && gParty->bros[bro ^ 1].gear[WORN_BADGE] == gear && !forceDraw)
        return oam;

    STAT_WITH_GEAR(value, gBadgeTable[gear], GEAR_STAT_MAX_BP, gParty->bros[bro].maxBpBase);
    if (value != 0)
        DRAW_NEW_STAT(oam, 64, value, gParty->bros[bro].maxBp)

    STAT_WITH_GEAR(value, gBadgeTable[gear], GEAR_STAT_POW, gParty->bros[bro].powBase);
    if (value != 0)
        DRAW_NEW_STAT(oam, 168, value, gParty->bros[bro].pow)

    if (prevGear == GEAR_NONE)
        oam = draw_gear_effects(oam, GEAR_STAT_NONE, gBadgeTable[gear].stat2);
    else
        oam = draw_gear_effects(oam, gBadgeTable[prevGear].stat2, gBadgeTable[gear].stat2);

    return oam;
}

/* Draws the icons of what the old and the new gear do besides raising a stat, with an arrow in between. */
u16 *draw_gear_effects(u16 *oam, u8 oldEffect, u8 newEffect)
{
    if (oldEffect < GEAR_STAT_MAX_HP)
    {
        if (oldEffect != newEffect && oldEffect != GEAR_STAT_NONE)
            oam = draw_sprite_inline(oam, 32, 120, 0, OAM_SHAPE_SQUARE, 1, 328, 0, 0, 0, 0);

        if (gGearEffectTexts[oldEffect].icon != 0)
        {
            oam = draw_sprite_inline(oam, 8, 116, 0, OAM_SHAPE_WIDE, 2,
                                     gGearEffectTexts[oldEffect].icon * 8 - 608, 2, 2, 0, 0);
        }
    }

    if (newEffect < GEAR_STAT_MAX_HP && oldEffect != newEffect && gGearEffectTexts[newEffect].icon != 0)
    {
        oam = draw_sprite_inline(oam, 112, 116, 0, OAM_SHAPE_WIDE, 2,
                                 gGearEffectTexts[newEffect].icon * 8 - 608, 2, 2, 0, 0);
    }

    return oam;
}

/* Unpacks the letters of the language into the buffer. */
void label_tiles_unpack(u8 *buffer)
{
    const void *tiles = menu_gfx_get(gSys.lang + MENU_GFX_LABELS_LANG, NULL);

    unpack_to(tiles, buffer + 66 * TILE_SIZE_4BPP, 0);
}

/* Writes a sprite to the OAM buffer. Returns the next free entry. */
u16 *draw_sprite(u16 *oam, s16 x, s16 y, u8 mode, u8 shape, u8 size, u16 tile, u8 prio, u8 palette, u8 flipH,
                 u8 flipV)
{
    u8 heights[3][4];
    u16 attrY;
    u16 attrX;
    u8 flip;

    memcpy(heights, gSpriteHeights, sizeof(heights));
    if (y < 0 && y < heights[shape][size])
        return oam;

    attrY = y & 0xFF;
    attrX = OAM_X(x);
    flip = flipV << 4 | flipH << 3;
    oam[0] = attrY | (shape << 14 | mode << 10);
    oam[1] = attrX | (size << 14 | flip << 9);
    oam[2] = (palette << 12 | prio << 10) | tile;
    oam += 4;
    return oam;
}

/* Writes an OAM entry. Returns the next one. */
u16 *oam_write_attrs(u16 *oam, u16 y, u8 affineMode, u8 objMode, u8 mosaic, u8 is8bpp, u8 shape, u16 x,
                     u8 matrixOrFlip, u8 size, u16 tile, u8 priority, u8 palette)
{
    return oam_write_attrs_inline(oam, y, affineMode, objMode, mosaic, is8bpp, shape, x, matrixOrFlip, size,
                                  tile, priority, palette);
}

/* Opens the pause menu (0) or the save menu (1). mode: PauseMenu.mode. */
void menu_open(u32 mode, u32 toSave)
{
    if (toSave == 0)
    {
        struct PauseMenu *menu = heap_new(sizeof(struct PauseMenu), 0, gHeapTagPauseMenu, 0);

        pause_menu_init(menu, 8, gHeapTagPauseMenu, mode, -2, 0);
    }
    else
    {
        struct SaveMenu *menu = heap_new(sizeof(struct SaveMenu), 0, gHeapTagSaveMenu, 0);

        save_menu_create(menu, 8, gHeapTagSaveMenu, -2);
    }
}
