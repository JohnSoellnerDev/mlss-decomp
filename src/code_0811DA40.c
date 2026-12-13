#include "global.h"

u32 draw_sprite(u32 oam, u32 x, u32 y, u32 mode, u32 form, u32 size, u32 tile, u32 prio, u32 palette, u32 flipH, u32 flipV);
void mem_copy_fast(void *dst, const void *src, u32 n);

/* A row of gItemTable (16 bytes per item): its kind, its icon and the amount it adds to a stat. */
struct ItemRow
{
    u8 kind;
    u8 unk1;
    u8 icon;
    u8 filler3[8 - 3];
    u16 bonus;
    u8 fillerA[0x10 - 0xA];
};
extern struct ItemRow gItemTable[];
extern const u16 gListRowTileTable[];
extern const u16 gMaxValueTable[];
extern u8 *gUnk_03000FF8;

u32 draw_decimal_sprites(u32 flags, u32 value, u32 oam, u32 x, u32 y, u32 width, u32 palette, u32 spacing);
u8 test_flag(u8 *table, u8 *tableB, u16 id);
extern u8 *gUnk_03000FC0;

/* A bro's record in gParty (0x3C bytes each). */
struct BroStats
{
    u8 filler0[4];
    u32 exp : 24;
    u32 unk7 : 8;
    u8 filler8[0xE - 8];
    u16 hp;
    u16 maxHpBase;
    u16 maxHp;
    u16 bp;
    u16 maxBpBase;
    u16 maxBp;
    u16 powBase;
    u16 pow;
    u16 defBase;
    u16 def;
    u16 speedBase;
    u16 speed;
    u16 stacheBase;
    u16 stache;
    u8 filler2A[0x30 - 0x2A];
    u8 level;
    u8 gear[3];
    u8 filler34[0x3C - 0x34];
};

/* gParty: the two bros' records first. */
struct Party
{
    struct BroStats bros[2];
};
extern struct Party *gParty;

/* One level of gLevelExpTable (99 per bro): the experience the next level needs (24 bits) at +6. */
struct LevelExp
{
    u8 filler0[6];
    u32 exp : 24;
    u8 filler9[3];
} __attribute__((packed, aligned(2)));
extern struct LevelExp gLevelExpTable[2][99];

/* A row of gRowTable and gRowTableC (20 bytes): the stats of the gear's two bonuses and its icon
 * tile offset. */
struct GearRow
{
    u8 filler0[6];
    u8 stat1;
    u8 filler7[0xA - 7];
    u8 stat2;
    u8 fillerB[0x11 - 0xB];
    u8 icon;
    u8 filler12[2];
};
extern struct GearRow gRowTable[];
extern struct GearRow gRowTableC[];

/* A row of gRowTable8 (8 bytes): the stat of the gear's bonus at +4. */
struct Gear8Row
{
    u8 filler0[4];
    u8 stat;
    u8 filler5[8 - 5];
};
extern struct Gear8Row gRowTable8[];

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

/* The two bros' portrait tile bases (0x270 instead of 0x110 when the bro's flag is set). */
static inline void init_tile_bases(u16 *tileBases)
{
    u16 bases[2];

    bases[0] = gUnk_03000FF8[4] != 0 ? 0x270 : 0x110;
    bases[1] = gUnk_03000FF8[0xC] != 0 ? 0x270 : 0x110;
    mem_copy_fast(tileBases, bases, sizeof(bases));
}

/* The two bros' portrait palettes (7 instead of 6 when the bro's flag is set). */
static inline void init_palettes(u8 *palettes)
{
    u8 pals[2];

    pals[0] = gUnk_03000FF8[4] != 0 ? 7 : 6;
    pals[1] = gUnk_03000FF8[0xC] != 0 ? 7 : 6;
    mem_copy_fast(palettes, pals, sizeof(pals));
}

