/* agbcc: -fno-builtin */
/* Per-frame drawing of menu screens: gear lists, member status page, slider, background layers,
 * transitions and page redraws. */

#include "global.h"
#include "struct/gear_row.h"
#include "struct/gear8_row.h"
#include "struct/party.h"
#include "struct/bro_stats.h"
#include "struct/item_entry.h"
#include "struct/text_row12.h"
#include "struct/tile_info.h"
#include "struct/screen_view.h"
#include "struct/sys.h"
#include "text/text_window.h"
#include "system/ram_routines.h"
#include "gfx/model_parts.h"
#include "menu/item_use.h"
#include "menu/screen_redraw.h"
#include "system/agb_main.h"
#include "system/save_game.h"

u16 *draw_sprite(u16 *oam, s32 x, s32 y, s32 mode, s32 shape, s32 size, s32 tile, s32 prio, s32 palette, s32 flipH, s32 flipV);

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

/* Draws the gear list of obj: the icon of the entry under the cursor (when showIcon is 1), the
 * header tabs, and either the open list (up to six rows from cursor + scroll, wrapping around the
 * entry count, each with the markers of the bros wearing it, then the member's stats with the
 * entry under the cursor) or the member's base stats and the icons of the stats the worn gear of
 * this kind raises. */
u32 obj_draw_scroll_list(struct ScrollWindow *obj, u32 oam)
{
    /* the member's worn gear of each kind */
    u8 sel[3] = { gParty->bros[obj->member].gear[1], gParty->bros[obj->member].gear[0], gParty->bros[obj->member].gear[2] };
    u8 *lists[3] = { obj->gear, obj->gearC, obj->gear8 };
    u8 statA;
    u8 statB;
    s32 row;
    u32 rowTile;
    u32 iconTile;
    s32 slot;
    s32 mark;
    s32 i;

    if (obj->showIcon == 1)
    {
        /* kinds 3 and up leave the tile unset */
        if ((obj->mode & 0x7F) == 0)
            iconTile = (u16)(0x1DA + gRowTable[obj->gear[obj->cursor]].wearers11);
        else if ((obj->mode & 0x7F) == 1)
            iconTile = 0x1DA;
        else if ((obj->mode & 0x7F) == 2)
            iconTile = 0x1DE;
        oam = (u32)draw_sprite((u16 *)oam, (s16)(obj->x >> 8), (s16)(obj->y >> 8), 0, 0, 0, iconTile, 2, 2, 0, 0);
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
        oam = (u32)draw_sprite((u16 *)oam, 0x60, 0, 0, 2, 2, (u16)((obj->mode & 0x7F) * 8 + 0x260), 2, 2, 0, 0);
    }
    else
    {
        /* raised by 8 with flag 0x222 and by 16 more with flag 0x220 */
        oam = (u32)draw_sprite((u16 *)oam, 0x60,
                          0x20 - test_flag(gUnk_03000FC0 + 0x38C, (u8 *)0, 0x220) * 16
                              - test_flag(gUnk_03000FC0 + 0x38C, (u8 *)0, 0x222) * 8,
                          0, 2, 2, 0x260, 2, 2, 0, 0);
        if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x220))
            oam = (u32)draw_sprite((u16 *)oam, 0x60, 0x30 - test_flag(gUnk_03000FC0 + 0x38C, (u8 *)0, 0x222) * 16, 0, 2, 2, 0x268, 2, 2, 0, 0);
        if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x222))
            oam = (u32)draw_sprite((u16 *)oam, 0x60, 0x38, 0, 2, 2, 0x270, 2, 2, 0, 0);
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
                oam = (u32)draw_sprite((u16 *)oam, 0x98, 0xF + i * 0x4A, 0, 0, 0, 0x67, 0, 2, 0, i);
        }
        for (row = 0; row < (obj->count[obj->mode & 0x7F] > 5 ? 6 : obj->count[obj->mode & 0x7F]); row++)
        {
            /* 1: Mario wears it, 2: Luigi, 3: both */
            mark = 0;
            if ((obj->mode & 0x7F) == 0)
            {
                rowTile = (u16)(0x1DA + gRowTable[obj->gear[slot]].wearers11);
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
            oam = (u32)draw_sprite((u16 *)oam, 0x64, (s16)(row * 11 + 0x18), 0, 0, 0, rowTile, 2, 2, 0, 0);
            if (mark == 3)
            {
                slot--;
                /* Mario's marker at x 0x56, Luigi's at 0x5C */
                for (i = 0; i < 2; i++)
                    oam = (u32)draw_sprite((u16 *)oam, 0x56 + i * 6, (s16)(row * 11 + 0x18), 0, 0, 0, 0xF0 + i, 2, 2, 0, 0);
            }
            else
            {
                slot--;
                if (mark != 0)
                    oam = (u32)draw_sprite((u16 *)oam, 0x5C, (s16)(row * 11 + 0x18), 0, 0, 0, mark + 0xEF, 2, 2, 0, 0);
            }
            if (slot < 0)
                slot = obj->count[obj->mode & 0x7F] - 1;
        }

        if ((obj->mode & 0x7F) == 0)
        {
            oam = (u32)draw_sprite((u16 *)oam, 8, 0x64, 0, 1, 2, 0xC0, 2, 2, 0, 0);
            oam = (u32)draw_sprite((u16 *)oam, 0x70, 0x64, 0, 1, 2, 0xD8, 2, 2, 0, 0);
            oam = draw_decimal_sprites(9, gParty->bros[obj->member].maxHp, oam, 0x28, 0x64, 3, -1, -1);
            oam = draw_decimal_sprites(9, gParty->bros[obj->member].speed, oam, 0x90, 0x64, 3, -1, -1);
            oam = draw_party_stats(oam, obj->member, sel[obj->mode & 0x7F], lists[obj->mode & 0x7F][obj->cursor], 0);
        }
        else if ((obj->mode & 0x7F) == 1)
        {
            oam = (u32)draw_sprite((u16 *)oam, 8, 0x64, 0, 1, 2, 0xC8, 2, 2, 0, 0);
            oam = (u32)draw_sprite((u16 *)oam, 0x70, 0x64, 0, 1, 2, 0xD0, 2, 2, 0, 0);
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
            oam = (u32)draw_sprite((u16 *)oam, 8, 0x64, 0, 1, 2, 0xC0, 2, 2, 0, 0);
            oam = (u32)draw_sprite((u16 *)oam, 0x70, 0x64, 0, 1, 2, 0xD8, 2, 2, 0, 0);
            oam = draw_decimal_sprites(9, gParty->bros[obj->member].maxHpBase, oam, 0x28, 0x64, 3, -1, -1);
            oam = draw_decimal_sprites(9, gParty->bros[obj->member].speedBase, oam, 0x90, 0x64, 3, -1, -1);
        }
        else if (obj->mode == 1)
        {
            oam = (u32)draw_sprite((u16 *)oam, 8, 0x64, 0, 1, 2, 0xC8, 2, 2, 0, 0);
            oam = (u32)draw_sprite((u16 *)oam, 0x70, 0x64, 0, 1, 2, 0xD0, 2, 2, 0, 0);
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

/* Draws the status page of the party member screen->member: the frames of the page tabs (the
 * second and third depend on story flags), the level, HP, BP and the four stats with their labels,
 * the experience and the experience still needed for the next level (a sign at level 99), and the
 * icons of the worn gear. */
u32 draw_member_status_page(struct StatusScreen *screen, u32 oam)
{
    oam = (u32)draw_sprite((u16 *)oam, 0x10, 0x80, 0, 0, 2, 0x1E0, 2, 5, 0, 0);
    oam = (u32)draw_sprite((u16 *)oam, 0x18, 0x8D, 0, 0, 1, 0x68, 2, 5, 0, 0);
    if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x203))
    {
        u8 palette = test_flag(gUnk_03000FC0 + 0x38C, 0, 0x204) + (u8)(test_flag(gUnk_03000FC0 + 0x38C, 0, 0x205) + 5);

        oam = (u32)draw_sprite((u16 *)oam, 0x30, 0x80, 0, 0, 2, 0x1F0, 2, palette, 0, 0);
        oam = (u32)draw_sprite((u16 *)oam, 0x38, 0x8D, 0, 0, 1, 0x68, 2, 5, 0, 0);
    }
    if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x208 + screen->member))
    {
        oam = (u32)draw_sprite((u16 *)oam, 0x50, 0x80, 0, 0, 2, (u16)(screen->member * 16 + 0x200), 2, 5, 0, 0);
        oam = (u32)draw_sprite((u16 *)oam, 0x58, 0x8D, 0, 0, 1, 0x68, 2, 5, 0, 0);
    }
    oam = draw_decimal_sprites(8, gParty->bros[screen->member].level, oam, 0x90, 0x18, 2, -1, -1);
    oam = draw_decimal_sprites(8, gParty->bros[screen->member].hp, oam, 0x68, 0x28, 3, -1, -1);
    oam = draw_decimal_sprites(8, gParty->bros[screen->member].maxHp, oam, 0x88, 0x2C, 3, -1, -1);
    oam = (u32)draw_sprite((u16 *)oam, 0x80, 0x32, 0, 0, 0, 0x49, 1, 0, 0, 0);
    oam = (u32)draw_sprite((u16 *)oam, 0x48, 0x28, 0, 1, 2, 0xC0, 2, 2, 0, 0);
    oam = draw_decimal_sprites(8, gParty->bros[screen->member].bp, oam, 0x68, 0x40, 3, -1, -1);
    oam = draw_decimal_sprites(8, gParty->bros[screen->member].maxBp, oam, 0x88, 0x44, 3, -1, -1);
    oam = (u32)draw_sprite((u16 *)oam, 0x80, 0x4A, 0, 0, 0, 0x49, 1, 0, 0, 0);
    oam = (u32)draw_sprite((u16 *)oam, 0x48, 0x40, 0, 1, 2, 0xC8, 2, 2, 0, 0);
    oam = draw_decimal_sprites(8, gParty->bros[screen->member].pow, oam, 0xC8, 0x18, 3, -1, -1);
    oam = (u32)draw_sprite((u16 *)oam, 0xA8, 0x18, 0, 1, 2, 0xD0, 2, 2, 0, 0);
    oam = draw_decimal_sprites(8, gParty->bros[screen->member].speed, oam, 0xC8, 0x28, 3, -1, -1);
    oam = (u32)draw_sprite((u16 *)oam, 0xA8, 0x28, 0, 1, 2, 0xD8, 2, 2, 0, 0);
    oam = draw_decimal_sprites(8, gParty->bros[screen->member].def, oam, 0xC8, 0x38, 3, -1, -1);
    oam = (u32)draw_sprite((u16 *)oam, 0xA8, 0x38, 0, 1, 2, 0xE0, 2, 2, 0, 0);
    oam = draw_decimal_sprites(8, gParty->bros[screen->member].stache, oam, 0xC8, 0x48, 3, -1, -1);
    oam = (u32)draw_sprite((u16 *)oam, 0xA8, 0x48, 0, 1, 2, 0xE8, 2, 2, 0, 0);
    oam = draw_decimal_sprites(0x10, gParty->bros[screen->member].exp, oam, 0xB0, 0x68, 6, -1, -1);
    if (gParty->bros[screen->member].level == 99)
    {
        oam = (u32)draw_sprite((u16 *)oam, 0xD8, 0x8A, 0, 0, 0, 0x4D, 2, 0, 0, 0);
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

        oam = (u32)draw_sprite((u16 *)oam, 0xD, y, 0, 0, 0, (u16)(0x1DA + gRowTable[gParty->bros[screen->member].gear[1]].wearers11), 2, 2, 0, 0);
    }
    if (gParty->bros[screen->member].gear[0] != 0xFF)
    {
        u8 f222 = test_flag(gUnk_03000FC0 + 0x38C, 0, 0x222);
        s32 y = 0x72 - f222 * 6;

        oam = (u32)draw_sprite((u16 *)oam, 0xD, y, 0, 0, 0, 0x1DA, 2, 2, 0, 0);
    }
    if (gParty->bros[screen->member].gear[2] != 0xFF)
        oam = (u32)draw_sprite((u16 *)oam, 0xD, 0x77, 0, 0, 0, 0x1DE, 2, 2, 0, 0);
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
                    oam = (u32)draw_sprite((u16 *)oam, (s16)(col * 8 + obj->gridX[block]), (s16)(obj->gridY[block] + row * 8),
                                      0, 0, 0, (u16)(base + row * (obj->gridWidth[block] >> 3) + col), 0, 0, 0, 0);
                }
            }
        }
    }
    return oam;
}

