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
#define RAISE_TO(sprite_, prio)                  \
    if ((prio) < (sprite_)->priority.bits.prio0) \
        (sprite_)->priority.bits.prio0 = (prio); \
    if ((prio) < (sprite_)->priority.bits.prio1) \
        (sprite_)->priority.bits.prio1 = (prio);

#define BRO_DRAW_ABOVE_SUPPORT(room, bro_)                                                      \
    if ((bro_)->standingOn != -1)                                                               \
    {                                                                                           \
        support = (room)->entries[(bro_)->standingOn];                                          \
        prio = (u8)(support->sprite->priority.bits.prio1 > support->sprite->priority.bits.prio0 \
                        ? support->sprite->priority.bits.prio0                                  \
                        : support->sprite->priority.bits.prio1);                                \
        RAISE_TO((bro_)->sprite, prio)                                                          \
        RAISE_TO((bro_)->u.bro.attached, prio)                                                  \
        if ((bro_)->sprite->depth >= support->sprite->depth)                                    \
            (bro_)->sprite->depth = support->sprite->depth - 1;                                 \
        if ((bro_)->u.bro.attached->depth >= support->sprite->depth)                            \
            (bro_)->u.bro.attached->depth = support->sprite->depth - 1;                         \
    }

#define KONAMI_CODE_LENGTH 10

extern const u16 gKonamiCodeKeys[KONAMI_CODE_LENGTH];

/* One frame of a room that is loaded: opens the screen that was asked for, goes on with what the room is
 * doing (Room.phase), lets the bros and the objects move, then moves the camera and places all sprites. */