/* Draws the list window's cursor column and the two bros below it: the icons of the slot under the
 * cursor (scrolling through slotCount entries from slots - slotShift), the cursor and the slot
 * markers, then for each bro either HP and BP or, for an item of kind 4-9 or 10 in slot 0, the
 * stat it raises with its new value, and the bro's two portrait sprites. */
NONMATCH("asm/code_0811DA40/draw_cursor_row.s", u32 draw_cursor_row(struct ListWindow *obj, u32 oam))
{
    u16 tileBases[2];
    s32 slot;
    s32 idx;
    s32 i;
    s32 member;

    {
        init_tile_bases(tileBases);
    }
    {
        u8 palettes[2];

        init_palettes(palettes);
        if (obj->slotCount[obj->cursor] > 6)
        {
            oam = draw_sprite(oam, 0x7C, 0, 0, 0, 0, 0x67, 0, 2, 0, 0);
            oam = draw_sprite(oam, 0x7C, 0x49, 0, 0, 0, 0x67, 0, 2, 0, 1);
        }
        if (obj->cursor != 1)
        {
            idx = (obj->slots[obj->cursor] & 0x7F) - obj->slotShift[obj->cursor];
            if (idx < 0)
                idx = obj->slotCount[obj->cursor] + (obj->slots[obj->cursor] & 0x7F) - obj->slotShift[obj->cursor];
            for (slot = 0; obj->slotCount[obj->cursor] > 5 ? slot <= 5 : slot < obj->slotCount[obj->cursor]; slot++)
            {
                u32 tile;
                u8 *ids;

                if (obj->cursor != 0)
                    ids = &obj->items2[idx];
                else
                    ids = &obj->items[idx];
                tile = *ids;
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
            oam = draw_sprite(oam, (s16)(0x20 - i * 0x18), 0x30, 0, 0, 1, (u16)(mark * 4 + 0x250), 1, 2, 0, 0);
            oam = draw_sprite(oam, (s16)(0x20 - i * 0x18), 0x40, 0, 0, 1, (u16)(0x152 - i * 4), 1, 0, 0, 0);
            oam = draw_sprite(oam, (s16)(0x18 - i * 0x18), 0x28, 0, 0, 2, 0x70, 1, 0, 0, 0);
        }
        for (member = 0; member < 2; member++)
        {
            u16 cur[6];
            u16 max[6];
            struct ItemRow *row = &gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]];
            struct BroStats *bro = &gParty->bros[member];

            max[0] = bro->maxHpBase;
            max[1] = bro->def;
            max[2] = bro->stache;
            max[3] = bro->maxBpBase;
            max[4] = bro->pow;
            max[5] = bro->speed;
            mem_copy_fast(cur, max, sizeof(cur));
            mem_copy_fast(max, gMaxValueTable, sizeof(max));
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
                oam = draw_sprite(oam, (s16)(0xC2 - member * 0x70), 0x74, 0, 0, 0, 0x4C, 1, 0, 0, 0);
            }
            else if (obj->cursor == 0 && gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]].kind == 10)
            {
                oam = draw_decimal_sprites(0x11, cur[obj->pickedStat], oam, (u16)(0xA8 - member * 0x70), 0x6C, 3, -1, -1);
                if (cur[obj->pickedStat] == max[obj->pickedStat])
                    goto portraits;
                oam = draw_decimal_sprites(0, cur[obj->pickedStat] + row->bonus, oam, (u16)(0xC8 - member * 0x70), 0x6C, 3, -1, -1);
                oam = draw_sprite(oam, (s16)(0xC2 - member * 0x70), 0x74, 0, 0, 0, 0x4C, 1, 0, 0, 0);
            }
            else
            {
                oam = draw_decimal_sprites(0x10, gParty->bros[member].hp, oam, (u16)(0xA8 - member * 0x70), 0x64, 3, -1, -1);
                oam = draw_decimal_sprites(1, gParty->bros[member].maxHp, oam, (u16)(0xC8 - member * 0x70), 0x64, 3, -1, -1);
                oam = draw_sprite(oam, (s16)(0xC2 - member * 0x70), 0x6C, 0, 0, 0, 0x49, 1, 0, 0, 0);
                oam = draw_decimal_sprites(0x10, gParty->bros[member].bp, oam, (u16)(0xA8 - member * 0x70), 0x74, 3, -1, -1);
                oam = draw_decimal_sprites(1, gParty->bros[member].maxBp, oam, (u16)(0xC8 - member * 0x70), 0x74, 3, -1, -1);
                oam = draw_sprite(oam, (s16)(0xC2 - member * 0x70), 0x7C, 0, 0, 0, 0x49, 1, 0, 0, 0);
            }
        portraits:
            oam = draw_sprite(oam, (s16)(0x78 - member * 0x70), 0x58, 0, 0, 2, (u16)(tileBases[member] + 0x20), 3, palettes[member], 0, 0);
            oam = draw_sprite(oam, (s16)(0x78 - member * 0x70), 0x78, 0, 1, 1, (u16)(tileBases[member] + 0x30), 3, palettes[member], 0, 0);
        }
    }
    return oam;
}
END_NONMATCH

