/* agbcc: -fno-builtin */
/* Party overview screen and the list window drawing it uses. */

#include <string.h>
#include "global.h"
#include "struct/party_sprite_rec.h"
#include "struct/party.h"
#include "struct/sys.h"
#include "struct/bro_stats.h"
#include "system/ram_routines.h"
#include "menu/party_stats.h"
#include "text/text_window.h"
#include "structs.h"
#include "struct/item_entry.h"
#include "globals.h"
#include "menu/party_overview.h"

/* Party overview screen: the play time (hours:minutes:seconds from the frame counter, or 99:59 once it is
 * too big), the three party members' HP, BP and portraits, and the list of stored items, all as OAM
 * sprites. Returns the next free OAM index. */
u16 *draw_party_overview(u8 *screen, u16 *oam)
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

    if (screen[0x188] != 0)
        oam = draw_bro_levels(screen, oam);
    oam = draw_decimal_sprites(0x10, gParty->coins, oam, 0x6C, 8, 4, -1, 7);
    frames = gSys.playTime;
    if (frames > 0x014988F0)
    {
        oam = draw_decimal_sprites(2, 99, oam, 0x9E, 8, 2, -1, 6);
        oam = draw_decimal_sprites(2, 59, oam, 0xAC, 8, 2, -1, 6);
    }
    else
    {
        time = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(frames, 60);
        for (i = 0; i <= 1; i++)
        {
            digitX = 0xAC;
            time = time / 60;
            value = MATH_ROUTINE(s32 (*)(s32, s32), iwram_math_08199424)(time, i != 0 ? 99 : 60);
            if (MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(value, 10) == 0)
            {
                oam = draw_decimal_sprites(2, 0, oam, (u16)(0xAC - i * 14), 8, 1, -1, -1);
                digitX = 0xB2;
            }
            oam = draw_decimal_sprites(2, value, oam, (u16)(digitX - i * 14), 8, 2, -1, 6);
        }
    }
    oam = draw_sprite(oam, 0xA9, 8, 0, 2, 0, 0x4A, 2, 1, 0, 0);
    oam = draw_sprite(oam, 0x60, 0, 0, 1, 3, 0x100, 2, 1, 0, 0);
    oam = draw_sprite(oam, 0xA0, 0, 0, 0, 2, 0x120, 2, 1, 0, 0);
    oam = draw_sprite(oam, 0x20, 0, 0, 1, 3, 0x160, 2, 4, 0, 0);
    oam = draw_sprite(oam, 0xC0, 0, 0, 0, 2, 0x184, 2, 4, 0, 0);
    oam = draw_sprite(oam, 0xB0, 0x10, 0, 0, 1, 0x180, 2, 4, 0, 0);
    oam = draw_sprite(oam, 0x72, 0x67, 0, 0, 2, 0x194, 2, 4, 0, 0);
    oam = draw_sprite(oam, 0x72, 0x87, 0, 1, 1, 0x1A4, 2, 4, 0, 0);
    row = 0;
    for (item = 0; item < screen[0x18A]; item++, row++)
    {
        if (item == 0 && test_flag(gSaveData->roomFlags, NULL, 0x225) == 0)
            row++;
        if (screen[0x189] != screen[0x18A] - (nextItem = item + 1))
            oam = draw_sprite(oam, 8, (s16)(screen[0x18A] * 16 + 0x20 - item * 24), 0, 0, 2,
                              (u16)(0xB0 - row * 16), 2, 3, 0, 0);
        oam = draw_sprite(oam, 0x10, (s16)(screen[0x18A] * 16 + 0x30 - item * 24), 0, 0, 1, 0x68, 2, 5, 0, 0);
    }
    {
        s32 member;

        for (member = 0; member <= 1; member++)
        {
            oam = draw_decimal_sprites(8, gParty->bros[member].hp, oam, (u16)(0xA0 - member * 0x60), 0x50, 3,
                                       -1, -1);
            oam = draw_decimal_sprites(8, gParty->bros[member].maxHp, oam, (u16)(0xC0 - member * 0x60), 0x54,
                                       3, -1, -1);
            oam = draw_sprite(oam, (s16)(0xB9 - member * 0x60), 0x58, 0, 0, 0, 0x49, 1, 0, 0, 0);
            oam = draw_decimal_sprites(8, gParty->bros[member].bp, oam, (u16)(0xA0 - member * 0x60), 0x68, 3,
                                       -1, -1);
            oam = draw_decimal_sprites(8, gParty->bros[member].maxBp, oam, (u16)(0xC0 - member * 0x60), 0x6C,
                                       3, -1, -1);
            oam = draw_sprite(oam, (s16)(0xB9 - member * 0x60), 0x70, 0, 0, 0, 0x49, 1, 0, 0, 0);
            oam = draw_sprite(oam, (s16)(0xBC - member * 0x60), 0x2C, 0, 0, 2, (u16)(tiles[member] + 0x20), 3,
                              pals[member], 0, 0);
            oam = draw_sprite(oam, (s16)(0xBC - member * 0x60), 0x4C, 0, 1, 1, (u16)(tiles[member] + 0x30), 3,
                              pals[member], 0, 0);
            oam = draw_sprite(oam, (s16)(0x80 - member * 0x60), 0x50, 0, 1, 2, 0xC0, 2, 2, 0, 0);
            oam = draw_sprite(oam, (s16)(0x80 - member * 0x60), 0x68, 0, 1, 2, 0xC8, 2, 2, 0, 0);
        }
    }
    return oam;
}

