/* agbcc: -fno-builtin */
/* Shop screen: sell and buy lists, amount choice, gear shop cursor, sprites and item panel. */

#include <string.h>
#include "global.h"
#include "struct/shop_menu.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/text_obj.h"
#include "struct/party.h"
#include "struct/gear_row.h"
#include "struct/sys.h"
#include "struct/palette_fader.h"
#include "struct/task.h"
#include "struct/bro_stats.h"
#include "system/link_window.h"
#include "system/ram_routines.h"
#include "gfx/sprite_parts.h"
#include "menu/char_menu.h"
#include "menu/menu_objects.h"
#include "menu/shop.h"
#include "scene/obj_blocks.h"
#include "scene/scene_obj.h"
#include "scene/script_owner.h"
#include "scene/sprite_nodes.h"
#include "system/save_game.h"
#include "text/text_window.h"
#include "menu/menu_screen.h"
#include "system/agb_main.h"
#include "agb/libagbsyscall.h"
#include "struct/item_entry.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "struct/sprite.h"

#define KEYS_ALL 0x3FF /* all 10 GBA buttons */

/* gMenuStageTables: per stage, the list of its entries (an entry < 0 marks a stage). */
struct MenuStageTables
{
    const s16 *list[4];
};

extern const u8 gScreenCallbacks[];
extern const u8 gScreenTagTask[];
extern const u8 gScreenTagMenu[];
extern const u8 gScreenTagAnim[];

/* Constructor of a menu screen task: inserts it, blanks the display, saves the key input settings
 * (enabled keys, repeat delay and rate) and switches to all keys with repeat 10/8, stores what
 * the menu is for, and creates its sub-task, menu object and animation record (both children point
 * back at the screen). menu_screen_destroy is its destructor. */
struct ShopMenu *menu_screen_init(struct ShopMenu *obj, u32 prio, const void *tag, u32 buying, u32 shop,
                                  s32 neg)
{
    struct Task *subTask;
    struct PaletteFader *menuBlock;

    task_insert(&obj->task, prio, tag);
    obj->task.vtable = gScreenCallbacks;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    obj->keySettings = &gSys.keys[1];
    obj->savedKeyMask = gSys.keyMask;
    gSys.keyMask = KEYS_ALL;
    obj->savedKeyDelay = obj->keySettings->delay;
    obj->savedKeyInterval = obj->keySettings->interval;
    obj->keySettings->delay = 10;
    obj->keySettings->interval = 8;
    obj->buying = buying;
    obj->shop = shop;
    subTask = heap_alloc2(0x1C, 0, gScreenTagTask, 1);
    task_insert(subTask, 8, gScreenTagTask);
    subTask->vtable = gSubCallbacks;
    obj->child = subTask;
    menuBlock = heap_alloc2(0x5C, 0, gScreenTagMenu, 1);
    obj->fader = menu_obj_init(menuBlock, 8, gScreenTagMenu, 8);
    obj->spline = clear_anim_record(heap_alloc2(0x10, 0, gScreenTagAnim, 1));
    obj->child->parent = &obj->task;
    obj->fader->task.parent = &obj->task;
    return obj;
}

/* Tears down a screen made by menu_screen_init: clears the display, window and blend shadow
   registers (EWRAM 0x02000000 mirrors the I/O registers), cancels the DMA to 0x0600D000, runs the
   pending object callbacks, destroys the owner and frees the screen's buffers (which ones depends
   on buying and shop), its anim record, menu object and sub-task, then removes the
   screen task itself with `mode`. */
void menu_screen_destroy(struct ShopMenu *obj, u32 mode)
{
    void *last;

    obj->task.vtable = gScreenCallbacks;
    REG_BUF_DISPCNT = 0; /* DISPCNT */
    REG_BUF_WININ = 0; /* WININ */
    REG_BUF_WINOUT = 0; /* WINOUT */
    REG_BUF_BLDCNT = 0; /* BLDCNT */
    dma_cancel_request(0x0600D000);
    run_pending_obj_callbacks();
    if (obj->script != NULL)
    {
        owner_destroy(obj->script, 3);
    }
    if (obj->textMap != NULL)
    {
        heap_free_a(obj->textMap);
    }
    if (obj->buying == 0)
    {
        if (obj->prices != NULL)
        {
            heap_free_a(obj->prices);
        }
        if (obj->ids != NULL)
        {
            heap_free_a(obj->ids);
        }
        last = obj->entries;
        if (last != NULL)
        {
            heap_free_a(last);
        }
    }
    else if (obj->shop & 1)
    {
        if (obj->gearPrices != NULL)
        {
            heap_free_a(obj->gearPrices);
        }
        if (obj->gearCPrices != NULL)
        {
            heap_free_a(obj->gearCPrices);
        }
        if (obj->gear != NULL)
        {
            heap_free_a(obj->gear);
        }
        last = obj->gearC;
        if (last != NULL)
        {
            heap_free_a(last);
        }
    }
    else
    {
        if (obj->prices != NULL)
        {
            heap_free_a(obj->prices);
        }
        last = obj->entries;
        if (last != NULL)
        {
            heap_free_a(last);
        }
    }
    heap_free_b(obj->spline);
    obj->spline = NULL;
    if (obj->fader != NULL)
    {
        menu_obj_free(obj->fader, 3);
    }
    obj->fader = NULL;
    if (obj->child != NULL)
    {
        task_remove(obj->child, 3);
    }
    obj->child = NULL;
    task_remove(&obj->task, mode);
}

extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern const u8 gMenuListBlockATag[];
extern const u8 gMenuListBlockBTag[];
extern const u8 gMenuListBlockCTag[];
extern const u8 gMenuListAFlagsTag[];
extern const u8 gMenuListAValuesTag[];
extern const u8 gMenuListBFlagsTag[];
extern const u8 gMenuListCFlagsTag[];
extern const u8 gMenuListBValuesTag[];
extern const u8 gMenuListCValuesTag[];
extern const u8 gMenuTilesTag[];
extern const u8 gTagRawBlock[];
extern const u8 gMenuOwnerTag[];
extern const struct MenuStageTables gMenuStageTables;
extern const u8 gMenuRowIds[];
extern const u8 gMenuListCounts[];

