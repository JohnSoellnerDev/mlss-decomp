/* agbcc: -fno-builtin */
/* Character menu gear equip and gear lists, and the window task that hosts the menu. */

#include <string.h>
#include "global.h"
#include "struct/pause_menu.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/party.h"
#include "system/link_window.h"
#include "struct/sprite.h"
#include "struct/area_entry.h"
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
#include "struct/menu_sound.h"
#include "struct/task.h"
#include "struct/field_map.h"
#include "struct/map_picture.h"
#include "struct/items.h"

#define BRO(i) (gParty->bros[i])

/* Equips gear item `item` of kind `slotKind` (0 and 1 are the two gear rows, 2 is the stache) on party
 * member `member`, updating the member's stats. Returns 0 if the item can't go there (already worn by the
 * other member, or the member can't wear it); with `probeOnly` set it only tests that and changes nothing. */
u8 gear_equip(u8 slotKind, u8 item, u8 member, u8 probeOnly)
{
    u8 *slots[3] = { &BRO(member).gear[WORN_PANTS], &BRO(member).gear[WORN_BADGE],
                     &BRO(member).gear[WORN_ACCESSORY] };
    u8 otherGear[3] = { BRO(member ^ 1).gear[WORN_PANTS], BRO(member ^ 1).gear[WORN_BADGE],
                        BRO(member ^ 1).gear[WORN_ACCESSORY] };
    u8 *owned[3] = { gParty->pantsCount, gParty->badgeCount, gParty->accessoryCount };
    u8 stats[2];
    u8 amounts[2];

    if (owned[slotKind][item] == 1 && otherGear[slotKind] == item)
        return 0;
    if (slotKind == 0 && ((gPantsTable[item].wearers >> member) & 1) == 0)
        return 0;
    if (probeOnly == 0)
    {
        *slots[slotKind] = item;
        if (slotKind != 2)
        {
            party_update_stats(member);
            if (slotKind == 0)
            {
                BRO(member).gearStat[2] = stats[0] = gPantsTable[item].stat1;
                BRO(member).gearStat[3] = stats[1] = gPantsTable[item].stat2;
                amounts[0] = gPantsTable[item].amount1;
                amounts[1] = gPantsTable[item].amount2;
            }
            else
            {
                BRO(member).gearStat[0] = stats[0] = gBadgeTable[item].stat1;
                BRO(member).gearStat[1] = stats[1] = gBadgeTable[item].stat2;
                amounts[0] = gBadgeTable[item].amount1;
                amounts[1] = gBadgeTable[item].amount2;
            }
        }
        else
        {
            BRO(member).stache = BRO(member).stacheBase;
            BRO(member).gearStat[4] = gAccessoryTable[item].stat;
            if (gAccessoryTable[item].stat == 0x1E)
            {
                BRO(member).stache = BRO(member).stacheBase * 2;
                if (BRO(member).stache >= STAT_MAX)
                    BRO(member).stache = STAT_MAX;
            }
        }
    }
    return 1;
}

extern const u8 gGearListSizes[];

/* Lists the gear of one kind (0-2) that a gear menu offers, into out (up to the list's entry
 * count, padded with 0xFF). Items that are not owned are left out. With skipWorn set, the gear
 * the brothers are wearing (Mario's and Luigi's, by the owned state) is left out too. Returns
 * how many items are offered; out may be NULL to count only. */
