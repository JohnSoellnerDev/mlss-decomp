/* agbcc: -fno-builtin */
/* Per-frame drawing of menu screens: gear lists, member status page, slider, background layers,
 * transitions and page redraws. */

#include "global.h"
#include "struct/pause_menu.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/text_obj.h"
#include "struct/party.h"
#include "struct/items.h"
#include "struct/tile_info.h"
#include "struct/sys.h"
#include "text/text_window.h"
#include "system/ram_routines.h"
#include "gfx/model_parts.h"
#include "menu/item_use.h"
#include "menu/menu_draw.h"
#include "menu/party_stats.h"
#include "menu/screen_redraw.h"
#include "system/agb_main.h"
#include "system/save_game.h"
#include "globals.h"
#include "struct/menu_sound.h"

/* Draws the gear list of obj: the icon of the entry under the cursor (when showIcon is 1), the
 * header tabs, and either the open list (up to six rows from cursor + scroll, wrapping around the
 * entry count, each with the markers of the bros wearing it, then the member's stats with the
 * entry under the cursor) or the member's base stats and the icons of the stats the worn gear of
 * this kind raises. */
u16 *pause_gear_draw(struct PauseMenu *menu, u16 *oam)
{
    /* the member's worn gear of each kind */
    u8 sel[3] = { gParty->bros[menu->gearBro].gear[WORN_PANTS], gParty->bros[menu->gearBro].gear[WORN_BADGE],
                  gParty->bros[menu->gearBro].gear[WORN_ACCESSORY] };
    u8 *lists[3] = { menu->pants, menu->badges, menu->accessories };
    u8 statA;
    u8 statB;
    s32 row;
    u16 rowTile;
    u16 iconTile;
    s32 slot;
    s32 mark;
    s32 i;

    if (menu->gearSwap == 1)
    {
        /* kinds 3 and up leave the tile unset */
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
    case 0:
        if (gParty->bros[menu->gearBro].gear[WORN_PANTS] == GEAR_NONE)
        {
            statA = 0xFF;
            statB = 0xFF;
        }
        else
        {
            statA = gPantsTable[gParty->bros[menu->gearBro].gear[WORN_PANTS]].stat1;
            statB = gPantsTable[gParty->bros[menu->gearBro].gear[WORN_PANTS]].stat2;
        }
        break;
    case 1:
        if (gParty->bros[menu->gearBro].gear[WORN_BADGE] == GEAR_NONE)
        {
            statA = 0xFF;
            statB = 0xFF;
        }
        else
        {
            statA = gBadgeTable[gParty->bros[menu->gearBro].gear[WORN_BADGE]].stat1;
            statB = gBadgeTable[gParty->bros[menu->gearBro].gear[WORN_BADGE]].stat2;
        }
        break;
    case 2:
        statA = 0xFF;
        if (gParty->bros[menu->gearBro].gear[WORN_ACCESSORY] == GEAR_NONE)
            statB = 0xFF;
        else
            statB = gAccessoryTable[gParty->bros[menu->gearBro].gear[WORN_ACCESSORY]].stat;
        break;
    }

    if (menu->gearList & GEAR_LIST_OPEN)
    {
        oam = draw_sprite(oam, 0x60, 0, 0, 2, 2, (u16)(GEAR_LIST(menu) * 8 + TILE_GEAR_LISTS), 2, 2, 0, 0);
    }
    else
    {
        /* raised by 8 with flag 0x222 and by 16 more with flag 0x220 */
        oam = draw_sprite(oam, 0x60, 0x20 - GAME_FLAG(FLAG_BADGES) * 16 - GAME_FLAG(FLAG_ACCESSORIES) * 8, 0,
                          2, 2, TILE_GEAR_LISTS, 2, 2, 0, 0);
        if (GAME_FLAG(FLAG_BADGES))
            oam = draw_sprite(oam, 0x60, 0x30 - GAME_FLAG(FLAG_ACCESSORIES) * 16, 0, 2, 2,
                              TILE_GEAR_LISTS + 8, 2, 2, 0, 0);
        if (GAME_FLAG(FLAG_ACCESSORIES))
            oam = draw_sprite(oam, 0x60, 0x38, 0, 2, 2, TILE_GEAR_LISTS + 0x10, 2, 2, 0, 0);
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
                oam = draw_sprite(oam, 0x98, 0xF + i * 0x4A, 0, 0, 0, TILE_LIST_ARROW, 0, 2, 0, i);
        }
        for (row = 0; row < (menu->gearCount[GEAR_LIST(menu)] > 5 ? 6 : menu->gearCount[GEAR_LIST(menu)]);
             row++)
        {
            /* 1: Mario wears it, 2: Luigi, 3: both */
            mark = 0;
            if (GEAR_LIST(menu) == GEAR_PANTS)
            {
                rowTile = TILE_PANTS + gPantsTable[menu->pants[slot]].wearers;
                if (menu->pants[slot] == gParty->bros[0].gear[WORN_PANTS] &&
                    menu->pants[slot] == gParty->bros[1].gear[WORN_PANTS])
                    mark = 3;
                else if (menu->pants[slot] == gParty->bros[0].gear[WORN_PANTS])
                    mark = 1;
                else if (menu->pants[slot] == gParty->bros[1].gear[WORN_PANTS])
                    mark = 2;
            }
            else if (GEAR_LIST(menu) == GEAR_BADGES)
            {
                rowTile = TILE_BADGE;
                if (menu->badges[slot] == gParty->bros[0].gear[WORN_BADGE] &&
                    menu->badges[slot] == gParty->bros[1].gear[WORN_BADGE])
                    mark = 3;
                else if (menu->badges[slot] == gParty->bros[0].gear[WORN_BADGE])
                    mark = 1;
                else if (menu->badges[slot] == gParty->bros[1].gear[WORN_BADGE])
                    mark = 2;
            }
            else if (GEAR_LIST(menu) == GEAR_ACCESSORIES)
            {
                rowTile = TILE_ACCESSORY;
                if (menu->accessories[slot] == gParty->bros[0].gear[WORN_ACCESSORY] &&
                    menu->accessories[slot] == gParty->bros[1].gear[WORN_ACCESSORY])
                    mark = 3;
                else if (menu->accessories[slot] == gParty->bros[0].gear[WORN_ACCESSORY])
                    mark = 1;
                else if (menu->accessories[slot] == gParty->bros[1].gear[WORN_ACCESSORY])
                    mark = 2;
            }
            oam = DRAW_ICON(oam, 0x64, row * 11 + 0x18, rowTile);
            if (mark == 3)
            {
                slot--;
                /* Mario's marker at x 0x56, Luigi's at 0x5C */
                for (i = 0; i < 2; i++)
                    oam = DRAW_ICON(oam, 0x56 + i * 6, row * 11 + 0x18, TILE_WORN_BY_MARIO + i);
            }
            else
            {
                slot--;
                if (mark != 0)
                    oam = DRAW_ICON(oam, 0x5C, row * 11 + 0x18, mark + TILE_WORN_BY_MARIO - 1);
            }
            if (slot < 0)
                slot = menu->gearCount[GEAR_LIST(menu)] - 1;
        }

        if (GEAR_LIST(menu) == GEAR_PANTS)
        {
            oam = DRAW_STAT_NAME(oam, 8, 0x64, TILE_HP);
            oam = DRAW_STAT_NAME(oam, 0x70, 0x64, TILE_DEF);
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->bros[menu->gearBro].maxHp, oam,
                                      0x28, 0x64, 3, -1, -1);
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->bros[menu->gearBro].def, oam,
                                      0x90, 0x64, 3, -1, -1);
            oam = draw_pants_stats(oam, menu->gearBro, sel[GEAR_LIST(menu)],
                                   lists[GEAR_LIST(menu)][menu->gearCursor], 0);
        }
        else if (GEAR_LIST(menu) == GEAR_BADGES)
        {
            oam = DRAW_STAT_NAME(oam, 8, 0x64, TILE_BP);
            oam = DRAW_STAT_NAME(oam, 0x70, 0x64, TILE_POW);
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->bros[menu->gearBro].maxBp, oam,
                                      0x28, 0x64, 3, -1, -1);
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->bros[menu->gearBro].pow, oam,
                                      0x90, 0x64, 3, -1, -1);
            oam = draw_badge_stats(oam, menu->gearBro, sel[GEAR_LIST(menu)],
                                   lists[GEAR_LIST(menu)][menu->gearCursor], 0);
        }
        else if (sel[GEAR_LIST(menu)] != 0xFF)
        {
            oam = draw_gear_effects(oam, gAccessoryTable[sel[GEAR_LIST(menu)]].stat,
                                    gAccessoryTable[lists[GEAR_LIST(menu)][menu->gearCursor]].stat);
        }
    }
    else
    {
        if (menu->gearList == 0)
        {
            oam = DRAW_STAT_NAME(oam, 8, 0x64, TILE_HP);
            oam = DRAW_STAT_NAME(oam, 0x70, 0x64, TILE_DEF);
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->bros[menu->gearBro].maxHpBase,
                                      oam, 0x28, 0x64, 3, -1, -1);
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->bros[menu->gearBro].defBase,
                                      oam, 0x90, 0x64, 3, -1, -1);
        }
        else if (menu->gearList == 1)
        {
            oam = DRAW_STAT_NAME(oam, 8, 0x64, TILE_BP);
            oam = DRAW_STAT_NAME(oam, 0x70, 0x64, TILE_POW);
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->bros[menu->gearBro].maxBpBase,
                                      oam, 0x28, 0x64, 3, -1, -1);
            oam = draw_number_sprites(NUMBER_CENTERED | NUMBER_FONT_1, gParty->bros[menu->gearBro].powBase,
                                      oam, 0x90, 0x64, 3, -1, -1);
        }
        if (statA > 0x63 && statA != 0xFF)
            oam = draw_raised_stat(oam, menu->gearBro, statA);
        if (statB > 0x63 && statB != 0xFF)
            oam = draw_raised_stat(oam, menu->gearBro, statB);
    }
    return oam;
}

