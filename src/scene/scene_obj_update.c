/* Per-frame update of the scene object, and the save and restore of its state. */

#include "global.h"
#include "struct/script.h"
#include "struct/room.h"
#include "struct/vtable.h"
#include "effect/effect_state.h"
#include "field/hit_block.h"
#include "field/map_loader.h"
#include "field/obj_collision.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"
#include "field/pair_ab_step.h"
#include "field/pair_moves.h"
#include "field/pair_steps.h"
#include "field/pair_sub_actions.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "scene/pair_frame.h"
#include "system/agb_main.h"
#include "system/link_window.h"
#include "text/text_window.h"
#include "field/obj_entry_update.h"
#include "field/obj_flags.h"
#include "scene/entity_update.h"
#include "scene/scene_obj_state.h"
#include "field/obj_boxes.h"
#include "scene/scene_obj_update.h"
#include "struct/sys.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "scene/scene_modes.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"

void enemy_step_toss(struct FieldObj *part);
void shot_place_sprite(struct WaterShot *obj, s32 camX, s32 camY);

/* Per-frame update of the scene object. */
void scene_obj_update(struct Room *obj)
{
    s32 lvl;
    struct FieldObj **parts; /* walks obj->entries or a slice of it */
    s32 a;
    s32 b;
    struct FieldObj *linked;
    struct WaterShot **p; /* walks obj->shots (the advance and the OAM loops) */
    struct RoomZone *zone;
    s32 i;

    if (obj->slot != -1)
    {
        unload_scene(obj);
        return;
    }
    if (obj->startsBattle)
    {
        obj_start_battle(obj);
        return;
    }
    if (obj->menuId != -2)
    {
        object_start_kind(obj);
        return;
    }
    if (obj->opensSaveMenu)
    {
        object_start_flag(obj);
        return;
    }
    if (obj->opensMap)
    {
        object_start_sign(obj);
        return;
    }
    if (obj->opensShop)
    {
        obj_start_scene_mode2(obj);
        return;
    }
    if (obj->gameOver)
    {
        scene_transition_step(obj);
        return;
    }
    if (obj->startsEnding)
    {
        scene_end_begin(obj);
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
        sprites_obj_step_move(obj);
        obj->battleScrolling = obj_has_pending_bits(obj);
    }

    switch (obj->phase)
    {
    case ROOM_IDLE:
        break;
    case ROOM_ENTER:
        if ((u8)object_mode_check(obj))
            break;
        if (obj->entering)
            break;
        obj->phase = ROOM_PLAY;
        obj->suspended = 0;
        obj->noContacts = 0;
        break;
    case ROOM_PLAY:
        if (obj->restoresColour9 && !(u8)object_mode_check(obj))
        {
            BG_PALETTE(15)[9] = obj->savedColour9;
            obj->restoresColour9 = 0;
            gSys.bgPalDirty |= 0x8000;
        }
        update_link_slot();
        obj_sequence_step(obj);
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
        sprites_obj_step_move(obj);
        if ((u8)obj_has_pending_bits(obj))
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
        obj->front->u.bro.button->key = 1;
        obj->front->u.bro.button->switchKey = 0x100;
        obj->back->u.bro.button->key = 2;
        obj->back->u.bro.button->switchKey = 0x200;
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
            if ((u8)object_mode_check(obj))
                break;
            set_0d80_slot(NULL, 0);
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
            draw_entity_sprite(obj);
            obj->cameSurfing = obj->phase == ROOM_CHANGE_ROOM_SURFING;
            break;
        case ROOM_UNLOAD:
            set_scene_slot(obj, 0);
            unload_scene(obj);
            obj->suspended = 1;
            break;
        case ROOM_MENU:
            set_obj_12c_field(obj, -1);
            object_start_kind(obj);
            obj->suspended = 1;
            break;
        case ROOM_SAVE_MENU:
            set_obj_flags_12c_bit0(obj);
            object_start_flag(obj);
            obj->suspended = 1;
            break;
        case ROOM_MAP:
            set_obj_flags_12c_bit1(obj);
            object_start_sign(obj);
            obj->suspended = 1;
            break;
        case ROOM_SHOP:
            set_scene_state(obj, 0, 0);
            obj_start_scene_mode2(obj);
            obj->suspended = 1;
            break;
        case ROOM_GAME_OVER:
            set_scene_loaded(obj);
            scene_transition_step(obj);
            return;
        case ROOM_ENDING:
            set_scene_flag_20(obj);
            scene_end_begin(obj);
            return;
        case ROOM_SWITCH_ROOM:
        {
            u8 one[1];

            bro_update_button(obj, obj->front, 0, 0);
            bro_update_button(obj, obj->back, 0, 0);
            one[0] = 1;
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

                obj->leftBro = one[0] ^ obj->leader;
                obj->leftBroRoom = obj->room;
                obj->leftBroDir = obj->back->dir;
                obj->leftBroX = obj->back->posX;
                obj->leftBroY = obj->back->posY;
                obj->leftBroZ = obj->back->posZ;
                obj->leftBroZOffset = obj->back->zOffset;
                obj->front->u.bro.busy = 0;
                obj->back->u.bro.busy = 0;
                obj_reinit(obj, id, 0, dir, x, y, z + zb, 0, 0, -1, (u8)1);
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
        obj_set_draw_attrs(obj, obj->touchedBattleId, obj->battleEntry, obj->battleBody != 0,
                           obj->battleStart, -1, -1, 0, 0, 0, obj->battleBro);
        obj_start_battle(obj);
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
                        play_sound(!ROOM_LUIGI_LEADS(obj) ? 0x1B : 9, -1);
                        bros_change_places(obj, 0);
                    }
                }
                else
                {
                    if (obj->leftBro == 0x1F)
                        play_sound(!ROOM_LUIGI_LEADS(obj) ? 0x1B : 9, -1);
                    else if (obj->back->u.bro.button->savedPosB[0] != -1)
                    {
                        obj->back->u.bro.button->listPos[0] = obj->back->u.bro.button->savedPosB[0];
                        obj->back->u.bro.button->savedPosB[0] = -1;
                    }
                    room_switch_bro(obj, 0);
                    if (obj->leftBro != 0x1F)
                    {
                        obj->front->u.bro.button->savedPosB[0] = obj->front->u.bro.button->listPos[0];
                        obj->front->u.bro.button->listPos[0] = 0;
                    }
                }
            }
            else
                play_buzzer(obj);
        }
        if (room_test_keys(obj, KEYS_MENU) && test_flag(gSaveData->roomFlags, NULL, 0x224))
        {
            if (!obj->inAction)
            {
                set_object_mode(obj, 2, 8, 0, 0xFFFF, 0xFFFF);
                play_sound(0x54, -1);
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
        for (i = 0; i < 8; i++, p++)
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
        else if (obj->camX > obj->mapWidth - 0xF0)
            obj->camX = obj->mapWidth - 0xF0;
        if (obj->camY < 0)
            obj->camY = 0;
        else if (obj->camY > obj->mapHeight - 0xA0)
            obj->camY = obj->mapHeight - 0xA0;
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
            j = 8;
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
        if (obj->front->standingOn != -1)
        {
            linked = obj->entries[obj->front->standingOn];
            lvl = (u8)(linked->sprite->priority.bits.prio1 > linked->sprite->priority.bits.prio0
                           ? linked->sprite->priority.bits.prio0
                           : linked->sprite->priority.bits.prio1);
            if (lvl < obj->front->sprite->priority.bits.prio0)
                obj->front->sprite->priority.bits.prio0 = lvl;
            if (lvl < obj->front->sprite->priority.bits.prio1)
                obj->front->sprite->priority.bits.prio1 = lvl;
            if (lvl < obj->front->u.bro.attached->priority.bits.prio0)
                obj->front->u.bro.attached->priority.bits.prio0 = lvl;
            if (lvl < obj->front->u.bro.attached->priority.bits.prio1)
                obj->front->u.bro.attached->priority.bits.prio1 = lvl;
            if (obj->front->sprite->depth >= linked->sprite->depth)
                obj->front->sprite->depth = linked->sprite->depth - 1;
            if (obj->front->u.bro.attached->depth >= linked->sprite->depth)
                obj->front->u.bro.attached->depth = linked->sprite->depth - 1;
        }
        if (obj->back->standingOn != -1)
        {
            linked = obj->entries[obj->back->standingOn];
            lvl = (u8)(linked->sprite->priority.bits.prio1 > linked->sprite->priority.bits.prio0
                           ? linked->sprite->priority.bits.prio0
                           : linked->sprite->priority.bits.prio1);
            if (lvl < obj->back->sprite->priority.bits.prio0)
                obj->back->sprite->priority.bits.prio0 = lvl;
            if (lvl < obj->back->sprite->priority.bits.prio1)
                obj->back->sprite->priority.bits.prio1 = lvl;
            if (lvl < obj->back->u.bro.attached->priority.bits.prio0)
                obj->back->u.bro.attached->priority.bits.prio0 = lvl;
            if (lvl < obj->back->u.bro.attached->priority.bits.prio1)
                obj->back->u.bro.attached->priority.bits.prio1 = lvl;
            if (obj->back->sprite->depth >= linked->sprite->depth)
                obj->back->sprite->depth = linked->sprite->depth - 1;
            if (obj->back->u.bro.attached->depth >= linked->sprite->depth)
                obj->back->u.bro.attached->depth = linked->sprite->depth - 1;
        }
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
        update_entry_sprites(obj);
        update_obj_list();
        if (obj->front->u.bro.sides || obj->front->u.bro.kind)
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

/* Takes a copy of the game's variables and of the room's flags that go with them. */
void scene_obj_return_copy(struct Room *obj)
{
    CpuCopy32(gSaveData, (u8 *)obj->backup + 4, 0x574);
    obj->backup->maySwitch = obj->maySwitch;
    obj->backup->playerSteers = obj->playerSteers;
    obj->backup->leader = obj->leader;
    obj->backup->joinsOnTouch = obj->joinsOnTouch;
    obj->backup->together = obj->together;
    obj->backup->switching = obj->switching;
    obj->backup->joinsOnLeave = obj->joinsOnLeave;
    obj->backup->taken = 1;
}

/* Goes back to the copy scene_obj_return_copy took. */
void obj_pack_attrs(struct Room *obj)
{
    CpuCopy32((u8 *)obj->backup + 4, gSaveData, 0x574);
    obj->maySwitch = obj->backup->maySwitch;
    obj->playerSteers = obj->backup->playerSteers;
    obj->leader = obj->backup->leader;
    obj->joinsOnTouch = obj->backup->joinsOnTouch;
    obj->together = obj->backup->together;
    obj->switching = obj->backup->switching;
    obj->joinsOnLeave = obj->backup->joinsOnLeave;
    obj->backup->taken = 0;
}
