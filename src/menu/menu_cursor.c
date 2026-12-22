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
#include "globals.h"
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
    return 2;
}

/* One frame of the open menu: waits while a page slides in or out, else runs the page. On the gear page the icon of a
 * gear that is put on flies to its place first. Returns 2 when the menu is to close. */
u8 pause_menu_input(struct PauseMenu *obj)
{
    struct PaletteFader *menu;

    if (obj->busy != 0)
    {
        menu = obj->fader;
        if (menu->fadeFrames - menu->fadeLevel == 5)
        {
            palette_fade_hold(menu);
            obj->busy = 2;
        }
        if (obj->busy == 2)
        {
            if (obj->page <= PAUSE_PAGE_MAP)
            {
                palette_fade_resume(obj->fader, 1);
                obj->busy = 3;
            }
        }
        else if (obj->busy == 3)
        {
            if ((u8)palette_fade_state(obj->fader) == 0)
            {
                obj->busy = 0;
                if (obj->page == PAUSE_PAGE_ITEMS && obj->itemList == PAUSE_KEY_ITEMS)
                    sprite_turn_on(obj->item);
            }
        }
        return 0;
    }
    if (obj->mode != PAUSE_MODE_PLAYER && menu_script_mode(obj->script) == 0)
    {
        menu_script_freeze(obj->script);
        return 2;
    }
    switch (obj->page)
    {
    case PAUSE_PAGE_OVERVIEW:
        if (pause_overview_input(obj) == 2)
            return 2;
        break;
    case PAUSE_PAGE_ITEMS:
        pause_items_input(obj);
        break;
    case PAUSE_PAGE_GEAR:
        if (obj->gearSwap == 1)
        {
            if (spline_path_step(obj->spline, &obj->iconX, &obj->iconY) == 0)
            {
                u8 *rows[3];
                u32 row;

                rows[0] = obj->pants;
                rows[1] = obj->badges;
                rows[2] = obj->accessories;
                sprite_set_anim(obj->badge, 6, -1, NULL, 0);
                sprite_turn_on(obj->badge);
                obj->badge->flags.bits.mode = ANIM_VANISH;
                row = GEAR_LIST(obj);
                gear_equip(row, rows[row][obj->gearCursor], obj->gearBro, 0);
                obj->gearSwap = 2;
                PAUSE_REDRAW(obj);
                play_sound(SE_ITEM_USED, -1);
            }
        }
        else if (obj->gearSwap == 2)
        {
            if (obj->badge->flags.bits.animDone)
                obj->gearSwap = 0;
        }
        else
        {
            pause_gear_input(obj);
        }
        break;
    case PAUSE_PAGE_STATUS:
        pause_status_input(obj);
        break;
    case PAUSE_PAGE_MAP:
        pause_map_input(obj);
        break;
    }
    return 0;
}

