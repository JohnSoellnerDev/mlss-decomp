/* One frame of a room that is played: the bros, contacts, objects and keys; and the backup for a lost
 * battle. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/bros/bro_contacts.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bros_barrel.h"
#include "field/bros/bros_battle_start.h"
#include "field/bros/bros_bury.h"
#include "field/bros/bros_mini.h"
#include "field/bros/bros_pair_move.h"
#include "field/bros/bros_state.h"
#include "field/bros/bros_update.h"
#include "field/bros/bros_walk.h"
#include "field/enemies/enemy_class.h"
#include "field/field_map.h"
#include "field/hit_block.h"
#include "field/obj.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/room_camera.h"
#include "field/room_change.h"
#include "field/room_sprites.h"
#include "field/room_state.h"
#include "field/room_update.h"
#include "field/shot.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "script/field_script.h"
#include "script/script_vars.h"
#include "struct/battle_params.h"
#include "struct/bro_action.h"
#include "struct/bro_button.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/vtable.h"
#include "struct/water_shot.h"
#include "system/session.h"
#include "system/sound.h"

/* A bro on top of an object is drawn in front of it, and so is what is attached to him. */
#define RAISE_TO(sprite_, prio)             \
    if ((prio) < (sprite_)->priority.prio0) \
        (sprite_)->priority.prio0 = (prio); \
    if ((prio) < (sprite_)->priority.prio1) \
        (sprite_)->priority.prio1 = (prio);

#define BRO_DRAW_ABOVE_SUPPORT(room, bro_)                                            \
    if ((bro_)->standingOn != -1)                                                     \
    {                                                                                 \
        support = (room)->entries[(bro_)->standingOn];                                \
        prio = (u8)(support->sprite->priority.prio1 > support->sprite->priority.prio0 \
                        ? support->sprite->priority.prio0                             \
                        : support->sprite->priority.prio1);                           \
        RAISE_TO((bro_)->sprite, prio)                                                \
        RAISE_TO((bro_)->u.bro.attached, prio)                                        \
        if ((bro_)->sprite->depth >= support->sprite->depth)                          \
            (bro_)->sprite->depth = support->sprite->depth - 1;                       \
        if ((bro_)->u.bro.attached->depth >= support->sprite->depth)                  \
            (bro_)->u.bro.attached->depth = support->sprite->depth - 1;               \
    }

#define KONAMI_CODE_LENGTH 10

extern const u16 gKonamiCodeKeys[KONAMI_CODE_LENGTH];

/* One frame of a room that is loaded: opens the screen that was asked for, goes on with what the room is
 * doing (Room.phase), lets the bros and the objects move, then moves the camera and places all sprites. */