void room_update(struct Room *obj)
{
    struct FieldObj **parts; /* walks obj->entries or a slice of it */
    s32 a;
    s32 b;
    struct FieldObj *support;
    s32 prio;
    struct WaterShot **p; /* walks obj->shots (the advance and the OAM loops) */
    struct RoomZone *zone;
    s32 i;

    if (obj->minigame != NO_MINIGAME)
    {
        room_start_minigame(obj);
        return;
    }
    if (obj->startsBattle)
    {
        room_start_battle(obj);
        return;
    }
    if (obj->menuId != NO_MENU)
    {
        room_open_menu(obj);
        return;
    }
    if (obj->opensSaveMenu)
    {
        room_open_save_menu(obj);
        return;
    }
    if (obj->opensMap)
    {
        room_open_map(obj);
        return;
    }
    if (obj->opensShop)
    {
        room_open_shop(obj);
        return;
    }
    if (obj->gameOver)
    {
        room_start_game_over(obj);
        return;
    }
    if (obj->startsEnding)
    {
        room_start_ending(obj);
        return;
    }

    if (obj->messageDelay > 0)
    {
        obj->messageDelay--;
        if (obj->phase >= ROOM_ENTER && obj->phase <= ROOM_FILL_WATER && obj->messageDelay == 0)
            obj->messageDue = 1;
    }
    obj->prevFlying = obj->flying;
    if (!obj->inTransition && obj->battleScrolling)
    {
        room_step_scroll(obj);
        obj->battleScrolling = room_is_scrolling(obj);
    }

    switch (obj->phase)
    {
    case ROOM_IDLE:
        break;
    case ROOM_ENTER:
        if ((u8)room_fade_running(obj))
            break;
        if (obj->entering)
            break;
        obj->phase = ROOM_PLAY;
        obj->suspended = 0;
        obj->noContacts = 0;
        break;
    case ROOM_PLAY:
        if (obj->restoresColour9 && !(u8)room_fade_running(obj))
        {
            BG_PALETTE(15)[9] = obj->savedColour9;
            obj->restoresColour9 = 0;
            gSys.bgPalDirty |= 1 << 15;
        }
        key_sound_update();
        room_step_konami_code(obj);
        if (!obj->front->u.bro.joined && room_test_keys(obj, KEYS_SHOULDERS_PRESSED))
            bros_reset_buttons(obj, 3);
        if (obj->changingPlaces || obj->resumesPairMove)
            break;
        back_bro_check_button(obj, (u32)obj->keys);
        front_bro_check_button(obj, (u32)obj->keys);
        break;
    case ROOM_BROS_JOIN:
        obj_step_move(obj->back, obj->entries);
        if (obj_move_running(obj->back))
            break;
        obj->front->speedX = obj->front->speedY = obj->back->speedX = obj->back->speedY = 0;
        obj->front->moveStopsAtObjs = obj->front->moveStopsAtTiles = obj->back->moveStopsAtObjs =
            obj->back->moveStopsAtTiles = 0;
        obj->front->u.bro.busy = obj->back->u.bro.busy = 0;
        obj->back->moveSpeed = obj->front->moveSpeed = obj->front->walkSpeed;
        obj->together = 1;
        bros_line_up(obj, 0);
        switch (obj->pairMove)
        {
        case PAIR_MOVE_MINI:
            if (obj->back->index == 0)
            {
                obj->resumesPairMove = 1;
                bros_start_resize(obj);
            }
            break;
        case PAIR_MOVE_UNDERGROUND:
            if (obj->back->index == 1)
            {
                obj->resumesPairMove = 1;
                bro_dig_out(obj, obj->back);
            }
            break;
        case PAIR_MOVE_BARREL:
            if (obj->back->index == 1)
            {
                obj->resumesPairMove = 1;
                bro_break_barrel(obj, obj->back);
                obj->front->u.bro.busy = 1;
            }
            break;
        }
        obj->phase = ROOM_PLAY;
        obj->suspended = 0;
        break;
    case ROOM_SWITCH_LEADER:
        room_step_scroll(obj);
        if ((u8)room_is_scrolling(obj))
            break;
        if (obj->back->u.bro.button->savedPosB[0] != -1)
        {
            obj->back->u.bro.button->listPos[0] = obj->back->u.bro.button->savedPosB[0];
            obj->back->u.bro.button->savedPosB[0] = -1;
        }
        obj->front->u.bro.button->savedPosB[0] = obj->front->u.bro.button->listPos[0];
        obj->front->u.bro.button->listPos[0] = 0;
        if (obj->cameraTarget == obj->leader)
            obj->cameraTarget ^= 1;
        obj->leader ^= 1;
        gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)] = obj->leader;
        gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_CAMERA_TARGET)] = obj->cameraTarget;
        obj->front = obj->entries[obj->leader];
        obj->back = obj->entries[obj->leader ^ 1];
        obj->front->u.bro.leads = 1;
        obj->back->u.bro.leads = 0;
        obj->front->u.bro.button->key = A_BUTTON;
        obj->front->u.bro.button->switchKey = R_BUTTON;
        obj->back->u.bro.button->key = B_BUTTON;
        obj->back->u.bro.button->switchKey = L_BUTTON;
        obj->front->u.bro.busy = 0;
        obj->back->u.bro.busy = 0;
        bro_update_button(obj, obj->front, 0, 0);
        bro_update_button(obj, obj->back, 0, 0);
        zone = obj->zones[0];
        obj->zones[0] = obj->zones[1];
        obj->zones[1] = zone;
        obj->phase = ROOM_PLAY;
        obj->suspended = 0;
        break;
    case ROOM_FILL_WATER:
        if (--obj->timer > 0)
            break;
        bros_set_pair_move(obj, PAIR_MOVE_WATER, 0);
        obj->front->u.bro.busy = 0;
        obj->back->u.bro.busy = 0;
        obj->phase = ROOM_PLAY;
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
        if (!obj->fadedOut)
        {
            if ((u8)room_fade_running(obj))
                break;
            set_vblank_handler(NULL, 0);
            DmaStop(0);
            obj->fadedOut = 1;
            break;
        }
        switch (obj->phase)
        {
        case ROOM_CHANGE_ROOM:
        case ROOM_CHANGE_ROOM_SURFING:
            if (obj->pairMove == PAIR_MOVE_SURF && obj->phase != ROOM_CHANGE_ROOM_SURFING)
            {
                obj->exitDir = obj->front->dir;
                obj->exitHeading = obj->front->heading;
            }
            obj->front->u.bro.busy = 0;
            room_take_exit(obj);
            obj->cameSurfing = obj->phase == ROOM_CHANGE_ROOM_SURFING;
            break;
        case ROOM_UNLOAD:
            room_request_minigame(obj, 0);
            room_start_minigame(obj);
            obj->suspended = 1;
            break;
        case ROOM_MENU:
            room_request_menu(obj, -1);
            room_open_menu(obj);
            obj->suspended = 1;
            break;
        case ROOM_SAVE_MENU:
            room_request_save_menu(obj);
            room_open_save_menu(obj);
            obj->suspended = 1;
            break;
        case ROOM_MAP:
            room_request_map(obj);
            room_open_map(obj);
            obj->suspended = 1;
            break;
        case ROOM_SHOP:
            room_request_shop(obj, 0, 0);
            room_open_shop(obj);
            obj->suspended = 1;
            break;
        case ROOM_GAME_OVER:
            room_request_game_over(obj);
            room_start_game_over(obj);
            return;
        case ROOM_ENDING:
            room_request_ending(obj);
            room_start_ending(obj);
            return;
        case ROOM_SWITCH_ROOM:
        {
            bro_update_button(obj, obj->front, 0, 0);
            bro_update_button(obj, obj->back, 0, 0);
            obj->leader ^= 1;
            gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)] = obj->leader;
            obj->back = obj->entries[obj->leader ^ 1];
            {
                u16 id = obj->leftBroRoom;
                u8 dir = obj->leftBroDir;
                s32 x = obj->leftBroX;
                s32 y = obj->leftBroY;
                s32 z = obj->leftBroZ;
                s32 zb = obj->leftBroZOffset;

                obj->leftBro = obj->leader ^ 1;
                obj->leftBroRoom = obj->room;
                obj->leftBroDir = obj->back->dir;
                obj->leftBroX = obj->back->posX;
                obj->leftBroY = obj->back->posY;
                obj->leftBroZ = obj->back->posZ;
                obj->leftBroZOffset = obj->back->zOffset;
                obj->front->u.bro.busy = 0;
                obj->back->u.bro.busy = 0;
                room_change_room(obj, id, 0, dir, x, y, z + zb, 0, 0, -1, (u8)1);
                obj->front->u.bro.leads = 1;
                obj->back->u.bro.leads = 0;
            }
            break;
        }
        }
        obj->phase = ROOM_IDLE;
        return;
    case ROOM_BATTLE:
        if (obj->fadedOut)
            break;
        room_step_battle_transition(obj);
        if (room_in_transition(obj))
            break;
        obj->fadedOut = 1;
        if (!obj->transitionToBattle)
            break;
        room_set_battle(obj, obj->touchedBattleId, obj->battleEntry, obj->battleBody != 0, obj->battleStart,
                        -1, -1, 0, 0, 0, obj->battleBro);
        room_start_battle(obj);
        obj->phase = ROOM_IDLE;
        return;
    }

    bros_update_exhausted(obj);
    room_slide_buttons(obj);
    if (obj->phase == ROOM_PLAY)
    {
        if (room_test_keys(obj, KEYS_CHANGE_PLACES) && !obj->changingPlaces && obj->front->jumpFrame == -1 &&
            obj->back->jumpFrame == -1 && obj->front->action <= ACTION_WALK &&
            obj->back->action <= ACTION_WALK)
        {
            if (obj->maySwitch)
            {
                if (obj->together)
                {
                    if (obj_compare_depth(obj->front, obj->back) == 0)
                    {
                        play_sound(SOUND_SWITCH_BRO(obj), -1);
                        bros_change_places(obj, 0);
                    }
                }
                else
                {
                    if (obj->leftBro == NO_BRO_LEFT)
                        play_sound(SOUND_SWITCH_BRO(obj), -1);
                    else if (obj->back->u.bro.button->savedPosB[0] != -1)
                    {
                        obj->back->u.bro.button->listPos[0] = obj->back->u.bro.button->savedPosB[0];
                        obj->back->u.bro.button->savedPosB[0] = -1;
                    }
                    room_switch_bro(obj, 0);
                    if (obj->leftBro != NO_BRO_LEFT)
                    {
                        obj->front->u.bro.button->savedPosB[0] = obj->front->u.bro.button->listPos[0];
                        obj->front->u.bro.button->listPos[0] = 0;
                    }
                }
            }
            else
                play_buzzer(obj);
        }
        if (room_test_keys(obj, KEYS_MENU) && test_flag(gGameVars->roomFlags, NULL, FLAG_MENU_ON))
        {
            if (!obj->inAction)
            {
                room_start_fade(obj, FADE_OUT, 8, 0, 0xFFFF, 0xFFFF);
                play_sound(SOUND_OPEN_MENU, -1);
                obj->phase = ROOM_MENU;
            }
            else
                play_buzzer(obj);
        }
    }

    if (!obj->inTransition || (s8)obj->gfxState < 0)
    {
        parts = obj->entries;
        {
            s32 j = obj->entryCount;

            for (; j != 0; j--, parts++)
            {
                if (*parts != NULL)
                {
                    OBJ_CALL(*parts, clearContacts);
                    OBJ_CALL(*parts, stepBlink);
                }
            }
        }
        if (obj->blockStart != 0)
        {
            struct FieldObj **list = &obj->entries[obj->blockStart];
            s32 j = obj->blockCount;

            for (; j != 0; j--, list++)
            {
                if (!(*list)->disabled)
                    block_step_anim(*list, obj->task.runCount);
            }
        }
        if (obj->walkerStart != 0)
        {
            s32 j;

            parts = &obj->entries[obj->walkerStart];
            j = obj->walkerCount;
            for (; j != 0; j--, parts++)
            {
                if (!(*parts)->moveHeld)
                    obj_step_jump(*parts);
            }
        }
        if (obj->changingPlaces)
            bros_step_change_places(obj);
        if (!obj->battleScrolling)
        {
            if (obj->inTransition)
                bros_step_battle_start(obj);
            else if (obj->front->u.bro.joined)
                bros_update(obj);
            else
                bros_step_walking(obj);
        }
        bros_check_buttons(obj);
        bro_update_doing(obj->front, obj->pairMove);
        bro_update_doing(obj->back, obj->pairMove);
        if (obj->enemyCount != 0)
        {
            struct FieldObj **list = &obj->entries[obj->enemyStart];
            s32 j = obj->enemyCount;

            for (; j != 0; j--, list++)
                enemy_step_toss(*list);
        }
        p = obj->shots;
        for (i = 0; i < ROOM_SHOTS; i++, p++)
            shot_step(*p, obj->entries, obj->entryCount);
    }

    if (!obj->inTransition || (s8)obj->gfxState <= 0)
    {
        if (obj->phase != ROOM_CHANGE_ROOM && obj->phase != ROOM_CHANGE_ROOM_SURFING && obj->cameraFollows &&
            !obj->cameraAxes)
            camera_update(obj, obj->cameraTarget);
        obj->camX = obj->scrollX + obj->shakeX;
        obj->camY = obj->scrollY + obj->shakeY;
        if (obj->camX < 0)
            obj->camX = 0;
        else if (obj->camX > obj->mapWidth - SCREEN_WIDTH)
            obj->camX = obj->mapWidth - SCREEN_WIDTH;
        if (obj->camY < 0)
            obj->camY = 0;
        else if (obj->camY > obj->mapHeight - SCREEN_HEIGHT)
            obj->camY = obj->mapHeight - SCREEN_HEIGHT;
        parts = obj->entries;
        if (!obj->inTransition)
        {
            s32 j = obj->entryCount;

            for (; j != 0; j--, parts++)
            {
                OBJ_CALL(*parts, placeSprite, obj->camX, obj->camY, obj->entries);
                OBJ_CALL(*parts, refreshMotion, 0);
                OBJ_CALL(*parts, updatePriority);
            }
        }
        else
        {
            s32 j = obj->entryCount;

            for (; j != 0; j--, parts++)
            {
                OBJ_CALL(*parts, placeSprite, obj->camX, obj->camY, obj->entries);
                OBJ_CALL(*parts, updatePriority);
            }
        }
        {
            s32 j;

            p = obj->shots;
            j = ROOM_SHOTS;
            for (; j != 0; j--, p++)
            {
                shot_place_sprite(*p, obj->camX, obj->camY);
                shot_update_priority(*p);
            }
        }
    }

    if (!obj->inTransition || (s8)obj->gfxState < 0)
    {
        if (obj->together && obj->front->posY == obj->back->posY)
        {
            if (obj->drawnInFront == 1)
                obj->front->sprite->depth--;
            else if (obj->drawnInFront == 2)
                obj->back->sprite->depth--;
        }
        BRO_DRAW_ABOVE_SUPPORT(obj, obj->front)
        BRO_DRAW_ABOVE_SUPPORT(obj, obj->back)
        if ((a = obj->front->posY) / 256 < (b = obj->back->posY) / 256 ||
            (a / 256 == b / 256 && obj->drawnInFront == 2))
        {
            obj_sort_among(obj->front, obj->entries, obj->entryCount);
            obj_sort_among(obj->back, obj->entries, obj->entryCount);
        }
        else
        {
            obj_sort_among(obj->back, obj->entries, obj->entryCount);
            {
                struct FieldObj **list = obj->entries;

                obj_sort_among(obj->front, obj->pairMove == PAIR_MOVE_UNDERGROUND ? list + 1 : list,
                               obj->pairMove == PAIR_MOVE_UNDERGROUND ? obj->entryCount - 1
                                                                      : obj->entryCount);
            }
        }
        room_place_popups(obj);
        sprites_step_anims();
        if (obj->front->u.bro.sides || obj->front->u.bro.contact)
            obj->contactKeys = obj->keys->held;
    }

    field_map_aim_camera(obj->map, obj->camX, obj->camY);
    if (obj->messageDue)
    {
        u8 *text = obj->gfx->message;

        field_script_show_window((u32)obj->script, !obj->messageAtBottom ? 4 : 0x74, text, 0);
        obj->messageDue = 0;
    }
}