/* The overview: Up and Down choose a page, A opens it, B or Select closes the menu (returns 2). */
u8 pause_overview_input(struct PauseMenu *obj)
{
    struct KeyRecord *menuKeys = obj->keys;

    if (menuKeys->fired & DPAD_UP)
    {
        if (obj->row == 0)
            obj->row = obj->rowCount - 1;
        else
            obj->row--;
        play_sound(SE_MENU_MOVE, -1);
        obj->redraw = PAUSE_REDRAW_TEXTS;
        obj->cursor->y = PAUSE_ROW_Y(obj);
        obj->title->y = PAUSE_ROW_Y(obj);
        if (!GAME_FLAG(FLAG_MAP) && obj->row == obj->rowCount)
            sprite_set_anim(obj->title, obj->row + 2, 0, NULL, 0);
        else
            sprite_set_anim(obj->title, obj->row + 1, 0, NULL, 0);
    }
    else if (menuKeys->fired & DPAD_DOWN)
    {
        if (obj->row == obj->rowCount - 1)
            obj->row = 0;
        else
            obj->row++;
        play_sound(SE_MENU_MOVE, -1);
        obj->redraw = PAUSE_REDRAW_TEXTS;
        obj->cursor->y = PAUSE_ROW_Y(obj);
        obj->title->y = PAUSE_ROW_Y(obj);
        if (!GAME_FLAG(FLAG_MAP) && obj->row == obj->rowCount)
            sprite_set_anim(obj->title, obj->row + 2, 0, NULL, 0);
        else
            sprite_set_anim(obj->title, obj->row + 1, 0, NULL, 0);
    }
    else if (menuKeys->pressed & A_BUTTON)
    {
        if (obj->row == 0 && (*(u32 *)&obj->itemRow[2] & 0xFFFFFF00)) /* any menu list non-empty */
        {
            PAUSE_PAGE_FADE(obj);
            obj->page = PAUSE_SLIDE_ITEMS;
            PAUSE_LOAD_MAP(obj, 0, 0);
            PAUSE_LOAD_MAP(obj, 1, 1);
            PAUSE_LOAD_MAP(obj, 2, 2);
            obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
            REG_BUF_WININ = WIN_BG0 | WIN_BG1 | WIN_BG3 | WIN_OBJ;
            obj->transActive = 1;
            obj->layers->state = SLIDE_TO_PAGE;
            PAUSE_LAYER_START(obj->layers[1], obj->vramEnd, -0x88, -0x10, -0x50, 9, 1);
            PAUSE_LAYER_START(obj->layers[2], obj->vramEnd + 0x1000, 0, 2, 0x50, -0x6, 0);
            obj->redraw = PAUSE_REDRAW_ALLOC;
            PAUSE_TITLE_TO_TOP(obj);
        }
        else if (obj->row == 1)
        {
            PAUSE_PAGE_FADE(obj);
            obj->page = PAUSE_SLIDE_GEAR;
            PAUSE_LOAD_MAP(obj, 7, 0);
            PAUSE_LOAD_MAP(obj, 8, 1);
            PAUSE_LOAD_MAP(obj, 9, 2);
            PAUSE_LOAD_MAP(obj, 10, 3);
            obj->bgBase[3] = obj->vramEnd;
            obj->bgBase[4] = obj->vramEnd + 0x800;
            obj->bgBase[5] = obj->vramEnd + 0x1000;
            obj->bgBase[6] = obj->vramEnd + 0x1800;
            obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
            REG_BUF_WININ = WIN_BG0 | WIN_BG1 | WIN_BG3 | WIN_OBJ;
            obj->transActive = 1;
            obj->layers->state = SLIDE_TO_PAGE;
            PAUSE_LAYER_START(obj->layers[1], obj->bgBase[obj->gearBro + 3], -0x88, -0x10, -0xA0, 0x14, 1);
            PAUSE_LAYER_START(obj->layers[2], obj->bgBase[6], 0, 2, 0x50, -0x8, 0);
            obj->redraw = PAUSE_REDRAW_ALLOC;
            PAUSE_TITLE_TO_TOP(obj);
        }
        else if (obj->row == 2)
        {
            PAUSE_PAGE_FADE(obj);
            obj->page = PAUSE_SLIDE_STATUS;
            PAUSE_LOAD_MAP(obj, 3, 0);
            PAUSE_LOAD_MAP(obj, 4, 1);
            PAUSE_LOAD_MAP(obj, 5, 2);
            PAUSE_LOAD_MAP(obj, 6, 3);
            obj->bgBase[3] = obj->vramEnd;
            obj->bgBase[4] = obj->vramEnd + 0x800;
            obj->bgBase[5] = obj->vramEnd + 0x1000;
            obj->bgBase[6] = obj->vramEnd + 0x1800;
            obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
            REG_BUF_WININ = WIN_BG0 | WIN_BG3 | WIN_OBJ;
            obj->transActive = 1;
            obj->layers->state = SLIDE_TO_PAGE;
            PAUSE_LAYER_START(obj->layers[1], obj->bgBase[obj->statusBro * 2 + 4], -0x78, -0xF, -0xA0, 0x14,
                              1);
            PAUSE_LAYER_START(obj->layers[2], obj->bgBase[obj->statusBro * 2 + 3], 0, 8, -0xA0, 0x14, 0);
            obj->redraw = PAUSE_REDRAW_ALLOC;
            PAUSE_TITLE_TO_TOP(obj);
        }
        else if (obj->row == obj->rowCount - 1 && GAME_FLAG(FLAG_MAP))
        {
            PAUSE_PAGE_FADE(obj);
            obj->page = PAUSE_SLIDE_MAP;
            dma_copy_or_queue(obj->mapPicture->tileBuf, (void *)0x06008000, 0x6000, 0x20, 0);
            dma_copy_or_queue(obj->mapPicture->bgBuf, (void *)0x0600E000, 0x1800, 0x20, 0);
            if (obj->labelGfx[0] != NULL)
                cpu_fast_set((void *)(((u32)obj->labelGfx[0] + 0x1F) & ~0x1F),
                             (void *)(0x06018000 - obj->labelWidth[0] * 8), obj->labelWidth[0] * 2);
            if (obj->labelGfx[1] != NULL)
                cpu_fast_set((void *)(((u32)obj->labelGfx[1] + 0x1F) & ~0x1F),
                             (void *)(0x06018000 - obj->labelWidth[0] * 8 - obj->labelWidth[1] * 8),
                             obj->labelWidth[1] * 2);
            obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
            obj->transActive = 1;
            obj->layers->state = SLIDE_TO_PAGE;
            PAUSE_LAYER_START(obj->layers[1], 0xF600, -0x78, -0xF, 0xA0, -0x14, 1);
            PAUSE_LAYER_START(obj->layers[2], 0xE800, 0, 8, 0xA0, -0x14, 0);
            if (GAME_FLAG(FLAG_MAP_BG0))
            {
                PAUSE_LAYER_START(obj->layers[3], 0xE000, 0, 8, 0xA0, -0x14, 0);
            }
            REG_BUF_WININ = WIN_BG3 | WIN_OBJ;
            PAUSE_TITLE_TO_TOP(obj);
        }
        else
        {
            play_sound(SE_MENU_INVALID, -1);
        }
    }
    else if (menuKeys->pressed & B_BUTTON)
    {
        play_sound(SE_MENU_BACK, -1);
        return 2;
    }
    else if (*(u32 *)menuKeys == 0x40004)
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
static inline void item_cursor_place(struct PauseMenu *obj)
{
    obj->cursor->x = 0x4E;
    obj->cursor->y = obj->itemRow[obj->itemList] * 11 + 12;
}

/* The same, and shows the cursor if the list is not empty. */
static inline void item_cursor_show(struct PauseMenu *obj)
{
    if (obj->itemCount[obj->itemList] != 0)
        sprite_turn_on(obj->cursor);
    obj->cursor->x = 0x4E;
    obj->cursor->y = obj->itemRow[obj->itemList] * 11 + 12;
}

/* BG2CNT with the tilemap for items that raise a stat, which shows one number per bro instead of HP and BP. */
static inline u16 item_details_bgcnt(struct PauseMenu *obj)
{
    return ((((obj->vramEnd + 0x800) / 0x800) & 0x1F) << 8) | 2;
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
        if ((obj)->itemList == PAUSE_ITEMS)                                                                  \
        {                                                                                                    \
            if ((u8)(CHOSEN_ITEM_KIND(obj) - 4) <= 5)                                                        \
                REG_BUF_BG2CNT = item_details_bgcnt(obj);                                                    \
            else                                                                                             \
                REG_BUF_BG2CNT = (((obj)->vramEnd / 0x800) << 8) | 2;                                        \
        }                                                                                                    \
        else if ((obj)->itemList == PAUSE_KEY_ITEMS)                                                         \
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
#define ITEM_LIST_CHANGED(obj)                                                                        \
    {                                                                                                 \
        u8 kind_;                                                                                     \
                                                                                                      \
        if ((obj)->itemCount[(obj)->itemList] == 0)                                                   \
            sprite_turn_off((obj)->cursor);                                                           \
        else                                                                                          \
            sprite_turn_on((obj)->cursor);                                                            \
        if ((obj)->itemList == PAUSE_KEY_ITEMS)                                                       \
            sprite_turn_on((obj)->item);                                                              \
        else if ((obj)->itemList == PAUSE_ITEMS && (kind_ = CHOSEN_ITEM_KIND(obj)) > 3 && kind_ <= 9) \
            REG_BUF_BG2CNT = item_details_bgcnt(obj);                                                 \
        else                                                                                          \
            REG_BUF_BG2CNT = (((obj)->vramEnd / 0x800) << 8) | 2;                                     \
        play_sound(SE_MENU_MOVE, -1);                                                                 \
        ITEM_CURSOR_PLACE(obj);                                                                       \
        PAUSE_REDRAW(obj);                                                                            \
        (obj)->reelMode = STAT_REEL_ROLLS;                                                            \
    }

/* The items page with its three lists. Up and Down choose an item, L and R another list, A picks an item and then the bro
 * it is for, B goes back. An item that raises a random stat shows a reel with the stats, which stops when the item is
 * used; the stat stays for 60 frames. Returns 2 when the page closes. */
u8 pause_items_input(struct PauseMenu *obj)
{
    struct Room *room;
    struct BroCursorX icons;
    u8 mode;
    u8 count;
    u32 pressed;
    u32 result;
    u32 aPlace; /* place under the cursor when A is pressed (0 in that path) */
    u8 done;

    room = (struct Room *)obj->task.parent;
    icons = gBroCursorX;
    mode = obj->reelMode;
    if (mode == 0)
    {
        if ((++obj->reelTimer % 6) == 0)
        {
            obj->reelPrev = obj->reelStat;
            obj->reelStat = mt19937_next() % 6;
            if (obj->reelStat == obj->reelPrev)
            {
                if (++obj->reelStat > 5)
                    obj->reelStat = 0;
            }
        }
    }
    else if (mode == 2)
    {
        u8 oldCount;

        if (++obj->reelTimer > 60)
        {
            oldCount = obj->itemCount[obj->itemList];
            item_apply(obj->items[obj->itemPick[obj->itemList] & 0x7F], obj->target, obj->reelStat);
            obj->target = 0;
            obj->itemCount[obj->itemList] = item_list_fill(obj->items, 3, 0);
            ITEM_LIST_FIX_CURSOR(obj, oldCount);
            sprite_set_anim(obj->cursor, 0, 0, NULL, 0);
            item_cursor_show(obj);
            play_sound(SE_ITEM_USED, -1);
            PAUSE_REDRAW(obj);
            obj->reelMode = STAT_REEL_STOPPED;
            obj->reelTimer = 0;
        }
        return 0;
    }
    /* the picture of the key item changes once the texts are drawn */
    if (obj->rebuildItem != 0 && (done = obj->redraw) == 0)
    {
        sprite_change(obj->item, 7, gKeyItemTable[obj->keyItems[obj->itemPick[obj->itemList]]].sprite, 1, -1,
                      -1, -1, -1);
        sprite_set_anim(obj->item, gKeyItemTable[obj->keyItems[obj->itemPick[obj->itemList]]].record, -1,
                        NULL, done);
        sprite_turn_on(obj->item);
        obj->rebuildItem = done;
    }
    else if (obj->itemPick[obj->itemList] & ITEM_CHOSEN)
    {
        /* an item is chosen: Left and Right pick the bro, A uses it, B takes the choice back */
        if ((obj->keys->pressed & DPAD_LEFT) && obj->target != ITEM_TARGET_BOTH)
        {
            if (obj->target != 1)
            {
                obj->target = 1;
                play_sound(SE_MENU_MOVE, -1);
                obj->cursor->x = icons.image[obj->target];
                obj->cursor->y = 0x5D;
            }
        }
        else if ((obj->keys->pressed & DPAD_RIGHT) && obj->target != ITEM_TARGET_BOTH)
        {
            if (obj->target != 0)
            {
                obj->target = 0;
                play_sound(SE_MENU_MOVE, -1);
                obj->cursor->x = icons.image[obj->target];
                obj->cursor->y = 0x5D;
            }
        }
        else
        {
            pressed = obj->keys->pressed & A_BUTTON;
            if (pressed)
            {
                u16 stats[6] = {
                    gParty->bros[obj->target].maxHpBase,  gParty->bros[obj->target].speedBase,
                    gParty->bros[obj->target].stacheBase, gParty->bros[obj->target].maxBpBase,
                    gParty->bros[obj->target].powBase,    gParty->bros[obj->target].defBase,
                };

                result = 0;
                if (gItemTable[obj->items[obj->itemPick[obj->itemList] & 0x7F]].kind ==
                    ITEM_KIND_RAISE_CHOSEN)
                {
                    /* the reel stops at a stat that is not at its maximum yet */
                    if (!room->together && room->leader == obj->target)
                    {
                        obj->reelStat = STAT_REEL_NONE;
                    }
                    else
                    {
                        s32 tries;

                        for (tries = 0; tries < 6; tries++)
                        {
                            if (stats[obj->reelStat] < STAT_MAX)
                            {
                                obj->reelMode = STAT_REEL_STOPPED;
                                break;
                            }
                            if (++obj->reelStat == 6)
                                obj->reelStat = 0;
                        }
                        if (tries == 6)
                            obj->reelStat = STAT_REEL_NONE;
                    }
                    if (obj->reelStat == STAT_REEL_NONE)
                    {
                        play_sound(SE_MENU_INVALID, -1);
                    }
                    else
                    {
                        play_sound(SE_ITEM_USED, -1);
                        sprite_turn_off(obj->cursor);
                        obj->reelMode = STAT_REEL_HOLDS;
                        obj->reelTimer = 0;
                    }
                }
                else
                {
                    obj->reelStat = STAT_REEL_NONE;
                    if (!room->together)
                    {
                        if (room->leader == obj->target &&
                            item_apply(obj->items[obj->itemPick[obj->itemList] & 0x7F], obj->target,
                                       obj->reelStat) == 1)
                            result = 1;
                    }
                    else if ((u8)(obj->items[obj->itemPick[obj->itemList] & 0x7F] - 4) <= 3)
                    {
                        if (item_apply(obj->items[obj->itemPick[obj->itemList] & 0x7F], obj->target,
                                       obj->reelStat) == 1)
                            result = 1;
                    }
                    else if (item_apply(obj->items[obj->itemPick[obj->itemList] & 0x7F], obj->target,
                                        obj->reelStat) == 1)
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
                            u8 oldCount = obj->itemCount[obj->itemList];

                            obj->target = 0;
                            obj->itemCount[obj->itemList] = item_list_fill(obj->items, 3, 0);
                            ITEM_LIST_FIX_CURSOR(obj, oldCount);
                        }
                        sprite_set_anim(obj->cursor, 0, 0, NULL, 0);
                        item_cursor_place(obj);
                        play_sound(SE_ITEM_USED, -1);
                        PAUSE_REDRAW(obj);
                    }
                }
            }
            else if (obj->keys->pressed & B_BUTTON)
            {
                obj->itemPick[obj->itemList] &= 0x7F;
                obj->target = pressed;
                play_sound(SE_MENU_BACK, -1);
                sprite_set_anim(obj->cursor, 0, 0, NULL, pressed);
                ITEM_CURSOR_PLACE(obj);
                PAUSE_REDRAW(obj);
            }
        }
    }
    else
    {
        if ((obj->keys->fired & DPAD_UP) && (count = obj->itemCount[obj->itemList]) != 0)
        {
            u16 oldSprite;
            u8 place;

            if (obj->itemList == PAUSE_KEY_ITEMS)
                oldSprite = gKeyItemTable[obj->keyItems[obj->itemPick[obj->itemList]]].sprite;
            if (obj->itemPick[obj->itemList] == 0)
                obj->itemPick[obj->itemList] = count - 1;
            else
                obj->itemPick[obj->itemList] = obj->itemPick[obj->itemList] - 1;
            place = obj->itemList;
            if (obj->itemCount[place] <= 6 && obj->itemPick[place] == obj->itemCount[place] - 1)
                obj->itemRow[place] = obj->itemPick[place];
            else if (obj->itemRow[obj->itemList] != 0)
                obj->itemRow[obj->itemList]--;
            ITEM_ENTRY_CHANGED(obj, oldSprite);
        }
        else
        {
            if ((obj->keys->fired & DPAD_DOWN) && obj->itemCount[obj->itemList] != 0)
            {
                u16 oldSprite;
                u8 place;

                if (obj->itemList == PAUSE_KEY_ITEMS)
                    oldSprite = gKeyItemTable[obj->keyItems[obj->itemPick[obj->itemList]]].sprite;
                if (obj->itemPick[obj->itemList] == obj->itemCount[obj->itemList] - 1)
                    obj->itemPick[obj->itemList] = 0;
                else
                    obj->itemPick[obj->itemList]++;
                place = obj->itemList;
                if (obj->itemCount[place] <= 6 && obj->itemPick[place] == 0)
                    obj->itemRow[place] = 0;
                else if (obj->itemRow[obj->itemList] != 5)
                    obj->itemRow[obj->itemList]++;
                ITEM_ENTRY_CHANGED(obj, oldSprite);
            }
            else
            {
                /* choose an item; a bro who is not there counts as fallen */
                if ((obj->keys->pressed & A_BUTTON) && (aPlace = obj->itemList) == 0)
                {
                    u32 savedHp = 0;
                    u32 side;

                    if (!room->together)
                    {
                        savedHp = gParty->bros[(side = room->leader) ^ 1].hp;
                        gParty->bros[side ^ 1].hp = aPlace;
                    }
                    obj->target = item_find_target(obj->items[obj->itemPick[obj->itemList]]);
                    if (!(gItemTable[obj->items[obj->itemPick[obj->itemList] & 0x7F]].flags & 1))
                        obj->target |= 0xFF;
                    if (gParty->bros[(side = room->leader) ^ 1].hp == 0)
                        gParty->bros[side ^ 1].hp = savedHp;
                    if (obj->target == ITEM_TARGET_NONE)
                    {
                        play_sound(SE_MENU_INVALID, -1);
                    }
                    else if (obj->target == ITEM_TARGET_BOTH)
                    {
                        if (!room->together)
                        {
                            obj->target = room->leader;
                            obj->cursor->x = icons.image[obj->target];
                            obj->cursor->y = 0x5D;
                        }
                        else
                        {
                            obj->cursor->x = 0x66;
                            obj->cursor->y = 0x35;
                            sprite_set_anim(obj->cursor, 5, 0, NULL, aPlace);
                        }
                        obj->itemPick[obj->itemList] |= ITEM_CHOSEN;
                        play_sound(SE_MENU_CONFIRM, -1);
                        PAUSE_REDRAW(obj);
                    }
                    else
                    {
                        obj->itemPick[obj->itemList] |= ITEM_CHOSEN;
                        play_sound(SE_MENU_CONFIRM, -1);
                        PAUSE_REDRAW(obj);
                        obj->reelMode = aPlace;
                        obj->cursor->x = icons.image[obj->target];
                        obj->cursor->y = 0x5D;
                    }
                }
                else
                {
                    if (obj->keys->pressed & B_BUTTON)
                    {
                        PAUSE_PAGE_FADE(obj);
                        if (obj->itemList == PAUSE_KEY_ITEMS)
                            sprite_turn_off(obj->item);
                        obj->page = PAUSE_SLIDE_ITEMS;
                        obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
                        obj->transActive = 1;
                        play_sound(SE_MENU_BACK, -1);
                        obj->layers->state = SLIDE_TO_OVERVIEW;
                        PAUSE_LAYER_BACK(obj->layers[1], obj->bgBase[1], -0x50, -0x8, -0x80, 0x10, 1);
                        PAUSE_LAYER_START(obj->layers[2], 0, 0x50, 6, 0, 0, 1);
                        obj->redraw = PAUSE_REDRAW_FREE;
                        obj->slideSpeed = 1;
                        obj->slidePhase = 0;
                        obj->reelMode = STAT_REEL_ROLLS;
                        return 2;
                    }
                    if (obj->keys->pressed & L_BUTTON)
                    {
                        if (obj->itemList == PAUSE_KEY_ITEMS)
                            sprite_turn_off(obj->item);
                        if (obj->itemList == PAUSE_ITEMS)
                            obj->itemList = 2;
                        else
                            obj->itemList--;
                        ITEM_LIST_CHANGED(obj);
                    }
                    else if (obj->keys->pressed & R_BUTTON)
                    {
                        if (obj->itemList == PAUSE_KEY_ITEMS)
                            sprite_turn_off(obj->item);
                        if (obj->itemList == PAUSE_BEANS)
                            obj->itemList = 0;
                        else
                            obj->itemList++;
                        ITEM_LIST_CHANGED(obj);
                    }
                }
            }
        }
    }
    return 0;
}

