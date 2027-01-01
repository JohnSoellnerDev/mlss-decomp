/* The room's sprite task (objects and buttons), its triggers, and the star that breaks up the picture before
 * a battle. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/bros/bro_contacts.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bros_pair_move.h"
#include "field/bros/bros_state.h"
#include "field/field_map.h"
#include "field/field_map_load.h"
#include "field/hit_block.h"
#include "field/obj.h"
#include "field/obj_defs.h"
#include "field/obj_state.h"
#include "field/room_build.h"
#include "field/room_camera.h"
#include "field/room_change.h"
#include "field/room_sprites.h"
#include "field/room_state.h"
#include "field/room_update.h"
#include "field/shot.h"
#include "gfx/canvas.h"
#include "gfx/ring_wipe.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "script/field_script.h"
#include "script/script_vars.h"
#include "struct/anim_set.h"
#include "struct/battle_params.h"
#include "struct/bro_action.h"
#include "struct/bro_button.h"
#include "struct/bro_sprite.h"
#include "struct/canvas.h"
#include "struct/field_map.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/io_shadow.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/palette_fader.h"
#include "struct/party.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/task.h"

#define ICON_SWAP_FRAMES 9u /* the icons of the buttons change places */

u8 gShadowShapeTiles[] = {
#include "data/field/room_sprites/gShadowShapeTiles.inc"
};

u32 gTileBlock5x2Table[] = {
#include "data/field/room_sprites/gTileBlock5x2Table.inc"
};

u8 gPaletteGrayPink[] = {
#include "data/field/room_sprites/gPaletteGrayPink.inc"
};

/* Where the hammer's head is among the parts of the sprite, for each direction: a hit, one high up, and both
 * for mini Mario */
u8 gHammerHeadNodes[] = {
#include "data/field/room_sprites/gHammerHeadNodes.inc"
};

/* x and y of the front bro's button, of the other one's */
s16 gButtonIconPlaces[] = {
#include "data/field/room_sprites/gButtonIconPlaces.inc"
};

/* the same for each of 8 steps while they change places: x, y and 0 */
s16 gButtonIconSwapPlaces[] = {
#include "data/field/room_sprites/gButtonIconSwapPlaces.inc"
};

/* and its shape and size (attributes 0 and 1) */
u16 gButtonPictureAttrs[] = {
#include "data/field/room_sprites/gButtonPictureAttrs.inc"
};

/* x and y of the picture of an action (enum BroButton) in the frame */
s8 gButtonPictureOffsets[] = {
#include "data/field/room_sprites/gButtonPictureOffsets.inc"
};

#define BUTTON_PALETTE OAM_PALETTE(14)

static u16 *room_draw_button(Task *task, u16 *oam, s32 broIndex, u32 small);

/* ==========================================================================
 * Triggers: zones, objects and battles
 * ========================================================================== */

/* Starts what the bros have set off: the script of a zone, of a character or a sign, a battle with an enemy,
 * what comes out of a block, or a rock or barrel that breaks. Then keeps all positions for the next frame. */
