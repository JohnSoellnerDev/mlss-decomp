/* agbcc: -fno-builtin */
/* Cursor and reel state machines of the list and character menus, and the save window's
 * sprites. */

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
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/map_picture.h"

struct PauseMenu;

static inline u8 menu_cancel(u32 se)
{
    set_slot_value(se, -1);
    return 2;
}

/*
 * Runs one frame of the open pause menu. While a page is opening or closing (busy) it waits for the
 * fade to finish. Otherwise it runs the page; on the gear page the icon of a newly chosen gear flies to its
 * place first. Returns 2 when the menu is to close.
 */
u8 screen_helpers_obj_state_step(struct PauseMenu *obj)
{
    struct PaletteFader *menu;

    if (obj->busy != 0)
    {
        menu = obj->fader;
        if (menu->fadeFrames - menu->fadeLevel == 5)
        {
            display_save_frame_count(menu);
            obj->busy = 2;
        }
        if (obj->busy == 2)
        {
            if (obj->page <= PAUSE_PAGE_MAP)
            {
                display_run_update(obj->fader, 1);
                obj->busy = 3;
            }
        }
        else if (obj->busy == 3)
        {
            if ((u8)display_fade_running(obj->fader) == 0)
            {
                obj->busy = 0;
                if (obj->page == PAUSE_PAGE_ITEMS && obj->itemList == 1)
                    sprite_update_cd0(obj->item);
            }
        }
        return 0;
    }
    if (obj->mode != 0xFF && state_mode(obj->script) == 0)
    {
        clear_slot_marks(obj->script);
        return 2;
    }
    switch (obj->page)
    {
    case PAUSE_PAGE_OVERVIEW:
        if (menu_cursor_state0(obj) == 2)
            return 2;
        break;
    case PAUSE_PAGE_ITEMS:
        menu_reel_state1(obj);
        break;
    case PAUSE_PAGE_GEAR:
        if (obj->gearSwap == 1)
        {
            if (poll_spline_path(obj->spline, &obj->iconX, &obj->iconY) == 0)
            {
                u8 *rows[3];
                u32 row;

                rows[0] = obj->gear;
                rows[1] = obj->gearC;
                rows[2] = obj->gear8;
                obj_load_record(obj->badge, 6, -1, NULL, 0);
                sprite_update_cd0(obj->badge);
                obj->badge->flags.bits.mode = 2;
                row = obj->gearList & 0x7F;
                char_menu_cell(row, rows[row][obj->gearCursor], obj->gearBro, 0);
                obj->gearSwap = 2;
                obj->redraw = 1;
                obj->redrawStep = 1;
                set_slot_value(0x67, -1);
            }
        }
        else if (obj->gearSwap == 2)
        {
            if (obj->badge->flags.bits.animDone)
                obj->gearSwap = 0;
        }
        else
        {
            char_menu_cursor_step(obj);
        }
        break;
    case PAUSE_PAGE_STATUS:
        obj_sprite_state_step(obj);
        break;
    case PAUSE_PAGE_MAP:
        obj_sprite_refresh(obj);
        break;
    }
    return 0;
}

/* Menu cursor, state 0: the up and down keys move the cursor over the list and slide its marker
   sprites to the new row; A opens the chosen entry (its screen's tiles are loaded and its state is
   set), B returns 2, and the last check returns menu_cancel's result. */