/* The gear page: A opens a list and puts a gear on, B closes the list or the page, L and R turn to the other bro. */
u8 pause_gear_input(struct PauseMenu *obj)
{
    struct Room *room;
    u8 *tables[3];
    u8 mode;

    room = (struct Room *)obj->task.parent;
    mode = obj->gearState;
    if (mode != 0)
    {
        if (mode == PAUSE_BRO_LEAVES)
        {
            PAUSE_PAGE_FADE(obj);
            obj->page = PAUSE_SLIDE_GEAR;
            obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
            REG_BUF_WIN0H = WIN_RANGE(0, 240);
            REG_BUF_WININ = WIN_BG0 | WIN_BG3 | WIN_OBJ;
            REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
            obj->transActive = 1;
            play_sound(SE_MENU_BACK, -1);
            obj->layers->state = SLIDE_TO_OVERVIEW;
            PAUSE_LAYER_BACK(obj->layers[1], obj->bgBase[1], -0xA0, -0x14, -0x88, 0x10, 1);
            PAUSE_LAYER_START(obj->layers[2], 0, 0x50, 8, 0, 0, 1);
            obj->redraw = mode;
            set_irq_callback(2, NULL);
            DmaStop(0);
            obj->slideSpeed = 1;
            obj->slidePhase = 0;
            obj->gearState = PAUSE_BRO_SHOWN;
        }
        else
        {
            struct Sprite *page = obj->bro;
            if (page->flags.bits.animDone || (page->frame == 0 && page->animSpeed < 0))
            {
                obj->gearState = PAUSE_BRO_SHOWN;
                obj->gearBro ^= 1;
                sprite_set_anim(obj->bro, obj->gearBro + 1, -1, NULL, 0);
                sprite_turn_on(obj->bro);
                REG_BUF_BG2CNT = PAUSE_BGCNT(obj->bgBase[obj->gearBro + 3], 2);
                PAUSE_REDRAW(obj);
            }
        }
    }
    else
    {
        u8 entered = obj->gearList & GEAR_LIST_OPEN;

        if (entered)
        {
            if (obj->keys->pressed & A_BUTTON)
            {
                u8 cat;
                tables[0] = obj->pants;
                tables[1] = obj->badges;
                tables[2] = obj->accessories;
                if (!room->together && room->leader != obj->gearBro)
                {
                    play_sound(SE_MENU_INVALID, -1);
                }
                else if (cat = GEAR_LIST(obj), gear_equip(cat, tables[cat][obj->gearCursor], obj->gearBro, 1))
                {
                    obj->gearSwap = 1;
                    obj->iconPath[0][0] = 0x64;
                    obj->iconPath[0][1] = obj->gearScroll * 11 + 0x18;
                    obj->iconPath[2][0] = 0x64;
                    obj->iconPath[2][1] = 8;
                    obj->iconPath[1][0] = 0x50;
                    obj->iconPath[1][1] = DIV(obj->iconPath[0][1] + obj->iconPath[2][1], 2);
                    spline_path_start(obj->spline, obj->iconPath[0], 3, 0x1000);
                    obj->iconX = 0x6400;
                    obj->iconY = (obj->gearScroll * 11 + 0x18) << 8;
                    play_sound(SE_MENU_CONFIRM, -1);
                }
                else
                {
                    play_sound(SE_MENU_INVALID, -1);
                }
            }
            else if (obj->keys->pressed & B_BUTTON)
            {
                obj->gearList = GEAR_LIST(obj);
                REG_BUF_BG1CNT = PAUSE_BGCNT(obj->bgBase[6], 2);
                GEAR_CURSOR_PLACE(obj);
                PAUSE_REDRAW(obj);
                play_sound(SE_MENU_BACK, -1);
            }
            else if (obj->keys->fired & DPAD_UP)
            {
                u8 row = obj->gearCursor;
                u8 count;
                if (row == obj->gearCount[GEAR_LIST(obj)] - 1)
                    obj->gearCursor = 0;
                else
                    obj->gearCursor = row + 1;
                count = obj->gearCount[GEAR_LIST(obj)];
                if (count <= 6 && obj->gearCursor == 0)
                    obj->gearScroll = count - 1;
                else if (obj->gearScroll != 0)
                    obj->gearScroll--;
                play_sound(SE_MENU_MOVE, -1);
                obj->cursor->y = obj->gearScroll * 11 + 0x1C;
                PAUSE_REDRAW(obj);
            }
            else if (obj->keys->fired & DPAD_DOWN)
            {
                if (obj->gearCursor == 0)
                    obj->gearCursor = obj->gearCount[GEAR_LIST(obj)] - 1;
                else
                    obj->gearCursor--;
                if (obj->gearCount[GEAR_LIST(obj)] <= 6 &&
                    obj->gearCursor == obj->gearCount[GEAR_LIST(obj)] - 1)
                    obj->gearScroll = 0;
                else if (obj->gearScroll != 5)
                    obj->gearScroll++;
                play_sound(SE_MENU_MOVE, -1);
                obj->cursor->y = obj->gearScroll * 11 + 0x1C;
                PAUSE_REDRAW(obj);
            }
        }
        else if (obj->keys->pressed & A_BUTTON)
        {
            obj->gearCursor = obj->gearCount[obj->gearList] - 1;
            obj->gearScroll = 0;
            obj->gearList |= GEAR_LIST_OPEN;
            obj->cursor->y = obj->gearScroll * 11 + 0x1C;
            REG_BUF_BG1CNT = PAUSE_BGCNT(obj->bgBase[5], 2);
            PAUSE_REDRAW(obj);
            play_sound(SE_MENU_MOVE, -1);
        }
        else if (obj->keys->pressed & B_BUTTON)
        {
            obj->gearState = PAUSE_BRO_LEAVES;
            sprite_turn_off(obj->bro);
        }
        else
        {
            if (obj->keys->fired & DPAD_UP)
            {
                u8 before = obj->gearList;
                if (GAME_FLAG(FLAG_BADGES))
                {
                    if (GAME_FLAG(FLAG_ACCESSORIES) && obj->gearList == 0)
                        obj->gearList = 2;
                    else if (obj->gearList == 0)
                        obj->gearList = 1;
                    else
                        obj->gearList--;
                }
                if (before != obj->gearList)
                {
                    play_sound(SE_MENU_MOVE, -1);
                    PAUSE_REDRAW(obj);
                    GEAR_CURSOR_PLACE(obj);
                }
            }
            else if (obj->keys->fired & DPAD_DOWN)
            {
                u8 before = obj->gearList;
                if (GAME_FLAG(FLAG_BADGES))
                {
                    if (GAME_FLAG(FLAG_ACCESSORIES) && obj->gearList == 2)
                    {
                        obj->gearList = 0;
                        PAUSE_REDRAW(obj);
                    }
                    else if (!GAME_FLAG(FLAG_ACCESSORIES) && obj->gearList == 1)
                    {
                        obj->gearList = 0;
                        PAUSE_REDRAW(obj);
                    }
                    else
                    {
                        obj->gearList++;
                        PAUSE_REDRAW(obj);
                    }
                }
                if (before != obj->gearList)
                {
                    play_sound(SE_MENU_MOVE, -1);
                    PAUSE_REDRAW(obj);
                    GEAR_CURSOR_PLACE(obj);
                }
            }
        }
        if (obj->keys->pressed & (L_BUTTON | R_BUTTON))
        {
            if (obj->gearBro == 1)
            {
                BRO_TURN_VOICE(room, SE_MARIO_HERE, SE_LUIGI_MISSES_MARIO, SE_MARIO_HERE);
                BRO_TURN_START(obj, obj->gearState, 5, 0xF0);
            }
            if ((obj->keys->pressed & (L_BUTTON | R_BUTTON)) && obj->gearBro == 0)
            {
                BRO_TURN_VOICE(room, SE_MARIO_MISSES_LUIGI, SE_LUIGI_HERE, SE_LUIGI_HERE);
                BRO_TURN_START(obj, obj->gearState, 0, 0x10);
            }
        }
    }
    return 0;
}

