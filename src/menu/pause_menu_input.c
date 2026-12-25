/* The keys on each page of the pause menu: overview, items, gear, status and map. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/palette_fader.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/mt19937.h"
#include "math/spline_path.h"
#include "menu/gear.h"
#include "menu/items.h"
#include "menu/menu_draw.h"
#include "menu/pause_menu_input.h"
#include "script/menu_script.h"
#include "script/script_vars.h"
#include "struct/game_vars.h"
#include "struct/items.h"
#include "struct/map_picture.h"
#include "struct/menu_sound.h"
#include "struct/palette_fader.h"
#include "struct/party.h"
#include "struct/pause_menu.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "system/dma_queue.h"
#include "system/hardware.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* A page is about to slide in or out: the palettes fade away meanwhile. */
#define PAUSE_PAGE_FADE(menu)                                                                               \
    {                                                                                                       \
        palette_fade_start((menu)->fader, PALETTE_FADE_OUT, RGB_BLACK, 8, ALL_PALETTES, ALL_PALETTES, NULL, \
                           NULL);                                                                           \
        (menu)->busy = PAGE_FADE_RUNS;                                                                      \
    }

/* Copies the tilemap of a page to the n-th screen block of those behind the graphics */
#define PAUSE_LOAD_MAP(menu, map, n) \
    MEM_COPY((menu)->pageMaps[map], (void *)((menu)->vramEnd + (VRAM + (n) * BG_MAP_SIZE)), BG_MAP_SIZE)

/* Moves a layer to `to` and back from `from` with the new tilemap at `base` */
#define PAUSE_LAYER_START(layer, base, to, stepTo, from, stepFrom, visible) \
    {                                                                       \
        (layer).mapBase = (base);                                           \
        (layer).state = LAYER_LEAVES;                                       \
        (layer).target = (to);                                              \
        (layer).step = (stepTo);                                            \
        (layer).end = (from);                                               \
        (layer).stepBack = (stepFrom);                                      \
        (layer).on = (visible);                                             \
    }

/* The same, written in another order */
#define PAUSE_LAYER_BACK(layer, base, to, stepTo, from, stepFrom, visible) \
    {                                                                      \
        (layer).mapBase = (base);                                          \
        (layer).state = LAYER_LEAVES;                                      \
        (layer).end = (from);                                              \
        (layer).stepBack = (stepFrom);                                     \
        (layer).target = (to);                                             \
        (layer).step = (stepTo);                                           \
        (layer).on = (visible);                                            \
    }

/* The title of the chosen page moves from its row to the top. */
#define PAUSE_TITLE_TO_TOP(menu)                                     \
    {                                                                \
        (menu)->slideSpeed = 1;                                      \
        (menu)->slidePhase = 0;                                      \
        sprite_set_anim((menu)->title, (menu)->row + 1, 0, NULL, 0); \
        (menu)->title->flags.hold = 1;                               \
        play_sound(SE_MENU_CONFIRM, -1);                             \
        (menu)->slideMax = (menu)->title->y;                         \
        (menu)->slideStep = ((menu)->title->y + 16) / 16;            \
        (menu)->slideMin = 240;                                      \
    }

/* The texts of the page are drawn again, in two steps. */
#define PAUSE_REDRAW(menu)                   \
    {                                        \
        (menu)->redraw = PAUSE_REDRAW_TEXTS; \
        (menu)->redrawStep = 1;              \
    }

/* L or R on the gear and the status page: the picture of the bro turns to the other one (backwards to
 * Mario). */
#define BRO_TURN_START(menu, state, frame, speed)        \
    {                                                    \
        state = PAUSE_BRO_TURNS;                         \
        sprite_set_anim((menu)->bro, 0, frame, NULL, 0); \
        sprite_turn_on((menu)->bro);                     \
        (menu)->bro->animSpeed = (speed);                \
        (menu)->bro->flags.mode = ANIM_HOLD_LAST;        \
    }

/* The voice for that, which depends on who is there */
#define BRO_TURN_VOICE(room, onlyMario, onlyLuigi, both) \
    {                                                    \
        if (!(room->together || room->switching))        \
        {                                                \
            if (room->leader == LEADER_MARIO)            \
                play_sound(onlyMario, -1);               \
            else                                         \
                play_sound(onlyLuigi, -1);               \
        }                                                \
        else                                             \
        {                                                \
            play_sound(both, -1);                        \
        }                                                \
    }

static inline u8 pause_menu_leave(u32 se)
{
    play_sound(se, -1);
    return PAUSE_LEAVE;
}

/* One frame of the open menu: waits while a page slides in or out, else runs the page. On the gear page the
 * icon of a gear that is put on flies to its place first. Returns PAUSE_LEAVE when the menu is to close. */
