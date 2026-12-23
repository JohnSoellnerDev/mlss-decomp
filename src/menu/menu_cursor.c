/* agbcc: -fno-builtin */
/* The pause menu: what the keys do on its pages, and its sprites. */

#include "global.h"
#include "struct/pause_menu.h"
#include "struct/room.h"
#include "struct/palette_fader.h"
#include "struct/script.h"
#include "struct/sys.h"
#include "struct/items.h"
#include "struct/obj_list.h"
#include "system/ram_routines.h"
#include "gfx/sprite_parts.h"
#include "menu/char_menu.h"
#include "menu/menu_cursor.h"
#include "menu/menu_objects.h"
#include "scene/obj_blocks.h"
#include "scene/script_owner.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "system/link_window.h"
#include "menu/item_use.h"
#include "scene/sprite_nodes.h"
#include "system/mt19937.h"
#include "agb/libagbsyscall.h"
#include "struct/task.h"
#include "struct/obj_list_head.h"
#include "struct/field_map.h"
#include "struct/menu_sound.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/map_picture.h"

/* A page is about to slide in or out: the palettes fade away meanwhile. */
#define PAUSE_PAGE_FADE(menu)                                                                  \
    {                                                                                          \
        palette_fade_start((menu)->fader, PALETTE_FADE_OUT, 0, 8, 0xFFFF, 0xFFFF, NULL, NULL); \
        (menu)->busy = 1;                                                                      \
    }

/* Copies the tilemap of a page to the n-th screen block of those behind the graphics */
#define PAUSE_LOAD_MAP(menu, map, n) \
    MEM_COPY((menu)->pageMaps[map], (void *)((menu)->vramEnd + (VRAM + (n) * 0x800)), 0x800)

/* Moves a layer to `to` and back from `from` with the new tilemap at `base` */
#define PAUSE_LAYER_START(layer, base, to, stepTo, from, stepFrom, visible) \
    {                                                                       \
        (layer).charBase = (base);                                          \
        (layer).state = 1;                                                  \
        (layer).target = (to);                                              \
        (layer).step = (stepTo);                                            \
        (layer).end = (from);                                               \
        (layer).stepBack = (stepFrom);                                      \
        (layer).on = (visible);                                             \
    }

/* The same, written in another order */
#define PAUSE_LAYER_BACK(layer, base, to, stepTo, from, stepFrom, visible) \
    {                                                                      \
        (layer).charBase = (base);                                         \
        (layer).state = 1;                                                 \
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
        (menu)->title->flags.bits.hold = 1;                          \
        play_sound(SE_MENU_CONFIRM, -1);                             \
        (menu)->slideMax = (menu)->title->y;                         \
        (menu)->slideStep = ((menu)->title->y + 16) / 16;            \
        (menu)->slideMin = 0xF0;                                     \
    }

/* The texts of the page are drawn again, in two steps. */
#define PAUSE_REDRAW(menu)                   \
    {                                        \
        (menu)->redraw = PAUSE_REDRAW_TEXTS; \
        (menu)->redrawStep = 1;              \
    }

/* L or R on the gear and the status page: the picture of the bro turns to the other one (backwards to Mario). */
#define BRO_TURN_START(menu, state, frame, speed)        \
    {                                                    \
        state = PAUSE_BRO_TURNS;                         \
        sprite_set_anim((menu)->bro, 0, frame, NULL, 0); \
        sprite_turn_on((menu)->bro);                     \
        (menu)->bro->animSpeed = (speed);                \
        (menu)->bro->flags.bits.mode = ANIM_HOLD_LAST;   \
    }

/* The voice for that, which depends on who is there */
#define BRO_TURN_VOICE(room, onlyMario, onlyLuigi, both) \
    {                                                    \
        if (!(room->together || room->switching))        \
        {                                                \
            if (!ROOM_LUIGI_LEADS(room))                 \
                play_sound(onlyMario, -1);               \
            else                                         \
                play_sound(onlyLuigi, -1);               \
        }                                                \
        else                                             \
        {                                                \
            play_sound(both, -1);                        \
        }                                                \
    }

#define MENU_SPRITE_DEPTH 0xEFFF

/* The row under the cursor on the overview */
#define PAUSE_ROW_Y(menu) ((menu)->row * 24 - ((menu)->rowCount * 8 - 0x46))

static inline u8 pause_menu_leave(u32 se)
{
    play_sound(se, -1);
    return PAUSE_LEAVE;
}

/* One frame of the open menu: waits while a page slides in or out, else runs the page. On the gear page the icon of a
 * gear that is put on flies to its place first. Returns PAUSE_LEAVE when the menu is to close. */