extern const u16 gListRowTileTable[];
extern const u16 gMaxValueTable[];

/* The list part of a menu window object. */
struct ListWindow
{
    u8 filler0[0x8C];
    u8 items[0xDA - 0x8C];
    u8 items2[0x18B - 0xDA];
    u8 slots[3];
    u8 slotShift[3];
    u8 slotCount[3];
    u8 cursor;
    u8 filler195[0x199 - 0x195];
    u8 pickedStat; /* the stat (0-5) an item of kind 10 raises */
};

/* Draws the list window's cursor column and the two bros below it: the icons of the slot under the
 * cursor (scrolling through slotCount entries from slots - slotShift), the cursor and the slot
 * markers, then for each bro either HP and BP or, for an item of kind 4-9 or 10 in slot 0, the
 * stat it raises with its new value, and the bro's two portrait sprites. */
u16 *draw_cursor_row(struct ListWindow *obj, u16 *oam)
{
    u16 tileBases[2] = { gPartySpriteRecs[0].hud != 0 ? 0x270 : 0x110,
                         gPartySpriteRecs[1].hud != 0 ? 0x270 : 0x110 };
    s32 slot;
    s32 idx;
    s32 i;
    s32 member;

    {
        u8 palettes[2] = { gPartySpriteRecs[0].hud != 0 ? 7 : 6, gPartySpriteRecs[1].hud != 0 ? 7 : 6 };

        if (obj->slotCount[obj->cursor] > 6)
        {
            s32 n;

            for (n = 0; n < 2; n++)
                oam = draw_sprite(oam, 0x7C, (s16)(n * 0x49), 0, 0, 0, 0x67, 0, 2, 0, (u8)n);
        }
        if (obj->cursor != 1)
        {
            idx = (obj->slots[obj->cursor] & 0x7F) - obj->slotShift[obj->cursor];
            if (idx < 0)
                idx = obj->slotCount[obj->cursor] + (obj->slots[obj->cursor] & 0x7F) -
                      obj->slotShift[obj->cursor];
            for (slot = 0; slot < (obj->slotCount[obj->cursor] > 5 ? 6 : obj->slotCount[obj->cursor]); slot++)
            {
                u32 tile;

                if (obj->cursor != 0)
                    tile = obj->items2[idx];
                else
                    tile = obj->items[idx];
                if (obj->cursor != 0)
                    tile += 0x1B5;
                else
                    tile = (u16)(0x1AC + gItemTable[tile].icon);
                oam = draw_sprite(oam, 0x46, (s16)(slot * 11 + 9), 0, 0, 0, (u16)(tile + 0x20), 2, 2, 0, 0);
                idx++;
                if (idx >= obj->slotCount[obj->cursor])
                    idx = 0;
            }
        }
        oam = draw_sprite(oam, 0x20, 4, 0, 0, 2, (u16)(obj->cursor * 16 + 0x220), 1, 2, 0, 0);
        for (i = 0; i < 2; i++)
        {
            u8 mark = obj->cursor + i + 1;

            if (mark > 2)
                mark -= 3;
            oam =
                draw_sprite(oam, (s16)(0x20 - i * 0x18), 0x30, 0, 0, 1, (u16)(mark * 4 + 0x250), 1, 2, 0, 0);
            oam = draw_sprite(oam, (s16)(0x20 - i * 0x18), 0x40, 0, 0, 1, (u16)(0x152 - i * 4), 1, 0, 0, 0);
            oam = draw_sprite(oam, (s16)(0x18 - i * 0x18), 0x28, 0, 0, 2, 0x70, 1, 0, 0, 0);
        }
        for (member = 0; member < 2; member++)
        {
            const struct ItemEntry *row = &gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]];
            struct BroStats *bro = &gParty->bros[member];
            u16 cur[6] = { bro->maxHpBase, bro->speed, bro->stache, bro->maxBpBase, bro->pow, bro->def };
            u16 max[6];

            memcpy(max, gMaxValueTable, sizeof max);
            if (obj->cursor == 0 && gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]].kind > 3 &&
                gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]].kind <= 9)
            {
                u8 stat = row->kind - 4;

                oam =
                    draw_decimal_sprites(0x11, cur[stat], oam, (u16)(0xA8 - member * 0x70), 0x6C, 3, -1, -1);
                if (cur[stat] > max[stat])
                    goto portraits;
                if (cur[stat] + row->amount >= max[stat])
                    oam =
                        draw_decimal_sprites(0, max[stat], oam, (u16)(0xC8 - member * 0x70), 0x6C, 3, -1, -1);
                else
                    oam = draw_decimal_sprites(0, cur[stat] + row->amount, oam, (u16)(0xC8 - member * 0x70),
                                               0x6C, 3, -1, -1);
                oam = draw_sprite(oam, (s16)(0xC2 - member * 0x70), 0x74, 0, 0, 0, 0x4C, 1, 0, 0, 0);
            }
            else if (obj->cursor == 0 && gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]].kind == 10)
            {
                oam = draw_decimal_sprites(0x11, cur[obj->pickedStat], oam, (u16)(0xA8 - member * 0x70), 0x6C,
                                           3, -1, -1);
                if (cur[obj->pickedStat] == max[obj->pickedStat])
                    goto portraits;
                oam = draw_decimal_sprites(0, cur[obj->pickedStat] + row->amount, oam,
                                           (u16)(0xC8 - member * 0x70), 0x6C, 3, -1, -1);
                oam = draw_sprite(oam, (s16)(0xC2 - member * 0x70), 0x74, 0, 0, 0, 0x4C, 1, 0, 0, 0);
            }
            else
            {
                oam = draw_decimal_sprites(0x10, gParty->bros[member].hp, oam, (u16)(0xA8 - member * 0x70),
                                           0x64, 3, -1, -1);
                oam = draw_decimal_sprites(1, gParty->bros[member].maxHp, oam, (u16)(0xC8 - member * 0x70),
                                           0x64, 3, -1, -1);
                oam = draw_sprite(oam, (s16)(0xC2 - member * 0x70), 0x6C, 0, 0, 0, 0x49, 1, 0, 0, 0);
                oam = draw_decimal_sprites(0x10, gParty->bros[member].bp, oam, (u16)(0xA8 - member * 0x70),
                                           0x74, 3, -1, -1);
                oam = draw_decimal_sprites(1, gParty->bros[member].maxBp, oam, (u16)(0xC8 - member * 0x70),
                                           0x74, 3, -1, -1);
                oam = draw_sprite(oam, (s16)(0xC2 - member * 0x70), 0x7C, 0, 0, 0, 0x49, 1, 0, 0, 0);
            }
        portraits:
            oam = draw_sprite(oam, (s16)(0x78 - member * 0x70), 0x58, 0, 0, 2,
                              (u16)(tileBases[member] + 0x20), 3, palettes[member], 0, 0);
            oam = draw_sprite(oam, (s16)(0x78 - member * 0x70), 0x78, 0, 1, 1,
                              (u16)(tileBases[member] + 0x30), 3, palettes[member], 0, 0);
        }
    }
    return oam;
}

