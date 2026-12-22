/* agbcc: -fno-builtin */
/* Per-frame drawing of menu screens: gear lists, member status page, slider, background layers,
 * transitions and page redraws. */

#include "global.h"
#include "struct/pause_menu.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/text_obj.h"
#include "struct/level_exp.h"
#include "struct/symbol_entry.h"
#include "struct/gear_row.h"
#include "struct/gear8_row.h"
#include "struct/party.h"
#include "struct/bro_stats.h"
#include "struct/item_entry.h"
#include "struct/text_row12.h"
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

/* Draws the gear list of obj: the icon of the entry under the cursor (when showIcon is 1), the
 * header tabs, and either the open list (up to six rows from cursor + scroll, wrapping around the
 * entry count, each with the markers of the bros wearing it, then the member's stats with the
 * entry under the cursor) or the member's base stats and the icons of the stats the worn gear of
 * this kind raises. */
u16 *obj_draw_scroll_list(struct PauseMenu *obj, u16 *oam)
{
    /* the member's worn gear of each kind */
    u8 sel[3] = { gParty->bros[obj->gearBro].gear[1], gParty->bros[obj->gearBro].gear[0],
                  gParty->bros[obj->gearBro].gear[2] };
    u8 *lists[3] = { obj->gear, obj->gearC, obj->gear8 };
    u8 statA;
    u8 statB;
    s32 row;
    u32 rowTile;
    u32 iconTile;
    s32 slot;
    s32 mark;
    s32 i;

    if (obj->gearSwap == 1)
    {
        /* kinds 3 and up leave the tile unset */
        if ((obj->gearList & 0x7F) == 0)
            iconTile = (u16)(0x1DA + gRowTable[obj->gear[obj->gearCursor]].wearers11);
        else if ((obj->gearList & 0x7F) == 1)
            iconTile = 0x1DA;
        else if ((obj->gearList & 0x7F) == 2)
            iconTile = 0x1DE;
        oam = draw_sprite(oam, (s16)(obj->iconX >> 8), (s16)(obj->iconY >> 8), 0, 0, 0, iconTile, 2, 2, 0, 0);
    }

    switch (obj->gearList & 0x7F)
    {
    case 0:
        if (gParty->bros[obj->gearBro].gear[1] == 0xFF)
        {
            statA = 0xFF;
            statB = 0xFF;
        }
        else
        {
            statA = gRowTable[gParty->bros[obj->gearBro].gear[1]].stat1;
            statB = gRowTable[gParty->bros[obj->gearBro].gear[1]].stat2;
        }
        break;
    case 1:
        if (gParty->bros[obj->gearBro].gear[0] == 0xFF)
        {
            statA = 0xFF;
            statB = 0xFF;
        }
        else
        {
            statA = gRowTableC[gParty->bros[obj->gearBro].gear[0]].stat1;
            statB = gRowTableC[gParty->bros[obj->gearBro].gear[0]].stat2;
        }
        break;
    case 2:
        statA = 0xFF;
        if (gParty->bros[obj->gearBro].gear[2] == 0xFF)
            statB = 0xFF;
        else
            statB = gRowTable8[gParty->bros[obj->gearBro].gear[2]].stat;
        break;
    }

    if (obj->gearList & 0x80)
    {
        oam = draw_sprite(oam, 0x60, 0, 0, 2, 2, (u16)((obj->gearList & 0x7F) * 8 + 0x260), 2, 2, 0, 0);
    }
    else
    {
        /* raised by 8 with flag 0x222 and by 16 more with flag 0x220 */
        oam = draw_sprite(oam, 0x60,
                          0x20 - test_flag(gSaveData->roomFlags, NULL, 0x220) * 16 -
                              test_flag(gSaveData->roomFlags, NULL, 0x222) * 8,
                          0, 2, 2, 0x260, 2, 2, 0, 0);
        if (test_flag(gSaveData->roomFlags, NULL, 0x220))
            oam = draw_sprite(oam, 0x60, 0x30 - test_flag(gSaveData->roomFlags, NULL, 0x222) * 16, 0, 2, 2,
                              0x268, 2, 2, 0, 0);
        if (test_flag(gSaveData->roomFlags, NULL, 0x222))
            oam = draw_sprite(oam, 0x60, 0x38, 0, 2, 2, 0x270, 2, 2, 0, 0);
    }

    if (obj->gearList & 0x80)
    {
        if (obj->gearCursor + obj->gearScroll < obj->gearCount[obj->gearList & 0x7F])
            slot = obj->gearCursor + obj->gearScroll;
        else
            slot = obj->gearScroll - (obj->gearCount[obj->gearList & 0x7F] - obj->gearCursor);
        if (obj->gearCount[obj->gearList & 0x7F] > 6)
        {
            for (i = 0; i < 2; i++)
                oam = draw_sprite(oam, 0x98, 0xF + i * 0x4A, 0, 0, 0, 0x67, 0, 2, 0, i);
        }
        for (row = 0;
             row < (obj->gearCount[obj->gearList & 0x7F] > 5 ? 6 : obj->gearCount[obj->gearList & 0x7F]);
             row++)
        {
            /* 1: Mario wears it, 2: Luigi, 3: both */
            mark = 0;
            if ((obj->gearList & 0x7F) == 0)
            {
                rowTile = (u16)(0x1DA + gRowTable[obj->gear[slot]].wearers11);
                if (obj->gear[slot] == gParty->bros[0].gear[1] && obj->gear[slot] == gParty->bros[1].gear[1])
                    mark = 3;
                else if (obj->gear[slot] == gParty->bros[0].gear[1])
                    mark = 1;
                else if (obj->gear[slot] == gParty->bros[1].gear[1])
                    mark = 2;
            }
            else if ((obj->gearList & 0x7F) == 1)
            {
                rowTile = 0x1DA;
                if (obj->gearC[slot] == gParty->bros[0].gear[0] &&
                    obj->gearC[slot] == gParty->bros[1].gear[0])
                    mark = 3;
                else if (obj->gearC[slot] == gParty->bros[0].gear[0])
                    mark = 1;
                else if (obj->gearC[slot] == gParty->bros[1].gear[0])
                    mark = 2;
            }
            else if ((obj->gearList & 0x7F) == 2)
            {
                rowTile = 0x1DE;
                if (obj->gear8[slot] == gParty->bros[0].gear[2] &&
                    obj->gear8[slot] == gParty->bros[1].gear[2])
                    mark = 3;
                else if (obj->gear8[slot] == gParty->bros[0].gear[2])
                    mark = 1;
                else if (obj->gear8[slot] == gParty->bros[1].gear[2])
                    mark = 2;
            }
            oam = draw_sprite(oam, 0x64, (s16)(row * 11 + 0x18), 0, 0, 0, rowTile, 2, 2, 0, 0);
            if (mark == 3)
            {
                slot--;
                /* Mario's marker at x 0x56, Luigi's at 0x5C */
                for (i = 0; i < 2; i++)
                    oam =
                        draw_sprite(oam, 0x56 + i * 6, (s16)(row * 11 + 0x18), 0, 0, 0, 0xF0 + i, 2, 2, 0, 0);
            }
            else
            {
                slot--;
                if (mark != 0)
                    oam = draw_sprite(oam, 0x5C, (s16)(row * 11 + 0x18), 0, 0, 0, mark + 0xEF, 2, 2, 0, 0);
            }
            if (slot < 0)
                slot = obj->gearCount[obj->gearList & 0x7F] - 1;
        }

        if ((obj->gearList & 0x7F) == 0)
        {
            oam = draw_sprite(oam, 8, 0x64, 0, 1, 2, 0xC0, 2, 2, 0, 0);
            oam = draw_sprite(oam, 0x70, 0x64, 0, 1, 2, 0xD8, 2, 2, 0, 0);
            oam = draw_decimal_sprites(9, gParty->bros[obj->gearBro].maxHp, oam, 0x28, 0x64, 3, -1, -1);
            oam = draw_decimal_sprites(9, gParty->bros[obj->gearBro].def, oam, 0x90, 0x64, 3, -1, -1);
            oam = draw_party_stats(oam, obj->gearBro, sel[obj->gearList & 0x7F],
                                   lists[obj->gearList & 0x7F][obj->gearCursor], 0);
        }
        else if ((obj->gearList & 0x7F) == 1)
        {
            oam = draw_sprite(oam, 8, 0x64, 0, 1, 2, 0xC8, 2, 2, 0, 0);
            oam = draw_sprite(oam, 0x70, 0x64, 0, 1, 2, 0xD0, 2, 2, 0, 0);
            oam = draw_decimal_sprites(9, gParty->bros[obj->gearBro].maxBp, oam, 0x28, 0x64, 3, -1, -1);
            oam = draw_decimal_sprites(9, gParty->bros[obj->gearBro].pow, oam, 0x90, 0x64, 3, -1, -1);
            oam = draw_party_stats_2(oam, obj->gearBro, sel[obj->gearList & 0x7F],
                                     lists[obj->gearList & 0x7F][obj->gearCursor], 0);
        }
        else if (sel[obj->gearList & 0x7F] != 0xFF)
        {
            oam = draw_markers(oam, gRowTable8[sel[obj->gearList & 0x7F]].stat,
                               gRowTable8[lists[obj->gearList & 0x7F][obj->gearCursor]].stat);
        }
    }
    else
    {
        if (obj->gearList == 0)
        {
            oam = draw_sprite(oam, 8, 0x64, 0, 1, 2, 0xC0, 2, 2, 0, 0);
            oam = draw_sprite(oam, 0x70, 0x64, 0, 1, 2, 0xD8, 2, 2, 0, 0);
            oam = draw_decimal_sprites(9, gParty->bros[obj->gearBro].maxHpBase, oam, 0x28, 0x64, 3, -1, -1);
            oam = draw_decimal_sprites(9, gParty->bros[obj->gearBro].defBase, oam, 0x90, 0x64, 3, -1, -1);
        }
        else if (obj->gearList == 1)
        {
            oam = draw_sprite(oam, 8, 0x64, 0, 1, 2, 0xC8, 2, 2, 0, 0);
            oam = draw_sprite(oam, 0x70, 0x64, 0, 1, 2, 0xD0, 2, 2, 0, 0);
            oam = draw_decimal_sprites(9, gParty->bros[obj->gearBro].maxBpBase, oam, 0x28, 0x64, 3, -1, -1);
            oam = draw_decimal_sprites(9, gParty->bros[obj->gearBro].powBase, oam, 0x90, 0x64, 3, -1, -1);
        }
        if (statA > 0x63 && statA != 0xFF)
            oam = draw_stat(oam, obj->gearBro, statA);
        if (statB > 0x63 && statB != 0xFF)
            oam = draw_stat(oam, obj->gearBro, statB);
    }
    return oam;
}