/* Draws the status page of the party member screen->member: the frames of the page tabs (the
 * second and third depend on story flags), the level, HP, BP and the four stats with their labels,
 * the experience and the experience still needed for the next level (a sign at level 99), and the
 * icons of the worn gear. */
u16 *pause_status_draw(struct PauseMenu *menu, u16 *oam)
{
    oam = draw_sprite(oam, 0x10, 0x80, 0, 0, 2, 0x1E0, 2, 5, 0, 0);
    oam = draw_sprite(oam, 0x18, 0x8D, 0, 0, 1, 0x68, 2, 5, 0, 0);
    if (GAME_FLAG(FLAG_HAMMERS))
    {
        u8 palette = GAME_FLAG(FLAG_SUPER_HAMMERS) + (u8)(GAME_FLAG(FLAG_ULTRA_HAMMERS) + 5);

        oam = draw_sprite(oam, 0x30, 0x80, 0, 0, 2, 0x1F0, 2, palette, 0, 0);
        oam = draw_sprite(oam, 0x38, 0x8D, 0, 0, 1, 0x68, 2, 5, 0, 0);
    }
    if (GAME_FLAG(0x208 + menu->statusBro))
    {
        oam = draw_sprite(oam, 0x50, 0x80, 0, 0, 2, (u16)(menu->statusBro * 16 + 0x200), 2, 5, 0, 0);
        oam = draw_sprite(oam, 0x58, 0x8D, 0, 0, 1, 0x68, 2, 5, 0, 0);
    }
    oam =
        draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].level, oam, 0x90, 0x18, 2, -1, -1);
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].hp, oam, 0x68, 0x28, 3, -1, -1);
    oam =
        draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].maxHp, oam, 0x88, 0x2C, 3, -1, -1);
    oam = draw_sprite(oam, 0x80, 0x32, 0, 0, 0, TILE_SLASH, 1, 0, 0, 0);
    oam = DRAW_STAT_NAME(oam, 0x48, 0x28, TILE_HP);
    oam = draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].bp, oam, 0x68, 0x40, 3, -1, -1);
    oam =
        draw_number_sprites(NUMBER_CENTERED, gParty->bros[menu->statusBro].maxBp, oam, 0x88, 0x44, 3, -1, -1);
    oam = draw_sprite(oam, 0x80, 0x4A, 0, 0, 0, TILE_SLASH, 1, 0, 0, 0);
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
    if (gParty->bros[menu->statusBro].level == 99)
    {
        oam = draw_sprite(oam, 0xD8, 0x8A, 0, 0, 0, TILE_SAME, 2, 0, 0, 0);
    }
    else
    {
        oam =
            draw_number_sprites(NUMBER_RIGHT,
                                gLevelExpTable[menu->statusBro][gParty->bros[menu->statusBro].level - 1].exp -
                                    gParty->bros[menu->statusBro].exp,
                                oam, 0xB0, 0x80, 6, -1, -1);
    }
    if (gParty->bros[menu->statusBro].gear[WORN_PANTS] != GEAR_NONE)
    {
        /* raised by 6 with flag 0x222 and by 5 more with flag 0x220 */
        s32 y = 0x6C - GAME_FLAG(FLAG_BADGES) * 5 - GAME_FLAG(FLAG_ACCESSORIES) * 6;

        oam = DRAW_ICON(
            oam, 0xD, y,
            (u16)(TILE_PANTS + gPantsTable[gParty->bros[menu->statusBro].gear[WORN_PANTS]].wearers));
    }
    if (gParty->bros[menu->statusBro].gear[WORN_BADGE] != GEAR_NONE)
    {
        u8 f222 = GAME_FLAG(FLAG_ACCESSORIES);
        s32 y = 0x72 - f222 * 6;

        oam = DRAW_ICON(oam, 0xD, y, TILE_BADGE);
    }
    if (gParty->bros[menu->statusBro].gear[WORN_ACCESSORY] != GEAR_NONE)
        oam = DRAW_ICON(oam, 0xD, 0x77, TILE_ACCESSORY);
    return oam;
}

