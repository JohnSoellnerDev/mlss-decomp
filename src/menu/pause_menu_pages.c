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
#define WORN_BY(who, id, worn)                                                                        \
    if ((id) == gParty->bros[PARTY_MARIO].gear[worn] && (id) == gParty->bros[PARTY_LUIGI].gear[worn]) \
        (who) = 3;                                                                                    \
    else if ((id) == gParty->bros[PARTY_MARIO].gear[worn])                                            \
        (who) = 1;                                                                                    \
    else if ((id) == gParty->bros[PARTY_LUIGI].gear[worn])                                            \
    (who) = 2

/* The gear raises this stat (otherwise it has another effect, or none) */
#define IS_GEAR_STAT(stat) ((stat) >= GEAR_STAT_MAX_HP && (stat) != GEAR_STAT_NONE)

/* Draws the overview: the play time, the stars and coins, and HP, BP and level of the bros. */
u16 *pause_overview_draw(struct PauseMenu *menu, u16 *oam)
{
    u16 tiles[2] = { gPartySpriteRecs[0].otherFace ? 624 : 272, gPartySpriteRecs[1].otherFace ? 624 : 272 };
    u8 pals[2] = { gPartySpriteRecs[0].otherFace ? 7 : 6, gPartySpriteRecs[1].otherFace ? 7 : 6 };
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
    oam = draw_number_sprites(NUMBER_RIGHT, gParty->coins, oam, 108, 8, 4, -1, 7);

    frames = gSys.playTime;
    if (frames > MAX_PLAY_TIME)
    {
        oam = draw_number_sprites(NUMBER_FONT_2, 99, oam, 158, 8, 2, -1, 6);
        oam = draw_number_sprites(NUMBER_FONT_2, 59, oam, 172, 8, 2, -1, 6);
    }
    else
    {
        time = DIV(frames, 60);
        for (i = 0; i <= 1; i++)
        {
            digitX = 172;
            time = time / 60;

            value = MOD(time, i != 0 ? 99 : 60); /* BUG: 99 hours are shown as 0 (100 was meant) */
            if (DIV(value, 10) == 0)
            {
                oam = draw_number_sprites(NUMBER_FONT_2, 0, oam, 172 - i * 14, 8, 1, -1, -1);
                digitX = 178;
            }

            oam = draw_number_sprites(NUMBER_FONT_2, value, oam, digitX - i * 14, 8, 2, -1, 6);
        }
    }

    oam = draw_sprite(oam, 169, 8, 0, OAM_SHAPE_TALL, 0, TILE_COLON, 2, 1, 0, 0);
    oam = draw_sprite(oam, 96, 0, 0, OAM_SHAPE_WIDE, 3, 256, 2, 1, 0, 0);
    oam = draw_sprite(oam, 160, 0, 0, OAM_SHAPE_SQUARE, 2, 288, 2, 1, 0, 0);
    oam = draw_sprite(oam, 32, 0, 0, OAM_SHAPE_WIDE, 3, 352, 2, 4, 0, 0);
    oam = draw_sprite(oam, 192, 0, 0, OAM_SHAPE_SQUARE, 2, 388, 2, 4, 0, 0);
    oam = draw_sprite(oam, 176, 16, 0, OAM_SHAPE_SQUARE, 1, 384, 2, 4, 0, 0);

    oam = draw_sprite(oam, 114, 103, 0, OAM_SHAPE_SQUARE, 2, 404, 2, 4, 0, 0);
    oam = draw_sprite(oam, 114, 135, 0, OAM_SHAPE_WIDE, 1, 420, 2, 4, 0, 0);
    row = 0;
    for (item = 0; item < menu->rowCount; item++, row++)
    {
        if (item == 0 && !GAME_FLAG(FLAG_MAP))
            row++;
        if (menu->row != menu->rowCount - (nextItem = item + 1))
        {
            oam = draw_sprite(oam, 8, menu->rowCount * 16 + 32 - item * 24, 0, OAM_SHAPE_SQUARE, 2,
                              (u16)(176 - row * 16), 2, 3, 0, 0);
        }

        oam = draw_sprite(oam, 16, menu->rowCount * 16 + 48 - item * 24, 0, OAM_SHAPE_SQUARE, 1, 104, 2, 5, 0,
                          0);
    }

    {
        s32 bro;

        for (bro = 0; bro <= 1; bro++)
        {
            oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].hp, oam, 160 - bro * 96, 80, 3, -1,
                                      -1);
            oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].maxHp, oam, 192 - bro * 96, 84, 3,
                                      -1, -1);
            oam = draw_sprite(oam, 185 - bro * 96, 88, 0, OAM_SHAPE_SQUARE, 0, TILE_SLASH, 1, 0, 0, 0);

            oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].bp, oam, 160 - bro * 96, 104, 3, -1,
                                      -1);
            oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].maxBp, oam, 192 - bro * 96, 108, 3,
                                      -1, -1);
            oam = draw_sprite(oam, 185 - bro * 96, 112, 0, OAM_SHAPE_SQUARE, 0, TILE_SLASH, 1, 0, 0, 0);

            oam = draw_sprite(oam, 188 - bro * 96, 44, 0, OAM_SHAPE_SQUARE, 2, (u16)(tiles[bro] + 32), 3,
                              pals[bro], 0, 0);
            oam = draw_sprite(oam, 188 - bro * 96, 76, 0, OAM_SHAPE_WIDE, 1, (u16)(tiles[bro] + 48), 3,
                              pals[bro], 0, 0);

            oam = DRAW_STAT_NAME(oam, 128 - bro * 96, 80, TILE_HP);
            oam = DRAW_STAT_NAME(oam, 128 - bro * 96, 104, TILE_BP);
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
    u16 tileBases[2] = { gPartySpriteRecs[0].otherFace != 0 ? 624 : 272,
                         gPartySpriteRecs[1].otherFace != 0 ? 624 : 272 };
    s32 slot;
    s32 idx;
    s32 i;
    s32 bro;

    u8 palettes[2] = { gPartySpriteRecs[0].otherFace != 0 ? 7 : 6,
                       gPartySpriteRecs[1].otherFace != 0 ? 7 : 6 };

    if (menu->itemCount[menu->itemList] > 6)
    {
        s32 n;

        for (n = 0; n < 2; n++)
            oam = draw_sprite(oam, 124, n * 73, 0, OAM_SHAPE_SQUARE, 0, TILE_LIST_ARROW, 0, 2, 0, n);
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
                tile += 437;
            else
                tile = (u16)(428 + gItemTable[tile].icon);

            oam = DRAW_ICON(oam, 70, LIST_ROW_Y(slot, 9), (u16)(tile + 32));
            idx++;
            if (idx >= menu->itemCount[menu->itemList])
                idx = 0;
        }
    }

    oam = draw_sprite(oam, 32, 4, 0, OAM_SHAPE_SQUARE, 2, (u16)(menu->itemList * 16 + 544), 1, 2, 0, 0);
    for (i = 0; i < 2; i++)
    {
        u8 mark = menu->itemList + i + 1;

        if (mark > 2)
            mark -= 3;
        oam = draw_sprite(oam, 32 - i * 24, 48, 0, OAM_SHAPE_SQUARE, 1, (u16)(mark * 4 + 592), 1, 2, 0, 0);
        oam = draw_sprite(oam, 32 - i * 24, 64, 0, OAM_SHAPE_SQUARE, 1, (u16)(338 - i * 4), 1, 0, 0, 0);
        oam = draw_sprite(oam, 24 - i * 24, 40, 0, OAM_SHAPE_SQUARE, 2, 112, 1, 0, 0, 0);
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

            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_1, cur[stat], oam, 168 - bro * 112, 108, 3,
                                      -1, -1);

            if (cur[stat] <= max[stat])
            {
                if (cur[stat] + row->amount >= max[stat])
                {
                    oam = draw_number_sprites(0, max[stat], oam, 200 - bro * 112, 108, 3, -1, -1);
                }
                else
                {
                    oam =
                        draw_number_sprites(0, cur[stat] + row->amount, oam, 200 - bro * 112, 108, 3, -1, -1);
                }

                oam = draw_sprite(oam, 194 - bro * 112, 116, 0, OAM_SHAPE_SQUARE, 0, TILE_ARROW, 1, 0, 0, 0);
            }
        }
        else if (menu->itemList == BAG_ITEMS && PICKED_ITEM(menu).kind == ITEM_KIND_RAISE_CHOSEN)
        {
            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_1, cur[menu->reelStat], oam, 168 - bro * 112,
                                      108, 3, -1, -1);

            if (cur[menu->reelStat] != max[menu->reelStat])
            {
                oam = draw_number_sprites(0, cur[menu->reelStat] + row->amount, oam, 200 - bro * 112, 108, 3,
                                          -1, -1);
                oam = draw_sprite(oam, 194 - bro * 112, 116, 0, OAM_SHAPE_SQUARE, 0, TILE_ARROW, 1, 0, 0, 0);
            }
        }
        else
        {
            oam =
                draw_number_sprites(NUMBER_RIGHT, gParty->bros[bro].hp, oam, 168 - bro * 112, 100, 3, -1, -1);
            oam = draw_number_sprites(NUMBER_FONT_1, gParty->bros[bro].maxHp, oam, 200 - bro * 112, 100, 3,
                                      -1, -1);
            oam = draw_sprite(oam, 194 - bro * 112, 108, 0, OAM_SHAPE_SQUARE, 0, TILE_SLASH, 1, 0, 0, 0);

            oam =
                draw_number_sprites(NUMBER_RIGHT, gParty->bros[bro].bp, oam, 168 - bro * 112, 116, 3, -1, -1);
            oam = draw_number_sprites(NUMBER_FONT_1, gParty->bros[bro].maxBp, oam, 200 - bro * 112, 116, 3,
                                      -1, -1);
            oam = draw_sprite(oam, 194 - bro * 112, 124, 0, OAM_SHAPE_SQUARE, 0, TILE_SLASH, 1, 0, 0, 0);
        }

        oam = draw_sprite(oam, 120 - bro * 112, 88, 0, OAM_SHAPE_SQUARE, 2, (u16)(tileBases[bro] + 32), 3,
                          palettes[bro], 0, 0);
        oam = draw_sprite(oam, 120 - bro * 112, 120, 0, OAM_SHAPE_WIDE, 1, (u16)(tileBases[bro] + 48), 3,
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
            oam = DRAW_STAT_NAME(oam, 136 - i * 112, 108,
                                 (u16)(tiles[PICKED_ITEM(menu).kind - ITEM_KIND_RAISE_MAX_HP] + 32));
        }
        else if (menu->itemList == BAG_ITEMS && PICKED_ITEM(menu).kind == ITEM_KIND_RAISE_CHOSEN)
        {
            oam = DRAW_STAT_NAME(oam, 136 - i * 112, 108, (u16)(tiles[menu->reelStat] + 32));
        }
        else
        {
            oam = DRAW_STAT_NAME(oam, 136 - i * 112, 100, TILE_HP);
            oam = DRAW_STAT_NAME(oam, 136 - i * 112, 116, TILE_BP);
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
            stat1 = GEAR_STAT_NONE;
            stat2 = GEAR_STAT_NONE;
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
            stat1 = GEAR_STAT_NONE;
            stat2 = GEAR_STAT_NONE;
        }
        else
        {
            stat1 = gBadgeTable[gParty->bros[menu->gearBro].gear[WORN_BADGE]].stat1;
            stat2 = gBadgeTable[gParty->bros[menu->gearBro].gear[WORN_BADGE]].stat2;
        }
        break;

    case GEAR_ACCESSORIES:
        stat1 = GEAR_STAT_NONE;
        if (gParty->bros[menu->gearBro].gear[WORN_ACCESSORY] == GEAR_NONE)
            stat2 = GEAR_STAT_NONE;
        else
            stat2 = gAccessoryTable[gParty->bros[menu->gearBro].gear[WORN_ACCESSORY]].stat;
        break;
    }

    if (menu->gearList & GEAR_LIST_OPEN)
    {
        oam = draw_sprite(oam, 96, 0, 0, OAM_SHAPE_TALL, 2, (u16)(GEAR_LIST(menu) * 8 + TILE_GEAR_LISTS), 2,
                          2, 0, 0);
    }
    else
    {
        /* the more kinds there are, the higher the first one */
        oam = draw_sprite(oam, 96, 32 - GAME_FLAG(FLAG_BADGES) * 16 - GAME_FLAG(FLAG_ACCESSORIES) * 8, 0,
                          OAM_SHAPE_TALL, 2, TILE_GEAR_LISTS, 2, 2, 0, 0);

        if (GAME_FLAG(FLAG_BADGES))
        {
            oam = draw_sprite(oam, 96, 48 - GAME_FLAG(FLAG_ACCESSORIES) * 16, 0, OAM_SHAPE_TALL, 2,
                              TILE_GEAR_LISTS + 8, 2, 2, 0, 0);
        }

        if (GAME_FLAG(FLAG_ACCESSORIES))
            oam = draw_sprite(oam, 96, 56, 0, OAM_SHAPE_TALL, 2, TILE_GEAR_LISTS + 16, 2, 2, 0, 0);
    }

    if (menu->gearList & GEAR_LIST_OPEN)
    {
        if (menu->gearCursor + menu->gearRow < menu->gearCount[GEAR_LIST(menu)])
            slot = menu->gearCursor + menu->gearRow;
        else
            slot = menu->gearRow - (menu->gearCount[GEAR_LIST(menu)] - menu->gearCursor);

        if (menu->gearCount[GEAR_LIST(menu)] > 6)
        {
            for (i = 0; i < 2; i++)
                oam = draw_sprite(oam, 152, 15 + i * 74, 0, OAM_SHAPE_SQUARE, 0, TILE_LIST_ARROW, 0, 2, 0, i);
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

            oam = DRAW_ICON(oam, 100, LIST_ROW_Y(row, 24), rowTile);

            if (wornBy == 3)
            {
                slot--;
                for (i = 0; i < 2; i++)
                    oam = DRAW_ICON(oam, 86 + i * 6, LIST_ROW_Y(row, 24), TILE_WORN_BY_MARIO + i);
            }
            else
            {
                slot--;
                if (wornBy != 0)
                    oam = DRAW_ICON(oam, 92, LIST_ROW_Y(row, 24), wornBy + TILE_WORN_BY_MARIO - 1);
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
    oam = draw_sprite(oam, 16, 128, 0, OAM_SHAPE_SQUARE, 2, 480, 2, 5, 0, 0);
    oam = draw_sprite(oam, 24, 141, 0, OAM_SHAPE_SQUARE, 1, 104, 2, 5, 0, 0);

    if (GAME_FLAG(FLAG_HAMMERS))
    {
        u8 palette = GAME_FLAG(FLAG_SUPER_HAMMERS) + (u8)(GAME_FLAG(FLAG_ULTRA_HAMMERS) + 5);

        oam = draw_sprite(oam, 48, 128, 0, OAM_SHAPE_SQUARE, 2, 496, 2, palette, 0, 0);
        oam = draw_sprite(oam, 56, 141, 0, OAM_SHAPE_SQUARE, 1, 104, 2, 5, 0, 0);
    }

    if (GAME_FLAG(FLAG_HAND(menu->statusBro)))
    {
        oam =
            draw_sprite(oam, 80, 128, 0, OAM_SHAPE_SQUARE, 2, (u16)(menu->statusBro * 16 + 512), 2, 5, 0, 0);
        oam = draw_sprite(oam, 88, 141, 0, OAM_SHAPE_SQUARE, 1, 104, 2, 5, 0, 0);
    }

    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].level, oam, 144, 24, 2, -1, -1);
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].hp, oam, 104, 40, 3, -1, -1);
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].maxHp, oam, 136, 44, 3, -1, -1);
    oam = draw_sprite(oam, 128, 50, 0, OAM_SHAPE_SQUARE, 0, TILE_SLASH, 1, 0, 0, 0);
    oam = DRAW_STAT_NAME(oam, 72, 40, TILE_HP);

    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].bp, oam, 104, 64, 3, -1, -1);
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].maxBp, oam, 136, 68, 3, -1, -1);
    oam = draw_sprite(oam, 128, 74, 0, OAM_SHAPE_SQUARE, 0, TILE_SLASH, 1, 0, 0, 0);
    oam = DRAW_STAT_NAME(oam, 72, 64, TILE_BP);

    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].pow, oam, 200, 24, 3, -1, -1);
    oam = DRAW_STAT_NAME(oam, 168, 24, TILE_POW);
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].def, oam, 200, 40, 3, -1, -1);
    oam = DRAW_STAT_NAME(oam, 168, 40, TILE_DEF);
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].speed, oam, 200, 56, 3, -1, -1);
    oam = DRAW_STAT_NAME(oam, 168, 56, TILE_SPEED);
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].stache, oam, 200, 72, 3, -1, -1);
    oam = DRAW_STAT_NAME(oam, 168, 72, TILE_STACHE);
    oam = draw_number_sprites(NUMBER_RIGHT, gParty->bros[menu->statusBro].exp, oam, 176, 104, 6, -1, -1);

    if (gParty->bros[menu->statusBro].level == LEVEL_MAX)
    {
        oam = draw_sprite(oam, 216, 138, 0, OAM_SHAPE_SQUARE, 0, TILE_SAME, 2, 0, 0, 0);
    }
    else
    {
        oam =
            draw_number_sprites(NUMBER_RIGHT,
                                gLevelExpTable[menu->statusBro][gParty->bros[menu->statusBro].level - 1].exp -
                                    gParty->bros[menu->statusBro].exp,
                                oam, 176, 128, 6, -1, -1);
    }

    if (gParty->bros[menu->statusBro].gear[WORN_PANTS] != GEAR_NONE)
    {
        s32 y = 108 - GAME_FLAG(FLAG_BADGES) * 5 - GAME_FLAG(FLAG_ACCESSORIES) * 6;

        oam = DRAW_ICON(
            oam, 13, y,
            (u16)(TILE_PANTS + gPantsTable[gParty->bros[menu->statusBro].gear[WORN_PANTS]].wearers));
    }

    if (gParty->bros[menu->statusBro].gear[WORN_BADGE] != GEAR_NONE)
    {
        u8 accessories = GAME_FLAG(FLAG_ACCESSORIES);
        s32 y = 114 - accessories * 6;

        oam = DRAW_ICON(oam, 13, y, TILE_BADGE);
    }

    if (gParty->bros[menu->statusBro].gear[WORN_ACCESSORY] != GEAR_NONE)
        oam = DRAW_ICON(oam, 13, 119, TILE_ACCESSORY);
    return oam;
}

/* Draws the names of the two areas on the map. Their letters were unpacked to the end of the sprite tiles. */
u16 *pause_map_draw_labels(struct PauseMenu *menu, u16 *oam)
{
    s32 block;
    s32 row;
    s32 col;
    u16 base;

    if (menu->mapNames != 0 && menu->mapNames != NO_MAP)
    {
        for (block = 0; block < 2; block++)
        {
            if (menu->labelWidth[block] == 0 && menu->labelGfx[block] == NULL)
                continue;

            base = block != 0 ? 1024 - (menu->labelWidth[0] >> 3) * 2 - (menu->labelWidth[1] >> 3) * 2
                              : 1024 - (menu->labelWidth[0] >> 3) * 2;
            for (row = 0; row < 2; row++)
            {
                for (col = 0; col < menu->labelWidth[block] >> 3; col++)
                {
                    oam = draw_sprite(oam, col * 8 + menu->labelX[block], menu->labelY[block] + row * 8, 0,
                                      OAM_SHAPE_SQUARE, 0,
                                      (u16)(base + row * (menu->labelWidth[block] >> 3) + col), 0, 0, 0, 0);
                }
            }
        }
    }

    return oam;
}
