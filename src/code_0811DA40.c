/* agbcc: -fno-builtin */
#include "global.h"
#include "structs.h"
#include "struct/gear_row.h"
#include "struct/bro_stats.h"
#include "struct/gear8_row.h"
#include "struct/party.h"
#include "menu/party_overview.h"
#include "menu/screen_redraw.h"
#include "text/text_window.h"

u16 *draw_sprite(u16 *oam, s32 x, s32 y, s32 mode, s32 shape, s32 size, s32 tile, s32 prio, s32 palette, s32 flipH, s32 flipV);
void *memcpy(void *dst, const void *src, unsigned long n);

extern struct ItemRow gItemTable[];
extern const u16 gListRowTileTable[];
extern const u16 gMaxValueTable[];
extern u8 *gUnk_03000FF8;

u32 draw_decimal_sprites(u32 flags, u32 value, u32 oam, u32 x, u32 y, u32 width, u32 palette, u32 spacing);
extern u8 *gUnk_03000FC0;

extern struct Party *gParty;

/* One level of gLevelExpTable (99 per bro): the experience the next level needs (24 bits) at +6. */
struct LevelExp
{
    u8 filler0[6];
    u32 exp : 24;
    u8 filler9[3];
} __attribute__((packed, aligned(2)));
extern struct LevelExp gLevelExpTable[2][99];

extern const struct GearRow gRowTable[];
extern const struct GearRow gRowTableC[];

struct Gear8Row;
extern const struct Gear8Row gRowTable8[];

u32 draw_party_stats(u32 oam, u8 bro, u8 prevGear, u8 gear, u8 force);
u32 draw_party_stats_2(u32 oam, u8 bro, u8 prevGear, u8 gear, u8 force);
u32 draw_markers(u32 oam, u8 cur, u8 other);
u32 draw_stat(u32 oam, u8 member, u8 stat);

/* The member status page of a menu screen. */
struct StatusScreen
{
    u8 filler0[0x1BC];
    u8 member;
};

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

/* The sprite grid part of a menu window object. */
struct GridWindow
{
    u8 filler0[0x1BE];
    u8 gridOn;
    u8 filler1BF[0x1C1 - 0x1BF];
    u8 gridWidth[2];
    u8 gridX[2];
    u8 gridY[2];
    u8 filler1C7[0x258 - 0x1C7];
    void *gridData[2];
};

/* The scrolling gear list of a menu window object: one id list per kind (0: gRowTable gear,
 * 1: gRowTableC gear, 2: gRowTable8 gear). */
struct ScrollWindow
{
    u8 filler0[0xDE];
    u8 gear[0x10C - 0xDE];
    u8 gearC[0x138 - 0x10C];
    u8 gear8[0x19E - 0x138];
    u8 mode;     /* bits 0-6 the list kind, bit 7 set while the list is open */
    u8 member;
    u8 filler1A0;
    u8 count[3]; /* entries per kind */
    u8 cursor;
    u8 scroll;
    u8 showIcon;
    u8 filler1A7;
    s32 x;       /* 24.8 fixed point */
    s32 y;
};

/* Draws the list window's cursor column and the two bros below it: the icons of the slot under the
 * cursor (scrolling through slotCount entries from slots - slotShift), the cursor and the slot
 * markers, then for each bro either HP and BP or, for an item of kind 4-9 or 10 in slot 0, the
 * stat it raises with its new value, and the bro's two portrait sprites. */