void room_update(struct Room *room)
{
    struct FieldObj **parts; /* walks obj->entries or a slice of it */
    struct FieldObj *support;
    s32 prio;
    struct WaterShot **shot;
    struct RoomZone *zone;
    s32 i;

    if (room->minigame != NO_MINIGAME)
    {
        room_start_minigame(room);
        return;
    }

    if (room->startsBattle)
    {
        room_start_battle(room);
        return;
    }

    if (room->menuId != NO_MENU)
    {
        room_open_menu(room);
        return;
    }

    if (room->opensSaveMenu)
    {
        room_open_save_menu(room);
        return;
    }

    if (room->opensMap)
    {
        room_open_map(room);
        return;
    }

    if (room->opensShop)
    {
        room_open_shop(room);
        return;
    }

    if (room->gameOver)
    {
        room_start_game_over(room);
        return;
    }

    if (room->startsEnding)
    {
        room_start_ending(room);
        return;
    }

    if (room->messageDelay > 0)
    {
        room->messageDelay--;
        if (room->phase >= ROOM_ENTER && room->phase <= ROOM_FILL_WATER && room->messageDelay == 0)
            room->messageDue = 1;
    }

    room->prevFlying = room->flying;

    if (!room->inTransition && room->battleScrolling)
    {
        room_step_scroll(room);
        room->battleScrolling = room_is_scrolling(room);
    }

    switch (room->phase)
    {
    case ROOM_IDLE:
        break;

    case ROOM_ENTER:
        if (room_fade_running(room))
            break;
        if (room->entering)
            break;

        room->phase = ROOM_PLAY;
        room->suspended = 0;
        room->noContacts = 0;
        break;

    case ROOM_PLAY:
        if (room->restoresColour9 && !room_fade_running(room))
        {
            BG_PALETTE(15)[9] = room->savedColour9;
            room->restoresColour9 = 0;
            gSys.bgPalDirty |= 1 << 15;
        }

        key_sound_update();
        room_step_konami_code(room);
        if (!room->front->u.bro.joined && room_test_keys(room, KEYS_SHOULDERS_PRESSED))
            bros_reset_buttons(room, 3);
        if (room->changingPlaces || room->resumesPairMove)
            break;

        back_bro_check_button(room, (u32)room->keys);
        front_bro_check_button(room, (u32)room->keys);
        break;

    case ROOM_BROS_JOIN:
        obj_step_move(room->back, room->entries);
        if (obj_move_running(room->back))
            break;

        room->front->speedX = room->front->speedY = room->back->speedX = room->back->speedY = 0;
        room->front->moveStopsAtObjs = room->front->moveStopsAtTiles = room->back->moveStopsAtObjs =
            room->back->moveStopsAtTiles = 0;
        room->front->u.bro.busy = room->back->u.bro.busy = 0;
        room->back->moveSpeed = room->front->moveSpeed = room->front->walkSpeed;
        room->together = 1;

        bros_line_up(room, 0);
        switch (room->pairMove)
        {
        case PAIR_MOVE_MINI:
            if (room->back->index == 0)
            {
                room->resumesPairMove = 1;
                bros_start_resize(room);
            }
            break;

        case PAIR_MOVE_UNDERGROUND:
            if (room->back->index == 1)
            {
                room->resumesPairMove = 1;
                bro_dig_out(room, room->back);
            }
            break;

        case PAIR_MOVE_BARREL:
            if (room->back->index == 1)
            {
                room->resumesPairMove = 1;
                bro_break_barrel(room, room->back);
                room->front->u.bro.busy = 1;
            }
            break;
        }

        room->phase = ROOM_PLAY;
        room->suspended = 0;
        break;

    case ROOM_SWITCH_LEADER:
        room_step_scroll(room);
        if (room_is_scrolling(room))
            break;

        if (room->back->u.bro.button->savedPosB[0] != -1)
        {
            room->back->u.bro.button->listPos[0] = room->back->u.bro.button->savedPosB[0];
            room->back->u.bro.button->savedPosB[0] = -1;
        }

        room->front->u.bro.button->savedPosB[0] = room->front->u.bro.button->listPos[0];
        room->front->u.bro.button->listPos[0] = 0;
        if (room->cameraTarget == room->leader)
            room->cameraTarget ^= 1;

        room->leader ^= 1;
        gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)] = room->leader;
        gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_CAMERA_TARGET)] = room->cameraTarget;

        room->front = room->entries[room->leader];
        room->back = room->entries[room->leader ^ 1];
        room->front->u.bro.leads = 1;
        room->back->u.bro.leads = 0;
        room->front->u.bro.button->key = A_BUTTON;
        room->front->u.bro.button->switchKey = R_BUTTON;
        room->back->u.bro.button->key = B_BUTTON;
        room->back->u.bro.button->switchKey = L_BUTTON;

        room->front->u.bro.busy = 0;
        room->back->u.bro.busy = 0;
        bro_update_button(room, room->front, 0, 0);
        bro_update_button(room, room->back, 0, 0);

        zone = room->zones[0];
        room->zones[0] = room->zones[1];
        room->zones[1] = zone;

        room->phase = ROOM_PLAY;
        room->suspended = 0;
        break;

    case ROOM_FILL_WATER:
        if (--room->timer > 0)
            break;

        bros_set_pair_move(room, PAIR_MOVE_WATER, 0);
        room->front->u.bro.busy = 0;
        room->back->u.bro.busy = 0;
        room->phase = ROOM_PLAY;
        break;

    case ROOM_LEAVE_6:
    case ROOM_CHANGE_ROOM:
    case ROOM_CHANGE_ROOM_SURFING:
    case ROOM_UNLOAD:
    case ROOM_MENU:
    case ROOM_SAVE_MENU:
    case ROOM_MAP:
    case ROOM_SHOP:
    case ROOM_GAME_OVER:
    case ROOM_ENDING:
    case ROOM_SWITCH_ROOM:
        if (!room->fadedOut)
        {
            if (room_fade_running(room))
                break;

            set_vblank_handler(NULL, 0);
            DmaStop(0);
            room->fadedOut = 1;
            break;
        }

        switch (room->phase)
        {
        case ROOM_CHANGE_ROOM:
        case ROOM_CHANGE_ROOM_SURFING:
            if (room->pairMove == PAIR_MOVE_SURF && room->phase != ROOM_CHANGE_ROOM_SURFING)
            {
                room->exitDir = room->front->dir;
                room->exitHeading = room->front->heading;
            }

            room->front->u.bro.busy = 0;
            room_take_exit(room);
            room->cameSurfing = room->phase == ROOM_CHANGE_ROOM_SURFING;
            break;

        case ROOM_UNLOAD:
            room_request_minigame(room, 0);
            room_start_minigame(room);
            room->suspended = 1;
            break;

        case ROOM_MENU:
            room_request_menu(room, -1);
            room_open_menu(room);
            room->suspended = 1;
            break;

        case ROOM_SAVE_MENU:
            room_request_save_menu(room);
            room_open_save_menu(room);
            room->suspended = 1;
            break;

        case ROOM_MAP:
            room_request_map(room);
            room_open_map(room);
            room->suspended = 1;
            break;

        case ROOM_SHOP:
            room_request_shop(room, 0, 0);
            room_open_shop(room);
            room->suspended = 1;
            break;

        case ROOM_GAME_OVER:
            room_request_game_over(room);
            room_start_game_over(room);
            return;

        case ROOM_ENDING:
            room_request_ending(room);
            room_start_ending(room);
            return;

        case ROOM_SWITCH_ROOM:

            bro_update_button(room, room->front, 0, 0);
            bro_update_button(room, room->back, 0, 0);
            room->leader ^= 1;
            gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)] = room->leader;

            room->back = room->entries[room->leader ^ 1];
            {
                u16 leftRoom = room->leftBroRoom;
                u8 dir = room->leftBroDir;
                s32 x = room->leftBroX;
                s32 y = room->leftBroY;
                s32 z = room->leftBroZ;
                s32 zOffset = room->leftBroZOffset;

                room->leftBro = room->leader ^ 1;
                room->leftBroRoom = room->room;
                room->leftBroDir = room->back->dir;
                room->leftBroX = room->back->posX;
                room->leftBroY = room->back->posY;
                room->leftBroZ = room->back->posZ;
                room->leftBroZOffset = room->back->zOffset;
                room->front->u.bro.busy = 0;
                room->back->u.bro.busy = 0;

                room_change_room(room, leftRoom, 0, dir, x, y, z + zOffset, 0, 0, -1, true);
                room->front->u.bro.leads = 1;
                room->back->u.bro.leads = 0;
            }
            break;
        }

        room->phase = ROOM_IDLE;
        return;

    case ROOM_BATTLE:
        if (room->fadedOut)
            break;

        room_step_battle_transition(room);
        if (room_in_transition(room))
            break;

        room->fadedOut = 1;
        if (!room->transitionToBattle)
            break;

        room_set_battle(room, room->touchedBattleId, room->battleEntry, room->battleBody != 0,
                        room->battleStart, -1, -1, 0, 0, 0, room->battleBro);
        room_start_battle(room);
        room->phase = ROOM_IDLE;
        return;
    }

    bros_update_exhausted(room);
    room_slide_buttons(room);
    if (room->phase == ROOM_PLAY)
    {
        if (room_test_keys(room, KEYS_CHANGE_PLACES) && !room->changingPlaces &&
            room->front->jumpFrame == -1 && room->back->jumpFrame == -1 &&
            room->front->action <= ACTION_WALK && room->back->action <= ACTION_WALK)
        {
            if (room->maySwitch)
            {
                if (room->together)
                {
                    if (obj_compare_depth(room->front, room->back) == 0)
                    {
                        play_sound(SOUND_SWITCH_BRO(room), -1);
                        bros_change_places(room, 0);
                    }
                }
                else
                {
                    if (room->leftBro == NO_BRO_LEFT)
                    {
                        play_sound(SOUND_SWITCH_BRO(room), -1);
                    }
                    else if (room->back->u.bro.button->savedPosB[0] != -1)
                    {
                        room->back->u.bro.button->listPos[0] = room->back->u.bro.button->savedPosB[0];
                        room->back->u.bro.button->savedPosB[0] = -1;
                    }

                    room_switch_bro(room, 0);
                    if (room->leftBro != NO_BRO_LEFT)
                    {
                        room->front->u.bro.button->savedPosB[0] = room->front->u.bro.button->listPos[0];
                        room->front->u.bro.button->listPos[0] = 0;
                    }
                }
            }
            else
            {
                play_buzzer(room);
            }
        }

        if (room_test_keys(room, KEYS_MENU) && GAME_FLAG(FLAG_MENU_ON))
        {
            if (!room->inAction)
            {
                room_start_fade(room, FADE_OUT, 8, RGB_BLACK, ALL_PALETTES, ALL_PALETTES);
                play_sound(SOUND_OPEN_MENU, -1);
                room->phase = ROOM_MENU;
            }
            else
            {
                play_buzzer(room);
            }
        }
    }

    if (!room->inTransition || (s8)room->gfxState < 0)
    {
        parts = room->entries;
        {
            s32 j = room->entryCount;

            for (; j != 0; j--, parts++)
            {
                if (*parts != NULL)
                {
                    OBJ_CALL(*parts, clearContacts);
                    OBJ_CALL(*parts, stepBlink);
                }
            }
        }

        if (room->blockStart != 0)
        {
            struct FieldObj **list = &room->entries[room->blockStart];
            s32 j = room->blockCount;

            for (; j != 0; j--, list++)
            {
                if (!(*list)->disabled)
                    block_step_anim(*list, room->task.runCount);
            }
        }

        if (room->walkerStart != 0)
        {
            s32 j;

            parts = &room->entries[room->walkerStart];
            j = room->walkerCount;
            for (; j != 0; j--, parts++)
            {
                if (!(*parts)->jumpRuns)
                    obj_step_jump(*parts);
            }
        }

        if (room->changingPlaces)
            bros_step_change_places(room);
        if (!room->battleScrolling)
        {
            if (room->inTransition)
                bros_step_battle_start(room);
            else if (room->front->u.bro.joined)
                bros_update(room);
            else
                bros_step_walking(room);
        }

        bros_check_buttons(room);
        bro_update_doing(room->front, room->pairMove);
        bro_update_doing(room->back, room->pairMove);
        if (room->enemyCount != 0)
        {
            struct FieldObj **list = &room->entries[room->enemyStart];
            s32 j = room->enemyCount;

            for (; j != 0; j--, list++)
                enemy_step_toss(*list);
        }

        shot = room->shots;
        for (i = 0; i < ROOM_SHOTS; i++, shot++)
            shot_step(*shot, room->entries, room->entryCount);
    }

    if (!room->inTransition || (s8)room->gfxState <= 0)
    {
        if (room->phase != ROOM_CHANGE_ROOM && room->phase != ROOM_CHANGE_ROOM_SURFING &&
            room->cameraFollows && !room->scrollMode)
        {
            camera_update(room, room->cameraTarget);
        }

        room->camX = room->scrollX + room->shakeX;
        room->camY = room->scrollY + room->shakeY;

        if (room->camX < 0)
            room->camX = 0;
        else if (room->camX > room->mapWidth - SCREEN_WIDTH)
            room->camX = room->mapWidth - SCREEN_WIDTH;

        if (room->camY < 0)
            room->camY = 0;
        else if (room->camY > room->mapHeight - SCREEN_HEIGHT)
            room->camY = room->mapHeight - SCREEN_HEIGHT;

        parts = room->entries;

        if (!room->inTransition)
        {
            s32 j = room->entryCount;

            for (; j != 0; j--, parts++)
            {
                OBJ_CALL(*parts, placeSprite, room->camX, room->camY, room->entries);
                OBJ_CALL(*parts, refreshMotion, 0);
                OBJ_CALL(*parts, updatePriority);
            }
        }
        else
        {
            s32 j = room->entryCount;

            for (; j != 0; j--, parts++)
            {
                OBJ_CALL(*parts, placeSprite, room->camX, room->camY, room->entries);
                OBJ_CALL(*parts, updatePriority);
            }
        }

        {
            s32 j;

            shot = room->shots;
            j = ROOM_SHOTS;
            for (; j != 0; j--, shot++)
            {
                shot_place_sprite(*shot, room->camX, room->camY);
                shot_update_priority(*shot);
            }
        }
    }

    if (!room->inTransition || (s8)room->gfxState < 0)
    {
        if (room->together && room->front->posY == room->back->posY)
        {
            if (room->drawnInFront == 1)
                room->front->sprite->depth--;
            else if (room->drawnInFront == 2)
                room->back->sprite->depth--;
        }

        BRO_DRAW_ABOVE_SUPPORT(room, room->front)
        BRO_DRAW_ABOVE_SUPPORT(room, room->back)
        if (TO_PIXELS(room->front->posY) < TO_PIXELS(room->back->posY) ||
            (TO_PIXELS(room->front->posY) == TO_PIXELS(room->back->posY) && room->drawnInFront == 2))
        {
            obj_sort_among(room->front, room->entries, room->entryCount);
            obj_sort_among(room->back, room->entries, room->entryCount);
        }
        else
        {
            obj_sort_among(room->back, room->entries, room->entryCount);

            {
                struct FieldObj **list = room->entries;

                obj_sort_among(room->front, room->pairMove == PAIR_MOVE_UNDERGROUND ? list + 1 : list,
                               room->pairMove == PAIR_MOVE_UNDERGROUND ? room->entryCount - 1
                                                                       : room->entryCount);
            }
        }

        room_place_popups(room);
        sprites_step_anims();
        if (room->front->u.bro.sides || room->front->u.bro.contact)
            room->contactKeys = room->keys->held;
    }

    field_map_aim_camera(room->map, room->camX, room->camY);
    if (room->messageDue)
    {
        u8 *text = room->gfx->message;

        field_script_show_window((u32)room->script, !room->messageAtBottom ? 4 : 116, text, 0);
        room->messageDue = 0;
    }
}