u8 gear_list_fill(u8 kind, u8 *out, u8 skipWorn)
{
    u8 count = 0;
    u8 marioGear[3] = { gParty->bros[0].gear[WORN_PANTS], gParty->bros[0].gear[WORN_BADGE],
                        gParty->bros[0].gear[WORN_ACCESSORY] };
    u8 luigiGear[3] = { gParty->bros[1].gear[WORN_PANTS], gParty->bros[1].gear[WORN_BADGE],
                        gParty->bros[1].gear[WORN_ACCESSORY] };
    u8 *itemLists[3] = { gParty->pantsOrder, gParty->badgeOrder, gParty->accessoryOrder };
    u8 *itemState[3] = { gParty->pantsCount, gParty->badgeCount, gParty->accessoryCount };
    u8 entryCounts[3];
    u8 *end;
    s32 i;

    memcpy(entryCounts, gGearListSizes, sizeof entryCounts);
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

/* Returns the stat kind of the first bonus of the gear bro `idx` wears in slot `kind` (0: gPantsTable,
 * 1: gBadgeTable), or GEAR_NONE when the slot is empty. Slot 2 has no first bonus: always GEAR_NONE. */
u8 gear_first_bonus_stat(u8 kind, u8 idx)
{
    u8 statKind;

    switch (kind)
    {
    case 0:
        if (BRO(idx).gear[WORN_PANTS] == GEAR_NONE)
            statKind = GEAR_NONE;
        else
            statKind = gPantsTable[BRO(idx).gear[WORN_PANTS]].stat1;
        break;
    case 1:
        if (BRO(idx).gear[WORN_BADGE] == GEAR_NONE)
            statKind = GEAR_NONE;
        else
            statKind = gBadgeTable[BRO(idx).gear[WORN_BADGE]].stat1;
        break;
    case 2:
        statKind = GEAR_NONE;
        break;
    }
    return statKind;
}

// Returns the stat kind of the second stat bonus of the gear bro `bro` wears in gear slot `slot`
// (0: gPantsTable, 1: gBadgeTable, 2: gAccessoryTable, whose rows have only one bonus), or
// GEAR_NONE when the slot is empty. gear_first_bonus_stat returns the first bonus's.
u8 gear_second_bonus_stat(u8 slot, u8 bro)
{
    u8 statKind;

    switch (slot)
    {
    case 0:
        if (BRO(bro).gear[WORN_PANTS] == GEAR_NONE)
            statKind = GEAR_NONE;
        else
            statKind = gPantsTable[BRO(bro).gear[WORN_PANTS]].stat2;
        break;
    case 1:
        if (BRO(bro).gear[WORN_BADGE] == GEAR_NONE)
            statKind = GEAR_NONE;
        else
            statKind = gBadgeTable[BRO(bro).gear[WORN_BADGE]].stat2;
        break;
    case 2:
        if (BRO(bro).gear[WORN_ACCESSORY] == GEAR_NONE)
            statKind = GEAR_NONE;
        else
            statKind = gAccessoryTable[BRO(bro).gear[WORN_ACCESSORY]].stat;
        break;
    }
    return statKind;
}

/* Adds amount to points, capped at maxPoints (HP, SP). ITEM_AMOUNT_QUARTER/HALF/FULL
 * instead set points to a quarter, half or all of maxPoints (quarter and half rounded up). */
s32 points_restored(s32 points, s32 maxPoints, s32 amount)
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

/* gPauseMenuScripts: 0x10 bytes each */
struct PauseMenuScript
{
    void *script0;
    void *script4;
    u8 filler8[0xC - 0x8];
    u8 page;
    u8 fillerD[0x10 - 0xD];
};

#define KEYS_ALL 0x3FF              /* all 10 GBA buttons */
extern const u8 gPauseMenuClass[];
extern const u8 gHeapTagPauseMenuView[];
extern const u8 gHeapTagPauseMenuFader[];
extern const u8 gHeapTagPauseMenuSpline[];

/* Constructor of the window task: inserts it, saves the key input settings (enabled keys, repeat delay
 * and rate) and switches to all keys with repeat 10/8, blanks the display, and creates its child task,
 * menu object and animation record. pause_menu_destroy is its destructor. */
struct PauseMenu *pause_menu_init(struct PauseMenu *obj, u32 prio, const u8 *tag, u32 flags, s32 b, u32 flag)
{
    struct Task *child;

    task_insert(&obj->task, prio, tag);
    obj->task.vtable = gPauseMenuClass;
    obj->mode = flags;
    obj->keys = &gSys.keys[1];
    obj->savedKeyMask = gSys.keyMask;
    gSys.keyMask = KEYS_ALL;
    obj->savedKeyDelay = obj->keys->delay;
    obj->savedKeyInterval = obj->keys->interval;
    obj->keys->delay = 10;
    obj->keys->interval = 8;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    child = heap_new(sizeof(struct Task), 0, gHeapTagPauseMenuView, 1);
    task_insert(child, 8, gHeapTagPauseMenuView);
    child->vtable = gPauseMenuViewClass;
    obj->child = child;
    obj->fader =
        palette_fader_init(heap_new(0x5C, 0, gHeapTagPauseMenuFader, 1), 8, gHeapTagPauseMenuFader, 8);
    obj->spline = spline_path_clear(heap_new(0x10, 0, gHeapTagPauseMenuSpline, 1));
    obj->child->parent = &obj->task;
    return obj;
}

// Destructor of the window object built by pause_menu_init: blanks the display (DISPCNT,
// windows and blending off), frees the object's buffers, its owner, menu and child task,
// then removes the object itself from the task list.
void pause_menu_destroy(struct PauseMenu *obj, u32 flags)
{
    s32 j;
    void **buf88;
    s32 i;

    obj->task.vtable = gPauseMenuClass;
    REG_BUF_DISPCNT = 0;
    REG_BUF_WININ = 0;
    REG_BUF_WINOUT = 0;
    REG_BUF_BLDCNT = 0;
    for (i = 10; i >= 0; i--)
    {
        if (obj->pageMaps[i] != NULL)
            heap_delete_array(obj->pageMaps[i]);
    }
    if (GAME_FLAG(FLAG_MAP) << 24 != 0 && obj->mode == PAUSE_MODE_PLAYER && obj->mapPicture != NULL)
        map_picture_destroy(obj->mapPicture, 3);
    if (obj->script != NULL)
        menu_script_destroy(obj->script, 3);
    sprites_free();
    buf88 = (void **)&obj->layers;
    for (j = 1; j >= 0; j--)
    {
        if (obj->labelGfx[j] != NULL)
            heap_delete_array(obj->labelGfx[j]);
    }
    if (obj->tweens != NULL)
        heap_delete_array(obj->tweens);
    if (*buf88 != NULL)
        heap_delete_array(*buf88);
    if (obj->lineTable != NULL)
        heap_delete_array(obj->lineTable);
    if (obj->textMap != NULL)
        heap_delete_array(obj->textMap);
    heap_delete(obj->spline);
    if (obj->fader != NULL)
        palette_fader_destroy(obj->fader, 3);
    if (obj->child != NULL)
        task_remove(obj->child, 3);
    task_remove(&obj->task, flags);
}

extern u16 *gCircleWindowLines;
extern const u8 gHeapTagPauseMenuTextMap[];
extern const u8 gHeapTagPauseMenuLineTable[];
extern const u8 gHeapTagPauseMenuLayers[];
extern const u8 gHeapTagPauseMenuTweens[];
extern const u8 gHeapTagPauseMenuLabel[];
extern const u8 gHeapTagPauseMenuGfx[];
extern const u8 gHeapTagPauseMenuScript[];
extern const u8 gHeapTagPauseMenuMap[];
extern const u8 gHeapTagPauseMenuPage[];
extern const struct PauseMenuScript gPauseMenuScripts[];
extern const struct MapPlace gMapPlaces[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern const u8 gPauseMenuMapFiles[];

/* Fills a menu tab's item list; the items tab (mode 0) accepts both item flags. */
static inline u8 menu_items(u8 mode, u8 *out)
{
    return item_list_fill(out, mode == 0 ? 3 : 1, mode);
}

/* Name text of a map layout (gMapPlaces) */
static inline u8 *map_place_name(u16 layout)
{
    return area_name(gMapPlaces[layout].text);
}

/* Steps the menu window object through its states: sets up its buffers, menu lists,
 * graphics and map labels, then runs the open menu. */
void pause_menu_step(struct PauseMenu *obj)
{
    struct Room *room = (struct Room *)obj->task.parent;
    s32 size;
    u8 ids[16];

    switch (obj->task.state)
    {
    case 0:
        MEM_FILL(0, (void *)0x06000000, 0x10000);
        {
            u16 **slot = &obj->textMap;
            *slot = heap_new_array(0x800, 1, gHeapTagPauseMenuTextMap, 1);
        }
        {
            void **slot = &obj->lineTable;
            *slot = heap_new_array(0x140, 1, gHeapTagPauseMenuLineTable, 1);
        }
        gCircleWindowLines = gCircleWindowNext = obj->lineTable;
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
                gCircleWindowNext[i] = win;
            }
        }
        gCircleWindowNext = gCircleWindowLines;
        {
            struct BgLayer **slot = &obj->layers;
            *slot = heap_new_array(0x40, 1, gHeapTagPauseMenuLayers, 1);
        }
        {
            struct TweenEntry **slot = &obj->tweens;
            *slot = heap_new_array(0x300, 1, gHeapTagPauseMenuTweens, 1);
        }
        if (obj->mode == PAUSE_MODE_PLAYER)
        {
            obj->page = PAUSE_PAGE_OVERVIEW;
            obj->row = 0;
            obj->rowCount = GAME_FLAG(FLAG_MAP) ? 4 : 3;
        }
        else
        {
            obj->page = gPauseMenuScripts[obj->mode].page;
            switch (obj->page)
            {
            case PAUSE_PAGE_OVERVIEW:
                obj->row = 0;
                break;
            case PAUSE_PAGE_ITEMS:
                obj->row = 0;
                break;
            }
            obj->rowCount = GAME_FLAG(FLAG_MAP) ? 4 : 3;
        }
        obj->slideSpeed = 1;
        obj->slidePhase = 0;
        obj->redraw = 0;
        obj->redrawStep = 0;
        obj->transActive = 0;
        obj->transTicks = 0;
        obj->itemCount[0] = menu_items(0, obj->items);
        obj->itemCount[1] = menu_items(1, obj->keyItems);
        obj->itemCount[2] = menu_items(2, &obj->keyItems[52]);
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
        obj->gearCount[0] = gear_list_fill(0, obj->pants, 0);
        obj->gearCount[1] = gear_list_fill(1, obj->badges, 0);
        obj->gearCount[2] = gear_list_fill(2, obj->accessories, 0);
        obj->statusBro = 0;
        obj->statusState = 0;
        obj->busy = 0;
        obj->mapForm = 0;
        if (GAME_FLAG(FLAG_MAP) && obj->mode == PAUSE_MODE_PLAYER)
        {
            u32 **fonts = get_font(1);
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
                        if (read_var(VAR_MAP_GOAL) == 0 || obj->area[room->leader] == read_var(VAR_MAP_GOAL))
                        {
                            obj->labelGfx[n] = NULL;
                            break;
                        }
                        if (obj->area[room->leader] == 0x35 && read_var(VAR_MAP_GOAL) == 0x10)
                        {
                            obj->labelGfx[n] = NULL;
                            break;
                        }
                        if (obj->area[room->leader] == 2 && read_var(VAR_MAP_GOAL) == 3)
                        {
                            obj->labelGfx[n] = NULL;
                            break;
                        }
                        text = area_name(gMapPlaces[read_var(VAR_MAP_GOAL)].text);
                    }
                    else
                    {
                        text = room_area_name(room->room);
                    }
                    while (*text != 0)
                    {
                        do
                        {
                            c = *text++;
                        } while (c == 0xFF);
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
                        obj->labelWidth[n] += ((fonts[font][(c / 8) + 1] >> ((c & 7) * 4)) & 0xF) + 1;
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
                            *slot =
                                heap_new_array(obj->labelWidth[n] * 8 + 0x20, 1, gHeapTagPauseMenuLabel, 1);
                            dst = ((u32)*slot + 0x1F) & ~0x1F;
                        }
                        if (n != 0)
                            text = map_place_name(read_var(VAR_MAP_GOAL));
                        else
                            text = room_area_name(room->room);
                        draw_text_line((void *)dst, obj->labelWidth[n] >> 3, 0, 0, text, 2);
                    }
                }
                if (obj->labelGfx[0] != NULL)
                {
                    obj->labelX[0] = gMapPlaces[obj->area[room->leader]].x;
                    if (obj->labelX[0] + obj->labelWidth[0] > 0xEF)
                        obj->labelX[0] = 0xEF - obj->labelWidth[0];
                    obj->labelY[0] = gMapPlaces[obj->area[room->leader]].y + 4;
                    if (obj->labelY[0] + 0x10 > 0x9F)
                        obj->labelY[0] = gMapPlaces[obj->area[room->leader]].y - 4;
                }
                if (obj->labelGfx[1] != NULL)
                {
                    obj->labelX[1] = gMapPlaces[read_var(VAR_MAP_GOAL)].x;
                    if (obj->labelX[1] + obj->labelWidth[1] > 0xEF)
                        obj->labelX[1] = 0xEF - obj->labelWidth[1];
                    obj->labelY[1] = gMapPlaces[read_var(VAR_MAP_GOAL)].y + 4;
                    if (obj->labelY[1] + 0xC > 0x9F)
                        obj->labelY[1] = gMapPlaces[read_var(VAR_MAP_GOAL)].y - 4;
                    if (obj->labelY[1] - obj->labelY[0] > -12 && obj->labelY[1] - obj->labelY[0] < 12)
                    {
                        if (obj->labelY[0] < 0x50)
                        {
                            if (obj->labelY[1] < obj->labelY[0])
                                obj->labelY[0] += 12;
                            else
                                obj->labelY[1] += 12;
                        }
                        else if (obj->labelY[1] < obj->labelY[0])
                            obj->labelY[1] -= 12;
                        else
                            obj->labelY[0] -= 12;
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
                obj->marks[i] = NULL;
            obj->mark = NULL;
            for (j = 0; j < 4; j++)
                obj->starPieces[j] = NULL;
            for (k = 0; k < 7; k++)
                obj->neonEggs[k] = NULL;
        }
        obj->blendLo = 0;
        obj->blendHi = 4;
        obj->waveFlag = 0;
        obj->waveTimer = 0;
        obj->slideMax = 0;
        obj->task.state = 1;
        break;
    case 1:
        gUnpackMode = NULL;
        gSys.palMask = 0;
        obj->packed = menu_gfx_get(0, NULL);
        obj->gfxSize = read_packed_length(obj->packed);
        obj->work = heap_alloc_block(1, obj->gfxSize, gHeapTagPauseMenuGfx);
        gRamDecompressRoutine(obj->packed, obj->work);
        obj->packed = menu_gfx_get(gSys.lang + 1, NULL);
        unpack_to(obj->packed, obj->work + 0x1400, 0);
        obj->task.state = 2;
        break;
    case 2:
        CpuCopy32(obj->work, (void *)0x06010400, obj->gfxSize);
        heap_free(obj->work);
        obj->task.state = 3;
        break;
    case 3:
        sprites_init(obj->gfxSize + 0x400, 0, 0, 0);
        obj->task.state = 4;
        break;
    case 4:
        pause_menu_create_sprites(obj);
        obj->task.state = 5;
        break;
    case 5:
    {
        struct MenuScript *script = menu_script_init(
            heap_new(sizeof(struct MenuScript), 0, gHeapTagPauseMenuScript, 0), 7, gHeapTagPauseMenuScript);

        obj->script = script;
        script->task.parent = &obj->task;
        MEM_FILL(0, (void *)0x06008000, 0x4000);
        obj->textHeap =
            menu_script_init_text(obj->script, 0, 0xF, 0x06008000, 0x4B00, obj->textMap, 0, 0x7000, 0xF, 0);
        obj->redraw = 3;
        pause_texts_redraw(obj);
        if (!GAME_FLAG(FLAG_MAP) || obj->mode != PAUSE_MODE_PLAYER)
            obj->task.state = 7;
        else
            obj->task.state = 6;
        break;
    }
    case 6:
        obj->mapPicture = map_picture_init(heap_new(sizeof(struct MapPicture), 0, gHeapTagPauseMenuMap, 1), 8,
                                           gHeapTagPauseMenuMap, 0x200, 7);
        obj->task.state = 7;
        break;
    case 7:
        obj->vramEnd = 0;
        obj->packed = menu_gfx_get(0xD, NULL);
        obj->mapSize = read_packed_length(obj->packed);
        obj->work = heap_alloc_block(1, obj->mapSize, gHeapTagPauseMenuGfx);
        gRamDecompressRoutine(obj->packed, obj->work);
        obj->packed = menu_gfx_get(gSys.lang + 0xE, NULL);
        unpack_to(obj->packed, obj->work + 0x3800, 0);
        obj->task.state = 8;
        break;
    case 8:
        CpuCopy32(obj->work, (void *)(obj->vramEnd + 0x06000000), obj->mapSize);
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

        memcpy(ids, gPauseMenuMapFiles, 0x10);
        k = 0;
        for (i = 0; i <= 2; i++)
        {
            obj->packed = menu_gfx_get(ids[i], NULL);
            obj->bgBase[i] = obj->vramEnd;
            MEM_FILL(0, (void *)(obj->vramEnd + 0x06000000), 0x800);
            obj->mapSize = unpack_to(obj->packed, (void *)(obj->vramEnd + 0x06000000), 0);
            obj->vramEnd += obj->mapSize;
            if (UMOD(obj->vramEnd, 0x800) != 0)
                obj->vramEnd = (UDIV(obj->vramEnd, 0x800) << 11) + 0x800;
        }
        for (i = 0; i <= 10; i++, k++)
        {
            u32 offset = i * sizeof obj->pageMaps[0];
            u8 *slots = (u8 *)&obj->pageMaps;
            void **slot = (void **)(slots + offset);

            *slot = heap_new_array(0x800, 1, gHeapTagPauseMenuPage, 1);
            if (i == 10)
            {
                if (GAME_FLAG(FLAG_BADGES))
                    i = 11;
                if (GAME_FLAG(FLAG_ACCESSORIES))
                    i++;
            }
            obj->packed = menu_gfx_get(ids[i + 3], NULL);
            obj->mapSize = unpack_to(obj->packed, obj->pageMaps[k], 0);
        }
        obj->task.state = 10;
        break;
    }
    case 10:
        if (!gSys.gbPlayer)
            obj->packed = menu_gfx_get(0x13, &size);
        else
            obj->packed = menu_gfx_get(0x14, &size);
        CpuCopy32(obj->packed, BG_PALETTE(0), size);
        gSys.bgPalDirty = 0xFFFF;
        REG_BUF_BG0VOFS = 0xE0;
        REG_BUF_BG1HOFS = obj->layers[2].x = 0;
        REG_BUF_BG1VOFS = obj->layers[2].pos = 0;
        REG_BUF_BG2HOFS = obj->layers[1].x = 0;
        REG_BUF_BG2VOFS = obj->layers[1].pos = 0;
        REG_BUF_BG3HOFS = obj->layers->x = 0;
        REG_BUF_BG3VOFS = obj->layers->pos = 0x60;
        REG_BUF_BG0CNT = (obj->bgBase[2] >> 11) << 8;
        REG_BUF_BG3CNT = PAUSE_BGCNT(obj->bgBase[0], 3);
        REG_BUF_BG2CNT = PAUSE_BGCNT(obj->bgBase[1], 2);
        obj->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
        REG_BUF_WIN0H = 0xF0;
        REG_BUF_WIN0V = 0x90A0;
        REG_BUF_WININ = 0x3F;
        REG_BUF_WINOUT = 0x1F00;
        REG_BUF_BLDCNT = 0x1E41;
        REG_BUF_BLDALPHA = (obj->blendHi << 8) | obj->blendLo;
        obj->task.state = 11;
        break;
    case 11:
        if (gUnpackQueueCount != 0)
            break;
        if (GAME_FLAG(FLAG_MAP) && obj->mode == PAUSE_MODE_PLAYER)
        {
            if (obj->mapPicture->phase != 0)
                break;
            CpuCopy32(obj->mapPicture->paletteBuf, BG_PALETTE(7), 0xA0);
            gSys.bgPalDirty = 0xFFFF;
        }
        gUnpackMode = decompress_routine_tail;
        obj->task.state = 14;
        obj->redraw = 1;
        if (obj->mode != PAUSE_MODE_PLAYER)
        {
            menu_script_start(obj->script, (u32)gPauseMenuScripts[obj->mode].script0);
            obj->task.state = 19;
        }
        break;
    case 14:
        if (obj->pageTitle->flags.bits.hold)
        {
            play_sound(SE_MENU_OPEN, -1);
            pause_fade_in(obj);
            obj->pageTitle->flags.bits.hold = 0;
            obj->waveFlag = 1;
        }
        obj->task.state = 15;
        break;
    case 15:
        if (obj->pageTitle->flags.bits.animDone)
        {
            sprite_turn_off(obj->pageTitle);
            obj->waveFlag = 0;
            REG_BUF_WININ = 0x1B;
            REG_BUF_WINOUT = 0x1F;
            pause_transition_step(obj);
            obj->task.state = 16;
        }
        break;
    case 12:
        if (obj->busy != 1)
            pause_fade_in(obj);
        obj->task.state = 13;
        break;
    case 13:
        if (pause_fade_busy(obj) == 0)
            obj->task.state = 16;
        break;
    case 16:
        switch (pause_menu_input(obj))
        {
        case 1:
            break;
        case 2:
            obj->task.state = 20;
            break;
        }
        break;
    case 19:
        if (menu_script_mode(obj->script) == 1)
        {
            obj->task.state = 14;
            menu_script_start(obj->script, (u32)gPauseMenuScripts[obj->mode].script4);
        }
        break;
    case 20:
        pause_fade_out(obj);
        obj->task.state = 21;
        break;
    case 21:
        if (pause_fade_busy(obj) == 0)
        {
            if (obj->page == PAUSE_PAGE_GEAR)
            {
                set_irq_callback(2, NULL);
                DmaStop(0);
            }
            BG_PALETTE(0)[0] = 0;
            gSys.bgPalDirty = 1;
            gSys.keyMask = obj->savedKeyMask;
            obj->keys->delay = obj->savedKeyDelay;
            obj->keys->interval = obj->savedKeyInterval;
            if (obj != NULL)
                pause_menu_destroy(obj, 3);
            task_resume(&room->task);
        }
        break;
    }
}