void menu_screen_state_step(struct ShopMenu *obj)
{
    switch (obj->task.state)
    {
    case 0:
    {
        s32 stop;
        s32 last;
        s32 k;
        s32 j;
        struct MenuStageTables tables;

        gSys.palMask = 0;
        obj->redraw = 0;
        obj->redrawStep = 0;
        if (obj->buying == 0)
            obj->greeting = 0;
        else
            obj->greeting = 1;
        obj->gearList = 0;
        obj->gearMap = 0;
        obj->count = 0;
        obj->gearCCount = 0;
        obj->gearCount = 0;
        obj->pick = 0;
        obj->row = 0;
        obj->price = 0;
        obj->amount = 1;
        if (test_flag(gSaveData->roomFlags, NULL, 0x237 + obj->shop))
        {
            obj->newGoods = 1;
            set_flag(gSaveData->roomFlags, NULL, 0x237 + obj->shop, 0);
        }
        else
        {
            obj->newGoods = 0;
        }
        obj->index = 0;
        obj->kind = 3;
        obj->value = 0;
        if (obj->buying == 0)
        {
            obj->entries = heap_alloc(0x100, 1, gMenuListBlockATag, 1);
            obj->ids = heap_alloc(0x200, 1, gMenuListBlockBTag, 1);
            obj->prices = heap_alloc(0x200, 1, gMenuListBlockCTag, 1);
            menu_list_build(obj);
            menu_cursor_update(obj);
        }
        else
        {
            stop = -1;
            last = stop;
            tables = gMenuStageTables;
            for (k = 5; k > 0; k--)
            {
                if (test_flag(gSaveData->roomFlags, NULL, 0x227 + k))
                {
                    if (k == 5)
                        stop = -100;
                    else
                        stop = -(k + 1);
                    break;
                }
            }
            for (j = 0; tables.list[obj->shop][j] != stop;)
            {
                if (tables.list[obj->shop][j] > -1)
                {
                    obj->count++;
                    if (obj->shop & 1)
                    {
                        if ((tables.list[obj->shop][j] >> 7) == 1)
                            obj->gearCCount++;
                        else
                            obj->gearCount++;
                    }
                }
                else
                {
                    last = tables.list[obj->shop][j];
                }
                j++;
                if (tables.list[obj->shop][j] < stop)
                    break;
            }
            if (obj->shop & 1)
            {
                s32 nC = 0;
                s32 nB = 0;
                s32 mark = 0;

                obj->gearC = heap_alloc(obj->count, 1, gMenuListBFlagsTag, 1);
                obj->gear = heap_alloc(obj->count, 1, gMenuListCFlagsTag, 1);
                obj->gearCPrices = heap_alloc(obj->count * 2, 1, gMenuListBValuesTag, 1);
                obj->gearPrices = heap_alloc(obj->count * 2, 1, gMenuListCValuesTag, 1);
                for (j = 0; tables.list[obj->shop][j] != stop; j++)
                {
                    if (tables.list[obj->shop][j] > -1)
                    {
                        if ((tables.list[obj->shop][j] >> 7) == 1)
                        {
                            obj->gearC[nC] = tables.list[obj->shop][j] & 0x7F;
                            obj->gearCPrices[nC] = menu_item_value(obj, gRowTableC[obj->gearC[nC]].price4,
                                                                   gRowTableC[obj->gearC[nC]].indexE, 3, 0);
                            if (mark)
                                obj->gearC[nC] |= 0x80;
                            nC++;
                        }
                        else
                        {
                            obj->gear[nB] = tables.list[obj->shop][j] & 0x7F;
                            obj->gearPrices[nB] = menu_item_value(obj, gRowTable[obj->gear[nB]].price4,
                                                                  gRowTable[obj->gear[nB]].indexE,
                                                                  gRowTable[obj->gear[nB]].wearers11, 0);
                            if (mark)
                                obj->gear[nB] |= 0x80;
                            nB++;
                        }
                    }
                    else
                    {
                        if (tables.list[obj->shop][j] < stop)
                            break;
                        if (stop != -1 && tables.list[obj->shop][j] == last && obj->newGoods)
                            mark = 1;
                    }
                }
            }
            else
            {
                s32 n = 0;
                s32 mark = 0;

                obj->entries = heap_alloc(obj->count, 1, gMenuListAFlagsTag, 1);
                obj->prices = heap_alloc(obj->count * 2, 1, gMenuListAValuesTag, 1);
                for (j = 0; tables.list[obj->shop][j] != stop; j++)
                {
                    if (tables.list[obj->shop][j] > -1)
                    {
                        obj->entries[n] = tables.list[obj->shop][j] & 0x7F;
                        obj->prices[n] = menu_item_value(obj, gItemTable[obj->entries[n]].amountA,
                                                         gItemTable[obj->entries[n]].index3, 3, 0);
                        if (mark)
                            obj->entries[n] |= 0x80;
                        n++;
                    }
                    else
                    {
                        if (tables.list[obj->shop][j] < stop)
                            break;
                        if (stop != -1 && tables.list[obj->shop][j] == last && obj->newGoods)
                            mark = 1;
                    }
                }
                obj->value =
                    menu_item_value(obj, 0, gItemTable[obj->entries[obj->pick & 0x7F] & 0x7F].index3, 3, 0);
            }
        }
        obj->broPick = 0;
        obj->textMap = heap_alloc(0x800, 1, gMenuTilesTag, 1);
        dma_copy_or_queue(obj->textMap, (void *)0x0600D000, 0x800, 0x20, 1);
        obj->task.state = 1;
        break;
    }
    case 1:
        gUnpackTailRoutine = NULL;
        gSys.palMask = 0;
        obj->packed = (const void *)rom_table_entry(0, NULL);
        obj->gfxSize = read_varlen_plus1(obj->packed);
        obj->work = heap_alloc_raw(1, obj->gfxSize, gTagRawBlock);
        gRamDecompressRoutine(obj->packed, obj->work);
        obj->packed = (const void *)rom_table_entry(gSys.lang + 1, NULL);
        unpack_to_block(obj->packed, obj->work + 0x1400, 0);
        obj->task.state = 2;
        break;
    case 2:
        cpu_set(obj->work, (void *)0x06010400, (obj->gfxSize / 4 & 0x1FFFFF) | 0x04000000);
        heap_free(obj->work);
        obj->task.state = 3;
        break;
    case 3:
        init_obj_09a8(obj->gfxSize + 0x400, 0, 0, 0);
        obj->task.state = 4;
        break;
    case 4:
        menu_sprites_init(obj);
        obj->task.state = 5;
        break;
    case 5:
        obj->script = owner_create(heap_alloc2(0x2C, 0, gMenuOwnerTag, 0), 7, (u8 *)gMenuOwnerTag);
        obj->script->task.parent = &obj->task;
        MEM_FILL(0, (void *)0x06008000, 0x4000);
        obj->textHeap =
            owner_init_entry(obj->script, 0, 0xF, 0x06008000, 0x4B00, obj->textMap, 0, 0x7000, 0xF, 1);
        obj->redraw = 3;
        menu_redraw_step(obj);
        obj->task.state = 6;
        break;
    case 6:
        obj->vramEnd = 0;
        obj->packed = (const void *)rom_table_entry(0x31, NULL);
        obj->mapSize = read_varlen_plus1(obj->packed);
        obj->work = heap_alloc_raw(1, obj->mapSize, gTagRawBlock);
        gRamDecompressRoutine(obj->packed, obj->work);
        obj->task.state = 7;
        break;
    case 7:
        cpu_set(obj->work, (void *)(obj->vramEnd + 0x06000000), (obj->mapSize / 4 & 0x1FFFFF) | 0x04000000);
        heap_free(obj->work);
        obj->vramEnd += obj->mapSize;
        if (MOD(obj->vramEnd, 0x800) != 0)
            obj->vramEnd = DIV(obj->vramEnd, 0x800) * 0x800 + 0x800;
        obj->task.state = 8;
        break;
    case 8:
    {
        s32 i;

        {
            u8 ids[9];

            memcpy(ids, gMenuRowIds + 1, 9);
            for (i = 0; i < 9; i++)
            {
                obj->packed = (const void *)rom_table_entry(ids[i], NULL);
                obj->bgBase[i] = obj->vramEnd;
                MEM_FILL(0, (void *)(obj->vramEnd + 0x06000000), 0x800);
                obj->mapSize = unpack_to_block(obj->packed, (void *)(obj->vramEnd + 0x06000000), 0);
                obj->vramEnd += obj->mapSize;
                if (MOD(obj->vramEnd, 0x800) != 0)
                    obj->vramEnd = DIV(obj->vramEnd, 0x800) * 0x800 + 0x800;
            }
            obj->task.state = 9;
        }
        break;
    }
    case 9:
    {
        s32 len;

        if (gSys.gbPlayer == 0)
            obj->packed = (const void *)rom_table_entry(0x32, &len);
        else
            obj->packed = (const void *)rom_table_entry(0x33, &len);
        cpu_set(obj->packed, (void *)0x02000080, (len / 4 & 0x1FFFFF) | 0x04000000);
        gSys.bgPalDirty = 0xFFFF;
        REG_BUF_BG0VOFS = gBg1HOfsShadow = 0;
        REG_BUF_BG1VOFS = gBg2HOfsShadow = 0;
        REG_BUF_BG2VOFS = gBg3HOfsShadow = 0;
        gBg3VOfsShadow = gBg3VOfsShadow = 0;
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(26);
        REG_BUF_BG3CNT = ((obj->bgBase[0] >> 11) & 0x1F) << 8 | 2;
        if (obj->buying == 0)
        {
            REG_BUF_BG2CNT = ((obj->bgBase[8] >> 11) & 0x1F) << 8 | 2;
            obj->dispcnt = 0x1D40;
        }
        else if (obj->shop & 1)
        {
            REG_BUF_BG2CNT = ((obj->bgBase[2] >> 11) & 0x1F) << 8 | 2;
            REG_BUF_BG1CNT = ((obj->bgBase[6] >> 11) & 0x1F) << 8 | 2;
            obj->dispcnt = 0x1F40;
        }
        else
        {
            gBg2CntShadow = ((obj->bgBase[1] >> 11) & 0x1F) << 8 | 2;
            obj->dispcnt = 0x1D40;
        }
        REG_BUF_DISPCNT = obj->dispcnt;
        obj->task.state = 10;
        break;
    }
    case 10:
        if (gUnpackQueueCount != 0)
            break;
        gUnpackTailRoutine = decompress_routine_tail;
        obj->redraw = 1;
        obj->task.state = 11;
        break;
    case 11:
        menu_sub_reset_fade(obj);
        obj->task.state = 12;
        break;
    case 12:
        if (menu_sub_is_running(obj) != 0)
            break;
        if (obj->buying == 0)
            obj->task.state = 13;
        else if (obj->shop & 1)
            obj->task.state = 15;
        else
            obj->task.state = 14;
        break;
    case 13:
    {
        u8 result = menu_list_input(obj);

        if (result == 1)
            break;
        if (result == 2)
            obj->task.state = 0x10;
        break;
    }
    case 14:
    {
        u8 result = 0;

        if (obj->handState == 1)
        {
            if (poll_spline_path(obj->spline, &obj->handX, &obj->handY) == 0)
            {
                obj_load_record(obj->hand, 6, -1, NULL, 0);
                sprite_update_cd0(obj->hand);
                obj->hand->flags.bits.mode = 2;
                obj->redraw = 1;
                obj->handState = 2;
                if (gParty->items[obj->entries[obj->pick & 0x7F] & 0x7F] == 0xFF)
                    gParty->items[obj->entries[obj->pick & 0x7F] & 0x7F] = obj->amount;
                else
                    gParty->items[obj->entries[obj->pick & 0x7F] & 0x7F] += obj->amount;
                gParty->coins -= obj->price * obj->amount;
                obj->pick &= 0x7F;
                obj->amount = 1;
                set_slot_value(0x67, -1);
            }
        }
        else if (obj->handState == 2)
        {
            if (obj->hand->flags.bits.animDone)
            {
                obj->handState = 0;
                sprite_update_cd0(obj->cursor);
                obj->cursor->x = 0x24;
                obj->cursor->y = obj->row * 11 + 0x1C;
            }
        }
        else
        {
            result = menu_amount_input(obj);
        }
        if (result == 1)
            break;
        if (result == 2)
            obj->task.state = 0x10;
        break;
    }
    case 15:
    {
        u8 result = 0;

        if (obj->handState == 1)
        {
            if (poll_spline_path(obj->spline, &obj->handX, &obj->handY) == 0)
            {
                u8 counts[2];
                u8 *owned[2];
                u8 *slots[2];
                u8 *p;
                s32 k;

                memcpy(counts, gMenuListCounts, 2);
                owned[0] = gParty->gearCount;
                owned[1] = gParty->gearCCount;
                slots[0] = gParty->gearOrder;
                slots[1] = gParty->gearCOrder;
                obj_load_record(obj->hand, 6, -1, NULL, 0);
                sprite_update_cd0(obj->hand);
                if (obj->bro != 0xFF)
                {
                    obj->hand->x = 0x14;
                    obj->hand->y = 0x4C;
                }
                else
                {
                    obj->hand->x = 0xC0;
                    obj->hand->y = 0x2C;
                }
                obj->hand->flags.bits.mode = 2;
                obj->redraw = 1;
                obj->redrawStep = 1;
                obj->handState = 2;
                p = owned[obj->gearList & 0x7F] + (obj->entries[obj->pick & 0x7F] & 0x7F);
                if (*p == 0xFF)
                {
                    *p = 1;
                    for (k = 0; k < counts[obj->gearList & 0x7F]; k++)
                    {
                        if (slots[obj->gearList & 0x7F][k] == 0xFF)
                        {
                            slots[obj->gearList & 0x7F][k] = obj->entries[obj->pick & 0x7F] & 0x7F;
                            break;
                        }
                    }
                }
                else
                {
                    *p += 1;
                }
                gParty->coins -= obj->prices[obj->pick & 0x7F];
                if (obj->bro != 0xFF)
                {
                    char_menu_cell(obj->gearList & 0x7F, obj->entries[obj->pick & 0x7F] & 0x7F, obj->bro, 0);
                    obj->entries[obj->pick & 0x7F] &= 0x7F;
                }
                set_slot_value(0x67, -1);
            }
        }
        else if (obj->handState == 2)
        {
            if (obj->hand->flags.bits.animDone)
            {
                obj->broPick = 0;
                obj->pick &= 0x7F;
                gBg1CntShadow = (obj->bgBase[obj->gearMap + 4] >> 11) << 8 | 2;
                obj->handState = 0;
                sprite_update_cd0(obj->cursor);
                obj->cursor->x = 0x24;
                obj->cursor->y = obj->row * 11 + 0xC;
                obj->redraw = 1;
                obj->redrawStep = 1;
            }
        }
        else
        {
            result = menu_entry_cursor_step_0812D0FC(obj);
        }
        if (result == 1)
            break;
        if (result == 2)
            obj->task.state = 0x10;
        break;
    }
    case 0x10:
        menu_sub_fade_out(obj);
        obj->task.state = 0x11;
        break;
    case 0x11:
    {
        u8 busy = menu_sub_is_running(obj);

        if (busy == 0)
        {
            *(u16 *)gBgPaletteShadow = 0;
            gSys.bgPalDirty = 1;
            gSys.keyMask = obj->savedKeyMask;
            obj->keySettings->delay = obj->savedKeyDelay;
            obj->keySettings->interval = obj->savedKeyInterval;
            if (obj != NULL)
                menu_screen_destroy(obj, 3);
            set_flags_2_3(obj->task.parent);
        }
        break;
    }
    }
}