/* Takes a copy of the game's variables and of the room's flags that go with them. BUG: it copies four bytes
 * too many, past the end of the block. */
void room_save_backup(struct Room *room)
{
    CpuCopy32(gGameVars, room->backup->vars, sizeof(struct RoomBackup));
    room->backup->maySwitch = room->maySwitch;
    room->backup->playerSteers = room->playerSteers;
    room->backup->leader = room->leader;
    room->backup->joinsOnTouch = room->joinsOnTouch;
    room->backup->together = room->together;
    room->backup->switching = room->switching;
    room->backup->joinsOnLeave = room->joinsOnLeave;
    room->backup->taken = 1;
}

/* Goes back to the copy room_save_backup took. */
void room_restore_backup(struct Room *room)
{
    CpuCopy32(room->backup->vars, gGameVars, sizeof(struct RoomBackup));
    room->maySwitch = room->backup->maySwitch;
    room->playerSteers = room->backup->playerSteers;
    room->leader = room->backup->leader;
    room->joinsOnTouch = room->backup->joinsOnTouch;
    room->together = room->backup->together;
    room->switching = room->backup->switching;
    room->joinsOnLeave = room->backup->joinsOnLeave;
    room->backup->taken = 0;
}

/* Lets every person, sign and enemy look at what it touches: the bros first, as far as they can be touched
 * in the state they are in, then the other objects. Broken barrels and rocks vanish. */