/* Draws the two rows of the list window: the row of the item under the cursor gets one wide
 * sprite (its tile picked by the item kind, kinds 4-9, or by pickedStat for kind 10), any other
 * row the two default sprites. The rows sit 0x70 pixels apart. */
u16 *obj_draw_list(struct ListWindow *obj, u16 *oam)
{
    u16 tiles[6];
    s32 i;

    for (i = 0; i < 2; i++)
    {
        memcpy(tiles, gListRowTileTable, sizeof tiles);
        if (obj->cursor == 0 && gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]].kind > 3 &&
            gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]].kind <= 9)
        {
            oam = draw_sprite(
                oam, (s16)(0x88 - i * 0x70), 0x6C, 0, 1, 2,
                (u16)(tiles[gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]].kind - 4] + 0x20), 2, 2, 0,
                0);
        }
        else if (obj->cursor == 0 && gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]].kind == 10)
        {
            oam = draw_sprite(oam, (s16)(0x88 - i * 0x70), 0x6C, 0, 1, 2,
                              (u16)(tiles[obj->pickedStat] + 0x20), 2, 2, 0, 0);
        }
        else
        {
            oam = draw_sprite(oam, (s16)(0x88 - i * 0x70), 0x64, 0, 1, 2, 0xC0, 2, 2, 0, 0);
            oam = draw_sprite(oam, (s16)(0x88 - i * 0x70), 0x74, 0, 1, 2, 0xC8, 2, 2, 0, 0);
        }
    }
    return oam;
}