/* A sprite of the menu screen (create_obj_de4): the cursor and the hand. */
/* The screen that owns a menu (MenuObj.parent14). */
u16 *draw_sprite(u16 *oam, s16 x, s16 y, u8 mode, u8 shape, u8 size, u16 tile, u8 prio, u8 palette, u8 flipH,
                 u8 flipV);
u16 *draw_decimal_sprites(u8 flags, u32 value, u16 *oam, s16 x, u16 y, u8 width, s8 palette, s8 spacing);
u16 *draw_party_stats(u16 *oam, u8 bro, u8 prevGear, u8 gear, u8 force);
u16 *draw_party_stats_2(u16 *oam, u8 bro, u8 prevGear, u8 gear, u8 force);

/* The shop's sell list: items, then gRowTable rows, then gRowTableC rows. Without the amount
 * cursor (bit 7 of pick), A starts it with the amount carried as the most (worn gear left
 * out), B leaves the list (returns 2), Up and Down move the cursor. With the amount cursor, A
 * sells: the coins go up by amount * price (at most 9999) and an entry with none left to sell is
 * taken out of the list (returns 2 when the list is empty); B ends the amount cursor, Up and Down
 * change the amount between 1 and amountMax. Returns 0 otherwise. */
u8 menu_list_input(struct ShopMenu *obj)
{
    struct KeyRecord *keys;
    u16 up;

    if (obj->pick & 0x80)
    {
        struct KeyRecord *input;

        if (obj->keySettings->pressed & A_BUTTON)
        {
            u16 *lists[3];
            s32 total;
            s32 list;
            s32 i;

            total = obj->count;
            list = 0;
            if ((obj->pick & 0x7F) < obj->itemCount)
            {
                gParty->items[obj->entries[obj->pick & 0x7F]] -= obj->amount;
                if (gParty->items[obj->entries[obj->pick & 0x7F]] == 0)
                    list = 1;
            }
            else if (obj->itemCount <= (obj->pick & 0x7F) &&
                     (obj->pick & 0x7F) < obj->itemCount + obj->gearCount && obj->gearCount != 0)
            {
                gParty->gearCount[obj->entries[obj->pick & 0x7F]] -= obj->amount;
                if (gParty->gearCount[obj->entries[obj->pick & 0x7F]] == 0 ||
                    (gParty->gearCount[obj->entries[obj->pick & 0x7F]] == 2 &&
                     gParty->bros[0].gear[1] == obj->entries[obj->pick & 0x7F] &&
                     gParty->bros[0].gear[1] == gParty->bros[1].gear[1]) ||
                    (gParty->gearCount[obj->entries[obj->pick & 0x7F]] == 1 &&
                     (gParty->bros[0].gear[1] == obj->entries[obj->pick & 0x7F] ||
                      gParty->bros[1].gear[1] == obj->entries[obj->pick & 0x7F])))
                    list = 2;
            }
            else if (obj->itemCount + obj->gearCount <= (obj->pick & 0x7F) &&
                     (obj->pick & 0x7F) < obj->count && obj->gearCCount != 0)
            {
                gParty->gearCCount[obj->entries[obj->pick & 0x7F]] -= obj->amount;
                if (gParty->gearCCount[obj->entries[obj->pick & 0x7F]] == 0 ||
                    (gParty->gearCCount[obj->entries[obj->pick & 0x7F]] == 2 &&
                     gParty->bros[0].gear[0] == obj->entries[obj->pick & 0x7F] &&
                     gParty->bros[0].gear[0] == gParty->bros[1].gear[0]) ||
                    (gParty->gearCCount[obj->entries[obj->pick & 0x7F]] == 1 &&
                     (gParty->bros[0].gear[0] == obj->entries[obj->pick & 0x7F] ||
                      gParty->bros[1].gear[0] == obj->entries[obj->pick & 0x7F])))
                    list = 3;
            }
            gParty->coins += obj->price * obj->amount;
            if (gParty->coins > 9999)
                gParty->coins = 9999;
            obj->price = 0;
            set_slot_value(0x67, -1);
            if (list != 0)
            {
                lists[0] = &obj->itemCount;
                lists[1] = &obj->gearCount;
                lists[2] = &obj->gearCCount;
                for (i = obj->pick & 0x7F; i < obj->count - 1; i++)
                {
                    obj->entries[i] = obj->entries[i + 1];
                    obj->ids[i] = obj->ids[i + 1];
                    obj->prices[i] = obj->prices[i + 1];
                }
                obj->entries[obj->count - 1] = 0xFF;
                obj->ids[obj->count - 1] = 0xFFFF;
                obj->prices[obj->count - 1] = 0xFFFF;
                (*lists[list - 1])--;
                obj->count--;
            }
            if (obj->count == 0)
            {
                obj_release_slots(obj->cursor);
                return 2;
            }
            if (total == 7 && obj->count == 6)
            {
                obj->pick = 0;
                obj->row = 0;
            }
            else
            {
                obj->pick &= 0x7F;
                if (obj->count - 1 < obj->pick)
                {
                    obj->pick = obj->count - 1;
                    if (obj->count - 1 <= 5 && obj->pick < obj->row)
                        obj->row = obj->pick;
                }
            }
            obj->amount = 1;
            obj->cursor->x = 0x24;
            obj->cursor->y = obj->row * 11 + 0x1C;
            obj->redraw = 1;
            obj->redrawStep = 1;
        }
        input = obj->keySettings;
        if (input->pressed & B_BUTTON)
        {
            obj->pick &= 0x7F;
            obj->amount = 1;
            obj->cursor->x = 0x24;
            obj->cursor->y = obj->row * 11 + 0x1C;
            obj->redraw = 1;
            obj->redrawStep = 1;
            set_slot_value(0x61, -1);
            return 0;
        }
        if (input->fired & DPAD_UP)
        {
            if (++obj->amount > obj->amountMax)
                obj->amount = 1;
        }
        else if (input->fired & DPAD_DOWN)
        {
            if (--obj->amount == 0)
                obj->amount = obj->amountMax;
        }
        else
        {
            return 0;
        }
        set_slot_value(0x5F, -1);
        return 0;
    }

    keys = obj->keySettings;
    if (keys->pressed & B_BUTTON)
    {
        set_slot_value(0x61, -1);
        return 2;
    }
    if (keys->pressed & A_BUTTON)
    {
        obj->amount = 1;
        if (obj->pick < obj->itemCount)
        {
            obj->amountMax = gParty->items[obj->entries[obj->pick]];
            obj->price = obj->prices[obj->pick];
        }
        else if (obj->itemCount <= obj->pick && obj->pick < obj->itemCount + obj->gearCount &&
                 obj->gearCount != 0)
        {
            obj->amountMax = gParty->gearCount[obj->entries[obj->pick]];
            if (gParty->bros[0].gear[1] == obj->entries[obj->pick])
                obj->amountMax--;
            if (gParty->bros[1].gear[1] == obj->entries[obj->pick])
                obj->amountMax--;
            obj->price = obj->prices[obj->pick];
        }
        else if (obj->itemCount + obj->gearCount <= obj->pick && obj->pick < obj->count &&
                 obj->gearCCount != 0)
        {
            obj->amountMax = gParty->gearCCount[obj->entries[obj->pick]];
            if (gParty->bros[0].gear[0] == obj->entries[obj->pick])
                obj->amountMax--;
            if (gParty->bros[1].gear[0] == obj->entries[obj->pick])
                obj->amountMax--;
            obj->price = obj->prices[obj->pick];
        }
        obj->pick |= 0x80;
        obj->cursor->x = 0xA4;
        obj->cursor->y = 0x72;
        obj->greeting = 0;
        obj->redraw = 1;
        obj->redrawStep = 1;
        set_slot_value(0x60, -1);
        return 0;
    }
    up = keys->fired & DPAD_UP;
    if (up)
    {
        if (obj->pick == 0)
            obj->pick = obj->count - 1;
        else
            obj->pick--;
        if (obj->count <= 6 && obj->pick == obj->count - 1)
            obj->row = obj->count - 1;
        else if (obj->row != 0)
            obj->row--;
    }
    else if (keys->fired & DPAD_DOWN)
    {
        if (obj->pick == obj->count - 1)
            obj->pick = 0;
        else
            obj->pick++;
        if (obj->count <= 6 && obj->pick == 0)
            obj->row = 0;
        else if (obj->row != 5)
            obj->row++;
    }
    else
    {
        return 0;
    }
    obj->cursor->y = obj->row * 11 + 0x1C;
    set_slot_value(0x5F, -1);
    menu_cursor_update(obj);
    obj->redraw = 1;
    obj->redrawStep = 1;
    return 0;
}