u8 pause_menu_input(struct PauseMenu *menu)
{
    if (menu->busy != PAGE_FADE_NONE)
    {
        if (menu->fader->fadeFrames - menu->fader->fadeLevel == 5)
        {
            palette_fade_hold(menu->fader);
            menu->busy = PAGE_FADE_HELD;
        }

        if (menu->busy == PAGE_FADE_HELD)
        {
            if (menu->page <= PAUSE_PAGE_MAP)
            {
                palette_fade_resume(menu->fader, 1);
                menu->busy = PAGE_FADE_BACK;
            }
        }
        else if (menu->busy == PAGE_FADE_BACK)
        {
            if (palette_fade_state(menu->fader) == PALETTE_FADE_NONE)
            {
                menu->busy = PAGE_FADE_NONE;
                if (menu->page == PAUSE_PAGE_ITEMS && menu->itemList == BAG_KEY_ITEMS)
                    sprite_turn_on(menu->item);
            }
        }

        return 0;
    }

    if (menu->mode != PAUSE_MODE_PLAYER && menu_script_mode(menu->script) == 0)
    {
        menu_script_freeze(menu->script);
        return PAUSE_LEAVE;
    }

    switch (menu->page)
    {
    case PAUSE_PAGE_OVERVIEW:
        if (pause_overview_input(menu) == PAUSE_LEAVE)
            return PAUSE_LEAVE;
        break;

    case PAUSE_PAGE_ITEMS:
        pause_items_input(menu);
        break;

    case PAUSE_PAGE_GEAR:
        if (menu->gearSwap == 1)
        {
            if (!spline_path_step(menu->spline, &menu->iconX, &menu->iconY))
            {
                u8 *rows[3];
                u32 row;

                rows[0] = menu->pants;
                rows[1] = menu->badges;
                rows[2] = menu->accessories;

                sprite_set_anim(menu->badge, 6, -1, NULL, 0);
                sprite_turn_on(menu->badge);
                menu->badge->flags.mode = ANIM_VANISH;

                row = GEAR_LIST(menu);
                gear_equip(row, rows[row][menu->gearCursor], menu->gearBro, 0);
                menu->gearSwap = 2;
                PAUSE_REDRAW(menu);
                play_sound(SE_ITEM_USED, -1);
            }
        }
        else if (menu->gearSwap == 2)
        {
            if (menu->badge->flags.animDone)
                menu->gearSwap = 0;
        }
        else
        {
            pause_gear_input(menu);
        }
        break;

    case PAUSE_PAGE_STATUS:
        pause_status_input(menu);
        break;

    case PAUSE_PAGE_MAP:
        pause_map_input(menu);
        break;
    }

    return 0;
}

/* The overview: Up and Down choose a page, A opens it, B or Select closes the menu (returns PAUSE_LEAVE). */
u8 pause_overview_input(struct PauseMenu *menu)
{
    if (menu->keys->fired & DPAD_UP)
    {
        if (menu->row == 0)
            menu->row = menu->rowCount - 1;
        else
            menu->row--;

        play_sound(SE_MENU_MOVE, -1);
        menu->redraw = PAUSE_REDRAW_TEXTS;
        menu->cursor->y = PAUSE_ROW_Y(menu);
        menu->title->y = PAUSE_ROW_Y(menu);

        if (!GAME_FLAG(FLAG_MAP) && menu->row == menu->rowCount)
            sprite_set_anim(menu->title, menu->row + 2, 0, NULL, 0);
        else
            sprite_set_anim(menu->title, menu->row + 1, 0, NULL, 0);
    }
    else if (menu->keys->fired & DPAD_DOWN)
    {
        if (menu->row == menu->rowCount - 1)
            menu->row = 0;
        else
            menu->row++;

        play_sound(SE_MENU_MOVE, -1);
        menu->redraw = PAUSE_REDRAW_TEXTS;
        menu->cursor->y = PAUSE_ROW_Y(menu);
        menu->title->y = PAUSE_ROW_Y(menu);

        if (!GAME_FLAG(FLAG_MAP) && menu->row == menu->rowCount)
            sprite_set_anim(menu->title, menu->row + 2, 0, NULL, 0);
        else
            sprite_set_anim(menu->title, menu->row + 1, 0, NULL, 0);
    }
    else if (menu->keys->pressed & A_BUTTON)
    {
        if (menu->row == 0 && (menu->itemCount[0] != 0 || menu->itemCount[1] != 0 || menu->itemCount[2] != 0))
        {
            PAUSE_PAGE_FADE(menu);
            menu->page = PAUSE_SLIDE_ITEMS;
            PAUSE_LOAD_MAP(menu, 0, 0);
            PAUSE_LOAD_MAP(menu, 1, 1);
            PAUSE_LOAD_MAP(menu, 2, 2);

            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
            REG_BUF_WININ = WIN_BG0 | WIN_BG1 | WIN_BG3 | WIN_OBJ;
            menu->transActive = 1;
            menu->layers->state = SLIDE_TO_PAGE;

            PAUSE_LAYER_START(menu->layers[1], menu->vramEnd, -136, -16, -80, 9, 1);
            PAUSE_LAYER_START(menu->layers[2], menu->vramEnd + 2 * BG_MAP_SIZE, 0, 2, 80, -6, 0);
            menu->redraw = PAUSE_REDRAW_ALLOC;
            PAUSE_TITLE_TO_TOP(menu);
        }
        else if (menu->row == 1)
        {
            PAUSE_PAGE_FADE(menu);
            menu->page = PAUSE_SLIDE_GEAR;
            PAUSE_LOAD_MAP(menu, 7, 0);
            PAUSE_LOAD_MAP(menu, 8, 1);
            PAUSE_LOAD_MAP(menu, 9, 2);
            PAUSE_LOAD_MAP(menu, 10, 3);

            menu->bgBase[3] = menu->vramEnd;
            menu->bgBase[4] = menu->vramEnd + BG_MAP_SIZE;
            menu->bgBase[5] = menu->vramEnd + 2 * BG_MAP_SIZE;
            menu->bgBase[6] = menu->vramEnd + 3 * BG_MAP_SIZE;
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
            REG_BUF_WININ = WIN_BG0 | WIN_BG1 | WIN_BG3 | WIN_OBJ;
            menu->transActive = 1;
            menu->layers->state = SLIDE_TO_PAGE;

            PAUSE_LAYER_START(menu->layers[1], menu->bgBase[menu->gearBro + 3], -136, -16, -160, 20, 1);
            PAUSE_LAYER_START(menu->layers[2], menu->bgBase[6], 0, 2, 80, -8, 0);
            menu->redraw = PAUSE_REDRAW_ALLOC;
            PAUSE_TITLE_TO_TOP(menu);
        }
        else if (menu->row == 2)
        {
            PAUSE_PAGE_FADE(menu);
            menu->page = PAUSE_SLIDE_STATUS;
            PAUSE_LOAD_MAP(menu, 3, 0);
            PAUSE_LOAD_MAP(menu, 4, 1);
            PAUSE_LOAD_MAP(menu, 5, 2);
            PAUSE_LOAD_MAP(menu, 6, 3);

            menu->bgBase[3] = menu->vramEnd;
            menu->bgBase[4] = menu->vramEnd + BG_MAP_SIZE;
            menu->bgBase[5] = menu->vramEnd + 2 * BG_MAP_SIZE;
            menu->bgBase[6] = menu->vramEnd + 3 * BG_MAP_SIZE;
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
            REG_BUF_WININ = WIN_BG0 | WIN_BG3 | WIN_OBJ;
            menu->transActive = 1;
            menu->layers->state = SLIDE_TO_PAGE;

            PAUSE_LAYER_START(menu->layers[1], menu->bgBase[menu->statusBro * 2 + 4], -120, -15, -160, 20, 1);
            PAUSE_LAYER_START(menu->layers[2], menu->bgBase[menu->statusBro * 2 + 3], 0, 8, -160, 20, 0);
            menu->redraw = PAUSE_REDRAW_ALLOC;
            PAUSE_TITLE_TO_TOP(menu);
        }
        else if (menu->row == menu->rowCount - 1 && GAME_FLAG(FLAG_MAP))
        {
            PAUSE_PAGE_FADE(menu);
            menu->page = PAUSE_SLIDE_MAP;

            dma_copy_or_queue(menu->mapPicture->tileBuf, BG_TILES(2, 0), 768 * TILE_SIZE_4BPP, 32,
                              DMA_NEXT_VBLANK);
            dma_copy_or_queue(menu->mapPicture->bgBuf, BG_MAP(28), 3 * BG_MAP_SIZE, 32, DMA_NEXT_VBLANK);
            if (menu->labelGfx[0] != NULL)
            {
                cpu_fast_set((void *)ALIGN_UP(menu->labelGfx[0], 32),
                             (void *)(VRAM_END - menu->labelWidth[0] * 8), menu->labelWidth[0] * 2);
            }

            if (menu->labelGfx[1] != NULL)
            {
                cpu_fast_set((void *)ALIGN_UP(menu->labelGfx[1], 32),
                             (void *)(VRAM_END - menu->labelWidth[0] * 8 - menu->labelWidth[1] * 8),
                             menu->labelWidth[1] * 2);
            }

            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
            menu->transActive = 1;
            menu->layers->state = SLIDE_TO_PAGE;
            PAUSE_LAYER_START(menu->layers[1], VRAM_OFFSET(BG_MAP(30)) + 24 * 64, -120, -15, 160, -20, 1);
            PAUSE_LAYER_START(menu->layers[2], VRAM_OFFSET(BG_MAP(29)), 0, 8, 160, -20, 0);

            if (GAME_FLAG(FLAG_MAP_BG0))
            {
                PAUSE_LAYER_START(menu->layers[3], VRAM_OFFSET(BG_MAP(28)), 0, 8, 160, -20, 0);
            }

            REG_BUF_WININ = WIN_BG3 | WIN_OBJ;
            PAUSE_TITLE_TO_TOP(menu);
        }
        else
        {
            play_sound(SE_MENU_INVALID, -1);
        }
    }
    else if (menu->keys->pressed & B_BUTTON)
    {
        play_sound(SE_MENU_BACK, -1);
        return PAUSE_LEAVE;
    }
    else if (menu->keys->held == SELECT_BUTTON && menu->keys->pressed == SELECT_BUTTON)
    {
        return pause_menu_leave(SE_MENU_BACK);
    }

    return 0;
}