void room_step_contacts(struct Room *room)
{
    s32 first;
    struct FieldObj **slot;

    if (room->charStart != 0)
    {
        u32 remaining;

        slot = &room->entries[room->charStart];
        for (remaining = room->charCount; remaining != 0; remaining--)
        {
            if (!room->changingPlaces)
            {
                if (room->pairMove != PAIR_MOVE_UNDERGROUND)
                    OBJ_CALL(*slot, resolveContacts, &room->entries[room->leader], 1, 0);
                if (!room->together || room->pairMove == PAIR_MOVE_UNDERGROUND)
                {
                    OBJ_CALL(*slot, resolveContacts, &room->entries[room->leader ^ 1], 1, 0);
                }
            }

            OBJ_CALL(*slot, resolveContacts, &room->entries[2], room->entryCount - 2, 0);
            slot++;
        }
    }

    if (room->boardStart != 0)
    {
        struct FieldObj **slot = &room->entries[room->boardStart];
        u32 remaining = room->boardCount;

        while (remaining != 0)
        {
            u32 sel;
            u32 count;

            if (room->pairMove == PAIR_MOVE_UNDERGROUND)
            {
                OBJ_CALL(*slot, resolveContacts, room->entries, 1, 0);
                sel = 2;
                count = room->entryCount - 2;
            }
            else
            {
                sel = 0;
                count = room->entryCount;
            }

            OBJ_CALL(*slot, resolveContacts, &room->entries[sel], count, 0);
            remaining--;
            slot++;
        }
    }

    if (room->enemyStart != 0)
    {
        struct FieldObj **slot = &room->entries[room->enemyStart];
        u32 remaining = room->enemyCount;

        while (remaining != 0)
        {
            u32 sel;
            u32 count;

            if (room->pairMove == PAIR_MOVE_BARREL)
            {
                sel = 1;
                count = room->entryCount - 1;
            }
            else
            {
                sel = 2;
                count = room->entryCount - 2;
            }

            OBJ_CALL(*slot, resolveContacts, &room->entries[sel], count, 0);
            enemy_end_blink(*slot);
            remaining--;
            slot++;
        }
    }

    if (room->barrelStart != 0)
        first = room->barrelStart;
    else if (room->rockStart != 0)
        first = room->rockStart;
    else
        first = 0;

    if (first > 0)
    {
        u32 remaining;

        slot = &room->entries[first];
        remaining = room->barrelCount + room->rockCount;
        while (remaining != 0)
        {
            struct FieldObj *e = *slot;

            if (e->sprite->anim == ANIM_BREAKS && e->sprite->flags.animDone)
            {
                obj_set_visible(e, 0);
                (*slot)->state = 0;
                sprite_set_anim((*slot)->sprite, 0, 0, NULL, 0);
                (*slot)->sprite->flags.mode = ANIM_LOOP;
                (*slot)->sprite->flags.animDone = 0;
            }

            remaining--;
            slot++;
        }
    }
}