/* The status page: B closes it, L and R turn to the other bro. */
u32 pause_status_input(struct PauseMenu *obj)
{
    struct Room *room;
    struct BgLayer *volatile *layers;
    struct Sprite *sprite;

    room = (struct Room *)obj->task.parent;
    if (obj->statusState != 0)
    {
        if (obj->statusState == PAUSE_BRO_LEAVES)
        {
            PAUSE_PAGE_FADE(obj);
            obj->page = PAUSE_SLIDE_STATUS;
            obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
            REG_BUF_WIN0H = WIN_RANGE(0, 240);
            REG_BUF_WININ = WIN_BG0 | WIN_BG3 | WIN_OBJ;
            REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
            obj->transActive = 1;
            play_sound(SE_MENU_BACK, -1);
            layers = &obj->layers;
            (*layers)->state = SLIDE_TO_OVERVIEW;
            PAUSE_LAYER_BACK((*layers)[1], obj->bgBase[1], -0xA0, -0x10, -0x78, 0xF, 1);
            PAUSE_LAYER_START((*layers)[2], 0, -0xA0, -0x10, 0, 0, 1);
            obj->redraw = PAUSE_REDRAW_FREE;
            set_irq_callback(2, NULL);
            DmaStop(0);
            obj->slideSpeed = 1;
            obj->slidePhase = 0;
            obj->statusState = PAUSE_BRO_SHOWN;
        }
        else
        {
            sprite = obj->bro;
            if (sprite->flags.bits.animDone || (sprite->frame == 0 && sprite->animSpeed < 0))
            {
                obj->statusState = PAUSE_BRO_SHOWN;
                obj->statusBro ^= 1;
                sprite_set_anim(obj->bro, obj->statusBro + 1, -1, NULL, 0);
                sprite_turn_on(obj->bro);
                REG_BUF_BG2CNT = PAUSE_BGCNT(obj->bgBase[obj->statusBro * 2 + 4], 2);
                REG_BUF_BG1CNT = PAUSE_BGCNT(obj->bgBase[obj->statusBro * 2 + 3], 2);
                obj->redraw = PAUSE_REDRAW_TEXTS;
            }
        }
    }
    else
    {
        if (obj->keys->pressed & B_BUTTON)
        {
            obj->statusState = PAUSE_BRO_LEAVES;
            sprite_turn_off(obj->bro);
        }
        if (obj->keys->pressed & (L_BUTTON | R_BUTTON))
        {
            if (obj->statusBro == 0)
            {
                BRO_TURN_VOICE(room, SE_MARIO_MISSES_LUIGI, SE_LUIGI_HERE, SE_LUIGI_HERE);
                BRO_TURN_START(obj, obj->statusState, 0, 0x10);
            }
            if ((obj->keys->pressed & (L_BUTTON | R_BUTTON)) && obj->statusBro == 1)
            {
                BRO_TURN_VOICE(room, SE_MARIO_HERE, SE_LUIGI_MISSES_MARIO, SE_MARIO_HERE);
                BRO_TURN_START(obj, obj->statusState, 5, 0xF0);
            }
        }
    }
    return 0;
}