extern struct Sys gSys;

/* A background layer of a menu screen (16 bytes). The first one of a screen is its slider,
 * which uses pos and state the same way. */
struct BgLayer
{
    s16 x;        /* horizontal scroll */
    s16 pos;      /* vertical scroll */
    u16 charBase; /* above 0x8000: second character bank; bits 11-15: screen block */
    s16 target;   /* where state 1 stops (0: no target) */
    s16 end;      /* position set by state 2, state 3 runs back from it */
    s8 step;
    s8 stepBack;
    u8 state;
    u8 on;        /* set once the layer was switched on in DISPCNT */
    u8 fillerE[2];
};

/* The object a menu screen belongs to, as far as screen_pending_redraw reads it. */
struct ScreenOwner
{
    u8 filler0[0x208];
    u8 filler208 : 2;
    u32 lead : 1;     /* which bro leads */
    u8 filler208b : 1;
    u8 together : 1; /* the bros move together */
    u8 filler208c : 3;
};

/* screen->view->ref->info->vramBase: what the text buffers' addresses are offset by from VRAM. */
struct ScreenVramInfo
{
    u8 filler0[0x194];
    u32 vramBase;
};

struct ScreenVramRef
{
    u8 filler0[4];
    struct ScreenVramInfo *info;
};

/* A menu screen, as far as its transitions use it. */
struct MenuScreen
{
    u8 filler0[0x14];
    struct ScreenOwner *owner;
    u8 filler18[0x24 - 0x18];
    struct ScreenView *view;
    u8 filler28[0x88 - 0x28];
    struct BgLayer *layers; /* the slider, then the layers of BG2, BG1 and BG0 */
    u8 items[0xA6 - 0x8C];   /* item page 0: gItemTable ids */
    u8 badges[0xDA - 0xA6];  /* item page 1: gSymbolTable ids */
    u8 pieces[0xDE - 0xDA];  /* item page 2: gStringTable12 ids */
    u8 gear[0x10C - 0xDE];   /* gear kind 0: gRowTable ids */
    u8 gearC[0x138 - 0x10C]; /* gear kind 1: gRowTableC ids */
    u8 gear8[0x14F - 0x138]; /* gear kind 2: gRowTable8 ids */
    u8 transState;
    u8 filler150[0x152 - 0x150];
    u8 transPending;
    u8 pendingStep;
    u8 transActive;
    u8 transTicks;
    u8 filler156[0x15C - 0x156];
    void *heap; /* free list the text buffers come from */
    u8 filler160[0x164 - 0x160];
    s16 slideSpeed;
    u8 filler166;
    u8 slidePhase;
    u8 filler168[0x17E - 0x168];
    u16 dispcnt;
    u8 filler180[0x189 - 0x180];
    u8 textIndex;
    u8 textIndexB;
    u8 slots[3];     /* per item page: entry under the cursor, bit 7 a mark */
    u8 slotShift[3]; /* per item page: rows the list is scrolled by */
    u8 slotCount[3]; /* per item page: number of entries */
    u8 cursor;       /* the item page shown */
    u8 filler195[0x19E - 0x195];
    u8 gearMode;     /* bits 0-6 the gear kind, bit 7 set while the gear list is open */
    u8 member;       /* the bro whose gear is shown */
    u8 filler1A0;
    u8 gearCount[3]; /* entries per gear kind */
    u8 gearCursor;
    u8 gearScroll;
    u8 filler1A6[0x1BC - 0x1A6];
    u8 statusMember; /* the bro whose gear the status page shows */
    u8 filler1BD[0x1C8 - 0x1BD];
    u16 bg3Base; /* bits 11-15: BG3 screen block */
    u16 bg2Base; /* bits 11-15: BG2 screen block */
    u8 filler1CC[0x220 - 0x1CC];
    u16 *tilemap;
    u8 filler224[0x24C - 0x224];
    u8 *textA; /* text buffers (screen_pending_redraw) */
    u8 *textB;
    u8 *textC;
};