u8 pause_menu_input(struct PauseMenu *menu)
{
    struct PaletteFader *fader;

    if (menu->busy != 0)
    {
        fader = menu->fader;
        if (fader->fadeFrames - fader->fadeLevel == 5)
        {
            palette_fade_hold(fader);
            menu->busy = 2;
        }
        if (menu->busy == 2)
        {
            if (menu->page <= PAUSE_PAGE_MAP)
            {
                palette_fade_resume(menu->fader, 1);
                menu->busy = 3;
            }
        }
        else if (menu->busy == 3)
        {
            if ((u8)palette_fade_state(menu->fader) == 0)
            {
                menu->busy = 0;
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
            if (spline_path_step(menu->spline, &menu->iconX, &menu->iconY) == 0)
            {
                u8 *rows[3];
                u32 row;

                rows[0] = menu->pants;
                rows[1] = menu->badges;
                rows[2] = menu->accessories;
                sprite_set_anim(menu->badge, 6, -1, NULL, 0);
                sprite_turn_on(menu->badge);
                menu->badge->flags.bits.mode = ANIM_VANISH;
                row = GEAR_LIST(menu);
                gear_equip(row, rows[row][menu->gearCursor], menu->gearBro, 0);
                menu->gearSwap = 2;
                PAUSE_REDRAW(menu);
                play_sound(SE_ITEM_USED, -1);
            }
        }
        else if (menu->gearSwap == 2)
        {
            if (menu->badge->flags.bits.animDone)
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
    struct KeyRecord *menuKeys = menu->keys;

    if (menuKeys->fired & DPAD_UP)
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
    else if (menuKeys->fired & DPAD_DOWN)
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
    else if (menuKeys->pressed & A_BUTTON)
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
            PAUSE_LAYER_START(menu->layers[1], menu->vramEnd, -0x88, -0x10, -0x50, 9, 1);
            PAUSE_LAYER_START(menu->layers[2], menu->vramEnd + 0x1000, 0, 2, 0x50, -0x6, 0);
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
            menu->bgBase[4] = menu->vramEnd + 0x800;
            menu->bgBase[5] = menu->vramEnd + 0x1000;
            menu->bgBase[6] = menu->vramEnd + 0x1800;
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
            REG_BUF_WININ = WIN_BG0 | WIN_BG1 | WIN_BG3 | WIN_OBJ;
            menu->transActive = 1;
            menu->layers->state = SLIDE_TO_PAGE;
            PAUSE_LAYER_START(menu->layers[1], menu->bgBase[menu->gearBro + 3], -0x88, -0x10, -0xA0, 0x14, 1);
            PAUSE_LAYER_START(menu->layers[2], menu->bgBase[6], 0, 2, 0x50, -0x8, 0);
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
            menu->bgBase[4] = menu->vramEnd + 0x800;
            menu->bgBase[5] = menu->vramEnd + 0x1000;
            menu->bgBase[6] = menu->vramEnd + 0x1800;
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
            REG_BUF_WININ = WIN_BG0 | WIN_BG3 | WIN_OBJ;
            menu->transActive = 1;
            menu->layers->state = SLIDE_TO_PAGE;
            PAUSE_LAYER_START(menu->layers[1], menu->bgBase[menu->statusBro * 2 + 4], -0x78, -0xF, -0xA0,
                              0x14, 1);
            PAUSE_LAYER_START(menu->layers[2], menu->bgBase[menu->statusBro * 2 + 3], 0, 8, -0xA0, 0x14, 0);
            menu->redraw = PAUSE_REDRAW_ALLOC;
            PAUSE_TITLE_TO_TOP(menu);
        }
        else if (menu->row == menu->rowCount - 1 && GAME_FLAG(FLAG_MAP))
        {
            PAUSE_PAGE_FADE(menu);
            menu->page = PAUSE_SLIDE_MAP;
            dma_copy_or_queue(menu->mapPicture->tileBuf, BG_TILES(2, 0), 0x6000, 0x20, 0);
            dma_copy_or_queue(menu->mapPicture->bgBuf, BG_MAP(28), 0x1800, 0x20, 0);
            if (menu->labelGfx[0] != NULL)
                cpu_fast_set((void *)ALIGN_UP(menu->labelGfx[0], 32),
                             (void *)(VRAM_END - menu->labelWidth[0] * 8), menu->labelWidth[0] * 2);
            if (menu->labelGfx[1] != NULL)
                cpu_fast_set((void *)ALIGN_UP(menu->labelGfx[1], 32),
                             (void *)(VRAM_END - menu->labelWidth[0] * 8 - menu->labelWidth[1] * 8),
                             menu->labelWidth[1] * 2);
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
            menu->transActive = 1;
            menu->layers->state = SLIDE_TO_PAGE;
            PAUSE_LAYER_START(menu->layers[1], 0xF600, -0x78, -0xF, 0xA0, -0x14, 1);
            PAUSE_LAYER_START(menu->layers[2], 0xE800, 0, 8, 0xA0, -0x14, 0);
            if (GAME_FLAG(FLAG_MAP_BG0))
            {
                PAUSE_LAYER_START(menu->layers[3], 0xE000, 0, 8, 0xA0, -0x14, 0);
            }
            REG_BUF_WININ = WIN_BG3 | WIN_OBJ;
            PAUSE_TITLE_TO_TOP(menu);
        }
        else
        {
            play_sound(SE_MENU_INVALID, -1);
        }
    }
    else if (menuKeys->pressed & B_BUTTON)
    {
        play_sound(SE_MENU_BACK, -1);
        return PAUSE_LEAVE;
    }
    else if (menuKeys->held == SELECT_BUTTON && menuKeys->pressed == SELECT_BUTTON)
    {
        return pause_menu_leave(0x61);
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
            (obj)->itemPick[(obj)->itemList] &= 0x7F;                                     \
            sprite_turn_off((obj)->cursor);                                               \
        }                                                                                 \
        else if ((oldCount) == 7 && (obj)->itemCount[(obj)->itemList] == 6)               \
        {                                                                                 \
            (obj)->itemPick[(obj)->itemList] = 0;                                         \
            (obj)->itemRow[(obj)->itemList] = 0;                                          \
        }                                                                                 \
        else                                                                              \
        {                                                                                 \
            (obj)->itemPick[(obj)->itemList] &= 0x7F;                                     \
            if ((obj)->itemCount[(obj)->itemList] - 1 < (obj)->itemPick[(obj)->itemList]) \
            {                                                                             \
                (obj)->itemPick[(obj)->itemList] = (obj)->itemCount[(obj)->itemList] - 1; \
                if ((obj)->itemCount[(obj)->itemList] - 1 <= 5 &&                         \
                    (obj)->itemPick[(obj)->itemList] < (obj)->itemRow[(obj)->itemList])   \
                    (obj)->itemRow[(obj)->itemList] = (obj)->itemPick[(obj)->itemList];   \
            }                                                                             \
        }                                                                                 \
    }

/* Puts the cursor on the row of the item under it. */
static inline void item_cursor_place(struct PauseMenu *menu)
{
    menu->cursor->x = 0x4E;
    menu->cursor->y = menu->itemRow[menu->itemList] * 11 + 12;
}

/* The same, and shows the cursor if the list is not empty. */
static inline void item_cursor_show(struct PauseMenu *menu)
{
    if (menu->itemCount[menu->itemList] != 0)
        sprite_turn_on(menu->cursor);
    menu->cursor->x = 0x4E;
    menu->cursor->y = menu->itemRow[menu->itemList] * 11 + 12;
}

/* BG2CNT with the tilemap for items that raise a stat, which shows one number per bro instead of HP and BP. */
static inline u16 item_details_bgcnt(struct PauseMenu *menu)
{
    return ((((menu->vramEnd + 0x800) / 0x800) & 0x1F) << 8) | 2;
}

/* item_cursor_place as a macro */
#define ITEM_CURSOR_PLACE(obj)                                        \
    {                                                                 \
        (obj)->cursor->x = 0x4E;                                      \
        (obj)->cursor->y = (obj)->itemRow[(obj)->itemList] * 11 + 12; \
    }

/* enum ItemKind of the item under the cursor */
#define CHOSEN_ITEM_KIND(obj) (gItemTable[(obj)->items[(obj)->itemPick[(obj)->itemList] & 0x7F]].kind)

/* The cursor is on another item. */
#define ITEM_ENTRY_CHANGED(obj, oldSprite)                                                                   \
    {                                                                                                        \
        if ((obj)->itemCount[(obj)->itemList] != 1)                                                          \
            play_sound(SE_MENU_MOVE, -1);                                                                    \
        ITEM_CURSOR_PLACE(obj);                                                                              \
        if ((obj)->itemList == BAG_ITEMS)                                                                    \
        {                                                                                                    \
            if ((u8)(CHOSEN_ITEM_KIND(obj) - 4) <= 5)                                                        \
                REG_BUF_BG2CNT = item_details_bgcnt(obj);                                                    \
            else                                                                                             \
                REG_BUF_BG2CNT = (((obj)->vramEnd / 0x800) << 8) | 2;                                        \
        }                                                                                                    \
        else if ((obj)->itemList == BAG_KEY_ITEMS)                                                           \
        {                                                                                                    \
            if ((oldSprite) != gKeyItemTable[(obj)->keyItems[(obj)->itemPick[(obj)->itemList]]].sprite)      \
            {                                                                                                \
                (obj)->rebuildItem = 1;                                                                      \
            }                                                                                                \
            else                                                                                             \
            {                                                                                                \
                sprite_set_anim((obj)->item,                                                                 \
                                gKeyItemTable[(obj)->keyItems[(obj)->itemPick[(obj)->itemList]]].record, -1, \
                                0, 0);                                                                       \
                sprite_turn_on((obj)->item);                                                                 \
            }                                                                                                \
        }                                                                                                    \
        PAUSE_REDRAW(obj);                                                                                   \
        (obj)->reelMode = STAT_REEL_ROLLS;                                                                   \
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
        if ((obj)->itemList == BAG_KEY_ITEMS)                                                               \
            sprite_turn_on((obj)->item);                                                                    \
        else if ((obj)->itemList == BAG_ITEMS &&                                                            \
                 (kind_ = CHOSEN_ITEM_KIND(obj)) >= ITEM_KIND_RAISE_MAX_HP && kind_ <= ITEM_KIND_RAISE_DEF) \
            REG_BUF_BG2CNT = item_details_bgcnt(obj);                                                       \
        else                                                                                                \
            REG_BUF_BG2CNT = (((obj)->vramEnd / 0x800) << 8) | 2;                                           \
        play_sound(SE_MENU_MOVE, -1);                                                                       \
        ITEM_CURSOR_PLACE(obj);                                                                             \
        PAUSE_REDRAW(obj);                                                                                  \
        (obj)->reelMode = STAT_REEL_ROLLS;                                                                  \
    }

/* The items page with its three lists. Up and Down choose an item, L and R another list, A picks an item and then the bro
 * it is for, B goes back. An item that raises a random stat shows a reel with the stats, which stops when the item is
 * used; the stat stays for 60 frames. Returns 2 when the page closes. */
u8 pause_items_input(struct PauseMenu *menu)
{
    struct Room *room;
    struct BroCursorX icons;
    u8 mode;
    u8 count;
    u32 pressed;
    u32 result;
    u32 aPlace; /* place under the cursor when A is pressed (0 in that path) */
    u8 done;

    room = (struct Room *)menu->task.parent;
    icons = gBroCursorX;
    mode = menu->reelMode;
    if (mode == 0)
    {
        if (++menu->reelTimer % 6 == 0)
        {
            menu->reelPrev = menu->reelStat;
            menu->reelStat = mt19937_next() % 6;
            if (menu->reelStat == menu->reelPrev)
            {
                if (++menu->reelStat > 5)
                    menu->reelStat = 0;
            }
        }
    }
    else if (mode == 2)
    {
        u8 oldCount;

        if (++menu->reelTimer > 60)
        {
            oldCount = menu->itemCount[menu->itemList];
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
    if (menu->rebuildItem != 0 && (done = menu->redraw) == 0)
    {
        sprite_change(menu->item, 7, gKeyItemTable[menu->keyItems[menu->itemPick[menu->itemList]]].sprite, 1,
                      -1, -1, -1, -1);
        sprite_set_anim(menu->item, gKeyItemTable[menu->keyItems[menu->itemPick[menu->itemList]]].record, -1,
                        NULL, done);
        sprite_turn_on(menu->item);
        menu->rebuildItem = done;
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
                menu->cursor->y = 0x5D;
            }
        }
        else if ((menu->keys->pressed & DPAD_RIGHT) && menu->target != ITEM_TARGET_BOTH)
        {
            if (menu->target != 0)
            {
                menu->target = 0;
                play_sound(SE_MENU_MOVE, -1);
                menu->cursor->x = icons.image[menu->target];
                menu->cursor->y = 0x5D;
            }
        }
        else
        {
            pressed = menu->keys->pressed & A_BUTTON;
            if (pressed)
            {
                u16 stats[6] = {
                    gParty->bros[menu->target].maxHpBase,  gParty->bros[menu->target].speedBase,
                    gParty->bros[menu->target].stacheBase, gParty->bros[menu->target].maxBpBase,
                    gParty->bros[menu->target].powBase,    gParty->bros[menu->target].defBase,
                };

                result = 0;
                if (PICKED_ITEM(menu).kind == ITEM_KIND_RAISE_CHOSEN)
                {
                    /* the reel stops at a stat that is not at its maximum yet */
                    if (!room->together && room->leader == menu->target)
                    {
                        menu->reelStat = STAT_REEL_NONE;
                    }
                    else
                    {
                        s32 tries;

                        for (tries = 0; tries < 6; tries++)
                        {
                            if (stats[menu->reelStat] < STAT_MAX)
                            {
                                menu->reelMode = STAT_REEL_STOPPED;
                                break;
                            }
                            if (++menu->reelStat == 6)
                                menu->reelStat = 0;
                        }
                        if (tries == 6)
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
                            item_apply(menu->items[ITEM_PICK(menu)], menu->target, menu->reelStat) == 1)
                            result = 1;
                    }
                    else if ((u8)(menu->items[ITEM_PICK(menu)] - 4) <= 3)
                    {
                        if (item_apply(menu->items[ITEM_PICK(menu)], menu->target, menu->reelStat) == 1)
                            result = 1;
                    }
                    else if (item_apply(menu->items[ITEM_PICK(menu)], menu->target, menu->reelStat) == 1)
                    {
                        result = 1;
                    }
                    if (!result)
                    {
                        play_sound(SE_MENU_INVALID, -1);
                    }
                    else
                    {
                        {
                            u8 oldCount = menu->itemCount[menu->itemList];

                            menu->target = 0;
                            menu->itemCount[menu->itemList] =
                                item_list_fill(menu->items, ITEM_ANYWHERE, BAG_ITEMS);
                            ITEM_LIST_FIX_CURSOR(menu, oldCount);
                        }
                        sprite_set_anim(menu->cursor, 0, 0, NULL, 0);
                        item_cursor_place(menu);
                        play_sound(SE_ITEM_USED, -1);
                        PAUSE_REDRAW(menu);
                    }
                }
            }
            else if (menu->keys->pressed & B_BUTTON)
            {
                menu->itemPick[menu->itemList] &= 0x7F;
                menu->target = pressed;
                play_sound(SE_MENU_BACK, -1);
                sprite_set_anim(menu->cursor, 0, 0, NULL, pressed);
                ITEM_CURSOR_PLACE(menu);
                PAUSE_REDRAW(menu);
            }
        }
    }
    else
    {
        if ((menu->keys->fired & DPAD_UP) && (count = menu->itemCount[menu->itemList]) != 0)
        {
            u16 oldSprite;
            u8 place;

            if (menu->itemList == BAG_KEY_ITEMS)
                oldSprite = gKeyItemTable[menu->keyItems[menu->itemPick[menu->itemList]]].sprite;
            if (menu->itemPick[menu->itemList] == 0)
                menu->itemPick[menu->itemList] = count - 1;
            else
                menu->itemPick[menu->itemList] = menu->itemPick[menu->itemList] - 1;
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
                if ((menu->keys->pressed & A_BUTTON) && (aPlace = menu->itemList) == 0)
                {
                    u32 savedHp = 0;
                    u32 side;

                    if (!room->together)
                    {
                        savedHp = gParty->bros[(side = room->leader) ^ 1].hp;
                        gParty->bros[side ^ 1].hp = aPlace;
                    }
                    menu->target = item_find_target(menu->items[menu->itemPick[menu->itemList]]);
                    if (!(PICKED_ITEM(menu).flags & 1))
                        menu->target |= 0xFF;
                    if (gParty->bros[(side = room->leader) ^ 1].hp == 0)
                        gParty->bros[side ^ 1].hp = savedHp;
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
                            menu->cursor->y = 0x5D;
                        }
                        else
                        {
                            menu->cursor->x = 0x66;
                            menu->cursor->y = 0x35;
                            sprite_set_anim(menu->cursor, 5, 0, NULL, aPlace);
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
                        menu->reelMode = aPlace;
                        menu->cursor->x = icons.image[menu->target];
                        menu->cursor->y = 0x5D;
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
                        PAUSE_LAYER_BACK(menu->layers[1], menu->bgBase[1], -0x50, -0x8, -0x80, 0x10, 1);
                        PAUSE_LAYER_START(menu->layers[2], 0, 0x50, 6, 0, 0, 1);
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
                            menu->itemList = 2;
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

/* The gear page: A opens a list and puts a gear on, B closes the list or the page, L and R turn to the other bro. */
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
            PAUSE_LAYER_BACK(menu->layers[1], menu->bgBase[1], -0xA0, -0x14, -0x88, 0x10, 1);
            PAUSE_LAYER_START(menu->layers[2], 0, 0x50, 8, 0, 0, 1);
            menu->redraw = mode;
            set_irq_callback(IRQ_SLOT_VBLANK, NULL);
            DmaStop(0);
            menu->slideSpeed = 1;
            menu->slidePhase = 0;
            menu->gearState = PAUSE_BRO_SHOWN;
        }
        else
        {
            struct Sprite *page = menu->bro;

            if (page->flags.bits.animDone || (page->frame == 0 && page->animSpeed < 0))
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
                    menu->iconPath[0][0] = 0x64;
                    menu->iconPath[0][1] = menu->gearScroll * 11 + 0x18;
                    menu->iconPath[2][0] = 0x64;
                    menu->iconPath[2][1] = 8;
                    menu->iconPath[1][0] = 0x50;
                    menu->iconPath[1][1] = DIV(menu->iconPath[0][1] + menu->iconPath[2][1], 2);
                    spline_path_start(menu->spline, menu->iconPath[0], 3, 0x1000);
                    menu->iconX = 0x6400;
                    menu->iconY = (menu->gearScroll * 11 + 0x18) << 8;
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
                    menu->gearScroll = count - 1;
                else if (menu->gearScroll != 0)
                    menu->gearScroll--;
                play_sound(SE_MENU_MOVE, -1);
                menu->cursor->y = menu->gearScroll * 11 + 0x1C;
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
                    menu->gearScroll = 0;
                else if (menu->gearScroll != 5)
                    menu->gearScroll++;
                play_sound(SE_MENU_MOVE, -1);
                menu->cursor->y = menu->gearScroll * 11 + 0x1C;
                PAUSE_REDRAW(menu);
            }
        }
        else if (menu->keys->pressed & A_BUTTON)
        {
            menu->gearCursor = menu->gearCount[menu->gearList] - 1;
            menu->gearScroll = 0;
            menu->gearList |= GEAR_LIST_OPEN;
            menu->cursor->y = menu->gearScroll * 11 + 0x1C;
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
                    if (GAME_FLAG(FLAG_ACCESSORIES) && menu->gearList == 0)
                        menu->gearList = 2;
                    else if (menu->gearList == 0)
                        menu->gearList = 1;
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
                    if (GAME_FLAG(FLAG_ACCESSORIES) && menu->gearList == 2)
                    {
                        menu->gearList = 0;
                        PAUSE_REDRAW(menu);
                    }
                    else if (!GAME_FLAG(FLAG_ACCESSORIES) && menu->gearList == 1)
                    {
                        menu->gearList = 0;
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
                BRO_TURN_START(menu, menu->gearState, 5, 0xF0);
            }
            if ((menu->keys->pressed & (L_BUTTON | R_BUTTON)) && menu->gearBro == 0)
            {
                BRO_TURN_VOICE(room, SE_MARIO_MISSES_LUIGI, SE_LUIGI_HERE, SE_LUIGI_HERE);
                BRO_TURN_START(menu, menu->gearState, 0, 0x10);
            }
        }
    }
    return 0;
}

