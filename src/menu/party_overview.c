/* agbcc: -fno-builtin */
/* The sprites of two pages of the pause menu: the overview and the items */

#include <string.h>
#include "global.h"
#include "struct/pause_menu.h"
#include "struct/party.h"
#include "struct/sys.h"
#include "system/ram_routines.h"
#include "menu/menu_draw.h"
#include "menu/party_stats.h"
#include "text/text_window.h"
#include "struct/items.h"
#include "globals.h"
#include "menu/party_overview.h"

/* 99 hours and 59 minutes, in frames */
#define MAX_PLAY_TIME ((99 * 60 + 59) * 60 * 60)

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
    oam = draw_sprite(oam, 0xA9, 8, 0, 2, 0, TILE_COLON, 2, 1, 0, 0);
    oam = draw_sprite(oam, 0x60, 0, 0, 1, 3, 0x100, 2, 1, 0, 0);
    oam = draw_sprite(oam, 0xA0, 0, 0, 0, 2, 0x120, 2, 1, 0, 0);
    oam = draw_sprite(oam, 0x20, 0, 0, 1, 3, 0x160, 2, 4, 0, 0);
    oam = draw_sprite(oam, 0xC0, 0, 0, 0, 2, 0x184, 2, 4, 0, 0);
    oam = draw_sprite(oam, 0xB0, 0x10, 0, 0, 1, 0x180, 2, 4, 0, 0);
    oam = draw_sprite(oam, 0x72, 0x67, 0, 0, 2, 0x194, 2, 4, 0, 0);
    oam = draw_sprite(oam, 0x72, 0x87, 0, 1, 1, 0x1A4, 2, 4, 0, 0);
    row = 0;
    for (item = 0; item < menu->rowCount; item++, row++)
    {
        if (item == 0 && GAME_FLAG(FLAG_MAP) == 0)
            row++;
        if (menu->row != menu->rowCount - (nextItem = item + 1))
            oam = draw_sprite(oam, 8, menu->rowCount * 16 + 0x20 - item * 24, 0, 0, 2, (u16)(0xB0 - row * 16),
                              2, 3, 0, 0);
        oam = draw_sprite(oam, 0x10, menu->rowCount * 16 + 0x30 - item * 24, 0, 0, 1, 0x68, 2, 5, 0, 0);
    }
    {
        s32 bro;

        for (bro = 0; bro <= 1; bro++)
        {
            oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].hp, oam, 0xA0 - bro * 0x60, 0x50, 3,
                                      -1, -1);
            oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].maxHp, oam, 0xC0 - bro * 0x60, 0x54,
                                      3, -1, -1);
            oam = draw_sprite(oam, 0xB9 - bro * 0x60, 0x58, 0, 0, 0, TILE_SLASH, 1, 0, 0, 0);
            oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].bp, oam, 0xA0 - bro * 0x60, 0x68, 3,
                                      -1, -1);
            oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[bro].maxBp, oam, 0xC0 - bro * 0x60, 0x6C,
                                      3, -1, -1);
            oam = draw_sprite(oam, 0xB9 - bro * 0x60, 0x70, 0, 0, 0, TILE_SLASH, 1, 0, 0, 0);
            oam = draw_sprite(oam, 0xBC - bro * 0x60, 0x2C, 0, 0, 2, (u16)(tiles[bro] + 0x20), 3, pals[bro],
                              0, 0);
            oam = draw_sprite(oam, 0xBC - bro * 0x60, 0x4C, 0, 1, 1, (u16)(tiles[bro] + 0x30), 3, pals[bro],
                              0, 0);
            oam = DRAW_STAT_NAME(oam, 0x80 - bro * 0x60, 0x50, TILE_HP);
            oam = DRAW_STAT_NAME(oam, 0x80 - bro * 0x60, 0x68, TILE_BP);
        }
    }
    return oam;
}

/* The tiles of the names of the stats and their highest values, both in the order of ITEM_KIND_RAISE_... */
extern const u16 gStatLabelTiles[];
extern const u16 gStatMaxima[];