u8 menu_cursor_state0(struct PauseMenu *obj)
{
    struct KeyRecord *menuKeys = obj->keySettings;

    if (menuKeys->fired & 0x40)
    {
        if (obj->row == 0)
            obj->row = obj->rowCount - 1;
        else
            obj->row--;
        set_slot_value(0x5F, -1);
        obj->redraw = 1;
        obj->cursor->y = obj->row * 24 - (obj->rowCount * 8 - 0x46);
        obj->title->y = obj->row * 24 - (obj->rowCount * 8 - 0x46);
        if (!test_flag(gSaveData->roomFlags, NULL, 0x225) && obj->row == obj->rowCount)
            obj_load_record(obj->title, obj->row + 2, 0, NULL, 0);
        else
            obj_load_record(obj->title, obj->row + 1, 0, NULL, 0);
    }
    else if (menuKeys->fired & 0x80)
    {
        if (obj->row == obj->rowCount - 1)
            obj->row = 0;
        else
            obj->row++;
        set_slot_value(0x5F, -1);
        obj->redraw = 1;
        obj->cursor->y = obj->row * 24 - (obj->rowCount * 8 - 0x46);
        obj->title->y = obj->row * 24 - (obj->rowCount * 8 - 0x46);
        if (!test_flag(gSaveData->roomFlags, NULL, 0x225) && obj->row == obj->rowCount)
            obj_load_record(obj->title, obj->row + 2, 0, NULL, 0);
        else
            obj_load_record(obj->title, obj->row + 1, 0, NULL, 0);
    }
    else if (menuKeys->pressed & 1)
    {
        if (obj->row == 0 && (*(u32 *)&obj->itemRow[2] & 0xFFFFFF00)) /* any menu list non-empty */
        {
            display_start_fade(obj->fader, PALETTE_FADE_OUT, 0, 8, 0xFFFF, 0xFFFF, NULL, NULL);
            obj->busy = 1;
            obj->page = PAUSE_SLIDE_ITEMS;
            MEM_COPY(obj->pageMaps[0], (void *)(obj->vramEnd + 0x06000000), 0x800);
            MEM_COPY(obj->pageMaps[1], (void *)(obj->vramEnd + 0x06000800), 0x800);
            MEM_COPY(obj->pageMaps[2], (void *)(obj->vramEnd + 0x06001000), 0x800);
            obj->dispcnt = 0x3C40;
            REG_BUF_WININ = WIN_BG0 | WIN_BG1 | WIN_BG3 | WIN_OBJ;
            obj->transActive = 1;
            obj->layers->state = 1;
            obj->layers[1].charBase = obj->vramEnd;
            obj->layers[1].state = 1;
            obj->layers[1].target = -0x88;
            obj->layers[1].step = -0x10;
            obj->layers[1].end = -0x50;
            obj->layers[1].stepBack = 9;
            obj->layers[1].on = 1;
            obj->layers[2].charBase = obj->vramEnd + 0x1000;
            obj->layers[2].state = 1;
            obj->layers[2].target = 0;
            obj->layers[2].step = 2;
            obj->layers[2].end = 0x50;
            obj->layers[2].stepBack = -0x6;
            obj->layers[2].on = 0;
            obj->redraw = 3;
            obj->slideSpeed = 1;
            obj->slidePhase = 0;
            obj_load_record(obj->title, obj->row + 1, 0, NULL, 0);
            obj->title->flags.bits.hold = 1;
            set_slot_value(0x60, -1);
            obj->slideMax = obj->title->y;
            obj->slideStep = (obj->title->y + 16) / 16;
            obj->slideMin = 0xF0;
        }
        else if (obj->row == 1)
        {
            display_start_fade(obj->fader, PALETTE_FADE_OUT, 0, 8, 0xFFFF, 0xFFFF, NULL, NULL);
            obj->busy = 1;
            obj->page = PAUSE_SLIDE_GEAR;
            MEM_COPY(obj->pageMaps[7], (void *)(obj->vramEnd + 0x06000000), 0x800);
            MEM_COPY(obj->pageMaps[8], (void *)(obj->vramEnd + 0x06000800), 0x800);
            MEM_COPY(obj->pageMaps[9], (void *)(obj->vramEnd + 0x06001000), 0x800);
            MEM_COPY(obj->pageMaps[10], (void *)(obj->vramEnd + 0x06001800), 0x800);
            obj->bgBase[3] = obj->vramEnd;
            obj->bgBase[4] = obj->vramEnd + 0x800;
            obj->bgBase[5] = obj->vramEnd + 0x1000;
            obj->bgBase[6] = obj->vramEnd + 0x1800;
            obj->dispcnt = 0x3C40;
            REG_BUF_WININ = WIN_BG0 | WIN_BG1 | WIN_BG3 | WIN_OBJ;
            obj->transActive = 1;
            obj->layers->state = 1;
            obj->layers[1].charBase = obj->bgBase[obj->gearBro + 3];
            obj->layers[1].state = 1;
            obj->layers[1].target = -0x88;
            obj->layers[1].step = -0x10;
            obj->layers[1].end = -0xA0;
            obj->layers[1].stepBack = 0x14;
            obj->layers[1].on = 1;
            obj->layers[2].charBase = obj->bgBase[6];
            obj->layers[2].state = 1;
            obj->layers[2].target = 0;
            obj->layers[2].step = 2;
            obj->layers[2].end = 0x50;
            obj->layers[2].stepBack = -0x8;
            obj->layers[2].on = 0;
            obj->redraw = 3;
            obj->slideSpeed = 1;
            obj->slidePhase = 0;
            obj_load_record(obj->title, obj->row + 1, 0, NULL, 0);
            obj->title->flags.bits.hold = 1;
            set_slot_value(0x60, -1);
            obj->slideMax = obj->title->y;
            obj->slideStep = (obj->title->y + 16) / 16;
            obj->slideMin = 0xF0;
        }
        else if (obj->row == 2)
        {
            display_start_fade(obj->fader, PALETTE_FADE_OUT, 0, 8, 0xFFFF, 0xFFFF, NULL, NULL);
            obj->busy = 1;
            obj->page = PAUSE_SLIDE_STATUS;
            MEM_COPY(obj->pageMaps[3], (void *)(obj->vramEnd + 0x06000000), 0x800);
            MEM_COPY(obj->pageMaps[4], (void *)(obj->vramEnd + 0x06000800), 0x800);
            MEM_COPY(obj->pageMaps[5], (void *)(obj->vramEnd + 0x06001000), 0x800);
            MEM_COPY(obj->pageMaps[6], (void *)(obj->vramEnd + 0x06001800), 0x800);
            obj->bgBase[3] = obj->vramEnd;
            obj->bgBase[4] = obj->vramEnd + 0x800;
            obj->bgBase[5] = obj->vramEnd + 0x1000;
            obj->bgBase[6] = obj->vramEnd + 0x1800;
            obj->dispcnt = 0x3C40;
            REG_BUF_WININ = WIN_BG0 | WIN_BG3 | WIN_OBJ;
            obj->transActive = 1;
            obj->layers->state = 1;
            obj->layers[1].charBase = obj->bgBase[obj->statusBro * 2 + 4];
            obj->layers[1].state = 1;
            obj->layers[1].target = -0x78;
            obj->layers[1].step = -0xF;
            obj->layers[1].end = -0xA0;
            obj->layers[1].stepBack = 0x14;
            obj->layers[1].on = 1;
            obj->layers[2].charBase = obj->bgBase[obj->statusBro * 2 + 3];
            obj->layers[2].state = 1;
            obj->layers[2].target = 0;
            obj->layers[2].step = 8;
            obj->layers[2].end = -0xA0;
            obj->layers[2].stepBack = 0x14;
            obj->layers[2].on = 0;
            obj->redraw = 3;
            obj->slideSpeed = 1;
            obj->slidePhase = 0;
            obj_load_record(obj->title, obj->row + 1, 0, NULL, 0);
            obj->title->flags.bits.hold = 1;
            set_slot_value(0x60, -1);
            obj->slideMax = obj->title->y;
            obj->slideStep = (obj->title->y + 16) / 16;
            obj->slideMin = 0xF0;
        }
        else if (obj->row == obj->rowCount - 1 && test_flag(gSaveData->roomFlags, NULL, 0x225))
        {
            display_start_fade(obj->fader, PALETTE_FADE_OUT, 0, 8, 0xFFFF, 0xFFFF, NULL, NULL);
            obj->busy = 1;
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
            obj->dispcnt = 0x3C40;
            obj->transActive = 1;
            obj->layers->state = 1;
            obj->layers[1].charBase = 0xF600;
            obj->layers[1].state = 1;
            obj->layers[1].target = -0x78;
            obj->layers[1].step = -0xF;
            obj->layers[1].end = 0xA0;
            obj->layers[1].stepBack = -0x14;
            obj->layers[1].on = 1;
            obj->layers[2].charBase = 0xE800;
            obj->layers[2].state = 1;
            obj->layers[2].target = 0;
            obj->layers[2].step = 8;
            obj->layers[2].end = 0xA0;
            obj->layers[2].stepBack = -0x14;
            obj->layers[2].on = 0;
            if (test_flag(gSaveData->roomFlags, NULL, 0x226))
            {
                obj->layers[3].charBase = 0xE000;
                obj->layers[3].state = 1;
                obj->layers[3].target = 0;
                obj->layers[3].step = 8;
                obj->layers[3].end = 0xA0;
                obj->layers[3].stepBack = -0x14;
                obj->layers[3].on = 0;
            }
            REG_BUF_WININ = WIN_BG3 | WIN_OBJ;
            obj->slideSpeed = 1;
            obj->slidePhase = 0;
            obj_load_record(obj->title, obj->row + 1, 0, NULL, 0);
            obj->title->flags.bits.hold = 1;
            set_slot_value(0x60, -1);
            obj->slideMax = obj->title->y;
            obj->slideStep = (obj->title->y + 16) / 16;
            obj->slideMin = 0xF0;
        }
        else
        {
            set_slot_value(0x50, -1);
        }
    }
    else if (menuKeys->pressed & 2)
    {
        set_slot_value(0x61, -1);
        return 2;
    }
    else if (*(u32 *)menuKeys == 0x40004)
    {
        return menu_cancel(0x61);
    }
    return 0;
}

/* The two marker images (one per bro) */
struct IconPair
{
    u32 image[2];
};

extern const struct IconPair gIconPtrs;

struct Sprite;

/* Reads one of the game flags of the save block */
#define menu_flag(id) test_flag(gSaveData->roomFlags, 0, id)

/* Puts the cursor on the current category; the flags 0x220 and 0x222 decide which categories exist. */
#define place_category(obj)                                                                \
    ((obj)->cursor->y = 0x2C - ((u8)menu_flag(0x220) << 4) - ((u8)menu_flag(0x222) << 3) + \
                        (obj)->gearList * (0x20 - ((u8)menu_flag(0x222) << 3)))

/* After the entries of the current place were collected again: clamps the chosen entry and the
 * cursor row to the new count (oldCount is the count before). */