/* x of the cursor on Mario and on Luigi, when an item is used */
struct BroCursorX
{
    u32 image[2];
};

extern const struct BroCursorX gBroCursorX;

/* After an item was used the list has been filled again: puts the cursor on an item that is still there. */
#define ITEM_LIST_FIX_CURSOR(obj, oldCount)                                               \
    {                                                                                     \
        if ((obj)->itemCount[(obj)->itemList] == 0)                                       \
        {                                                                                 \
            (obj)->itemPick[(obj)->itemList] &= (u8)~ITEM_CHOSEN;                         \
            sprite_turn_off((obj)->cursor);                                               \
        }                                                                                 \
        else if ((oldCount) == 7 && (obj)->itemCount[(obj)->itemList] == 6)               \
        {                                                                                 \
            (obj)->itemPick[(obj)->itemList] = 0;                                         \
            (obj)->itemRow[(obj)->itemList] = 0;                                          \
        }                                                                                 \
        else                                                                              \
        {                                                                                 \
            (obj)->itemPick[(obj)->itemList] &= (u8)~ITEM_CHOSEN;                         \
            if ((obj)->itemCount[(obj)->itemList] - 1 < (obj)->itemPick[(obj)->itemList]) \
            {                                                                             \
                (obj)->itemPick[(obj)->itemList] = (obj)->itemCount[(obj)->itemList] - 1; \
                if ((obj)->itemCount[(obj)->itemList] - 1 <= 5 &&                         \
                    (obj)->itemPick[(obj)->itemList] < (obj)->itemRow[(obj)->itemList])   \
                {                                                                         \
                    (obj)->itemRow[(obj)->itemList] = (obj)->itemPick[(obj)->itemList];   \
                }                                                                         \
            }                                                                             \
        }                                                                                 \
    }

/* Puts the cursor on the row of the item under it. */
static inline void item_cursor_place(struct PauseMenu *menu)
{
    menu->cursor->x = 78;
    menu->cursor->y = LIST_ROW_Y(menu->itemRow[menu->itemList], 12);
}

/* The same, and shows the cursor if the list is not empty. */
static inline void item_cursor_show(struct PauseMenu *menu)
{
    if (menu->itemCount[menu->itemList] != 0)
        sprite_turn_on(menu->cursor);
    menu->cursor->x = 78;
    menu->cursor->y = LIST_ROW_Y(menu->itemRow[menu->itemList], 12);
}

/* BG2CNT with the tilemap for items that raise a stat, which shows one number per bro instead of HP and
 * BP. */