/* Draws the status page of the party member screen->member: the frames of the page tabs (the
 * second and third depend on story flags), the level, HP, BP and the four stats with their labels,
 * the experience and the experience still needed for the next level (a sign at level 99), and the
 * icons of the worn gear. */
u16 *draw_member_status_page(struct PauseMenu *screen, u16 *oam)
{
    oam = draw_sprite(oam, 0x10, 0x80, 0, 0, 2, 0x1E0, 2, 5, 0, 0);
    oam = draw_sprite(oam, 0x18, 0x8D, 0, 0, 1, 0x68, 2, 5, 0, 0);
    if (test_flag(gSaveData->roomFlags, NULL, 0x203))
    {
        u8 palette = test_flag(gSaveData->roomFlags, NULL, 0x204) +
                     (u8)(test_flag(gSaveData->roomFlags, NULL, 0x205) + 5);

        oam = draw_sprite(oam, 0x30, 0x80, 0, 0, 2, 0x1F0, 2, palette, 0, 0);
        oam = draw_sprite(oam, 0x38, 0x8D, 0, 0, 1, 0x68, 2, 5, 0, 0);
    }
    if (test_flag(gSaveData->roomFlags, NULL, 0x208 + screen->statusBro))
    {
        oam = draw_sprite(oam, 0x50, 0x80, 0, 0, 2, (u16)(screen->statusBro * 16 + 0x200), 2, 5, 0, 0);
        oam = draw_sprite(oam, 0x58, 0x8D, 0, 0, 1, 0x68, 2, 5, 0, 0);
    }
    oam = draw_decimal_sprites(8, gParty->bros[screen->statusBro].level, oam, 0x90, 0x18, 2, -1, -1);
    oam = draw_decimal_sprites(8, gParty->bros[screen->statusBro].hp, oam, 0x68, 0x28, 3, -1, -1);
    oam = draw_decimal_sprites(8, gParty->bros[screen->statusBro].maxHp, oam, 0x88, 0x2C, 3, -1, -1);
    oam = draw_sprite(oam, 0x80, 0x32, 0, 0, 0, 0x49, 1, 0, 0, 0);
    oam = draw_sprite(oam, 0x48, 0x28, 0, 1, 2, 0xC0, 2, 2, 0, 0);
    oam = draw_decimal_sprites(8, gParty->bros[screen->statusBro].bp, oam, 0x68, 0x40, 3, -1, -1);
    oam = draw_decimal_sprites(8, gParty->bros[screen->statusBro].maxBp, oam, 0x88, 0x44, 3, -1, -1);
    oam = draw_sprite(oam, 0x80, 0x4A, 0, 0, 0, 0x49, 1, 0, 0, 0);
    oam = draw_sprite(oam, 0x48, 0x40, 0, 1, 2, 0xC8, 2, 2, 0, 0);
    oam = draw_decimal_sprites(8, gParty->bros[screen->statusBro].pow, oam, 0xC8, 0x18, 3, -1, -1);
    oam = draw_sprite(oam, 0xA8, 0x18, 0, 1, 2, 0xD0, 2, 2, 0, 0);
    oam = draw_decimal_sprites(8, gParty->bros[screen->statusBro].def, oam, 0xC8, 0x28, 3, -1, -1);
    oam = draw_sprite(oam, 0xA8, 0x28, 0, 1, 2, 0xD8, 2, 2, 0, 0);
    oam = draw_decimal_sprites(8, gParty->bros[screen->statusBro].speed, oam, 0xC8, 0x38, 3, -1, -1);
    oam = draw_sprite(oam, 0xA8, 0x38, 0, 1, 2, 0xE0, 2, 2, 0, 0);
    oam = draw_decimal_sprites(8, gParty->bros[screen->statusBro].stache, oam, 0xC8, 0x48, 3, -1, -1);
    oam = draw_sprite(oam, 0xA8, 0x48, 0, 1, 2, 0xE8, 2, 2, 0, 0);
    oam = draw_decimal_sprites(0x10, gParty->bros[screen->statusBro].exp, oam, 0xB0, 0x68, 6, -1, -1);
    if (gParty->bros[screen->statusBro].level == 99)
    {
        oam = draw_sprite(oam, 0xD8, 0x8A, 0, 0, 0, 0x4D, 2, 0, 0, 0);
    }
    else
    {
        oam = draw_decimal_sprites(
            0x10,
            gLevelExpTable[screen->statusBro][gParty->bros[screen->statusBro].level - 1].exp -
                gParty->bros[screen->statusBro].exp,
            oam, 0xB0, 0x80, 6, -1, -1);
    }
    if (gParty->bros[screen->statusBro].gear[1] != 0xFF)
    {
        /* raised by 6 with flag 0x222 and by 5 more with flag 0x220 */
        s32 y = 0x6C - test_flag(gSaveData->roomFlags, NULL, 0x220) * 5 -
                test_flag(gSaveData->roomFlags, NULL, 0x222) * 6;

        oam = draw_sprite(oam, 0xD, y, 0, 0, 0,
                          (u16)(0x1DA + gRowTable[gParty->bros[screen->statusBro].gear[1]].wearers11), 2, 2,
                          0, 0);
    }
    if (gParty->bros[screen->statusBro].gear[0] != 0xFF)
    {
        u8 f222 = test_flag(gSaveData->roomFlags, NULL, 0x222);
        s32 y = 0x72 - f222 * 6;

        oam = draw_sprite(oam, 0xD, y, 0, 0, 0, 0x1DA, 2, 2, 0, 0);
    }
    if (gParty->bros[screen->statusBro].gear[2] != 0xFF)
        oam = draw_sprite(oam, 0xD, 0x77, 0, 0, 0, 0x1DE, 2, 2, 0, 0);
    return oam;
}