/* The map page: B closes it, A shows and hides the names of the places. */
s32 pause_map_input(struct PauseMenu *obj)
{
    s32 j;
    struct KeyRecord *keys;
    u16 pressed;
    struct Sprite **sprites;
    struct Sprite **beans;
    struct BgLayer *volatile *layers;
    s32 i;
    u8 *form;

    keys = obj->keys;
    pressed = keys->pressed & B_BUTTON;
    if (pressed)
    {
        beans = obj->neonEggs;
        layers = &obj->layers;
        sprites = obj->marks;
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
        PAUSE_PAGE_FADE(obj);
        obj->page = PAUSE_SLIDE_MAP;
        if (GAME_FLAG(FLAG_MAP_BG0))
            obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
        else
            obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
        obj->transActive = 1;
        play_sound(SE_MENU_BACK, -1);
        (*layers)->state = SLIDE_TO_OVERVIEW;
        PAUSE_LAYER_BACK((*layers)[1], obj->bgBase[1], 0xA0, 0x14, -0x78, 0xF, 1);
        PAUSE_LAYER_START((*layers)[2], 0, 0xA0, 0x14, 0, 0, 1);
        if (GAME_FLAG(FLAG_MAP_BG0))
        {
            PAUSE_LAYER_START((*layers)[3], 0, 0xA0, 0x14, 0, 0, 1);
        }
        obj->slideSpeed = 1;
        obj->slidePhase = 0;
    }
    else if (keys->pressed & A_BUTTON)
    {
        form = &obj->mapForm;
        if (*form != 0xFF)
        {
            play_sound(SE_MENU_MOVE, -1);
            *form ^= 1;
            sprite_set_anim(obj->cursor, *form, -1, NULL, 0);
            sprite_turn_on(obj->cursor);
        }
    }
}