/* The VRAM address the text buffers are offset by. */
#define TEXT_VRAM_BASE(s) ((s)->view->ref->info->vramBase)

/* The 42 page titles of one language. */
struct ScreenTextList
{
    u8 *text[42];
};

extern struct ScreenTextList *gScreenRedrawLangList[];
extern const struct ItemEntry gItemTable[];
extern const struct TextRow12 gSymbolTable[];
extern const struct TextRow12 gStringTable12[];
extern const struct TileInfo gTileInfoTbl[];
extern u8 gSysLang;


#define MEM_FILL(dst, size) MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, dst, size)

/* Shadows of the display registers, copied to the hardware each frame. */
extern u16 gUnk_02000004; /* DISPSTAT */
extern u16 gUnk_02000008; /* BG0CNT, followed by BG1CNT-BG3CNT */
extern u16 gUnk_0200000C; /* BG2CNT */
extern u16 gUnk_0200000E; /* BG3CNT */
extern u16 gUnk_02000010; /* BG0HOFS, followed by the other scroll registers */
extern u16 gUnk_02000014; /* BG1HOFS */
extern u16 gUnk_02000040; /* WIN0H, followed by WIN1H, WIN0V, WIN1V, WININ, WINOUT */
extern u16 gUnk_02000044; /* WIN0V */
extern u8 window_irq_callback[];


/* One step of the screen's slider. State 1 moves it down to 0 (then state 2, result 1),
 * state 3 moves it up to 0x60 (past 0x5F: state 0, result 2). The speed grows by one per
 * step while the phase is 0, shrinks while it is 6; reaching 8 advances the phase. */
u32 obj_slide_step(struct MenuScreen *obj)
{
    u32 result = 0;
    struct BgLayer *slide = obj->layers;

    if (slide->state == 0)
        return 0;

    switch (slide->state)
    {
    case 1:
        if (slide->pos > 0)
        {
            if (slide->pos - obj->slideSpeed < 0)
                slide->pos = 0;
            else
                slide->pos -= obj->slideSpeed;
            if (obj->slidePhase == 0)
                obj->slideSpeed++;
            else if (obj->slidePhase == 6)
                obj->slideSpeed--;
            if (obj->slideSpeed <= 0)
                obj->slideSpeed = 1;
            else if (obj->slideSpeed == 8 && ++obj->slidePhase == 6)
                obj->slideSpeed = 7;
        }
        else
        {
            obj->slideSpeed = 0x80;
            obj->layers->state = 2;
            result = 1;
        }
        break;
    case 3:
        if (slide->pos <= 0x5F)
        {
            slide->pos += obj->slideSpeed;
            if (obj->layers->pos > 0x60)
                obj->layers->pos = 0x60;
            if (obj->slidePhase == 0)
                obj->slideSpeed++;
            else if (obj->slidePhase == 6)
                obj->slideSpeed--;
            if (obj->slideSpeed <= 0)
                obj->slideSpeed = 1;
            else if (obj->slideSpeed == 8 && ++obj->slidePhase == 6)
                obj->slideSpeed = 7;
        }
        else
        {
            obj->slideSpeed = 0x80;
            obj->layers->state = 0;
            result = 2;
        }
        break;
    }
    return result;
}

