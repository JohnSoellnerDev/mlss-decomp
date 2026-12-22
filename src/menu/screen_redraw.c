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
u16 *pause_gear_draw(struct PauseMenu *obj, u16 *oam)
{
    /* the member's worn gear of each kind */
    u8 sel[3] = { gParty->bros[obj->gearBro].gear[WORN_PANTS], gParty->bros[obj->gearBro].gear[WORN_BADGE],
                  gParty->bros[obj->gearBro].gear[WORN_ACCESSORY] };
    u8 *lists[3] = { obj->pants, obj->badges, obj->accessories };
    u8 statA;
    u8 statB;
    s32 row;
    u16 rowTile;
    u16 iconTile;
    s32 slot;
    s32 mark;
    s32 i;

    if (obj->gearSwap == 1)
    {
        /* kinds 3 and up leave the tile unset */
        if (GEAR_LIST(obj) == GEAR_PANTS)
            iconTile = 0x1DA + gPantsTable[obj->pants[obj->gearCursor]].wearers;
        else if (GEAR_LIST(obj) == GEAR_BADGES)
            iconTile = 0x1DA;
        else if (GEAR_LIST(obj) == GEAR_ACCESSORIES)
            iconTile = 0x1DE;
        oam = draw_sprite(oam, obj->iconX >> 8, obj->iconY >> 8, 0, 0, 0, iconTile, 2, 2, 0, 0);
    }

    switch
        GEAR_LIST(obj)
        {
        case 0:
            if (gParty->bros[obj->gearBro].gear[WORN_PANTS] == GEAR_NONE)
            {
                statA = 0xFF;
                statB = 0xFF;
            }
            else
            {
                statA = gPantsTable[gParty->bros[obj->gearBro].gear[WORN_PANTS]].stat1;
                statB = gPantsTable[gParty->bros[obj->gearBro].gear[WORN_PANTS]].stat2;
            }
            break;
        case 1:
            if (gParty->bros[obj->gearBro].gear[WORN_BADGE] == GEAR_NONE)
            {
                statA = 0xFF;
                statB = 0xFF;
            }
            else
            {
                statA = gBadgeTable[gParty->bros[obj->gearBro].gear[WORN_BADGE]].stat1;
                statB = gBadgeTable[gParty->bros[obj->gearBro].gear[WORN_BADGE]].stat2;
            }
            break;
        case 2:
            statA = 0xFF;
            if (gParty->bros[obj->gearBro].gear[WORN_ACCESSORY] == GEAR_NONE)
                statB = 0xFF;
            else
                statB = gAccessoryTable[gParty->bros[obj->gearBro].gear[WORN_ACCESSORY]].stat;
            break;
        }

    if (obj->gearList & GEAR_LIST_OPEN)
    {
        oam = draw_sprite(oam, 0x60, 0, 0, 2, 2, (u16)(GEAR_LIST(obj) * 8 + 0x260), 2, 2, 0, 0);
    }
    else
    {
        /* raised by 8 with flag 0x222 and by 16 more with flag 0x220 */
        oam = draw_sprite(oam, 0x60, 0x20 - GAME_FLAG(FLAG_BADGES) * 16 - GAME_FLAG(FLAG_ACCESSORIES) * 8, 0,
                          2, 2, 0x260, 2, 2, 0, 0);
        if (GAME_FLAG(FLAG_BADGES))
            oam = draw_sprite(oam, 0x60, 0x30 - GAME_FLAG(FLAG_ACCESSORIES) * 16, 0, 2, 2, 0x268, 2, 2, 0, 0);
        if (GAME_FLAG(FLAG_ACCESSORIES))
            oam = draw_sprite(oam, 0x60, 0x38, 0, 2, 2, 0x270, 2, 2, 0, 0);
    }

    if (obj->gearList & GEAR_LIST_OPEN)
    {
        if (obj->gearCursor + obj->gearScroll < obj->gearCount[GEAR_LIST(obj)])
            slot = obj->gearCursor + obj->gearScroll;
        else
            slot = obj->gearScroll - (obj->gearCount[GEAR_LIST(obj)] - obj->gearCursor);
        if (obj->gearCount[GEAR_LIST(obj)] > 6)
        {
            for (i = 0; i < 2; i++)
                oam = draw_sprite(oam, 0x98, 0xF + i * 0x4A, 0, 0, 0, 0x67, 0, 2, 0, i);
        }
        for (row = 0; row < (obj->gearCount[GEAR_LIST(obj)] > 5 ? 6 : obj->gearCount[GEAR_LIST(obj)]); row++)
        {
            /* 1: Mario wears it, 2: Luigi, 3: both */
            mark = 0;
            if (GEAR_LIST(obj) == GEAR_PANTS)
            {
                rowTile = 0x1DA + gPantsTable[obj->pants[slot]].wearers;
                if (obj->pants[slot] == gParty->bros[0].gear[WORN_PANTS] &&
                    obj->pants[slot] == gParty->bros[1].gear[WORN_PANTS])
                    mark = 3;
                else if (obj->pants[slot] == gParty->bros[0].gear[WORN_PANTS])
                    mark = 1;
                else if (obj->pants[slot] == gParty->bros[1].gear[WORN_PANTS])
                    mark = 2;
            }
            else if (GEAR_LIST(obj) == GEAR_BADGES)
            {
                rowTile = 0x1DA;
                if (obj->badges[slot] == gParty->bros[0].gear[WORN_BADGE] &&
                    obj->badges[slot] == gParty->bros[1].gear[WORN_BADGE])
                    mark = 3;
                else if (obj->badges[slot] == gParty->bros[0].gear[WORN_BADGE])
                    mark = 1;
                else if (obj->badges[slot] == gParty->bros[1].gear[WORN_BADGE])
                    mark = 2;
            }
            else if (GEAR_LIST(obj) == GEAR_ACCESSORIES)
            {
                rowTile = 0x1DE;
                if (obj->accessories[slot] == gParty->bros[0].gear[WORN_ACCESSORY] &&
                    obj->accessories[slot] == gParty->bros[1].gear[WORN_ACCESSORY])
                    mark = 3;
                else if (obj->accessories[slot] == gParty->bros[0].gear[WORN_ACCESSORY])
                    mark = 1;
                else if (obj->accessories[slot] == gParty->bros[1].gear[WORN_ACCESSORY])
                    mark = 2;
            }
            oam = draw_sprite(oam, 0x64, row * 11 + 0x18, 0, 0, 0, rowTile, 2, 2, 0, 0);
            if (mark == 3)
            {
                slot--;
                /* Mario's marker at x 0x56, Luigi's at 0x5C */
                for (i = 0; i < 2; i++)
                    oam = draw_sprite(oam, 0x56 + i * 6, row * 11 + 0x18, 0, 0, 0, 0xF0 + i, 2, 2, 0, 0);
            }
            else
            {
                slot--;
                if (mark != 0)
                    oam = draw_sprite(oam, 0x5C, row * 11 + 0x18, 0, 0, 0, mark + 0xEF, 2, 2, 0, 0);
            }
            if (slot < 0)
                slot = obj->gearCount[GEAR_LIST(obj)] - 1;
        }

        if (GEAR_LIST(obj) == GEAR_PANTS)
        {
            oam = draw_sprite(oam, 8, 0x64, 0, 1, 2, 0xC0, 2, 2, 0, 0);
            oam = draw_sprite(oam, 0x70, 0x64, 0, 1, 2, 0xD8, 2, 2, 0, 0);
            oam = draw_number_sprites(9, gParty->bros[obj->gearBro].maxHp, oam, 0x28, 0x64, 3, -1, -1);
            oam = draw_number_sprites(9, gParty->bros[obj->gearBro].def, oam, 0x90, 0x64, 3, -1, -1);
            oam = draw_pants_stats(oam, obj->gearBro, sel[GEAR_LIST(obj)],
                                   lists[GEAR_LIST(obj)][obj->gearCursor], 0);
        }
        else if (GEAR_LIST(obj) == GEAR_BADGES)
        {
            oam = draw_sprite(oam, 8, 0x64, 0, 1, 2, 0xC8, 2, 2, 0, 0);
            oam = draw_sprite(oam, 0x70, 0x64, 0, 1, 2, 0xD0, 2, 2, 0, 0);
            oam = draw_number_sprites(9, gParty->bros[obj->gearBro].maxBp, oam, 0x28, 0x64, 3, -1, -1);
            oam = draw_number_sprites(9, gParty->bros[obj->gearBro].pow, oam, 0x90, 0x64, 3, -1, -1);
            oam = draw_badge_stats(oam, obj->gearBro, sel[GEAR_LIST(obj)],
                                   lists[GEAR_LIST(obj)][obj->gearCursor], 0);
        }
        else if (sel[GEAR_LIST(obj)] != 0xFF)
        {
            oam = draw_gear_effects(oam, gAccessoryTable[sel[GEAR_LIST(obj)]].stat,
                                    gAccessoryTable[lists[GEAR_LIST(obj)][obj->gearCursor]].stat);
        }
    }
    else
    {
        if (obj->gearList == 0)
        {
            oam = draw_sprite(oam, 8, 0x64, 0, 1, 2, 0xC0, 2, 2, 0, 0);
            oam = draw_sprite(oam, 0x70, 0x64, 0, 1, 2, 0xD8, 2, 2, 0, 0);
            oam = draw_number_sprites(9, gParty->bros[obj->gearBro].maxHpBase, oam, 0x28, 0x64, 3, -1, -1);
            oam = draw_number_sprites(9, gParty->bros[obj->gearBro].defBase, oam, 0x90, 0x64, 3, -1, -1);
        }
        else if (obj->gearList == 1)
        {
            oam = draw_sprite(oam, 8, 0x64, 0, 1, 2, 0xC8, 2, 2, 0, 0);
            oam = draw_sprite(oam, 0x70, 0x64, 0, 1, 2, 0xD0, 2, 2, 0, 0);
            oam = draw_number_sprites(9, gParty->bros[obj->gearBro].maxBpBase, oam, 0x28, 0x64, 3, -1, -1);
            oam = draw_number_sprites(9, gParty->bros[obj->gearBro].powBase, oam, 0x90, 0x64, 3, -1, -1);
        }
        if (statA > 0x63 && statA != 0xFF)
            oam = draw_raised_stat(oam, obj->gearBro, statA);
        if (statB > 0x63 && statB != 0xFF)
            oam = draw_raised_stat(oam, obj->gearBro, statB);
    }
    return oam;
}

