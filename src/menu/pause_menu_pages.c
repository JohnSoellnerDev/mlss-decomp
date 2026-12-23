/* How the sprites of each page of the pause menu are drawn: portraits, numbers, icons, lists. */

#include <string.h>
#include "global.h"
#include "menu/menu_draw.h"
#include "menu/pause_menu_pages.h"
#include "menu/pause_menu_view.h"
#include "script/script_vars.h"
#include "struct/game_vars.h"
#include "struct/items.h"
#include "struct/party.h"
#include "struct/pause_menu.h"
#include "struct/sys.h"
#include "system/ram_routines.h"

/* 99 hours and 59 minutes, in frames */
#define MAX_PLAY_TIME ((99 * 60 + 59) * 60 * 60)

/* Who wears a piece of gear: 1 Mario, 2 Luigi, 3 both */
#define WORN_BY(who, id, worn)                                                    \
    if ((id) == gParty->bros[0].gear[worn] && (id) == gParty->bros[1].gear[worn]) \
        (who) = 3;                                                                \
    else if ((id) == gParty->bros[0].gear[worn])                                  \
        (who) = 1;                                                                \
    else if ((id) == gParty->bros[1].gear[worn])                                  \
    (who) = 2

/* The gear raises this stat (otherwise it has another effect, or none) */
#define IS_GEAR_STAT(stat) ((stat) >= GEAR_STAT_MAX_HP && (stat) != GEAR_NONE)

/* Draws the overview: the play time, the stars and coins, and HP, BP and level of the bros. */
u16 *pause_overview_draw(struct PauseMenu *menu, u16 *oam)
{
    u16 tiles[2] = { gPartySpriteRecs[0].hud ? 0x270 : 0x110, gPartySpriteRecs[1].hud ? 0x270 : 0x110 };
    u8 pals[2] = { gPartySpriteRecs[0].hud ? 7 : 6, gPartySpriteRecs[1].hud ? 7 : 6 };
    u32 frames;
    s32 time;
    s32 value;
    s32 i;
    u32 digitX;
    s32 row;
    s32 item;
    s32 nextItem;

    if (menu->waveFlag != 0)
        oam = draw_bro_levels(menu, oam);
    oam = draw_number_sprites(NUMBER_RIGHT, gParty->coins, oam, 0x6C, 8, 4, -1, 7);
    frames = gSys.playTime;
    if (frames > MAX_PLAY_TIME)
    {
        oam = draw_number_sprites(NUMBER_FONT_2, 99, oam, 0x9E, 8, 2, -1, 6);
        oam = draw_number_sprites(NUMBER_FONT_2, 59, oam, 0xAC, 8, 2, -1, 6);
    }
    else
    {
        time = DIV(frames, 60);
        for (i = 0; i <= 1; i++)
        {
            digitX = 0xAC;
            time = time / 60;
            value = MOD(time, i != 0 ? 99 : 60);
            if (DIV(value, 10) == 0)
            {
                oam = draw_number_sprites(NUMBER_FONT_2, 0, oam, 0xAC - i * 14, 8, 1, -1, -1);
                digitX = 0xB2;
            }
            oam = draw_number_sprites(NUMBER_FONT_2, value, oam, digitX - i * 14, 8, 2, -1, 6);
        }
    }
    oam = draw_sprite(oam, 0xA9, 8, 0, OAM_SHAPE_TALL, 0, TILE_COLON, 2, 1, 0, 0);
    oam = draw_sprite(oam, 0x60, 0, 0, OAM_SHAPE_WIDE, 3, 0x100, 2, 1, 0, 0);
    oam = draw_sprite(oam, 0xA0, 0, 0, OAM_SHAPE_SQUARE, 2, 0x120, 2, 1, 0, 0);
    oam = draw_sprite(oam, 0x20, 0, 0, OAM_SHAPE_WIDE, 3, 0x160, 2, 4, 0, 0);
    oam = draw_sprite(oam, 0xC0, 0, 0, OAM_SHAPE_SQUARE, 2, 0x184, 2, 4, 0, 0);
    oam = draw_sprite(oam, 0xB0, 0x10, 0, OAM_SHAPE_SQUARE, 1, 0x180, 2, 4, 0, 0);
    oam = draw_sprite(oam, 0x72, 0x67, 0, OAM_SHAPE_SQUARE, 2, 0x194, 2, 4, 0, 0);
    oam = draw_sprite(oam, 0x72, 0x87, 0, OAM_SHAPE_WIDE, 1, 0x1A4, 2, 4, 0, 0);
    row = 0;
    for (item = 0; item < menu->rowCount; item++, row++)
    {
        if (item == 0 && !GAME_FLAG(FLAG_MAP))
            row++;
        if (menu->row != menu->rowCount - (nextItem = item + 1))
            oam = draw_sprite(oam, 8, menu->rowCount * 16 + 0x20 - item * 24, 0, OAM_SHAPE_SQUARE, 2,
                              (u16)(0xB0 - row * 16), 2, 3, 0, 0);
        oam = draw_sprite(oam, 0x10, menu->rowCount * 16 + 0x30 - item * 24, 0, OAM_SHAPE_SQUARE, 1, 0x68, 2,
                          5, 0, 0);
    }
    {
        s32 bro;

        for (bro = 0; bro <= 1; bro++)
        {
            oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].hp, oam, 0xA0 - bro * 0x60, 0x50, 3,
                                      -1, -1);
            oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].maxHp, oam, 0xC0 - bro * 0x60, 0x54,
                                      3, -1, -1);
            oam = draw_sprite(oam, 0xB9 - bro * 0x60, 0x58, 0, OAM_SHAPE_SQUARE, 0, TILE_SLASH, 1, 0, 0, 0);
            oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].bp, oam, 0xA0 - bro * 0x60, 0x68, 3,
                                      -1, -1);
            oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].maxBp, oam, 0xC0 - bro * 0x60, 0x6C,
                                      3, -1, -1);
            oam = draw_sprite(oam, 0xB9 - bro * 0x60, 0x70, 0, OAM_SHAPE_SQUARE, 0, TILE_SLASH, 1, 0, 0, 0);
            oam = draw_sprite(oam, 0xBC - bro * 0x60, 0x2C, 0, OAM_SHAPE_SQUARE, 2, (u16)(tiles[bro] + 0x20),
                              3, pals[bro], 0, 0);
            oam = draw_sprite(oam, 0xBC - bro * 0x60, 0x4C, 0, OAM_SHAPE_WIDE, 1, (u16)(tiles[bro] + 0x30), 3,
                              pals[bro], 0, 0);
            oam = DRAW_STAT_NAME(oam, 0x80 - bro * 0x60, 0x50, TILE_HP);
            oam = DRAW_STAT_NAME(oam, 0x80 - bro * 0x60, 0x68, TILE_BP);
        }
    }
    return oam;
}