/* Choosing how many of a shop entry to buy. Without the amount cursor (bit 7 of pick), A
 * starts it when the entry can be bought (the most is the coins divided by the price, at most 99
 * in all with the ones already owned), B leaves the list (returns 2), Up and Down move the
 * cursor. With the amount cursor, A starts the hand's path from the entry's row to the bag, B
 * ends the amount cursor, Up and Down change the amount between 1 and amountMax. Returns 0
 * otherwise. */
u8 menu_amount_input(struct ShopMenu *obj)
{
    struct KeyRecord *keys;
    u16 up;

    if (obj->pick & 0x80)
    {
        struct KeyRecord *input;

        if (obj->keySettings->pressed & A_BUTTON)
        {
            obj->handState = 1;
            obj->handPath[0][0] = 0x1C;
            obj->handPath[0][1] = obj->row * 11 + 0x18;
            obj->handPath[2][0] = 0xC0;
            obj->handPath[2][1] = 0x2C;
            obj->handPath[1][0] = 0xC0;
            obj->handPath[1][1] = obj->row * 11 + 0x18;
            init_anim_record(obj->spline, obj->handPath[0], 3, 0xA00);
            obj->handX = 0x1C00;
            obj->handY = (obj->row * 11 + 0x18) << 8;
            set_slot_value(0x60, -1);
            obj_release_slots(obj->cursor);
        }
        input = obj->keySettings;
        if (input->pressed & B_BUTTON)
        {
            obj->pick &= 0x7F;
            obj->amount = 1;
            obj->cursor->x = 0x24;
            obj->cursor->y = obj->row * 11 + 0x1C;
            obj->redraw = 1;
            obj->redrawStep = 1;
            set_slot_value(0x61, -1);
            return 0;
        }
        if (input->fired & DPAD_UP)
        {
            if (++obj->amount > obj->amountMax)
                obj->amount = 1;
        }
        else if (input->fired & DPAD_DOWN)
        {
            if (--obj->amount == 0)
                obj->amount = obj->amountMax;
        }
        else
        {
            return 0;
        }
        set_slot_value(0x5F, -1);
        return 0;
    }

    keys = obj->keySettings;
    if (keys->pressed & B_BUTTON)
    {
        set_slot_value(0x61, -1);
        return 2;
    }
    if (keys->pressed & A_BUTTON)
    {
        u16 price = obj->prices[obj->pick];
        u16 most = UDIV(gParty->coins, price);
        struct Party *party = gParty;
        u8 owned;

        if (party->items[obj->entries[obj->pick & 0x7F] & 0x7F] != 99 && price <= party->coins)
        {
            obj->amount = 1;
            if (most > 99)
                most = 99;
            if (party->items[obj->entries[obj->pick & 0x7F] & 0x7F] != 0xFF)
            {
                owned = party->items[obj->entries[obj->pick & 0x7F] & 0x7F];
                if (owned + most > 99)
                    most = 99 - owned;
            }
            obj->amountMax = most;
            obj->price = price;
            obj->pick |= 0x80;
            obj->cursor->x = 0xA4;
            obj->cursor->y = 0x72;
            obj->greeting = 0;
            obj->redraw = 1;
            obj->redrawStep = 1;
            set_slot_value(0x60, -1);
            return 0;
        }
        else
        {
            set_slot_value(0x50, -1);
            return 0;
        }
    }
    up = keys->fired & DPAD_UP;
    if (up)
    {
        if (obj->pick == 0)
            obj->pick = obj->count - 1;
        else
            obj->pick--;
        if (obj->count <= 6 && obj->pick == obj->count - 1)
            obj->row = obj->count - 1;
        else if (obj->row != 0)
            obj->row--;
        obj->cursor->y = obj->row * 11 + 0x1C;
        obj->value = menu_item_value(obj, 0, gItemTable[obj->entries[obj->pick & 0x7F] & 0x7F].index3, 3, 0);
        obj->redraw = 1;
        obj->redrawStep = 1;
        set_slot_value(0x5F, -1);
    }
    else if (keys->fired & DPAD_DOWN)
    {
        if (obj->pick == obj->count - 1)
            obj->pick = 0;
        else
            obj->pick++;
        if (obj->count <= 6 && obj->pick == 0)
            obj->row = 0;
        else if (obj->row != 5)
            obj->row++;
        obj->cursor->y = obj->row * 11 + 0x1C;
        obj->value = menu_item_value(obj, 0, gItemTable[obj->entries[obj->pick & 0x7F] & 0x7F].index3, 3, 0);
        obj->redraw = 1;
        obj->redrawStep = 1;
        set_slot_value(0x5F, -1);
    }
    return 0;
}