#define REEL_FIX_COUNTS(obj, oldCount)                                                    \
    {                                                                                     \
        if ((obj)->itemCount[(obj)->itemList] == 0)                                       \
        {                                                                                 \
            (obj)->itemPick[(obj)->itemList] &= 0x7F;                                     \
            obj_release_slots((obj)->cursor);                                             \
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

/* Puts the marker on the cursor row of the current place */
static inline void reel_place_marker(struct PauseMenu *obj)
{
    obj->cursor->x = 0x4E;
    obj->cursor->y = obj->itemRow[obj->itemList] * 11 + 12;
}

/* Shows the marker again if the current place has entries, then puts it on the cursor row */
static inline void reel_show_marker(struct PauseMenu *obj)
{
    if (obj->itemCount[obj->itemList] != 0)
        sprite_update_cd0(obj->cursor);
    obj->cursor->x = 0x4E;
    obj->cursor->y = obj->itemRow[obj->itemList] * 11 + 12;
}

/* BG2 control value of place 0 for the entry kinds 4 to 9, which use the second tile block */
static inline u16 reel_bg_scroll(struct PauseMenu *obj)
{
    return ((((obj->vramEnd + 0x800) / 0x800) & 0x1F) << 8) | 2;
}

/* The same marker placement, written out where the place address is shared with the code around it */
#define PLACE_MARKER(obj)                                             \
    {                                                                 \
        (obj)->cursor->x = 0x4E;                                      \
        (obj)->cursor->y = (obj)->itemRow[(obj)->itemList] * 11 + 12; \
    }

/* The kind of the entry chosen in the current place */
#define REEL_ITEM_KIND(obj) (gItemTable[(obj)->items[(obj)->itemPick[(obj)->itemList] & 0x7F]].kind)

/* After the entry of a place changed: redraws its marker, background or icon */
#define REEL_ENTRY_CHANGED(obj, oldSprite)                                                                 \
    {                                                                                                      \
        if ((obj)->itemCount[(obj)->itemList] != 1)                                                        \
            set_slot_value(0x5F, -1);                                                                      \
        PLACE_MARKER(obj);                                                                                 \
        if ((obj)->itemList == 0)                                                                          \
        {                                                                                                  \
            if ((u8)(REEL_ITEM_KIND(obj) - 4) <= 5)                                                        \
                REG_BUF_BG2CNT = reel_bg_scroll(obj);                                                      \
            else                                                                                           \
                REG_BUF_BG2CNT = (((obj)->vramEnd / 0x800) << 8) | 2;                                      \
        }                                                                                                  \
        else if ((obj)->itemList == 1)                                                                     \
        {                                                                                                  \
            if ((oldSprite) != gSymbolTable[(obj)->symbols[(obj)->itemPick[(obj)->itemList]]].sprite)      \
            {                                                                                              \
                (obj)->rebuildItem = 1;                                                                    \
            }                                                                                              \
            else                                                                                           \
            {                                                                                              \
                obj_load_record((obj)->item,                                                               \
                                gSymbolTable[(obj)->symbols[(obj)->itemPick[(obj)->itemList]]].record, -1, \
                                0, 0);                                                                     \
                sprite_update_cd0((obj)->item);                                                            \
            }                                                                                              \
        }                                                                                                  \
        (obj)->redraw = 1;                                                                                 \
        (obj)->redrawStep = 1;                                                                             \
        (obj)->reelMode = 0;                                                                               \
    }

/* After L or R switched the place: shows its marker, icon and background */
#define REEL_PLACE_CHANGED(obj)                                                           \
    {                                                                                     \
        u8 kind_;                                                                         \
                                                                                          \
        if ((obj)->itemCount[(obj)->itemList] == 0)                                       \
            obj_release_slots((obj)->cursor);                                             \
        else                                                                              \
            sprite_update_cd0((obj)->cursor);                                             \
        if ((obj)->itemList == 1)                                                         \
            sprite_update_cd0((obj)->item);                                               \
        else if ((obj)->itemList == 0 && (kind_ = REEL_ITEM_KIND(obj)) > 3 && kind_ <= 9) \
            REG_BUF_BG2CNT = reel_bg_scroll(obj);                                         \
        else                                                                              \
            REG_BUF_BG2CNT = (((obj)->vramEnd / 0x800) << 8) | 2;                         \
        set_slot_value(0x5F, -1);                                                         \
        PLACE_MARKER(obj);                                                                \
        (obj)->redraw = 1;                                                                \
        (obj)->redrawStep = 1;                                                            \
        (obj)->reelMode = 0;                                                              \
    }

/* State 1 of the character menu: the reel of the three places (entry, row and count each). Mode 0
 * rolls a random stat every sixth frame; mode 2 waits 60 frames, then uses the chosen entry and
 * collects the entries again. Then the keys move the cursor, choose entries and targets, switch
 * places with L and R, or close the menu with B (returns 2 then, otherwise 0). */
u8 menu_reel_state1(struct PauseMenu *obj)
{
    struct Room *room;
    struct IconPair icons;
    u8 mode;
    u8 count;
    u32 pressed;
    u32 result;
    u32 aPlace; /* place under the cursor when A is pressed (0 in that path) */
    u8 done;

    room = (struct Room *)obj->task.parent;
    icons = gIconPtrs;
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

        if (++obj->reelTimer <= 60)
            goto end;
        oldCount = obj->itemCount[obj->itemList];
        text_slot_set(obj->items[obj->itemPick[obj->itemList] & 0x7F], obj->target, obj->reelStat);
        obj->target = 0;
        obj->itemCount[obj->itemList] = build_menu_list(obj->items, 3, 0);
        REEL_FIX_COUNTS(obj, oldCount);
        obj_load_record(obj->cursor, 0, 0, NULL, 0);
        reel_show_marker(obj);
        set_slot_value(0x67, -1);
        obj->redraw = 1;
        obj->redrawStep = 1;
        obj->reelMode = 1;
        obj->reelTimer = 0;
        return 0;
    }
    /* the icon sprite of place 1 is set up again once the redraw is done */
    if (obj->rebuildItem != 0 && (done = obj->redraw) == 0)
    {
        setup_obj_10bc(obj->item, 7, gSymbolTable[obj->symbols[obj->itemPick[obj->itemList]]].sprite, 1, -1,
                       -1, -1, -1);
        obj_load_record(obj->item, gSymbolTable[obj->symbols[obj->itemPick[obj->itemList]]].record, -1, NULL,
                        done);
        sprite_update_cd0(obj->item);
        obj->rebuildItem = done;
    }
    else if (obj->itemPick[obj->itemList] & 0x80)
    {
        /* an entry is chosen: R and L pick the target, A uses it, B takes the choice back */
        if ((obj->keySettings->pressed & 0x20) && obj->target != 0xFD)
        {
            if (obj->target != 1)
            {
                obj->target = 1;
                set_slot_value(0x5F, -1);
                obj->cursor->x = icons.image[obj->target];
                obj->cursor->y = 0x5D;
            }
        }
        else if ((obj->keySettings->pressed & 0x10) && obj->target != 0xFD)
        {
            if (obj->target != 0)
            {
                obj->target = 0;
                set_slot_value(0x5F, -1);
                obj->cursor->x = icons.image[obj->target];
                obj->cursor->y = 0x5D;
            }
        }
        else
        {
            pressed = obj->keySettings->pressed & 1;
            if (pressed)
            {
                u16 stats[6] = {
                    gParty->bros[obj->target].maxHpBase,  gParty->bros[obj->target].speedBase,
                    gParty->bros[obj->target].stacheBase, gParty->bros[obj->target].maxBpBase,
                    gParty->bros[obj->target].powBase,    gParty->bros[obj->target].defBase,
                };

                result = 0;
                if (gItemTable[obj->items[obj->itemPick[obj->itemList] & 0x7F]].kind == 0xA)
                {
                    /* the reel: stop at a stat that is not maxed out yet */
                    if (!room->together && room->leader == obj->target)
                    {
                        obj->reelStat = 0xFF;
                    }
                    else
                    {
                        s32 tries;

                        for (tries = 0; tries < 6; tries++)
                        {
                            if (stats[obj->reelStat] <= 0x3E6)
                            {
                                obj->reelMode = 1;
                                break;
                            }
                            if (++obj->reelStat == 6)
                                obj->reelStat = 0;
                        }
                        if (tries == 6)
                            obj->reelStat = 0xFF;
                    }
                    if (obj->reelStat == 0xFF)
                    {
                        set_slot_value(0x50, -1);
                    }
                    else
                    {
                        set_slot_value(0x67, -1);
                        obj_release_slots(obj->cursor);
                        obj->reelMode = 2;
                        obj->reelTimer = 0;
                    }
                }
                else
                {
                    obj->reelStat = 0xFF;
                    if (!room->together)
                    {
                        if (room->leader == obj->target &&
                            text_slot_set(obj->items[obj->itemPick[obj->itemList] & 0x7F], obj->target,
                                          obj->reelStat) == 1)
                            result = 1;
                    }
                    else if ((u8)(obj->items[obj->itemPick[obj->itemList] & 0x7F] - 4) <= 3)
                    {
                        if (text_slot_set(obj->items[obj->itemPick[obj->itemList] & 0x7F], obj->target,
                                          obj->reelStat) == 1)
                            result = 1;
                    }
                    else if (text_slot_set(obj->items[obj->itemPick[obj->itemList] & 0x7F], obj->target,
                                           obj->reelStat) == 1)
                    {
                        result = 1;
                    }
                    if (!result)
                    {
                        set_slot_value(0x50, -1);
                    }
                    else
                    {
                        /* the entry was used: collect the entries again */
                        {
                            u8 oldCount = obj->itemCount[obj->itemList];

                            obj->target = 0;
                            obj->itemCount[obj->itemList] = build_menu_list(obj->items, 3, 0);
                            REEL_FIX_COUNTS(obj, oldCount);
                        }
                        obj_load_record(obj->cursor, 0, 0, NULL, 0);
                        reel_place_marker(obj);
                        set_slot_value(0x67, -1);
                        obj->redraw = 1;
                        obj->redrawStep = 1;
                    }
                }
            }
            else if (obj->keySettings->pressed & 2)
            {
                obj->itemPick[obj->itemList] &= 0x7F;
                obj->target = pressed;
                set_slot_value(0x61, -1);
                obj_load_record(obj->cursor, 0, 0, NULL, pressed);
                PLACE_MARKER(obj);
                obj->redraw = 1;
                obj->redrawStep = 1;
            }
        }
    }
    else
    {
        /* up: the previous entry of the place */
        if ((obj->keySettings->fired & 0x40) && (count = obj->itemCount[obj->itemList]) != 0)
        {
            u16 oldSprite;
            u8 place;

            if (obj->itemList == 1)
                oldSprite = gSymbolTable[obj->symbols[obj->itemPick[obj->itemList]]].sprite;
            if (obj->itemPick[obj->itemList] == 0)
                obj->itemPick[obj->itemList] = count - 1;
            else
                obj->itemPick[obj->itemList] = obj->itemPick[obj->itemList] - 1;
            place = obj->itemList;
            if (obj->itemCount[place] <= 6 && obj->itemPick[place] == obj->itemCount[place] - 1)
                obj->itemRow[place] = obj->itemPick[place];
            else if (obj->itemRow[obj->itemList] != 0)
                obj->itemRow[obj->itemList]--;
            REEL_ENTRY_CHANGED(obj, oldSprite);
        }
        else
        {
            /* down: the next entry of the place */
            if ((obj->keySettings->fired & 0x80) && obj->itemCount[obj->itemList] != 0)
            {
                u16 oldSprite;
                u8 place;

                if (obj->itemList == 1)
                    oldSprite = gSymbolTable[obj->symbols[obj->itemPick[obj->itemList]]].sprite;
                if (obj->itemPick[obj->itemList] == obj->itemCount[obj->itemList] - 1)
                    obj->itemPick[obj->itemList] = 0;
                else
                    obj->itemPick[obj->itemList]++;
                place = obj->itemList;
                if (obj->itemCount[place] <= 6 && obj->itemPick[place] == 0)
                    obj->itemRow[place] = 0;
                else if (obj->itemRow[obj->itemList] != 5)
                    obj->itemRow[obj->itemList]++;
                REEL_ENTRY_CHANGED(obj, oldSprite);
            }
            else
            {
                /* A on place 0: choose the entry and find out whom it can be used on */
                if ((obj->keySettings->pressed & 1) && (aPlace = obj->itemList) == 0)
                {
                    u32 savedHp = 0;
                    u32 side;

                    if (!room->together)
                    {
                        savedHp = gParty->bros[(side = room->leader) ^ 1].hp;
                        gParty->bros[side ^ 1].hp = aPlace;
                    }
                    obj->target = text_slot_status(obj->items[obj->itemPick[obj->itemList]]);
                    if (!(gItemTable[obj->items[obj->itemPick[obj->itemList] & 0x7F]].flags4 & 1))
                        obj->target |= 0xFF;
                    if (gParty->bros[(side = room->leader) ^ 1].hp == 0)
                        gParty->bros[side ^ 1].hp = savedHp;
                    if (obj->target == 0xFF)
                    {
                        set_slot_value(0x50, -1);
                    }
                    else if (obj->target == 0xFD)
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
                            obj_load_record(obj->cursor, 5, 0, NULL, aPlace);
                        }
                        obj->itemPick[obj->itemList] |= 0x80;
                        set_slot_value(0x60, -1);
                        obj->redraw = 1;
                        obj->redrawStep = 1;
                    }
                    else
                    {
                        obj->itemPick[obj->itemList] |= 0x80;
                        set_slot_value(0x60, -1);
                        obj->redraw = 1;
                        obj->redrawStep = 1;
                        obj->reelMode = aPlace;
                        obj->cursor->x = icons.image[obj->target];
                        obj->cursor->y = 0x5D;
                    }
                }
                else
                {
                    /* B: close the menu */
                    if (obj->keySettings->pressed & 2)
                    {
                        display_start_fade(obj->fader, PALETTE_FADE_OUT, 0, 8, 0xFFFF, 0xFFFF, NULL, NULL);
                        obj->busy = 1;
                        if (obj->itemList == 1)
                            obj_release_slots(obj->item);
                        obj->page = PAUSE_SLIDE_ITEMS;
                        obj->dispcnt = 0x3E40;
                        obj->transActive = 1;
                        set_slot_value(0x61, -1);
                        obj->layers->state = 3;
                        obj->layers[1].charBase = obj->bgBase[1];
                        obj->layers[1].state = 1;
                        obj->layers[1].end = -0x80;
                        obj->layers[1].stepBack = 0x10;
                        obj->layers[1].target = -0x50;
                        obj->layers[1].step = -0x8;
                        obj->layers[1].on = 1;
                        obj->layers[2].charBase = 0;
                        obj->layers[2].state = 1;
                        obj->layers[2].target = 0x50;
                        obj->layers[2].step = 6;
                        obj->layers[2].end = 0;
                        obj->layers[2].stepBack = 0;
                        obj->layers[2].on = 1;
                        obj->redraw = 2;
                        obj->slideSpeed = 1;
                        obj->slidePhase = 0;
                        obj->reelMode = 0;
                        return 2;
                    }
                    /* L and R: the previous or next place */
                    if (obj->keySettings->pressed & 0x200)
                    {
                        if (obj->itemList == 1)
                            obj_release_slots(obj->item);
                        if (obj->itemList == 0)
                            obj->itemList = 2;
                        else
                            obj->itemList--;
                        REEL_PLACE_CHANGED(obj);
                    }
                    else if (obj->keySettings->pressed & 0x100)
                    {
                        if (obj->itemList == 1)
                            obj_release_slots(obj->item);
                        if (obj->itemList == 2)
                            obj->itemList = 0;
                        else
                            obj->itemList++;
                        REEL_PLACE_CHANGED(obj);
                    }
                }
            }
        }
    }