/* The tiles of the names of the stats and their highest values, both in the order of ITEM_KIND_RAISE_... */
extern const u16 gStatLabelTiles[];
extern const u16 gStatMaxima[];

/* Draws the items page: the icons of the list, and below what the item does for each bro: his HP and BP, or
 * the stat it raises. */
u16 *pause_items_draw(struct PauseMenu *menu, u16 *oam)
{
    u16 tileBases[2] = { gPartySpriteRecs[0].hud != 0 ? 0x270 : 0x110,
                         gPartySpriteRecs[1].hud != 0 ? 0x270 : 0x110 };
    s32 slot;
    s32 idx;
    s32 i;
    s32 bro;

    u8 palettes[2] = { gPartySpriteRecs[0].hud != 0 ? 7 : 6, gPartySpriteRecs[1].hud != 0 ? 7 : 6 };

    if (menu->itemCount[menu->itemList] > 6)
    {
        s32 n;

        for (n = 0; n < 2; n++)
            oam = draw_sprite(oam, 0x7C, n * 0x49, 0, OAM_SHAPE_SQUARE, 0, TILE_LIST_ARROW, 0, 2, 0, n);
    }
    if (menu->itemList != BAG_KEY_ITEMS)
    {
        idx = ITEM_PICK(menu) - menu->itemRow[menu->itemList];
        if (idx < 0)
            idx = menu->itemCount[menu->itemList] + ITEM_PICK(menu) - menu->itemRow[menu->itemList];
        for (slot = 0; slot < (menu->itemCount[menu->itemList] > 5 ? 6 : menu->itemCount[menu->itemList]);
             slot++)
        {
            u32 tile;

            if (menu->itemList != BAG_ITEMS)
                tile = menu->beans[idx];
            else
                tile = menu->items[idx];
            if (menu->itemList != BAG_ITEMS)
                tile += 0x1B5;
            else
                tile = (u16)(0x1AC + gItemTable[tile].icon);
            oam = DRAW_ICON(oam, 0x46, slot * 11 + 9, (u16)(tile + 0x20));
            idx++;
            if (idx >= menu->itemCount[menu->itemList])
                idx = 0;
        }
    }
    oam = draw_sprite(oam, 0x20, 4, 0, OAM_SHAPE_SQUARE, 2, (u16)(menu->itemList * 16 + 0x220), 1, 2, 0, 0);
    for (i = 0; i < 2; i++)
    {
        u8 mark = menu->itemList + i + 1;

        if (mark > 2)
            mark -= 3;
        oam = draw_sprite(oam, 0x20 - i * 0x18, 0x30, 0, OAM_SHAPE_SQUARE, 1, (u16)(mark * 4 + 0x250), 1, 2,
                          0, 0);
        oam =
            draw_sprite(oam, 0x20 - i * 0x18, 0x40, 0, OAM_SHAPE_SQUARE, 1, (u16)(0x152 - i * 4), 1, 0, 0, 0);
        oam = draw_sprite(oam, 0x18 - i * 0x18, 0x28, 0, OAM_SHAPE_SQUARE, 2, 0x70, 1, 0, 0, 0);
    }
    for (bro = 0; bro < 2; bro++)
    {
        const struct ItemEntry *row = &PICKED_ITEM(menu);
        u16 cur[6] = { gParty->bros[bro].maxHpBase, gParty->bros[bro].speed, gParty->bros[bro].stache,
                       gParty->bros[bro].maxBpBase, gParty->bros[bro].pow,   gParty->bros[bro].def };
        u16 max[6];

        memcpy(max, gStatMaxima, sizeof max);
        if (menu->itemList == BAG_ITEMS && PICKED_ITEM(menu).kind >= ITEM_KIND_RAISE_MAX_HP &&
            PICKED_ITEM(menu).kind <= ITEM_KIND_RAISE_DEF)
        {
            u8 stat = row->kind - ITEM_KIND_RAISE_MAX_HP;

            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_1, cur[stat], oam, 0xA8 - bro * 0x70, 0x6C,
                                      3, -1, -1);
            if (cur[stat] <= max[stat])
            {
                if (cur[stat] + row->amount >= max[stat])
                    oam = draw_number_sprites(0, max[stat], oam, 0xC8 - bro * 0x70, 0x6C, 3, -1, -1);
                else
                    oam = draw_number_sprites(0, cur[stat] + row->amount, oam, 0xC8 - bro * 0x70, 0x6C, 3, -1,
                                              -1);
                oam =
                    draw_sprite(oam, 0xC2 - bro * 0x70, 0x74, 0, OAM_SHAPE_SQUARE, 0, TILE_ARROW, 1, 0, 0, 0);
            }
        }
        else if (menu->itemList == BAG_ITEMS && PICKED_ITEM(menu).kind == ITEM_KIND_RAISE_CHOSEN)
        {
            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_1, cur[menu->reelStat], oam,
                                      0xA8 - bro * 0x70, 0x6C, 3, -1, -1);
            if (cur[menu->reelStat] != max[menu->reelStat])
            {
                oam = draw_number_sprites(0, cur[menu->reelStat] + row->amount, oam, 0xC8 - bro * 0x70, 0x6C,
                                          3, -1, -1);
                oam =
                    draw_sprite(oam, 0xC2 - bro * 0x70, 0x74, 0, OAM_SHAPE_SQUARE, 0, TILE_ARROW, 1, 0, 0, 0);
            }
        }
        else
        {
            oam = draw_number_sprites(NUMBER_RIGHT, gParty->bros[bro].hp, oam, 0xA8 - bro * 0x70, 0x64, 3, -1,
                                      -1);
            oam = draw_number_sprites(1, gParty->bros[bro].maxHp, oam, 0xC8 - bro * 0x70, 0x64, 3, -1, -1);
            oam = draw_sprite(oam, 0xC2 - bro * 0x70, 0x6C, 0, OAM_SHAPE_SQUARE, 0, TILE_SLASH, 1, 0, 0, 0);
            oam = draw_number_sprites(NUMBER_RIGHT, gParty->bros[bro].bp, oam, 0xA8 - bro * 0x70, 0x74, 3, -1,
                                      -1);
            oam = draw_number_sprites(1, gParty->bros[bro].maxBp, oam, 0xC8 - bro * 0x70, 0x74, 3, -1, -1);
            oam = draw_sprite(oam, 0xC2 - bro * 0x70, 0x7C, 0, OAM_SHAPE_SQUARE, 0, TILE_SLASH, 1, 0, 0, 0);
        }
        oam = draw_sprite(oam, 0x78 - bro * 0x70, 0x58, 0, OAM_SHAPE_SQUARE, 2, (u16)(tileBases[bro] + 0x20),
                          3, palettes[bro], 0, 0);
        oam = draw_sprite(oam, 0x78 - bro * 0x70, 0x78, 0, OAM_SHAPE_WIDE, 1, (u16)(tileBases[bro] + 0x30), 3,
                          palettes[bro], 0, 0);
    }
    return oam;
}