static inline u16 item_details_bgcnt(struct PauseMenu *menu)
{
    return BGCNT_SCREENBASE(((menu->vramEnd + BG_MAP_SIZE) / BG_MAP_SIZE) & 0x1F) | BGCNT_PRIORITY(2);
}

/* item_cursor_place as a macro */
#define ITEM_CURSOR_PLACE(obj)                                              \
    {                                                                       \
        (obj)->cursor->x = 78;                                              \
        (obj)->cursor->y = LIST_ROW_Y((obj)->itemRow[(obj)->itemList], 12); \
    }

/* enum ItemKind of the item under the cursor */
#define CHOSEN_ITEM_KIND(obj) (gItemTable[(obj)->items[ITEM_PICK(obj)]].kind)

/* The cursor is on another item. */
#define ITEM_ENTRY_CHANGED(obj, oldSprite)                                                                 \
    {                                                                                                      \
        if ((obj)->itemCount[(obj)->itemList] != 1)                                                        \
            play_sound(SE_MENU_MOVE, -1);                                                                  \
                                                                                                           \
        ITEM_CURSOR_PLACE(obj);                                                                            \
        if ((obj)->itemList == BAG_ITEMS)                                                                  \
        {                                                                                                  \
            if (CHOSEN_ITEM_KIND(obj) >= ITEM_KIND_RAISE_MAX_HP &&                                         \
                CHOSEN_ITEM_KIND(obj) <= ITEM_KIND_RAISE_DEF)                                              \
            {                                                                                              \
                REG_BUF_BG2CNT = item_details_bgcnt(obj);                                                  \
            }                                                                                              \
            else                                                                                           \
            {                                                                                              \
                REG_BUF_BG2CNT = BGCNT_SCREENBASE((obj)->vramEnd / BG_MAP_SIZE) | BGCNT_PRIORITY(2);       \
            }                                                                                              \
        }                                                                                                  \
        else if ((obj)->itemList == BAG_KEY_ITEMS)                                                         \
        {                                                                                                  \
            if ((oldSprite) != gKeyItemTable[(obj)->keyItems[(obj)->itemPick[(obj)->itemList]]].sprite)    \
            {                                                                                              \
                (obj)->rebuildItem = 1;                                                                    \
            }                                                                                              \
            else                                                                                           \
            {                                                                                              \
                sprite_set_anim((obj)->item,                                                               \
                                gKeyItemTable[(obj)->keyItems[(obj)->itemPick[(obj)->itemList]]].anim, -1, \
                                0, 0);                                                                     \
                sprite_turn_on((obj)->item);                                                               \
            }                                                                                              \
        }                                                                                                  \
                                                                                                           \
        PAUSE_REDRAW(obj);                                                                                 \
        (obj)->reelMode = STAT_REEL_ROLLS;                                                                 \
    }

/* Another list is shown. */
#define ITEM_LIST_CHANGED(obj)                                                                              \
    {                                                                                                       \
        u8 kind_;                                                                                           \
                                                                                                            \
        if ((obj)->itemCount[(obj)->itemList] == 0)                                                         \
            sprite_turn_off((obj)->cursor);                                                                 \
        else                                                                                                \
            sprite_turn_on((obj)->cursor);                                                                  \
                                                                                                            \
        if ((obj)->itemList == BAG_KEY_ITEMS)                                                               \
        {                                                                                                   \
            sprite_turn_on((obj)->item);                                                                    \
        }                                                                                                   \
        else if ((obj)->itemList == BAG_ITEMS &&                                                            \
                 (kind_ = CHOSEN_ITEM_KIND(obj)) >= ITEM_KIND_RAISE_MAX_HP && kind_ <= ITEM_KIND_RAISE_DEF) \
        {                                                                                                   \
            REG_BUF_BG2CNT = item_details_bgcnt(obj);                                                       \
        }                                                                                                   \
        else                                                                                                \
        {                                                                                                   \
            REG_BUF_BG2CNT = BGCNT_SCREENBASE((obj)->vramEnd / BG_MAP_SIZE) | BGCNT_PRIORITY(2);            \
        }                                                                                                   \
                                                                                                            \
        play_sound(SE_MENU_MOVE, -1);                                                                       \
        ITEM_CURSOR_PLACE(obj);                                                                             \
        PAUSE_REDRAW(obj);                                                                                  \
        (obj)->reelMode = STAT_REEL_ROLLS;                                                                  \
    }

/* The items page with its three lists. Up and Down choose an item, L and R another list, A picks an item and
 * then the bro it is for, B goes back. An item that raises a random stat shows a reel with the stats, which
 * stops when the item is used; the stat stays for 60 frames. Returns 2 when the page closes. */