/* Takes a copy of the game's variables and of the room's flags that go with them. BUG: it copies four bytes
 * too many, past the end of the block. */
void room_save_backup(struct Room *obj)
{
    CpuCopy32(gGameVars, obj->backup->vars, sizeof(struct RoomBackup));
    obj->backup->maySwitch = obj->maySwitch;
    obj->backup->playerSteers = obj->playerSteers;
    obj->backup->leader = obj->leader;
    obj->backup->joinsOnTouch = obj->joinsOnTouch;
    obj->backup->together = obj->together;
    obj->backup->switching = obj->switching;
    obj->backup->joinsOnLeave = obj->joinsOnLeave;
    obj->backup->taken = 1;
}

/* Goes back to the copy room_save_backup took. */
void room_restore_backup(struct Room *obj)
{
    CpuCopy32(obj->backup->vars, gGameVars, sizeof(struct RoomBackup));
    obj->maySwitch = obj->backup->maySwitch;
    obj->playerSteers = obj->backup->playerSteers;
    obj->leader = obj->backup->leader;
    obj->joinsOnTouch = obj->backup->joinsOnTouch;
    obj->together = obj->backup->together;
    obj->switching = obj->backup->switching;
    obj->joinsOnLeave = obj->backup->joinsOnLeave;
    obj->backup->taken = 0;
}