/* Moves everything in the room but the bros, from the first object of any kind on. */
void room_step_entries(struct Room *room)
{
    s32 first;
    u32 remaining;
    struct FieldObj **slot;

    if (room->charStart != 0)
        first = room->charStart;
    else if (room->boardStart != 0)
        first = room->boardStart;
    else if (room->enemyStart != 0)
        first = room->enemyStart;
    else if (room->barrelStart != 0)
        first = room->barrelStart;
    else if (room->rockStart != 0)
        first = room->rockStart;
    else if (room->blockStart != 0)
        first = room->blockStart;
    else
        first = 0;

    if (first > 0)
    {
        slot = &room->entries[first];
        remaining = room->entryCount - first;
        while (remaining != 0)
        {
            obj_check_move_end(*slot);
            OBJ_CALL(*slot, stopAtTiles);
            OBJ_CALL(*slot, updateDepth, room->entries, 0);
            obj_update_action(*slot);
            remaining--;
            slot++;
        }
    }
}

/* Which bros' boxes overlap that of object `idx`: bit 0 for Mario, bit 1 for Luigi. */
u32 room_bros_touching(struct Room *room, u32 idx)
{
    struct FieldObj *subject;
    struct FieldObj *other;
    u8 mask;
    s32 k;
    s32 leftS;
    s32 yS;
    s32 depthS;
    s32 leftO;
    s32 yO;
    s32 depthO;
    s32 lo;
    s32 hi;
    u32 fullO;

    subject = room->entries[idx];
    mask = 0;
    leftS = subject->posX - (subject->boxWidth >> 1);
    yS = subject->posY + subject->boxOfsY;
    depthS = subject->posZ;

    if (subject->zOffset > 0 || (subject->zOffset < 0 && subject->prev.zOffset < 0))
        depthS += subject->zOffset;
    for (k = 0; k < 2; k++)
    {
        other = room->entries[k];
        fullO = other->boxWidth;

        leftO = other->posX - (fullO >> 1);
        if (leftO < leftS)
        {
            hi = leftO + fullO;
            lo = leftS;
        }
        else
        {
            hi = subject->boxWidth + leftS;
            lo = leftO;
        }

        if (hi - lo <= 0)
            continue;

        yO = other->posY + other->boxOfsY;
        if (yO > yS)
            hi = yS - (yO - other->boxDepth);
        else
            hi = yO - (yS - subject->boxDepth);

        if (hi <= 0)
            continue;

        depthO = other->posZ;
        yO = other->zOffset;

        if (yO > 0 || (yO < 0 && other->prev.zOffset < 0))
            depthO += yO;
        if (depthO <= depthS)
            hi = depthO + other->boxHeight - depthS;
        else
            hi = depthS + subject->boxHeight - depthO;

        if (hi < 0)
            continue;
        mask |= 1 << k;
    }

    return mask;
}