/* Draws up to two blocks of 8x8 sprites, two rows high, for the window object. Block r is
 * labelWidth[r] / 8 tiles wide at (labelX[r], labelY[r]); its tiles are taken from
 * the end of the sprite tile area, the second block below the first. A block is skipped when its
 * labelWidth and its labelGfx are both zero. A mapForm of 0 or 0xFF draws nothing. */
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
                {
                    oam =
                        draw_sprite(oam, col * 8 + menu->labelX[block], menu->labelY[block] + row * 8, 0, 0,
                                    0, (u16)(base + row * (menu->labelWidth[block] >> 3) + col), 0, 0, 0, 0);
                }
            }
        }
    }
    return oam;
}

/* The 42 page titles of one language. */
struct PauseMenuTexts
{
    u8 *text[42];
};

extern struct PauseMenuTexts *gPauseMenuTexts[];

/* One step of the screen's slider. State 1 moves it down to 0 (then state 2, result 1),
 * state 3 moves it up to 0x60 (past 0x5F: state 0, result 2). The speed grows by one per
 * step while the phase is 0, shrinks while it is 6; reaching 8 advances the phase. */
u32 pause_slider_step(struct PauseMenu *menu)
{
    u32 result = 0;
    struct BgLayer *slide = menu->layers;

    if (slide->state == 0)
        return 0;

    switch (slide->state)
    {
    case 1:
        if (slide->pos > 0)
        {
            if (slide->pos - menu->slideSpeed < 0)
                slide->pos = 0;
            else
                slide->pos -= menu->slideSpeed;
            if (menu->slidePhase == 0)
                menu->slideSpeed++;
            else if (menu->slidePhase == 6)
                menu->slideSpeed--;
            if (menu->slideSpeed <= 0)
                menu->slideSpeed = 1;
            else if (menu->slideSpeed == 8 && ++menu->slidePhase == 6)
                menu->slideSpeed = 7;
        }
        else
        {
            menu->slideSpeed = 0x80;
            menu->layers->state = 2;
            result = 1;
        }
        break;
    case 3:
        if (slide->pos <= 0x5F)
        {
            slide->pos += menu->slideSpeed;
            if (menu->layers->pos > 0x60)
                menu->layers->pos = 0x60;
            if (menu->slidePhase == 0)
                menu->slideSpeed++;
            else if (menu->slidePhase == 6)
                menu->slideSpeed--;
            if (menu->slideSpeed <= 0)
                menu->slideSpeed = 1;
            else if (menu->slideSpeed == 8 && ++menu->slidePhase == 6)
                menu->slideSpeed = 7;
        }
        else
        {
            menu->slideSpeed = 0x80;
            menu->layers->state = 0;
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
u32 pause_layer_step(struct PauseMenu *menu, struct BgLayer *layer, u8 bg)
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
        else if ((layer->target < 0 && layer->pos > layer->target) ||
                 (layer->target > 0 && layer->pos < layer->target))
        {
            layer->pos += layer->step;
            if ((layer->target < 0 && layer->pos < layer->target) ||
                (layer->target > 0 && layer->pos > layer->target))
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
            if (layer->pos == 0 && (*(disp = &menu->dispcnt) & (0x100 << bg)))
            {
                *disp -= 0x100 << bg;
                layer->state = 0;
                result = 1;
                break;
            }
        }
        else
        {
            disp = &menu->dispcnt;
            *disp |= 0x100 << bg;
            layer->on = 1;
        }
        (&REG_BUF_BG0CNT)[bg] = ((layer->charBase >> 11) << 8) | 2 | ((bank >> 14) << 2);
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
static inline void win0v_follow_layer(struct PauseMenu *menu)
{
    s32 pos = menu->layers[1].pos;
    u16 h = pos < 0 ? -pos : pos;

    if (pos <= 0)
        REG_BUF_WIN0V = h;
    else
        REG_BUF_WIN0V = ((0xA0 - h) << 8) | 0xA0;
}

/* Opens and closes the pages of the menu (PAUSE_SLIDE_...): slides the slider and the
 * BG1/BG2 layers in or out, opens the windows and sets up the background registers, then copies
 * the layers' scroll values and the screen's DISPCNT into the shadows. */
void pause_transition_step(struct PauseMenu *menu)
{
    u32 slide;

    switch (menu->page)
    {
    case PAUSE_PAGE_OVERVIEW:
        menu->layers[2].x = 0;
        menu->layers[2].pos = 0;
        menu->layers[1].x = 0;
        menu->layers[1].pos = 0;
        menu->layers[0].x = 0;
        menu->layers[0].pos = 0x60;
        REG_BUF_BG3CNT = PAUSE_BGCNT(menu->bgBase[0], 3);
        REG_BUF_BG2CNT = PAUSE_BGCNT(menu->bgBase[1], 2);
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(26);
        menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG2_ON);
        menu->transActive = 0;
        break;
    case PAUSE_SLIDE_ITEMS:
        menu->transTicks++;
        slide = pause_slider_step(menu);
        pause_layer_step(menu, &menu->layers[1], 2);
        pause_layer_step(menu, &menu->layers[2], 1);
        win0v_follow_layer(menu);
        switch (slide)
        {
        case 1:
            menu->page = PAUSE_PAGE_ITEMS;
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON);
            break;
        case 2:
            menu->page = PAUSE_PAGE_OVERVIEW;
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG2_ON);
            break;
        }
        break;
    case PAUSE_PAGE_ITEMS:
        menu->layers[2].x = 0;
        menu->layers[2].pos = 0;
        menu->layers[1].x = 0;
        menu->layers[1].pos = 0;
        menu->layers[0].x = 0;
        menu->layers[0].pos = 0;
        REG_BUF_BG3CNT = PAUSE_BGCNT(menu->bgBase[0], 3);
        REG_BUF_BG2CNT = PAUSE_BGCNT(menu->layers[1].charBase, 2);
        REG_BUF_BG1CNT = PAUSE_BGCNT(menu->layers[2].charBase, 2);
        menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON);
        menu->transActive = 0;
        break;
    case PAUSE_SLIDE_GEAR:
        menu->transTicks++;
        slide = pause_slider_step(menu);
        pause_layer_step(menu, &menu->layers[1], 2);
        pause_layer_step(menu, &menu->layers[2], 1);
        win0v_follow_layer(menu);
        switch (slide)
        {
        case 1:
            menu->page = PAUSE_PAGE_GEAR;
            REG_BUF_WIN0H = 0x849;
            REG_BUF_WIN0V = 0x1051;
            REG_BUF_WIN1H = 0x50;
            REG_BUF_WIN1V = 0x59;
            REG_BUF_WININ = 0xF19;
            REG_BUF_WINOUT = 0x1F1F;
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON |
                                          DISPCNT_WIN1_ON);
            set_irq_callback(2, pause_circle_window_vblank);
            REG_IME = 0;
            REG_BUF_DISPSTAT |= DISPSTAT_VBLANK_IRQ;
            REG_IE |= IRQ_VBLANK;
            REG_IF |= 1;
            REG_IME = 1;
            break;
        case 2:
            menu->page = PAUSE_PAGE_OVERVIEW;
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG2_ON);
            break;
        }
        break;
    case PAUSE_SLIDE_STATUS:
        menu->transTicks++;
        slide = pause_slider_step(menu);
        pause_layer_step(menu, &menu->layers[1], 2);
        pause_layer_step(menu, &menu->layers[2], 1);
        win0v_follow_layer(menu);
        switch (slide)
        {
        case 1:
            menu->page = PAUSE_PAGE_STATUS;
            REG_BUF_WIN0H = 0x849;
            REG_BUF_WIN0V = 0x1051;
            REG_BUF_WIN1H = 0x50;
            REG_BUF_WIN1V = 0x59;
            REG_BUF_WININ = 0xF19;
            REG_BUF_WINOUT = 0x1F1F;
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON |
                                          DISPCNT_WIN1_ON);
            set_irq_callback(2, pause_circle_window_vblank);
            REG_IME = 0;
            REG_BUF_DISPSTAT |= DISPSTAT_VBLANK_IRQ;
            REG_IE |= IRQ_VBLANK;
            REG_IF |= 1;
            REG_IME = 1;
            break;
        case 2:
            menu->page = PAUSE_PAGE_OVERVIEW;
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG2_ON);
            break;
        }
        break;
    case PAUSE_PAGE_GEAR:
    case PAUSE_PAGE_STATUS:
        menu->layers[2].x = 0;
        menu->layers[2].pos = 0;
        menu->layers[1].x = 0;
        menu->layers[1].pos = 0;
        menu->layers[0].x = 0;
        menu->layers[0].pos = 0;
        REG_BUF_BG3CNT = PAUSE_BGCNT(menu->bgBase[0], 3);
        REG_BUF_BG2CNT = PAUSE_BGCNT(menu->layers[1].charBase, 2);
        REG_BUF_BG1CNT = PAUSE_BGCNT(menu->layers[2].charBase, 2);
        menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON |
                                      DISPCNT_WIN1_ON);
        menu->transActive = 0;
        break;
    case PAUSE_SLIDE_MAP:
        menu->transTicks++;
        slide = pause_slider_step(menu);
        pause_layer_step(menu, &menu->layers[1], 2);
        pause_layer_step(menu, &menu->layers[2], 1);
        if (GAME_FLAG(FLAG_MAP_BG0))
            pause_layer_step(menu, &menu->layers[3], 0);
        win0v_follow_layer(menu);
        switch (slide)
        {
        case 1:
            menu->page = PAUSE_PAGE_MAP;
            if (GAME_FLAG(FLAG_MAP_BG0))
                menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON);
            else
                menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG1_ON | DISPCNT_BG2_ON);
            break;
        case 2:
            menu->page = PAUSE_PAGE_OVERVIEW;
            MEM_FILL(0, (void *)0x06008000, 0x7800);
            menu->redraw = 1;
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG2_ON);
            break;
        }
        break;
    case PAUSE_PAGE_MAP:
        menu->layers[2].x = 0;
        menu->layers[2].pos = 0;
        menu->layers[1].x = 0;
        menu->layers[1].pos = 0;
        menu->layers[0].x = 0;
        menu->layers[0].pos = 0;
        REG_BUF_BG3CNT = PAUSE_BGCNT(menu->bgBase[0], 3);
        REG_BUF_BG2CNT = PAUSE_BGCNT(menu->layers[1].charBase, 0xA);
        REG_BUF_BG1CNT = (((menu->layers[2].charBase >> 11) & 0x1F) << 8) | 0xA;
        if (GAME_FLAG(FLAG_MAP_BG0))
        {
            REG_BUF_BG0CNT = (((menu->layers[3].charBase >> 11) & 0x1F) << 8) | 0xA;
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON);
        }
        else
        {
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG1_ON | DISPCNT_BG2_ON);
        }
        menu->transActive = 0;
        break;
    }

    if (GAME_FLAG(FLAG_MAP_BG0))
    {
        REG_BUF_BG0HOFS = (u8)menu->layers[3].x;
        REG_BUF_BG0VOFS = (u8)menu->layers[3].pos;
    }
    REG_BUF_BG1HOFS = (u8)menu->layers[2].x;
    REG_BUF_BG1VOFS = (u8)menu->layers[2].pos;
    REG_BUF_BG2HOFS = (u8)menu->layers[1].x;
    REG_BUF_BG2VOFS = (u8)menu->layers[1].pos;
    REG_BUF_BG3HOFS = (u8)menu->layers[0].x;
    REG_BUF_BG3VOFS = (u8)menu->layers[0].pos;
    REG_BUF_DISPCNT = menu->dispcnt;
}