/* Draws the status page of the party member screen->member: the frames of the page tabs (the
 * second and third depend on story flags), the level, HP, BP and the four stats with their labels,
 * the experience and the experience still needed for the next level (a sign at level 99), and the
 * icons of the worn gear. */
u16 *pause_status_draw(struct PauseMenu *screen, u16 *oam)
{
    oam = draw_sprite(oam, 0x10, 0x80, 0, 0, 2, 0x1E0, 2, 5, 0, 0);
    oam = draw_sprite(oam, 0x18, 0x8D, 0, 0, 1, 0x68, 2, 5, 0, 0);
    if (GAME_FLAG(FLAG_HAMMERS))
    {
        u8 palette = GAME_FLAG(FLAG_SUPER_HAMMERS) + (u8)(GAME_FLAG(FLAG_ULTRA_HAMMERS) + 5);

        oam = draw_sprite(oam, 0x30, 0x80, 0, 0, 2, 0x1F0, 2, palette, 0, 0);
        oam = draw_sprite(oam, 0x38, 0x8D, 0, 0, 1, 0x68, 2, 5, 0, 0);
    }
    if (GAME_FLAG(0x208 + screen->statusBro))
    {
        oam = draw_sprite(oam, 0x50, 0x80, 0, 0, 2, (u16)(screen->statusBro * 16 + 0x200), 2, 5, 0, 0);
        oam = draw_sprite(oam, 0x58, 0x8D, 0, 0, 1, 0x68, 2, 5, 0, 0);
    }
    oam = draw_number_sprites(8, gParty->bros[screen->statusBro].level, oam, 0x90, 0x18, 2, -1, -1);
    oam = draw_number_sprites(8, gParty->bros[screen->statusBro].hp, oam, 0x68, 0x28, 3, -1, -1);
    oam = draw_number_sprites(8, gParty->bros[screen->statusBro].maxHp, oam, 0x88, 0x2C, 3, -1, -1);
    oam = draw_sprite(oam, 0x80, 0x32, 0, 0, 0, 0x49, 1, 0, 0, 0);
    oam = draw_sprite(oam, 0x48, 0x28, 0, 1, 2, 0xC0, 2, 2, 0, 0);
    oam = draw_number_sprites(8, gParty->bros[screen->statusBro].bp, oam, 0x68, 0x40, 3, -1, -1);
    oam = draw_number_sprites(8, gParty->bros[screen->statusBro].maxBp, oam, 0x88, 0x44, 3, -1, -1);
    oam = draw_sprite(oam, 0x80, 0x4A, 0, 0, 0, 0x49, 1, 0, 0, 0);
    oam = draw_sprite(oam, 0x48, 0x40, 0, 1, 2, 0xC8, 2, 2, 0, 0);
    oam = draw_number_sprites(8, gParty->bros[screen->statusBro].pow, oam, 0xC8, 0x18, 3, -1, -1);
    oam = draw_sprite(oam, 0xA8, 0x18, 0, 1, 2, 0xD0, 2, 2, 0, 0);
    oam = draw_number_sprites(8, gParty->bros[screen->statusBro].def, oam, 0xC8, 0x28, 3, -1, -1);
    oam = draw_sprite(oam, 0xA8, 0x28, 0, 1, 2, 0xD8, 2, 2, 0, 0);
    oam = draw_number_sprites(8, gParty->bros[screen->statusBro].speed, oam, 0xC8, 0x38, 3, -1, -1);
    oam = draw_sprite(oam, 0xA8, 0x38, 0, 1, 2, 0xE0, 2, 2, 0, 0);
    oam = draw_number_sprites(8, gParty->bros[screen->statusBro].stache, oam, 0xC8, 0x48, 3, -1, -1);
    oam = draw_sprite(oam, 0xA8, 0x48, 0, 1, 2, 0xE8, 2, 2, 0, 0);
    oam = draw_number_sprites(0x10, gParty->bros[screen->statusBro].exp, oam, 0xB0, 0x68, 6, -1, -1);
    if (gParty->bros[screen->statusBro].level == 99)
    {
        oam = draw_sprite(oam, 0xD8, 0x8A, 0, 0, 0, 0x4D, 2, 0, 0, 0);
    }
    else
    {
        oam = draw_number_sprites(
            0x10,
            gLevelExpTable[screen->statusBro][gParty->bros[screen->statusBro].level - 1].exp -
                gParty->bros[screen->statusBro].exp,
            oam, 0xB0, 0x80, 6, -1, -1);
    }
    if (gParty->bros[screen->statusBro].gear[WORN_PANTS] != GEAR_NONE)
    {
        /* raised by 6 with flag 0x222 and by 5 more with flag 0x220 */
        s32 y = 0x6C - GAME_FLAG(FLAG_BADGES) * 5 - GAME_FLAG(FLAG_ACCESSORIES) * 6;

        oam = draw_sprite(
            oam, 0xD, y, 0, 0, 0,
            (u16)(0x1DA + gPantsTable[gParty->bros[screen->statusBro].gear[WORN_PANTS]].wearers), 2, 2, 0, 0);
    }
    if (gParty->bros[screen->statusBro].gear[WORN_BADGE] != GEAR_NONE)
    {
        u8 f222 = GAME_FLAG(FLAG_ACCESSORIES);
        s32 y = 0x72 - f222 * 6;

        oam = draw_sprite(oam, 0xD, y, 0, 0, 0, 0x1DA, 2, 2, 0, 0);
    }
    if (gParty->bros[screen->statusBro].gear[WORN_ACCESSORY] != GEAR_NONE)
        oam = draw_sprite(oam, 0xD, 0x77, 0, 0, 0, 0x1DE, 2, 2, 0, 0);
    return oam;
}