u8 pause_items_input(struct PauseMenu *menu)
{
    struct Room *room;
    struct BroCursorX icons;
    bool applied;

    room = (struct Room *)menu->task.parent;
    icons = gBroCursorX;

    if (menu->reelMode == STAT_REEL_ROLLS)
    {
        if (++menu->reelTimer % 6 == 0)
        {
            menu->reelPrev = menu->reelStat;
            menu->reelStat = mt19937_next() % STAT_REEL_STATS;
            if (menu->reelStat == menu->reelPrev)
            {
                if (++menu->reelStat >= STAT_REEL_STATS)
                    menu->reelStat = 0;
            }
        }
    }
    else if (menu->reelMode == STAT_REEL_HOLDS)
    {
        if (++menu->reelTimer > 60)
        {
            u8 oldCount = menu->itemCount[menu->itemList];

            item_apply(menu->items[ITEM_PICK(menu)], menu->target, menu->reelStat);
            menu->target = 0;

            menu->itemCount[menu->itemList] = item_list_fill(menu->items, ITEM_ANYWHERE, BAG_ITEMS);
            ITEM_LIST_FIX_CURSOR(menu, oldCount);
            sprite_set_anim(menu->cursor, 0, 0, NULL, 0);
            item_cursor_show(menu);

            play_sound(SE_ITEM_USED, -1);
            PAUSE_REDRAW(menu);
            menu->reelMode = STAT_REEL_STOPPED;
            menu->reelTimer = 0;
        }

        return 0;
    }

    /* the picture of the key item changes once the texts are drawn */
    if (menu->rebuildItem != 0 && menu->redraw == 0)
    {
        sprite_change(menu->item, 7, gKeyItemTable[menu->keyItems[menu->itemPick[menu->itemList]]].sprite, 1,
                      -1, -1, -1, -1);
        sprite_set_anim(menu->item, gKeyItemTable[menu->keyItems[menu->itemPick[menu->itemList]]].anim, -1,
                        NULL, 0);
        sprite_turn_on(menu->item);
        menu->rebuildItem = 0;
    }
    else if (menu->itemPick[menu->itemList] & ITEM_CHOSEN)
    {
        /* an item is chosen: Left and Right pick the bro, A uses it, B takes the choice back */
        if ((menu->keys->pressed & DPAD_LEFT) && menu->target != ITEM_TARGET_BOTH)
        {
            if (menu->target != 1)
            {
                menu->target = 1;
                play_sound(SE_MENU_MOVE, -1);
                menu->cursor->x = icons.image[menu->target];
                menu->cursor->y = 93;
            }
        }
        else if ((menu->keys->pressed & DPAD_RIGHT) && menu->target != ITEM_TARGET_BOTH)
        {
            if (menu->target != 0)
            {
                menu->target = 0;
                play_sound(SE_MENU_MOVE, -1);
                menu->cursor->x = icons.image[menu->target];
                menu->cursor->y = 93;
            }
        }
        else
        {
            if (menu->keys->pressed & A_BUTTON)
            {
                u16 stats[6] = {
                    gParty->bros[menu->target].maxHpBase,  gParty->bros[menu->target].speedBase,
                    gParty->bros[menu->target].stacheBase, gParty->bros[menu->target].maxBpBase,
                    gParty->bros[menu->target].powBase,    gParty->bros[menu->target].defBase,
                };

                applied = false;

                if (PICKED_ITEM(menu).kind == ITEM_KIND_RAISE_CHOSEN)
                {
                    /* The reel stops at a stat that is not at its maximum yet. BUG: this refuses the bro who
                     * is there and not the one who is away (compare the other items below). */
                    if (!room->together && room->leader == menu->target)
                    {
                        menu->reelStat = STAT_REEL_NONE;
                    }
                    else
                    {
                        s32 tries;

                        for (tries = 0; tries < STAT_REEL_STATS; tries++)
                        {
                            if (stats[menu->reelStat] < STAT_MAX)
                            {
                                menu->reelMode = STAT_REEL_STOPPED;
                                break;
                            }

                            if (++menu->reelStat == STAT_REEL_STATS)
                                menu->reelStat = 0;
                        }

                        if (tries == STAT_REEL_STATS)
                            menu->reelStat = STAT_REEL_NONE;
                    }

                    if (menu->reelStat == STAT_REEL_NONE)
                    {
                        play_sound(SE_MENU_INVALID, -1);
                    }
                    else
                    {
                        play_sound(SE_ITEM_USED, -1);
                        sprite_turn_off(menu->cursor);
                        menu->reelMode = STAT_REEL_HOLDS;
                        menu->reelTimer = 0;
                    }
                }
                else
                {
                    menu->reelStat = STAT_REEL_NONE;

                    if (!room->together)
                    {
                        if (room->leader == menu->target &&
                            item_apply(menu->items[ITEM_PICK(menu)], menu->target, menu->reelStat) == true)
                        {
                            applied = true;
                        }
                    }
                    else if (menu->items[ITEM_PICK(menu)] >= ITEM_NUTS &&
                             menu->items[ITEM_PICK(menu)] <= ITEM_MAX_NUTS)
                    {
                        if (item_apply(menu->items[ITEM_PICK(menu)], menu->target, menu->reelStat) == true)
                            applied = true;
                    }
                    else if (item_apply(menu->items[ITEM_PICK(menu)], menu->target, menu->reelStat) == true)
                    {
                        applied = true;
                    }

                    if (!applied)
                    {
                        play_sound(SE_MENU_INVALID, -1);
                    }
                    else
                    {
                        u8 oldCount = menu->itemCount[menu->itemList];

                        menu->target = 0;
                        menu->itemCount[menu->itemList] =
                            item_list_fill(menu->items, ITEM_ANYWHERE, BAG_ITEMS);
                        ITEM_LIST_FIX_CURSOR(menu, oldCount);
                        sprite_set_anim(menu->cursor, 0, 0, NULL, 0);
                        item_cursor_place(menu);
                        play_sound(SE_ITEM_USED, -1);
                        PAUSE_REDRAW(menu);
                    }
                }
            }
            else if (menu->keys->pressed & B_BUTTON)
            {
                menu->itemPick[menu->itemList] &= ~ITEM_CHOSEN;
                menu->target = 0;
                play_sound(SE_MENU_BACK, -1);
                sprite_set_anim(menu->cursor, 0, 0, NULL, 0);
                ITEM_CURSOR_PLACE(menu);
                PAUSE_REDRAW(menu);
            }
        }
    }
    else
    {
        if ((menu->keys->fired & DPAD_UP) && menu->itemCount[menu->itemList] != 0)
        {
            u16 oldSprite;
            u8 place;

            if (menu->itemList == BAG_KEY_ITEMS)
                oldSprite = gKeyItemTable[menu->keyItems[menu->itemPick[menu->itemList]]].sprite;

            if (menu->itemPick[menu->itemList] == 0)
                menu->itemPick[menu->itemList] = menu->itemCount[menu->itemList] - 1;
            else
                menu->itemPick[menu->itemList]--;

            place = menu->itemList;
            if (menu->itemCount[place] <= 6 && menu->itemPick[place] == menu->itemCount[place] - 1)
                menu->itemRow[place] = menu->itemPick[place];
            else if (menu->itemRow[menu->itemList] != 0)
                menu->itemRow[menu->itemList]--;

            ITEM_ENTRY_CHANGED(menu, oldSprite);
        }
        else
        {
            if ((menu->keys->fired & DPAD_DOWN) && menu->itemCount[menu->itemList] != 0)
            {
                u16 oldSprite;
                u8 place;

                if (menu->itemList == BAG_KEY_ITEMS)
                    oldSprite = gKeyItemTable[menu->keyItems[menu->itemPick[menu->itemList]]].sprite;

                if (menu->itemPick[menu->itemList] == menu->itemCount[menu->itemList] - 1)
                    menu->itemPick[menu->itemList] = 0;
                else
                    menu->itemPick[menu->itemList]++;

                place = menu->itemList;
                if (menu->itemCount[place] <= 6 && menu->itemPick[place] == 0)
                    menu->itemRow[place] = 0;
                else if (menu->itemRow[menu->itemList] != 5)
                    menu->itemRow[menu->itemList]++;

                ITEM_ENTRY_CHANGED(menu, oldSprite);
            }
            else
            {
                /* choose an item; a bro who is not there counts as fallen */
                if ((menu->keys->pressed & A_BUTTON) && menu->itemList == BAG_ITEMS)
                {
                    u32 savedHp = 0;

                    if (!room->together)
                    {
                        savedHp = gParty->bros[room->leader ^ 1].hp;
                        gParty->bros[room->leader ^ 1].hp = 0;
                    }

                    menu->target = item_find_target(menu->items[menu->itemPick[menu->itemList]]);
                    if (!(PICKED_ITEM(menu).flags & 1))
                        menu->target |= ITEM_TARGET_NONE;
                    if (gParty->bros[room->leader ^ 1].hp == 0)
                        gParty->bros[room->leader ^ 1].hp = savedHp;

                    if (menu->target == ITEM_TARGET_NONE)
                    {
                        play_sound(SE_MENU_INVALID, -1);
                    }
                    else if (menu->target == ITEM_TARGET_BOTH)
                    {
                        if (!room->together)
                        {
                            menu->target = room->leader;
                            menu->cursor->x = icons.image[menu->target];
                            menu->cursor->y = 93;
                        }
                        else
                        {
                            menu->cursor->x = 102;
                            menu->cursor->y = 53;
                            sprite_set_anim(menu->cursor, 5, 0, NULL, 0);
                        }

                        menu->itemPick[menu->itemList] |= ITEM_CHOSEN;
                        play_sound(SE_MENU_CONFIRM, -1);
                        PAUSE_REDRAW(menu);
                    }
                    else
                    {
                        menu->itemPick[menu->itemList] |= ITEM_CHOSEN;
                        play_sound(SE_MENU_CONFIRM, -1);
                        PAUSE_REDRAW(menu);
                        menu->reelMode = STAT_REEL_ROLLS;
                        menu->cursor->x = icons.image[menu->target];
                        menu->cursor->y = 93;
                    }
                }
                else
                {
                    if (menu->keys->pressed & B_BUTTON)
                    {
                        PAUSE_PAGE_FADE(menu);
                        if (menu->itemList == BAG_KEY_ITEMS)
                            sprite_turn_off(menu->item);

                        menu->page = PAUSE_SLIDE_ITEMS;
                        menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
                        menu->transActive = 1;
                        play_sound(SE_MENU_BACK, -1);
                        menu->layers->state = SLIDE_TO_OVERVIEW;

                        PAUSE_LAYER_BACK(menu->layers[1], menu->bgBase[1], -80, -8, -128, 16, 1);
                        PAUSE_LAYER_START(menu->layers[2], 0, 80, 6, 0, 0, 1);

                        menu->redraw = PAUSE_REDRAW_FREE;
                        menu->slideSpeed = 1;
                        menu->slidePhase = 0;
                        menu->reelMode = STAT_REEL_ROLLS;
                        return 2;
                    }

                    if (menu->keys->pressed & L_BUTTON)
                    {
                        if (menu->itemList == BAG_KEY_ITEMS)
                            sprite_turn_off(menu->item);
                        if (menu->itemList == BAG_ITEMS)
                            menu->itemList = BAG_BEANS;
                        else
                            menu->itemList--;

                        ITEM_LIST_CHANGED(menu);
                    }
                    else if (menu->keys->pressed & R_BUTTON)
                    {
                        if (menu->itemList == BAG_KEY_ITEMS)
                            sprite_turn_off(menu->item);
                        if (menu->itemList == BAG_BEANS)
                            menu->itemList = 0;
                        else
                            menu->itemList++;

                        ITEM_LIST_CHANGED(menu);
                    }
                }
            }
        }
    }

    return 0;
}