/* The status page: B closes it, L and R turn to the other bro. */
u32 pause_status_input(struct PauseMenu *menu)
{
    struct Room *room;
    struct BgLayer *volatile *layers;
    struct Sprite *sprite;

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
            layers = &menu->layers;
            (*layers)->state = SLIDE_TO_OVERVIEW;
            PAUSE_LAYER_BACK((*layers)[1], menu->bgBase[1], -0xA0, -0x10, -0x78, 0xF, 1);
            PAUSE_LAYER_START((*layers)[2], 0, -0xA0, -0x10, 0, 0, 1);
            menu->redraw = PAUSE_REDRAW_FREE;
            set_irq_callback(IRQ_SLOT_VBLANK, NULL);
            DmaStop(0);
            menu->slideSpeed = 1;
            menu->slidePhase = 0;
            menu->statusState = PAUSE_BRO_SHOWN;
        }
        else
        {
            sprite = menu->bro;
            if (sprite->flags.bits.animDone || (sprite->frame == 0 && sprite->animSpeed < 0))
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
                BRO_TURN_START(menu, menu->statusState, 0, 0x10);
            }
            if ((menu->keys->pressed & (L_BUTTON | R_BUTTON)) && menu->statusBro == 1)
            {
                BRO_TURN_VOICE(room, SE_MARIO_HERE, SE_LUIGI_MISSES_MARIO, SE_MARIO_HERE);
                BRO_TURN_START(menu, menu->statusState, 5, 0xF0);
            }
        }
    }
    return 0;
}