/* Draws the two rows of the list window: the row of the item under the cursor gets one wide
 * sprite (its tile picked by the item kind, kinds 4-9, or by pickedStat for kind 10), any other
 * row the two default sprites. The rows sit 0x70 pixels apart. */
u32 obj_draw_list(struct ListWindow *obj, u32 oam)
{
    u16 tiles[6];
    s32 i;

    for (i = 0; i < 2; i++)
    {
        mem_copy_fast(tiles, gListRowTileTable, sizeof(tiles));
        if (obj->cursor == 0 && gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]].kind > 3
            && gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]].kind <= 9)
        {
            oam = draw_sprite(oam, (s16)(0x88 - i * 0x70), 0x6C, 0, 1, 2,
                              (u16)(tiles[gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]].kind - 4] + 0x20), 2, 2, 0, 0);
        }
        else if (obj->cursor == 0 && gItemTable[obj->items[obj->slots[obj->cursor] & 0x7F]].kind == 10)
        {
            oam = draw_sprite(oam, (s16)(0x88 - i * 0x70), 0x6C, 0, 1, 2, (u16)(tiles[obj->pickedStat] + 0x20), 2, 2, 0, 0);
        }
        else
        {
            oam = draw_sprite(oam, (s16)(0x88 - i * 0x70), 0x64, 0, 1, 2, 0xC0, 2, 2, 0, 0);
            oam = draw_sprite(oam, (s16)(0x88 - i * 0x70), 0x74, 0, 1, 2, 0xC8, 2, 2, 0, 0);
        }
    }
    return oam;
}

/* Draws the gear list of obj: the icon of the entry under the cursor (when showIcon is 1), the
 * header tabs, and either the open list (up to six rows from cursor + scroll, wrapping around the
 * entry count, each with the markers of the bros wearing it, then the member's stats with the
 * entry under the cursor) or the member's base stats and the icons of the stats the worn gear of
 * this kind raises.
 * Not matching yet: sel is an initialised array in the original (the compiler fills a temporary
 * and copies it with a memcpy libcall, which this build cannot link), and the original keeps the
 * next row in its own stack slot, decremented with slot at the start of both marker branches. */