/* Lets every person, sign and enemy look at what it touches: the bros first, as far as they can be touched
 * in the state they are in, then the other objects. Broken barrels and rocks vanish. */
void room_step_contacts(struct Room *obj)
{
    s32 first;
    struct FieldObj **slot;

    if (obj->charStart != 0)
    {
        u32 remaining;

        slot = &obj->entries[obj->charStart];
        for (remaining = obj->charCount; remaining != 0; remaining--)
        {
            if (!obj->changingPlaces)
            {
                if (obj->pairMove != PAIR_MOVE_UNDERGROUND)
                    OBJ_CALL(*slot, resolveContacts, &obj->entries[obj->leader], 1, 0);
                if (!obj->together || obj->pairMove == PAIR_MOVE_UNDERGROUND)
                {
                    OBJ_CALL(*slot, resolveContacts, &obj->entries[obj->leader ^ 1], 1, 0);
                }
            }
            OBJ_CALL(*slot, resolveContacts, &obj->entries[2], obj->entryCount - 2, 0);
            slot++;
        }
    }
    if (obj->boardStart != 0)
    {
        struct FieldObj **slot = &obj->entries[obj->boardStart];
        u32 remaining = obj->boardCount;

        while (remaining != 0)
        {
            u32 sel;
            u32 count;

            if (obj->pairMove == PAIR_MOVE_UNDERGROUND)
            {
                OBJ_CALL(*slot, resolveContacts, obj->entries, 1, 0);
                sel = 2;
                count = obj->entryCount - 2;
            }
            else
            {
                sel = 0;
                count = obj->entryCount;
            }
            OBJ_CALL(*slot, resolveContacts, &obj->entries[sel], count, 0);
            remaining--;
            slot++;
        }
    }
    if (obj->enemyStart != 0)
    {
        struct FieldObj **slot = &obj->entries[obj->enemyStart];
        u32 remaining = obj->enemyCount;

        while (remaining != 0)
        {
            u32 sel;
            u32 count;

            if (obj->pairMove == PAIR_MOVE_BARREL)
            {
                sel = 1;
                count = obj->entryCount - 1;
            }
            else
            {
                sel = 2;
                count = obj->entryCount - 2;
            }
            OBJ_CALL(*slot, resolveContacts, &obj->entries[sel], count, 0);
            enemy_end_blink(*slot);
            remaining--;
            slot++;
        }
    }
    if (obj->barrelStart != 0)
        first = obj->barrelStart;
    else if (obj->rockStart != 0)
        first = obj->rockStart;
    else
        first = 0;
    if (first > 0)
    {
        u32 remaining;

        slot = &obj->entries[first];
        remaining = obj->barrelCount + obj->rockCount;
        while (remaining != 0)
        {
            struct FieldObj *e = *slot;

            if (e->sprite->anim == 1 && e->sprite->flags.bits.animDone)
            {
                obj_set_visible(e, 0);
                (*slot)->state = 0;
                sprite_set_anim((*slot)->sprite, 0, 0, NULL, 0);
                (*slot)->sprite->flags.bits.mode = ANIM_LOOP;
                (*slot)->sprite->flags.bits.animDone = 0;
            }
            remaining--;
            slot++;
        }
    }
}