/* The map page: B closes it, A shows and hides the names of the places. */
s32 pause_map_input(struct PauseMenu *menu)
{
    s32 j;
    struct KeyRecord *keys;
    u16 pressed;
    struct Sprite **sprites;
    struct Sprite **beans;
    struct BgLayer *volatile *layers;
    s32 i;
    u8 *form;

    keys = menu->keys;
    pressed = keys->pressed & B_BUTTON;
    if (pressed)
    {
        beans = menu->neonEggs;
        layers = &menu->layers;
        sprites = menu->marks;
        for (i = 0; i < 9; i++)
        {
            if (sprites[i] != NULL)
                sprite_turn_off(sprites[i]);
        }
        for (j = 0; j < 5; j++)
        {
            if (beans[j + 2] != NULL)
                sprite_turn_off(beans[j + 2]);
        }
        PAUSE_PAGE_FADE(menu);
        menu->page = PAUSE_SLIDE_MAP;
        if (GAME_FLAG(FLAG_MAP_BG0))
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
        else
            menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
        menu->transActive = 1;
        play_sound(SE_MENU_BACK, -1);
        (*layers)->state = SLIDE_TO_OVERVIEW;
        PAUSE_LAYER_BACK((*layers)[1], menu->bgBase[1], 0xA0, 0x14, -0x78, 0xF, 1);
        PAUSE_LAYER_START((*layers)[2], 0, 0xA0, 0x14, 0, 0, 1);
        if (GAME_FLAG(FLAG_MAP_BG0))
        {
            PAUSE_LAYER_START((*layers)[3], 0, 0xA0, 0x14, 0, 0, 1);
        }
        menu->slideSpeed = 1;
        menu->slidePhase = 0;
    }
    else if (keys->pressed & A_BUTTON)
    {
        form = &menu->mapForm;
        if (*form != 0xFF)
        {
            play_sound(SE_MENU_MOVE, -1);
            *form ^= 1;
            sprite_set_anim(menu->cursor, *form, -1, NULL, 0);
            sprite_turn_on(menu->cursor);
        }
    }
}