/* The gear page: A opens a list and puts a gear on, B closes the list or the page, L and R turn to the other
 * bro. */
u8 pause_gear_input(struct PauseMenu *menu)
{
    struct Room *room;
    u8 *tables[3];
    u8 mode;

    room = (struct Room *)menu->task.parent;
    mode = menu->gearState;
    if (mode != 0)
    {
        if (mode == PAUSE_BRO_LEAVES)
        {
            PAUSE_PAGE_FADE(menu);
            menu->page = PAUSE_SLIDE_GEAR;
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
            REG_BUF_WIN0H = WIN_RANGE(0, 240);
            REG_BUF_WININ = WIN_BG0 | WIN_BG3 | WIN_OBJ;
            REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
            menu->transActive = 1;
            play_sound(SE_MENU_BACK, -1);

            menu->layers->state = SLIDE_TO_OVERVIEW;
            PAUSE_LAYER_BACK(menu->layers[1], menu->bgBase[1], -160, -20, -136, 16, 1);
            PAUSE_LAYER_START(menu->layers[2], 0, 80, 8, 0, 0, 1);
            menu->redraw = PAUSE_REDRAW_FREE;

            set_irq_callback(IRQ_SLOT_VBLANK, NULL);
            DmaStop(0);
            menu->slideSpeed = 1;
            menu->slidePhase = 0;
            menu->gearState = PAUSE_BRO_SHOWN;
        }
        else
        {
            if (menu->bro->flags.animDone || (menu->bro->frame == 0 && menu->bro->animSpeed < 0))
            {
                menu->gearState = PAUSE_BRO_SHOWN;
                menu->gearBro ^= 1;
                sprite_set_anim(menu->bro, menu->gearBro + 1, -1, NULL, 0);
                sprite_turn_on(menu->bro);
                REG_BUF_BG2CNT = PAUSE_BGCNT(menu->bgBase[menu->gearBro + 3], 2);
                PAUSE_REDRAW(menu);
            }
        }
    }
    else
    {
        u8 entered = menu->gearList & GEAR_LIST_OPEN;

        if (entered)
        {
            if (menu->keys->pressed & A_BUTTON)
            {
                u8 cat;

                tables[0] = menu->pants;
                tables[1] = menu->badges;
                tables[2] = menu->accessories;

                if (!room->together && room->leader != menu->gearBro)
                {
                    play_sound(SE_MENU_INVALID, -1);
                }
                else if (cat = GEAR_LIST(menu),
                         gear_equip(cat, tables[cat][menu->gearCursor], menu->gearBro, 1))
                {
                    menu->gearSwap = 1;

                    menu->iconPath[0][0] = 100;
                    menu->iconPath[0][1] = LIST_ROW_Y(menu->gearRow, 24);
                    menu->iconPath[2][0] = 100;
                    menu->iconPath[2][1] = 8;
                    menu->iconPath[1][0] = 80;
                    menu->iconPath[1][1] = DIV(menu->iconPath[0][1] + menu->iconPath[2][1], 2);
                    spline_path_start(menu->spline, menu->iconPath[0], 3, FIXED(16));

                    menu->iconX = PIXELS(100);
                    menu->iconY = PIXELS(LIST_ROW_Y(menu->gearRow, 24));
                    play_sound(SE_MENU_CONFIRM, -1);
                }
                else
                {
                    play_sound(SE_MENU_INVALID, -1);
                }
            }
            else if (menu->keys->pressed & B_BUTTON)
            {
                menu->gearList = GEAR_LIST(menu);
                REG_BUF_BG1CNT = PAUSE_BGCNT(menu->bgBase[6], 2);
                GEAR_CURSOR_PLACE(menu);
                PAUSE_REDRAW(menu);
                play_sound(SE_MENU_BACK, -1);
            }
            else if (menu->keys->fired & DPAD_UP)
            {
                u8 row = menu->gearCursor;
                u8 count;

                if (row == menu->gearCount[GEAR_LIST(menu)] - 1)
                    menu->gearCursor = 0;
                else
                    menu->gearCursor = row + 1;

                count = menu->gearCount[GEAR_LIST(menu)];
                if (count <= 6 && menu->gearCursor == 0)
                    menu->gearRow = count - 1;
                else if (menu->gearRow != 0)
                    menu->gearRow--;

                play_sound(SE_MENU_MOVE, -1);
                menu->cursor->y = LIST_ROW_Y(menu->gearRow, 28);
                PAUSE_REDRAW(menu);
            }
            else if (menu->keys->fired & DPAD_DOWN)
            {
                if (menu->gearCursor == 0)
                    menu->gearCursor = menu->gearCount[GEAR_LIST(menu)] - 1;
                else
                    menu->gearCursor--;

                if (menu->gearCount[GEAR_LIST(menu)] <= 6 &&
                    menu->gearCursor == menu->gearCount[GEAR_LIST(menu)] - 1)
                {
                    menu->gearRow = 0;
                }
                else if (menu->gearRow != 5)
                {
                    menu->gearRow++;
                }

                play_sound(SE_MENU_MOVE, -1);
                menu->cursor->y = LIST_ROW_Y(menu->gearRow, 28);
                PAUSE_REDRAW(menu);
            }
        }
        else if (menu->keys->pressed & A_BUTTON)
        {
            menu->gearCursor = menu->gearCount[menu->gearList] - 1;
            menu->gearRow = 0;
            menu->gearList |= GEAR_LIST_OPEN;
            menu->cursor->y = LIST_ROW_Y(menu->gearRow, 28);

            REG_BUF_BG1CNT = PAUSE_BGCNT(menu->bgBase[5], 2);
            PAUSE_REDRAW(menu);
            play_sound(SE_MENU_MOVE, -1);
        }
        else if (menu->keys->pressed & B_BUTTON)
        {
            menu->gearState = PAUSE_BRO_LEAVES;
            sprite_turn_off(menu->bro);
        }
        else
        {
            if (menu->keys->fired & DPAD_UP)
            {
                u8 before = menu->gearList;

                if (GAME_FLAG(FLAG_BADGES))
                {
                    if (GAME_FLAG(FLAG_ACCESSORIES) && menu->gearList == GEAR_PANTS)
                        menu->gearList = GEAR_ACCESSORIES;
                    else if (menu->gearList == GEAR_PANTS)
                        menu->gearList = GEAR_BADGES;
                    else
                        menu->gearList--;
                }

                if (before != menu->gearList)
                {
                    play_sound(SE_MENU_MOVE, -1);
                    PAUSE_REDRAW(menu);
                    GEAR_CURSOR_PLACE(menu);
                }
            }
            else if (menu->keys->fired & DPAD_DOWN)
            {
                u8 before = menu->gearList;

                if (GAME_FLAG(FLAG_BADGES))
                {
                    if (GAME_FLAG(FLAG_ACCESSORIES) && menu->gearList == GEAR_ACCESSORIES)
                    {
                        menu->gearList = GEAR_PANTS;
                        PAUSE_REDRAW(menu);
                    }
                    else if (!GAME_FLAG(FLAG_ACCESSORIES) && menu->gearList == GEAR_BADGES)
                    {
                        menu->gearList = GEAR_PANTS;
                        PAUSE_REDRAW(menu);
                    }
                    else
                    {
                        menu->gearList++;
                        PAUSE_REDRAW(menu);
                    }
                }

                if (before != menu->gearList)
                {
                    play_sound(SE_MENU_MOVE, -1);
                    PAUSE_REDRAW(menu);
                    GEAR_CURSOR_PLACE(menu);
                }
            }
        }

        if (menu->keys->pressed & (L_BUTTON | R_BUTTON))
        {
            if (menu->gearBro == 1)
            {
                BRO_TURN_VOICE(room, SE_MARIO_HERE, SE_LUIGI_MISSES_MARIO, SE_MARIO_HERE);
                BRO_TURN_START(menu, menu->gearState, 5, 240);
            }

            if ((menu->keys->pressed & (L_BUTTON | R_BUTTON)) && menu->gearBro == 0)
            {
                BRO_TURN_VOICE(room, SE_MARIO_MISSES_LUIGI, SE_LUIGI_HERE, SE_LUIGI_HERE);
                BRO_TURN_START(menu, menu->gearState, 0, 16);
            }
        }
    }

    return 0;
}