end:
    return 0;
}

/* One frame of the character menu cursor. Mode 0 browses the categories and their cells, mode 1
 * flips the page side once the page sprite is idle, mode 2 opens the menu. */
u8 char_menu_cursor_step(struct PauseMenu *obj)
{
    struct Room *room;
    u8 *tables[3];
    u8 mode;

    room = (struct Room *)obj->task.parent;
    mode = obj->gearState;
    if (mode != 0)
    {
        if (mode == 2)
        {
            display_start_fade(obj->fader, PALETTE_FADE_OUT, 0, 8, 0xFFFF, 0xFFFF, NULL, NULL);
            obj->busy = 1;
            obj->page = PAUSE_SLIDE_GEAR;
            obj->dispcnt = 0x3E40;
            REG_BUF_WIN0H = WIN_RANGE(0, 240);
            REG_BUF_WININ = WIN_BG0 | WIN_BG3 | WIN_OBJ;
            REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
            obj->transActive = 1;
            set_slot_value(0x61, -1);
            obj->layers->state = 3;
            obj->layers[1].charBase = obj->bgBase[1];
            obj->layers[1].state = 1;
            obj->layers[1].end = -0x88;
            obj->layers[1].stepBack = 0x10;
            obj->layers[1].target = -0xA0;
            obj->layers[1].step = -0x14;
            obj->layers[1].on = 1;
            obj->layers[2].charBase = 0;
            obj->layers[2].state = 1;
            obj->layers[2].target = 0x50;
            obj->layers[2].step = 8;
            obj->layers[2].end = 0;
            obj->layers[2].stepBack = 0;
            obj->layers[2].on = 1;
            obj->redraw = mode;
            set_irq_callback(2, NULL);
            {
                DmaStop(0);
            }
            obj->slideSpeed = 1;
            obj->slidePhase = 0;
            obj->gearState = 0;
        }
        else
        {
            struct Sprite *page = obj->bro;
            if (page->flags.bits.animDone || (page->frame == 0 && page->animSpeed < 0))
            {
                obj->gearState = 0;
                obj->gearBro ^= 1;
                obj_load_record(obj->bro, obj->gearBro + 1, -1, NULL, 0);
                sprite_update_cd0(obj->bro);
                REG_BUF_BG2CNT = ((obj->bgBase[obj->gearBro + 3] >> 11) << 8) | 2;
                obj->redraw = 1;
                obj->redrawStep = 1;
            }
        }
    }
    else
    {
        u8 entered = obj->gearList & 0x80;

        if (entered)
        {
            if (obj->keySettings->pressed & 1)
            {
                u8 cat;
                tables[0] = obj->gear;
                tables[1] = obj->gearC;
                tables[2] = obj->gear8;
                if (!room->together && room->leader != obj->gearBro)
                {
                    set_slot_value(0x50, -1);
                }
                else if (cat = obj->gearList & 0x7F,
                         char_menu_cell(cat, tables[cat][obj->gearCursor], obj->gearBro, 1))
                {
                    obj->gearSwap = 1;
                    obj->iconPath[0][0] = 0x64;
                    obj->iconPath[0][1] = obj->gearScroll * 11 + 0x18;
                    obj->iconPath[2][0] = 0x64;
                    obj->iconPath[2][1] = 8;
                    obj->iconPath[1][0] = 0x50;
                    obj->iconPath[1][1] = DIV(obj->iconPath[0][1] + obj->iconPath[2][1], 2);
                    init_anim_record(obj->spline, obj->iconPath[0], 3, 0x1000);
                    obj->iconX = 0x6400;
                    obj->iconY = (obj->gearScroll * 11 + 0x18) << 8;
                    set_slot_value(0x60, -1);
                }
                else
                {
                    set_slot_value(0x50, -1);
                }
            }
            else if (obj->keySettings->pressed & 2)
            {
                obj->gearList = obj->gearList & 0x7F;
                REG_BUF_BG1CNT = ((obj->bgBase[6] >> 11) << 8) | 2;
                place_category(obj);
                obj->redraw = 1;
                obj->redrawStep = 1;
                set_slot_value(0x61, -1);
            }
            else if (obj->keySettings->fired & 0x40)
            {
                u8 row = obj->gearCursor;
                u8 count;
                if (row == obj->gearCount[obj->gearList & 0x7F] - 1)
                    obj->gearCursor = 0;
                else
                    obj->gearCursor = row + 1;
                count = obj->gearCount[obj->gearList & 0x7F];
                if (count <= 6 && obj->gearCursor == 0)
                    obj->gearScroll = count - 1;
                else if (obj->gearScroll != 0)
                    obj->gearScroll--;
                set_slot_value(0x5F, -1);
                obj->cursor->y = obj->gearScroll * 11 + 0x1C;
                obj->redraw = 1;
                obj->redrawStep = 1;
            }
            else if (obj->keySettings->fired & 0x80)
            {
                if (obj->gearCursor == 0)
                    obj->gearCursor = obj->gearCount[obj->gearList & 0x7F] - 1;
                else
                    obj->gearCursor--;
                if (obj->gearCount[obj->gearList & 0x7F] <= 6 &&
                    obj->gearCursor == obj->gearCount[obj->gearList & 0x7F] - 1)
                    obj->gearScroll = 0;
                else if (obj->gearScroll != 5)
                    obj->gearScroll++;
                set_slot_value(0x5F, -1);
                obj->cursor->y = obj->gearScroll * 11 + 0x1C;
                obj->redraw = 1;
                obj->redrawStep = 1;
            }
        }
        else if (obj->keySettings->pressed & 1)
        {
            obj->gearCursor = obj->gearCount[obj->gearList] - 1;
            obj->gearScroll = 0;
            obj->gearList |= 0x80;
            obj->cursor->y = obj->gearScroll * 11 + 0x1C;
            REG_BUF_BG1CNT = ((obj->bgBase[5] >> 11) << 8) | 2;
            obj->redraw = 1;
            obj->redrawStep = 1;
            set_slot_value(0x5F, -1);
        }
        else if (obj->keySettings->pressed & 2)
        {
            obj->gearState = 2;
            obj_release_slots(obj->bro);
        }
        else
        {
            if (obj->keySettings->fired & 0x40)
            {
                u8 before = obj->gearList;
                if (menu_flag(0x220))
                {
                    if (menu_flag(0x222))
                    {
                        if (obj->gearList == 0)
                        {
                            obj->gearList = 2;
                            goto back_done;
                        }
                    }
                    else if (obj->gearList == 0)
                    {
                        obj->gearList = 1;
                        goto back_done;
                    }
                    obj->gearList--;
                }
            back_done:
                if (before != obj->gearList)
                {
                    set_slot_value(0x5F, -1);
                    obj->redraw = 1;
                    obj->redrawStep = 1;
                    place_category(obj);
                }
            }
            else if (obj->keySettings->fired & 0x80)
            {
                u8 before = obj->gearList;
                if (menu_flag(0x220))
                {
                    if (menu_flag(0x222) && obj->gearList == 2)
                    {
                        obj->gearList = 0;
                        obj->redraw = 1;
                        obj->redrawStep = 1;
                    }
                    else if (!menu_flag(0x222) && obj->gearList == 1)
                    {
                        obj->gearList = 0;
                        obj->redraw = 1;
                        obj->redrawStep = 1;
                    }
                    else
                    {
                        obj->gearList++;
                        obj->redraw = 1;
                        obj->redrawStep = 1;
                    }
                }
                if (before != obj->gearList)
                {
                    set_slot_value(0x5F, -1);
                    obj->redraw = 1;
                    obj->redrawStep = 1;
                    place_category(obj);
                }
            }
        }
        if (obj->keySettings->pressed & 0x300)
        {
            if (obj->gearBro == 1)
            {
                if (!(room->together || room->switching))
                {
                    if (!ROOM_LUIGI_LEADS(room))
                        set_slot_value(6, -1);
                    else
                        set_slot_value(0x15, -1);
                }
                else
                {
                    set_slot_value(6, -1);
                }
                obj->gearState = 1;
                obj_load_record(obj->bro, 0, 5, NULL, 0);
                sprite_update_cd0(obj->bro);
                obj->bro->animSpeed = 0xF0;
                obj->bro->flags.bits.mode = 1;
            }
            if ((obj->keySettings->pressed & 0x300) && obj->gearBro == 0)
            {
                if (!(room->together || room->switching))
                {
                    if (!ROOM_LUIGI_LEADS(room))
                        set_slot_value(3, -1);
                    else
                        set_slot_value(0x19, -1);
                }
                else
                {
                    set_slot_value(0x19, -1);
                }
                obj->gearState = 1;
                obj_load_record(obj->bro, 0, 0, NULL, 0);
                sprite_update_cd0(obj->bro);
                obj->bro->animSpeed = 0x10;
                obj->bro->flags.bits.mode = 1;
            }
        }
    }
    return 0;
}