void RoomTriggerTask::run()
{
    Room *room = (Room *)parent;
    FieldObj **entries;
    Bro *front;
    FieldObj *back;
    u32 stopped;
    RoomZone *zone;
    s32 i;
    u32 start;
    u32 remaining;
    u8 notLeader;

    /* during a transition the triggers wait */
    if (!room->inTransition)
    {
        /* a fade that has ended releases the palettes it used */
        if (room->fadeMode != FADE_NONE && !room->fade_running())
        {
            switch (room->fadeMode)
            {
            case FADE_OUT:
                gSys.palMask &= ~((room->fadedObjPalettes << 16) | room->fadedBgPalettes);

            /* fallthrough */
            case FADE_IN:
                room->fadedObjPalettes = 0;
                room->fadedBgPalettes = 0;
            }

            room->fadeMode = FADE_NONE;
        }

        /* the keys are not filtered again in this frame */
        room->keysFiltered = 0;
        entries = room->entries;
        front = room->front;
        back = room->back;
        stopped = 0;

        /* a zone waited for the end of what the bros did together */
        if (room->fastMoves)
        {
            stopped = room->pendingZone != 0;

            /* the bro's action is over: both bros are free again */
            if (front->button->actionSet <= ACTIONS_LOOK)
            {
                room->fastMoves = 0;
                room->front->busy = 0;
                if (room->back != NULL)
                    room->back->busy = 0;
            }

            /* a zone that waited starts its script now */
            if (room->pendingZone != 0 && !room->fastMoves)
            {
                room->script->start_event((room->zones[room->pendingZone != 1]->script[3] << 24) |
                                              (room->zones[room->pendingZone != 1]->script[2] << 16) |
                                              (room->zones[room->pendingZone != 1]->script[1] << 8) |
                                              room->zones[room->pendingZone != 1]->script[0],
                                          front->index, front->doing);
                room->pendingZone = 0;
            }
        }

        /* zones under the bros start their scripts, while the player steers */
        if (room->playerSteers != 0u && !stopped && !room->changingPlaces && !front->moveMode &&
            !back->moveMode)
        {
            RoomZone **zones;

            for (i = 0, zones = room->zones; i < 2; i++)
            {
                Bro *bro;
                BroButtonState *button;
                u32 zOffset;

                if (i == 0)
                    bro = room->front;
                else
                    bro = room->back;

                button = bro->button;

                /* while flying, the height of the bro does not count for his zone */
                if (room->flying)
                {
                    zOffset = bro->zOffset;
                    bro->zOffset = 0;
                }

                /* the zone under the bro; if there is none, the first water shot is looked at */
                zone = bro->find_zone(room->zoneTable);
                if (room->flying)
                    bro->zOffset = zOffset;
                if (zone == NULL)
                    zone = room->shots[0]->find_zone(room->zoneTable);

                if (zone != NULL)
                {
                    /* the trigger and the always bit of the zone decide when it starts */
                    u32 type = zone->trigger & 3;
                    u32 always = zone->z >> 7;

                    if ((type <= ZONE_INSIDE || room->test_keys(i)) &&
                        (always == 1 || bro->doing != bro->prevDoing ||
                         (room->zones[0] != zone && room->zones[1] != zone)))
                    {
                        if (!room->entering && !room->backApproaches &&
                            (always == 1 || !(room->flying || room->prevFlying)))
                        {
                            /* a zone can end the bro's action before its script starts */
                            u32 endsAction = zone->height >> 7;

                            if (button->actionSet > ACTIONS_LOOK && button->actionSet != ACTIONS_MINI &&
                                endsAction == 1)
                            {
                                room->bros_end_pair_move(0, 0);
                                room->pendingZone = endsAction << i;
                            }
                            else
                            {
                                room->script->start_event((zone->script[3] << 24) | (zone->script[2] << 16) |
                                                              (zone->script[1] << 8) | zone->script[0],
                                                          bro->index, bro->doing);
                            }
                        }

                        zones[i] = zone;
                        break;
                    }

                    if (zones[i] != zone)
                        zones[i] = NULL;
                }
                else
                {
                    zones[i] = zone;
                }

                if (stopped)
                    break;
            }
        }

        /* the objects that the bros touch start their scripts, during play */
        if (room->phase >= ROOM_ENTER && room->phase <= ROOM_PLAY)
        {
            Bro *bro = front;
            BroButtonState *button = bro->button;

            i = 0;

            /* the front bro, then the back bro: what each one touches */
            while (1)
            {
                if (bro->contactIndex != -1)
                {
                    FieldObj *touched = entries[bro->contactIndex];

                    switch (touched->type)
                    {
                    /* the other bro counts as a character, unless bros join on touch */
                    case FIELD_OBJ_BRO:
                        if (room->joinsOnTouch)
                            break;

                        /* fallthrough */

                    case FIELD_OBJ_CHAR:
                        /* a character starts its script when its trigger fits the contact or the button */
                        if (touched->defWord1.word != 0 && touched->interacts && bro->meetsChars &&
                            ((touched->trigger == TRIGGER_TOUCH &&
                              (bro->contactIndex != bro->prevContactIndex ||
                               (bro->contactTool != -1 && bro->contactTool != bro->prevContactTool))) ||
                             (touched->trigger == TRIGGER_DOING &&
                              (bro->contactIndex != bro->prevContactIndex || bro->doing != bro->prevDoing)) ||
                             touched->trigger == TRIGGER_TOUCHING ||
                             (((touched->trigger == TRIGGER_TALK && button->action == BUTTON_TALK) ||
                               (touched->trigger == TRIGGER_LOOK && button->action == BUTTON_LOOK)) &&
                              room->test_keys(i))))
                        {
                            room->start_obj_script(bro, touched);
                            i = 2;
                        }

                        break;

                    case FIELD_OBJ_BOARD:
                        if (touched->defWord1.word != 0 && touched->interacts && bro->meetsBoards &&
                            ((touched->trigger == TRIGGER_TOUCH &&
                              (bro->contactIndex != bro->prevContactIndex ||
                               (bro->contactTool != -1 && bro->contactTool != bro->prevContactTool))) ||
                             (touched->trigger == TRIGGER_DOING &&
                              (bro->contactIndex != bro->prevContactIndex || bro->doing != bro->prevDoing)) ||
                             touched->trigger == TRIGGER_TOUCHING ||
                             (((touched->trigger == TRIGGER_TALK && button->action == BUTTON_TALK) ||
                               (touched->trigger == TRIGGER_LOOK && button->action == BUTTON_LOOK)) &&
                              room->test_keys(i))))
                        {
                            room->start_obj_script(bro, touched);
                            i = 2;
                        }

                        break;

                    case FIELD_OBJ_BLOCK:
                    {
                        Block *block = (Block *)touched;

                        /* a block that can be hit and is not bumping now */
                        if (!block->hittable || block->bumpStep != -1)
                            break;
                        if (!bro->meetsBlocks)
                            break;

                        /* the block bumps when the bro touches it from underneath */
                        if (bro->objContact & OBJ_ABOVE)
                            block->start_bump();

                        /* a map block gives its items until it has no hits left */
                        if (block->fromMap)
                        {
                            if (block->hitsLeft <= 0)
                                break;
                            if ((bro->objContact & OBJ_ABOVE) == 0)
                                break;

                            /* a visible block gives its item; a hidden one is shown first */
                            if (touched->visible)
                            {
                                bool given = block->roll_drop(bro->index);

                                room->show_popup_above(touched, block->drop, given, 0, true);
                                room->build_item_message(0, block->drop, block->dropCount,
                                                         touched->sprite->y < 64);
                            }
                            else
                            {
                                touched->show_sprite();
                                play_sound(SOUND_HIDDEN_BLOCK, -1);
                            }
                        }
                        else if (bro->objContact & OBJ_ABOVE)
                        {
                            room->start_obj_script(bro, touched);
                        }

                        break;
                    }

                    /* an enemy starts a battle only during play */
                    case FIELD_OBJ_ENEMY:
                        if (room->phase != ROOM_PLAY)
                            break;

                        if (!bro->meetsEnemies)
                        {
                            if (i != 0)
                                break;
                            if (room->pairMove != PAIR_MOVE_BARREL)
                                break;
                            if (!(bro->contact & OBJ_BELOW))
                                break;
                        }

                        /* only bare hands and the hammer start a battle */
                        if (bro->contactTool != TOOL_NONE && bro->contactTool != TOOL_HAMMER)
                            break;

                        /* from above, the bro's stomp starts a battle, unless the enemy has spikes */
                        if (bro->contact & OBJ_BELOW)
                        {
                            if (i == 0 && bro->inBarrel)
                            {
                                start = BATTLE_START_TOUCH;
                            }
                            else if (((Enemy *)touched)->spiked == 1)
                            {
                                start = gParty->bros[bro->index].gearStat[WORN_BADGE_EFFECT] == 1
                                            ? BATTLE_START_SPIKE_GEAR
                                            : BATTLE_START_SPIKED;
                            }
                            else
                            {
                                start = BATTLE_START_STOMP;
                            }
                        }
                        else if (bro->action >= BRO_HAMMER_HIT_HIGH && bro->action <= BRO_HAMMER_HIT_LOW)
                        {
                            start = BATTLE_START_HAMMER;
                        }
                        else if ((room->together && bro->index != room->leader) ||
                                 ((Enemy *)touched)->spinStep == TOSS_SPIN)
                        {
                            start = BATTLE_START_CAUGHT;
                        }
                        else
                        {
                            start = BATTLE_START_TOUCH;
                        }

                        /* when the bros are apart, the bro who is not the leader is marked */
                        notLeader = 0;
                        if (!room->together)
                            notLeader = (u32) - (bro->index ^ room->leader) >> 31; /* not the leader */

                        room->meet_enemy(start, bro, (Enemy *)touched, notLeader);
                        room->front->speedX = room->front->speedY = 0;
                        if (room->back != NULL)
                            room->back->speedX = room->back->speedY = 0;

                        bro->contactIndex = -1;
                        return;

                    case FIELD_OBJ_ROCK:
                        if (bro->contactTool != TOOL_HAMMER)
                            break;

                        /* the rock is too hard for his hammer */
                        if (room->hammer_level() <= (touched->defWord1.word & 3))
                            break;

                        /* the rock breaks; its flag is set, so it stays broken */
                        touched->state = OBJ_STATE_PLAY;
                        sprite_set_anim(touched->sprite, ANIM_BREAKS, 0, NULL, 0);
                        touched->sprite->endMode = ANIM_VANISH;
                        touched->set_active(0);
                        set_flag(gGameVars->roomFlags, NULL, touched->defWord1.bits.flagId + 0x1160, true);
                        break;

                    /* a barrel breaks under the hammer */
                    case FIELD_OBJ_BARREL:
                        if (bro->contactTool != TOOL_HAMMER)
                            break;

                        touched->state = OBJ_STATE_PLAY;
                        sprite_set_anim(touched->sprite, ANIM_BREAKS, 0, NULL, 0);
                        touched->sprite->endMode = ANIM_HOLD_LAST;
                        touched->set_active(0);
                        break;
                    }
                }

                i++;
                if (i > 1)
                    break;

                /* after the front bro, the back bro gets his turn */
                if (i == 1)
                {
                    bro = room->back;
                    button = bro->button;
                }
            }
        }
    }

    /* (meant are prevScrollX and prevScrollY) */
    room->prevScrollX = room->prevScrollX = room->scrollX;

    /* all objects and water shots remember where they are now */
    entries = room->entries;
    remaining = room->entryCount;
    for (; remaining != 0; remaining--, entries++)
    {
        (*entries)->store_previous();
    }

    for (i = 0; i < ROOM_SHOTS; i++)
        room->shots[i]->store_previous();
}