u32 draw_cursor_row(struct ListWindow *obj, u32 oam)
{
    u16 tileBases[2] = { gUnk_03000FF8[4] != 0 ? 0x270 : 0x110, gUnk_03000FF8[0xC] != 0 ? 0x270 : 0x110 };
    s32 slot;
    s32 idx;
    s32 i;
    s32 member;

    {
        u8 palettes[2] = { gUnk_03000FF8[4] != 0 ? 7 : 6, gUnk_03000FF8[0xC] != 0 ? 7 : 6 };

        if (obj->slotCount[obj->cursor] > 6)
        {
            s32 n;

            for (n = 0; n < 2; n++)
                oam = (u32)draw_sprite((u16 *)oam, 0x7C, (s16)(n * 0x49), 0, 0, 0, 0x67, 0, 2, 0, (u8)n);
        }
        if (obj->cursor != 1)
        {
            idx = (obj->slots[obj->cursor] & 0x7F) - obj->slotShift[obj->cursor];
            if (idx < 0)
                idx = obj->slotCount[obj->cursor] + (obj->slots[obj->cursor] & 0x7F) - obj->slotShift[obj->cursor];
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
                oam = (u32)draw_sprite((u16 *)oam, 0x46, (s16)(slot * 11 + 9), 0, 0, 0, (u16)(tile + 0x20), 2, 2, 0, 0);
                idx++;
                if (idx >= obj->slotCount[obj->cursor])
                    idx = 0;
            }
        }
        oam = (u32)draw_sprite((u16 *)oam, 0x20, 4, 0, 0, 2, (u16)(obj->cursor * 16 + 0x220), 1, 2, 0, 0);
        for (i = 0; i < 2; i++)
        {
            u8 mark = obj->cursor + i + 1;

            if (mark > 2)
                mark -= 3;
            oam = (u32)draw_sprite((u16 *)oam, (s16)(0x20 - i * 0x18), 0x30, 0, 0, 1, (u16)(mark * 4 + 0x250), 1, 2, 0, 0);
            oam = (u32)draw_sprite((u16 *)oam, (s16)(0x20 - i * 0x18), 0x40, 0, 0, 1, (u16)(0x152 - i * 4), 1, 0, 0, 0);
            oam = (u32)draw_sprite((u16 *)oam, (s16)(0x18 - i * 0x18), 0x28, 0, 0, 2, 0x70, 1, 0, 0, 0);
        }
        for (member = 0; member < 2; member++)
        {
            struct ItemRow *row = &gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]];
            struct BroStats *bro = &gParty->bros[member];
            u16 cur[6] = { bro->maxHpBase, bro->def, bro->stache, bro->maxBpBase, bro->pow, bro->speed };
            u16 max[6];

            memcpy(max, gMaxValueTable, sizeof(max));
            if (obj->cursor == 0 && gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]].kind > 3
                && gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]].kind <= 9)
            {
                u8 stat = row->kind - 4;

                oam = draw_decimal_sprites(0x11, cur[stat], oam, (u16)(0xA8 - member * 0x70), 0x6C, 3, -1, -1);
                if (cur[stat] > max[stat])
                    goto portraits;
                if (cur[stat] + row->bonus >= max[stat])
                    oam = draw_decimal_sprites(0, max[stat], oam, (u16)(0xC8 - member * 0x70), 0x6C, 3, -1, -1);
                else
                    oam = draw_decimal_sprites(0, cur[stat] + row->bonus, oam, (u16)(0xC8 - member * 0x70), 0x6C, 3, -1, -1);
                oam = (u32)draw_sprite((u16 *)oam, (s16)(0xC2 - member * 0x70), 0x74, 0, 0, 0, 0x4C, 1, 0, 0, 0);
            }
            else if (obj->cursor == 0 && gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]].kind == 10)
            {
                oam = draw_decimal_sprites(0x11, cur[obj->pickedStat], oam, (u16)(0xA8 - member * 0x70), 0x6C, 3, -1, -1);
                if (cur[obj->pickedStat] == max[obj->pickedStat])
                    goto portraits;
                oam = draw_decimal_sprites(0, cur[obj->pickedStat] + row->bonus, oam, (u16)(0xC8 - member * 0x70), 0x6C, 3, -1, -1);
                oam = (u32)draw_sprite((u16 *)oam, (s16)(0xC2 - member * 0x70), 0x74, 0, 0, 0, 0x4C, 1, 0, 0, 0);
            }
            else
            {
                oam = draw_decimal_sprites(0x10, gParty->bros[member].hp, oam, (u16)(0xA8 - member * 0x70), 0x64, 3, -1, -1);
                oam = draw_decimal_sprites(1, gParty->bros[member].maxHp, oam, (u16)(0xC8 - member * 0x70), 0x64, 3, -1, -1);
                oam = (u32)draw_sprite((u16 *)oam, (s16)(0xC2 - member * 0x70), 0x6C, 0, 0, 0, 0x49, 1, 0, 0, 0);
                oam = draw_decimal_sprites(0x10, gParty->bros[member].bp, oam, (u16)(0xA8 - member * 0x70), 0x74, 3, -1, -1);
                oam = draw_decimal_sprites(1, gParty->bros[member].maxBp, oam, (u16)(0xC8 - member * 0x70), 0x74, 3, -1, -1);
                oam = (u32)draw_sprite((u16 *)oam, (s16)(0xC2 - member * 0x70), 0x7C, 0, 0, 0, 0x49, 1, 0, 0, 0);
            }
        portraits:
            oam = (u32)draw_sprite((u16 *)oam, (s16)(0x78 - member * 0x70), 0x58, 0, 0, 2, (u16)(tileBases[member] + 0x20), 3, palettes[member], 0, 0);
            oam = (u32)draw_sprite((u16 *)oam, (s16)(0x78 - member * 0x70), 0x78, 0, 1, 1, (u16)(tileBases[member] + 0x30), 3, palettes[member], 0, 0);
        }
    }
    return oam;
}

/* Draws the two rows of the list window: the row of the item under the cursor gets one wide
 * sprite (its tile picked by the item kind, kinds 4-9, or by pickedStat for kind 10), any other
 * row the two default sprites. The rows sit 0x70 pixels apart. */
u32 obj_draw_list(struct ListWindow *obj, u32 oam)
{
    u16 tiles[6];
    s32 i;

    for (i = 0; i < 2; i++)
    {
        memcpy(tiles, gListRowTileTable, sizeof(tiles));
        if (obj->cursor == 0 && gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]].kind > 3
            && gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]].kind <= 9)
        {
            oam = (u32)draw_sprite((u16 *)oam, (s16)(0x88 - i * 0x70), 0x6C, 0, 1, 2,
                              (u16)(tiles[gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]].kind - 4] + 0x20), 2, 2, 0, 0);
        }
        else if (obj->cursor == 0 && gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]].kind == 10)
        {
            oam = (u32)draw_sprite((u16 *)oam, (s16)(0x88 - i * 0x70), 0x6C, 0, 1, 2, (u16)(tiles[obj->pickedStat] + 0x20), 2, 2, 0, 0);
        }
        else
        {
            oam = (u32)draw_sprite((u16 *)oam, (s16)(0x88 - i * 0x70), 0x64, 0, 1, 2, 0xC0, 2, 2, 0, 0);
            oam = (u32)draw_sprite((u16 *)oam, (s16)(0x88 - i * 0x70), 0x74, 0, 1, 2, 0xC8, 2, 2, 0, 0);
        }
    }
    return oam;
}
