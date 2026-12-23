/* agbcc: -fno-builtin */
/* The sprites of the pause menu, made anew for each page. */

#include "global.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "menu/pause_menu_input.h"
#include "menu/pause_menu_sprites.h"
#include "script/script_vars.h"
#include "struct/game_vars.h"
#include "struct/items.h"
#include "struct/party.h"
#include "struct/pause_menu.h"
#include "struct/room.h"
#include "struct/sprite.h"

#define MENU_SPRITE_DEPTH 0xEFFF

extern const struct MapPlace gMapPlaces[];

/* Creates the sprites of the menu: the cursor, the titles, the bros, the picture of the key item and what
 * stands on the map: the bros, the goal, the missing pieces of the Beanstar and neon eggs. */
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