/* ==========================================================================
 * The button icons and the sprites
 * ========================================================================== */

/* Draws the bros' button icons and the sprites of the map. The hammer's head is brought in front of what it
 * hits. */
void RoomSpriteTask::run()
{
    Room *room = (Room *)parent;
    s32 i;

    /* the sprites of the script are updated first */
    room->script->update_sprites();
    u16 *oam = gSys.oamCur;

    /* the button icons are drawn, unless they are hidden */
    if (room->iconsY > ICONS_HIDDEN_Y)
    {
        u32 index = room->leader;
        s32 icons;

        /* two icons when the bros are together or change places */
        if ((room->leftBro == NO_BRO_LEFT && (gSys.keyMask & START_BUTTON) != 0) ||
            (room->together || room->changingPlaces))
        {
            icons = 2;
        }
        else
        {
            icons = 1;
        }

        for (i = 0; i < icons; i++)
        {
            u32 small = 0;

            /* the second button is small, unless the bros are together or change places */
            if (i == 1 && room->shrinksOtherButton && !room->together && !room->changingPlaces)
                small = 1;
            oam = room_draw_button(this, oam, index, small);
            index ^= 1;
        }
    }

    /* the icons swap for a few frames */
    if (room->iconSwap != 0u)
    {
        room->iconSwap++;
        if (room->iconSwap == ICON_SWAP_FRAMES)
            room->iconSwap = 0;
    }

    /* the sprites are drawn; then the hammer's head may come in front */
    sprites_draw();
    Bro *hammerBro = NULL;
    Bro *front = room->front;
    Bro *back = room->back;

    /* the bro with a hammer: the front one, else the back one */
    if (front->spriteKind == BRO_SPRITE_MARIO_HAMMER || front->spriteKind == BRO_SPRITE_MINI_MARIO_HAMMER ||
        front->spriteKind == BRO_SPRITE_LUIGI_HAMMER)
        hammerBro = front;
    else if (back->spriteKind == BRO_SPRITE_MARIO_HAMMER || back->spriteKind == BRO_SPRITE_LUIGI_HAMMER)
        hammerBro = back;

    /* a hammer that hits, shrinks, buries or squashes: its head may come in front */
    if (hammerBro &&
        ((hammerBro->action >= BRO_HAMMER_HIT_HIGH && hammerBro->action <= BRO_HAMMER_HIT_LOW) ||
         (hammerBro->action >= BRO_SHRINK_SWING && hammerBro->action <= BRO_GROW_SETTLE) ||
         (hammerBro->action >= BRO_BURY_SWING && hammerBro->action <= BRO_BURY_PAUSE) ||
         (hammerBro->action >= BRO_SQUASH_LUIGI_SWING && hammerBro->action <= BRO_SQUASH_LUIGI_RECOVER) ||
         (hammerBro->action >= BRO_SQUASH_MARIO_SWING && hammerBro->action <= BRO_SQUASH_MARIO_RECOVER)))
    {
        /* seen from the front or the side, once the hammer has come down */
        if (hammerBro->dir > DIR8_UP_RIGHT)
        {
            if (hammerBro->dir <= DIR8_LEFT && (hammerBro->sprite->anim > 4 || hammerBro->sprite->frame > 4))
            {
                u32 rowStart;
                FieldObj *target;

                if (hammerBro->action >= BRO_HAMMER_HIT_HIGH && hammerBro->action <= BRO_HAMMER_HIT_LOW)
                    target = room->entries[hammerBro->contactIndex];
                else
                    target = front;

                /* the row of the hammer's pictures depends on the size and the action */
                if (hammerBro->action == BRO_HAMMER_HIT_HIGH)
                {
                    if (hammerBro->spriteKind == BRO_SPRITE_MINI_MARIO_HAMMER)
                        rowStart = 24;
                    else
                        rowStart = 8;
                }
                else if (hammerBro->spriteKind == BRO_SPRITE_MINI_MARIO_HAMMER)
                {
                    rowStart = 16;
                }
                else
                {
                    rowStart = 0;
                }

                /* the part of his sprite that is the hammer's head */
                OamNode *node = hammerBro->sprite->oamNodes;
                for (u32 nodesBefore = gHammerHeadNodes[rowStart + hammerBro->dir]; nodesBefore != 0;
                     nodesBefore--)
                    node = node->next;
                node->key = target->sprite->oamNodes->key - 1;
            }
        }
    }

    /* the shadows of all objects join the list */
    ObjListHead *head = &gObjLists;
    OamNode *list = head->oamCur;

    FieldObj **entry = room->entries;
    for (s32 i = 0; i < room->entryCount; i++, entry++)
    {
        if (*entry)
            list = (*entry)->emit_shadow(list, room->entries);
    }

    /* the list is sorted and written to the sprite memory */
    head->oamCur = list;
    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
    oam = gWriteOamNodes(gObjLists.oamNodes, oam);
    gSys.oamCur = oam;
}

