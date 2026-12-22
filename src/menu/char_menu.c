/* agbcc: -fno-builtin */
/* Character menu gear equip and gear lists, and the window task that hosts the menu. */

#include <string.h>
#include "global.h"
#include "struct/pause_menu.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/party.h"
#include "system/link_window.h"
#include "struct/gear_row.h"
#include "struct/bro_stats.h"
#include "struct/gear8_row.h"
#include "struct/sprite.h"
#include "struct/area_entry.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "field/map_loader.h"
#include "menu/char_menu.h"
#include "menu/item_use.h"
#include "menu/menu_cursor.h"
#include "menu/menu_objects.h"
#include "menu/screen_redraw.h"
#include "scene/obj_blocks.h"
#include "scene/scene_obj.h"
#include "scene/script_owner.h"
#include "scene/sprite_nodes.h"
#include "system/agb_main.h"
#include "system/driver_params.h"
#include "system/save_game.h"
#include "menu/party_stats.h"
#include "text/text_window.h"
#include "script/party_rewards.h"
#include "struct/sys.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "struct/task.h"
#include "struct/map_anim_slot.h"
#include "struct/map_picture.h"
#include "struct/item_entry.h"

#define BRO(i) (gParty->bros[i])

#define STAT_MAX 999

/* Equips gear item `item` of kind `slotKind` (0 and 1 are the two gear rows, 2 is the stache) on party
 * member `member`, updating the member's stats. Returns 0 if the item can't go there (already worn by the
 * other member, or the member can't wear it); with `probeOnly` set it only tests that and changes nothing. */
u8 char_menu_cell(u8 slotKind, u8 item, u8 member, u8 probeOnly)
{
    u8 *slots[3] = { &BRO(member).gear[1], &BRO(member).gear[0], &BRO(member).gear[2] };
    u8 otherGear[3] = { BRO(member ^ 1).gear[1], BRO(member ^ 1).gear[0], BRO(member ^ 1).gear[2] };
    u8 *owned[3] = { gParty->gearCount, gParty->gearCCount, gParty->gear8Count };
    u8 stats[2];
    u8 amounts[2];

    if (owned[slotKind][item] == 1 && otherGear[slotKind] == item)
        return 0;
    if (slotKind == 0 && ((gRowTable[item].wearers11 >> member) & 1) == 0)
        return 0;
    if (probeOnly == 0)
    {
        *slots[slotKind] = item;
        if (slotKind != 2)
        {
            recalc_char_stats(member);
            if (slotKind == 0)
            {
                BRO(member).gearStat[2] = stats[0] = gRowTable[item].stat1;
                BRO(member).gearStat[3] = stats[1] = gRowTable[item].stat2;
                amounts[0] = gRowTable[item].amount1;
                amounts[1] = gRowTable[item].amount2;
            }
            else
            {
                BRO(member).gearStat[0] = stats[0] = gRowTableC[item].stat1;
                BRO(member).gearStat[1] = stats[1] = gRowTableC[item].stat2;
                amounts[0] = gRowTableC[item].amount1;
                amounts[1] = gRowTableC[item].amount2;
            }
        }
        else
        {
            BRO(member).stache = BRO(member).stacheBase;
            BRO(member).gearStat[4] = gRowTable8[item].stat;
            if (gRowTable8[item].stat == 0x1E)
            {
                BRO(member).stache = BRO(member).stacheBase * 2;
                if (BRO(member).stache >= STAT_MAX)
                    BRO(member).stache = STAT_MAX;
            }
        }
    }
    return 1;
}

extern const u8 gCharMenuEntryCounts[];

/* Lists the gear of one kind (0-2) that a gear menu offers, into out (up to the list's entry
 * count, padded with 0xFF). Items that are not owned are left out. With skipWorn set, the gear
 * the brothers are wearing (Mario's and Luigi's, by the owned state) is left out too. Returns
 * how many items are offered; out may be NULL to count only. */