/* Moves a background layer of a menu screen. State 1 runs the position towards target (or,
 * without a target, counts it up past step), state 2 switches the layer on (or off again once it
 * is back at 0) and writes its BGxCNT, state 3 runs the position back to 0 by stepBack. Returns 1
 * when the layer came to rest (state 0). */
u32 bg_layer_step(struct MenuScreen *screen, struct BgLayer *layer, u8 bg)
{
    u32 result = 0;

    switch (layer->state)
    {
    case 1:
        if (layer->target == 0)
        {
            if (++layer->pos > layer->step)
                layer->state = 2;
        }
        else if ((layer->target < 0 && layer->pos > layer->target)
                 || (layer->target > 0 && layer->pos < layer->target))
        {
            layer->pos += layer->step;
            if ((layer->target < 0 && layer->pos < layer->target)
                || (layer->target > 0 && layer->pos > layer->target))
                layer->pos = layer->target;
        }
        else
        {
            layer->state = 2;
        }
        break;
    case 2:
    {
        u16 bank = layer->charBase > 0x8000 ? 0x8000 : 0;
        u16 *disp;

        layer->state = 3;
        layer->pos = layer->end;
        if (layer->on)
        {
            if (layer->pos == 0 && (*(disp = &screen->dispcnt) & (0x100 << bg)))
            {
                *disp -= 0x100 << bg;
                layer->state = 0;
                result = 1;
                break;
            }
        }
        else
        {
            disp = &screen->dispcnt;
            *disp |= 0x100 << bg;
            layer->on = 1;
        }
        ((u16 *)0x02000008)[bg] = ((layer->charBase >> 11) << 8) | 2 | ((bank >> 14) << 2);
        break;
    }
    case 3:
        if ((layer->end > 0 && layer->pos > 0) || (layer->end < 0 && layer->pos < 0))
        {
            layer->pos += layer->stepBack;
            if ((layer->end > 0 && layer->pos <= 0) || (layer->end < 0 && layer->pos >= 0))
                layer->pos = 0;
        }
        else
        {
            layer->state = 0;
            result = 1;
        }
        break;
    }
    return result;
}

/* WIN0V follows the BG2 layer: it opens from the top while the layer is above its rest
 * position and from the bottom while it is below. */
static inline void win0v_follow_layer(struct MenuScreen *obj)
{
    s32 pos = obj->layers[1].pos;
    u16 h = pos < 0 ? -pos : pos;

    if (pos <= 0)
        gUnk_02000044 = h;
    else
        gUnk_02000044 = ((0xA0 - h) << 8) | 0xA0;
}

/* The transition state machine of a menu screen (state transState): slides the slider and the
 * BG1/BG2 layers in or out, opens the windows and sets up the background registers, then copies
 * the layers' scroll values and the screen's DISPCNT into the shadows. */
void menu_transition_step(struct MenuScreen *obj)
{
    u32 slide;
    vu16 *win;
    vu16 *ofs;

    switch (obj->transState)
    {
    case 0:
        obj->layers[2].x = 0;
        obj->layers[2].pos = 0;
        obj->layers[1].x = 0;
        obj->layers[1].pos = 0;
        obj->layers[0].x = 0;
        obj->layers[0].pos = 0x60;
    {
        vu16 *cnt = (vu16 *)&gUnk_0200000E;

        *cnt = ((obj->bg3Base >> 11) << 8) | 3;
        cnt--;
        *cnt = ((obj->bg2Base >> 11) << 8) | 2;
    }
        gUnk_02000008 = 0x1A08;
        obj->dispcnt = 0x1D40;
        obj->transActive = 0;
        break;
    case 6:
        obj->transTicks++;
        slide = obj_slide_step(obj);
        bg_layer_step(obj, &obj->layers[1], 2);
        bg_layer_step(obj, &obj->layers[2], 1);
        win0v_follow_layer(obj);
        switch (slide)
        {
        case 1:
            obj->transState = 1;
            obj->dispcnt = 0x1F40;
            break;
        case 2:
            obj->transState = 0;
            obj->dispcnt = 0x1D40;
            break;
        }
        break;
    case 1:
        obj->layers[2].x = 0;
        obj->layers[2].pos = 0;
        obj->layers[1].x = 0;
        obj->layers[1].pos = 0;
        obj->layers[0].x = 0;
        obj->layers[0].pos = 0;
        *(vu16 *)0x0200000E = ((obj->bg3Base >> 11) << 8) | 3;
        *(vu16 *)0x0200000C = ((obj->layers[1].charBase >> 11) << 8) | 2;
        *(vu16 *)0x0200000A = ((obj->layers[2].charBase >> 11) << 8) | 2;
        obj->dispcnt = 0x1F40;
        obj->transActive = 0;
        break;
    case 8:
        obj->transTicks++;
        slide = obj_slide_step(obj);
        bg_layer_step(obj, &obj->layers[1], 2);
        bg_layer_step(obj, &obj->layers[2], 1);
        win0v_follow_layer(obj);
        switch (slide)
        {
        case 1:
            obj->transState = 2;
            win = (vu16 *)&gUnk_02000040;
            *win = 0x849;
            win += 2;
            *win = 0x1051;
            win--;
            *win = 0x50;
            win += 2;
            *win = 0x59;
            win++;
            *win = 0xF19;
            win++;
            *win = 0x1F1F;
            obj->dispcnt = 0x7F40;
            set_irq_callback(2, window_irq_callback);
            REG_IME = 0;
            gUnk_02000004 |= 8;
            REG_IE |= 1;
            REG_IF |= 1;
            REG_IME = 1;
            break;
        case 2:
            obj->transState = 0;
            obj->dispcnt = 0x1D40;
            break;
        }
        break;
    case 10:
        obj->transTicks++;
        slide = obj_slide_step(obj);
        bg_layer_step(obj, &obj->layers[1], 2);
        bg_layer_step(obj, &obj->layers[2], 1);
        win0v_follow_layer(obj);
        switch (slide)
        {
        case 1:
            obj->transState = 3;
            win = (vu16 *)&gUnk_02000040;
            *win = 0x849;
            win += 2;
            *win = 0x1051;
            win--;
            *win = 0x50;
            win += 2;
            *win = 0x59;
            win++;
            *win = 0xF19;
            win++;
            *win = 0x1F1F;
            obj->dispcnt = 0x7F40;
            set_irq_callback(2, window_irq_callback);
            REG_IME = 0;
            gUnk_02000004 |= 8;
            REG_IE |= 1;
            REG_IF |= 1;
            REG_IME = 1;
            break;
        case 2:
            obj->transState = 0;
            obj->dispcnt = 0x1D40;
            break;
        }
        break;
    case 2:
    case 3:
        obj->layers[2].x = 0;
        obj->layers[2].pos = 0;
        obj->layers[1].x = 0;
        obj->layers[1].pos = 0;
        obj->layers[0].x = 0;
        obj->layers[0].pos = 0;
        *(vu16 *)0x0200000E = ((obj->bg3Base >> 11) << 8) | 3;
        *(vu16 *)0x0200000C = ((obj->layers[1].charBase >> 11) << 8) | 2;
        *(vu16 *)0x0200000A = ((obj->layers[2].charBase >> 11) << 8) | 2;
        obj->dispcnt = 0x7F40;
        obj->transActive = 0;
        break;
    case 12:
        obj->transTicks++;
        slide = obj_slide_step(obj);
        bg_layer_step(obj, &obj->layers[1], 2);
        bg_layer_step(obj, &obj->layers[2], 1);
        if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x226))
            bg_layer_step(obj, &obj->layers[3], 0);
        win0v_follow_layer(obj);
        switch (slide)
        {
        case 1:
            obj->transState = 4;
            if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x226))
                obj->dispcnt = 0x1F40;
            else
                obj->dispcnt = 0x1E40;
            break;
        case 2:
            obj->transState = 0;
            MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, (void *)0x06008000, 0x7800);
            obj->transPending = 1;
            obj->dispcnt = 0x1D40;
            break;
        }
        break;
    case 4:
    {
        vu16 *cnt;

        obj->layers[2].x = 0;
        obj->layers[2].pos = 0;
        obj->layers[1].x = 0;
        obj->layers[1].pos = 0;
        obj->layers[0].x = 0;
        obj->layers[0].pos = 0;
        *(vu16 *)&gUnk_0200000E = ((obj->bg3Base >> 11) << 8) | 3;
        cnt = (vu16 *)&gUnk_0200000C;
        *cnt = ((obj->layers[1].charBase >> 11) << 8) | 0xA;
        cnt--;
        *cnt = (((obj->layers[2].charBase >> 11) & 0x1F) << 8) | 0xA;
        if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x226))
        {
            gUnk_02000008 = (((obj->layers[3].charBase >> 11) & 0x1F) << 8) | 0xA;
            obj->dispcnt = 0x1F40;
        }
        else
        {
            obj->dispcnt = 0x1E40;
        }
        obj->transActive = 0;
        break;
    }
    }

    if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x226))
    {
        ofs = (vu16 *)&gUnk_02000010;
        *ofs = (u8)(u16)obj->layers[3].x;
        ofs++;
        *ofs = (u8)(u16)obj->layers[3].pos;
    }
    ofs = (vu16 *)&gUnk_02000014;
    *ofs = (u8)(u16)obj->layers[2].x;
    ofs++;
    *ofs = (u8)(u16)obj->layers[2].pos;
    ofs++;
    *ofs = (u8)obj->layers[1].x;
    ofs++;
    *ofs = (u8)obj->layers[1].pos;
    ofs++;
    *ofs = (u8)obj->layers[0].x;
    ofs++;
    *ofs = (u8)obj->layers[0].pos;
    ofs -= 15;
    *ofs = obj->dispcnt;
}