NONMATCH("asm/code_0811DA40/obj_draw_scroll_list.s", u32 obj_draw_scroll_list(struct ScrollWindow *obj, u32 oam))
{
    u8 sel[3];
    u8 worn[3];
    u8 *lists[3];
    u8 statA;
    u8 statB;
    s32 row;
    u32 rowTile;
    u32 iconTile;
    s32 slot;
    s32 mark;
    s32 i;

    /* the member's worn gear of each kind */
    worn[0] = gParty->bros[obj->member].gear[1];
    worn[1] = gParty->bros[obj->member].gear[0];
    worn[2] = gParty->bros[obj->member].gear[2];
    mem_copy_fast(sel, worn, sizeof(sel));
    lists[0] = obj->gear;
    lists[1] = obj->gearC;
    lists[2] = obj->gear8;

    if (obj->showIcon == 1)
    {
        /* kinds 3 and up leave the tile unset */
        if ((obj->mode & 0x7F) == 0)
            iconTile = (u16)(0x1DA + gRowTable[obj->gear[obj->cursor]].icon);
        else if ((obj->mode & 0x7F) == 1)
            iconTile = 0x1DA;
        else if ((obj->mode & 0x7F) == 2)
            iconTile = 0x1DE;
        oam = draw_sprite(oam, (s16)(obj->x >> 8), (s16)(obj->y >> 8), 0, 0, 0, iconTile, 2, 2, 0, 0);
    }

    switch (obj->mode & 0x7F)
    {
    case 0:
        if (gParty->bros[obj->member].gear[1] == 0xFF)
        {
            statA = 0xFF;
            statB = 0xFF;
        }
        else
        {
            statA = gRowTable[gParty->bros[obj->member].gear[1]].stat1;
            statB = gRowTable[gParty->bros[obj->member].gear[1]].stat2;
        }
        break;
    case 1:
        if (gParty->bros[obj->member].gear[0] == 0xFF)
        {
            statA = 0xFF;
            statB = 0xFF;
        }
        else
        {
            statA = gRowTableC[gParty->bros[obj->member].gear[0]].stat1;
            statB = gRowTableC[gParty->bros[obj->member].gear[0]].stat2;
        }
        break;
    case 2:
        statA = 0xFF;
        if (gParty->bros[obj->member].gear[2] == 0xFF)
            statB = 0xFF;
        else
            statB = gRowTable8[gParty->bros[obj->member].gear[2]].stat;
        break;
    }

    if (obj->mode & 0x80)
    {
        oam = draw_sprite(oam, 0x60, 0, 0, 2, 2, (u16)((obj->mode & 0x7F) * 8 + 0x260), 2, 2, 0, 0);
    }
    else
    {
        /* raised by 8 with flag 0x222 and by 16 more with flag 0x220 */
        oam = draw_sprite(oam, 0x60,
                          0x20 - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x220) * 16
                              - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x222) * 8,
                          0, 2, 2, 0x260, 2, 2, 0, 0);
        if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x220))
            oam = draw_sprite(oam, 0x60, 0x30 - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x222) * 16, 0, 2, 2, 0x268, 2, 2, 0, 0);
        if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x222))
            oam = draw_sprite(oam, 0x60, 0x38, 0, 2, 2, 0x270, 2, 2, 0, 0);
    }

    if (obj->mode & 0x80)
    {
        if (obj->cursor + obj->scroll < obj->count[obj->mode & 0x7F])
            slot = obj->cursor + obj->scroll;
        else
            slot = obj->scroll - (obj->count[obj->mode & 0x7F] - obj->cursor);
        if (obj->count[obj->mode & 0x7F] > 6)
        {
            for (i = 0; i < 2; i++)
                oam = draw_sprite(oam, 0x98, 0xF + i * 0x4A, 0, 0, 0, 0x67, 0, 2, 0, i);
        }
        for (row = 0; row < (obj->count[obj->mode & 0x7F] > 5 ? 6 : obj->count[obj->mode & 0x7F]); row++)
        {
            /* 1: Mario wears it, 2: Luigi, 3: both */
            mark = 0;
            if ((obj->mode & 0x7F) == 0)
            {
                rowTile = (u16)(0x1DA + gRowTable[obj->gear[slot]].icon);
                if (obj->gear[slot] == gParty->bros[0].gear[1] && obj->gear[slot] == gParty->bros[1].gear[1])
                    mark = 3;
                else if (obj->gear[slot] == gParty->bros[0].gear[1])
                    mark = 1;
                else if (obj->gear[slot] == gParty->bros[1].gear[1])
                    mark = 2;
            }
            else if ((obj->mode & 0x7F) == 1)
            {
                rowTile = 0x1DA;
                if (obj->gearC[slot] == gParty->bros[0].gear[0] && obj->gearC[slot] == gParty->bros[1].gear[0])
                    mark = 3;
                else if (obj->gearC[slot] == gParty->bros[0].gear[0])
                    mark = 1;
                else if (obj->gearC[slot] == gParty->bros[1].gear[0])
                    mark = 2;
            }
            else if ((obj->mode & 0x7F) == 2)
            {
                rowTile = 0x1DE;
                if (obj->gear8[slot] == gParty->bros[0].gear[2] && obj->gear8[slot] == gParty->bros[1].gear[2])
                    mark = 3;
                else if (obj->gear8[slot] == gParty->bros[0].gear[2])
                    mark = 1;
                else if (obj->gear8[slot] == gParty->bros[1].gear[2])
                    mark = 2;
            }
            oam = draw_sprite(oam, 0x64, (s16)(row * 11 + 0x18), 0, 0, 0, rowTile, 2, 2, 0, 0);
            if (mark == 3)
            {
                oam = draw_sprite(oam, 0x56, (s16)(row * 11 + 0x18), 0, 0, 0, 0xF0, 2, 2, 0, 0);
                oam = draw_sprite(oam, 0x5C, (s16)(row * 11 + 0x18), 0, 0, 0, 0xF1, 2, 2, 0, 0);
            }
            else if (mark != 0)
            {
                oam = draw_sprite(oam, 0x5C, (s16)(row * 11 + 0x18), 0, 0, 0, mark + 0xEF, 2, 2, 0, 0);
            }
            slot--;
            if (slot < 0)
                slot = obj->count[obj->mode & 0x7F] - 1;
        }

        if ((obj->mode & 0x7F) == 0)
        {
            oam = draw_sprite(oam, 8, 0x64, 0, 1, 2, 0xC0, 2, 2, 0, 0);
            oam = draw_sprite(oam, 0x70, 0x64, 0, 1, 2, 0xD8, 2, 2, 0, 0);
            oam = draw_decimal_sprites(9, gParty->bros[obj->member].maxHp, oam, 0x28, 0x64, 3, -1, -1);
            oam = draw_decimal_sprites(9, gParty->bros[obj->member].speed, oam, 0x90, 0x64, 3, -1, -1);
            oam = draw_party_stats(oam, obj->member, sel[obj->mode & 0x7F], lists[obj->mode & 0x7F][obj->cursor], 0);
        }
        else if ((obj->mode & 0x7F) == 1)
        {
            oam = draw_sprite(oam, 8, 0x64, 0, 1, 2, 0xC8, 2, 2, 0, 0);
            oam = draw_sprite(oam, 0x70, 0x64, 0, 1, 2, 0xD0, 2, 2, 0, 0);
            oam = draw_decimal_sprites(9, gParty->bros[obj->member].maxBp, oam, 0x28, 0x64, 3, -1, -1);
            oam = draw_decimal_sprites(9, gParty->bros[obj->member].pow, oam, 0x90, 0x64, 3, -1, -1);
            oam = draw_party_stats_2(oam, obj->member, sel[obj->mode & 0x7F], lists[obj->mode & 0x7F][obj->cursor], 0);
        }
        else if (sel[obj->mode & 0x7F] != 0xFF)
        {
            oam = draw_markers(oam, gRowTable8[sel[obj->mode & 0x7F]].stat,
                               gRowTable8[lists[obj->mode & 0x7F][obj->cursor]].stat);
        }
    }
    else
    {
        if (obj->mode == 0)
        {
            oam = draw_sprite(oam, 8, 0x64, 0, 1, 2, 0xC0, 2, 2, 0, 0);
            oam = draw_sprite(oam, 0x70, 0x64, 0, 1, 2, 0xD8, 2, 2, 0, 0);
            oam = draw_decimal_sprites(9, gParty->bros[obj->member].maxHpBase, oam, 0x28, 0x64, 3, -1, -1);
            oam = draw_decimal_sprites(9, gParty->bros[obj->member].speedBase, oam, 0x90, 0x64, 3, -1, -1);
        }
        else if (obj->mode == 1)
        {
            oam = draw_sprite(oam, 8, 0x64, 0, 1, 2, 0xC8, 2, 2, 0, 0);
            oam = draw_sprite(oam, 0x70, 0x64, 0, 1, 2, 0xD0, 2, 2, 0, 0);
            oam = draw_decimal_sprites(9, gParty->bros[obj->member].maxBpBase, oam, 0x28, 0x64, 3, -1, -1);
            oam = draw_decimal_sprites(9, gParty->bros[obj->member].powBase, oam, 0x90, 0x64, 3, -1, -1);
        }
        if (statA > 0x63 && statA != 0xFF)
            oam = draw_stat(oam, obj->member, statA);
        if (statB > 0x63 && statB != 0xFF)
            oam = draw_stat(oam, obj->member, statB);
    }
    return oam;
}
END_NONMATCH

