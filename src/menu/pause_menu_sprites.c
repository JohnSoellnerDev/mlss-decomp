/* The sprites of the pause menu, made anew for each page. */

#include "global.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "menu/menu_sprites.h"
#include "menu/pause_menu_input.h"
#include "menu/pause_menu_sprites.h"
#include "script/script_vars.h"
#include "struct/game_vars.h"
#include "struct/items.h"
#include "struct/party.h"
#include "struct/pause_menu.h"
#include "struct/room.h"
#include "struct/sprite.h"

extern const struct MapPlace gMapPlaces[];

/* Creates the sprites of the menu: the cursor, the titles, the bros, the picture of the key item and what
 * stands on the map: the bros, the goal, the missing pieces of the Beanstar and neon eggs. */
void pause_menu_create_sprites(struct PauseMenu *menu)
{
    struct Room *room;
    s32 i;
    s32 k;

    room = (struct Room *)menu->task.parent;
    obj_palettes_load(5, PALETTES_PAUSE_MENU, 0, 0, 0, &menu->slotMask, -1);
    menu->cursor = sprite_new(5, SPRITE_PAUSE_MENU, 1, -1, -1, -1, -1);

    sprite_set_anim(menu->cursor, 0, -1, NULL, 0);
    sprite_turn_on(menu->cursor);
    if (menu->mode != PAUSE_MODE_PLAYER)
    {
        if (menu->page == PAUSE_PAGE_OVERVIEW)
        {
            menu->cursor->x = 24;
            menu->cursor->y = PAUSE_ROW_Y(menu);
            SPRITE_SET_PRIORITIES(menu->cursor, 1);
        }
    }
    else
    {
        menu->cursor->x = 24;
        menu->cursor->y = PAUSE_ROW_Y(menu);
        SPRITE_SET_PRIORITIES(menu->cursor, 1);
    }

    menu->cursor->depth = MENU_SPRITE_DEPTH;
    SPRITE_PLAIN(menu->cursor);

    menu->title = sprite_new(5, SPRITE_PAUSE_MENU, 1, -1, -1, -1, -1);

    if (menu->mode != PAUSE_MODE_PLAYER && menu->page != PAUSE_PAGE_OVERVIEW)
        sprite_set_anim(menu->title, menu->page + 1, -1, NULL, 0);
    else
        sprite_set_anim(menu->title, 1, -1, NULL, 0);

    sprite_turn_on(menu->title);
    menu->title->x = 24;

    if (menu->mode != PAUSE_MODE_PLAYER && menu->page != PAUSE_PAGE_OVERVIEW)
    {
        menu->title->y = 16;
        menu->title->flags.hold = 1;
    }
    else
    {
        menu->title->y = PAUSE_ROW_Y(menu);
    }

    menu->title->depth = MENU_SPRITE_DEPTH;
    SPRITE_SET_PRIORITIES(menu->title, 1);
    SPRITE_PLAIN(menu->title);

    menu->badge = sprite_new(5, SPRITE_PAUSE_MENU, 1, -1, -1, -1, -1);
    sprite_set_anim(menu->badge, 6, -1, NULL, 0);
    MENU_SPRITE_PLACE(menu->badge, 108, 16, 0)
    menu->badge->flags.mode = ANIM_VANISH;

    if (GAME_FLAG(FLAG_MAP) && menu->mode == PAUSE_MODE_PLAYER && menu->mapNames != NO_MAP)
    {
        obj_palettes_load(7, PALETTES_MAP_BROS, 0, 0, 0, &menu->slotMask, -1);

        for (i = 0; i < 2; i++)
        {
            menu->marks[i] = sprite_new(7, SPRITE_MAP_BRO, 1, -1, -1, -1, -1);

            if ((read_var(VAR_MAP_GOAL) == PLACE_GUFFAWHA_RUINS ||
                 read_var(VAR_MAP_GOAL) == PLACE_LITTLE_FUNGITOWN_BACK) &&
                i == 0)
            {
                sprite_set_anim(menu->marks[i], 2, -1, NULL, 0);
            }
            else
            {
                sprite_set_anim(menu->marks[i], i, -1, NULL, 0);
            }

            if (read_var(VAR_MAP_GOAL) == PLACE_GUFFAWHA_RUINS && i == 0)
            {
                menu->marks[i]->x = gMapPlaces[PLACE_LITTLE_FUNGITOWN].x;
                menu->marks[i]->y = gMapPlaces[PLACE_LITTLE_FUNGITOWN].y;
            }
            else if (read_var(VAR_MAP_GOAL) == PLACE_LITTLE_FUNGITOWN_BACK && i == 0)
            {
                menu->marks[i]->x = gMapPlaces[PLACE_LITTLE_FUNGITOWN_BACK].x;
                menu->marks[i]->y = gMapPlaces[PLACE_LITTLE_FUNGITOWN_BACK].y;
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
                menu->marks[i]->depth = MENU_SPRITE_DEPTH - 0x1000; /* in front of the other */
            else
                menu->marks[i]->depth = MENU_SPRITE_DEPTH;

            SPRITE_SET_PRIORITIES(menu->marks[i], 0);
            SPRITE_PLAIN(menu->marks[i]);
        }

        obj_palettes_load(7, PALETTES_MAP_STAR_PIECES, 0, 0, 0, &menu->slotMask, -1);

        if ((read_var(VAR_STAR_PIECES) & THINGS_SEARCHED) != 0)
        {
            u8 bit = 1;
            s32 j;

            for (j = 0; j < 4; j++, bit <<= 1)
            {
                s32 slot = j + PLACE_STAR_PIECES;

                if ((read_var(VAR_STAR_PIECES) & bit) == 0)
                {
                    menu->starPieces[j] = sprite_new(7, SPRITE_MAP_STAR_PIECE, 1, -1, -1, -1, -1);
                    sprite_set_anim(menu->starPieces[j], j, -1, NULL, 0);
                    if (j == 0 && (read_var(VAR_STAR_PIECES) & FIRST_PIECE_MOVED))
                    {
                        menu->starPieces[j]->x =
                            gMapPlaces[slot + (PLACE_FIRST_PIECE_MOVED - PLACE_STAR_PIECES)].x;
                        menu->starPieces[j]->y =
                            gMapPlaces[slot + (PLACE_FIRST_PIECE_MOVED - PLACE_STAR_PIECES)].y;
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
        else if (read_var(VAR_MAP_GOAL) != 0 && read_var(VAR_MAP_GOAL) != PLACE_LITTLE_FUNGITOWN_BACK)
        {
            menu->mark = sprite_new(7, SPRITE_MAP_GOAL, 1, -1, -1, -1, -1);
            sprite_set_anim(menu->mark, 0, -1, NULL, 0);
            menu->mark->x = gMapPlaces[read_var(VAR_MAP_GOAL)].x;
            menu->mark->y = gMapPlaces[read_var(VAR_MAP_GOAL)].y;
            SPRITE_SET_PRIORITIES(menu->mark, 1);
            menu->mark->depth = MENU_SPRITE_DEPTH;
            SPRITE_PLAIN(menu->mark);
        }

        if (read_var(VAR_NEON_EGGS) & THINGS_SEARCHED)
        {
            u8 bit = 1;
            s32 j;

            obj_palettes_load(7, PALETTES_MAP_NEON_EGGS, 0, 0, 0, &menu->slotMask, -1);

            for (j = 0; j < 7; j++, bit <<= 1)
            {
                s32 slot = j + PLACE_NEON_EGGS;

                if ((read_var(VAR_NEON_EGGS) & bit) == 0)
                {
                    menu->neonEggs[j] = sprite_new(7, SPRITE_MAP_NEON_EGG, 1, -1, -1, -1, -1);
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

    obj_palettes_load(5, PALETTES_MENU_BROS, 0, 0, 0, &menu->slotMask, -1);

    if (!room->together && !room->switching)
    {
        if (room->leader == LEADER_MARIO)
            menu->bro = sprite_new(5, SPRITE_PAUSE_MARIO, 1, -1, -1, -1, -1);
        else
            menu->bro = sprite_new(5, SPRITE_PAUSE_LUIGI, 1, -1, -1, -1, -1);
    }
    else
    {
        menu->bro = sprite_new(5, SPRITE_PAUSE_BROS, 1, -1, -1, -1, -1);
    }

    sprite_set_anim(menu->bro, 1, -1, NULL, 0);
    MENU_SPRITE_PLACE(menu->bro, 40, 46, 1)

    if (menu->itemCount[1] != 0)
    {
        menu->item = sprite_new(7, gKeyItemTable[menu->keyItems[menu->itemPick[menu->itemList]]].sprite, 1,
                                -1, -1, -1, -1);
        sprite_set_anim(menu->item, gKeyItemTable[menu->keyItems[menu->itemPick[menu->itemList]]].anim, -1,
                        NULL, 0);
        MENU_SPRITE_PLACE(menu->item, 200, 52, 1)
    }

    for (k = 0; k < 2; k++)
    {
        if (gPartySpriteRecs[k].spriteId == 0 || (!room->together && !room->switching && room->leader != k))
        {
            obj_palettes_load(5, PALETTES_MENU_BROS, 0, 0, 0, &menu->slotMask, -1);
            menu->bros[k] = sprite_new(5, SPRITE_MISSING_BRO, 1, -1, -1, -1, -1);
            sprite_set_anim(menu->bros[k], k, -1, NULL, 0);
            MENU_SPRITE_SHOW(menu->bros[k], 204 - k * 96, 80, 3)
        }
        else
        {
            obj_palettes_load(0, sprite_entry(0, gPartySpriteRecs[k].spriteId)->paletteId, 0, 0, 0,
                              &menu->slotMask, -1);
            menu->bros[k] = sprite_new(0, gPartySpriteRecs[k].spriteId, 1, -1, -1, -1, -1);
            sprite_set_anim(menu->bros[k], gPartySpriteRecs[k].anim, -1, NULL, 0);
            sprite_set_anim(menu->bros[k], gPartySpriteRecs[k].anim, gPartySpriteRecs[k].frame, NULL, 0);
            MENU_SPRITE_SHOW(menu->bros[k], 204 - k * 96, 80, 3)
            menu->bros[k]->flags.hold = 1;

            menu->bros[k]->flags.mode = ANIM_HOLD_LAST;
        }
    }

    menu->pageTitle = sprite_new(5, SPRITE_PAUSE_PAGE_TITLE, 1, -1, -1, -1, -1);
    sprite_set_anim(menu->pageTitle, 0, -1, NULL, 0);
    MENU_SPRITE_SHOW(menu->pageTitle, 120, 32, 0)
    menu->pageTitle->flags.mode = ANIM_HOLD_LAST;
    menu->pageTitle->flags.hold = 1;
    sprites_step_anims();
    sprites_draw();
    SORT_OAM_NODES();
}