/* Draws the button of a bro: the cross over it if it is blocked, what it does, its letter and the frame, two
 * thirds as big with `small`. While the bros change places the two buttons go around each other. */
static u16 *room_draw_button(Task *task, u16 *oam, s32 broIndex, u32 small)
{
    Room *room = (Room *)task->parent;
    Bro *bro = room->bros[broIndex];
    s32 second = !bro->leads;
    u32 x, y;
    u32 tileAttr;

    /* where the button is: its usual place, or its place in a swap frame */
    if (room->iconSwap == 0)
    {
        x = room->iconsX + gButtonIconPlaces[second * 2];
        y = room->iconsY + gButtonIconPlaces[second * 2 + 1];
    }
    else
    {
        x = room->iconsX + gButtonIconSwapPlaces[second * 24 + room->iconSwap * 3];
        y = room->iconsY + gButtonIconSwapPlaces[second * 24 + room->iconSwap * 3 + 1];
    }

    if (bro->button->blocked)
    {
        oam[0] = OAM_Y(y + 11);
        oam[1] = OAM_X(x + 9) | OAM_SIZE(1);
        oam[2] = (broIndex * 32 + 126) | BUTTON_PALETTE;
        oam += 4;
    }

    /* the picture of the action, at its offset from the button */
    u32 actionX = gButtonPictureOffsets[bro->button->action * 2] + x;
    u32 actionY = gButtonPictureOffsets[bro->button->action * 2 + 1] + y;
    u32 affine = small ? OAM_AFFINE_ON : 0;
    oam[0] = affine | gButtonPictureAttrs[bro->button->action * 2] | OAM_Y(actionY);
    oam[1] = gButtonPictureAttrs[bro->button->action * 2 + 1] | OAM_X(actionX);
    u32 tile = broIndex * 32 + 110;

    if (bro->button->action == BUTTON_LOOK && (gSys.updateCount & 8))
        tileAttr = (tile + 16) | BUTTON_PALETTE; /* it blinks */
    else
        tileAttr = tile | BUTTON_PALETTE;

    oam[2] = tileAttr;
    oam += 4;
    oam[0] = OAM_Y(y - (small * 2 - 16)) | affine;
    oam[1] = OAM_X(x + small * 2) | OAM_SIZE(1);
    oam[2] = (second * 4 + 102) | BUTTON_PALETTE;

    oam += 4;
    oam[0] = affine | OAM_Y(y);
    oam[1] = OAM_X(x) | OAM_SIZE(2);
    oam[2] = (broIndex * 16 + 70) | BUTTON_PALETTE;
    oam += 4;

    if (small)
    {
        /* affine matrix 0 of the bank being built */
        gSys.oam[gSys.oamBank][0].attr3 = 0x180;
        gSys.oam[gSys.oamBank][1].attr3 = 0;
        gSys.oam[gSys.oamBank][2].attr3 = 0;
        gSys.oam[gSys.oamBank][3].attr3 = 0x180;
    }

    return oam;
}