/* One step of the gear shop's cursor. gearList picks the list (gRowTable or gRowTableC, Up and
 * Down, A chooses it, B leaves with 2), pick the entry in it (A chooses one the bros can
 * afford and do not carry nine of yet), broPick the bro who tries it on (Left and Right, A starts
 * the hand's path to him or back when he cannot wear it). L and R switch the tile map shown on
 * BG1 while no entry is chosen. Returns 0 otherwise. */
u8 menu_entry_cursor_step_0812D0FC(struct ShopMenu *obj)
{
    struct Room *room = (struct Room *)obj->task.parent;
    u8 *carried[2];
    u32 chosen;

    carried[0] = gParty->gearCount;
    carried[1] = gParty->gearCCount;
    if (obj->gearList & 0x80)
    {
        if (obj->broPick & 0x80)
        {
            if (obj->keySettings->pressed & A_BUTTON)
            {
                if (obj->gearList & 0x7F)
                {
                    if (!room->together && !room->switching)
                    {
                        if (!(obj->broPick & 0x7F))
                            obj->bro = room->leader;
                        else
                            obj->bro = 0xFF;
                    }
                    else if ((obj->broPick & 0x7F) == 2)
                        obj->bro = 0xFF;
                    else
                        obj->bro = obj->broPick & 0x7F;
                }
                else
                {
                    if (!room->together && !room->switching)
                    {
                        if (!(obj->broPick & 0x7F))
                            obj->bro = room->leader;
                        else
                            obj->bro = 0xFF;
                    }
                    else
                    {
                        u8 bro = obj->broPick & 0x7F;
                        u8 wearers = gRowTable[obj->entries[obj->pick & 0x7F] & 0x7F].wearers11;

                        if (bro != (wearers + 1) >> 1)
                        {
                            if (wearers == 3)
                                obj->bro = bro;
                            else
                                obj->bro = wearers - 1;
                        }
                        else
                            obj->bro = 0xFF;
                    }
                }
                obj->handState = 1;
                obj->handPath[0][0] = 0x1C;
                obj->handPath[0][1] = obj->row * 11 + 8;
                if (obj->bro != 0xFF)
                {
                    obj->handPath[2][0] = 0x10;
                    obj->handPath[2][1] = 0x48;
                    obj->handPath[1][0] = 0;
                    obj->handPath[1][1] = DIV(obj->handPath[0][1] + obj->handPath[2][1], 2);
                    set_slot_value(0x60, -1);
                }
                else
                {
                    obj->handPath[2][0] = 0xC0;
                    obj->handPath[2][1] = 0x2C;
                    obj->handPath[1][0] = 0xC0;
                    obj->handPath[1][1] = obj->row * 11 + 8;
                    set_slot_value(0x61, -1);
                }
                init_anim_record(obj->spline, obj->handPath[0], 3, 0xA00);
                obj->handX = 0x1C00;
                obj->handY = (obj->row * 11 + 8) << 8;
                obj_release_slots(obj->cursor);
            }
            else if (obj->keySettings->pressed & B_BUTTON)
            {
                obj->bro = 0xFF;
                obj->handState = 1;
                obj->handPath[0][0] = 0x1C;
                obj->handPath[0][1] = obj->row * 11 + 8;
                obj->handPath[2][0] = 0xC0;
                obj->handPath[2][1] = 0x2C;
                obj->handPath[1][0] = 0xC0;
                obj->handPath[1][1] = obj->row * 11 + 8;
                init_anim_record(obj->spline, obj->handPath[0], 3, 0xA00);
                obj->handX = 0x1C00;
                obj->handY = (obj->row * 11 + 8) << 8;
                obj_release_slots(obj->cursor);
                set_slot_value(0x61, -1);
            }
            else if (obj->keySettings->pressed & DPAD_LEFT)
            {
                if (obj->broPick & 0x7F)
                {
                    obj->broPick = obj->broPick - 1;
                    obj->cursor->x = (obj->broPick & 0x7F) * 62 + 0x18;
                }
                set_slot_value(0x5F, -1);
            }
            else if (obj->keySettings->pressed & DPAD_RIGHT)
            {
                if (obj->gearList & 0x7F)
                {
                    if (!room->together && !room->switching)
                    {
                        if ((obj->broPick & 0x7F) != 1)
                        {
                            obj->broPick = obj->broPick + 1;
                            obj->cursor->x = (obj->broPick & 0x7F) * 62 + 0x18;
                        }
                    }
                    else if ((obj->broPick & 0x7F) != 2)
                    {
                        obj->broPick = obj->broPick + 1;
                        obj->cursor->x = (obj->broPick & 0x7F) * 62 + 0x18;
                    }
                }
                else
                {
                    if (!room->together && !room->switching &&
                        (gRowTable[obj->entries[obj->pick & 0x7F] & 0x7F].wearers11 >> (room->leader)) & 1)
                    {
                        if ((obj->broPick & 0x7F) != 1)
                        {
                            obj->broPick = obj->broPick + 1;
                            obj->cursor->x = (obj->broPick & 0x7F) * 62 + 0x18;
                        }
                    }
                    else if ((obj->broPick & 0x7F) !=
                             (gRowTable[obj->entries[obj->pick & 0x7F] & 0x7F].wearers11 + 1) >> 1)
                    {
                        obj->broPick++;
                        obj->cursor->x = (obj->broPick & 0x7F) * 62 + 0x18;
                    }
                }
                set_slot_value(0x5F, -1);
            }
        }
        else if ((chosen = (obj->pick & 0x80)) != 0)
        {
            struct KeyRecord *input = obj->keySettings;
            u16 keys = input->pressed;

            if (keys & B_BUTTON)
            {
                obj->pick &= 0x7F;
                gBg1CntShadow = (obj->bgBase[obj->gearMap + 4] >> 11) << 8 | 2;
                obj->cursor->x = 0x24;
                obj->cursor->y = obj->row * 11 + 0xC;
                obj->redraw = 1;
                obj->redrawStep = 1;
                set_slot_value(0x61, -1);
            }
            else if (keys & A_BUTTON)
            {
                if (obj->broPick != 0)
                {
                    obj->pick &= 0x7F;
                    gBg1CntShadow = (obj->bgBase[obj->gearMap + 4] >> 11) << 8 | 2;
                    obj->cursor->x = 0x24;
                    obj->cursor->y = obj->row * 11 + 0xC;
                    obj->redraw = 1;
                    obj->redrawStep = 1;
                    set_slot_value(0x61, -1);
                }
                else
                {
                    if (!room->together && !room->switching && !(obj->gearList & 0x7F) &&
                        !((gRowTable[obj->entries[obj->pick & 0x7F] & 0x7F].wearers11 >> (room->leader)) & 1))
                    {
                        obj->bro = 0xFF;
                        obj->handState = 1;
                        obj->handPath[0][0] = 0x1C;
                        obj->handPath[0][1] = obj->row * 11 + 8;
                        obj->handPath[2][0] = 0xC0;
                        obj->handPath[2][1] = 0x2C;
                        obj->handPath[1][0] = 0xC0;
                        obj->handPath[1][1] = obj->row * 11 + 8;
                        init_anim_record(obj->spline, obj->handPath[0], 3, 0xA00);
                        obj->handX = 0x1C00;
                        obj->handY = (obj->row * 11 + 8) << 8;
                        obj_release_slots(obj->cursor);
                    }
                    else
                    {
                        obj->broPick = 0x80;
                        obj->cursor->x = 0x18;
                        obj->redraw = 1;
                        obj->redrawStep = 1;
                    }
                    set_slot_value(0x60, -1);
                }
            }
            else if (input->fired & DPAD_LEFT)
            {
                if (obj->broPick == 1)
                {
                    obj->broPick = 0;
                    obj->cursor->x = 0x18;
                }
                set_slot_value(0x5F, -1);
            }
            else if (input->fired & DPAD_RIGHT)
            {
                if (obj->broPick == 0)
                {
                    obj->broPick = 1;
                    obj->cursor->x = 0x56;
                }
                set_slot_value(0x5F, -1);
            }
        }
        else
        {
            struct KeyRecord *input;
            u16 up;

            if (obj->keySettings->pressed & B_BUTTON)
            {
                obj->gearList &= 0x7F;
                obj->cursor->x = 0x24;
                obj->cursor->y = obj->gearList * 24 + 0x2B;
                gBg2CntShadow = (obj->bgBase[2] >> 11) << 8 | 2;
                gBg1CntShadow = (obj->bgBase[obj->gearMap + 6] >> 11) << 8 | 2;
                obj->redraw = 1;
                obj->redrawStep = 1;
                obj->greeting = 1;
                set_slot_value(0x61, -1);
            }
            input = obj->keySettings;
            if (input->pressed & A_BUTTON)
            {
                if (carried[obj->gearList & 0x7F][obj->entries[obj->pick] & 0x7F] != 9 &&
                    obj->prices[obj->pick] <= gParty->coins)
                {
                    obj->broPick = chosen;
                    obj->pick |= 0x80;
                    obj->cursor->x = obj->broPick * 62 + 0x18;
                    obj->cursor->y = 0x7E;
                    gBg1CntShadow = (obj->bgBase[obj->gearMap + 6] >> 11) << 8 | 2;
                    obj->redraw = 1;
                    obj->redrawStep = 1;
                    set_slot_value(0x60, -1);
                }
                else
                {
                    set_slot_value(0x50, -1);
                }
            }
            else
            {
                up = input->fired & DPAD_UP;
                if (up)
                {
                    if (obj->pick == 0)
                        obj->pick = obj->count - 1;
                    else
                        obj->pick--;
                    if (obj->count <= 6 && obj->pick == obj->count - 1)
                        obj->row = obj->count - 1;
                    else if (obj->row != 0)
                        obj->row--;
                    obj->cursor->y = obj->row * 11 + 0xC;
                    set_slot_value(0x5F, -1);
                    if (obj->gearList & 0x7F)
                    {
                        obj->kind = 3;
                        obj->index = gRowTableC[obj->entries[obj->pick & 0x7F] & 0x7F].indexE;
                    }
                    else
                    {
                        obj->kind = gRowTable[obj->entries[obj->pick & 0x7F] & 0x7F].wearers11;
                        obj->index = gRowTable[obj->entries[obj->pick & 0x7F] & 0x7F].indexE;
                    }
                    obj->value = menu_item_value(obj, 0, obj->index, obj->kind, 0);
                    obj->redraw = 1;
                    obj->redrawStep = 1;
                }
                else if (input->fired & DPAD_DOWN)
                {
                    if (obj->pick == obj->count - 1)
                        obj->pick = 0;
                    else
                        obj->pick++;
                    if (obj->count <= 6 && obj->pick == 0)
                        obj->row = 0;
                    else if (obj->row != 5)
                        obj->row++;
                    obj->cursor->y = obj->row * 11 + 0xC;
                    set_slot_value(0x5F, -1);
                    if (obj->gearList & 0x7F)
                    {
                        obj->kind = 3;
                        obj->index = gRowTableC[obj->entries[obj->pick & 0x7F] & 0x7F].indexE;
                    }
                    else
                    {
                        obj->kind = gRowTable[obj->entries[obj->pick & 0x7F] & 0x7F].wearers11;
                        obj->index = gRowTable[obj->entries[obj->pick & 0x7F] & 0x7F].indexE;
                    }
                    obj->value = menu_item_value(obj, 0, obj->index, obj->kind, 0);
                    obj->redraw = 1;
                    obj->redrawStep = 1;
                }
            }
        }
    }
    else
    {
        struct KeyRecord *input = obj->keySettings;
        u16 keys = input->pressed;

        if (keys & B_BUTTON)
        {
            set_slot_value(0x61, -1);
            return 2;
        }
        if (keys & A_BUTTON)
        {
            obj->count = obj->gearList != 0 ? obj->gearCCount : obj->gearCount;
            obj->entries = obj->gearList != 0 ? obj->gearC : obj->gear;
            obj->prices = obj->gearList != 0 ? obj->gearCPrices : obj->gearPrices;
            obj->pick = 0;
            obj->row = 0;
            obj->gearList |= 0x80;
            obj->cursor->x = 0x24;
            obj->cursor->y = obj->row * 11 + 0xC;
            gBg2CntShadow = (obj->bgBase[3] >> 11) << 8 | 2;
            gBg1CntShadow = (obj->bgBase[obj->gearMap + 4] >> 11) << 8 | 2;
            if (obj->gearList & 0x7F)
            {
                obj->kind = 3;
                obj->index = gRowTableC[obj->entries[obj->pick & 0x7F]].indexE;
            }
            else
            {
                obj->kind = gRowTable[obj->entries[obj->pick & 0x7F]].wearers11;
                obj->index = gRowTable[obj->entries[obj->pick & 0x7F]].indexE;
            }
            obj->value = menu_item_value(obj, 0, obj->index, obj->kind, 0);
            obj->greeting = 0;
            obj->redraw = 1;
            obj->redrawStep = 1;
            set_slot_value(0x60, -1);
        }
        else if (input->fired & DPAD_UP)
        {
            if (obj->gearList == 1)
            {
                obj->gearList = 0;
                obj->cursor->y = 0x2B;
                obj->redraw = 1;
                obj->redrawStep = 1;
            }
            set_slot_value(0x5F, -1);
        }
        else if (input->fired & DPAD_DOWN)
        {
            if (obj->gearList == 0)
            {
                obj->gearList = 1;
                obj->cursor->y = 0x43;
                obj->redraw = 1;
                obj->redrawStep = 1;
            }
            set_slot_value(0x5F, -1);
        }
    }
    if (!(obj->pick & 0x80) && (obj->keySettings->pressed & (R_BUTTON | L_BUTTON)))
    {
        obj->gearMap ^= 1;
        gBg1CntShadow = (obj->bgBase[obj->gearMap + 6 - (obj->gearList >> 7) * 2] >> 11) << 8 | 2;
        obj->redraw = 1;
        obj->redrawStep = 1;
    }
    return 0;
}