u32 obj_sprite_state_step(struct PauseMenu *obj)
{
    struct Room *room;
    struct BgLayer *volatile *layers;
    struct Sprite *sprite;

    room = (struct Room *)obj->task.parent;
    if (obj->statusState != 0)
    {
        if (obj->statusState == 2)
        {
            display_start_fade(obj->fader, PALETTE_FADE_OUT, 0, 8, 0xFFFF, 0xFFFF, NULL, NULL);
            obj->busy = 1;
            obj->page = PAUSE_SLIDE_STATUS;
            obj->dispcnt = 0x3E40;
            REG_BUF_WIN0H = WIN_RANGE(0, 240);
            REG_BUF_WININ = WIN_BG0 | WIN_BG3 | WIN_OBJ;
            REG_BUF_WINOUT = WIN_BG_ALL | WIN_OBJ;
            obj->transActive = 1;
            set_slot_value(0x61, -1);
            layers = &obj->layers;
            (*layers)->state = 3;
            (*layers)[1].charBase = obj->bgBase[1];
            (*layers)[1].state = 1;
            (*layers)[1].end = -0x78;
            (*layers)[1].stepBack = 0xF;
            (*layers)[1].target = -0xA0;
            (*layers)[1].step = -0x10;
            (*layers)[1].on = 1;
            (*layers)[2].charBase = 0;
            (*layers)[2].state = 1;
            (*layers)[2].target = -0xA0;
            (*layers)[2].step = -0x10;
            (*layers)[2].end = 0;
            (*layers)[2].stepBack = 0;
            (*layers)[2].on = 1;
            obj->redraw = 2;
            set_irq_callback(2, NULL);
            DmaStop(0);
            obj->slideSpeed = 1;
            obj->slidePhase = 0;
            obj->statusState = 0;
        }
        else
        {
            sprite = obj->bro;
            if (sprite->flags.bits.animDone || (sprite->frame == 0 && sprite->animSpeed < 0))
            {
                obj->statusState = 0;
                obj->statusBro ^= 1;
                obj_load_record(obj->bro, obj->statusBro + 1, -1, NULL, 0);
                sprite_update_cd0(obj->bro);
                REG_BUF_BG2CNT = ((obj->bgBase[obj->statusBro * 2 + 4] >> 11) << 8) | 2;
                REG_BUF_BG1CNT = ((obj->bgBase[obj->statusBro * 2 + 3] >> 11) << 8) | 2;
                obj->redraw = 1;
            }
        }
    }
    else
    {
        if (obj->keySettings->pressed & 2)
        {
            obj->statusState = 2;
            obj_release_slots(obj->bro);
        }
        if (obj->keySettings->pressed & 0x300)
        {
            if (obj->statusBro == 0)
            {
                if (!room->together && !room->switching)
                {
                    if (!ROOM_LUIGI_LEADS(room))
                        set_slot_value(3, -1);
                    else
                        set_slot_value(0x19, -1);
                }
                else
                {
                    set_slot_value(0x19, -1);
                }
                obj->statusState = 1;
                obj_load_record(obj->bro, 0, 0, NULL, 0);
                sprite_update_cd0(obj->bro);
                obj->bro->animSpeed = 0x10;
                obj->bro->flags.bits.mode = 1;
            }
            if ((obj->keySettings->pressed & 0x300) && obj->statusBro == 1)
            {
                if (!room->together && !room->switching)
                {
                    if (!ROOM_LUIGI_LEADS(room))
                        set_slot_value(6, -1);
                    else
                        set_slot_value(0x15, -1);
                }
                else
                {
                    set_slot_value(6, -1);
                }
                obj->statusState = 1;
                obj_load_record(obj->bro, 0, 5, NULL, 0);
                sprite_update_cd0(obj->bro);
                obj->bro->animSpeed = 0xF0;
                obj->bro->flags.bits.mode = 1;
            }
        }
    }
    return 0;
}