extern const struct MapPlace gMapPlaces[];

/* Creates the sprites of the menu: the cursor, the titles, the bros, the picture of the key item and what stands on the
 * map: the bros, the goal, the missing pieces of the Beanstar and neon eggs. */
void pause_menu_create_sprites(struct PauseMenu *obj)
{
    struct Room *room;
    s32 i;
    s32 k;

    room = (struct Room *)obj->task.parent;
    obj_palettes_load(5, 0x6000, 0, 0, 0, &obj->slotMask, -1);
    obj->cursor = sprite_new(5, 0x6000, 1, -1, -1, -1, -1);
    sprite_set_anim(obj->cursor, 0, -1, NULL, 0);
    sprite_turn_on(obj->cursor);
    if (obj->mode != PAUSE_MODE_PLAYER)
    {
        if (obj->page == PAUSE_PAGE_OVERVIEW)
        {
            obj->cursor->x = 0x18;
            obj->cursor->y = PAUSE_ROW_Y(obj);
            SPRITE_SET_PRIORITIES(obj->cursor, 1);
        }
    }
    else
    {
        obj->cursor->x = 0x18;
        obj->cursor->y = PAUSE_ROW_Y(obj);
        SPRITE_SET_PRIORITIES(obj->cursor, 1);
    }
    obj->cursor->depth = MENU_SPRITE_DEPTH;
    SPRITE_PLAIN(obj->cursor);

    obj->title = sprite_new(5, 0x6000, 1, -1, -1, -1, -1);
    if (obj->mode != PAUSE_MODE_PLAYER && obj->page != PAUSE_PAGE_OVERVIEW)
        sprite_set_anim(obj->title, obj->page + 1, -1, NULL, 0);
    else
        sprite_set_anim(obj->title, 1, -1, NULL, 0);
    sprite_turn_on(obj->title);
    obj->title->x = 0x18;
    if (obj->mode != PAUSE_MODE_PLAYER && obj->page != PAUSE_PAGE_OVERVIEW)
    {
        obj->title->y = 0x10;
        obj->title->flags.bits.hold = 1;
    }
    else
    {
        obj->title->y = PAUSE_ROW_Y(obj);
    }
    obj->title->depth = MENU_SPRITE_DEPTH;
    SPRITE_SET_PRIORITIES(obj->title, 1);
    SPRITE_PLAIN(obj->title);

    obj->badge = sprite_new(5, 0x6000, 1, -1, -1, -1, -1);
    sprite_set_anim(obj->badge, 6, -1, NULL, 0);
    obj->badge->x = 0x6C;
    obj->badge->y = 0x10;
    obj->badge->depth = MENU_SPRITE_DEPTH;
    SPRITE_SET_PRIORITIES(obj->badge, 0);
    SPRITE_PLAIN(obj->badge);
    obj->badge->flags.bits.mode = ANIM_VANISH;

    if (GAME_FLAG(FLAG_MAP) && obj->mode == PAUSE_MODE_PLAYER && obj->mapForm != 0xFF)
    {
        obj_palettes_load(7, 0x80B2, 0, 0, 0, &obj->slotMask, -1);
        for (i = 0; i < 2; i++)
        {
            obj->marks[i] = sprite_new(7, 0x80D8, 1, -1, -1, -1, -1);
            if ((read_var(VAR_MAP_GOAL) == 0x16 || read_var(VAR_MAP_GOAL) == 0x19) && i == 0)
                sprite_set_anim(obj->marks[i], 2, -1, NULL, 0);
            else
                sprite_set_anim(obj->marks[i], i, -1, NULL, 0);
            if (read_var(VAR_MAP_GOAL) == 0x16 && i == 0)
            {
                obj->marks[i]->x = gMapPlaces[21].x;
                obj->marks[i]->y = gMapPlaces[21].y;
            }
            else if (read_var(VAR_MAP_GOAL) == 0x19 && i == 0)
            {
                obj->marks[i]->x = gMapPlaces[25].x;
                obj->marks[i]->y = gMapPlaces[25].y;
            }
            else
            {
                if (obj->area[0] == obj->area[1])
                {
                    struct Sprite *mark = obj->marks[i];
                    s32 x = gMapPlaces[obj->area[i]].x + (i != 0 ? -5 : 6);

                    mark->x = x;
                }
                else
                {
                    obj->marks[i]->x = gMapPlaces[obj->area[i]].x;
                }
                obj->marks[i]->y = gMapPlaces[obj->area[i]].y;
            }
            if (i == room->leader)
                obj->marks[i]->depth = 0xDFFF;
            else
                obj->marks[i]->depth = MENU_SPRITE_DEPTH;
            SPRITE_SET_PRIORITIES(obj->marks[i], 0);
            SPRITE_PLAIN(obj->marks[i]);
        }

        obj_palettes_load(7, 0x80B4, 0, 0, 0, &obj->slotMask, -1);
        if ((read_var(VAR_STAR_PIECES) & 0x80) != 0)
        {
            u8 bit = 1;
            s32 j;

            for (j = 0; j < 4; j++, bit <<= 1)
            {
                s32 slot = j + 26;

                if ((read_var(VAR_STAR_PIECES) & bit) == 0)
                {
                    obj->starPieces[j] = sprite_new(7, 0x80DA, 1, -1, -1, -1, -1);
                    sprite_set_anim(obj->starPieces[j], j, -1, NULL, 0);
                    if (j == 0 && (read_var(VAR_STAR_PIECES) & 0x40))
                    {
                        obj->starPieces[j]->x = gMapPlaces[slot + 4].x;
                        obj->starPieces[j]->y = gMapPlaces[slot + 4].y;
                    }
                    else
                    {
                        obj->starPieces[j]->x = gMapPlaces[slot].x;
                        obj->starPieces[j]->y = gMapPlaces[slot].y;
                    }
                    SPRITE_SET_PRIORITIES(obj->starPieces[j], 1);
                    obj->starPieces[j]->depth = MENU_SPRITE_DEPTH;
                    SPRITE_PLAIN(obj->starPieces[j]);
                }
            }
        }
        else if (read_var(VAR_MAP_GOAL) != 0 && read_var(VAR_MAP_GOAL) != 0x19)
        {
            obj->mark = sprite_new(7, 0x80DB, 1, -1, -1, -1, -1);
            sprite_set_anim(obj->mark, 0, -1, NULL, 0);
            obj->mark->x = gMapPlaces[read_var(VAR_MAP_GOAL)].x;
            obj->mark->y = gMapPlaces[read_var(VAR_MAP_GOAL)].y;
            SPRITE_SET_PRIORITIES(obj->mark, 1);
            obj->mark->depth = MENU_SPRITE_DEPTH;
            SPRITE_PLAIN(obj->mark);
        }

        if (read_var(VAR_NEON_EGGS) & 0x80)
        {
            u8 bit = 1;
            s32 j;

            obj_palettes_load(7, 0x80B3, 0, 0, 0, &obj->slotMask, -1);
            for (j = 0; j < 7; j++, bit <<= 1)
            {
                s32 slot = j + 31;

                if ((read_var(VAR_NEON_EGGS) & bit) == 0)
                {
                    obj->neonEggs[j] = sprite_new(7, 0x80D9, 1, -1, -1, -1, -1);
                    sprite_set_anim(obj->neonEggs[j], j, -1, NULL, 0);
                    obj->neonEggs[j]->x = gMapPlaces[slot].x;
                    obj->neonEggs[j]->y = gMapPlaces[slot].y;
                    SPRITE_SET_PRIORITIES(obj->neonEggs[j], 1);
                    obj->neonEggs[j]->depth = MENU_SPRITE_DEPTH;
                    SPRITE_PLAIN(obj->neonEggs[j]);
                }
            }
        }
    }

    obj_palettes_load(5, 0x6002, 0, 0, 0, &obj->slotMask, -1);
    if (!room->together && !room->switching)
    {
        if (!ROOM_LUIGI_LEADS(room))
            obj->bro = sprite_new(5, 0x6003, 1, -1, -1, -1, -1);
        else
            obj->bro = sprite_new(5, 0x6004, 1, -1, -1, -1, -1);
    }
    else
    {
        obj->bro = sprite_new(5, 0x6002, 1, -1, -1, -1, -1);
    }
    sprite_set_anim(obj->bro, 1, -1, NULL, 0);
    obj->bro->x = 0x28;
    obj->bro->y = 0x2E;
    obj->bro->depth = MENU_SPRITE_DEPTH;
    SPRITE_SET_PRIORITIES(obj->bro, 1);
    SPRITE_PLAIN(obj->bro);

    if (obj->itemCount[1] != 0)
    {
        obj->item = sprite_new(7, gKeyItemTable[obj->keyItems[obj->itemPick[obj->itemList]]].sprite, 1, -1,
                               -1, -1, -1);
        sprite_set_anim(obj->item, gKeyItemTable[obj->keyItems[obj->itemPick[obj->itemList]]].record, -1,
                        NULL, 0);
        obj->item->x = 0xC8;
        obj->item->y = 0x34;
        obj->item->depth = MENU_SPRITE_DEPTH;
        SPRITE_SET_PRIORITIES(obj->item, 1);
        SPRITE_PLAIN(obj->item);
    }

    for (k = 0; k < 2; k++)
    {
        if (gPartySpriteRecs[k].spriteId == 0 || (!room->together && !room->switching && room->leader != k))
        {
            obj_palettes_load(5, 0x6002, 0, 0, 0, &obj->slotMask, -1);
            obj->bros[k] = sprite_new(5, 0x6006, 1, -1, -1, -1, -1);
            sprite_set_anim(obj->bros[k], k, -1, NULL, 0);
            sprite_turn_on(obj->bros[k]);
            obj->bros[k]->x = 0xCC - k * 0x60;
            obj->bros[k]->y = 0x50;
            obj->bros[k]->depth = MENU_SPRITE_DEPTH;
            SPRITE_SET_PRIORITIES(obj->bros[k], 3);
            SPRITE_PLAIN(obj->bros[k]);
        }
        else
        {
            obj_palettes_load(0, sprite_entry(0, gPartySpriteRecs[k].spriteId)->paletteId, 0, 0, 0,
                              &obj->slotMask, -1);
            obj->bros[k] = sprite_new(0, gPartySpriteRecs[k].spriteId, 1, -1, -1, -1, -1);
            sprite_set_anim(obj->bros[k], gPartySpriteRecs[k].record, -1, NULL, 0);
            sprite_set_anim(obj->bros[k], gPartySpriteRecs[k].record, gPartySpriteRecs[k].frame, NULL, 0);
            sprite_turn_on(obj->bros[k]);
            obj->bros[k]->x = 0xCC - k * 0x60;
            obj->bros[k]->y = 0x50;
            obj->bros[k]->depth = MENU_SPRITE_DEPTH;
            SPRITE_SET_PRIORITIES(obj->bros[k], 3);
            SPRITE_PLAIN(obj->bros[k]);
            obj->bros[k]->flags.bits.hold = 1;
            obj->bros[k]->flags.bits.mode = ANIM_HOLD_LAST;
        }
    }

    obj->pageTitle = sprite_new(5, 0x6001, 1, -1, -1, -1, -1);
    sprite_set_anim(obj->pageTitle, 0, -1, NULL, 0);
    sprite_turn_on(obj->pageTitle);
    obj->pageTitle->x = 0x78;
    obj->pageTitle->y = 0x20;
    obj->pageTitle->depth = MENU_SPRITE_DEPTH;
    SPRITE_SET_PRIORITIES(obj->pageTitle, 0);
    SPRITE_PLAIN(obj->pageTitle);
    obj->pageTitle->flags.bits.mode = ANIM_HOLD_LAST;
    obj->pageTitle->flags.bits.hold = 1;
    sprites_step_anims();
    sprites_draw();
    SORT_OAM_NODES();
}