/* Row offset of the second status line: 0 when the flag is set, -6 otherwise. */
static inline s32 status_row_shift(u8 set)
{
    return set * 6 - 6;
}

/* Redraws a part of a menu screen per frame while redraw is set: 2 frees the text buffers of
 * the page, 3 allocates them and maps them into the tilemap, 1 draws the page's texts
 * into them (redrawStep counts the frames of that). Then queues the tilemap for VRAM. */
void pause_texts_redraw(struct PauseMenu *menu)
{
    struct Room *room = (struct Room *)menu->task.parent;

    switch (menu->page)
    {
    case PAUSE_PAGE_OVERVIEW:
    {
        u32 step = menu->redraw;

        if (step == 1)
        {
            struct PauseMenuTexts *texts = gPauseMenuTexts[gSys.lang];

            TEXT_CLEAR(menu->description, TEXT_AREA_DESCRIPTION);
            if (!GAME_FLAG(FLAG_MAP) && menu->row == menu->rowCount)
                draw_text(menu->description, 0x1B, 0, 6, texts->text[menu->row + step], step);
            else
                draw_text(menu->description, 0x1B, 0, 6, texts->text[menu->row], TEXT_NORMAL);
            TEXT_SHOW(menu, menu->description, TEXT_AREA_DESCRIPTION);
        }
        else if (step == 2)
        {
            TEXT_FREE(menu, menu->description, TEXT_AREA_DESCRIPTION)
            MEM_FILL(0, menu->textMap, 0x800);
        }
        else if (step == 3)
        {
            TEXT_ALLOC(menu, menu->description, TEXT_AREA_DESCRIPTION)
        }
        menu->redraw = 0;
        break;
    }
    case PAUSE_SLIDE_ITEMS:
        if (menu->redraw == 2)
        {
            TEXT_FREE(menu, menu->list, TEXT_AREA_ITEMS)
            TEXT_UNMAP(menu, TEXT_AREA_ITEMS);
        }
        else if (menu->redraw == 3)
        {
            TEXT_ALLOC(menu, menu->list, TEXT_AREA_ITEMS)
        }
        menu->redraw = 1;
        menu->redrawStep = 1;
        break;
    case PAUSE_PAGE_ITEMS:
    {
        u32 step = menu->redraw;

        if (step == 1)
        {
            s32 idx = (menu->itemPick[menu->itemList] & 0x7F) - menu->itemRow[menu->itemList];
            u8 y;
            s32 row;
            u8 *lang;

            if (idx < 0)
                idx = menu->itemCount[menu->itemList] + (menu->itemPick[menu->itemList] & 0x7F) -
                      menu->itemRow[menu->itemList];
            y = 6;
            if (menu->redrawStep == 1)
            {
                TEXT_CLEAR(menu->description, TEXT_AREA_DESCRIPTION);
                if (menu->itemList == PAUSE_ITEMS && menu->itemCount[0] != 0)
                    draw_text(
                        menu->description, 0x1B, 0, 6,
                        gItemTable[menu->items[menu->itemPick[menu->itemList] & 0x7F]].names[gSys.lang][1],
                        TEXT_NORMAL);
                else if (menu->itemList == PAUSE_KEY_ITEMS && menu->itemCount[1] != 0)
                    draw_text(menu->description, 0x1B, 0, y,
                              gKeyItemTable[menu->keyItems[menu->itemPick[menu->itemList] & 0x7F]]
                                  .names[gSys.lang][1],
                              TEXT_NORMAL);
                else if (menu->itemList == PAUSE_BEANS && menu->itemCount[2] != 0)
                    draw_text(
                        menu->description, 0x1B, 0, y,
                        gBeanTable[menu->beans[menu->itemPick[menu->itemList] & 0x7F]].names[gSys.lang][1],
                        TEXT_NORMAL);
                TEXT_SHOW(menu, menu->description, TEXT_AREA_DESCRIPTION);
            }
            if (menu->redrawStep == 1)
                TEXT_CLEAR(menu->list, TEXT_AREA_ITEMS);
            for (row = 0, lang = &gSysLang;
                 row < (menu->itemCount[menu->itemList] > 5 ? 6 : menu->itemCount[menu->itemList]); row++)
            {
                u16 savedHp = 0;
                s32 pal = TEXT_NORMAL;
                u8 ids[3] = { menu->items[idx], menu->keyItems[idx], menu->beans[idx] };

                if (menu->itemList == PAUSE_ITEMS)
                {
                    if ((menu->itemPick[menu->itemList] & 0x80) && menu->itemRow[menu->itemList] != row)
                        pal = TEXT_GREYED;
                    if (!room->together)
                    {
                        savedHp = gParty->bros[room->leader ^ 1].hp;
                        gParty->bros[room->leader ^ 1].hp = 0;
                    }
                    if (item_find_target(ids[menu->itemList]) == 0xFF)
                        pal = TEXT_GREYED;
                    if (gParty->bros[room->leader ^ 1].hp == 0)
                        gParty->bros[room->leader ^ 1].hp = savedHp;
                    if (!(gItemTable[ids[menu->itemList]].flags & 1))
                        pal = TEXT_GREYED;
                }
                if (menu->itemList == PAUSE_ITEMS)
                {
                    if (menu->redrawStep == 1)
                        draw_text_number(menu->list, 0x12, 0x90, row * 11, gParty->items[ids[menu->itemList]],
                                         pal, 1, NULL);
                    if (menu->redrawStep == 2)
                        draw_text(menu->list, 0x12, 0x20, row * 11,
                                  gItemTable[ids[menu->itemList]].names[*lang][0], pal);
                }
                else if (menu->itemList == PAUSE_KEY_ITEMS)
                {
                    if (menu->redrawStep == 2)
                        draw_text(menu->list, 0x12, 0x20, row * 11,
                                  gKeyItemTable[ids[menu->itemList]].names[*lang][0], pal);
                }
                else if (menu->itemList == PAUSE_BEANS)
                {
                    if (menu->redrawStep == 1)
                        draw_text_number(menu->list, 0x12, 0x90, row * 11, gParty->beans[ids[menu->itemList]],
                                         pal, 1, NULL);
                    if (menu->redrawStep == 2)
                        draw_text(menu->list, 0x12, 0x20, row * 11,
                                  gBeanTable[ids[menu->itemList]].names[*lang][0], pal);
                }
                idx++;
                if (idx >= menu->itemCount[menu->itemList])
                    idx = 0;
            }
            if (menu->redrawStep == 2)
                TEXT_SHOW(menu, menu->list, TEXT_AREA_ITEMS);
        }
        else if (step == 2)
        {
            TEXT_FREE(menu, menu->description, TEXT_AREA_DESCRIPTION)
            TEXT_FREE(menu, menu->list, TEXT_AREA_ITEMS)
            MEM_FILL(0, menu->textMap, 0x800);
        }
        else if (step == 3)
        {
            TEXT_ALLOC(menu, menu->description, TEXT_AREA_DESCRIPTION)
            TEXT_ALLOC(menu, menu->list, TEXT_AREA_ITEMS)
        }
        if (menu->redrawStep == 0 || menu->redrawStep == 2)
        {
            menu->redraw = 0;
            menu->redrawStep = 0;
        }
        else
        {
            menu->redrawStep++;
        }
        break;
    }
    case PAUSE_SLIDE_GEAR:
    {
        u8 step = menu->redraw;

        if (step == 2)
        {
            TEXT_FREE(menu, menu->list, TEXT_AREA_GEAR)
            TEXT_UNMAP(menu, TEXT_AREA_GEAR);
            TEXT_FREE(menu, menu->effects, TEXT_AREA_GEAR_EFFECTS)
            TEXT_UNMAP(menu, TEXT_AREA_GEAR_EFFECTS);
        }
        else if (step == 3)
        {
            TEXT_ALLOC(menu, menu->list, TEXT_AREA_GEAR)
            TEXT_ALLOC(menu, menu->effects, TEXT_AREA_GEAR_EFFECTS)
        }
        menu->redraw = 1;
        menu->redrawStep = 1;
        break;
    }
    case PAUSE_PAGE_GEAR:
    {
        u32 step = menu->redraw;

        if (step == 1)
        {
            u8 worn[3] = { gParty->bros[menu->gearBro].gear[WORN_PANTS],
                           gParty->bros[menu->gearBro].gear[WORN_BADGE],
                           gParty->bros[menu->gearBro].gear[WORN_ACCESSORY] };
            u8 wornOther[3] = { gParty->bros[menu->gearBro ^ 1].gear[WORN_PANTS],
                                gParty->bros[menu->gearBro ^ 1].gear[WORN_BADGE],
                                gParty->bros[menu->gearBro ^ 1].gear[WORN_ACCESSORY] };
            u8 *counts[3] = { gParty->pantsCount, gParty->badgeCount, gParty->accessoryCount };
            u8 icons[3] = { gPantsTable[gParty->bros[menu->gearBro].gear[WORN_PANTS]].stat2,
                            gBadgeTable[gParty->bros[menu->gearBro].gear[WORN_BADGE]].stat2,
                            gAccessoryTable[gParty->bros[menu->gearBro].gear[WORN_ACCESSORY]].stat };
            u8 *names[3] = {
                gPantsTable[gParty->bros[menu->gearBro].gear[WORN_PANTS]].names[gSysLang][0],
                gBadgeTable[gParty->bros[menu->gearBro].gear[WORN_BADGE]].names[gSysLang][0],
                gAccessoryTable[gParty->bros[menu->gearBro].gear[WORN_ACCESSORY]].names[gSysLang][0]
            };
            u8 *descs[3] = {
                gPantsTable[gParty->bros[menu->gearBro].gear[WORN_PANTS]].names[gSysLang][1],
                gBadgeTable[gParty->bros[menu->gearBro].gear[WORN_BADGE]].names[gSysLang][1],
                gAccessoryTable[gParty->bros[menu->gearBro].gear[WORN_ACCESSORY]].names[gSysLang][1]
            };
            u8 *lists[3]; /* owned item ids of each gear page, indexed by gearMode & 0x7F */

            lists[0] = menu->pants;
            lists[1] = menu->badges;
            lists[2] = menu->accessories;
            if (menu->redrawStep == 2)
            {
                TEXT_CLEAR(menu->description, TEXT_AREA_DESCRIPTION);
                if (menu->gearList & GEAR_LIST_OPEN)
                {
                    if (GEAR_LIST(menu) == GEAR_PANTS)
                    {
                        const struct GearRow *e = &gPantsTable[lists[GEAR_LIST(menu)][menu->gearCursor]];

                        if ((e->wearers >> menu->gearBro) & 1)
                            draw_text(menu->description, 0x1B, 0, 6, e->names[gSysLang][1], TEXT_NORMAL);
                    }
                    else if (GEAR_LIST(menu) == GEAR_BADGES)
                    {
                        draw_text(menu->description, 0x1B, 0, 6,
                                  gBadgeTable[lists[GEAR_LIST(menu)][menu->gearCursor]].names[gSysLang][1],
                                  TEXT_NORMAL);
                    }
                    else if (GEAR_LIST(menu) == GEAR_ACCESSORIES)
                    {
                        draw_text(
                            menu->description, 0x1B, 0, 6,
                            gAccessoryTable[lists[GEAR_LIST(menu)][menu->gearCursor]].names[gSysLang][1],
                            TEXT_NORMAL);
                    }
                }
                else if (!(worn[menu->gearList] & 0x80))
                {
                    draw_text(menu->description, 0x1B, 0, 6, descs[menu->gearList], TEXT_NORMAL);
                }
                TEXT_SHOW(menu, menu->description, TEXT_AREA_DESCRIPTION);
            }
            if (menu->redrawStep == 1)
            {
                TEXT_CLEAR(menu->list, TEXT_AREA_GEAR);
                if (menu->gearList & GEAR_LIST_OPEN)
                {
                    s32 idx;
                    s32 row;
                    u8 *lang;
                    u8 id;

                    if (menu->gearCursor + menu->gearScroll < menu->gearCount[GEAR_LIST(menu)])
                        idx = menu->gearCursor + menu->gearScroll;
                    else
                        idx = menu->gearScroll - (menu->gearCount[GEAR_LIST(menu)] - menu->gearCursor);
                    if (!(worn[GEAR_LIST(menu)] & 0x80))
                        draw_text(menu->list, 0x11, 0x20, 7, names[GEAR_LIST(menu)], TEXT_ON_BOX);
                    for (row = 0, lang = &gSysLang;
                         row < (menu->gearCount[GEAR_LIST(menu)] > 5 ? 6 : menu->gearCount[GEAR_LIST(menu)]);
                         row++)
                    {
                        s32 pal = TEXT_NORMAL;

                        if (GEAR_LIST(menu) == GEAR_PANTS)
                            id = menu->pants[idx];
                        else if (GEAR_LIST(menu) == GEAR_BADGES)
                            id = menu->badges[idx];
                        else if (GEAR_LIST(menu) == GEAR_ACCESSORIES)
                            id = menu->accessories[idx];
                        if (!room->together && room->leader != menu->gearBro)
                            pal = TEXT_GREYED;
                        if (counts[GEAR_LIST(menu)][id] == 1 && wornOther[GEAR_LIST(menu)] == id)
                            pal = TEXT_GREYED;
                        if (GEAR_LIST(menu) == GEAR_PANTS)
                        {
                            if (!((gPantsTable[id].wearers >> menu->gearBro) & 1))
                                pal = TEXT_GREYED;
                            draw_text_number(menu->list, 0x11, 0x80, row * 11 + 0x18, gParty->pantsCount[id],
                                             pal, 1, NULL);
                            draw_text(menu->list, 0x11, 0x18, row * 11 + 0x18,
                                      gPantsTable[id].names[*lang][0], pal);
                        }
                        else if (GEAR_LIST(menu) == GEAR_BADGES)
                        {
                            draw_text_number(menu->list, 0x11, 0x80, row * 11 + 0x18, gParty->badgeCount[id],
                                             pal, 1, NULL);
                            draw_text(menu->list, 0x11, 0x18, row * 11 + 0x18,
                                      gBadgeTable[id].names[*lang][0], pal);
                        }
                        else if (GEAR_LIST(menu) == GEAR_ACCESSORIES)
                        {
                            draw_text(menu->list, 0x11, 0x18, row * 11 + 0x18,
                                      gAccessoryTable[id].names[*lang][0], pal);
                        }
                        idx--;
                        if (idx < 0)
                            idx = menu->gearCount[GEAR_LIST(menu)] - 1;
                    }
                }
                else
                {
                    if (!(gParty->bros[menu->gearBro].gear[WORN_PANTS] & 0x80))
                        draw_text(
                            menu->list, 0x11, 0x20,
                            0x27 - GAME_FLAG(FLAG_BADGES) * 16 - GAME_FLAG(FLAG_ACCESSORIES) * 8,
                            gPantsTable[gParty->bros[menu->gearBro].gear[WORN_PANTS]].names[gSys.lang][0],
                            TEXT_ON_BOX);
                    if (GAME_FLAG(FLAG_BADGES) && !(gParty->bros[menu->gearBro].gear[WORN_BADGE] & 0x80))
                        draw_text(
                            menu->list, 0x11, 0x20, 0x37 - GAME_FLAG(FLAG_ACCESSORIES) * 16,
                            gBadgeTable[gParty->bros[menu->gearBro].gear[WORN_BADGE]].names[gSys.lang][0],
                            TEXT_ON_BOX);
                    if (GAME_FLAG(FLAG_ACCESSORIES) &&
                        !(gParty->bros[menu->gearBro].gear[WORN_ACCESSORY] & 0x80))
                        draw_text(menu->list, 0x11, 0x20, 0x3F,
                                  gAccessoryTable[gParty->bros[menu->gearBro].gear[WORN_ACCESSORY]]
                                      .names[gSys.lang][0],
                                  TEXT_ON_BOX);
                }
                TEXT_SHOW(menu, menu->list, TEXT_AREA_GEAR);
            }
            if (menu->redrawStep == 2)
            {
                TEXT_CLEAR(menu->effects, TEXT_AREA_GEAR_EFFECTS);
                if (menu->gearList & GEAR_LIST_OPEN)
                {
                    u8 icon = 0xFF;

                    if (GEAR_LIST(menu) == GEAR_PANTS)
                    {
                        if ((gPantsTable[lists[GEAR_LIST(menu)][menu->gearCursor]].wearers >> menu->gearBro) &
                            1)
                            icon = gPantsTable[lists[GEAR_LIST(menu)][menu->gearCursor]].stat2;
                    }
                    else if (GEAR_LIST(menu) == GEAR_BADGES)
                    {
                        icon = gBadgeTable[lists[GEAR_LIST(menu)][menu->gearCursor]].stat2;
                    }
                    else if (GEAR_LIST(menu) == GEAR_ACCESSORIES)
                    {
                        icon = gAccessoryTable[lists[GEAR_LIST(menu)][menu->gearCursor]].stat;
                    }
                    if (icon <= 0x63)
                    {
                        u8 x = gGearEffectTexts[icon].icon ? 0x80 : 0x6B;

                        if (icon != icons[GEAR_LIST(menu)])
                            draw_text(menu->effects, 0x1A, x, 2, gGearEffectTexts[icon].names[gSys.lang][0],
                                      TEXT_ON_BOX);
                    }
                }
                if (worn[GEAR_LIST(menu)] != 0xFF && icons[GEAR_LIST(menu)] <= 0x63)
                {
                    u8 x = gGearEffectTexts[icons[GEAR_LIST(menu)]].icon ? 0x18 : 3;

                    draw_text(menu->effects, 0x1A, x, 2,
                              gGearEffectTexts[icons[GEAR_LIST(menu)]].names[gSys.lang][0], TEXT_ON_BOX);
                }
                TEXT_SHOW(menu, menu->effects, TEXT_AREA_GEAR_EFFECTS);
            }
        }
        else if (step == 2)
        {
            TEXT_FREE(menu, menu->description, TEXT_AREA_DESCRIPTION)
            TEXT_FREE(menu, menu->list, TEXT_AREA_GEAR)
            TEXT_FREE(menu, menu->effects, TEXT_AREA_GEAR_EFFECTS)
            MEM_FILL(0, menu->textMap, 0x800);
        }
        else if (step == 3)
        {
            TEXT_ALLOC(menu, menu->description, TEXT_AREA_DESCRIPTION)
            TEXT_ALLOC(menu, menu->list, TEXT_AREA_GEAR)
            TEXT_ALLOC(menu, menu->effects, TEXT_AREA_GEAR_EFFECTS)
        }
        if (menu->redrawStep == 0 || menu->redrawStep == 2)
        {
            menu->redraw = 0;
            menu->redrawStep = 0;
        }
        else
        {
            menu->redrawStep++;
        }
        break;
    }
    case PAUSE_SLIDE_STATUS:
        if (menu->redraw == 2)
        {
            TEXT_FREE(menu, menu->list, TEXT_AREA_STATUS_GEAR)
            TEXT_UNMAP(menu, TEXT_AREA_STATUS_GEAR);
        }
        else if (menu->redraw == 3)
        {
            TEXT_ALLOC(menu, menu->list, TEXT_AREA_STATUS_GEAR)
        }
        menu->redraw = 1;
        break;
    case PAUSE_PAGE_STATUS:
    {
        u32 step = menu->redraw;

        if (step == 1)
        {
            TEXT_CLEAR(menu->description, TEXT_AREA_DESCRIPTION);
            TEXT_SHOW(menu, menu->description, TEXT_AREA_DESCRIPTION);
            TEXT_CLEAR(menu->list, TEXT_AREA_STATUS_GEAR);
            if (gParty->bros[menu->statusBro].gear[WORN_PANTS] != GEAR_NONE)
                draw_text(menu->list, 0xF, 0x10,
                          0x12 - GAME_FLAG(FLAG_BADGES) * 5 - GAME_FLAG(FLAG_ACCESSORIES) * 6,
                          gPantsTable[gParty->bros[menu->statusBro].gear[WORN_PANTS]].names[gSys.lang][0],
                          TEXT_ON_BOX);
            if (gParty->bros[menu->statusBro].gear[WORN_BADGE] != GEAR_NONE)
                draw_text(menu->list, 0xF, 0x10, 0x12 - status_row_shift(GAME_FLAG(FLAG_ACCESSORIES)),
                          gBadgeTable[gParty->bros[menu->statusBro].gear[WORN_BADGE]].names[gSys.lang][0],
                          TEXT_ON_BOX);
            if (gParty->bros[menu->statusBro].gear[WORN_ACCESSORY] != GEAR_NONE)
                draw_text(
                    menu->list, 0xF, 0x10, 0x1D,
                    gAccessoryTable[gParty->bros[menu->statusBro].gear[WORN_ACCESSORY]].names[gSys.lang][0],
                    TEXT_ON_BOX);
            TEXT_SHOW(menu, menu->list, TEXT_AREA_STATUS_GEAR);
        }
        else if (step == 2)
        {
            TEXT_FREE(menu, menu->description, TEXT_AREA_DESCRIPTION)
            TEXT_FREE(menu, menu->list, TEXT_AREA_STATUS_GEAR)
            MEM_FILL(0, menu->textMap, 0x800);
        }
        else if (step == 3)
        {
            TEXT_ALLOC(menu, menu->description, TEXT_AREA_DESCRIPTION)
            TEXT_ALLOC(menu, menu->list, TEXT_AREA_STATUS_GEAR)
        }
        menu->redraw = 0;
        break;
    }
    }
    dma_copy_or_queue(menu->textMap, (void *)0x0600D000, 0x800, 0x20, 2);
}