s32 obj_sprite_refresh(struct PauseMenu *obj)
{
    struct KeyRecord *keys;
    u16 pressed;
    struct Sprite **sprites;
    struct Sprite **beans;
    struct BgLayer *volatile *layers;
    s32 i;
    u8 *form;

    keys = obj->keySettings;
    pressed = keys->pressed & 2;
    if (pressed)
    {
        beans = obj->beans;
        layers = &obj->layers;
        sprites = obj->marks;
        for (i = 0; i < 9; i++)
        {
            if (sprites[i] != NULL)
                obj_release_slots(sprites[i]);
        }
        if (beans[2] != NULL)
            obj_release_slots(beans[2]);
        if (beans[3] != NULL)
            obj_release_slots(beans[3]);
        if (beans[4] != NULL)
            obj_release_slots(beans[4]);
        if (beans[5] != NULL)
            obj_release_slots(beans[5]);
        if (beans[6] != NULL)
            obj_release_slots(beans[6]);
        display_start_fade(obj->fader, PALETTE_FADE_OUT, 0, 8, 0xFFFF, 0xFFFF, NULL, NULL);
        obj->busy = 1;
        obj->page = PAUSE_SLIDE_MAP;
        if (test_flag(gSaveData->roomFlags, NULL, 0x226))
            obj->dispcnt = 0x3F40;
        else
            obj->dispcnt = 0x3E40;
        obj->transActive = 1;
        set_slot_value(0x61, -1);
        (*layers)->state = 3;
        (*layers)[1].charBase = obj->bgBase[1];
        (*layers)[1].state = 1;
        (*layers)[1].end = -0x78;
        (*layers)[1].stepBack = 0xF;
        (*layers)[1].target = 0xA0;
        (*layers)[1].step = 0x14;
        (*layers)[1].on = 1;
        (*layers)[2].charBase = 0;
        (*layers)[2].state = 1;
        (*layers)[2].target = 0xA0;
        (*layers)[2].step = 0x14;
        (*layers)[2].end = 0;
        (*layers)[2].stepBack = 0;
        (*layers)[2].on = 1;
        if (test_flag(gSaveData->roomFlags, NULL, 0x226))
        {
            (*layers)[3].charBase = 0;
            (*layers)[3].state = 1;
            (*layers)[3].target = 0xA0;
            (*layers)[3].step = 0x14;
            (*layers)[3].end = 0;
            (*layers)[3].stepBack = 0;
            (*layers)[3].on = 1;
        }
        obj->slideSpeed = 1;
        obj->slidePhase = 0;
    }
    else if (keys->pressed & 1)
    {
        form = &obj->mapForm;
        if (*form != 0xFF)
        {
            set_slot_value(0x5F, -1);
            *form ^= 1;
            obj_load_record(obj->cursor, *form, -1, NULL, 0);
            sprite_update_cd0(obj->cursor);
        }
    }
}