/* Draws up to two blocks of 8x8 sprites, two rows high, for the window object. Block r is
 * (obj[0x1C1 + r] >> 3) tiles wide at (obj[0x1C3 + r], obj[0x1C5 + r]); its tiles are taken from
 * the end of the sprite tile area, the second block below the first. A block is skipped when its
 * width byte and its pointer at obj+0x258 are both zero. obj[0x1BE] 0 or 0xFF draws nothing. */
u16 *screen_helpers_obj_draw_grid(struct PauseMenu *obj, u16 *oam)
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
                    oam = draw_sprite(oam, (s16)(col * 8 + obj->labelX[block]),
                                      (s16)(obj->labelY[block] + row * 8), 0, 0, 0,
                                      (u16)(base + row * (obj->labelWidth[block] >> 3) + col), 0, 0, 0, 0);
                }
            }
        }
    }
    return oam;
}

/* Added to the VRAM address of a text to get the address of its buffer. */
#define TEXT_VRAM_BASE(s) ((s)->script->text->obj->bufferOffset)

/* The 42 page titles of one language. */
struct ScreenTextList
{
    u8 *text[42];
};

extern struct ScreenTextList *gScreenRedrawLangList[];

/* One step of the screen's slider. State 1 moves it down to 0 (then state 2, result 1),
 * state 3 moves it up to 0x60 (past 0x5F: state 0, result 2). The speed grows by one per
 * step while the phase is 0, shrinks while it is 6; reaching 8 advances the phase. */