/* Moves everything in the room but the bros, from the first object of any kind on. */
void room_step_entries(struct Room *obj)
{
    s32 first;
    u32 remaining;
    struct FieldObj **slot;

    if (obj->charStart != 0)
        first = obj->charStart;
    else if (obj->boardStart != 0)
        first = obj->boardStart;
    else if (obj->enemyStart != 0)
        first = obj->enemyStart;
    else if (obj->barrelStart != 0)
        first = obj->barrelStart;
    else if (obj->rockStart != 0)
        first = obj->rockStart;
    else if (obj->blockStart != 0)
        first = obj->blockStart;
    else
        first = 0;

    if (first > 0)
    {
        slot = &obj->entries[first];
        remaining = obj->entryCount - first;
        while (remaining != 0)
        {
            obj_check_move_end(*slot);
            OBJ_CALL(*slot, stopAtTiles);
            OBJ_CALL(*slot, updateDepth, obj->entries, 0);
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
u8 room_test_keys(struct Room *room, u32 which)
{
    if (room->phase <= ROOM_ENTER)
        return 0;
    if (which > KEYS_SHOULDERS_HELD)
        return 0;
    switch (which)
    {
    case KEYS_FRONT_BUTTON:
    {
        struct KeyRecord *keys = room->keys;

        if ((keys->held & (L_BUTTON | R_BUTTON)) == 0)
        {
            struct BroButtonState *bro = room->front->u.bro.button;

            if (keys->pressed & bro->key)
                return 1;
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
                return 1;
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
            return 1;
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
            return 1;
        break;
    }
    case KEYS_CHANGE_PLACES:
        if (room->keys->pressed & START_BUTTON)
            return 1;
        break;
    case KEYS_MENU:
        if ((room->keys->held & (L_BUTTON | R_BUTTON)) == 0 && room->keys->pressed == SELECT_BUTTON)
            return 1;
        break;
    case KEYS_SHOULDERS_PRESSED:
        /* pressed R with L held */
        if ((room->keys->held & L_BUTTON) && (room->keys->pressed & R_BUTTON))
            return 1;
        /* pressed L with R held */
        if ((room->keys->held & R_BUTTON) && (room->keys->pressed & L_BUTTON))
            return 1;
        break;
    case KEYS_SHOULDERS_HELD:
        if ((gSys.keys[0].held & (L_BUTTON | R_BUTTON)) == (L_BUTTON | R_BUTTON))
            return 1;
        break;
    }
    return 0;
}

/* Follows the Konami code: up to half a second between the keys, then it starts over. Returns 1 when it is
 * complete; nothing in the game uses that. */
u32 room_step_konami_code(struct Room *obj)
{
    if (gSys.keys[0].pressed != 0)
    {
        if (gSys.keys[0].pressed == gKonamiCodeKeys[obj->konamiPos])
        {
            obj->konamiPos++;
            if ((u8)obj->konamiPos == KONAMI_CODE_LENGTH)
            {
                obj->konamiPos = 0;
                obj->konamiTimer = -1;
                return 1;
            }
            obj->konamiTimer = 30;
        }
        else
        {
            obj->konamiPos = 0;
            obj->konamiTimer = -1;
        }
    }
    obj->konamiTimer--;
    if ((s16)obj->konamiTimer <= 0)
    {
        obj->konamiPos = 0;
        obj->konamiTimer = -1;
    }
    return 0;
}