extern const struct LayoutPos gLayoutTable[];

// Creates the sprites of the save/status window: the cursor and page sprites, then (when the
// save has the extra items on) the key marks, the beans and the item sprite, the brother
// sprites and the title, and finally refreshes the object list.
void window_obj_create_sprites(struct PauseMenu *obj)
{
    struct Room *room;
    s32 i;
    s32 k;

    room = (struct Room *)obj->task.parent;
    find_or_alloc_obj_slots(5, 0x6000, 0, 0, 0, &obj->slotMask, -1);
    obj->cursor = create_obj_de4(5, 0x6000, 1, -1, -1, -1, -1);
    obj_load_record(obj->cursor, 0, -1, NULL, 0);
    sprite_update_cd0(obj->cursor);
    if (obj->mode != 0xFF)
    {
        if (obj->page == PAUSE_PAGE_OVERVIEW)
        {
            obj->cursor->x = 0x18;
            obj->cursor->y = 0x46 - obj->rowCount * 8 + obj->row * 24;
            obj->cursor->priority.bits.prio0 = 1;
            obj->cursor->priority.bits.prio1 = 1;
            obj->cursor->priority.bits.prio2 = 1;
            obj->cursor->priority.bits.prio3 = 1;
        }
    }
    else
    {
        obj->cursor->x = 0x18;
        obj->cursor->y = 0x46 - obj->rowCount * 8 + obj->row * 24;
        obj->cursor->priority.bits.prio0 = 1;
        obj->cursor->priority.bits.prio1 = 1;
        obj->cursor->priority.bits.prio2 = 1;
        obj->cursor->priority.bits.prio3 = 1;
    }
    obj->cursor->depth = 0xEFFF;
    obj->cursor->oam.bits.affineSlot = 0;
    obj->cursor->gfx.bits.callAlways = 0;
    obj->cursor->gfx.bits.unpackNow = 0;

    obj->title = create_obj_de4(5, 0x6000, 1, -1, -1, -1, -1);
    if (obj->mode != 0xFF && obj->page != PAUSE_PAGE_OVERVIEW)
        obj_load_record(obj->title, obj->page + 1, -1, NULL, 0);
    else
        obj_load_record(obj->title, 1, -1, NULL, 0);
    sprite_update_cd0(obj->title);
    obj->title->x = 0x18;
    if (obj->mode != 0xFF && obj->page != PAUSE_PAGE_OVERVIEW)
    {
        obj->title->y = 0x10;
        obj->title->flags.bits.hold = 1;
    }
    else
    {
        obj->title->y = 0x46 - obj->rowCount * 8 + obj->row * 24;
    }
    obj->title->depth = 0xEFFF;
    obj->title->priority.bits.prio0 = 1;
    obj->title->priority.bits.prio1 = 1;
    obj->title->priority.bits.prio2 = 1;
    obj->title->priority.bits.prio3 = 1;
    obj->title->oam.bits.affineSlot = 0;
    obj->title->gfx.bits.callAlways = 0;
    obj->title->gfx.bits.unpackNow = 0;

    obj->badge = create_obj_de4(5, 0x6000, 1, -1, -1, -1, -1);
    obj_load_record(obj->badge, 6, -1, NULL, 0);
    obj->badge->x = 0x6C;
    obj->badge->y = 0x10;
    obj->badge->depth = 0xEFFF;
    obj->badge->priority.bits.prio0 = 0;
    obj->badge->priority.bits.prio1 = 0;
    obj->badge->priority.bits.prio2 = 0;
    obj->badge->priority.bits.prio3 = 0;
    obj->badge->oam.bits.affineSlot = 0;
    obj->badge->gfx.bits.callAlways = 0;
    obj->badge->gfx.bits.unpackNow = 0;
    obj->badge->flags.bits.mode = 2;

    if (test_flag(gSaveData->roomFlags, NULL, 0x225) && obj->mode == 0xFF && obj->mapForm != 0xFF)
    {
        find_or_alloc_obj_slots(7, 0x80B2, 0, 0, 0, &obj->slotMask, -1);
        for (i = 0; i < 2; i++)
        {
            obj->marks[i] = create_obj_de4(7, 0x80D8, 1, -1, -1, -1, -1);
            if ((read_var(0x1BC8) == 0x16 || read_var(0x1BC8) == 0x19) && i == 0)
                obj_load_record(obj->marks[i], 2, -1, NULL, 0);
            else
                obj_load_record(obj->marks[i], i, -1, NULL, 0);
            if (read_var(0x1BC8) == 0x16 && i == 0)
            {
                obj->marks[i]->x = gLayoutTable[21].x;
                obj->marks[i]->y = gLayoutTable[21].y;
            }
            else if (read_var(0x1BC8) == 0x19 && i == 0)
            {
                obj->marks[i]->x = gLayoutTable[25].x;
                obj->marks[i]->y = gLayoutTable[25].y;
            }
            else
            {
                if (obj->area[0] == obj->area[1])
                {
                    struct Sprite *mark = obj->marks[i];
                    s32 x = gLayoutTable[obj->area[i]].x + (i != 0 ? -5 : 6);

                    mark->x = x;
                }
                else
                {
                    obj->marks[i]->x = gLayoutTable[obj->area[i]].x;
                }
                obj->marks[i]->y = gLayoutTable[obj->area[i]].y;
            }
            if (i == room->leader)
                obj->marks[i]->depth = 0xDFFF;
            else
                obj->marks[i]->depth = 0xEFFF;
            obj->marks[i]->priority.bits.prio0 = 0;
            obj->marks[i]->priority.bits.prio1 = 0;
            obj->marks[i]->priority.bits.prio2 = 0;
            obj->marks[i]->priority.bits.prio3 = 0;
            obj->marks[i]->oam.bits.affineSlot = 0;
            obj->marks[i]->gfx.bits.callAlways = 0;
            obj->marks[i]->gfx.bits.unpackNow = 0;
        }

        find_or_alloc_obj_slots(7, 0x80B4, 0, 0, 0, &obj->slotMask, -1);
        if ((read_var(0x1B9A) & 0x80) != 0)
        {
            u8 bit = 1;
            s32 j;

            for (j = 0; j < 4; j++, bit <<= 1)
            {
                s32 slot = j + 26;

                if ((read_var(0x1B9A) & bit) == 0)
                {
                    obj->keys[j] = create_obj_de4(7, 0x80DA, 1, -1, -1, -1, -1);
                    obj_load_record(obj->keys[j], j, -1, NULL, 0);
                    if (j == 0 && (read_var(0x1B9A) & 0x40))
                    {
                        obj->keys[j]->x = gLayoutTable[slot + 4].x;
                        obj->keys[j]->y = gLayoutTable[slot + 4].y;
                    }
                    else
                    {
                        obj->keys[j]->x = gLayoutTable[slot].x;
                        obj->keys[j]->y = gLayoutTable[slot].y;
                    }
                    obj->keys[j]->priority.bits.prio0 = 1;
                    obj->keys[j]->priority.bits.prio1 = 1;
                    obj->keys[j]->priority.bits.prio2 = 1;
                    obj->keys[j]->priority.bits.prio3 = 1;
                    obj->keys[j]->depth = 0xEFFF;
                    obj->keys[j]->oam.bits.affineSlot = 0;
                    obj->keys[j]->gfx.bits.callAlways = 0;
                    obj->keys[j]->gfx.bits.unpackNow = 0;
                }
            }
        }
        else if (read_var(0x1BC8) != 0 && read_var(0x1BC8) != 0x19)
        {
            obj->mark = create_obj_de4(7, 0x80DB, 1, -1, -1, -1, -1);
            obj_load_record(obj->mark, 0, -1, NULL, 0);
            obj->mark->x = gLayoutTable[read_var(0x1BC8)].x;
            obj->mark->y = gLayoutTable[read_var(0x1BC8)].y;
            obj->mark->priority.bits.prio0 = 1;
            obj->mark->priority.bits.prio1 = 1;
            obj->mark->priority.bits.prio2 = 1;
            obj->mark->priority.bits.prio3 = 1;
            obj->mark->depth = 0xEFFF;
            obj->mark->oam.bits.affineSlot = 0;
            obj->mark->gfx.bits.callAlways = 0;
            obj->mark->gfx.bits.unpackNow = 0;
        }

        if (read_var(0x1B9E) & 0x80)
        {
            u8 bit = 1;
            s32 j;

            find_or_alloc_obj_slots(7, 0x80B3, 0, 0, 0, &obj->slotMask, -1);
            for (j = 0; j < 7; j++, bit <<= 1)
            {
                s32 slot = j + 31;

                if ((read_var(0x1B9E) & bit) == 0)
                {
                    obj->beans[j] = create_obj_de4(7, 0x80D9, 1, -1, -1, -1, -1);
                    obj_load_record(obj->beans[j], j, -1, NULL, 0);
                    obj->beans[j]->x = gLayoutTable[slot].x;
                    obj->beans[j]->y = gLayoutTable[slot].y;
                    obj->beans[j]->priority.bits.prio0 = 1;
                    obj->beans[j]->priority.bits.prio1 = 1;
                    obj->beans[j]->priority.bits.prio2 = 1;
                    obj->beans[j]->priority.bits.prio3 = 1;
                    obj->beans[j]->depth = 0xEFFF;
                    obj->beans[j]->oam.bits.affineSlot = 0;
                    obj->beans[j]->gfx.bits.callAlways = 0;
                    obj->beans[j]->gfx.bits.unpackNow = 0;
                }
            }
        }
    }

    find_or_alloc_obj_slots(5, 0x6002, 0, 0, 0, &obj->slotMask, -1);
    if (!room->together && !room->switching)
    {
        if (!ROOM_LUIGI_LEADS(room))
            obj->bro = create_obj_de4(5, 0x6003, 1, -1, -1, -1, -1);
        else
            obj->bro = create_obj_de4(5, 0x6004, 1, -1, -1, -1, -1);
    }
    else
    {
        obj->bro = create_obj_de4(5, 0x6002, 1, -1, -1, -1, -1);
    }
    obj_load_record(obj->bro, 1, -1, NULL, 0);
    obj->bro->x = 0x28;
    obj->bro->y = 0x2E;
    obj->bro->depth = 0xEFFF;
    obj->bro->priority.bits.prio0 = 1;
    obj->bro->priority.bits.prio1 = 1;
    obj->bro->priority.bits.prio2 = 1;
    obj->bro->priority.bits.prio3 = 1;
    obj->bro->oam.bits.affineSlot = 0;
    obj->bro->gfx.bits.callAlways = 0;
    obj->bro->gfx.bits.unpackNow = 0;

    if (obj->itemCount[1] != 0)
    {
        obj->item = create_obj_de4(7, gSymbolTable[obj->symbols[obj->itemPick[obj->itemList]]].sprite, 1, -1,
                                   -1, -1, -1);
        obj_load_record(obj->item, gSymbolTable[obj->symbols[obj->itemPick[obj->itemList]]].record, -1, NULL,
                        0);
        obj->item->x = 0xC8;
        obj->item->y = 0x34;
        obj->item->depth = 0xEFFF;
        obj->item->priority.bits.prio0 = 1;
        obj->item->priority.bits.prio1 = 1;
        obj->item->priority.bits.prio2 = 1;
        obj->item->priority.bits.prio3 = 1;
        obj->item->oam.bits.affineSlot = 0;
        obj->item->gfx.bits.callAlways = 0;
        obj->item->gfx.bits.unpackNow = 0;
    }

    for (k = 0; k < 2; k++)
    {
        if (gPartySpriteRecs[k].spriteId == 0 || (!room->together && !room->switching && room->leader != k))
        {
            find_or_alloc_obj_slots(5, 0x6002, 0, 0, 0, &obj->slotMask, -1);
            obj->bros[k] = create_obj_de4(5, 0x6006, 1, -1, -1, -1, -1);
            obj_load_record(obj->bros[k], k, -1, NULL, 0);
            sprite_update_cd0(obj->bros[k]);
            obj->bros[k]->x = 0xCC - k * 0x60;
            obj->bros[k]->y = 0x50;
            obj->bros[k]->depth = 0xEFFF;
            obj->bros[k]->priority.bits.prio0 = 3;
            obj->bros[k]->priority.bits.prio1 = 3;
            obj->bros[k]->priority.bits.prio2 = 3;
            obj->bros[k]->priority.bits.prio3 = 3;
            obj->bros[k]->oam.bits.affineSlot = 0;
            obj->bros[k]->gfx.bits.callAlways = 0;
            obj->bros[k]->gfx.bits.unpackNow = 0;
        }
        else
        {
            find_or_alloc_obj_slots(0, rom_table_ptr(0, gPartySpriteRecs[k].spriteId)->paletteId, 0, 0, 0,
                                    &obj->slotMask, -1);
            obj->bros[k] = create_obj_de4(0, gPartySpriteRecs[k].spriteId, 1, -1, -1, -1, -1);
            obj_load_record(obj->bros[k], gPartySpriteRecs[k].record, -1, NULL, 0);
            obj_load_record(obj->bros[k], gPartySpriteRecs[k].record, gPartySpriteRecs[k].frame, NULL, 0);
            sprite_update_cd0(obj->bros[k]);
            obj->bros[k]->x = 0xCC - k * 0x60;
            obj->bros[k]->y = 0x50;
            obj->bros[k]->depth = 0xEFFF;
            obj->bros[k]->priority.bits.prio0 = 3;
            obj->bros[k]->priority.bits.prio1 = 3;
            obj->bros[k]->priority.bits.prio2 = 3;
            obj->bros[k]->priority.bits.prio3 = 3;
            obj->bros[k]->oam.bits.affineSlot = 0;
            obj->bros[k]->gfx.bits.callAlways = 0;
            obj->bros[k]->gfx.bits.unpackNow = 0;
            obj->bros[k]->flags.bits.hold = 1;
            obj->bros[k]->flags.bits.mode = 1;
        }
    }

    obj->pageTitle = create_obj_de4(5, 0x6001, 1, -1, -1, -1, -1);
    obj_load_record(obj->pageTitle, 0, -1, NULL, 0);
    sprite_update_cd0(obj->pageTitle);
    obj->pageTitle->x = 0x78;
    obj->pageTitle->y = 0x20;
    obj->pageTitle->depth = 0xEFFF;
    obj->pageTitle->priority.bits.prio0 = 0;
    obj->pageTitle->priority.bits.prio1 = 0;
    obj->pageTitle->priority.bits.prio2 = 0;
    obj->pageTitle->priority.bits.prio3 = 0;
    obj->pageTitle->oam.bits.affineSlot = 0;
    obj->pageTitle->gfx.bits.callAlways = 0;
    obj->pageTitle->gfx.bits.unpackNow = 0;
    obj->pageTitle->flags.bits.mode = 1;
    obj->pageTitle->flags.bits.hold = 1;
    update_obj_list();
    obj_list_pass_0a8c();
    SORT_OAM_NODES();
}