/* ==========================================================================
 * Heights of the map tiles
 * ========================================================================== */

/* The tile at (x, y) and its heights there: floor, and bottom and top of the block above it (NO_HEIGHT
 * without one). A block whose top is open has no end there if `openTops` is set. Blocks that fill only a part
 * of the cell count in that part; `withSlopes` adds the height of the slopes. */
MapTile *FieldMap::map_tile_heights(s32 x, s32 y, s32 *floor, s32 *blockBottom, s32 *blockTop,
                                    bool withSlopes, bool openTops)
{
    MapTile *tile;

    /* the tile at the place, found by cells of the map */
    tile = tile_at(x / ONE_CELL, y / ONE_CELL);
    *floor = (tile->floor << 11) << tile->doubled;

    /* a block on the tile with a top, or an open top, counts */
    if (tile->top != 0 || (tile->openTop & openTops))
    {
        bool32 outside = false;
        s32 cellX = x & (ONE_CELL - 1);
        s32 cellY = y & (ONE_CELL - 1);

        /* the block's shape: part of the cell may lie outside the block */
        switch (tile->blockShape)
        {
        case BLOCK_BACK_HALF:
            if (cellY >= ONE_CELL / 2)
                outside = true;

            break;

        case BLOCK_FRONT_HALF:
            if (cellY < ONE_CELL / 2)
                outside = true;

            break;

        case BLOCK_RIGHT_HALF:
            if (cellX < ONE_CELL / 2)
                outside = true;

            break;

        case BLOCK_LEFT_HALF:
            if (cellX >= ONE_CELL / 2)
                outside = true;

            break;

        case BLOCK_BACK_RIGHT:
            if (cellX < cellY)
                outside = true;

            break;

        case BLOCK_FRONT_RIGHT:
            if (cellX < 15 * ONE_PIXEL - cellY)
                outside = true;

            break;

        case BLOCK_BACK_LEFT:
            if (cellX > 15 * ONE_PIXEL - cellY)
                outside = true;

            break;

        case BLOCK_FRONT_LEFT:
            if (cellX > cellY)
                outside = true;

            break;
        }

        /* outside the block there is no height */
        if (outside)
        {
            *blockBottom = NO_HEIGHT;
            *blockTop = NO_HEIGHT;
        }
        else
        {
            s32 top;

            *blockBottom = *floor + ((tile->height << 11) << tile->doubled);

            /* an open top reaches up endlessly, when the caller asks for open tops */
            if (!(tile->openTop & openTops))
                top = *blockBottom + ((tile->top << 11) << tile->doubled);
            else
                top = ENDLESS_HEIGHT;

            *blockTop = top;
        }
    }
    else
    {
        *blockBottom = NO_HEIGHT;
        *blockTop = NO_HEIGHT;
    }

    /* slopes add their height to the floor and to the top of the block */
    if (withSlopes)
    {
        switch (tile->floorSlope)
        {
        case TILE_RISES_RIGHT:
            *floor += x & 0xF00;
            break;
        case TILE_RISES_LEFT:
            *floor += ONE_CELL - (x & 0xF00);
            break;
        case TILE_RISES_BACK:
            *floor += ONE_CELL - (y & 0xF00);
            break;
        }

        /* a block's top slopes like the floor does */
        switch (tile->blockShape)
        {
        case TILE_RISES_RIGHT:
            *blockTop += x & 0xF00;
            break;
        case TILE_RISES_LEFT:
            *blockTop += ONE_CELL - (x & 0xF00);
            break;
        case TILE_RISES_BACK:
            *blockTop += ONE_CELL - (y & 0xF00);
            break;
        }
    }

    return tile;
}

