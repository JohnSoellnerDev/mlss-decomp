/* agbcc: -fno-builtin */
/* The pages of the pause menu: the sprites of the gear, the status and the map page, how a page slides in and out, and
 * the texts of all pages. */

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

/* Draws the gear page: the icon on its way to the bro, then either the open list, with who wears what and how the gear
   under the cursor would change the stats, or the kinds of gear with the stats they raise. */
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
        oam = draw_sprite(oam, 0x60, 0, 0, 2, 2, (u16)(GEAR_LIST(menu) * 8 + TILE_GEAR_LISTS), 2, 2, 0, 0);
    }
    else
    {
        /* the more kinds there are, the higher the first one */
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

/* Draws the status page of a bro: what he can do (hammer, hand power), his level, HP, BP and stats, the experience he
   has and still needs, and what he wears. */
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
    if (GAME_FLAG(FLAG_HAND(menu->statusBro)))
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

/* What pause_slider_step returns once the slider has got to its place */
#define SLIDE_AT_PAGE 1
#define SLIDE_AT_OVERVIEW 2

/* Where the slider rests on the overview */
#define SLIDER_REST 0x60

/* BgLayer.state of the other layers: a layer slides out, gets another picture and slides in again. */
enum LayerState
{
    LAYER_RESTS,
    LAYER_LEAVES,
    LAYER_CHANGES,
    LAYER_RETURNS
};

/* One step of the screen's slider. State 1 moves it down to 0 (then state 2, result 1),
 * state 3 moves it up to 0x60 (past 0x5F: state 0, result 2). The speed grows by one per
 * step while the phase is 0, shrinks while it is 6; reaching 8 advances the phase. */
/* The slider gets faster, moves on at 8 pixels per frame, and slows down again. */
#define SLIDER_CHANGE_SPEED(menu)                                  \
    if ((menu)->slidePhase == 0)                                   \
        (menu)->slideSpeed++;                                      \
    else if ((menu)->slidePhase == 6)                              \
        (menu)->slideSpeed--;                                      \
    if ((menu)->slideSpeed <= 0)                                   \
        (menu)->slideSpeed = 1;                                    \
    else if ((menu)->slideSpeed == 8 && ++(menu)->slidePhase == 6) \
    (menu)->slideSpeed = 7

/* One step of the slider. Returns SLIDE_AT_... once it has got to its place. */
u32 pause_slider_step(struct PauseMenu *menu)
{
    u32 result = 0;
    struct BgLayer *slide = menu->layers;

    if (slide->state == SLIDE_OVERVIEW)
        return 0;

    switch (slide->state)
    {
    case SLIDE_TO_PAGE:
        if (slide->pos > 0)
        {
            if (slide->pos - menu->slideSpeed < 0)
                slide->pos = 0;
            else
                slide->pos -= menu->slideSpeed;
            SLIDER_CHANGE_SPEED(menu);
        }
        else
        {
            menu->slideSpeed = 0x80;
            menu->layers->state = SLIDE_PAGE;
            result = SLIDE_AT_PAGE;
        }
        break;
    case SLIDE_TO_OVERVIEW:
        if (slide->pos < SLIDER_REST)
        {
            slide->pos += menu->slideSpeed;
            if (menu->layers->pos > SLIDER_REST)
                menu->layers->pos = SLIDER_REST;
            SLIDER_CHANGE_SPEED(menu);
        }
        else
        {
            menu->slideSpeed = 0x80;
            menu->layers->state = SLIDE_OVERVIEW;
            result = SLIDE_AT_OVERVIEW;
        }
        break;
    }
    return result;
}

/* One step of a layer that changes its picture. Returns 1 once it rests again. */
u32 pause_layer_step(struct PauseMenu *menu, struct BgLayer *layer, u8 bg)
{
    u32 result = 0;

    switch (layer->state)
    {
    case LAYER_LEAVES:
        if (layer->target == 0)
        {
            if (++layer->pos > layer->step)
                layer->state = LAYER_CHANGES;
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
            layer->state = LAYER_CHANGES;
        }
        break;
    case LAYER_CHANGES:
    {
        u16 bank = layer->charBase > 0x8000 ? 0x8000 : 0;
        u16 *disp;

        layer->state = LAYER_RETURNS;
        layer->pos = layer->end;
        if (layer->on)
        {
            if (layer->pos == 0 && (*(disp = &menu->dispcnt) & (0x100 << bg)))
            {
                *disp -= 0x100 << bg;
                layer->state = LAYER_RESTS;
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
    case LAYER_RETURNS:
        if ((layer->end > 0 && layer->pos > 0) || (layer->end < 0 && layer->pos < 0))
        {
            layer->pos += layer->stepBack;
            if ((layer->end > 0 && layer->pos <= 0) || (layer->end < 0 && layer->pos >= 0))
                layer->pos = 0;
        }
        else
        {
            layer->state = LAYER_RESTS;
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
/* All layers stand where they belong; the slider hides BG3 on the overview. */
#define LAYERS_TO_REST(menu, slider) \
    (menu)->layers[2].x = 0;         \
    (menu)->layers[2].pos = 0;       \
    (menu)->layers[1].x = 0;         \
    (menu)->layers[1].pos = 0;       \
    (menu)->layers[0].x = 0;         \
    (menu)->layers[0].pos = (slider)

#define SLIDE_LAYERS(menu, slide)                  \
    (menu)->transTicks++;                          \
    (slide) = pause_slider_step(menu);             \
    pause_layer_step(menu, &(menu)->layers[1], 2); \
    pause_layer_step(menu, &(menu)->layers[2], 1)

/* The picture of the bro on the gear and the status page is cut out by two windows: a circle (WIN0, whose edges change in
 * each line) and a box below it. */
#define BRO_WINDOWS_ON()                                                 \
    REG_BUF_WIN0H = WIN_RANGE(8, 0x49);                                  \
    REG_BUF_WIN0V = WIN_RANGE(0x10, 0x51);                               \
    REG_BUF_WIN1H = WIN_RANGE(0, 0x50);                                  \
    REG_BUF_WIN1V = WIN_RANGE(0, 0x59);                                  \
    REG_BUF_WININ = WIN_BG0 | WIN_BG3 | WIN_OBJ | WIN_OTHER(WIN_BG_ALL); \
    REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ | WIN_OTHER(WIN_BG_ALL | WIN_OBJ)

#define CIRCLE_WINDOW_ON()                                         \
    set_irq_callback(IRQ_SLOT_VBLANK, pause_circle_window_vblank); \
    REG_IME = 0;                                                   \
    REG_BUF_DISPSTAT |= DISPSTAT_VBLANK_IRQ;                       \
    REG_IE |= IRQ_VBLANK;                                          \
    REG_IF |= IRQ_VBLANK;                                          \
    REG_IME = 1

/* Slides a page of the menu in or out (PAUSE_SLIDE_...), or sets the registers of the page that is open. */
void pause_transition_step(struct PauseMenu *menu)
{
    u32 slide;

    switch (menu->page)
    {
    case PAUSE_PAGE_OVERVIEW:
        LAYERS_TO_REST(menu, SLIDER_REST);
        REG_BUF_BG3CNT = PAUSE_BGCNT(menu->bgBase[0], 3);
        REG_BUF_BG2CNT = PAUSE_BGCNT(menu->bgBase[1], 2);
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(26);
        menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG2_ON);
        menu->transActive = 0;
        break;
    case PAUSE_SLIDE_ITEMS:
        SLIDE_LAYERS(menu, slide);
        win0v_follow_layer(menu);
        switch (slide)
        {
        case SLIDE_AT_PAGE:
            menu->page = PAUSE_PAGE_ITEMS;
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON);
            break;
        case SLIDE_AT_OVERVIEW:
            menu->page = PAUSE_PAGE_OVERVIEW;
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG2_ON);
            break;
        }
        break;
    case PAUSE_PAGE_ITEMS:
        LAYERS_TO_REST(menu, 0);
        REG_BUF_BG3CNT = PAUSE_BGCNT(menu->bgBase[0], 3);
        REG_BUF_BG2CNT = PAUSE_BGCNT(menu->layers[1].charBase, 2);
        REG_BUF_BG1CNT = PAUSE_BGCNT(menu->layers[2].charBase, 2);
        menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON);
        menu->transActive = 0;
        break;
    case PAUSE_SLIDE_GEAR:
        SLIDE_LAYERS(menu, slide);
        win0v_follow_layer(menu);
        switch (slide)
        {
        case SLIDE_AT_PAGE:
            menu->page = PAUSE_PAGE_GEAR;
            BRO_WINDOWS_ON();
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON |
                                          DISPCNT_WIN1_ON);
            CIRCLE_WINDOW_ON();
            break;
        case SLIDE_AT_OVERVIEW:
            menu->page = PAUSE_PAGE_OVERVIEW;
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG2_ON);
            break;
        }
        break;
    case PAUSE_SLIDE_STATUS:
        SLIDE_LAYERS(menu, slide);
        win0v_follow_layer(menu);
        switch (slide)
        {
        case SLIDE_AT_PAGE:
            menu->page = PAUSE_PAGE_STATUS;
            BRO_WINDOWS_ON();
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON |
                                          DISPCNT_WIN1_ON);
            CIRCLE_WINDOW_ON();
            break;
        case SLIDE_AT_OVERVIEW:
            menu->page = PAUSE_PAGE_OVERVIEW;
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG2_ON);
            break;
        }
        break;
    case PAUSE_PAGE_GEAR:
    case PAUSE_PAGE_STATUS:
        LAYERS_TO_REST(menu, 0);
        REG_BUF_BG3CNT = PAUSE_BGCNT(menu->bgBase[0], 3);
        REG_BUF_BG2CNT = PAUSE_BGCNT(menu->layers[1].charBase, 2);
        REG_BUF_BG1CNT = PAUSE_BGCNT(menu->layers[2].charBase, 2);
        menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON |
                                      DISPCNT_WIN1_ON);
        menu->transActive = 0;
        break;
    case PAUSE_SLIDE_MAP:
        SLIDE_LAYERS(menu, slide);
        if (GAME_FLAG(FLAG_MAP_BG0))
            pause_layer_step(menu, &menu->layers[3], 0);
        win0v_follow_layer(menu);
        switch (slide)
        {
        case SLIDE_AT_PAGE:
            menu->page = PAUSE_PAGE_MAP;
            if (GAME_FLAG(FLAG_MAP_BG0))
                menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON);
            else
                menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG1_ON | DISPCNT_BG2_ON);
            break;
        case SLIDE_AT_OVERVIEW:
            menu->page = PAUSE_PAGE_OVERVIEW;
            MEM_FILL(0, (void *)(VRAM + 0x8000), 0x7800);
            menu->redraw = PAUSE_REDRAW_TEXTS;
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG2_ON);
            break;
        }
        break;
    case PAUSE_PAGE_MAP:
        LAYERS_TO_REST(menu, 0);
        REG_BUF_BG3CNT = PAUSE_BGCNT(menu->bgBase[0], 3);
        REG_BUF_BG2CNT = PAUSE_BGCNT(menu->layers[1].charBase, BGCNT_PRIORITY(2) | BGCNT_CHARBASE(2));
        REG_BUF_BG1CNT =
            (((menu->layers[2].charBase >> 11) & 0x1F) << 8) | BGCNT_PRIORITY(2) | BGCNT_CHARBASE(2);
        if (GAME_FLAG(FLAG_MAP_BG0))
        {
            REG_BUF_BG0CNT =
                (((menu->layers[3].charBase >> 11) & 0x1F) << 8) | BGCNT_PRIORITY(2) | BGCNT_CHARBASE(2);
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

/* How far the badge moves up as long as there are no accessories */
static inline s32 status_row_shift(u8 set)
{
    return set * 6 - 6;
}

/* Redraws a part of a menu screen per frame while redraw is set: 2 frees the text buffers of
 * the page, 3 allocates them and maps them into the tilemap, 1 draws the page's texts
 * into them (redrawStep counts the frames of that). Then queues the tilemap for VRAM. */
/* The texts of a page are drawn in two frames. */
#define REDRAW_NEXT_STEP(menu)                              \
    if ((menu)->redrawStep == 0 || (menu)->redrawStep == 2) \
    {                                                       \
        (menu)->redraw = PAUSE_REDRAW_NONE;                 \
        (menu)->redrawStep = 0;                             \
    }                                                       \
    else                                                    \
    {                                                       \
        (menu)->redrawStep++;                               \
    }

/* Draws the texts of the page again, or frees or allocates their buffers, by redraw. */
void pause_texts_redraw(struct PauseMenu *menu)
{
    struct Room *room = (struct Room *)menu->task.parent;

    switch (menu->page)
    {
    case PAUSE_PAGE_OVERVIEW:
    {
        u32 step = menu->redraw;

        if (step == PAUSE_REDRAW_TEXTS)
        {
            struct PauseMenuTexts *texts = gPauseMenuTexts[gSys.lang];

            TEXT_CLEAR(menu->description, TEXT_AREA_DESCRIPTION);
            if (!GAME_FLAG(FLAG_MAP) && menu->row == menu->rowCount)
                draw_text(menu->description, 0x1B, 0, 6, texts->text[menu->row + step], step);
            else
                draw_text(menu->description, 0x1B, 0, 6, texts->text[menu->row], TEXT_NORMAL);
            TEXT_SHOW(menu, menu->description, TEXT_AREA_DESCRIPTION);
        }
        else if (step == PAUSE_REDRAW_FREE)
        {
            TEXT_FREE(menu, menu->description, TEXT_AREA_DESCRIPTION)
            MEM_FILL(0, menu->textMap, 0x800);
        }
        else if (step == PAUSE_REDRAW_ALLOC)
        {
            TEXT_ALLOC(menu, menu->description, TEXT_AREA_DESCRIPTION)
        }
        menu->redraw = PAUSE_REDRAW_NONE;
        break;
    }
    case PAUSE_SLIDE_ITEMS:
        if (menu->redraw == PAUSE_REDRAW_FREE)
        {
            TEXT_FREE(menu, menu->list, TEXT_AREA_ITEMS)
            TEXT_UNMAP(menu, TEXT_AREA_ITEMS);
        }
        else if (menu->redraw == PAUSE_REDRAW_ALLOC)
        {
            TEXT_ALLOC(menu, menu->list, TEXT_AREA_ITEMS)
        }
        menu->redraw = PAUSE_REDRAW_TEXTS;
        menu->redrawStep = 1;
        break;
    case PAUSE_PAGE_ITEMS:
    {
        u32 step = menu->redraw;

        if (step == PAUSE_REDRAW_TEXTS)
        {
            s32 idx = ITEM_PICK(menu) - menu->itemRow[menu->itemList];
            u8 y;
            s32 row;
            u8 *lang;

            if (idx < 0)
                idx = menu->itemCount[menu->itemList] + ITEM_PICK(menu) - menu->itemRow[menu->itemList];
            y = 6;
            if (menu->redrawStep == 1)
            {
                TEXT_CLEAR(menu->description, TEXT_AREA_DESCRIPTION);
                if (menu->itemList == PAUSE_ITEMS && menu->itemCount[PAUSE_ITEMS] != 0)
                    draw_text(menu->description, 0x1B, 0, 6,
                              gItemTable[menu->items[ITEM_PICK(menu)]].names[gSys.lang][1], TEXT_NORMAL);
                else if (menu->itemList == PAUSE_KEY_ITEMS && menu->itemCount[PAUSE_KEY_ITEMS] != 0)
                    draw_text(menu->description, 0x1B, 0, y,
                              gKeyItemTable[menu->keyItems[ITEM_PICK(menu)]].names[gSys.lang][1],
                              TEXT_NORMAL);
                else if (menu->itemList == PAUSE_BEANS && menu->itemCount[PAUSE_BEANS] != 0)
                    draw_text(menu->description, 0x1B, 0, y,
                              gBeanTable[menu->beans[ITEM_PICK(menu)]].names[gSys.lang][1], TEXT_NORMAL);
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
                    if ((menu->itemPick[menu->itemList] & ITEM_CHOSEN) &&
                        menu->itemRow[menu->itemList] != row)
                        pal = TEXT_GREYED;
                    if (!room->together)
                    {
                        savedHp = gParty->bros[room->leader ^ 1].hp;
                        gParty->bros[room->leader ^ 1].hp = 0;
                    }
                    if (item_find_target(ids[menu->itemList]) == ITEM_TARGET_NONE)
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
        else if (step == PAUSE_REDRAW_FREE)
        {
            TEXT_FREE(menu, menu->description, TEXT_AREA_DESCRIPTION)
            TEXT_FREE(menu, menu->list, TEXT_AREA_ITEMS)
            MEM_FILL(0, menu->textMap, 0x800);
        }
        else if (step == PAUSE_REDRAW_ALLOC)
        {
            TEXT_ALLOC(menu, menu->description, TEXT_AREA_DESCRIPTION)
            TEXT_ALLOC(menu, menu->list, TEXT_AREA_ITEMS)
        }
        REDRAW_NEXT_STEP(menu);
        break;
    }
    case PAUSE_SLIDE_GEAR:
    {
        u8 step = menu->redraw;

        if (step == PAUSE_REDRAW_FREE)
        {
            TEXT_FREE(menu, menu->list, TEXT_AREA_GEAR)
            TEXT_UNMAP(menu, TEXT_AREA_GEAR);
            TEXT_FREE(menu, menu->effects, TEXT_AREA_GEAR_EFFECTS)
            TEXT_UNMAP(menu, TEXT_AREA_GEAR_EFFECTS);
        }
        else if (step == PAUSE_REDRAW_ALLOC)
        {
            TEXT_ALLOC(menu, menu->list, TEXT_AREA_GEAR)
            TEXT_ALLOC(menu, menu->effects, TEXT_AREA_GEAR_EFFECTS)
        }
        menu->redraw = PAUSE_REDRAW_TEXTS;
        menu->redrawStep = 1;
        break;
    }
    case PAUSE_PAGE_GEAR:
    {
        u32 step = menu->redraw;

        if (step == PAUSE_REDRAW_TEXTS)
        {
            u8 worn[3] = { gParty->bros[menu->gearBro].gear[WORN_PANTS],
                           gParty->bros[menu->gearBro].gear[WORN_BADGE],
                           gParty->bros[menu->gearBro].gear[WORN_ACCESSORY] };
            u8 wornOther[3] = { gParty->bros[menu->gearBro ^ 1].gear[WORN_PANTS],
                                gParty->bros[menu->gearBro ^ 1].gear[WORN_BADGE],
                                gParty->bros[menu->gearBro ^ 1].gear[WORN_ACCESSORY] };
            u8 *counts[3] = { gParty->pantsCount, gParty->badgeCount, gParty->accessoryCount };
            u8 effects[3] = { gPantsTable[gParty->bros[menu->gearBro].gear[WORN_PANTS]].stat2,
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
            u8 *lists[3];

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
                    u8 effect = GEAR_NONE;

                    if (GEAR_LIST(menu) == GEAR_PANTS)
                    {
                        if ((gPantsTable[lists[GEAR_LIST(menu)][menu->gearCursor]].wearers >> menu->gearBro) &
                            1)
                            effect = gPantsTable[lists[GEAR_LIST(menu)][menu->gearCursor]].stat2;
                    }
                    else if (GEAR_LIST(menu) == GEAR_BADGES)
                    {
                        effect = gBadgeTable[lists[GEAR_LIST(menu)][menu->gearCursor]].stat2;
                    }
                    else if (GEAR_LIST(menu) == GEAR_ACCESSORIES)
                    {
                        effect = gAccessoryTable[lists[GEAR_LIST(menu)][menu->gearCursor]].stat;
                    }
                    if (effect < GEAR_STAT_MAX_HP)
                    {
                        u8 x = gGearEffectTexts[effect].icon ? 0x80 : 0x6B;

                        if (effect != effects[GEAR_LIST(menu)])
                            draw_text(menu->effects, 0x1A, x, 2, gGearEffectTexts[effect].names[gSys.lang][0],
                                      TEXT_ON_BOX);
                    }
                }
                if (worn[GEAR_LIST(menu)] != GEAR_NONE && effects[GEAR_LIST(menu)] < GEAR_STAT_MAX_HP)
                {
                    u8 x = gGearEffectTexts[effects[GEAR_LIST(menu)]].icon ? 0x18 : 3;

                    draw_text(menu->effects, 0x1A, x, 2,
                              gGearEffectTexts[effects[GEAR_LIST(menu)]].names[gSys.lang][0], TEXT_ON_BOX);
                }
                TEXT_SHOW(menu, menu->effects, TEXT_AREA_GEAR_EFFECTS);
            }
        }
        else if (step == PAUSE_REDRAW_FREE)
        {
            TEXT_FREE(menu, menu->description, TEXT_AREA_DESCRIPTION)
            TEXT_FREE(menu, menu->list, TEXT_AREA_GEAR)
            TEXT_FREE(menu, menu->effects, TEXT_AREA_GEAR_EFFECTS)
            MEM_FILL(0, menu->textMap, 0x800);
        }
        else if (step == PAUSE_REDRAW_ALLOC)
        {
            TEXT_ALLOC(menu, menu->description, TEXT_AREA_DESCRIPTION)
            TEXT_ALLOC(menu, menu->list, TEXT_AREA_GEAR)
            TEXT_ALLOC(menu, menu->effects, TEXT_AREA_GEAR_EFFECTS)
        }
        REDRAW_NEXT_STEP(menu);
        break;
    }
    case PAUSE_SLIDE_STATUS:
        if (menu->redraw == PAUSE_REDRAW_FREE)
        {
            TEXT_FREE(menu, menu->list, TEXT_AREA_STATUS_GEAR)
            TEXT_UNMAP(menu, TEXT_AREA_STATUS_GEAR);
        }
        else if (menu->redraw == PAUSE_REDRAW_ALLOC)
        {
            TEXT_ALLOC(menu, menu->list, TEXT_AREA_STATUS_GEAR)
        }
        menu->redraw = PAUSE_REDRAW_TEXTS;
        break;
    case PAUSE_PAGE_STATUS:
    {
        u32 step = menu->redraw;

        if (step == PAUSE_REDRAW_TEXTS)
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
        else if (step == PAUSE_REDRAW_FREE)
        {
            TEXT_FREE(menu, menu->description, TEXT_AREA_DESCRIPTION)
            TEXT_FREE(menu, menu->list, TEXT_AREA_STATUS_GEAR)
            MEM_FILL(0, menu->textMap, 0x800);
        }
        else if (step == PAUSE_REDRAW_ALLOC)
        {
            TEXT_ALLOC(menu, menu->description, TEXT_AREA_DESCRIPTION)
            TEXT_ALLOC(menu, menu->list, TEXT_AREA_STATUS_GEAR)
        }
        menu->redraw = PAUSE_REDRAW_NONE;
        break;
    }
    }
    dma_copy_or_queue(menu->textMap, (void *)(VRAM + 0xD000), 0x800, 0x20, 2);
}