/* Draws up to two blocks of 8x8 sprites, two rows high, for the window object. Block r is
 * labelWidth[r] / 8 tiles wide at (labelX[r], labelY[r]); its tiles are taken from
 * the end of the sprite tile area, the second block below the first. A block is skipped when its
 * labelWidth and its labelGfx are both zero. A mapForm of 0 or 0xFF draws nothing. */
u16 *pause_map_draw_labels(struct PauseMenu *obj, u16 *oam)
{
    s32 block;
    s32 row;
    s32 col;
    u16 base;

    if (obj->mapForm != 0 && obj->mapForm != 0xFF)
    {
        for (block = 0; block < 2; block++)
        {
            if (obj->labelWidth[block] == 0 && obj->labelGfx[block] == NULL)
                continue;
            base = block != 0 ? 0x400 - (obj->labelWidth[0] >> 3) * 2 - (obj->labelWidth[1] >> 3) * 2
                              : 0x400 - (obj->labelWidth[0] >> 3) * 2;
            for (row = 0; row < 2; row++)
            {
                for (col = 0; col < obj->labelWidth[block] >> 3; col++)
                {
                    oam = draw_sprite(oam, col * 8 + obj->labelX[block], obj->labelY[block] + row * 8, 0, 0,
                                      0, (u16)(base + row * (obj->labelWidth[block] >> 3) + col), 0, 0, 0, 0);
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
u32 pause_slider_step(struct PauseMenu *obj)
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
u32 pause_layer_step(struct PauseMenu *screen, struct BgLayer *layer, u8 bg)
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
static inline void win0v_follow_layer(struct PauseMenu *obj)
{
    s32 pos = obj->layers[1].pos;
    u16 h = pos < 0 ? -pos : pos;

    if (pos <= 0)
        REG_BUF_WIN0V = h;
    else
        REG_BUF_WIN0V = ((0xA0 - h) << 8) | 0xA0;
}

/* Opens and closes the pages of the menu (PAUSE_SLIDE_...): slides the slider and the
 * BG1/BG2 layers in or out, opens the windows and sets up the background registers, then copies
 * the layers' scroll values and the screen's DISPCNT into the shadows. */
void pause_transition_step(struct PauseMenu *obj)
{
    u32 slide;

    switch (obj->page)
    {
    case PAUSE_PAGE_OVERVIEW:
        obj->layers[2].x = 0;
        obj->layers[2].pos = 0;
        obj->layers[1].x = 0;
        obj->layers[1].pos = 0;
        obj->layers[0].x = 0;
        obj->layers[0].pos = 0x60;
        REG_BUF_BG3CNT = PAUSE_BGCNT(obj->bgBase[0], 3);
        REG_BUF_BG2CNT = PAUSE_BGCNT(obj->bgBase[1], 2);
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(26);
        obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG2_ON);
        obj->transActive = 0;
        break;
    case PAUSE_SLIDE_ITEMS:
        obj->transTicks++;
        slide = pause_slider_step(obj);
        pause_layer_step(obj, &obj->layers[1], 2);
        pause_layer_step(obj, &obj->layers[2], 1);
        win0v_follow_layer(obj);
        switch (slide)
        {
        case 1:
            obj->page = PAUSE_PAGE_ITEMS;
            obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON);
            break;
        case 2:
            obj->page = PAUSE_PAGE_OVERVIEW;
            obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG2_ON);
            break;
        }
        break;
    case PAUSE_PAGE_ITEMS:
        obj->layers[2].x = 0;
        obj->layers[2].pos = 0;
        obj->layers[1].x = 0;
        obj->layers[1].pos = 0;
        obj->layers[0].x = 0;
        obj->layers[0].pos = 0;
        REG_BUF_BG3CNT = PAUSE_BGCNT(obj->bgBase[0], 3);
        REG_BUF_BG2CNT = PAUSE_BGCNT(obj->layers[1].charBase, 2);
        REG_BUF_BG1CNT = PAUSE_BGCNT(obj->layers[2].charBase, 2);
        obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON);
        obj->transActive = 0;
        break;
    case PAUSE_SLIDE_GEAR:
        obj->transTicks++;
        slide = pause_slider_step(obj);
        pause_layer_step(obj, &obj->layers[1], 2);
        pause_layer_step(obj, &obj->layers[2], 1);
        win0v_follow_layer(obj);
        switch (slide)
        {
        case 1:
            obj->page = PAUSE_PAGE_GEAR;
            REG_BUF_WIN0H = 0x849;
            REG_BUF_WIN0V = 0x1051;
            REG_BUF_WIN1H = 0x50;
            REG_BUF_WIN1V = 0x59;
            REG_BUF_WININ = 0xF19;
            REG_BUF_WINOUT = 0x1F1F;
            obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON |
                                         DISPCNT_WIN1_ON);
            set_irq_callback(2, pause_circle_window_vblank);
            REG_IME = 0;
            REG_BUF_DISPSTAT |= DISPSTAT_VBLANK_IRQ;
            REG_IE |= IRQ_VBLANK;
            REG_IF |= 1;
            REG_IME = 1;
            break;
        case 2:
            obj->page = PAUSE_PAGE_OVERVIEW;
            obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG2_ON);
            break;
        }
        break;
    case PAUSE_SLIDE_STATUS:
        obj->transTicks++;
        slide = pause_slider_step(obj);
        pause_layer_step(obj, &obj->layers[1], 2);
        pause_layer_step(obj, &obj->layers[2], 1);
        win0v_follow_layer(obj);
        switch (slide)
        {
        case 1:
            obj->page = PAUSE_PAGE_STATUS;
            REG_BUF_WIN0H = 0x849;
            REG_BUF_WIN0V = 0x1051;
            REG_BUF_WIN1H = 0x50;
            REG_BUF_WIN1V = 0x59;
            REG_BUF_WININ = 0xF19;
            REG_BUF_WINOUT = 0x1F1F;
            obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON |
                                         DISPCNT_WIN1_ON);
            set_irq_callback(2, pause_circle_window_vblank);
            REG_IME = 0;
            REG_BUF_DISPSTAT |= DISPSTAT_VBLANK_IRQ;
            REG_IE |= IRQ_VBLANK;
            REG_IF |= 1;
            REG_IME = 1;
            break;
        case 2:
            obj->page = PAUSE_PAGE_OVERVIEW;
            obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG2_ON);
            break;
        }
        break;
    case PAUSE_PAGE_GEAR:
    case PAUSE_PAGE_STATUS:
        obj->layers[2].x = 0;
        obj->layers[2].pos = 0;
        obj->layers[1].x = 0;
        obj->layers[1].pos = 0;
        obj->layers[0].x = 0;
        obj->layers[0].pos = 0;
        REG_BUF_BG3CNT = PAUSE_BGCNT(obj->bgBase[0], 3);
        REG_BUF_BG2CNT = PAUSE_BGCNT(obj->layers[1].charBase, 2);
        REG_BUF_BG1CNT = PAUSE_BGCNT(obj->layers[2].charBase, 2);
        obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON |
                                     DISPCNT_WIN1_ON);
        obj->transActive = 0;
        break;
    case PAUSE_SLIDE_MAP:
        obj->transTicks++;
        slide = pause_slider_step(obj);
        pause_layer_step(obj, &obj->layers[1], 2);
        pause_layer_step(obj, &obj->layers[2], 1);
        if (GAME_FLAG(FLAG_MAP_BG0))
            pause_layer_step(obj, &obj->layers[3], 0);
        win0v_follow_layer(obj);
        switch (slide)
        {
        case 1:
            obj->page = PAUSE_PAGE_MAP;
            if (GAME_FLAG(FLAG_MAP_BG0))
                obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON);
            else
                obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG1_ON | DISPCNT_BG2_ON);
            break;
        case 2:
            obj->page = PAUSE_PAGE_OVERVIEW;
            MEM_FILL(0, (void *)0x06008000, 0x7800);
            obj->redraw = 1;
            obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG2_ON);
            break;
        }
        break;
    case PAUSE_PAGE_MAP:
        obj->layers[2].x = 0;
        obj->layers[2].pos = 0;
        obj->layers[1].x = 0;
        obj->layers[1].pos = 0;
        obj->layers[0].x = 0;
        obj->layers[0].pos = 0;
        REG_BUF_BG3CNT = PAUSE_BGCNT(obj->bgBase[0], 3);
        REG_BUF_BG2CNT = PAUSE_BGCNT(obj->layers[1].charBase, 0xA);
        REG_BUF_BG1CNT = (((obj->layers[2].charBase >> 11) & 0x1F) << 8) | 0xA;
        if (GAME_FLAG(FLAG_MAP_BG0))
        {
            REG_BUF_BG0CNT = (((obj->layers[3].charBase >> 11) & 0x1F) << 8) | 0xA;
            obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON);
        }
        else
        {
            obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG1_ON | DISPCNT_BG2_ON);
        }
        obj->transActive = 0;
        break;
    }

    if (GAME_FLAG(FLAG_MAP_BG0))
    {
        REG_BUF_BG0HOFS = (u8)obj->layers[3].x;
        REG_BUF_BG0VOFS = (u8)obj->layers[3].pos;
    }
    REG_BUF_BG1HOFS = (u8)obj->layers[2].x;
    REG_BUF_BG1VOFS = (u8)obj->layers[2].pos;
    REG_BUF_BG2HOFS = (u8)obj->layers[1].x;
    REG_BUF_BG2VOFS = (u8)obj->layers[1].pos;
    REG_BUF_BG3HOFS = (u8)obj->layers[0].x;
    REG_BUF_BG3VOFS = (u8)obj->layers[0].pos;
    REG_BUF_DISPCNT = obj->dispcnt;
}