/* Draws the names of the numbers on the items page: HP and BP, or for an item that raises a stat its name. */
u16 *pause_items_draw_labels(struct PauseMenu *menu, u16 *oam)
{
    u16 tiles[6];
    s32 i;

    for (i = 0; i < 2; i++)
    {
        memcpy(tiles, gStatLabelTiles, sizeof tiles);
        if (menu->itemList == BAG_ITEMS && PICKED_ITEM(menu).kind >= ITEM_KIND_RAISE_MAX_HP &&
            PICKED_ITEM(menu).kind <= ITEM_KIND_RAISE_DEF)
        {
            oam = DRAW_STAT_NAME(oam, 0x88 - i * 0x70, 0x6C,
                                 (u16)(tiles[PICKED_ITEM(menu).kind - ITEM_KIND_RAISE_MAX_HP] + 0x20));
        }
        else if (menu->itemList == BAG_ITEMS && PICKED_ITEM(menu).kind == ITEM_KIND_RAISE_CHOSEN)
        {
            oam = DRAW_STAT_NAME(oam, 0x88 - i * 0x70, 0x6C, (u16)(tiles[menu->reelStat] + 0x20));
        }
        else
        {
            oam = DRAW_STAT_NAME(oam, 0x88 - i * 0x70, 0x64, TILE_HP);
            oam = DRAW_STAT_NAME(oam, 0x88 - i * 0x70, 0x74, TILE_BP);
        }
    }
    return oam;
}