/* Draws the status page of the party member screen->member: the frames of the page tabs (the
 * second and third depend on story flags), the level, HP, BP and the four stats with their labels,
 * the experience and the experience still needed for the next level (a sign at level 99), and the
 * icons of the worn gear. */
u32 draw_member_status_page(struct StatusScreen *screen, u32 oam)
{
    oam = draw_sprite(oam, 0x10, 0x80, 0, 0, 2, 0x1E0, 2, 5, 0, 0);
    oam = draw_sprite(oam, 0x18, 0x8D, 0, 0, 1, 0x68, 2, 5, 0, 0);
    if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x203))
    {
        u8 palette = test_flag(gUnk_03000FC0 + 0x38C, 0, 0x204) + (u8)(test_flag(gUnk_03000FC0 + 0x38C, 0, 0x205) + 5);

        oam = draw_sprite(oam, 0x30, 0x80, 0, 0, 2, 0x1F0, 2, palette, 0, 0);
        oam = draw_sprite(oam, 0x38, 0x8D, 0, 0, 1, 0x68, 2, 5, 0, 0);
    }
    if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x208 + screen->member))
    {
        oam = draw_sprite(oam, 0x50, 0x80, 0, 0, 2, (u16)(screen->member * 16 + 0x200), 2, 5, 0, 0);
        oam = draw_sprite(oam, 0x58, 0x8D, 0, 0, 1, 0x68, 2, 5, 0, 0);
    }
    oam = draw_decimal_sprites(8, gParty->bros[screen->member].level, oam, 0x90, 0x18, 2, -1, -1);
    oam = draw_decimal_sprites(8, gParty->bros[screen->member].hp, oam, 0x68, 0x28, 3, -1, -1);
    oam = draw_decimal_sprites(8, gParty->bros[screen->member].maxHp, oam, 0x88, 0x2C, 3, -1, -1);
    oam = draw_sprite(oam, 0x80, 0x32, 0, 0, 0, 0x49, 1, 0, 0, 0);
    oam = draw_sprite(oam, 0x48, 0x28, 0, 1, 2, 0xC0, 2, 2, 0, 0);
    oam = draw_decimal_sprites(8, gParty->bros[screen->member].bp, oam, 0x68, 0x40, 3, -1, -1);
    oam = draw_decimal_sprites(8, gParty->bros[screen->member].maxBp, oam, 0x88, 0x44, 3, -1, -1);
    oam = draw_sprite(oam, 0x80, 0x4A, 0, 0, 0, 0x49, 1, 0, 0, 0);
    oam = draw_sprite(oam, 0x48, 0x40, 0, 1, 2, 0xC8, 2, 2, 0, 0);
    oam = draw_decimal_sprites(8, gParty->bros[screen->member].pow, oam, 0xC8, 0x18, 3, -1, -1);
    oam = draw_sprite(oam, 0xA8, 0x18, 0, 1, 2, 0xD0, 2, 2, 0, 0);
    oam = draw_decimal_sprites(8, gParty->bros[screen->member].speed, oam, 0xC8, 0x28, 3, -1, -1);
    oam = draw_sprite(oam, 0xA8, 0x28, 0, 1, 2, 0xD8, 2, 2, 0, 0);
    oam = draw_decimal_sprites(8, gParty->bros[screen->member].def, oam, 0xC8, 0x38, 3, -1, -1);
    oam = draw_sprite(oam, 0xA8, 0x38, 0, 1, 2, 0xE0, 2, 2, 0, 0);
    oam = draw_decimal_sprites(8, gParty->bros[screen->member].stache, oam, 0xC8, 0x48, 3, -1, -1);
    oam = draw_sprite(oam, 0xA8, 0x48, 0, 1, 2, 0xE8, 2, 2, 0, 0);
    oam = draw_decimal_sprites(0x10, gParty->bros[screen->member].exp, oam, 0xB0, 0x68, 6, -1, -1);
    if (gParty->bros[screen->member].level == 99)
    {
        oam = draw_sprite(oam, 0xD8, 0x8A, 0, 0, 0, 0x4D, 2, 0, 0, 0);
    }
    else
    {
        oam = draw_decimal_sprites(0x10, gLevelExpTable[screen->member][gParty->bros[screen->member].level - 1].exp
                                             - gParty->bros[screen->member].exp,
                                   oam, 0xB0, 0x80, 6, -1, -1);
    }
    if (gParty->bros[screen->member].gear[1] != 0xFF)
    {
        /* raised by 6 with flag 0x222 and by 5 more with flag 0x220 */
        s32 y = 0x6C - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x220) * 5 - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x222) * 6;

        oam = draw_sprite(oam, 0xD, y, 0, 0, 0, (u16)(0x1DA + gRowTable[gParty->bros[screen->member].gear[1]].icon), 2, 2, 0, 0);
    }
    if (gParty->bros[screen->member].gear[0] != 0xFF)
    {
        u8 f222 = test_flag(gUnk_03000FC0 + 0x38C, 0, 0x222);
        s32 y = 0x72 - f222 * 6;

        oam = draw_sprite(oam, 0xD, y, 0, 0, 0, 0x1DA, 2, 2, 0, 0);
    }
    if (gParty->bros[screen->member].gear[2] != 0xFF)
        oam = draw_sprite(oam, 0xD, 0x77, 0, 0, 0, 0x1DE, 2, 2, 0, 0);
    return oam;
}