u32 obj_slide_step(struct PauseMenu *obj)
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
u32 bg_layer_step(struct PauseMenu *screen, struct BgLayer *layer, u8 bg)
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
static inline void win0v_follow_layer(struct PauseMenu *obj)
{
    s32 pos = obj->layers[1].pos;
    u16 h = pos < 0 ? -pos : pos;

    if (pos <= 0)
        gWin0VShadow = h;
    else
        gWin0VShadow = ((0xA0 - h) << 8) | 0xA0;
}

/* Opens and closes the pages of the menu (PAUSE_SLIDE_...): slides the slider and the
 * BG1/BG2 layers in or out, opens the windows and sets up the background registers, then copies
 * the layers' scroll values and the screen's DISPCNT into the shadows. */
void menu_transition_step(struct PauseMenu *obj)
{
    u32 slide;
    vu16 *win;
    vu16 *ofs;

    switch (obj->page)
    {
    case PAUSE_PAGE_OVERVIEW:
        obj->layers[2].x = 0;
        obj->layers[2].pos = 0;
        obj->layers[1].x = 0;
        obj->layers[1].pos = 0;
        obj->layers[0].x = 0;
        obj->layers[0].pos = 0x60;
        {
            vu16 *cnt = &gBg3CntShadow;

            *cnt = ((obj->bgBase[0] >> 11) << 8) | 3;
            cnt--;
            *cnt = ((obj->bgBase[1] >> 11) << 8) | 2;
        }
        gBg0CntShadow = 0x1A08;
        obj->dispcnt = 0x1D40;
        obj->transActive = 0;
        break;
    case PAUSE_SLIDE_ITEMS:
        obj->transTicks++;
        slide = obj_slide_step(obj);
        bg_layer_step(obj, &obj->layers[1], 2);
        bg_layer_step(obj, &obj->layers[2], 1);
        win0v_follow_layer(obj);
        switch (slide)
        {
        case 1:
            obj->page = PAUSE_PAGE_ITEMS;
            obj->dispcnt = 0x1F40;
            break;
        case 2:
            obj->page = PAUSE_PAGE_OVERVIEW;
            obj->dispcnt = 0x1D40;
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
        *(vu16 *)0x0200000E = ((obj->bgBase[0] >> 11) << 8) | 3;
        *(vu16 *)0x0200000C = ((obj->layers[1].charBase >> 11) << 8) | 2;
        *(vu16 *)0x0200000A = ((obj->layers[2].charBase >> 11) << 8) | 2;
        obj->dispcnt = 0x1F40;
        obj->transActive = 0;
        break;
    case PAUSE_SLIDE_GEAR:
        obj->transTicks++;
        slide = obj_slide_step(obj);
        bg_layer_step(obj, &obj->layers[1], 2);
        bg_layer_step(obj, &obj->layers[2], 1);
        win0v_follow_layer(obj);
        switch (slide)
        {
        case 1:
            obj->page = PAUSE_PAGE_GEAR;
            win = &gWin0HShadow;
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
            gDispStatShadow |= 8;
            REG_IE |= 1;
            REG_IF |= 1;
            REG_IME = 1;
            break;
        case 2:
            obj->page = PAUSE_PAGE_OVERVIEW;
            obj->dispcnt = 0x1D40;
            break;
        }
        break;
    case PAUSE_SLIDE_STATUS:
        obj->transTicks++;
        slide = obj_slide_step(obj);
        bg_layer_step(obj, &obj->layers[1], 2);
        bg_layer_step(obj, &obj->layers[2], 1);
        win0v_follow_layer(obj);
        switch (slide)
        {
        case 1:
            obj->page = PAUSE_PAGE_STATUS;
            win = &gWin0HShadow;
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
            gDispStatShadow |= 8;
            REG_IE |= 1;
            REG_IF |= 1;
            REG_IME = 1;
            break;
        case 2:
            obj->page = PAUSE_PAGE_OVERVIEW;
            obj->dispcnt = 0x1D40;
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
        *(vu16 *)0x0200000E = ((obj->bgBase[0] >> 11) << 8) | 3;
        *(vu16 *)0x0200000C = ((obj->layers[1].charBase >> 11) << 8) | 2;
        *(vu16 *)0x0200000A = ((obj->layers[2].charBase >> 11) << 8) | 2;
        obj->dispcnt = 0x7F40;
        obj->transActive = 0;
        break;
    case PAUSE_SLIDE_MAP:
        obj->transTicks++;
        slide = obj_slide_step(obj);
        bg_layer_step(obj, &obj->layers[1], 2);
        bg_layer_step(obj, &obj->layers[2], 1);
        if (test_flag(gSaveData->roomFlags, NULL, 0x226))
            bg_layer_step(obj, &obj->layers[3], 0);
        win0v_follow_layer(obj);
        switch (slide)
        {
        case 1:
            obj->page = PAUSE_PAGE_MAP;
            if (test_flag(gSaveData->roomFlags, NULL, 0x226))
                obj->dispcnt = 0x1F40;
            else
                obj->dispcnt = 0x1E40;
            break;
        case 2:
            obj->page = PAUSE_PAGE_OVERVIEW;
            MEM_FILL(0, (void *)0x06008000, 0x7800);
            obj->redraw = 1;
            obj->dispcnt = 0x1D40;
            break;
        }
        break;
    case PAUSE_PAGE_MAP:
    {
        vu16 *cnt;

        obj->layers[2].x = 0;
        obj->layers[2].pos = 0;
        obj->layers[1].x = 0;
        obj->layers[1].pos = 0;
        obj->layers[0].x = 0;
        obj->layers[0].pos = 0;
        gBg3CntShadow = ((obj->bgBase[0] >> 11) << 8) | 3;
        cnt = &gBg2CntShadow;
        *cnt = ((obj->layers[1].charBase >> 11) << 8) | 0xA;
        cnt--;
        *cnt = (((obj->layers[2].charBase >> 11) & 0x1F) << 8) | 0xA;
        if (test_flag(gSaveData->roomFlags, NULL, 0x226))
        {
            gBg0CntShadow = (((obj->layers[3].charBase >> 11) & 0x1F) << 8) | 0xA;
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

    if (test_flag(gSaveData->roomFlags, NULL, 0x226))
    {
        ofs = &gBg0HOfsShadow;
        *ofs = (u8)obj->layers[3].x;
        ofs++;
        *ofs = (u8)obj->layers[3].pos;
    }
    ofs = &gBg1HOfsShadow;
    *ofs = (u8)obj->layers[2].x;
    ofs++;
    *ofs = (u8)obj->layers[2].pos;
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

/* Redraws a part of a menu screen per frame while redraw is set: 2 frees the text buffers of
 * the page, 3 allocates them and maps them into the tilemap, 1 draws the page's texts
 * into them (redrawStep counts the frames of that). Then queues the tilemap for VRAM. */
void screen_pending_redraw(struct PauseMenu *screen)
{
    struct Room *room = (struct Room *)screen->task.parent;

    switch (screen->page)
    {
    case PAUSE_PAGE_OVERVIEW:
    {
        u32 step = screen->redraw;

        if (step == 1)
        {
            struct ScreenTextList *texts = gScreenRedrawLangList[gSys.lang];

            MEM_FILL(0, screen->textA, 0xA20);
            if (!test_flag(gSaveData->roomFlags, NULL, 0x225) && screen->row == screen->rowCount)
                draw_text(screen->textA, 0x1B, 0, 6, texts->text[screen->row + step], step);
            else
                draw_text(screen->textA, 0x1B, 0, 6, texts->text[screen->row], 1);
            dma_copy_or_queue(screen->textA, screen->textA - TEXT_VRAM_BASE(screen), 0xA20, 0x20, 0);
        }
        else if (step == 2)
        {
            MEM_FILL(0, screen->textA, 0xA20);
            free_list_move(screen->textHeap, (u32)(screen->textA - TEXT_VRAM_BASE(screen)));
            MEM_FILL(0, screen->textMap, 0x800);
        }
        else if (step == 3)
        {
            screen->textA = (u8 *)free_list_alloc(screen->textHeap, 0xA20) + TEXT_VRAM_BASE(screen);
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
            free_list_move(screen->textHeap, (u32)(screen->textB - TEXT_VRAM_BASE(screen)));
            fill_tile_rect(screen->textMap, 0x30, 8, 0x12, 9, 0, 0);
        }
        else if (screen->redraw == 3)
        {
            screen->textB = (u8 *)free_list_alloc(screen->textHeap, 0x1440) + TEXT_VRAM_BASE(screen);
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
                if (screen->itemList == 0 && screen->itemCount[0] != 0)
                    draw_text(screen->textA, 0x1B, 0, 6,
                              gItemTable[screen->items[screen->itemPick[screen->itemList] & 0x7F]]
                                  .names[gSys.lang][1],
                              1);
                else if (screen->itemList == 1 && screen->itemCount[1] != 0)
                    draw_text(screen->textA, 0x1B, 0, y,
                              gSymbolTable[screen->symbols[screen->itemPick[screen->itemList] & 0x7F]]
                                  .names[gSys.lang][1],
                              1);
                else if (screen->itemList == 2 && screen->itemCount[2] != 0)
                    draw_text(screen->textA, 0x1B, 0, y,
                              gStringTable12[screen->pieces[screen->itemPick[screen->itemList] & 0x7F]]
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
                u8 ids[3] = { screen->items[idx], screen->symbols[idx], screen->pieces[idx] };

                if (screen->itemList == 0)
                {
                    if ((screen->itemPick[screen->itemList] & 0x80) &&
                        screen->itemRow[screen->itemList] != row)
                        pal = 3;
                    if (!room->together)
                    {
                        savedHp = gParty->bros[room->leader ^ 1].hp;
                        gParty->bros[room->leader ^ 1].hp = 0;
                    }
                    if (text_slot_status(ids[screen->itemList]) == 0xFF)
                        pal = 3;
                    if (gParty->bros[room->leader ^ 1].hp == 0)
                        gParty->bros[room->leader ^ 1].hp = savedHp;
                    if (!(gItemTable[ids[screen->itemList]].flags4 & 1))
                        pal = 3;
                }
                if (screen->itemList == 0)
                {
                    if (screen->redrawStep == 1)
                        vram_slots_draw_number(screen->textB, 0x12, 0x90, row * 11,
                                               gParty->items[ids[screen->itemList]], pal, 1, NULL);
                    if (screen->redrawStep == 2)
                        draw_text(screen->textB, 0x12, 0x20, row * 11,
                                  gItemTable[ids[screen->itemList]].names[*lang][0], pal);
                }
                else if (screen->itemList == 1)
                {
                    if (screen->redrawStep == 2)
                        draw_text(screen->textB, 0x12, 0x20, row * 11,
                                  gSymbolTable[ids[screen->itemList]].names[*lang][0], pal);
                }
                else if (screen->itemList == 2)
                {
                    if (screen->redrawStep == 1)
                        vram_slots_draw_number(screen->textB, 0x12, 0x90, row * 11,
                                               gParty->pieces[ids[screen->itemList]], pal, 1, NULL);
                    if (screen->redrawStep == 2)
                        draw_text(screen->textB, 0x12, 0x20, row * 11,
                                  gStringTable12[ids[screen->itemList]].names[*lang][0], pal);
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
            free_list_move(screen->textHeap, (u32)(screen->textA - TEXT_VRAM_BASE(screen)));
            MEM_FILL(0, screen->textB, 0x1440);
            free_list_move(screen->textHeap, (u32)(screen->textB - TEXT_VRAM_BASE(screen)));
            MEM_FILL(0, screen->textMap, 0x800);
        }
        else if (step == 3)
        {
            screen->textA = (u8 *)free_list_alloc(screen->textHeap, 0xA20) + TEXT_VRAM_BASE(screen);
            MEM_FILL(0, screen->textA, 0xA20);
            MEM_FILL(0, screen->textA - TEXT_VRAM_BASE(screen), 0xA20);
            fill_tile_rect(screen->textMap, 0x10, 0x88, 0x1B, 3,
                           vram_tile_index((u32)(screen->textA - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
            screen->textB = (u8 *)free_list_alloc(screen->textHeap, 0x1440) + TEXT_VRAM_BASE(screen);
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
            free_list_move(screen->textHeap, (u32)(screen->textB - TEXT_VRAM_BASE(screen)));
            fill_tile_rect(screen->textMap, 0x58, 0, 0x11, 0xC, 0, 0);
            MEM_FILL(0, screen->textC, 0x680);
            free_list_move(screen->textHeap, (u32)(screen->textC - TEXT_VRAM_BASE(screen)));
            fill_tile_rect(screen->textMap, 0x10, 0x78, 0x1A, 2, 0, 0);
        }
        else if (step == 3)
        {
            screen->textB = (u8 *)free_list_alloc(screen->textHeap, 0x1980) + TEXT_VRAM_BASE(screen);
            MEM_FILL(0, screen->textB, 0x1980);
            MEM_FILL(0, screen->textB - TEXT_VRAM_BASE(screen), 0x1980);
            fill_tile_rect(screen->textMap, 0x58, 0, 0x11, 0xC,
                           vram_tile_index((u32)(screen->textB - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
            screen->textC = (u8 *)free_list_alloc(screen->textHeap, 0x680) + TEXT_VRAM_BASE(screen);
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
            u8 worn[3] = { gParty->bros[screen->gearBro].gear[1], gParty->bros[screen->gearBro].gear[0],
                           gParty->bros[screen->gearBro].gear[2] };
            u8 wornOther[3] = { gParty->bros[screen->gearBro ^ 1].gear[1],
                                gParty->bros[screen->gearBro ^ 1].gear[0],
                                gParty->bros[screen->gearBro ^ 1].gear[2] };
            u8 *counts[3] = { gParty->gearCount, gParty->gearCCount, gParty->gear8Count };
            u8 icons[3] = { gRowTable[gParty->bros[screen->gearBro].gear[1]].stat2,
                            gRowTableC[gParty->bros[screen->gearBro].gear[0]].stat2,
                            gRowTable8[gParty->bros[screen->gearBro].gear[2]].stat };
            u8 *names[3] = { gRowTable[gParty->bros[screen->gearBro].gear[1]].names[gSysLang][0],
                             gRowTableC[gParty->bros[screen->gearBro].gear[0]].names[gSysLang][0],
                             gRowTable8[gParty->bros[screen->gearBro].gear[2]].names[gSysLang][0] };
            u8 *descs[3] = { gRowTable[gParty->bros[screen->gearBro].gear[1]].names[gSysLang][1],
                             gRowTableC[gParty->bros[screen->gearBro].gear[0]].names[gSysLang][1],
                             gRowTable8[gParty->bros[screen->gearBro].gear[2]].names[gSysLang][1] };
            u8 *lists[3]; /* owned item ids of each gear page, indexed by gearMode & 0x7F */

            lists[0] = screen->gear;
            lists[1] = screen->gearC;
            lists[2] = screen->gear8;
            if (screen->redrawStep == 2)
            {
                MEM_FILL(0, screen->textA, 0xA20);
                if (screen->gearList & 0x80)
                {
                    if ((screen->gearList & 0x7F) == 0)
                    {
                        const struct GearRow *e =
                            &gRowTable[lists[screen->gearList & 0x7F][screen->gearCursor]];

                        if ((e->wearers11 >> screen->gearBro) & 1)
                            draw_text(screen->textA, 0x1B, 0, 6, e->names[gSysLang][1], 1);
                    }
                    else if ((screen->gearList & 0x7F) == 1)
                    {
                        draw_text(
                            screen->textA, 0x1B, 0, 6,
                            gRowTableC[lists[screen->gearList & 0x7F][screen->gearCursor]].names[gSysLang][1],
                            1);
                    }
                    else if ((screen->gearList & 0x7F) == 2)
                    {
                        draw_text(
                            screen->textA, 0x1B, 0, 6,
                            gRowTable8[lists[screen->gearList & 0x7F][screen->gearCursor]].names[gSysLang][1],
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
                if (screen->gearList & 0x80)
                {
                    s32 idx;
                    s32 row;
                    u8 *lang;
                    u8 id;

                    if (screen->gearCursor + screen->gearScroll < screen->gearCount[screen->gearList & 0x7F])
                        idx = screen->gearCursor + screen->gearScroll;
                    else
                        idx = screen->gearScroll -
                              (screen->gearCount[screen->gearList & 0x7F] - screen->gearCursor);
                    if (!(worn[screen->gearList & 0x7F] & 0x80))
                        draw_text(screen->textB, 0x11, 0x20, 7, names[screen->gearList & 0x7F], 5);
                    for (row = 0, lang = &gSysLang; row < (screen->gearCount[screen->gearList & 0x7F] > 5
                                                               ? 6
                                                               : screen->gearCount[screen->gearList & 0x7F]);
                         row++)
                    {
                        s32 pal = 1;

                        if ((screen->gearList & 0x7F) == 0)
                            id = screen->gear[idx];
                        else if ((screen->gearList & 0x7F) == 1)
                            id = screen->gearC[idx];
                        else if ((screen->gearList & 0x7F) == 2)
                            id = screen->gear8[idx];
                        if (!room->together && room->leader != screen->gearBro)
                            pal = 3;
                        if (counts[screen->gearList & 0x7F][id] == 1 &&
                            wornOther[screen->gearList & 0x7F] == id)
                            pal = 3;
                        if ((screen->gearList & 0x7F) == 0)
                        {
                            if (!((gRowTable[id].wearers11 >> screen->gearBro) & 1))
                                pal = 3;
                            vram_slots_draw_number(screen->textB, 0x11, 0x80, row * 11 + 0x18,
                                                   gParty->gearCount[id], pal, 1, NULL);
                            draw_text(screen->textB, 0x11, 0x18, row * 11 + 0x18,
                                      gRowTable[id].names[*lang][0], pal);
                        }
                        else if ((screen->gearList & 0x7F) == 1)
                        {
                            vram_slots_draw_number(screen->textB, 0x11, 0x80, row * 11 + 0x18,
                                                   gParty->gearCCount[id], pal, 1, NULL);
                            draw_text(screen->textB, 0x11, 0x18, row * 11 + 0x18,
                                      gRowTableC[id].names[*lang][0], pal);
                        }
                        else if ((screen->gearList & 0x7F) == 2)
                        {
                            draw_text(screen->textB, 0x11, 0x18, row * 11 + 0x18,
                                      gRowTable8[id].names[*lang][0], pal);
                        }
                        idx--;
                        if (idx < 0)
                            idx = screen->gearCount[screen->gearList & 0x7F] - 1;
                    }
                }
                else
                {
                    if (!(gParty->bros[screen->gearBro].gear[1] & 0x80))
                        draw_text(screen->textB, 0x11, 0x20,
                                  0x27 - test_flag(gSaveData->roomFlags, NULL, 0x220) * 16 -
                                      test_flag(gSaveData->roomFlags, NULL, 0x222) * 8,
                                  gRowTable[gParty->bros[screen->gearBro].gear[1]].names[gSys.lang][0], 5);
                    if (test_flag(gSaveData->roomFlags, NULL, 0x220) &&
                        !(gParty->bros[screen->gearBro].gear[0] & 0x80))
                        draw_text(screen->textB, 0x11, 0x20,
                                  0x37 - test_flag(gSaveData->roomFlags, NULL, 0x222) * 16,
                                  gRowTableC[gParty->bros[screen->gearBro].gear[0]].names[gSys.lang][0], 5);
                    if (test_flag(gSaveData->roomFlags, NULL, 0x222) &&
                        !(gParty->bros[screen->gearBro].gear[2] & 0x80))
                        draw_text(screen->textB, 0x11, 0x20, 0x3F,
                                  gRowTable8[gParty->bros[screen->gearBro].gear[2]].names[gSys.lang][0], 5);
                }
                dma_copy_or_queue(screen->textB, screen->textB - TEXT_VRAM_BASE(screen), 0x1980, 0x20, 0);
            }
            if (screen->redrawStep == 2)
            {
                MEM_FILL(0, screen->textC, 0x680);
                if (screen->gearList & 0x80)
                {
                    u8 icon = 0xFF;

                    if ((screen->gearList & 0x7F) == 0)
                    {
                        if ((gRowTable[lists[screen->gearList & 0x7F][screen->gearCursor]].wearers11 >>
                             screen->gearBro) &
                            1)
                            icon = gRowTable[lists[screen->gearList & 0x7F][screen->gearCursor]].stat2;
                    }
                    else if ((screen->gearList & 0x7F) == 1)
                    {
                        icon = gRowTableC[lists[screen->gearList & 0x7F][screen->gearCursor]].stat2;
                    }
                    else if ((screen->gearList & 0x7F) == 2)
                    {
                        icon = gRowTable8[lists[screen->gearList & 0x7F][screen->gearCursor]].stat;
                    }
                    if (icon <= 0x63)
                    {
                        u8 x = gTileInfoTbl[icon].unk4 ? 0x80 : 0x6B;

                        if (icon != icons[screen->gearList & 0x7F])
                            draw_text(screen->textC, 0x1A, x, 2, gTileInfoTbl[icon].names[gSys.lang][0], 5);
                    }
                }
                if (worn[screen->gearList & 0x7F] != 0xFF && icons[screen->gearList & 0x7F] <= 0x63)
                {
                    u8 x = gTileInfoTbl[icons[screen->gearList & 0x7F]].unk4 ? 0x18 : 3;

                    draw_text(screen->textC, 0x1A, x, 2,
                              gTileInfoTbl[icons[screen->gearList & 0x7F]].names[gSys.lang][0], 5);
                }
                dma_copy_or_queue(screen->textC, screen->textC - TEXT_VRAM_BASE(screen), 0x680, 0x20, 0);
            }
        }
        else if (step == 2)
        {
            MEM_FILL(0, screen->textA, 0xA20);
            free_list_move(screen->textHeap, (u32)(screen->textA - TEXT_VRAM_BASE(screen)));
            MEM_FILL(0, screen->textB, 0x1980);
            free_list_move(screen->textHeap, (u32)(screen->textB - TEXT_VRAM_BASE(screen)));
            MEM_FILL(0, screen->textC, 0x680);
            free_list_move(screen->textHeap, (u32)(screen->textC - TEXT_VRAM_BASE(screen)));
            MEM_FILL(0, screen->textMap, 0x800);
        }
        else if (step == 3)
        {
            screen->textA = (u8 *)free_list_alloc(screen->textHeap, 0xA20) + TEXT_VRAM_BASE(screen);
            MEM_FILL(0, screen->textA, 0xA20);
            MEM_FILL(0, screen->textA - TEXT_VRAM_BASE(screen), 0xA20);
            fill_tile_rect(screen->textMap, 0x10, 0x88, 0x1B, 3,
                           vram_tile_index((u32)(screen->textA - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
            screen->textB = (u8 *)free_list_alloc(screen->textHeap, 0x1980) + TEXT_VRAM_BASE(screen);
            MEM_FILL(0, screen->textB, 0x1980);
            MEM_FILL(0, screen->textB - TEXT_VRAM_BASE(screen), 0x1980);
            fill_tile_rect(screen->textMap, 0x58, 0, 0x11, 0xC,
                           vram_tile_index((u32)(screen->textB - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
            screen->textC = (u8 *)free_list_alloc(screen->textHeap, 0x680) + TEXT_VRAM_BASE(screen);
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
            free_list_move(screen->textHeap, (u32)(screen->textB - TEXT_VRAM_BASE(screen)));
            fill_tile_rect(screen->textMap, 8, 0x58, 0xF, 6, 0, 0);
        }
        else if (screen->redraw == 3)
        {
            screen->textB = (u8 *)free_list_alloc(screen->textHeap, 0xB40) + TEXT_VRAM_BASE(screen);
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
            if (gParty->bros[screen->statusBro].gear[1] != 0xFF)
                draw_text(screen->textB, 0xF, 0x10,
                          0x12 - test_flag(gSaveData->roomFlags, NULL, 0x220) * 5 -
                              test_flag(gSaveData->roomFlags, NULL, 0x222) * 6,
                          gRowTable[gParty->bros[screen->statusBro].gear[1]].names[gSys.lang][0], 5);
            if (gParty->bros[screen->statusBro].gear[0] != 0xFF)
                draw_text(screen->textB, 0xF, 0x10,
                          0x12 - status_row_shift(test_flag(gSaveData->roomFlags, NULL, 0x222)),
                          gRowTableC[gParty->bros[screen->statusBro].gear[0]].names[gSys.lang][0], 5);
            if (gParty->bros[screen->statusBro].gear[2] != 0xFF)
                draw_text(screen->textB, 0xF, 0x10, 0x1D,
                          gRowTable8[gParty->bros[screen->statusBro].gear[2]].names[gSys.lang][0], 5);
            dma_copy_or_queue(screen->textB, screen->textB - TEXT_VRAM_BASE(screen), 0xB40, 0x20, 0);
        }
        else if (step == 2)
        {
            MEM_FILL(0, screen->textA, 0xA20);
            free_list_move(screen->textHeap, (u32)(screen->textA - TEXT_VRAM_BASE(screen)));
            MEM_FILL(0, screen->textB, 0xB40);
            free_list_move(screen->textHeap, (u32)(screen->textB - TEXT_VRAM_BASE(screen)));
            MEM_FILL(0, screen->textMap, 0x800);
        }
        else if (step == 3)
        {
            screen->textA = (u8 *)free_list_alloc(screen->textHeap, 0xA20) + TEXT_VRAM_BASE(screen);
            MEM_FILL(0, screen->textA, 0xA20);
            MEM_FILL(0, screen->textA - TEXT_VRAM_BASE(screen), 0xA20);
            fill_tile_rect(screen->textMap, 0x10, 0x88, 0x1B, 3,
                           vram_tile_index((u32)(screen->textA - TEXT_VRAM_BASE(screen))) | 0xE000, 1);
            screen->textB = (u8 *)free_list_alloc(screen->textHeap, 0xB40) + TEXT_VRAM_BASE(screen);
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
