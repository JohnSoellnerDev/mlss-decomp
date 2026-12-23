/* agbcc: -fno-builtin */
/* The gear of the bros (putting it on, the lists of it) and the pause menu itself: opening, loading and closing it */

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
#include "struct/menu_sound.h"
#include "struct/task.h"
#include "struct/field_map.h"
#include "struct/map_picture.h"
#include "struct/items.h"
#include "struct/palette_fader.h"
#include "struct/spline_path.h"

/* Puts a piece of gear on a bro and works out his stats. Returns 0 if he cannot wear it, or the other bro wears the only
   one. With probeOnly set it only finds that out. */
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

/* Lists the gear of one kind that the bros have, with skipWorn only what nobody wears. The rest of the list is filled up
   with GEAR_NONE. Returns how many there are; out may be NULL. */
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

/* What the first bonus of the gear a bro wears does (GearRow.stat1), or GEAR_NONE */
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

/* The same for the second bonus; accessories have only this one. */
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

/* HP or BP after an item that gives `amount` of them, or a share of the most (ITEM_AMOUNT_...) */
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

extern const u8 gPauseMenuClass[];
extern const u8 gHeapTagPauseMenuView[];
extern const u8 gHeapTagPauseMenuFader[];
extern const u8 gHeapTagPauseMenuSpline[];

/* Opens the pause menu. It changes the repeat of the keys until it is closed. */
struct PauseMenu *pause_menu_init(struct PauseMenu *menu, u32 prio, const u8 *tag, u32 flags, s32 b, u32 flag)
{
    struct Task *child;

    task_insert(&menu->task, prio, tag);
    menu->task.vtable = gPauseMenuClass;
    menu->mode = flags;
    menu->keys = &gSys.keys[1];
    menu->savedKeyMask = gSys.keyMask;
    gSys.keyMask = KEYS_ALL;
    menu->savedKeyDelay = menu->keys->delay;
    menu->savedKeyInterval = menu->keys->interval;
    menu->keys->delay = 10;
    menu->keys->interval = 8;
    REG_BUF_DISPCNT = 0;
    REG_BUF_BLDCNT = 0;
    child = heap_new(sizeof(struct Task), 0, gHeapTagPauseMenuView, 1);
    task_insert(child, 8, gHeapTagPauseMenuView);
    child->vtable = gPauseMenuViewClass;
    menu->child = child;
    menu->fader = palette_fader_init(heap_new(sizeof(struct PaletteFader), 0, gHeapTagPauseMenuFader, 1), 8,
                                     gHeapTagPauseMenuFader, 8);
    menu->spline = spline_path_clear(heap_new(sizeof(struct SplinePath), 0, gHeapTagPauseMenuSpline, 1));
    menu->child->parent = &menu->task;
    return menu;
}