/* Creates the menu's two sprites: the cursor (record 0) at x 0x24, on the row of the entry under
 * the cursor (or of gearList in a shop's gear and badge lists), and the hand (record 6) at
 * 0xC0, 0x2C. Then runs the object list passes once. */
void menu_sprites_init(struct ShopMenu *obj)
{
    obj->cursor = create_obj_de4(5, 0x6000, 1, -1, -1, -1, -1);
    obj_load_record(obj->cursor, 0, -1, NULL, 0);
    sprite_update_cd0(obj->cursor);
    if (obj->buying == 0 || !(obj->shop & 1))
    {
        obj->cursor->x = 0x24;
        obj->cursor->y = obj->pick * 11 + 0x1C;
    }
    else
    {
        obj->cursor->x = 0x24;
        obj->cursor->y = obj->gearList * 24 + 0x2B;
    }
    obj->cursor->priority.bits.prio0 = 0;
    obj->cursor->priority.bits.prio1 = 0;
    obj->cursor->priority.bits.prio2 = 0;
    obj->cursor->priority.bits.prio3 = 0;
    obj->cursor->depth = 0xEFFF;
    obj->cursor->oam.bits.affineSlot = 0;
    obj->cursor->gfx.bits.callAlways = 0;
    obj->cursor->gfx.bits.unpackNow = 0;

    obj->hand = create_obj_de4(5, 0x6000, 1, -1, -1, -1, -1);
    obj_load_record(obj->hand, 6, -1, NULL, 0);
    obj->hand->x = 0xC0;
    obj->hand->y = 0x2C;
    obj->hand->depth = 0xEFFF;
    obj->hand->priority.bits.prio0 = 0;
    obj->hand->priority.bits.prio1 = 0;
    obj->hand->priority.bits.prio2 = 0;
    obj->hand->priority.bits.prio3 = 0;
    obj->hand->oam.bits.affineSlot = 0;
    obj->hand->gfx.bits.callAlways = 0;
    obj->hand->gfx.bits.unpackNow = 0;
    obj->hand->flags.bits.mode = 2;
    update_obj_list();
    obj_list_pass_0a8c();
    gSpriteSortRoutine(gObjLists.buf3C, gObjLists.buf3C + 0xA14);
}

/* Draws the shop panel's sprites and numbers: the hand with the icon of the entry it carries,
 * the box with the entry's price and value, the list rows (price, icon, which bro wears the gear,
 * the mark of a new entry) with the scroll arrows, the coins, the amount carried of the entry
 * under the cursor, the amount and the total price while choosing an amount, and on the gear
 * screen the stats of the bro who tries the gear on. Returns the next free OAM entry. */