/* Draws the items page: the icons of the list, and below what the item does for each bro: his HP and BP, or the stat it
   raises. */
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
            oam = draw_sprite(oam, 0x7C, n * 0x49, 0, 0, 0, TILE_LIST_ARROW, 0, 2, 0, n);
    }
    if (menu->itemList != PAUSE_KEY_ITEMS)
    {
        idx = ITEM_PICK(menu) - menu->itemRow[menu->itemList];
        if (idx < 0)
            idx = menu->itemCount[menu->itemList] + ITEM_PICK(menu) - menu->itemRow[menu->itemList];
        for (slot = 0; slot < (menu->itemCount[menu->itemList] > 5 ? 6 : menu->itemCount[menu->itemList]);
             slot++)
        {
            u32 tile;

            if (menu->itemList != PAUSE_ITEMS)
                tile = menu->beans[idx];
            else
                tile = menu->items[idx];
            if (menu->itemList != PAUSE_ITEMS)
                tile += 0x1B5;
            else
                tile = (u16)(0x1AC + gItemTable[tile].icon);
            oam = DRAW_ICON(oam, 0x46, slot * 11 + 9, (u16)(tile + 0x20));
            idx++;
            if (idx >= menu->itemCount[menu->itemList])
                idx = 0;
        }
    }
    oam = draw_sprite(oam, 0x20, 4, 0, 0, 2, (u16)(menu->itemList * 16 + 0x220), 1, 2, 0, 0);
    for (i = 0; i < 2; i++)
    {
        u8 mark = menu->itemList + i + 1;

        if (mark > 2)
            mark -= 3;
        oam = draw_sprite(oam, 0x20 - i * 0x18, 0x30, 0, 0, 1, (u16)(mark * 4 + 0x250), 1, 2, 0, 0);
        oam = draw_sprite(oam, 0x20 - i * 0x18, 0x40, 0, 0, 1, (u16)(0x152 - i * 4), 1, 0, 0, 0);
        oam = draw_sprite(oam, 0x18 - i * 0x18, 0x28, 0, 0, 2, 0x70, 1, 0, 0, 0);
    }
    for (bro = 0; bro < 2; bro++)
    {
        const struct ItemEntry *row = &PICKED_ITEM(menu);
        u16 cur[6] = { gParty->bros[bro].maxHpBase, gParty->bros[bro].speed, gParty->bros[bro].stache,
                       gParty->bros[bro].maxBpBase, gParty->bros[bro].pow,   gParty->bros[bro].def };
        u16 max[6];

        memcpy(max, gStatMaxima, sizeof max);
        if (menu->itemList == PAUSE_ITEMS && PICKED_ITEM(menu).kind >= ITEM_KIND_RAISE_MAX_HP &&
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
                oam = draw_sprite(oam, 0xC2 - bro * 0x70, 0x74, 0, 0, 0, TILE_ARROW, 1, 0, 0, 0);
            }
        }
        else if (menu->itemList == PAUSE_ITEMS && PICKED_ITEM(menu).kind == ITEM_KIND_RAISE_CHOSEN)
        {
            oam = draw_number_sprites(NUMBER_RIGHT | NUMBER_FONT_1, cur[menu->reelStat], oam,
                                      0xA8 - bro * 0x70, 0x6C, 3, -1, -1);
            if (cur[menu->reelStat] != max[menu->reelStat])
            {
                oam = draw_number_sprites(0, cur[menu->reelStat] + row->amount, oam, 0xC8 - bro * 0x70, 0x6C,
                                          3, -1, -1);
                oam = draw_sprite(oam, 0xC2 - bro * 0x70, 0x74, 0, 0, 0, TILE_ARROW, 1, 0, 0, 0);
            }
        }
        else
        {
            oam = draw_number_sprites(NUMBER_RIGHT, gParty->bros[bro].hp, oam, 0xA8 - bro * 0x70, 0x64, 3, -1,
                                      -1);
            oam = draw_number_sprites(1, gParty->bros[bro].maxHp, oam, 0xC8 - bro * 0x70, 0x64, 3, -1, -1);
            oam = draw_sprite(oam, 0xC2 - bro * 0x70, 0x6C, 0, 0, 0, TILE_SLASH, 1, 0, 0, 0);
            oam = draw_number_sprites(NUMBER_RIGHT, gParty->bros[bro].bp, oam, 0xA8 - bro * 0x70, 0x74, 3, -1,
                                      -1);
            oam = draw_number_sprites(1, gParty->bros[bro].maxBp, oam, 0xC8 - bro * 0x70, 0x74, 3, -1, -1);
            oam = draw_sprite(oam, 0xC2 - bro * 0x70, 0x7C, 0, 0, 0, TILE_SLASH, 1, 0, 0, 0);
        }
        oam = draw_sprite(oam, 0x78 - bro * 0x70, 0x58, 0, 0, 2, (u16)(tileBases[bro] + 0x20), 3,
                          palettes[bro], 0, 0);
        oam = draw_sprite(oam, 0x78 - bro * 0x70, 0x78, 0, 1, 1, (u16)(tileBases[bro] + 0x30), 3,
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
        if (menu->itemList == PAUSE_ITEMS && PICKED_ITEM(menu).kind >= ITEM_KIND_RAISE_MAX_HP &&
            PICKED_ITEM(menu).kind <= ITEM_KIND_RAISE_DEF)
        {
            oam = DRAW_STAT_NAME(oam, 0x88 - i * 0x70, 0x6C,
                                 (u16)(tiles[PICKED_ITEM(menu).kind - ITEM_KIND_RAISE_MAX_HP] + 0x20));
        }
        else if (menu->itemList == PAUSE_ITEMS && PICKED_ITEM(menu).kind == ITEM_KIND_RAISE_CHOSEN)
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