u8 char_menu_list(u8 kind, u8 *out, u8 skipWorn)
{
    u8 count = 0;
    u8 marioGear[3] = { gParty->bros[0].gear[1], gParty->bros[0].gear[0], gParty->bros[0].gear[2] };
    u8 luigiGear[3] = { gParty->bros[1].gear[1], gParty->bros[1].gear[0], gParty->bros[1].gear[2] };
    u8 *itemLists[3] = { gParty->gearOrder, gParty->gearCOrder, gParty->gear8Order };
    u8 *itemState[3] = { gParty->gearCount, gParty->gearCCount, gParty->gear8Count };
    u8 entryCounts[3];
    u8 *end;
    s32 i;

    memcpy(entryCounts, gCharMenuEntryCounts, sizeof entryCounts);
    end = out + entryCounts[kind];
    for (i = 0; i < entryCounts[kind]; i++)
    {
        if (itemLists[kind][i] == 0xFF)
            continue;
        if (itemState[kind][itemLists[kind][i]] == 0 || itemState[kind][itemLists[kind][i]] == 0xFF)
            continue;
        if (skipWorn == 1)
        {
            if (itemLists[kind][i] == marioGear[kind])
            {
                if (itemLists[kind][i] == luigiGear[kind] && itemState[kind][marioGear[kind]] == 2)
                    continue;
                if (itemState[kind][marioGear[kind]] == 1)
                    continue;
            }
            if (itemLists[kind][i] == luigiGear[kind] && itemState[kind][luigiGear[kind]] == 1)
                continue;
        }
        count++;
        if (out != NULL)
            *out++ = itemLists[kind][i];
    }
    while (out < end)
        *out++ = 0xFF;
    return count;
}

#define GEAR_NONE 0xFF /* BroStats.gear: nothing is worn */

/* Returns the stat kind of the first bonus of the gear bro `idx` wears in slot `kind` (0: gRowTable,
 * 1: gRowTableC), or GEAR_NONE when the slot is empty. Slot 2 has no first bonus: always GEAR_NONE. */
u8 gear_first_bonus_stat(u8 kind, u8 idx)
{
    u8 statKind;

    switch (kind)
    {
    case 0:
        if (BRO(idx).gear[1] == GEAR_NONE)
            statKind = GEAR_NONE;
        else
            statKind = gRowTable[BRO(idx).gear[1]].stat1;
        break;
    case 1:
        if (BRO(idx).gear[0] == GEAR_NONE)
            statKind = GEAR_NONE;
        else
            statKind = gRowTableC[BRO(idx).gear[0]].stat1;
        break;
    case 2:
        statKind = GEAR_NONE;
        break;
    }
    return statKind;
}

// Returns the stat kind of the second stat bonus of the gear bro `bro` wears in gear slot `slot`
// (0: gRowTable, 1: gRowTableC, 2: gRowTable8, whose rows have only one bonus), or
// GEAR_NONE when the slot is empty. gear_first_bonus_stat returns the first bonus's.
u8 gear_second_bonus_stat(u8 slot, u8 bro)
{
    u8 statKind;

    switch (slot)
    {
    case 0:
        if (BRO(bro).gear[1] == GEAR_NONE)
            statKind = GEAR_NONE;
        else
            statKind = gRowTable[BRO(bro).gear[1]].stat2;
        break;
    case 1:
        if (BRO(bro).gear[0] == GEAR_NONE)
            statKind = GEAR_NONE;
        else
            statKind = gRowTableC[BRO(bro).gear[0]].stat2;
        break;
    case 2:
        if (BRO(bro).gear[2] == GEAR_NONE)
            statKind = GEAR_NONE;
        else
            statKind = gRowTable8[BRO(bro).gear[2]].stat;
        break;
    }
    return statKind;
}

/* Adds amount to points, capped at maxPoints (HP, SP). ITEM_AMOUNT_QUARTER/HALF/FULL
 * instead set points to a quarter, half or all of maxPoints (quarter and half rounded up). */
