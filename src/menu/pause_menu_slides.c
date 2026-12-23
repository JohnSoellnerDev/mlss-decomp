/* How the pause menu goes from one page to another: the slider, the layers that move in and out, and the
 * round window. */

#include "global.h"
#include "menu/pause_menu_slides.h"
#include "menu/pause_menu_view.h"
#include "script/script_vars.h"
#include "struct/game_vars.h"
#include "struct/pause_menu.h"
#include "system/hardware.h"
#include "system/main.h"
#include "system/ram_routines.h"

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
            menu->slideSpeed = 128;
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
            menu->slideSpeed = 128;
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
        u16 bank = layer->charBase > 2 * BG_CHAR_SIZE ? 2 * BG_CHAR_SIZE : 0;
        u16 *disp;

        layer->state = LAYER_RETURNS;
        layer->pos = layer->end;
        if (layer->on)
        {
            if (layer->pos == 0 && (*(disp = &menu->dispcnt) & (DISPCNT_BG0_ON << bg)))
            {
                *disp -= DISPCNT_BG0_ON << bg;
                layer->state = LAYER_RESTS;
                result = 1;
                break;
            }
        }
        else
        {
            disp = &menu->dispcnt;
            *disp |= DISPCNT_BG0_ON << bg;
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

/* The picture of the bro on the gear and the status page is cut out by two windows: a circle (WIN0, whose
 * edges change in each line) and a box below it. */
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
            MEM_FILL(0, BG_TILES(2, 0), 960 * TILE_SIZE_4BPP);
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