/* ==========================================================================
 * Animation of sprites in several directions
 * ========================================================================== */

/* Animation and flip for number `frame` (group * directions + direction) of a sprite that is drawn in
 * several directions, as FieldObj::set_dir_anim numbers them. */
void sprite_dir_anim(u32 bank, u32 index, s32 frame, u8 *outRecord, u8 *outFlip)
{
    const SpriteEntry *entry = &gSpriteTables[bank][index];
    u32 dirMode = entry->dirMode;
    u32 allDirsDrawn = entry->allDirsDrawn;

    if (dirMode != 0)
    {
        s32 groupStart;

        if (allDirsDrawn == 0)
        {
            if (dirMode == 1)
            {
                /* not all directions have their own pictures: the table gives the others, some flipped */
                groupStart = (frame / 4) * 3;
                frame -= (frame / 4) * 4;
                frame *= 2;
            }
            else
            {
                /* eight directions: five pictures per group of eight */
                groupStart = (frame / 8) * 5;
                frame -= (frame / 8) * 8;
            }
        }
        else if (dirMode == 1)
        {
            groupStart = (frame / 4) * 4;
            frame -= groupStart;
            frame *= 2;
        }
        else
        {
            groupStart = (frame / 8) * 8;
            frame -= groupStart;
        }

        /* the table gives the picture of the direction and whether it is flipped */
        u8 attr = gFrameAttrTable[dirMode * 16 + allDirsDrawn * 8 + frame];
        *outRecord = groupStart + (attr & 0x7F);
        *outFlip = attr >> 7;
    }
    else
    {
        *outRecord = frame;
        *outFlip = 0;
    }
}