/* Row offset of the second status line: 0 when the flag is set, -6 otherwise. */
static inline s32 status_row_shift(u8 set)
{
    return set * 6 - 6;
}

/* Redraws a part of a menu screen per frame while redraw is set: 2 frees the text buffers of
 * the page, 3 allocates them and maps them into the tilemap, 1 draws the page's texts
 * into them (redrawStep counts the frames of that). Then queues the tilemap for VRAM. */
void pause_texts_redraw(struct PauseMenu *screen)
{
    struct Room *room = (struct Room *)screen->task.parent;

    switch (screen->page)
    {
    case PAUSE_PAGE_OVERVIEW:
    {
        u32 step = screen->redraw;

        if (step == 1)
        {
            struct PauseMenuTexts *texts = gPauseMenuTexts[gSys.lang];

            MEM_FILL(0, screen->textA, 0xA20);
            if (!GAME_FLAG(FLAG_MAP) && screen->row == screen->rowCount)
                draw_text(screen->textA, 0x1B, 0, 6, texts->text[screen->row + step], step);
            else
                draw_text(screen->textA, 0x1B, 0, 6, texts->text[screen->row], 1);
            dma_copy_or_queue(screen->textA, screen->textA - TEXT_VRAM_BASE(screen), 0xA20, 0x20, 0);
        }
        else if (step == 2)
        {
            MEM_FILL(0, screen->textA, 0xA20);
            tile_heap_free(screen->textHeap, (u32)(screen->textA - TEXT_VRAM_BASE(screen)));
            MEM_FILL(0, screen->textMap, 0x800);
        }
        else if (step == 3)
        {
            screen->textA = (u8 *)tile_heap_alloc(screen->textHeap, 0xA20) + TEXT_VRAM_BASE(screen);
            MEM_FILL(0, screen->textA, 0xA20);
            MEM_FILL(0, screen->textA - TEXT_VRAM_BASE(screen), 0xA20);
            fill_tile_rect(screen->textMap, 0x10, 0x88, 0x1B, 3,
                           vram_tile_index((u32)(screen->textA - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        screen->redraw = 0;
        break;
    }
    case 6:
        if (screen->redraw == 2)
        {
            MEM_FILL(0, screen->textB, 0x1440);
            tile_heap_free(screen->textHeap, (u32)(screen->textB - TEXT_VRAM_BASE(screen)));
            fill_tile_rect(screen->textMap, 0x30, 8, 0x12, 9, 0, 0);
        }
        else if (screen->redraw == 3)
        {
            screen->textB = (u8 *)tile_heap_alloc(screen->textHeap, 0x1440) + TEXT_VRAM_BASE(screen);
            MEM_FILL(0, screen->textB, 0x1440);
            MEM_FILL(0, screen->textB - TEXT_VRAM_BASE(screen), 0x1440);
            fill_tile_rect(screen->textMap, 0x30, 8, 0x12, 9,
                           vram_tile_index((u32)(screen->textB - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        screen->redraw = 1;
        screen->redrawStep = 1;
        break;
    case 1:
    {
        u32 step = screen->redraw;

        if (step == 1)
        {
            s32 idx = (screen->itemPick[screen->itemList] & 0x7F) - screen->itemRow[screen->itemList];
            u8 y;
            s32 row;
            u8 *lang;

            if (idx < 0)
                idx = screen->itemCount[screen->itemList] + (screen->itemPick[screen->itemList] & 0x7F) -
                      screen->itemRow[screen->itemList];
            y = 6;
            if (screen->redrawStep == 1)
            {
                MEM_FILL(0, screen->textA, 0xA20);
                if (screen->itemList == PAUSE_ITEMS && screen->itemCount[0] != 0)
                    draw_text(screen->textA, 0x1B, 0, 6,
                              gItemTable[screen->items[screen->itemPick[screen->itemList] & 0x7F]]
                                  .names[gSys.lang][1],
                              1);
                else if (screen->itemList == PAUSE_KEY_ITEMS && screen->itemCount[1] != 0)
                    draw_text(screen->textA, 0x1B, 0, y,
                              gKeyItemTable[screen->keyItems[screen->itemPick[screen->itemList] & 0x7F]]
                                  .names[gSys.lang][1],
                              1);
                else if (screen->itemList == PAUSE_BEANS && screen->itemCount[2] != 0)
                    draw_text(screen->textA, 0x1B, 0, y,
                              gBeanTable[screen->beans[screen->itemPick[screen->itemList] & 0x7F]]
                                  .names[gSys.lang][1],
                              1);
                dma_copy_or_queue(screen->textA, screen->textA - TEXT_VRAM_BASE(screen), 0xA20, 0x20, 0);
            }
            if (screen->redrawStep == 1)
                MEM_FILL(0, screen->textB, 0x1440);
            for (row = 0, lang = &gSysLang;
                 row < (screen->itemCount[screen->itemList] > 5 ? 6 : screen->itemCount[screen->itemList]);
                 row++)
            {
                u16 savedHp = 0;
                s32 pal = 1;
                u8 ids[3] = { screen->items[idx], screen->keyItems[idx], screen->beans[idx] };

                if (screen->itemList == PAUSE_ITEMS)
                {
                    if ((screen->itemPick[screen->itemList] & 0x80) &&
                        screen->itemRow[screen->itemList] != row)
                        pal = 3;
                    if (!room->together)
                    {
                        savedHp = gParty->bros[room->leader ^ 1].hp;
                        gParty->bros[room->leader ^ 1].hp = 0;
                    }
                    if (item_find_target(ids[screen->itemList]) == 0xFF)
                        pal = 3;
                    if (gParty->bros[room->leader ^ 1].hp == 0)
                        gParty->bros[room->leader ^ 1].hp = savedHp;
                    if (!(gItemTable[ids[screen->itemList]].flags & 1))
                        pal = 3;
                }
                if (screen->itemList == PAUSE_ITEMS)
                {
                    if (screen->redrawStep == 1)
                        draw_text_number(screen->textB, 0x12, 0x90, row * 11,
                                         gParty->items[ids[screen->itemList]], pal, 1, NULL);
                    if (screen->redrawStep == 2)
                        draw_text(screen->textB, 0x12, 0x20, row * 11,
                                  gItemTable[ids[screen->itemList]].names[*lang][0], pal);
                }
                else if (screen->itemList == PAUSE_KEY_ITEMS)
                {
                    if (screen->redrawStep == 2)
                        draw_text(screen->textB, 0x12, 0x20, row * 11,
                                  gKeyItemTable[ids[screen->itemList]].names[*lang][0], pal);
                }
                else if (screen->itemList == PAUSE_BEANS)
                {
                    if (screen->redrawStep == 1)
                        draw_text_number(screen->textB, 0x12, 0x90, row * 11,
                                         gParty->beans[ids[screen->itemList]], pal, 1, NULL);
                    if (screen->redrawStep == 2)
                        draw_text(screen->textB, 0x12, 0x20, row * 11,
                                  gBeanTable[ids[screen->itemList]].names[*lang][0], pal);
                }
                idx++;
                if (idx >= screen->itemCount[screen->itemList])
                    idx = 0;
            }
            if (screen->redrawStep == 2)
                dma_copy_or_queue(screen->textB, screen->textB - TEXT_VRAM_BASE(screen), 0x1440, 0x20, 0);
        }
        else if (step == 2)
        {
            MEM_FILL(0, screen->textA, 0xA20);
            tile_heap_free(screen->textHeap, (u32)(screen->textA - TEXT_VRAM_BASE(screen)));
            MEM_FILL(0, screen->textB, 0x1440);
            tile_heap_free(screen->textHeap, (u32)(screen->textB - TEXT_VRAM_BASE(screen)));
            MEM_FILL(0, screen->textMap, 0x800);
        }
        else if (step == 3)
        {
            screen->textA = (u8 *)tile_heap_alloc(screen->textHeap, 0xA20) + TEXT_VRAM_BASE(screen);
            MEM_FILL(0, screen->textA, 0xA20);
            MEM_FILL(0, screen->textA - TEXT_VRAM_BASE(screen), 0xA20);
            fill_tile_rect(screen->textMap, 0x10, 0x88, 0x1B, 3,
                           vram_tile_index((u32)(screen->textA - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
            screen->textB = (u8 *)tile_heap_alloc(screen->textHeap, 0x1440) + TEXT_VRAM_BASE(screen);
            MEM_FILL(0, screen->textB, 0x1440);
            MEM_FILL(0, screen->textB - TEXT_VRAM_BASE(screen), 0x1440);
            fill_tile_rect(screen->textMap, 0x30, 8, 0x12, 9,
                           vram_tile_index((u32)(screen->textB - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        if (screen->redrawStep == 0 || screen->redrawStep == 2)
        {
            screen->redraw = 0;
            screen->redrawStep = 0;
        }
        else
        {
            screen->redrawStep++;
        }
        break;
    }
    case 8:
    {
        u8 step = screen->redraw;

        if (step == 2)
        {
            MEM_FILL(0, screen->textB, 0x1980);
            tile_heap_free(screen->textHeap, (u32)(screen->textB - TEXT_VRAM_BASE(screen)));
            fill_tile_rect(screen->textMap, 0x58, 0, 0x11, 0xC, 0, 0);
            MEM_FILL(0, screen->textC, 0x680);
            tile_heap_free(screen->textHeap, (u32)(screen->textC - TEXT_VRAM_BASE(screen)));
            fill_tile_rect(screen->textMap, 0x10, 0x78, 0x1A, 2, 0, 0);
        }
        else if (step == 3)
        {
            screen->textB = (u8 *)tile_heap_alloc(screen->textHeap, 0x1980) + TEXT_VRAM_BASE(screen);
            MEM_FILL(0, screen->textB, 0x1980);
            MEM_FILL(0, screen->textB - TEXT_VRAM_BASE(screen), 0x1980);
            fill_tile_rect(screen->textMap, 0x58, 0, 0x11, 0xC,
                           vram_tile_index((u32)(screen->textB - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
            screen->textC = (u8 *)tile_heap_alloc(screen->textHeap, 0x680) + TEXT_VRAM_BASE(screen);
            MEM_FILL(0, screen->textC, 0x680);
            MEM_FILL(0, screen->textC - TEXT_VRAM_BASE(screen), 0x680);
            fill_tile_rect(screen->textMap, 0x10, 0x78, 0x1A, 2,
                           vram_tile_index((u32)(screen->textC - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        screen->redraw = 1;
        screen->redrawStep = 1;
        break;
    }
    case 2:
    {
        u32 step = screen->redraw;

        if (step == 1)
        {
            u8 worn[3] = { gParty->bros[screen->gearBro].gear[WORN_PANTS],
                           gParty->bros[screen->gearBro].gear[WORN_BADGE],
                           gParty->bros[screen->gearBro].gear[WORN_ACCESSORY] };
            u8 wornOther[3] = { gParty->bros[screen->gearBro ^ 1].gear[WORN_PANTS],
                                gParty->bros[screen->gearBro ^ 1].gear[WORN_BADGE],
                                gParty->bros[screen->gearBro ^ 1].gear[WORN_ACCESSORY] };
            u8 *counts[3] = { gParty->pantsCount, gParty->badgeCount, gParty->accessoryCount };
            u8 icons[3] = { gPantsTable[gParty->bros[screen->gearBro].gear[WORN_PANTS]].stat2,
                            gBadgeTable[gParty->bros[screen->gearBro].gear[WORN_BADGE]].stat2,
                            gAccessoryTable[gParty->bros[screen->gearBro].gear[WORN_ACCESSORY]].stat };
            u8 *names[3] = {
                gPantsTable[gParty->bros[screen->gearBro].gear[WORN_PANTS]].names[gSysLang][0],
                gBadgeTable[gParty->bros[screen->gearBro].gear[WORN_BADGE]].names[gSysLang][0],
                gAccessoryTable[gParty->bros[screen->gearBro].gear[WORN_ACCESSORY]].names[gSysLang][0]
            };
            u8 *descs[3] = {
                gPantsTable[gParty->bros[screen->gearBro].gear[WORN_PANTS]].names[gSysLang][1],
                gBadgeTable[gParty->bros[screen->gearBro].gear[WORN_BADGE]].names[gSysLang][1],
                gAccessoryTable[gParty->bros[screen->gearBro].gear[WORN_ACCESSORY]].names[gSysLang][1]
            };
            u8 *lists[3]; /* owned item ids of each gear page, indexed by gearMode & 0x7F */

            lists[0] = screen->pants;
            lists[1] = screen->badges;
            lists[2] = screen->accessories;
            if (screen->redrawStep == 2)
            {
                MEM_FILL(0, screen->textA, 0xA20);
                if (screen->gearList & GEAR_LIST_OPEN)
                {
                    if (GEAR_LIST(screen) == GEAR_PANTS)
                    {
                        const struct GearRow *e = &gPantsTable[lists[GEAR_LIST(screen)][screen->gearCursor]];

                        if ((e->wearers >> screen->gearBro) & 1)
                            draw_text(screen->textA, 0x1B, 0, 6, e->names[gSysLang][1], 1);
                    }
                    else if (GEAR_LIST(screen) == GEAR_BADGES)
                    {
                        draw_text(
                            screen->textA, 0x1B, 0, 6,
                            gBadgeTable[lists[GEAR_LIST(screen)][screen->gearCursor]].names[gSysLang][1], 1);
                    }
                    else if (GEAR_LIST(screen) == GEAR_ACCESSORIES)
                    {
                        draw_text(
                            screen->textA, 0x1B, 0, 6,
                            gAccessoryTable[lists[GEAR_LIST(screen)][screen->gearCursor]].names[gSysLang][1],
                            1);
                    }
                }
                else if (!(worn[screen->gearList] & 0x80))
                {
                    draw_text(screen->textA, 0x1B, 0, 6, descs[screen->gearList], 1);
                }
                dma_copy_or_queue(screen->textA, screen->textA - TEXT_VRAM_BASE(screen), 0xA20, 0x20, 0);
            }
            if (screen->redrawStep == 1)
            {
                MEM_FILL(0, screen->textB, 0x1980);
                if (screen->gearList & GEAR_LIST_OPEN)
                {
                    s32 idx;
                    s32 row;
                    u8 *lang;
                    u8 id;

                    if (screen->gearCursor + screen->gearScroll < screen->gearCount[GEAR_LIST(screen)])
                        idx = screen->gearCursor + screen->gearScroll;
                    else
                        idx =
                            screen->gearScroll - (screen->gearCount[GEAR_LIST(screen)] - screen->gearCursor);
                    if (!(worn[GEAR_LIST(screen)] & 0x80))
                        draw_text(screen->textB, 0x11, 0x20, 7, names[GEAR_LIST(screen)], 5);
                    for (row = 0, lang = &gSysLang; row < (screen->gearCount[GEAR_LIST(screen)] > 5
                                                               ? 6
                                                               : screen->gearCount[GEAR_LIST(screen)]);
                         row++)
                    {
                        s32 pal = 1;

                        if (GEAR_LIST(screen) == GEAR_PANTS)
                            id = screen->pants[idx];
                        else if (GEAR_LIST(screen) == GEAR_BADGES)
                            id = screen->badges[idx];
                        else if (GEAR_LIST(screen) == GEAR_ACCESSORIES)
                            id = screen->accessories[idx];
                        if (!room->together && room->leader != screen->gearBro)
                            pal = 3;
                        if (counts[GEAR_LIST(screen)][id] == 1 && wornOther[GEAR_LIST(screen)] == id)
                            pal = 3;
                        if (GEAR_LIST(screen) == GEAR_PANTS)
                        {
                            if (!((gPantsTable[id].wearers >> screen->gearBro) & 1))
                                pal = 3;
                            draw_text_number(screen->textB, 0x11, 0x80, row * 11 + 0x18,
                                             gParty->pantsCount[id], pal, 1, NULL);
                            draw_text(screen->textB, 0x11, 0x18, row * 11 + 0x18,
                                      gPantsTable[id].names[*lang][0], pal);
                        }
                        else if (GEAR_LIST(screen) == GEAR_BADGES)
                        {
                            draw_text_number(screen->textB, 0x11, 0x80, row * 11 + 0x18,
                                             gParty->badgeCount[id], pal, 1, NULL);
                            draw_text(screen->textB, 0x11, 0x18, row * 11 + 0x18,
                                      gBadgeTable[id].names[*lang][0], pal);
                        }
                        else if (GEAR_LIST(screen) == GEAR_ACCESSORIES)
                        {
                            draw_text(screen->textB, 0x11, 0x18, row * 11 + 0x18,
                                      gAccessoryTable[id].names[*lang][0], pal);
                        }
                        idx--;
                        if (idx < 0)
                            idx = screen->gearCount[GEAR_LIST(screen)] - 1;
                    }
                }
                else
                {
                    if (!(gParty->bros[screen->gearBro].gear[WORN_PANTS] & 0x80))
                        draw_text(
                            screen->textB, 0x11, 0x20,
                            0x27 - GAME_FLAG(FLAG_BADGES) * 16 - GAME_FLAG(FLAG_ACCESSORIES) * 8,
                            gPantsTable[gParty->bros[screen->gearBro].gear[WORN_PANTS]].names[gSys.lang][0],
                            5);
                    if (GAME_FLAG(FLAG_BADGES) && !(gParty->bros[screen->gearBro].gear[WORN_BADGE] & 0x80))
                        draw_text(
                            screen->textB, 0x11, 0x20, 0x37 - GAME_FLAG(FLAG_ACCESSORIES) * 16,
                            gBadgeTable[gParty->bros[screen->gearBro].gear[WORN_BADGE]].names[gSys.lang][0],
                            5);
                    if (GAME_FLAG(FLAG_ACCESSORIES) &&
                        !(gParty->bros[screen->gearBro].gear[WORN_ACCESSORY] & 0x80))
                        draw_text(screen->textB, 0x11, 0x20, 0x3F,
                                  gAccessoryTable[gParty->bros[screen->gearBro].gear[WORN_ACCESSORY]]
                                      .names[gSys.lang][0],
                                  5);
                }
                dma_copy_or_queue(screen->textB, screen->textB - TEXT_VRAM_BASE(screen), 0x1980, 0x20, 0);
            }
            if (screen->redrawStep == 2)
            {
                MEM_FILL(0, screen->textC, 0x680);
                if (screen->gearList & GEAR_LIST_OPEN)
                {
                    u8 icon = 0xFF;

                    if (GEAR_LIST(screen) == GEAR_PANTS)
                    {
                        if ((gPantsTable[lists[GEAR_LIST(screen)][screen->gearCursor]].wearers >>
                             screen->gearBro) &
                            1)
                            icon = gPantsTable[lists[GEAR_LIST(screen)][screen->gearCursor]].stat2;
                    }
                    else if (GEAR_LIST(screen) == GEAR_BADGES)
                    {
                        icon = gBadgeTable[lists[GEAR_LIST(screen)][screen->gearCursor]].stat2;
                    }
                    else if (GEAR_LIST(screen) == GEAR_ACCESSORIES)
                    {
                        icon = gAccessoryTable[lists[GEAR_LIST(screen)][screen->gearCursor]].stat;
                    }
                    if (icon <= 0x63)
                    {
                        u8 x = gGearEffectTexts[icon].icon ? 0x80 : 0x6B;

                        if (icon != icons[GEAR_LIST(screen)])
                            draw_text(screen->textC, 0x1A, x, 2, gGearEffectTexts[icon].names[gSys.lang][0],
                                      5);
                    }
                }
                if (worn[GEAR_LIST(screen)] != 0xFF && icons[GEAR_LIST(screen)] <= 0x63)
                {
                    u8 x = gGearEffectTexts[icons[GEAR_LIST(screen)]].icon ? 0x18 : 3;

                    draw_text(screen->textC, 0x1A, x, 2,
                              gGearEffectTexts[icons[GEAR_LIST(screen)]].names[gSys.lang][0], 5);
                }
                dma_copy_or_queue(screen->textC, screen->textC - TEXT_VRAM_BASE(screen), 0x680, 0x20, 0);
            }
        }
        else if (step == 2)
        {
            MEM_FILL(0, screen->textA, 0xA20);
            tile_heap_free(screen->textHeap, (u32)(screen->textA - TEXT_VRAM_BASE(screen)));
            MEM_FILL(0, screen->textB, 0x1980);
            tile_heap_free(screen->textHeap, (u32)(screen->textB - TEXT_VRAM_BASE(screen)));
            MEM_FILL(0, screen->textC, 0x680);
            tile_heap_free(screen->textHeap, (u32)(screen->textC - TEXT_VRAM_BASE(screen)));
            MEM_FILL(0, screen->textMap, 0x800);
        }
        else if (step == 3)
        {
            screen->textA = (u8 *)tile_heap_alloc(screen->textHeap, 0xA20) + TEXT_VRAM_BASE(screen);
            MEM_FILL(0, screen->textA, 0xA20);
            MEM_FILL(0, screen->textA - TEXT_VRAM_BASE(screen), 0xA20);
            fill_tile_rect(screen->textMap, 0x10, 0x88, 0x1B, 3,
                           vram_tile_index((u32)(screen->textA - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
            screen->textB = (u8 *)tile_heap_alloc(screen->textHeap, 0x1980) + TEXT_VRAM_BASE(screen);
            MEM_FILL(0, screen->textB, 0x1980);
            MEM_FILL(0, screen->textB - TEXT_VRAM_BASE(screen), 0x1980);
            fill_tile_rect(screen->textMap, 0x58, 0, 0x11, 0xC,
                           vram_tile_index((u32)(screen->textB - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
            screen->textC = (u8 *)tile_heap_alloc(screen->textHeap, 0x680) + TEXT_VRAM_BASE(screen);
            MEM_FILL(0, screen->textC, 0x680);
            MEM_FILL(0, screen->textC - TEXT_VRAM_BASE(screen), 0x680);
            fill_tile_rect(screen->textMap, 0x10, 0x78, 0x1A, 2,
                           vram_tile_index((u32)(screen->textC - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        if (screen->redrawStep == 0 || screen->redrawStep == 2)
        {
            screen->redraw = 0;
            screen->redrawStep = 0;
        }
        else
        {
            screen->redrawStep++;
        }
        break;
    }
    case 10:
        if (screen->redraw == 2)
        {
            MEM_FILL(0, screen->textB, 0xB40);
            tile_heap_free(screen->textHeap, (u32)(screen->textB - TEXT_VRAM_BASE(screen)));
            fill_tile_rect(screen->textMap, 8, 0x58, 0xF, 6, 0, 0);
        }
        else if (screen->redraw == 3)
        {
            screen->textB = (u8 *)tile_heap_alloc(screen->textHeap, 0xB40) + TEXT_VRAM_BASE(screen);
            MEM_FILL(0, screen->textB, 0xB40);
            MEM_FILL(0, screen->textB - TEXT_VRAM_BASE(screen), 0xB40);
            fill_tile_rect(screen->textMap, 8, 0x58, 0xF, 6,
                           vram_tile_index((u32)(screen->textB - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        screen->redraw = 1;
        break;
    case 3:
    {
        u32 step = screen->redraw;

        if (step == 1)
        {
            MEM_FILL(0, screen->textA, 0xA20);
            dma_copy_or_queue(screen->textA, screen->textA - TEXT_VRAM_BASE(screen), 0xA20, 0x20, 0);
            MEM_FILL(0, screen->textB, 0xB40);
            if (gParty->bros[screen->statusBro].gear[WORN_PANTS] != GEAR_NONE)
                draw_text(screen->textB, 0xF, 0x10,
                          0x12 - GAME_FLAG(FLAG_BADGES) * 5 - GAME_FLAG(FLAG_ACCESSORIES) * 6,
                          gPantsTable[gParty->bros[screen->statusBro].gear[WORN_PANTS]].names[gSys.lang][0],
                          5);
            if (gParty->bros[screen->statusBro].gear[WORN_BADGE] != GEAR_NONE)
                draw_text(screen->textB, 0xF, 0x10, 0x12 - status_row_shift(GAME_FLAG(FLAG_ACCESSORIES)),
                          gBadgeTable[gParty->bros[screen->statusBro].gear[WORN_BADGE]].names[gSys.lang][0],
                          5);
            if (gParty->bros[screen->statusBro].gear[WORN_ACCESSORY] != GEAR_NONE)
                draw_text(
                    screen->textB, 0xF, 0x10, 0x1D,
                    gAccessoryTable[gParty->bros[screen->statusBro].gear[WORN_ACCESSORY]].names[gSys.lang][0],
                    5);
            dma_copy_or_queue(screen->textB, screen->textB - TEXT_VRAM_BASE(screen), 0xB40, 0x20, 0);
        }
        else if (step == 2)
        {
            MEM_FILL(0, screen->textA, 0xA20);
            tile_heap_free(screen->textHeap, (u32)(screen->textA - TEXT_VRAM_BASE(screen)));
            MEM_FILL(0, screen->textB, 0xB40);
            tile_heap_free(screen->textHeap, (u32)(screen->textB - TEXT_VRAM_BASE(screen)));
            MEM_FILL(0, screen->textMap, 0x800);
        }
        else if (step == 3)
        {
            screen->textA = (u8 *)tile_heap_alloc(screen->textHeap, 0xA20) + TEXT_VRAM_BASE(screen);
            MEM_FILL(0, screen->textA, 0xA20);
            MEM_FILL(0, screen->textA - TEXT_VRAM_BASE(screen), 0xA20);
            fill_tile_rect(screen->textMap, 0x10, 0x88, 0x1B, 3,
                           vram_tile_index((u32)(screen->textA - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
            screen->textB = (u8 *)tile_heap_alloc(screen->textHeap, 0xB40) + TEXT_VRAM_BASE(screen);
            MEM_FILL(0, screen->textB, 0xB40);
            MEM_FILL(0, screen->textB - TEXT_VRAM_BASE(screen), 0xB40);
            fill_tile_rect(screen->textMap, 8, 0x58, 0xF, 6,
                           vram_tile_index((u32)(screen->textB - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
        }
        screen->redraw = 0;
        break;
    }
    }
    dma_copy_or_queue(screen->textMap, (void *)0x0600D000, 0x800, 0x20, 2);
}