/* Draws up to two blocks of 8x8 sprites, two rows high, for the window object. Block r is
 * (obj[0x1C1 + r] >> 3) tiles wide at (obj[0x1C3 + r], obj[0x1C5 + r]); its tiles are taken from
 * the end of the sprite tile area, the second block below the first. A block is skipped when its
 * width byte and its pointer at obj+0x258 are both zero. obj[0x1BE] 0 or 0xFF draws nothing. */
u32 screen_helpers_obj_draw_grid(struct GridWindow *obj, u32 oam)
{
    s32 block;
    s32 row;
    s32 col;
    u16 base;

    if (obj->gridOn != 0 && obj->gridOn != 0xFF)
    {
        for (block = 0; block < 2; block++)
        {
            if (obj->gridWidth[block] == 0 && obj->gridData[block] == 0)
                continue;
            base = block != 0 ? 0x400 - (obj->gridWidth[0] >> 3) * 2 - (obj->gridWidth[1] >> 3) * 2
                              : 0x400 - (obj->gridWidth[0] >> 3) * 2;
            for (row = 0; row < 2; row++)
            {
                for (col = 0; col < obj->gridWidth[block] >> 3; col++)
                {
                    oam = draw_sprite(oam, (s16)(col * 8 + obj->gridX[block]), (s16)(obj->gridY[block] + row * 8),
                                      0, 0, 0, (u16)(base + row * (obj->gridWidth[block] >> 3) + col), 0, 0, 0, 0);
                }
            }
        }
    }
    return oam;
}