/* The status page: B closes it, L and R turn to the other bro. */
u32 pause_status_input(struct PauseMenu *menu)
{
    struct Room *room;

    room = (struct Room *)menu->task.parent;

    if (menu->statusState != 0)
    {
        if (menu->statusState == PAUSE_BRO_LEAVES)
        {
            PAUSE_PAGE_FADE(menu);
            menu->page = PAUSE_SLIDE_STATUS;
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
            REG_BUF_WIN0H = WIN_RANGE(0, 240);
            REG_BUF_WININ = WIN_BG0 | WIN_BG3 | WIN_OBJ;
            REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
            menu->transActive = 1;
            play_sound(SE_MENU_BACK, -1);

            menu->layers->state = SLIDE_TO_OVERVIEW;
            PAUSE_LAYER_BACK(menu->layers[1], menu->bgBase[1], -160, -16, -120, 15, 1);
            PAUSE_LAYER_START(menu->layers[2], 0, -160, -16, 0, 0, 1);
            menu->redraw = PAUSE_REDRAW_FREE;

            set_irq_callback(IRQ_SLOT_VBLANK, NULL);
            DmaStop(0);
            menu->slideSpeed = 1;
            menu->slidePhase = 0;
            menu->statusState = PAUSE_BRO_SHOWN;
        }
        else
        {
            if (menu->bro->flags.animDone || (menu->bro->frame == 0 && menu->bro->animSpeed < 0))
            {
                menu->statusState = PAUSE_BRO_SHOWN;
                menu->statusBro ^= 1;
                sprite_set_anim(menu->bro, menu->statusBro + 1, -1, NULL, 0);
                sprite_turn_on(menu->bro);
                REG_BUF_BG2CNT = PAUSE_BGCNT(menu->bgBase[menu->statusBro * 2 + 4], 2);
                REG_BUF_BG1CNT = PAUSE_BGCNT(menu->bgBase[menu->statusBro * 2 + 3], 2);
                menu->redraw = PAUSE_REDRAW_TEXTS;
            }
        }
    }
    else
    {
        if (menu->keys->pressed & B_BUTTON)
        {
            menu->statusState = PAUSE_BRO_LEAVES;
            sprite_turn_off(menu->bro);
        }

        if (menu->keys->pressed & (L_BUTTON | R_BUTTON))
        {
            if (menu->statusBro == 0)
            {
                BRO_TURN_VOICE(room, SE_MARIO_MISSES_LUIGI, SE_LUIGI_HERE, SE_LUIGI_HERE);
                BRO_TURN_START(menu, menu->statusState, 0, 16);
            }

            if ((menu->keys->pressed & (L_BUTTON | R_BUTTON)) && menu->statusBro == 1)
            {
                BRO_TURN_VOICE(room, SE_MARIO_HERE, SE_LUIGI_MISSES_MARIO, SE_MARIO_HERE);
                BRO_TURN_START(menu, menu->statusState, 5, 240);
            }
        }
    }

    return 0;
}