extern const struct MapPlace gMapPlaces[];

/* Creates the sprites of the menu: the cursor, the titles, the bros, the picture of the key item and what stands on the
 * map: the bros, the goal, the missing pieces of the Beanstar and neon eggs. */
void pause_menu_create_sprites(struct PauseMenu *menu)
{
    struct Room *room;
    s32 i;
    s32 k;

    room = (struct Room *)menu->task.parent;
    obj_palettes_load(5, 0x6000, 0, 0, 0, &menu->slotMask, -1);
    menu->cursor = sprite_new(5, 0x6000, 1, -1, -1, -1, -1);
    sprite_set_anim(menu->cursor, 0, -1, NULL, 0);
    sprite_turn_on(menu->cursor);
    if (menu->mode != PAUSE_MODE_PLAYER)
    {
        if (menu->page == PAUSE_PAGE_OVERVIEW)
        {
            menu->cursor->x = 0x18;
            menu->cursor->y = PAUSE_ROW_Y(menu);
            SPRITE_SET_PRIORITIES(menu->cursor, 1);
        }
    }
    else
    {
        menu->cursor->x = 0x18;
        menu->cursor->y = PAUSE_ROW_Y(menu);
        SPRITE_SET_PRIORITIES(menu->cursor, 1);
    }
    menu->cursor->depth = MENU_SPRITE_DEPTH;
    SPRITE_PLAIN(menu->cursor);

    menu->title = sprite_new(5, 0x6000, 1, -1, -1, -1, -1);
    if (menu->mode != PAUSE_MODE_PLAYER && menu->page != PAUSE_PAGE_OVERVIEW)
        sprite_set_anim(menu->title, menu->page + 1, -1, NULL, 0);
    else
        sprite_set_anim(menu->title, 1, -1, NULL, 0);
    sprite_turn_on(menu->title);
    menu->title->x = 0x18;
    if (menu->mode != PAUSE_MODE_PLAYER && menu->page != PAUSE_PAGE_OVERVIEW)
    {
        menu->title->y = 0x10;
        menu->title->flags.bits.hold = 1;
    }
    else
    {
        menu->title->y = PAUSE_ROW_Y(menu);
    }
    menu->title->depth = MENU_SPRITE_DEPTH;
    SPRITE_SET_PRIORITIES(menu->title, 1);
    SPRITE_PLAIN(menu->title);

    menu->badge = sprite_new(5, 0x6000, 1, -1, -1, -1, -1);
    sprite_set_anim(menu->badge, 6, -1, NULL, 0);
    menu->badge->x = 0x6C;
    menu->badge->y = 0x10;
    menu->badge->depth = MENU_SPRITE_DEPTH;
    SPRITE_SET_PRIORITIES(menu->badge, 0);
    SPRITE_PLAIN(menu->badge);
    menu->badge->flags.bits.mode = ANIM_VANISH;

    if (GAME_FLAG(FLAG_MAP) && menu->mode == PAUSE_MODE_PLAYER && menu->mapForm != 0xFF)
    {
        obj_palettes_load(7, 0x80B2, 0, 0, 0, &menu->slotMask, -1);
        for (i = 0; i < 2; i++)
        {
            menu->marks[i] = sprite_new(7, 0x80D8, 1, -1, -1, -1, -1);
            if ((read_var(VAR_MAP_GOAL) == 0x16 || read_var(VAR_MAP_GOAL) == 0x19) && i == 0)
                sprite_set_anim(menu->marks[i], 2, -1, NULL, 0);
            else
                sprite_set_anim(menu->marks[i], i, -1, NULL, 0);
            if (read_var(VAR_MAP_GOAL) == 0x16 && i == 0)
            {
                menu->marks[i]->x = gMapPlaces[21].x;
                menu->marks[i]->y = gMapPlaces[21].y;
            }
            else if (read_var(VAR_MAP_GOAL) == 0x19 && i == 0)
            {
                menu->marks[i]->x = gMapPlaces[25].x;
                menu->marks[i]->y = gMapPlaces[25].y;
            }
            else
            {
                if (menu->area[0] == menu->area[1])
                {
                    struct Sprite *mark = menu->marks[i];
                    s32 x = gMapPlaces[menu->area[i]].x + (i != 0 ? -5 : 6);

                    mark->x = x;
                }
                else
                {
                    menu->marks[i]->x = gMapPlaces[menu->area[i]].x;
                }
                menu->marks[i]->y = gMapPlaces[menu->area[i]].y;
            }
            if (i == room->leader)
                menu->marks[i]->depth = 0xDFFF;
            else
                menu->marks[i]->depth = MENU_SPRITE_DEPTH;
            SPRITE_SET_PRIORITIES(menu->marks[i], 0);
            SPRITE_PLAIN(menu->marks[i]);
        }

        obj_palettes_load(7, 0x80B4, 0, 0, 0, &menu->slotMask, -1);
        if ((read_var(VAR_STAR_PIECES) & 0x80) != 0)
        {
            u8 bit = 1;
            s32 j;

            for (j = 0; j < 4; j++, bit <<= 1)
            {
                s32 slot = j + 26;

                if ((read_var(VAR_STAR_PIECES) & bit) == 0)
                {
                    menu->starPieces[j] = sprite_new(7, 0x80DA, 1, -1, -1, -1, -1);
                    sprite_set_anim(menu->starPieces[j], j, -1, NULL, 0);
                    if (j == 0 && (read_var(VAR_STAR_PIECES) & 0x40))
                    {
                        menu->starPieces[j]->x = gMapPlaces[slot + 4].x;
                        menu->starPieces[j]->y = gMapPlaces[slot + 4].y;
                    }
                    else
                    {
                        menu->starPieces[j]->x = gMapPlaces[slot].x;
                        menu->starPieces[j]->y = gMapPlaces[slot].y;
                    }
                    SPRITE_SET_PRIORITIES(menu->starPieces[j], 1);
                    menu->starPieces[j]->depth = MENU_SPRITE_DEPTH;
                    SPRITE_PLAIN(menu->starPieces[j]);
                }
            }
        }
        else if (read_var(VAR_MAP_GOAL) != 0 && read_var(VAR_MAP_GOAL) != 0x19)
        {
            menu->mark = sprite_new(7, 0x80DB, 1, -1, -1, -1, -1);
            sprite_set_anim(menu->mark, 0, -1, NULL, 0);
            menu->mark->x = gMapPlaces[read_var(VAR_MAP_GOAL)].x;
            menu->mark->y = gMapPlaces[read_var(VAR_MAP_GOAL)].y;
            SPRITE_SET_PRIORITIES(menu->mark, 1);
            menu->mark->depth = MENU_SPRITE_DEPTH;
            SPRITE_PLAIN(menu->mark);
        }

        if (read_var(VAR_NEON_EGGS) & 0x80)
        {
            u8 bit = 1;
            s32 j;

            obj_palettes_load(7, 0x80B3, 0, 0, 0, &menu->slotMask, -1);
            for (j = 0; j < 7; j++, bit <<= 1)
            {
                s32 slot = j + 31;

                if ((read_var(VAR_NEON_EGGS) & bit) == 0)
                {
                    menu->neonEggs[j] = sprite_new(7, 0x80D9, 1, -1, -1, -1, -1);
                    sprite_set_anim(menu->neonEggs[j], j, -1, NULL, 0);
                    menu->neonEggs[j]->x = gMapPlaces[slot].x;
                    menu->neonEggs[j]->y = gMapPlaces[slot].y;
                    SPRITE_SET_PRIORITIES(menu->neonEggs[j], 1);
                    menu->neonEggs[j]->depth = MENU_SPRITE_DEPTH;
                    SPRITE_PLAIN(menu->neonEggs[j]);
                }
            }
        }
    }

    obj_palettes_load(5, 0x6002, 0, 0, 0, &menu->slotMask, -1);
    if (!room->together && !room->switching)
    {
        if (!ROOM_LUIGI_LEADS(room))
            menu->bro = sprite_new(5, 0x6003, 1, -1, -1, -1, -1);
        else
            menu->bro = sprite_new(5, 0x6004, 1, -1, -1, -1, -1);
    }
    else
    {
        menu->bro = sprite_new(5, 0x6002, 1, -1, -1, -1, -1);
    }
    sprite_set_anim(menu->bro, 1, -1, NULL, 0);
    menu->bro->x = 0x28;
    menu->bro->y = 0x2E;
    menu->bro->depth = MENU_SPRITE_DEPTH;
    SPRITE_SET_PRIORITIES(menu->bro, 1);
    SPRITE_PLAIN(menu->bro);

    if (menu->itemCount[1] != 0)
    {
        menu->item = sprite_new(7, gKeyItemTable[menu->keyItems[menu->itemPick[menu->itemList]]].sprite, 1,
                                -1, -1, -1, -1);
        sprite_set_anim(menu->item, gKeyItemTable[menu->keyItems[menu->itemPick[menu->itemList]]].record, -1,
                        NULL, 0);
        menu->item->x = 0xC8;
        menu->item->y = 0x34;
        menu->item->depth = MENU_SPRITE_DEPTH;
        SPRITE_SET_PRIORITIES(menu->item, 1);
        SPRITE_PLAIN(menu->item);
    }

    for (k = 0; k < 2; k++)
    {
        if (gPartySpriteRecs[k].spriteId == 0 || (!room->together && !room->switching && room->leader != k))
        {
            obj_palettes_load(5, 0x6002, 0, 0, 0, &menu->slotMask, -1);
            menu->bros[k] = sprite_new(5, 0x6006, 1, -1, -1, -1, -1);
            sprite_set_anim(menu->bros[k], k, -1, NULL, 0);
            sprite_turn_on(menu->bros[k]);
            menu->bros[k]->x = 0xCC - k * 0x60;
            menu->bros[k]->y = 0x50;
            menu->bros[k]->depth = MENU_SPRITE_DEPTH;
            SPRITE_SET_PRIORITIES(menu->bros[k], 3);
            SPRITE_PLAIN(menu->bros[k]);
        }
        else
        {
            obj_palettes_load(0, sprite_entry(0, gPartySpriteRecs[k].spriteId)->paletteId, 0, 0, 0,
                              &menu->slotMask, -1);
            menu->bros[k] = sprite_new(0, gPartySpriteRecs[k].spriteId, 1, -1, -1, -1, -1);
            sprite_set_anim(menu->bros[k], gPartySpriteRecs[k].record, -1, NULL, 0);
            sprite_set_anim(menu->bros[k], gPartySpriteRecs[k].record, gPartySpriteRecs[k].frame, NULL, 0);
            sprite_turn_on(menu->bros[k]);
            menu->bros[k]->x = 0xCC - k * 0x60;
            menu->bros[k]->y = 0x50;
            menu->bros[k]->depth = MENU_SPRITE_DEPTH;
            SPRITE_SET_PRIORITIES(menu->bros[k], 3);
            SPRITE_PLAIN(menu->bros[k]);
            menu->bros[k]->flags.bits.hold = 1;
            menu->bros[k]->flags.bits.mode = ANIM_HOLD_LAST;
        }
    }

    menu->pageTitle = sprite_new(5, 0x6001, 1, -1, -1, -1, -1);
    sprite_set_anim(menu->pageTitle, 0, -1, NULL, 0);
    sprite_turn_on(menu->pageTitle);
    menu->pageTitle->x = 0x78;
    menu->pageTitle->y = 0x20;
    menu->pageTitle->depth = MENU_SPRITE_DEPTH;
    SPRITE_SET_PRIORITIES(menu->pageTitle, 0);
    SPRITE_PLAIN(menu->pageTitle);
    menu->pageTitle->flags.bits.mode = ANIM_HOLD_LAST;
    menu->pageTitle->flags.bits.hold = 1;
    sprites_step_anims();
    sprites_draw();
    SORT_OAM_NODES();
}