/* Whether the player asks for something (enum RoomKeys). */
bool room_test_keys(struct Room *room, u32 which)
{
    if (room->phase <= ROOM_ENTER)
        return false;
    if (which > KEYS_SHOULDERS_HELD)
        return false;

    switch (which)
    {
    case KEYS_FRONT_BUTTON:
    {
        struct KeyRecord *keys = room->keys;

        if ((keys->held & (L_BUTTON | R_BUTTON)) == 0)
        {
            struct BroButtonState *bro = room->front->u.bro.button;

            if (keys->pressed & bro->key)
                return true;
        }
        break;
    }

    case KEYS_BACK_BUTTON:
    {
        struct KeyRecord *keys = room->keys;

        if ((keys->held & (L_BUTTON | R_BUTTON)) == 0)
        {
            struct BroButtonState *bro = room->back->u.bro.button;

            if (keys->pressed & bro->key)
                return true;
        }
        break;
    }

    case KEYS_FRONT_SWITCH:
    {
        struct KeyRecord *keys = room->keys;
        struct BroButtonState *bro = room->back->u.bro.button;

        if (keys->held & bro->switchKey)
            break;

        bro = room->front->u.bro.button;
        if (keys->pressed & bro->switchKey)
            return true;
        break;
    }

    case KEYS_BACK_SWITCH:
    {
        struct KeyRecord *keys = room->keys;
        struct BroButtonState *bro = room->front->u.bro.button;

        if (keys->held & bro->switchKey)
            break;

        bro = room->back->u.bro.button;
        if (keys->pressed & bro->switchKey)
            return true;
        break;
    }

    case KEYS_CHANGE_PLACES:
        if (room->keys->pressed & START_BUTTON)
            return true;
        break;

    case KEYS_MENU:
        if ((room->keys->held & (L_BUTTON | R_BUTTON)) == 0 && room->keys->pressed == SELECT_BUTTON)
            return true;
        break;

    case KEYS_SHOULDERS_PRESSED:
        /* pressed R with L held */
        if ((room->keys->held & L_BUTTON) && (room->keys->pressed & R_BUTTON))
            return true;

        /* pressed L with R held */
        if ((room->keys->held & R_BUTTON) && (room->keys->pressed & L_BUTTON))
            return true;
        break;

    case KEYS_SHOULDERS_HELD:
        if ((gSys.keys[0].held & (L_BUTTON | R_BUTTON)) == (L_BUTTON | R_BUTTON))
            return true;
        break;
    }

    return false;
}

/* Follows the Konami code: up to half a second between the keys, then it starts over. Returns 1 when it is
 * complete; nothing in the game uses that. */
bool room_step_konami_code(struct Room *room)
{
    if (gSys.keys[0].pressed != 0)
    {
        if (gSys.keys[0].pressed == gKonamiCodeKeys[room->konamiPos])
        {
            room->konamiPos++;
            if ((u8)room->konamiPos == KONAMI_CODE_LENGTH)
            {
                room->konamiPos = 0;
                room->konamiTimer = -1;
                return true;
            }

            room->konamiTimer = 30;
        }
        else
        {
            room->konamiPos = 0;
            room->konamiTimer = -1;
        }
    }

    room->konamiTimer--;
    if (room->konamiTimer <= 0)
    {
        room->konamiPos = 0;
        room->konamiTimer = -1;
    }

    return false;
}