/* Row offset of the second status line: 0 when the flag is set, -6 otherwise. */
static inline s32 status_row_shift(u8 set)
{
    return set * 6 - 6;
}

/* Redraws a part of a menu screen per frame while transPending is set: 2 frees the text buffers of
 * the page (transState), 3 allocates them and maps them into the tilemap, 1 draws the page's texts
 * into them (pendingStep counts the frames of that). Then queues the tilemap for VRAM. */
void screen_pending_redraw(struct MenuScreen *screen)
{
    struct ScreenOwner *owner = screen->owner;

    switch (screen->transState)
    {
    case 0:
    {
        u32 step = screen->transPending;

        if (step == 1)
        {
            struct ScreenTextList *texts = gScreenRedrawLangList[gSys.lang];

            MEM_FILL(screen->textA, 0xA20);
            if (!test_flag(gUnk_03000FC0 + 0x38C, 0, 0x225) && screen->textIndex == screen->textIndexB)
                draw_text(screen->textA, 0x1B, 0, 6, texts->text[screen->textIndex + step], step);
            else
                draw_text(screen->textA, 0x1B, 0, 6, texts->text[screen->textIndex], 1);
            dma_copy_or_queue(screen->textA, screen->textA - TEXT_VRAM_BASE(screen), 0xA20, 0x20, 0);
        }
        else if (step == 2)
        {
            MEM_FILL(screen->textA, 0xA20);
            free_list_move(screen->heap, (u32)(screen->textA - TEXT_VRAM_BASE(screen)));
            MEM_FILL(screen->tilemap, 0x800);
        }
        else if (step == 3)
        {
            screen->textA = (u8 *)free_list_alloc(screen->heap, 0xA20) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textA, 0xA20);
            MEM_FILL(screen->textA - TEXT_VRAM_BASE(screen), 0xA20);
            fill_tile_rect(screen->tilemap, 0x10, 0x88, 0x1B, 3,
                vram_tile_index((u32)(screen->textA - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        screen->transPending = 0;
        break;
    }
    case 6:
        if (screen->transPending == 2)
        {
            MEM_FILL(screen->textB, 0x1440);
            free_list_move(screen->heap, (u32)(screen->textB - TEXT_VRAM_BASE(screen)));
            fill_tile_rect(screen->tilemap, 0x30, 8, 0x12, 9, 0, 0);
        }
        else if (screen->transPending == 3)
        {
            screen->textB = (u8 *)free_list_alloc(screen->heap, 0x1440) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textB, 0x1440);
            MEM_FILL(screen->textB - TEXT_VRAM_BASE(screen), 0x1440);
            fill_tile_rect(screen->tilemap, 0x30, 8, 0x12, 9,
                vram_tile_index((u32)(screen->textB - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        screen->transPending = 1;
        screen->pendingStep = 1;
        break;
    case 1:
    {
        u32 step = screen->transPending;

        if (step == 1)
        {
            s32 idx = (screen->slots[screen->cursor] & 0x7F) - screen->slotShift[screen->cursor];
            u8 y;
            s32 row;
            u8 *lang;

            if (idx < 0)
                idx = screen->slotCount[screen->cursor] + (screen->slots[screen->cursor] & 0x7F)
                    - screen->slotShift[screen->cursor];
            y = 6;
            if (screen->pendingStep == 1)
            {
                MEM_FILL(screen->textA, 0xA20);
                if (screen->cursor == 0 && screen->slotCount[0] != 0)
                    draw_text(screen->textA, 0x1B, 0, 6,
                        gItemTable[screen->items[screen->slots[screen->cursor] & 0x7F]].names[gSys.lang][1], 1);
                else if (screen->cursor == 1 && screen->slotCount[1] != 0)
                    draw_text(screen->textA, 0x1B, 0, y,
                        gSymbolTable[screen->badges[screen->slots[screen->cursor] & 0x7F]].names[gSys.lang][1], 1);
                else if (screen->cursor == 2 && screen->slotCount[2] != 0)
                    draw_text(screen->textA, 0x1B, 0, y,
                        gStringTable12[screen->pieces[screen->slots[screen->cursor] & 0x7F]].names[gSys.lang][1], 1);
                dma_copy_or_queue(screen->textA, screen->textA - TEXT_VRAM_BASE(screen), 0xA20, 0x20, 0);
            }
            if (screen->pendingStep == 1)
                MEM_FILL(screen->textB, 0x1440);
            for (row = 0, lang = &gSysLang; row < (screen->slotCount[screen->cursor] > 5 ? 6 : screen->slotCount[screen->cursor]); row++)
            {
                u16 savedHp = 0;
                s32 pal = 1;
                u8 ids[3] = { screen->items[idx], screen->badges[idx], screen->pieces[idx] };

                if (screen->cursor == 0)
                {
                    if ((screen->slots[screen->cursor] & 0x80) && screen->slotShift[screen->cursor] != row)
                        pal = 3;
                    if (!owner->together)
                    {
                        savedHp = gParty->bros[owner->lead ^ 1].hp;
                        gParty->bros[owner->lead ^ 1].hp = 0;
                    }
                    if (text_slot_status(ids[screen->cursor]) == 0xFF)
                        pal = 3;
                    if (gParty->bros[owner->lead ^ 1].hp == 0)
                        gParty->bros[owner->lead ^ 1].hp = savedHp;
                    if (!(gItemTable[ids[screen->cursor]].flags4 & 1))
                        pal = 3;
                }
                if (screen->cursor == 0)
                {
                    if (screen->pendingStep == 1)
                        vram_slots_draw_number(screen->textB, 0x12, 0x90, row * 11, gParty->items[ids[screen->cursor]], pal, 1, 0);
                    if (screen->pendingStep == 2)
                        draw_text(screen->textB, 0x12, 0x20, row * 11, gItemTable[ids[screen->cursor]].names[*lang][0], pal);
                }
                else if (screen->cursor == 1)
                {
                    if (screen->pendingStep == 2)
                        draw_text(screen->textB, 0x12, 0x20, row * 11, gSymbolTable[ids[screen->cursor]].names[*lang][0], pal);
                }
                else if (screen->cursor == 2)
                {
                    if (screen->pendingStep == 1)
                        vram_slots_draw_number(screen->textB, 0x12, 0x90, row * 11, gParty->pieces[ids[screen->cursor]], pal, 1, 0);
                    if (screen->pendingStep == 2)
                        draw_text(screen->textB, 0x12, 0x20, row * 11, gStringTable12[ids[screen->cursor]].names[*lang][0], pal);
                }
                idx++;
                if (idx >= screen->slotCount[screen->cursor])
                    idx = 0;
            }
            if (screen->pendingStep == 2)
                dma_copy_or_queue(screen->textB, screen->textB - TEXT_VRAM_BASE(screen), 0x1440, 0x20, 0);
        }
        else if (step == 2)
        {
            MEM_FILL(screen->textA, 0xA20);
            free_list_move(screen->heap, (u32)(screen->textA - TEXT_VRAM_BASE(screen)));
            MEM_FILL(screen->textB, 0x1440);
            free_list_move(screen->heap, (u32)(screen->textB - TEXT_VRAM_BASE(screen)));
            MEM_FILL(screen->tilemap, 0x800);
        }
        else if (step == 3)
        {
            screen->textA = (u8 *)free_list_alloc(screen->heap, 0xA20) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textA, 0xA20);
            MEM_FILL(screen->textA - TEXT_VRAM_BASE(screen), 0xA20);
            fill_tile_rect(screen->tilemap, 0x10, 0x88, 0x1B, 3,
                vram_tile_index((u32)(screen->textA - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
            screen->textB = (u8 *)free_list_alloc(screen->heap, 0x1440) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textB, 0x1440);
            MEM_FILL(screen->textB - TEXT_VRAM_BASE(screen), 0x1440);
            fill_tile_rect(screen->tilemap, 0x30, 8, 0x12, 9,
                vram_tile_index((u32)(screen->textB - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        if (screen->pendingStep == 0 || screen->pendingStep == 2)
        {
            screen->transPending = 0;
            screen->pendingStep = 0;
        }
        else
        {
            screen->pendingStep++;
        }
        break;
    }
    case 8:
    {
        u8 step = screen->transPending;

        if (step == 2)
        {
            MEM_FILL(screen->textB, 0x1980);
            free_list_move(screen->heap, (u32)(screen->textB - TEXT_VRAM_BASE(screen)));
            fill_tile_rect(screen->tilemap, 0x58, 0, 0x11, 0xC, 0, 0);
            MEM_FILL(screen->textC, 0x680);
            free_list_move(screen->heap, (u32)(screen->textC - TEXT_VRAM_BASE(screen)));
            fill_tile_rect(screen->tilemap, 0x10, 0x78, 0x1A, 2, 0, 0);
        }
        else if (step == 3)
        {
            screen->textB = (u8 *)free_list_alloc(screen->heap, 0x1980) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textB, 0x1980);
            MEM_FILL(screen->textB - TEXT_VRAM_BASE(screen), 0x1980);
            fill_tile_rect(screen->tilemap, 0x58, 0, 0x11, 0xC,
                vram_tile_index((u32)(screen->textB - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
            screen->textC = (u8 *)free_list_alloc(screen->heap, 0x680) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textC, 0x680);
            MEM_FILL(screen->textC - TEXT_VRAM_BASE(screen), 0x680);
            fill_tile_rect(screen->tilemap, 0x10, 0x78, 0x1A, 2,
                vram_tile_index((u32)(screen->textC - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        screen->transPending = 1;
        screen->pendingStep = 1;
        break;
    }
    case 2:
    {
        u32 step = screen->transPending;

        if (step == 1)
        {
            u8 worn[3] = { gParty->bros[screen->member].gear[1], gParty->bros[screen->member].gear[0],
                           gParty->bros[screen->member].gear[2] };
            u8 wornOther[3] = { gParty->bros[screen->member ^ 1].gear[1], gParty->bros[screen->member ^ 1].gear[0],
                                gParty->bros[screen->member ^ 1].gear[2] };
            u8 *counts[3] = { gParty->gearCount, gParty->gearCCount, gParty->gear8Count };
            u8 icons[3] = { gRowTable[gParty->bros[screen->member].gear[1]].stat2,
                            gRowTableC[gParty->bros[screen->member].gear[0]].stat2,
                            gRowTable8[gParty->bros[screen->member].gear[2]].stat };
            u8 *names[3] = { gRowTable[gParty->bros[screen->member].gear[1]].names[gSysLang][0],
                             gRowTableC[gParty->bros[screen->member].gear[0]].names[gSysLang][0],
                             gRowTable8[gParty->bros[screen->member].gear[2]].names[gSysLang][0] };
            u8 *descs[3] = { gRowTable[gParty->bros[screen->member].gear[1]].names[gSysLang][1],
                             gRowTableC[gParty->bros[screen->member].gear[0]].names[gSysLang][1],
                             gRowTable8[gParty->bros[screen->member].gear[2]].names[gSysLang][1] };
            u8 *lists[3]; /* owned item ids of each gear page, indexed by gearMode & 0x7F */

            lists[0] = screen->gear;
            lists[1] = screen->gearC;
            lists[2] = screen->gear8;
            if (screen->pendingStep == 2)
            {
                MEM_FILL(screen->textA, 0xA20);
                if (screen->gearMode & 0x80)
                {
                    if ((screen->gearMode & 0x7F) == 0)
                    {
                        const struct GearRow *e = &gRowTable[lists[screen->gearMode & 0x7F][screen->gearCursor]];

                        if ((e->wearers11 >> screen->member) & 1)
                            draw_text(screen->textA, 0x1B, 0, 6, e->names[gSysLang][1], 1);
                    }
                    else if ((screen->gearMode & 0x7F) == 1)
                    {
                        draw_text(screen->textA, 0x1B, 0, 6, gRowTableC[lists[screen->gearMode & 0x7F][screen->gearCursor]].names[gSysLang][1], 1);
                    }
                    else if ((screen->gearMode & 0x7F) == 2)
                    {
                        draw_text(screen->textA, 0x1B, 0, 6, gRowTable8[lists[screen->gearMode & 0x7F][screen->gearCursor]].names[gSysLang][1], 1);
                    }
                }
                else if (!(worn[screen->gearMode] & 0x80))
                {
                    draw_text(screen->textA, 0x1B, 0, 6, descs[screen->gearMode], 1);
                }
                dma_copy_or_queue(screen->textA, screen->textA - TEXT_VRAM_BASE(screen), 0xA20, 0x20, 0);
            }
            if (screen->pendingStep == 1)
            {
                MEM_FILL(screen->textB, 0x1980);
                if (screen->gearMode & 0x80)
                {
                    s32 idx;
                    s32 row;
                    u8 *lang;
                    u8 id;

                    if (screen->gearCursor + screen->gearScroll < screen->gearCount[screen->gearMode & 0x7F])
                        idx = screen->gearCursor + screen->gearScroll;
                    else
                        idx = screen->gearScroll - (screen->gearCount[screen->gearMode & 0x7F] - screen->gearCursor);
                    if (!(worn[screen->gearMode & 0x7F] & 0x80))
                        draw_text(screen->textB, 0x11, 0x20, 7, names[screen->gearMode & 0x7F], 5);
                    for (row = 0, lang = &gSysLang; row < (screen->gearCount[screen->gearMode & 0x7F] > 5 ? 6 : screen->gearCount[screen->gearMode & 0x7F]); row++)
                    {
                        s32 pal = 1;

                        if ((screen->gearMode & 0x7F) == 0)
                            id = screen->gear[idx];
                        else if ((screen->gearMode & 0x7F) == 1)
                            id = screen->gearC[idx];
                        else if ((screen->gearMode & 0x7F) == 2)
                            id = screen->gear8[idx];
                        if (!owner->together && owner->lead != screen->member)
                            pal = 3;
                        if (counts[screen->gearMode & 0x7F][id] == 1 && wornOther[screen->gearMode & 0x7F] == id)
                            pal = 3;
                        if ((screen->gearMode & 0x7F) == 0)
                        {
                            if (!((gRowTable[id].wearers11 >> screen->member) & 1))
                                pal = 3;
                            vram_slots_draw_number(screen->textB, 0x11, 0x80, row * 11 + 0x18, gParty->gearCount[id], pal, 1, 0);
                            draw_text(screen->textB, 0x11, 0x18, row * 11 + 0x18, gRowTable[id].names[*lang][0], pal);
                        }
                        else if ((screen->gearMode & 0x7F) == 1)
                        {
                            vram_slots_draw_number(screen->textB, 0x11, 0x80, row * 11 + 0x18, gParty->gearCCount[id], pal, 1, 0);
                            draw_text(screen->textB, 0x11, 0x18, row * 11 + 0x18, gRowTableC[id].names[*lang][0], pal);
                        }
                        else if ((screen->gearMode & 0x7F) == 2)
                        {
                            draw_text(screen->textB, 0x11, 0x18, row * 11 + 0x18, gRowTable8[id].names[*lang][0], pal);
                        }
                        idx--;
                        if (idx < 0)
                            idx = screen->gearCount[screen->gearMode & 0x7F] - 1;
                    }
                }
                else
                {
                    if (!(gParty->bros[screen->member].gear[1] & 0x80))
                        draw_text(screen->textB, 0x11, 0x20,
                            0x27 - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x220) * 16
                                 - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x222) * 8,
                            gRowTable[gParty->bros[screen->member].gear[1]].names[gSys.lang][0], 5);
                    if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x220) && !(gParty->bros[screen->member].gear[0] & 0x80))
                        draw_text(screen->textB, 0x11, 0x20, 0x37 - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x222) * 16,
                            gRowTableC[gParty->bros[screen->member].gear[0]].names[gSys.lang][0], 5);
                    if (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x222) && !(gParty->bros[screen->member].gear[2] & 0x80))
                        draw_text(screen->textB, 0x11, 0x20, 0x3F,
                            gRowTable8[gParty->bros[screen->member].gear[2]].names[gSys.lang][0], 5);
                }
                dma_copy_or_queue(screen->textB, screen->textB - TEXT_VRAM_BASE(screen), 0x1980, 0x20, 0);
            }
            if (screen->pendingStep == 2)
            {
                MEM_FILL(screen->textC, 0x680);
                if (screen->gearMode & 0x80)
                {
                    u8 icon = 0xFF;

                    if ((screen->gearMode & 0x7F) == 0)
                    {
                        if ((gRowTable[lists[screen->gearMode & 0x7F][screen->gearCursor]].wearers11 >> screen->member) & 1)
                            icon = gRowTable[lists[screen->gearMode & 0x7F][screen->gearCursor]].stat2;
                    }
                    else if ((screen->gearMode & 0x7F) == 1)
                    {
                        icon = gRowTableC[lists[screen->gearMode & 0x7F][screen->gearCursor]].stat2;
                    }
                    else if ((screen->gearMode & 0x7F) == 2)
                    {
                        icon = gRowTable8[lists[screen->gearMode & 0x7F][screen->gearCursor]].stat;
                    }
                    if (icon <= 0x63)
                    {
                        u8 x = gTileInfoTbl[icon].unk4 ? 0x80 : 0x6B;

                        if (icon != icons[screen->gearMode & 0x7F])
                            draw_text(screen->textC, 0x1A, x, 2, gTileInfoTbl[icon].names[gSys.lang][0], 5);
                    }
                }
                if (worn[screen->gearMode & 0x7F] != 0xFF && icons[screen->gearMode & 0x7F] <= 0x63)
                {
                    u8 x = gTileInfoTbl[icons[screen->gearMode & 0x7F]].unk4 ? 0x18 : 3;

                    draw_text(screen->textC, 0x1A, x, 2, gTileInfoTbl[icons[screen->gearMode & 0x7F]].names[gSys.lang][0], 5);
                }
                dma_copy_or_queue(screen->textC, screen->textC - TEXT_VRAM_BASE(screen), 0x680, 0x20, 0);
            }
        }
        else if (step == 2)
        {
            MEM_FILL(screen->textA, 0xA20);
            free_list_move(screen->heap, (u32)(screen->textA - TEXT_VRAM_BASE(screen)));
            MEM_FILL(screen->textB, 0x1980);
            free_list_move(screen->heap, (u32)(screen->textB - TEXT_VRAM_BASE(screen)));
            MEM_FILL(screen->textC, 0x680);
            free_list_move(screen->heap, (u32)(screen->textC - TEXT_VRAM_BASE(screen)));
            MEM_FILL(screen->tilemap, 0x800);
        }
        else if (step == 3)
        {
            screen->textA = (u8 *)free_list_alloc(screen->heap, 0xA20) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textA, 0xA20);
            MEM_FILL(screen->textA - TEXT_VRAM_BASE(screen), 0xA20);
            fill_tile_rect(screen->tilemap, 0x10, 0x88, 0x1B, 3,
                vram_tile_index((u32)(screen->textA - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
            screen->textB = (u8 *)free_list_alloc(screen->heap, 0x1980) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textB, 0x1980);
            MEM_FILL(screen->textB - TEXT_VRAM_BASE(screen), 0x1980);
            fill_tile_rect(screen->tilemap, 0x58, 0, 0x11, 0xC,
                vram_tile_index((u32)(screen->textB - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
            screen->textC = (u8 *)free_list_alloc(screen->heap, 0x680) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textC, 0x680);
            MEM_FILL(screen->textC - TEXT_VRAM_BASE(screen), 0x680);
            fill_tile_rect(screen->tilemap, 0x10, 0x78, 0x1A, 2,
                vram_tile_index((u32)(screen->textC - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        if (screen->pendingStep == 0 || screen->pendingStep == 2)
        {
            screen->transPending = 0;
            screen->pendingStep = 0;
        }
        else
        {
            screen->pendingStep++;
        }
        break;
    }
    case 10:
        if (screen->transPending == 2)
        {
            MEM_FILL(screen->textB, 0xB40);
            free_list_move(screen->heap, (u32)(screen->textB - TEXT_VRAM_BASE(screen)));
            fill_tile_rect(screen->tilemap, 8, 0x58, 0xF, 6, 0, 0);
        }
        else if (screen->transPending == 3)
        {
            screen->textB = (u8 *)free_list_alloc(screen->heap, 0xB40) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textB, 0xB40);
            MEM_FILL(screen->textB - TEXT_VRAM_BASE(screen), 0xB40);
            fill_tile_rect(screen->tilemap, 8, 0x58, 0xF, 6,
                vram_tile_index((u32)(screen->textB - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        screen->transPending = 1;
        break;
    case 3:
    {
        u32 step = screen->transPending;

        if (step == 1)
        {
            MEM_FILL(screen->textA, 0xA20);
            dma_copy_or_queue(screen->textA, screen->textA - TEXT_VRAM_BASE(screen), 0xA20, 0x20, 0);
            MEM_FILL(screen->textB, 0xB40);
            if (gParty->bros[screen->statusMember].gear[1] != 0xFF)
                draw_text(screen->textB, 0xF, 0x10,
                    0x12 - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x220) * 5
                         - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x222) * 6,
                    gRowTable[gParty->bros[screen->statusMember].gear[1]].names[gSys.lang][0], 5);
            if (gParty->bros[screen->statusMember].gear[0] != 0xFF)
                draw_text(screen->textB, 0xF, 0x10, 0x12 - status_row_shift(test_flag(gUnk_03000FC0 + 0x38C, 0, 0x222)),
                    gRowTableC[gParty->bros[screen->statusMember].gear[0]].names[gSys.lang][0], 5);
            if (gParty->bros[screen->statusMember].gear[2] != 0xFF)
                draw_text(screen->textB, 0xF, 0x10, 0x1D,
                    gRowTable8[gParty->bros[screen->statusMember].gear[2]].names[gSys.lang][0], 5);
            dma_copy_or_queue(screen->textB, screen->textB - TEXT_VRAM_BASE(screen), 0xB40, 0x20, 0);
        }
        else if (step == 2)
        {
            MEM_FILL(screen->textA, 0xA20);
            free_list_move(screen->heap, (u32)(screen->textA - TEXT_VRAM_BASE(screen)));
            MEM_FILL(screen->textB, 0xB40);
            free_list_move(screen->heap, (u32)(screen->textB - TEXT_VRAM_BASE(screen)));
            MEM_FILL(screen->tilemap, 0x800);
        }
        else if (step == 3)
        {
            screen->textA = (u8 *)free_list_alloc(screen->heap, 0xA20) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textA, 0xA20);
            MEM_FILL(screen->textA - TEXT_VRAM_BASE(screen), 0xA20);
            fill_tile_rect(screen->tilemap, 0x10, 0x88, 0x1B, 3,
                vram_tile_index((u32)(screen->textA - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
            screen->textB = (u8 *)free_list_alloc(screen->heap, 0xB40) + TEXT_VRAM_BASE(screen);
            MEM_FILL(screen->textB, 0xB40);
            MEM_FILL(screen->textB - TEXT_VRAM_BASE(screen), 0xB40);
            fill_tile_rect(screen->tilemap, 8, 0x58, 0xF, 6,
                vram_tile_index((u32)(screen->textB - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        screen->transPending = 0;
        break;
    }
    }
    dma_copy_or_queue(screen->tilemap, (void *)0x0600D000, 0x800, 0x20, 2);
}