/* Draws the gear page: the icon on its way to the bro, then either the open list, with who wears what and how
 * the gear under the cursor would change the stats, or the kinds of gear with the stats they raise. */
u16 *pause_gear_draw(struct PauseMenu *menu, u16 *oam)
{
    u8 worn[3] = { gParty->bros[menu->gearBro].gear[WORN_PANTS], gParty->bros[menu->gearBro].gear[WORN_BADGE],
                   gParty->bros[menu->gearBro].gear[WORN_ACCESSORY] };
    u8 *lists[3] = { menu->pants, menu->badges, menu->accessories };
    u8 stat1;
    u8 stat2;
    s32 row;
    u16 rowTile;
    u16 iconTile;
    s32 slot;
    s32 wornBy;
    s32 i;

    if (menu->gearSwap == 1)
    {
        if (GEAR_LIST(menu) == GEAR_PANTS)
            iconTile = TILE_PANTS + gPantsTable[menu->pants[menu->gearCursor]].wearers;
        else if (GEAR_LIST(menu) == GEAR_BADGES)
            iconTile = TILE_BADGE;
        else if (GEAR_LIST(menu) == GEAR_ACCESSORIES)
            iconTile = TILE_ACCESSORY;
        oam = DRAW_ICON(oam, menu->iconX >> 8, menu->iconY >> 8, iconTile);
    }

    switch (GEAR_LIST(menu))
    {
    case GEAR_PANTS:
        if (gParty->bros[menu->gearBro].gear[WORN_PANTS] == GEAR_NONE)
        {
            stat1 = GEAR_NONE;
            stat2 = GEAR_NONE;
        }
        else
        {
            stat1 = gPantsTable[gParty->bros[menu->gearBro].gear[WORN_PANTS]].stat1;
            stat2 = gPantsTable[gParty->bros[menu->gearBro].gear[WORN_PANTS]].stat2;
        }
        break;
    case GEAR_BADGES:
        if (gParty->bros[menu->gearBro].gear[WORN_BADGE] == GEAR_NONE)
        {
            stat1 = GEAR_NONE;
            stat2 = GEAR_NONE;
        }
        else
        {
            stat1 = gBadgeTable[gParty->bros[menu->gearBro].gear[WORN_BADGE]].stat1;
            stat2 = gBadgeTable[gParty->bros[menu->gearBro].gear[WORN_BADGE]].stat2;
        }
        break;
    case GEAR_ACCESSORIES:
        stat1 = GEAR_NONE;
        if (gParty->bros[menu->gearBro].gear[WORN_ACCESSORY] == GEAR_NONE)
            stat2 = GEAR_NONE;
        else
            stat2 = gAccessoryTable[gParty->bros[menu->gearBro].gear[WORN_ACCESSORY]].stat;
        break;
    }

    if (menu->gearList & GEAR_LIST_OPEN)
    {
        oam = draw_sprite(oam, 0x60, 0, 0, OAM_SHAPE_TALL, 2, (u16)(GEAR_LIST(menu) * 8 + TILE_GEAR_LISTS), 2,
                          2, 0, 0);
    }
    else
    {
        /* the more kinds there are, the higher the first one */
        oam = draw_sprite(oam, 0x60, 0x20 - GAME_FLAG(FLAG_BADGES) * 16 - GAME_FLAG(FLAG_ACCESSORIES) * 8, 0,
                          OAM_SHAPE_TALL, 2, TILE_GEAR_LISTS, 2, 2, 0, 0);
        if (GAME_FLAG(FLAG_BADGES))
            oam = draw_sprite(oam, 0x60, 0x30 - GAME_FLAG(FLAG_ACCESSORIES) * 16, 0, OAM_SHAPE_TALL, 2,
                              TILE_GEAR_LISTS + 8, 2, 2, 0, 0);
        if (GAME_FLAG(FLAG_ACCESSORIES))
            oam = draw_sprite(oam, 0x60, 0x38, 0, OAM_SHAPE_TALL, 2, TILE_GEAR_LISTS + 0x10, 2, 2, 0, 0);
    }

    if (menu->gearList & GEAR_LIST_OPEN)
    {
        if (menu->gearCursor + menu->gearScroll < menu->gearCount[GEAR_LIST(menu)])
            slot = menu->gearCursor + menu->gearScroll;
        else
            slot = menu->gearScroll - (menu->gearCount[GEAR_LIST(menu)] - menu->gearCursor);
        if (menu->gearCount[GEAR_LIST(menu)] > 6)
        {
            for (i = 0; i < 2; i++)
                oam = draw_sprite(oam, 0x98, 0xF + i * 0x4A, 0, OAM_SHAPE_SQUARE, 0, TILE_LIST_ARROW, 0, 2, 0,
                                  i);
        }
        for (row = 0; row < (menu->gearCount[GEAR_LIST(menu)] > 5 ? 6 : menu->gearCount[GEAR_LIST(menu)]);
             row++)
        {
            wornBy = 0;
            if (GEAR_LIST(menu) == GEAR_PANTS)
            {
                rowTile = TILE_PANTS + gPantsTable[menu->pants[slot]].wearers;
                WORN_BY(wornBy, menu->pants[slot], WORN_PANTS);
            }
            else if (GEAR_LIST(menu) == GEAR_BADGES)
            {
                rowTile = TILE_BADGE;
                WORN_BY(wornBy, menu->badges[slot], WORN_BADGE);
            }
            else if (GEAR_LIST(menu) == GEAR_ACCESSORIES)
            {
                rowTile = TILE_ACCESSORY;
                WORN_BY(wornBy, menu->accessories[slot], WORN_ACCESSORY);
            }
            oam = DRAW_ICON(oam, 0x64, row * 11 + 0x18, rowTile);
            if (wornBy == 3)
            {
                slot--;
                for (i = 0; i < 2; i++)
                    oam = DRAW_ICON(oam, 0x56 + i * 6, row * 11 + 0x18, TILE_WORN_BY_MARIO + i);
            }
            else
            {
                slot--;
                if (wornBy != 0)
                    oam = DRAW_ICON(oam, 0x5C, row * 11 + 0x18, wornBy + TILE_WORN_BY_MARIO - 1);
            }
            if (slot < 0)
                slot = menu->gearCount[GEAR_LIST(menu)] - 1;
        }

        if (GEAR_LIST(menu) == GEAR_PANTS)
        {
            DRAW_GEAR_STATS(oam, TILE_HP, gParty->bros[menu->gearBro].maxHp, TILE_DEF,
                            gParty->bros[menu->gearBro].def);
            oam = draw_pants_stats(oam, menu->gearBro, worn[GEAR_LIST(menu)],
                                   lists[GEAR_LIST(menu)][menu->gearCursor], 0);
        }
        else if (GEAR_LIST(menu) == GEAR_BADGES)
        {
            DRAW_GEAR_STATS(oam, TILE_BP, gParty->bros[menu->gearBro].maxBp, TILE_POW,
                            gParty->bros[menu->gearBro].pow);
            oam = draw_badge_stats(oam, menu->gearBro, worn[GEAR_LIST(menu)],
                                   lists[GEAR_LIST(menu)][menu->gearCursor], 0);
        }
        else if (worn[GEAR_LIST(menu)] != GEAR_NONE)
        {
            oam = draw_gear_effects(oam, gAccessoryTable[worn[GEAR_LIST(menu)]].stat,
                                    gAccessoryTable[lists[GEAR_LIST(menu)][menu->gearCursor]].stat);
        }
    }
    else
    {
        if (menu->gearList == GEAR_PANTS)
        {
            DRAW_GEAR_STATS(oam, TILE_HP, gParty->bros[menu->gearBro].maxHpBase, TILE_DEF,
                            gParty->bros[menu->gearBro].defBase);
        }
        else if (menu->gearList == GEAR_BADGES)
        {
            DRAW_GEAR_STATS(oam, TILE_BP, gParty->bros[menu->gearBro].maxBpBase, TILE_POW,
                            gParty->bros[menu->gearBro].powBase);
        }
        if (IS_GEAR_STAT(stat1))
            oam = draw_raised_stat(oam, menu->gearBro, stat1);
        if (IS_GEAR_STAT(stat2))
            oam = draw_raised_stat(oam, menu->gearBro, stat2);
    }
    return oam;
}