s32 menu_cursor_pos(s32 points, s32 maxPoints, s32 amount)
{
    switch (amount)
    {
    case ITEM_AMOUNT_QUARTER:
        points = maxPoints >> 2;
        if (maxPoints & 3)
            points++;
        break;
    case ITEM_AMOUNT_HALF:
        points = maxPoints >> 1;
        if (maxPoints & 1)
            points++;
        break;
    case ITEM_AMOUNT_FULL:
        points = maxPoints;
        break;
    default:
        points += amount;
        if (maxPoints < points)
            points = maxPoints;
        break;
    }
    return points;
}

/* gSelTableA: 0x10 bytes each */
struct SelEntry
{
    void *script0;
    void *script4;
    u8 filler8[0xC - 0x8];
    u8 page;
    u8 fillerD[0x10 - 0xD];
};

#define KEYS_ALL 0x3FF              /* all 10 GBA buttons */
extern const u8 gWindowObjClass[];
extern const u8 gMenuChildTag[];
extern const u8 gMenuObjTag[];
extern const u8 gMenuBufTag[];

/* Constructor of the window task: inserts it, saves the key input settings (enabled keys, repeat delay
 * and rate) and switches to all keys with repeat 10/8, blanks the display, and creates its child task,
 * menu object and animation record. screen_obj_destroy is its destructor. */
struct PauseMenu *window_obj_init(struct PauseMenu *obj, u32 prio, u8 *arg, u32 flags, s32 b, u32 flag)
{
    struct Task *child;

    task_insert(&obj->task, prio, arg);
    obj->task.vtable = gWindowObjClass;
    obj->mode = flags;
    obj->keySettings = &gSys.keys[1];
    obj->savedKeyMask = gSys.keyMask;
    gSys.keyMask = KEYS_ALL;
    obj->savedKeyDelay = obj->keySettings->delay;
    obj->savedKeyInterval = obj->keySettings->interval;
    obj->keySettings->delay = 10;
    obj->keySettings->interval = 8;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    child = heap_alloc2(0x1C, 0, gMenuChildTag, 1);
    task_insert(child, 8, gMenuChildTag);
    child->vtable = gWindowChildClass;
    obj->child = child;
    obj->fader = menu_obj_init(heap_alloc2(0x5C, 0, gMenuObjTag, 1), 8, gMenuObjTag, 8);
    obj->spline = clear_anim_record(heap_alloc2(0x10, 0, gMenuBufTag, 1));
    obj->child->parent = &obj->task;
    return obj;
}

// Destructor of the window object built by window_obj_init: blanks the display (DISPCNT,
// windows and blending off), frees the object's buffers, its owner, menu and child task,
// then removes the object itself from the task list.
void screen_obj_destroy(struct PauseMenu *obj, u32 flags)
{
    void **buf88;
    s32 i;

    obj->task.vtable = gWindowObjClass;
    REG_BUF_DISPCNT = 0;
    REG_BUF_WININ = 0;
    REG_BUF_WINOUT = 0;
    REG_BUF_BLDCNT = 0;
    for (i = 10; i >= 0; i--)
    {
        if (obj->pageMaps[i] != NULL)
            heap_free_a(obj->pageMaps[i]);
    }
    if (test_flag(gSaveData->roomFlags, NULL, 0x225) << 24 != 0)
    {
        if (obj->mode == 0xFF && obj->mapPicture != NULL)
            obj_free_buffers_and_remove(obj->mapPicture, 3);
    }
    if (obj->script != NULL)
        owner_destroy(obj->script, 3);
    run_pending_obj_callbacks();
    buf88 = (void **)&obj->layers;
    if (obj->labelGfx[1] != NULL)
        heap_free_a(obj->labelGfx[1]);
    if (obj->labelGfx[0] != NULL)
        heap_free_a(obj->labelGfx[0]);
    if (obj->tweens != NULL)
        heap_free_a(obj->tweens);
    if (*buf88 != NULL)
        heap_free_a(*buf88);
    if (obj->lineTable != NULL)
        heap_free_a(obj->lineTable);
    if (obj->textMap != NULL)
        heap_free_a(obj->textMap);
    heap_free_b(obj->spline);
    if (obj->fader != NULL)
        menu_obj_free(obj->fader, 3);
    if (obj->child != NULL)
        task_remove(obj->child, 3);
    task_remove(&obj->task, flags);
}