u16 *draw_party_panel(struct ShopMenu *obj, u16 *oam)
{
    u8 *carried[2];
    u16 tile;
    u16 rowTile;
    s32 listRow;
    u16 tailTile;
    u32 carriedCount;
    s32 i;

    if (obj->handState == 1)
    {
        if (obj->buying != 0)
        {
            if (obj->shop & 1)
            {
                if (obj->gearList & 0x7F)
                    tile = 0x1DA;
                else
                    tile = 0x1DA + gRowTable[obj->entries[obj->pick & 0x7F] & 0x7F].wearers11;
            }
            else
            {
                tile = 0x1C8 + gItemTable[obj->entries[obj->pick & 0x7F] & 0x7F].tile1;
            }
        }
        oam = draw_sprite(oam, obj->handX >> 8, obj->handY >> 8, 0, 0, 0, tile, 2, 2, 0, 0);
    }

    if (obj->buying == 0 || !(obj->shop & 1) || (obj->gearList & 0x80))
    {
        oam = draw_sprite(oam, 0xA5, 0xD, 0, 1, 1, 0x144, 1, 0, 0, 0);
        if (obj->buying == 0)
        {
            oam = draw_decimal_sprites(9, UDIV(obj->ids[obj->pick & 0x7F], 4), oam, 0xA8, 8, 3, -1, -1);
            oam = draw_decimal_sprites(0x12, obj->value, oam, 0xBF, 5, 3, 6, 6);
            oam = draw_sprite(oam, 0xC8, 0x10, 0, 1, 0, 0xF5, 2, 1, 0, 0);
            oam = draw_sprite(oam, 0xD2, 0xC, 0, 0, 0, 0xF2, 2, 1, 0, 0);
            {
                s32 j;
                for (j = 0; j < 2; j++)
                {
                    s32 wears = (obj->kind >> j) & 1;

                    if (wears)
                        oam = draw_sprite(oam, 0xD9 + j * 3, 8 + j * 8, 0, 1, 0, 0x25C + j * 2, 2, 2, 0, 0);
                }
            }
        }
        else
        {
            if (obj->shop & 1)
            {
                oam = draw_decimal_sprites(9,
                                           (obj->gearList & 0x7F)
                                               ? gRowTableC[obj->entries[obj->pick & 0x7F] & 0x7F].price4
                                               : gRowTable[obj->entries[obj->pick & 0x7F] & 0x7F].price4,
                                           oam, 0xA8, 8, 3, -1, -1);
            }
            else
            {
                oam = draw_decimal_sprites(9, gItemTable[obj->entries[obj->pick & 0x7F] & 0x7F].amountA, oam,
                                           0xA8, 8, 3, -1, -1);
            }
            oam = draw_decimal_sprites(0x12, obj->value, oam, 0xBF, 5, 3, 6, 6);
            oam = draw_sprite(oam, 0xC8, 0x10, 0, 1, 0, 0xF3, 2, 1, 0, 0);
            oam = draw_sprite(oam, 0xD2, 0xC, 0, 0, 0, 0xF2, 2, 1, 0, 0);
            {
                s32 j;
                for (j = 0; j < 2; j++)
                {
                    s32 wears = (obj->kind >> j) & 1;

                    if ((u8)wears)
                        oam = draw_sprite(oam, 0xD9 + j * 3, 8 + j * 8, 0, 1, 0, 0x25C + j * 2, 2, 2, 0, 0);
                }
            }
        }

        if (obj->buying == 0 || !(obj->shop & 1))
        {
            if (obj->row <= 1)
                oam = draw_sprite(oam, 0xA0, 0x18, 0, 1, 1, 0x278, 2, 0, 0, 0);
            else if (obj->row <= 3)
                oam = draw_sprite(oam, 0xA0, 0x18, 0, 2, 2, 0x27C, 2, 0, 0, 0);
            else
            {
                oam = draw_sprite(oam, 0xA0, 0x18, 0, 2, 2, 0x284, 2, 0, 0, 0);
                oam = draw_sprite(oam, 0xA0, 0x38, 0, 0, 1, 0x28C, 2, 0, 0, 0);
            }
        }
        else
        {
            if (obj->row == 0)
                oam = draw_sprite(oam, 0xA0, 0x18, 0, 1, 1, 0x156, 2, 0, 0, 0);
            else if (obj->row <= 2)
                oam = draw_sprite(oam, 0xA0, 0x18, 0, 1, 1, 0x278, 2, 0, 0, 0);
            else if (obj->row <= 4)
                oam = draw_sprite(oam, 0xA0, 0x18, 0, 2, 2, 0x27C, 2, 0, 0, 0);
            else
            {
                oam = draw_sprite(oam, 0xA0, 0x18, 0, 2, 2, 0x284, 2, 0, 0, 0);
                oam = draw_sprite(oam, 0xA0, 0x38, 0, 0, 1, 0x28C, 2, 0, 0, 0);
            }
        }
    }

    if (obj->buying != 0)
    {
        if (obj->shop & 1)
        {
            u8 hi = obj->gearList & 0x80;

            if (hi)
            {
                oam = draw_sprite(oam, 8, 0x43, 0, 2, 2, (obj->gearList & 0x7F) * 8 + 0x260, 2, 2, 0, 0);
            }
            else
            {
                oam = draw_sprite(oam, 0x18, 0x20, 0, 2, 2, 0x260, 2, 2, hi, hi);
                oam = draw_sprite(oam, 0x18, 0x3A, 0, 2, 2, 0x268, 2, 2, hi, hi);
            }
        }
        else
        {
            oam = draw_sprite(oam, 0, 0, 0, 0, 2, 0x220, 1, 2, 0, 0);
        }
        if (obj->buying != 0 && (obj->shop & 1) && !(obj->gearList & 0x80))
            goto rows;
    }
    if (obj->count > 6)
    {
        for (i = 0; i < 2; i++)
            oam = draw_sprite(oam, 0x50, i * 0x48 + ((obj->gearList & 0x80) ? 0 : 0x10), 0, 0, 0, 0x67, 0, 2,
                              0, i);
    }

rows:
    if (obj->buying == 0)
    {
        s32 idx;
        s32 row;
        u8 role;

        idx = (obj->pick & 0x7F) - obj->row;
        if (idx < 0)
            idx = obj->count + (obj->pick & 0x7F) - obj->row;
        for (row = 0; obj->count <= 5 ? row < obj->count : row <= 5;)
        {
            u32 item = obj->entries[idx];
            s32 y;

            role = 0;
            if (idx < obj->itemCount)
            {
                rowTile = 0x1CC + gItemTable[item].icon;
            }
            else if (obj->itemCount <= idx && idx < obj->itemCount + obj->gearCount && obj->gearCount != 0)
            {
                if (item == gParty->bros[0].gear[1] && item == gParty->bros[1].gear[1])
                    role = 3;
                else if (item == gParty->bros[0].gear[1])
                    role = 1;
                else if (item == gParty->bros[1].gear[1])
                    role = 2;
                rowTile = 0x1DA + gRowTable[item].wearers11;
            }
            else if (obj->itemCount + obj->gearCount <= idx && idx < obj->count && obj->gearCCount != 0)
            {
                if (item == gParty->bros[0].gear[0])
                {
                    if (item == gParty->bros[1].gear[0])
                        role = 3;
                    else
                        role = 1;
                }
                else if (item == gParty->bros[1].gear[0])
                    role = 2;
                rowTile = 0x1DA;
            }
            oam = draw_decimal_sprites(0x11, obj->prices[idx], oam, 0x88, row * 11 + 0x14, 3, -1, -1);
            y = (row * 11 + 0x18);
            oam = draw_sprite(oam, 0x1C, y, 0, 0, 0, rowTile, 2, 2, 0, 0);
            if (role == 3)
            {
                idx++;
                row++;
                oam = draw_sprite(oam, 0xE, y, 0, 0, 0, 0xF0, 2, 2, 0, 0);
                oam = draw_sprite(oam, 0x14, y, 0, 0, 0, 0xF1, 2, 2, 0, 0);
            }
            else
            {
                idx++;
                row++;
                if (role != 0)
                    oam = draw_sprite(oam, 0x14, y, 0, 0, 0, role + 0xEF, 2, 2, 0, 0);
            }
            if (idx >= obj->count)
                idx = 0;
        }
    }
    else if (obj->shop & 1)
    {
        if (obj->gearList & 0x80)
        {
            s32 idx;
            u8 role;

            idx = (obj->pick & 0x7F) - obj->row;
            if (idx < 0)
                idx = obj->count + (obj->pick & 0x7F) - obj->row;
            for (listRow = 0; obj->count <= 5 ? listRow < obj->count : listRow <= 5; listRow++)
            {
                u32 item = obj->entries[idx] & 0x7F;
                u16 price;
                u16 icon;

                role = 0;
                if (obj->gearList & 0x7F)
                {
                    if (item == gParty->bros[0].gear[0] && item == gParty->bros[1].gear[0])
                        role = 3;
                    else if (item == gParty->bros[0].gear[0])
                        role = 1;
                    else if (item == gParty->bros[1].gear[0])
                        role = 2;
                    price = obj->prices[idx];
                    icon = 0x1DA;
                }
                else
                {
                    if (item == gParty->bros[0].gear[1])
                    {
                        if (item == gParty->bros[1].gear[1])
                            role = 3;
                        else
                            role = 1;
                    }
                    else if (item == gParty->bros[1].gear[1])
                        role = 2;
                    price = obj->prices[idx];
                    icon = 0x1DA + gRowTable[item].wearers11;
                }
                oam = draw_decimal_sprites(0x11, price, oam, 0x88, listRow * 11 + 4, 3, -1, -1);
                oam = draw_sprite(oam, 0x1C, (listRow * 11 + 8), 0, 0, 0, icon, 2, 2, 0, 0);
                /* Both bros wear it: two markers; one bro: one marker. */
                if (role == 3)
                {
                    for (i = 0; i < 2; i++)
                        oam =
                            draw_sprite(oam, 0xE + i * 6, (listRow * 11 + 8), 0, 0, 0, 0xF0 + i, 2, 2, 0, 0);
                }
                else if (role != 0)
                {
                    oam = draw_sprite(oam, 0x14, (listRow * 11 + 8), 0, 0, 0, role + 0xEF, 2, 2, 0, 0);
                }
                if (obj->entries[idx] & 0x80)
                    oam = draw_sprite(oam, 0xC, (listRow * 11 + 8), 0, 1, 0, 0xF7, 2, 2, 0, 0);
                idx++;
                if (idx >= obj->count)
                    idx = 0;
            }
        }
    }
    else
    {
        s32 idx;
        s32 row;

        idx = (obj->pick & 0x7F) - obj->row;
        if (idx < 0)
            idx = obj->count + (obj->pick & 0x7F) - obj->row;
        for (row = 0; obj->count <= 5 ? row < obj->count : row <= 5; row++)
        {
            u8 item = obj->entries[idx] & 0x7F;
            s32 y;

            oam = draw_decimal_sprites(0x11, obj->prices[idx], oam, 0x88, row * 11 + 0x14, 3, -1, -1);
            y = (row * 11 + 0x18);
            oam = draw_sprite(oam, 0x1C, y, 0, 0, 0, 0x1C8 + gItemTable[item].tile1, 2, 2, 0, 0);
            if (obj->entries[idx] & 0x80)
                oam = draw_sprite(oam, 0xC, y, 0, 1, 0, 0xF7, 2, 2, 0, 0);
            idx++;
            if (idx >= obj->count)
                idx = 0;
        }
    }

    oam = draw_decimal_sprites(0x10, gParty->coins, oam, 0xC0, 0x48, 4, -1, 7);
    if (obj->buying != 0)
    {
        if (obj->shop & 1)
        {
            u8 *count;

            if (!(obj->gearList & 0x80))
                goto cursor;
            carried[0] = gParty->gearCount;
            carried[1] = gParty->gearCCount;
            if (obj->gearList & 0x7F)
                oam = draw_sprite(oam, 0xC0, 0x2C, 0, 0, 0, 0x1DA, 2, 2, 0, 0);
            else
                oam = draw_sprite(oam, 0xC0, 0x2C, 0, 0, 0,
                                  0x1DA + gRowTable[obj->entries[obj->pick & 0x7F] & 0x7F].wearers11, 2, 2, 0,
                                  0);
            count = &carried[obj->gearList & 0x7F][obj->entries[obj->pick & 0x7F] & 0x7F];
            if (*count == 0xFF)
                oam = draw_decimal_sprites(9, 0, oam, 0xC0, 0x30, 2, -1, -1);
            else
                oam = draw_decimal_sprites(9, *count, oam, 0xC0, 0x30, 2, -1, -1);
        }
        else
        {
            oam = draw_sprite(oam, 0xC0, 0x2C, 0, 0, 0,
                              0x1C8 + gItemTable[obj->entries[obj->pick & 0x7F] & 0x7F].tile1, 2, 2, 0, 0);
            if (gParty->items[obj->entries[obj->pick & 0x7F] & 0x7F] == 0xFF)
                oam = draw_decimal_sprites(9, 0, oam, 0xC0, 0x30, 2, -1, -1);
            else
                oam = draw_decimal_sprites(9, gParty->items[obj->entries[obj->pick & 0x7F] & 0x7F], oam, 0xC0,
                                           0x30, 2, -1, -1);
        }
    }
    else
    {
        u8 item = obj->entries[obj->pick & 0x7F] & 0x7F;

        if ((obj->pick & 0x7F) < obj->itemCount)
        {
            tailTile = 0x1CC + gItemTable[item].icon;
            carriedCount = gParty->items[item];
        }
        else if (obj->itemCount <= (obj->pick & 0x7F) &&
                 (obj->pick & 0x7F) < obj->itemCount + obj->gearCount && obj->gearCount != 0)
        {
            tailTile = 0x1DA + gRowTable[item].wearers11;
            carriedCount = gParty->gearCount[item];
        }
        else if (obj->itemCount + obj->gearCount <= (obj->pick & 0x7F) && (obj->pick & 0x7F) < obj->count &&
                 obj->gearCCount != 0)
        {
            tailTile = 0x1DA;
            carriedCount = gParty->gearCCount[item];
        }
        oam = draw_sprite(oam, 0xC0, 0x2C, 0, 0, 0, tailTile, 2, 2, 0, 0);
        oam = draw_decimal_sprites(9, carriedCount, oam, 0xC0, 0x30, 2, -1, -1);
    }

cursor:
    if (obj->pick & 0x80)
    {
        if (!(obj->shop & 1) || obj->buying == 0)
        {
            oam = draw_decimal_sprites(9, obj->amount, oam, 0x9C, 0x68, 3, -1, -1);
            oam = draw_sprite(oam, 0xB3, 0x6D, 0, 0, 0, 0x4C, 1, 0, 0, 0);
            if (obj->amountMax > 1)
            {
                s32 n;

                for (n = 0; n < 2; n++)
                    oam = draw_sprite(oam, 0xA4, 0x64 + n * 0x13, 0, 0, 0, 0x67, 0, 2, 0, n);
            }
            if (obj->buying == 0)
                oam = draw_decimal_sprites(8, obj->price * obj->amount, oam, 0xBB, 0x68, 4, -1, -1);
            else
                oam = draw_decimal_sprites(8, obj->price * obj->amount, oam, 0xBB, 0x68, 4, -1, -1);
        }
        else
            goto stats;
    }
    if (obj->buying == 0)
        return oam;
stats:
    if (obj->shop & 1)
    {
        u8 hi = obj->pick & 0x80;

        if (hi == 0)
        {
            if (obj->gearList & 0x80)
            {
                u8 worn[2] = { gParty->bros[obj->gearMap].gear[1], gParty->bros[obj->gearMap].gear[0] };
                if ((obj->gearList & 0x7F) == 0)
                {
                    oam = draw_sprite(oam, 8, 0x64, 0, 1, 2, 0xC0, 2, 2, 0, 0);
                    oam = draw_sprite(oam, 0x70, 0x64, 0, 1, 2, 0xD8, 2, 2, 0, 0);
                    oam =
                        draw_decimal_sprites(9, gParty->bros[obj->gearMap].maxHp, oam, 0x28, 0x64, 3, -1, -1);
                    oam = draw_decimal_sprites(9, gParty->bros[obj->gearMap].def, oam, 0x90, 0x64, 3, -1, -1);
                    oam = draw_party_stats(oam, obj->gearMap, worn[obj->gearList & 0x7F],
                                           obj->entries[obj->pick & 0x7F] & 0x7F, 1);
                }
                else if ((obj->gearList & 0x7F) == 1)
                {
                    oam = draw_sprite(oam, 8, 0x64, 0, 1, 2, 0xC8, 2, 2, 0, 0);
                    oam = draw_sprite(oam, 0x70, 0x64, 0, 1, 2, 0xD0, 2, 2, 0, 0);
                    oam =
                        draw_decimal_sprites(9, gParty->bros[obj->gearMap].maxBp, oam, 0x28, 0x64, 3, -1, -1);
                    oam = draw_decimal_sprites(9, gParty->bros[obj->gearMap].pow, oam, 0x90, 0x64, 3, -1, -1);
                    oam = draw_party_stats_2(oam, obj->gearMap, worn[obj->gearList & 0x7F],
                                             obj->entries[obj->pick & 0x7F] & 0x7F, 1);
                }
            }
            oam = draw_sprite(oam, 0x1C, 0x46, 0, 0, 1, 0x14E, 1, 0, 0, 0);
            oam = draw_sprite(oam, 0x6C, 0x46, 0, 0, 1, 0x152, 1, 0, 0, 0);
        }
    }
    return oam;
}