/* Draws the status page of a bro: what he can do (hammer, hand power), his level, HP, BP and stats, the
 * experience he has and still needs, and what he wears. */
u16 *pause_status_draw(struct PauseMenu *menu, u16 *oam)
{
    oam = draw_sprite(oam, 0x10, 0x80, 0, OAM_SHAPE_SQUARE, 2, 0x1E0, 2, 5, 0, 0);
    oam = draw_sprite(oam, 0x18, 0x8D, 0, OAM_SHAPE_SQUARE, 1, 0x68, 2, 5, 0, 0);
    if (GAME_FLAG(FLAG_HAMMERS))
    {
        u8 palette = GAME_FLAG(FLAG_SUPER_HAMMERS) + (u8)(GAME_FLAG(FLAG_ULTRA_HAMMERS) + 5);

        oam = draw_sprite(oam, 0x30, 0x80, 0, OAM_SHAPE_SQUARE, 2, 0x1F0, 2, palette, 0, 0);
        oam = draw_sprite(oam, 0x38, 0x8D, 0, OAM_SHAPE_SQUARE, 1, 0x68, 2, 5, 0, 0);
    }
    if (GAME_FLAG(FLAG_HAND(menu->statusBro)))
    {
        oam = draw_sprite(oam, 0x50, 0x80, 0, OAM_SHAPE_SQUARE, 2, (u16)(menu->statusBro * 16 + 0x200), 2, 5,
                          0, 0);
        oam = draw_sprite(oam, 0x58, 0x8D, 0, OAM_SHAPE_SQUARE, 1, 0x68, 2, 5, 0, 0);
    }
    oam =
        draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].level, oam, 0x90, 0x18, 2, -1, -1);
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].hp, oam, 0x68, 0x28, 3, -1, -1);
    oam =
        draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].maxHp, oam, 0x88, 0x2C, 3, -1, -1);
    oam = draw_sprite(oam, 0x80, 0x32, 0, OAM_SHAPE_SQUARE, 0, TILE_SLASH, 1, 0, 0, 0);
    oam = DRAW_STAT_NAME(oam, 0x48, 0x28, TILE_HP);
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].bp, oam, 0x68, 0x40, 3, -1, -1);
    oam =
        draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].maxBp, oam, 0x88, 0x44, 3, -1, -1);
    oam = draw_sprite(oam, 0x80, 0x4A, 0, OAM_SHAPE_SQUARE, 0, TILE_SLASH, 1, 0, 0, 0);
    oam = DRAW_STAT_NAME(oam, 0x48, 0x40, TILE_BP);
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].pow, oam, 0xC8, 0x18, 3, -1, -1);
    oam = DRAW_STAT_NAME(oam, 0xA8, 0x18, TILE_POW);
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].def, oam, 0xC8, 0x28, 3, -1, -1);
    oam = DRAW_STAT_NAME(oam, 0xA8, 0x28, TILE_DEF);
    oam =
        draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].speed, oam, 0xC8, 0x38, 3, -1, -1);
    oam = DRAW_STAT_NAME(oam, 0xA8, 0x38, TILE_SPEED);
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].stache, oam, 0xC8, 0x48, 3, -1,
                              -1);
    oam = DRAW_STAT_NAME(oam, 0xA8, 0x48, TILE_STACHE);
    oam = draw_number_sprites(NUMBER_RIGHT, gParty->bros[menu->statusBro].exp, oam, 0xB0, 0x68, 6, -1, -1);
    if (gParty->bros[menu->statusBro].level == LEVEL_MAX)
        oam = draw_sprite(oam, 0xD8, 0x8A, 0, OAM_SHAPE_SQUARE, 0, TILE_SAME, 2, 0, 0, 0);
    else
        oam =
            draw_number_sprites(NUMBER_RIGHT,
                                gLevelExpTable[menu->statusBro][gParty->bros[menu->statusBro].level - 1].exp -
                                    gParty->bros[menu->statusBro].exp,
                                oam, 0xB0, 0x80, 6, -1, -1);
    if (gParty->bros[menu->statusBro].gear[WORN_PANTS] != GEAR_NONE)
    {
        s32 y = 0x6C - GAME_FLAG(FLAG_BADGES) * 5 - GAME_FLAG(FLAG_ACCESSORIES) * 6;

        oam = DRAW_ICON(
            oam, 0xD, y,
            (u16)(TILE_PANTS + gPantsTable[gParty->bros[menu->statusBro].gear[WORN_PANTS]].wearers));
    }
    if (gParty->bros[menu->statusBro].gear[WORN_BADGE] != GEAR_NONE)
    {
        u8 accessories = GAME_FLAG(FLAG_ACCESSORIES);
        s32 y = 0x72 - accessories * 6;

        oam = DRAW_ICON(oam, 0xD, y, TILE_BADGE);
    }
    if (gParty->bros[menu->statusBro].gear[WORN_ACCESSORY] != GEAR_NONE)
        oam = DRAW_ICON(oam, 0xD, 0x77, TILE_ACCESSORY);
    return oam;
}

/* Draws the names of the two areas on the map. Their letters were unpacked to the end of the sprite tiles. */
u16 *pause_map_draw_labels(struct PauseMenu *menu, u16 *oam)
{
    s32 block;
    s32 row;
    s32 col;
    u16 base;

    if (menu->mapForm != 0 && menu->mapForm != 0xFF)
    {
        for (block = 0; block < 2; block++)
        {
            if (menu->labelWidth[block] == 0 && menu->labelGfx[block] == NULL)
                continue;
            base = block != 0 ? 0x400 - (menu->labelWidth[0] >> 3) * 2 - (menu->labelWidth[1] >> 3) * 2
                              : 0x400 - (menu->labelWidth[0] >> 3) * 2;
            for (row = 0; row < 2; row++)
            {
                for (col = 0; col < menu->labelWidth[block] >> 3; col++)
                    oam = draw_sprite(oam, col * 8 + menu->labelX[block], menu->labelY[block] + row * 8, 0,
                                      OAM_SHAPE_SQUARE, 0,
                                      (u16)(base + row * (menu->labelWidth[block] >> 3) + col), 0, 0, 0, 0);
            }
        }
    }
    return oam;
}