/* The map page: B closes it, A shows and hides the names of the places. */
s32 pause_map_input(struct PauseMenu *menu)
{
    s32 j;
    struct Sprite **eggs;
    s32 i;

    if (menu->keys->pressed & B_BUTTON)
    {
        eggs = menu->neonEggs;

        /* Through marks, mark, starPieces and the first two of neonEggs, which lie one after the other. */
        for (i = 0; i < 9; i++)
        {
            if (menu->marks[i] != NULL)
                sprite_turn_off(menu->marks[i]);
        }

        for (j = 0; j < 5; j++)
        {
            if (eggs[j + 2] != NULL)
                sprite_turn_off(eggs[j + 2]);
        }

        PAUSE_PAGE_FADE(menu);
        menu->page = PAUSE_SLIDE_MAP;

        if (GAME_FLAG(FLAG_MAP_BG0))
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
        else
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON);

        menu->transActive = 1;
        play_sound(SE_MENU_BACK, -1);
        menu->layers->state = SLIDE_TO_OVERVIEW;
        PAUSE_LAYER_BACK(menu->layers[1], menu->bgBase[1], 160, 20, -120, 15, 1);
        PAUSE_LAYER_START(menu->layers[2], 0, 160, 20, 0, 0, 1);

        if (GAME_FLAG(FLAG_MAP_BG0))
        {
            PAUSE_LAYER_START(menu->layers[3], 0, 160, 20, 0, 0, 1);
        }

        menu->slideSpeed = 1;
        menu->slidePhase = 0;
    }
    else if (menu->keys->pressed & A_BUTTON)
    {
        if (menu->mapNames != NO_MAP)
        {
            play_sound(SE_MENU_MOVE, -1);
            menu->mapNames ^= 1;
            sprite_set_anim(menu->cursor, menu->mapNames, -1, NULL, 0);
            sprite_turn_on(menu->cursor);
        }
    }
}