extern u16 *gWinLineTableBase;
extern const u8 gTagMmsb[];
extern const u8 gTagMrst[];
extern const u8 gTagMbgw[];
extern const u8 gTagMevd[];
extern const u8 gTagMmpp[];
extern const u8 gTagWork[];
extern const u8 gTagTmev[];
extern const u8 gTagTmap[];
extern const u8 gTagMscr[];
extern const struct SelEntry gSelTableA[];
extern const struct LayoutPos gLayoutTable[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern const u8 gWindowRowIds[];
extern u8 gBgPalette7Shadow[];

/* Fills a menu tab's item list; the items tab (mode 0) accepts both item flags. */
static inline u8 menu_items(u8 mode, u8 *out)
{
    return build_menu_list(out, mode == 0 ? 3 : 1, mode);
}

/* Name text of a map layout (gLayoutTable) */
static inline u8 *layout_text(u16 layout)
{
    return (u8 *)area_ptr_lookup(gLayoutTable[layout].text);
}

/* Steps the menu window object through its states: sets up its buffers, menu lists,
 * graphics and map labels, then runs the open menu. */
void window_obj_step(struct PauseMenu *obj)
{
    struct Room *room = (struct Room *)obj->task.parent;
    s32 size;
    u8 ids[16];
    vu16 *io; /* walks the window shadow registers */

    switch (obj->task.state)
    {
    case 0:
        MEM_FILL(0, (void *)0x06000000, 0x10000);
        {
            u16 **slot = &obj->textMap;
            *slot = heap_alloc(0x800, 1, gTagMmsb, 1);
        }
        {
            void **slot = &obj->lineTable;
            *slot = heap_alloc(0x140, 1, gTagMrst, 1);
        }
        gWinLineTableBase = gWinLineTablePtr = obj->lineTable;
        {
            s32 i;
            for (i = 0; i < 160; i++)
            {
                u16 dy = i;
                s32 halfWidth;
                u16 win;

                if (dy <= 46)
                    dy = 46 - dy;
                else
                    dy = dy - 46;
                halfWidth = 0;
                if (dy < 30)
                    halfWidth = SQRT(841 - dy * dy);
                win = 0;
                if (halfWidth < 40)
                    win = ((40 - halfWidth) << 8) | (40 + halfWidth);
                gWinLineTablePtr[i] = win;
            }
        }
        gWinLineTablePtr = gWinLineTableBase;
        {
            struct BgLayer **slot = &obj->layers;
            *slot = heap_alloc(0x40, 1, gTagMbgw, 1);
        }
        {
            struct TweenEntry **slot = &obj->tweens;
            *slot = heap_alloc(0x300, 1, gTagMevd, 1);
        }
        if (obj->mode == 0xFF)
        {
            obj->page = PAUSE_PAGE_OVERVIEW;
            obj->row = 0;
            obj->rowCount = test_flag(gSaveData->roomFlags, NULL, 0x225) ? 4 : 3;
        }
        else
        {
            obj->page = gSelTableA[obj->mode].page;
            switch (obj->page)
            {
            case PAUSE_PAGE_OVERVIEW:
                obj->row = 0;
                break;
            case PAUSE_PAGE_ITEMS:
                obj->row = 0;
                break;
            }
            obj->rowCount = test_flag(gSaveData->roomFlags, NULL, 0x225) ? 4 : 3;
        }
        obj->slideSpeed = 1;
        obj->slidePhase = 0;
        obj->redraw = 0;
        obj->redrawStep = 0;
        obj->transActive = 0;
        obj->transTicks = 0;
        obj->itemCount[0] = menu_items(0, obj->items);
        obj->itemCount[1] = menu_items(1, obj->symbols);
        obj->itemCount[2] = menu_items(2, &obj->symbols[52]);
        obj->itemList = 0;
        {
            s32 i;
            for (i = 0; i < 3; i++)
            {
                obj->itemPick[i] = 0;
                obj->itemRow[i] = 0;
            }
        }
        {
            s32 i;
            for (i = 0; i < 3; i++)
            {
                if (obj->itemCount[i] != 0)
                {
                    obj->itemList = i;
                    break;
                }
            }
        }
        obj->rebuildItem = 0;
        obj->reelMode = 0;
        obj->reelStat = 0;
        obj->reelPrev = 0;
        obj->reelTimer = 0;
        obj->gearList = 0;
        obj->gearBro = 0;
        obj->gearState = 0;
        obj->gearSwap = 0;
        obj->gearCursor = 0x2D;
        obj->gearScroll = 0;
        obj->gearCount[0] = char_menu_list(0, obj->gear, 0);
        obj->gearCount[1] = char_menu_list(1, obj->gearC, 0);
        obj->gearCount[2] = char_menu_list(2, obj->gear8, 0);
        obj->statusBro = 0;
        obj->statusState = 0;
        obj->busy = 0;
        obj->mapForm = 0;
        if (test_flag(gSaveData->roomFlags, NULL, 0x225) && obj->mode == 0xFF)
        {
            void **fonts = (void **)table_085213b8(1);
            u8 *text;
            s32 n;
            s32 c;
            s32 font;

            obj->area[room->leader] = gAreaEntryTable[room->room].layout;
            if (room->together || room->leftBro == 0x1F)
                obj->area[1 - room->leader] = gAreaEntryTable[room->room].layout;
            else
                obj->area[1 - room->leader] = gAreaEntryTable[room->leftBroRoom].layout;
            if (obj->area[room->leader] == 0)
            {
                obj->mapForm = 0xFF;
            }
            else
            {
                for (n = 0; n < 2; n++)
                {
                    obj->labelWidth[n] = 0;
                    if (n != 0)
                    {
                        if (read_var(0x1BC8) == 0 || obj->area[room->leader] == read_var(0x1BC8))
                        {
                            obj->labelGfx[n] = NULL;
                            break;
                        }
                        if (obj->area[room->leader] == 0x35 && read_var(0x1BC8) == 0x10)
                        {
                            obj->labelGfx[n] = NULL;
                            break;
                        }
                        if (obj->area[room->leader] == 2 && read_var(0x1BC8) == 3)
                        {
                            obj->labelGfx[n] = NULL;
                            break;
                        }
                        text = (u8 *)area_ptr_lookup(gLayoutTable[read_var(0x1BC8)].text);
                    }
                    else
                    {
                        text = (u8 *)area_table_lookup_081240AC(room->room);
                    }
                    while (*text != 0)
                    {
                        do
                            c = *text++;
                        while (c == 0xFF);
                        font = 0xFF - c;
                        if (font == 0xFF)
                            break;
                        if (font > 1)
                        {
                            font = 0;
                        }
                        else
                        {
                            if (fonts[font] == NULL)
                                continue;
                            c = *text++;
                        }
                        obj->labelWidth[n] +=
                            ((((u32 *)fonts[font])[(c / 8) + 1] >> ((c & 7) * 4)) & 0xF) + 1;
                    }
                    if (obj->labelWidth[n] == 0)
                    {
                        obj->labelGfx[n] = NULL;
                    }
                    else
                    {
                        u32 dst;

                        obj->labelWidth[n] = ((obj->labelWidth[n] + 7) & ~7) + 8;
                        {
                            /* the slot address is taken before the allocation, the tiles start
                               at the next 0x20 boundary of the block */
                            void **slot = obj->labelGfx;

                            slot += n;
                            *slot = heap_alloc(obj->labelWidth[n] * 8 + 0x20, 1, gTagMmpp, 1);
                            dst = ((u32)*slot + 0x1F) & ~0x1F;
                        }
                        if (n != 0)
                            text = layout_text(read_var(0x1BC8));
                        else
                            text = (u8 *)area_table_lookup_081240AC(room->room);
                        draw_text_line((void *)dst, obj->labelWidth[n] >> 3, 0, 0, text, 2);
                    }
                }
                if (obj->labelGfx[0] != NULL)
                {
                    obj->labelX[0] = gLayoutTable[obj->area[room->leader]].x;
                    if (obj->labelX[0] + obj->labelWidth[0] > 0xEF)
                        obj->labelX[0] = 0xEF - obj->labelWidth[0];
                    obj->labelY[0] = gLayoutTable[obj->area[room->leader]].y + 4;
                    if (obj->labelY[0] + 0x10 > 0x9F)
                        obj->labelY[0] = gLayoutTable[obj->area[room->leader]].y - 4;
                }
                if (obj->labelGfx[1] != NULL)
                {
                    obj->labelX[1] = gLayoutTable[read_var(0x1BC8)].x;
                    if (obj->labelX[1] + obj->labelWidth[1] > 0xEF)
                        obj->labelX[1] = 0xEF - obj->labelWidth[1];
                    obj->labelY[1] = gLayoutTable[read_var(0x1BC8)].y + 4;
                    if (obj->labelY[1] + 0xC > 0x9F)
                        obj->labelY[1] = gLayoutTable[read_var(0x1BC8)].y - 4;
                    if (obj->labelY[1] - obj->labelY[0] > -12 && obj->labelY[1] - obj->labelY[0] < 12)
                    {
                        if (obj->labelY[0] < 0x50)
                        {
                            if (obj->labelY[1] < obj->labelY[0])
                                obj->labelY[0] += 12;
                            else
                                obj->labelY[1] += 12;
                        }
                        else
                        {
                            if (obj->labelY[1] < obj->labelY[0])
                                obj->labelY[1] -= 12;
                            else
                                obj->labelY[0] -= 12;
                        }
                    }
                }
            }
        }
        else
        {
            obj->labelGfx[0] = NULL;
            obj->labelGfx[1] = NULL;
        }
        {
            s32 i, j, k;
            for (i = 0; i < 2; i++)
                obj->marks[i] = 0;
            obj->mark = 0;
            for (j = 0; j < 4; j++)
                obj->keys[j] = 0;
            for (k = 0; k < 7; k++)
                obj->beans[k] = 0;
        }
        obj->blendLo = 0;
        obj->blendHi = 4;
        obj->waveFlag = 0;
        obj->waveTimer = 0;
        obj->slideMax = 0;
        obj->task.state = 1;
        break;
    case 1:
        gUnpackTailRoutine = NULL;
        gSys.palMask = 0;
        obj->packed = (void *)rom_table_entry(0, NULL);
        obj->gfxSize = read_varlen_plus1(obj->packed);
        obj->work = heap_alloc_raw(1, obj->gfxSize, gTagWork);
        gRamDecompressRoutine(obj->packed, obj->work);
        obj->packed = (void *)rom_table_entry(gSys.lang + 1, NULL);
        unpack_to_block(obj->packed, obj->work + 0x1400, 0);
        obj->task.state = 2;
        break;
    case 2:
        cpu_set(obj->work, (void *)0x06010400, ((obj->gfxSize / 4) & 0x1FFFFF) | 0x04000000);
        heap_free(obj->work);
        obj->task.state = 3;
        break;
    case 3:
        init_obj_09a8(obj->gfxSize + 0x400, 0, 0, 0);
        obj->task.state = 4;
        break;
    case 4:
        window_obj_create_sprites(obj);
        obj->task.state = 5;
        break;
    case 5:
    {
        struct MenuScript *script = owner_create(heap_alloc2(0x2C, 0, gTagTmev, 0), 7, (u8 *)gTagTmev);

        obj->script = script;
        script->task.parent = &obj->task;
        MEM_FILL(0, (void *)0x06008000, 0x4000);
        obj->textHeap =
            owner_init_entry(obj->script, 0, 0xF, 0x06008000, 0x4B00, obj->textMap, 0, 0x7000, 0xF, 0);
        obj->redraw = 3;
        screen_pending_redraw(obj);
        if (!test_flag(gSaveData->roomFlags, NULL, 0x225) || obj->mode != 0xFF)
            obj->task.state = 7;
        else
            obj->task.state = 6;
        break;
    }
    case 6:
        obj->mapPicture =
            obj_init_task_and_buffers(heap_alloc2(0x80, 0, gTagTmap, 1), 8, (u8 *)gTagTmap, 0x200, 7);
        obj->task.state = 7;
        break;
    case 7:
        obj->vramEnd = 0;
        obj->packed = (void *)rom_table_entry(0xD, NULL);
        obj->mapSize = read_varlen_plus1(obj->packed);
        obj->work = heap_alloc_raw(1, obj->mapSize, gTagWork);
        gRamDecompressRoutine(obj->packed, obj->work);
        obj->packed = (void *)rom_table_entry(gSys.lang + 0xE, NULL);
        unpack_to_block(obj->packed, obj->work + 0x3800, 0);
        obj->task.state = 8;
        break;
    case 8:
        cpu_set(obj->work, (void *)(obj->vramEnd + 0x06000000), ((obj->mapSize / 4) & 0x1FFFFF) | 0x04000000);
        heap_free(obj->work);
        obj->vramEnd += obj->mapSize;
        if (UMOD(obj->vramEnd, 0x800) != 0)
            obj->vramEnd = (UDIV(obj->vramEnd, 0x800) << 11) + 0x800;
        obj->task.state = 9;
        break;
    case 9:
    {
        s32 i;
        s32 k;

        memcpy(ids, gWindowRowIds, 0x10);
        k = 0;
        for (i = 0; i <= 2; i++)
        {
            obj->packed = (void *)rom_table_entry(ids[i], NULL);
            obj->bgBase[i] = obj->vramEnd;
            MEM_FILL(0, (void *)(obj->vramEnd + 0x06000000), 0x800);
            obj->mapSize = unpack_to_block(obj->packed, (void *)(obj->vramEnd + 0x06000000), 0);
            obj->vramEnd += obj->mapSize;
            if (UMOD(obj->vramEnd, 0x800) != 0)
                obj->vramEnd = (UDIV(obj->vramEnd, 0x800) << 11) + 0x800;
        }
        for (i = 0; i <= 10; i++, k++)
        {
            u32 offset = i * sizeof obj->pageMaps[0];
            u8 *slots = (u8 *)&obj->pageMaps;
            void **slot = (void **)(slots + offset);

            *slot = heap_alloc(0x800, 1, gTagMscr, 1);
            if (i == 10)
            {
                if (test_flag(gSaveData->roomFlags, NULL, 0x220))
                    i = 11;
                if (test_flag(gSaveData->roomFlags, NULL, 0x222))
                    i++;
            }
            obj->packed = (void *)rom_table_entry(ids[i + 3], NULL);
            obj->mapSize = unpack_to_block(obj->packed, obj->pageMaps[k], 0);
        }
        obj->task.state = 10;
        break;
    }
    case 10:
    {
        if (!gSys.gbPlayer)
            obj->packed = (void *)rom_table_entry(0x13, &size);
        else
            obj->packed = (void *)rom_table_entry(0x14, &size);
        cpu_set(obj->packed, (void *)0x02000080, ((size / 4) & 0x1FFFFF) | 0x04000000);
        gSys.bgPalDirty = 0xFFFF;
        gBg0VOfsShadow = 0xE0;
        ((vu16 *)0x02000014)[0] = obj->layers[2].x = 0;
        ((vu16 *)0x02000014)[1] = obj->layers[2].pos = 0;
        ((vu16 *)0x02000014)[2] = obj->layers[1].x = 0;
        ((vu16 *)0x02000014)[3] = obj->layers[1].pos = 0;
        ((vu16 *)0x02000014)[4] = obj->layers->x = 0;
        ((vu16 *)0x02000014)[5] = obj->layers->pos = 0x60;
        gBg0CntShadow = (obj->bgBase[2] >> 11) << 8;
        gBg3CntShadow = ((obj->bgBase[0] >> 11) << 8) | 3;
        (&gBg3CntShadow)[-1] = ((obj->bgBase[1] >> 11) << 8) | 2;
        obj->dispcnt = 0x3D40;
        io = &gWin0HShadow;
        *io = 0xF0;
        io += 2;
        *io = 0x90A0;
        io += 2;
        *io = 0x3F;
        io++;
        *io = 0x1F00;
        io += 3;
        *io = 0x1E41;
        gBldAlphaShadow = (obj->blendHi << 8) | obj->blendLo;
        obj->task.state = 11;
        break;
    }
    case 11:
        if (gUnpackQueueCount != 0)
            break;
        if (test_flag(gSaveData->roomFlags, NULL, 0x225) && obj->mode == 0xFF)
        {
            if (obj->mapPicture->phase != 0)
                break;
            cpu_set(obj->mapPicture->paletteBuf, gBgPalette7Shadow, 0x04000028);
            gSys.bgPalDirty = 0xFFFF;
        }
        gUnpackTailRoutine = decompress_routine_tail;
        obj->task.state = 14;
        obj->redraw = 1;
        if (obj->mode != 0xFF)
        {
            begin_state_mode(obj->script, (u32)gSelTableA[obj->mode].script0);
            obj->task.state = 19;
        }
        break;
    case 14:
        if (obj->pageTitle->flags.bits.hold)
        {
            set_slot_value(0x64, -1);
            start_sub_obj_display(obj);
            obj->pageTitle->flags.bits.hold = 0;
            obj->waveFlag = 1;
        }
        obj->task.state = 15;
        break;
    case 15:
        if (obj->pageTitle->flags.bits.animDone)
        {
            obj_release_slots(obj->pageTitle);
            obj->waveFlag = 0;
            io = &gWinInShadow;
            *io = 0x1B;
            io++;
            *io = 0x1F;
            menu_transition_step(obj);
            obj->task.state = 16;
        }
        break;
    case 12:
        if (obj->busy != 1)
            start_sub_obj_display(obj);
        obj->task.state = 13;
        break;
    case 13:
        if (stats_sub_obj_busy(obj) == 0)
            obj->task.state = 16;
        break;
    case 16:
        switch (screen_helpers_obj_state_step(obj))
        {
        case 1:
            break;
        case 2:
            obj->task.state = 20;
            break;
        }
        break;
    case 19:
        if (state_mode(obj->script) == 1)
        {
            obj->task.state = 14;
            begin_state_mode(obj->script, (u32)gSelTableA[obj->mode].script4);
        }
        break;
    case 20:
        start_sub_obj(obj);
        obj->task.state = 21;
        break;
    case 21:
        if (stats_sub_obj_busy(obj) == 0)
        {
            if (obj->page == PAUSE_PAGE_GEAR)
            {
                vu16 *dmaRegs;

                set_irq_callback(2, NULL);
                dmaRegs = (vu16 *)0x040000B0;
                dmaRegs[5] &= ~(0x3000 | 0x0800 | 0x0200);
                dmaRegs[5] &= ~0x8000;
                dmaRegs[5];
            }
            *(u16 *)gBgPaletteShadow = 0;
            gSys.bgPalDirty = 1;
            gSys.keyMask = obj->savedKeyMask;
            obj->keySettings->delay = obj->savedKeyDelay;
            obj->keySettings->interval = obj->savedKeyInterval;
            if (obj != NULL)
                screen_obj_destroy(obj, 3);
            set_flags_2_3(&room->task);
        }
        break;
    }
}