void pause_menu_destroy(struct PauseMenu *menu, u32 flags)
{
    s32 j;
    void **buf88;
    s32 i;

    menu->task.vtable = gPauseMenuClass;
    REG_BUF_DISPCNT = 0;
    REG_BUF_WININ = 0;
    REG_BUF_WINOUT = 0;
    REG_BUF_BLDCNT = 0;
    for (i = 10; i >= 0; i--)
    {
        if (menu->pageMaps[i] != NULL)
            heap_delete_array(menu->pageMaps[i]);
    }
    if (GAME_FLAG(FLAG_MAP) << 24 != 0 && menu->mode == PAUSE_MODE_PLAYER && menu->mapPicture != NULL)
        map_picture_destroy(menu->mapPicture, 3);
    if (menu->script != NULL)
        menu_script_destroy(menu->script, 3);
    sprites_free();
    buf88 = (void **)&menu->layers;
    for (j = 1; j >= 0; j--)
    {
        if (menu->labelGfx[j] != NULL)
            heap_delete_array(menu->labelGfx[j]);
    }
    if (menu->tweens != NULL)
        heap_delete_array(menu->tweens);
    if (*buf88 != NULL)
        heap_delete_array(*buf88);
    if (menu->lineTable != NULL)
        heap_delete_array(menu->lineTable);
    if (menu->textMap != NULL)
        heap_delete_array(menu->textMap);
    heap_delete(menu->spline);
    if (menu->fader != NULL)
        palette_fader_destroy(menu->fader, 3);
    if (menu->child != NULL)
        task_remove(menu->child, 3);
    task_remove(&menu->task, flags);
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

/* Lists a bag, also the items that are of no use here. */
static inline u8 menu_items(u8 bag, u8 *out)
{
    return item_list_fill(out, bag == BAG_ITEMS ? ITEM_ANYWHERE : ITEM_IN_FIELD, bag);
}

/* Name text of a map layout (gMapPlaces) */
static inline u8 *map_place_name(u16 layout)
{
    return area_name(gMapPlaces[layout].text);
}

/* One frame of the pause menu: loads its lists, graphics and maps in several steps, then runs the page that is open. */
void pause_menu_step(struct PauseMenu *menu)
{
    struct Room *room = (struct Room *)menu->task.parent;
    s32 size;
    u8 ids[16];

    switch (menu->task.state)
    {
    case PAUSE_SETUP:
        MEM_FILL(0, BG_TILES(0, 0), 0x10000);
        {
            u16 **slot = &menu->textMap;

            *slot = heap_new_array(0x800, 1, gHeapTagPauseMenuTextMap, 1);
        }
        {
            void **slot = &menu->lineTable;

            *slot = heap_new_array(SCREEN_HEIGHT * sizeof(u16), 1, gHeapTagPauseMenuLineTable, 1);
        }
        gCircleWindowLines = gCircleWindowNext = menu->lineTable;
        {
            s32 i;

            for (i = 0; i < SCREEN_HEIGHT; i++)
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
            struct BgLayer **slot = &menu->layers;

            *slot = heap_new_array(PAUSE_LAYERS * sizeof(struct BgLayer), 1, gHeapTagPauseMenuLayers, 1);
        }
        {
            struct TweenEntry **slot = &menu->tweens;

            *slot = heap_new_array(PAUSE_TWEENS * sizeof(struct TweenEntry), 1, gHeapTagPauseMenuTweens, 1);
        }
        if (menu->mode == PAUSE_MODE_PLAYER)
        {
            menu->page = PAUSE_PAGE_OVERVIEW;
            menu->row = 0;
            menu->rowCount = GAME_FLAG(FLAG_MAP) ? 4 : 3;
        }
        else
        {
            menu->page = gPauseMenuScripts[menu->mode].page;
            switch (menu->page)
            {
            case PAUSE_PAGE_OVERVIEW:
                menu->row = 0;
                break;
            case PAUSE_PAGE_ITEMS:
                menu->row = 0;
                break;
            }
            menu->rowCount = GAME_FLAG(FLAG_MAP) ? 4 : 3;
        }
        menu->slideSpeed = 1;
        menu->slidePhase = 0;
        menu->redraw = PAUSE_REDRAW_NONE;
        menu->redrawStep = 0;
        menu->transActive = 0;
        menu->transTicks = 0;
        menu->itemCount[BAG_ITEMS] = menu_items(BAG_ITEMS, menu->items);
        menu->itemCount[BAG_KEY_ITEMS] = menu_items(BAG_KEY_ITEMS, menu->keyItems);
        menu->itemCount[BAG_BEANS] = menu_items(BAG_BEANS, &menu->keyItems[sizeof(menu->keyItems)]);
        menu->itemList = BAG_ITEMS;
        {
            s32 i;

            for (i = 0; i < BAGS; i++)
            {
                menu->itemPick[i] = 0;
                menu->itemRow[i] = 0;
            }
        }
        {
            s32 i;

            for (i = 0; i < BAGS; i++)
            {
                if (menu->itemCount[i] != 0)
                {
                    menu->itemList = i;
                    break;
                }
            }
        }
        menu->rebuildItem = 0;
        menu->reelMode = STAT_REEL_ROLLS;
        menu->reelStat = 0;
        menu->reelPrev = 0;
        menu->reelTimer = 0;
        menu->gearList = GEAR_PANTS;
        menu->gearBro = 0;
        menu->gearState = PAUSE_BRO_SHOWN;
        menu->gearSwap = 0;
        menu->gearCursor = 0x2D;
        menu->gearScroll = 0;
        menu->gearCount[GEAR_PANTS] = gear_list_fill(GEAR_PANTS, menu->pants, 0);
        menu->gearCount[GEAR_BADGES] = gear_list_fill(GEAR_BADGES, menu->badges, 0);
        menu->gearCount[GEAR_ACCESSORIES] = gear_list_fill(GEAR_ACCESSORIES, menu->accessories, 0);
        menu->statusBro = 0;
        menu->statusState = PAUSE_BRO_SHOWN;
        menu->busy = 0;
        menu->mapForm = 0;
        if (GAME_FLAG(FLAG_MAP) && menu->mode == PAUSE_MODE_PLAYER)
        {
            u32 **fonts = get_font(1);
            u8 *text;
            s32 n;
            s32 c;
            s32 font;

            menu->area[room->leader] = gAreaEntryTable[room->room].layout;
            if (room->together || room->leftBro == 0x1F)
                menu->area[1 - room->leader] = gAreaEntryTable[room->room].layout;
            else
                menu->area[1 - room->leader] = gAreaEntryTable[room->leftBroRoom].layout;
            if (menu->area[room->leader] == 0)
            {
                menu->mapForm = 0xFF;
            }
            else
            {
                for (n = 0; n < 2; n++)
                {
                    menu->labelWidth[n] = 0;
                    if (n != 0)
                    {
                        if (read_var(VAR_MAP_GOAL) == 0 || menu->area[room->leader] == read_var(VAR_MAP_GOAL))
                        {
                            menu->labelGfx[n] = NULL;
                            break;
                        }
                        if (menu->area[room->leader] == 0x35 && read_var(VAR_MAP_GOAL) == 0x10)
                        {
                            menu->labelGfx[n] = NULL;
                            break;
                        }
                        if (menu->area[room->leader] == 2 && read_var(VAR_MAP_GOAL) == 3)
                        {
                            menu->labelGfx[n] = NULL;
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
                        menu->labelWidth[n] += ((fonts[font][(c / 8) + 1] >> ((c & 7) * 4)) & 0xF) + 1;
                    }
                    if (menu->labelWidth[n] == 0)
                    {
                        menu->labelGfx[n] = NULL;
                    }
                    else
                    {
                        u32 dst;

                        menu->labelWidth[n] = ((menu->labelWidth[n] + 7) & ~7) + 8;
                        {
                            /* the slot address is taken before the allocation, the tiles start
                               at the next 0x20 boundary of the block */
                            void **slot = menu->labelGfx;

                            slot += n;
                            *slot =
                                heap_new_array(menu->labelWidth[n] * 8 + 0x20, 1, gHeapTagPauseMenuLabel, 1);
                            dst = ALIGN_UP(*slot, 32);
                        }
                        if (n != 0)
                            text = map_place_name(read_var(VAR_MAP_GOAL));
                        else
                            text = room_area_name(room->room);
                        draw_text_line((void *)dst, menu->labelWidth[n] >> 3, 0, 0, text, 2);
                    }
                }
                if (menu->labelGfx[0] != NULL)
                {
                    menu->labelX[0] = gMapPlaces[menu->area[room->leader]].x;
                    if (menu->labelX[0] + menu->labelWidth[0] >= SCREEN_WIDTH)
                        menu->labelX[0] = 0xEF - menu->labelWidth[0];
                    menu->labelY[0] = gMapPlaces[menu->area[room->leader]].y + 4;
                    if (menu->labelY[0] + 0x10 >= SCREEN_HEIGHT)
                        menu->labelY[0] = gMapPlaces[menu->area[room->leader]].y - 4;
                }
                if (menu->labelGfx[1] != NULL)
                {
                    menu->labelX[1] = gMapPlaces[read_var(VAR_MAP_GOAL)].x;
                    if (menu->labelX[1] + menu->labelWidth[1] >= SCREEN_WIDTH)
                        menu->labelX[1] = 0xEF - menu->labelWidth[1];
                    menu->labelY[1] = gMapPlaces[read_var(VAR_MAP_GOAL)].y + 4;
                    if (menu->labelY[1] + 0xC >= SCREEN_HEIGHT)
                        menu->labelY[1] = gMapPlaces[read_var(VAR_MAP_GOAL)].y - 4;
                    if (menu->labelY[1] - menu->labelY[0] > -12 && menu->labelY[1] - menu->labelY[0] < 12)
                    {
                        if (menu->labelY[0] < SCREEN_HEIGHT / 2)
                        {
                            if (menu->labelY[1] < menu->labelY[0])
                                menu->labelY[0] += 12;
                            else
                                menu->labelY[1] += 12;
                        }
                        else if (menu->labelY[1] < menu->labelY[0])
                            menu->labelY[1] -= 12;
                        else
                            menu->labelY[0] -= 12;
                    }
                }
            }
        }
        else
        {
            menu->labelGfx[0] = NULL;
            menu->labelGfx[1] = NULL;
        }
        {
            s32 i, j, k;

            for (i = 0; i < 2; i++)
                menu->marks[i] = NULL;
            menu->mark = NULL;
            for (j = 0; j < 4; j++)
                menu->starPieces[j] = NULL;
            for (k = 0; k < 7; k++)
                menu->neonEggs[k] = NULL;
        }
        menu->blendLo = 0;
        menu->blendHi = 4;
        menu->waveFlag = 0;
        menu->waveTimer = 0;
        menu->slideMax = 0;
        menu->task.state = PAUSE_UNPACK_SPRITES;
        break;
    case PAUSE_UNPACK_SPRITES:
        gUnpackMode = NULL;
        gSys.palMask = 0;
        menu->packed = menu_gfx_get(MENU_GFX_SPRITES, NULL);
        menu->gfxSize = read_packed_length(menu->packed);
        menu->work = heap_alloc_block(1, menu->gfxSize, gHeapTagPauseMenuGfx);
        gRamDecompressRoutine(menu->packed, menu->work);
        menu->packed = menu_gfx_get(gSys.lang + MENU_GFX_SPRITES_LANG, NULL);
        unpack_to(menu->packed, menu->work + 0x1400, 0);
        menu->task.state = PAUSE_COPY_SPRITES;
        break;
    case PAUSE_COPY_SPRITES:
        CpuCopy32(menu->work, OBJ_TILES(0x20), menu->gfxSize);
        heap_free(menu->work);
        menu->task.state = PAUSE_INIT_SPRITES;
        break;
    case PAUSE_INIT_SPRITES:
        sprites_init(menu->gfxSize + 0x400, 0, 0, 0);
        menu->task.state = PAUSE_MAKE_SPRITES;
        break;
    case PAUSE_MAKE_SPRITES:
        pause_menu_create_sprites(menu);
        menu->task.state = PAUSE_MAKE_TEXTS;
        break;
    case PAUSE_MAKE_TEXTS:
    {
        struct MenuScript *script = menu_script_init(
            heap_new(sizeof(struct MenuScript), 0, gHeapTagPauseMenuScript, 0), 7, gHeapTagPauseMenuScript);

        menu->script = script;
        script->task.parent = &menu->task;
        MEM_FILL(0, BG_TILES(2, 0), 0x4000);
        menu->textHeap =
            menu_script_init_text(menu->script, 0, 0xF, 0x06008000, 0x4B00, menu->textMap, 0, 0x7000, 0xF, 0);
        menu->redraw = PAUSE_REDRAW_ALLOC;
        pause_texts_redraw(menu);
        if (!GAME_FLAG(FLAG_MAP) || menu->mode != PAUSE_MODE_PLAYER)
            menu->task.state = PAUSE_UNPACK_TILES;
        else
            menu->task.state = PAUSE_LOAD_MAP_PICTURE;
        break;
    }
    case PAUSE_LOAD_MAP_PICTURE:
        menu->mapPicture = map_picture_init(heap_new(sizeof(struct MapPicture), 0, gHeapTagPauseMenuMap, 1),
                                            8, gHeapTagPauseMenuMap, 0x200, 7);
        menu->task.state = PAUSE_UNPACK_TILES;
        break;
    case PAUSE_UNPACK_TILES:
        menu->vramEnd = 0;
        menu->packed = menu_gfx_get(MENU_GFX_PAUSE_BG, NULL);
        menu->mapSize = read_packed_length(menu->packed);
        menu->work = heap_alloc_block(1, menu->mapSize, gHeapTagPauseMenuGfx);
        gRamDecompressRoutine(menu->packed, menu->work);
        menu->packed = menu_gfx_get(gSys.lang + MENU_GFX_PAUSE_BG_LANG, NULL);
        unpack_to(menu->packed, menu->work + 0x3800, 0);
        menu->task.state = PAUSE_COPY_TILES;
        break;
    case PAUSE_COPY_TILES:
        CpuCopy32(menu->work, (void *)(menu->vramEnd + VRAM), menu->mapSize);
        heap_free(menu->work);
        menu->vramEnd += menu->mapSize;
        VRAM_END_ROUND_UP(menu);
        menu->task.state = PAUSE_LOAD_MAPS;
        break;
    case PAUSE_LOAD_MAPS:
    {
        s32 i;
        s32 k;

        memcpy(ids, gPauseMenuMapFiles, 0x10);
        k = 0;
        for (i = 0; i <= 2; i++)
        {
            menu->packed = menu_gfx_get(ids[i], NULL);
            menu->bgBase[i] = menu->vramEnd;
            MEM_FILL(0, (void *)(menu->vramEnd + VRAM), 0x800);
            menu->mapSize = unpack_to(menu->packed, (void *)(menu->vramEnd + VRAM), 0);
            menu->vramEnd += menu->mapSize;
            VRAM_END_ROUND_UP(menu);
        }
        for (i = 0; i <= 10; i++, k++)
        {
            u32 offset = i * sizeof menu->pageMaps[0];
            u8 *slots = (u8 *)&menu->pageMaps;
            void **slot = (void **)(slots + offset);

            *slot = heap_new_array(0x800, 1, gHeapTagPauseMenuPage, 1);
            if (i == 10)
            {
                if (GAME_FLAG(FLAG_BADGES))
                    i = 11;
                if (GAME_FLAG(FLAG_ACCESSORIES))
                    i++;
            }
            menu->packed = menu_gfx_get(ids[i + 3], NULL);
            menu->mapSize = unpack_to(menu->packed, menu->pageMaps[k], 0);
        }
        menu->task.state = PAUSE_SET_DISPLAY;
        break;
    }
    case PAUSE_SET_DISPLAY:
        if (!gSys.gbPlayer)
            menu->packed = menu_gfx_get(MENU_GFX_PAUSE_PALETTES, &size);
        else
            menu->packed = menu_gfx_get(MENU_GFX_PAUSE_PALETTES_GBPLAYER, &size);
        CpuCopy32(menu->packed, BG_PALETTE(0), size);
        gSys.bgPalDirty = 0xFFFF;
        REG_BUF_BG0VOFS = 0xE0;
        REG_BUF_BG1HOFS = menu->layers[2].x = 0;
        REG_BUF_BG1VOFS = menu->layers[2].pos = 0;
        REG_BUF_BG2HOFS = menu->layers[1].x = 0;
        REG_BUF_BG2VOFS = menu->layers[1].pos = 0;
        REG_BUF_BG3HOFS = menu->layers->x = 0;
        REG_BUF_BG3VOFS = menu->layers->pos = 0x60;
        REG_BUF_BG0CNT = (menu->bgBase[2] >> 11) << 8;
        REG_BUF_BG3CNT = PAUSE_BGCNT(menu->bgBase[0], 3);
        REG_BUF_BG2CNT = PAUSE_BGCNT(menu->bgBase[1], 2);
        menu->dispcnt = PAUSE_DISPCNT(DISPCNT_BG0_ON | DISPCNT_BG2_ON | DISPCNT_WIN0_ON);
        REG_BUF_WIN0H = 0xF0;
        REG_BUF_WIN0V = 0x90A0;
        REG_BUF_WININ = 0x3F;
        REG_BUF_WINOUT = 0x1F00;
        REG_BUF_BLDCNT = 0x1E41;
        REG_BUF_BLDALPHA = (menu->blendHi << 8) | menu->blendLo;
        menu->task.state = PAUSE_WAIT_UNPACK;
        break;
    case PAUSE_WAIT_UNPACK:
        if (gUnpackQueueCount != 0)
            break;
        if (GAME_FLAG(FLAG_MAP) && menu->mode == PAUSE_MODE_PLAYER)
        {
            if (menu->mapPicture->phase != 0)
                break;
            CpuCopy32(menu->mapPicture->paletteBuf, BG_PALETTE(7), 0xA0);
            gSys.bgPalDirty = 0xFFFF;
        }
        gUnpackMode = decompress_routine_tail;
        menu->task.state = PAUSE_SHOW_TITLE;
        menu->redraw = PAUSE_REDRAW_TEXTS;
        if (menu->mode != PAUSE_MODE_PLAYER)
        {
            menu_script_start(menu->script, (u32)gPauseMenuScripts[menu->mode].script0);
            menu->task.state = PAUSE_RUN_SCRIPT;
        }
        break;
    case PAUSE_SHOW_TITLE:
        if (menu->pageTitle->flags.bits.hold)
        {
            play_sound(SE_MENU_OPEN, -1);
            pause_fade_in(menu);
            menu->pageTitle->flags.bits.hold = 0;
            menu->waveFlag = 1;
        }
        menu->task.state = PAUSE_WAIT_TITLE;
        break;
    case PAUSE_WAIT_TITLE:
        if (menu->pageTitle->flags.bits.animDone)
        {
            sprite_turn_off(menu->pageTitle);
            menu->waveFlag = 0;
            REG_BUF_WININ = 0x1B;
            REG_BUF_WINOUT = 0x1F;
            pause_transition_step(menu);
            menu->task.state = PAUSE_OPEN;
        }
        break;
    case PAUSE_FADE_IN:
        if (menu->busy != 1)
            pause_fade_in(menu);
        menu->task.state = PAUSE_WAIT_FADE_IN;
        break;
    case PAUSE_WAIT_FADE_IN:
        if (pause_fade_busy(menu) == 0)
            menu->task.state = PAUSE_OPEN;
        break;
    case PAUSE_OPEN:
        switch (pause_menu_input(menu))
        {
        case 1: /* never returned */
            break;
        case PAUSE_LEAVE:
            menu->task.state = PAUSE_FADE_OUT;
            break;
        }
        break;
    case PAUSE_RUN_SCRIPT:
        if (menu_script_mode(menu->script) == 1)
        {
            menu->task.state = PAUSE_SHOW_TITLE;
            menu_script_start(menu->script, (u32)gPauseMenuScripts[menu->mode].script4);
        }
        break;
    case PAUSE_FADE_OUT:
        pause_fade_out(menu);
        menu->task.state = PAUSE_CLOSE;
        break;
    case PAUSE_CLOSE:
        if (pause_fade_busy(menu) == 0)
        {
            if (menu->page == PAUSE_PAGE_GEAR)
            {
                set_irq_callback(IRQ_SLOT_VBLANK, NULL);
                DmaStop(0);
            }
            BG_PALETTE(0)[0] = 0;
            gSys.bgPalDirty = 1;
            gSys.keyMask = menu->savedKeyMask;
            menu->keys->delay = menu->savedKeyDelay;
            menu->keys->interval = menu->savedKeyInterval;
            if (menu != NULL)
                pause_menu_destroy(menu, 3);
            task_resume(&room->task);
        }
        break;
    }
}
