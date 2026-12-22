/* Per-frame update of the scene object, and the save and restore of its state. */

#include "global.h"
#include "struct/script.h"
#include "struct/room.h"
#include "struct/vt_slot.h"
#include "structs.h"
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

struct AttrBits
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
};

struct PackObj
{
    u8 filler0[0x20];
    u8 *attrPtr;
    u8 filler24[0x208 - 0x24];
    struct AttrBits attrs;
};

/* Room.flags208 read as a word and masked to the field that says which lead is in front
   (bits 15-16): 0x8000 means lead 1, 0x10000 means lead 2 */

static inline void dma_cnt_stop(u8 *base)
{
    *(vu16 *)(base + 0xA) &= 0xC5FF;
    *(vu16 *)(base + 0xA) &= 0x7FFF;
    *(vu16 *)(base + 0xA);
}

/* returns 1 when bits 0-1 of flagsF9 are set, else 0; the result is wider than a byte, so a
   caller that only tests it narrows it to u8 first */
void obj_update_mode(struct FieldObj *part);
void write_oam_entry(struct WaterShot *obj, s32 camX, s32 camY);

/* Per-frame update of the scene object. */
void scene_obj_update(struct Room *obj)
{
    s32 lvl;
    struct FieldObj **parts; /* walks obj->entries or a slice of it */
    s32 a;
    s32 b;
    struct FieldObj *linked;
    struct WaterShot **p; /* walks obj->shots (the advance and the OAM loops) */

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
    if (obj->unk12C_0)
    {
        object_start_flag(obj);
        return;
    }
    if (obj->unk12C_1)
    {
        object_start_sign(obj);
        return;
    }
    if (obj->unk12D_0)
    {
        obj_start_scene_mode2(obj);
        return;
    }
    if (obj->gameOver)
    {
        scene_transition_step(obj);
        return;
    }
    if (obj->unk12D_5)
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
    /* copy flying into bit 4, through the word-typed view */
    obj->prevFlying = obj->flying;
    if (!obj->inTransition && (obj->battleScrolling))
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
        if ((obj->restoresColour9) && !(u8)object_mode_check(obj))
        {
            gBgPalette15Color9Shadow = obj->savedColour9;
            obj->restoresColour9 = 0;
            gSys.bgPalDirty |= 0x8000;
        }
        update_link_slot();
        obj_sequence_step(obj);
        if (!obj->subA->u.bro.joined && obj_test_mode(obj, 6))
            advance_pair_frames(obj, 3);
        if ((obj->changingPlaces || obj->resumesPairMove))
            break;
        entity_update_obj_update_stage(obj, (u32)obj->keys);
        obj_step_if_ready(obj, (u32)obj->keys);
        break;
    case ROOM_BROS_JOIN:
        advance_obj_motion(obj->subB, obj->entries);
        if (obj_flags_2b5_07_set(obj->subB))
            break;
        obj->subA->speedX = obj->subA->speedY = obj->subB->speedX = obj->subB->speedY = 0;
        obj->subA->moveStopsAtObjs = obj->subA->moveStopsAtTiles = obj->subB->moveStopsAtObjs =
            obj->subB->moveStopsAtTiles = 0;
        obj->subA->u.bro.busy = obj->subB->u.bro.busy = 0;
        obj->subB->moveSpeed = obj->subA->moveSpeed = obj->subA->walkSpeed;
        obj->together = 1;
        pair_turn_and_sample(obj, 0);
        switch (obj->pairMove)
        {
        case PAIR_MOVE_MINI:
            if (obj->subB->index == 0)
            {
                obj->resumesPairMove = 1;
                pair_ab_jump_start(obj);
            }
            break;
        case PAIR_MOVE_UNDERGROUND:
            if (obj->subB->index == 1)
            {
                obj->resumesPairMove = 1;
                pair_sub_jump_state_3e(obj, obj->subB);
            }
            break;
        case PAIR_MOVE_BARREL:
            if (obj->subB->index == 1)
            {
                obj->resumesPairMove = 1;
                pair_part_start_move(obj, obj->subB);
                obj->subA->u.bro.busy = 1;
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
        if (obj->subB->u.bro.slot->savedPosB[0] != -1)
        {
            obj->subB->u.bro.slot->listPos[0] = obj->subB->u.bro.slot->savedPosB[0];
            obj->subB->u.bro.slot->savedPosB[0] = -1;
        }
        obj->subA->u.bro.slot->savedPosB[0] = obj->subA->u.bro.slot->listPos[0];
        obj->subA->u.bro.slot->listPos[0] = 0;
        if (obj->cameraTarget == obj->leader)
            obj->cameraTarget ^= 1;
        obj->leader ^= 1;
        {
            struct FieldScriptState *state = gEffectState;

            state->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)] = obj->leader;
            state->vars[SCRIPT_VAR(FIELD_VAR_CAMERA_TARGET)] = obj->cameraTarget;
        }
        obj->subA = obj->entries[obj->leader];
        obj->subB = obj->entries[obj->leader ^ 1];
        obj->subA->u.bro.leads = 1;
        obj->subB->u.bro.leads = 0;
        obj->subA->u.bro.slot->button = 1;
        obj->subA->u.bro.slot->switchButton = 0x100;
        obj->subB->u.bro.slot->button = 2;
        obj->subB->u.bro.slot->switchButton = 0x200;
        obj->subA->u.bro.busy = 0;
        obj->subB->u.bro.busy = 0;
        advance_anim_frame(obj, obj->subA, 0, 0);
        advance_anim_frame(obj, obj->subB, 0, 0);
        {
            struct RoomZone *zone = obj->zones[0];
            obj->zones[0] = obj->zones[1];
            obj->zones[1] = zone;
        }
        obj->phase = ROOM_PLAY;
        obj->suspended = 0;
        break;
    case ROOM_FILL_WATER:
        if (--obj->timer26E > 0)
            break;
        pair_set_mode(obj, PAIR_MOVE_WATER, 0);
        obj->subA->u.bro.busy = 0;
        obj->subB->u.bro.busy = 0;
        obj->phase = ROOM_PLAY;
        break;
    case ROOM_LEAVE_6:
    case ROOM_CHANGE_ROOM:
    case ROOM_CHANGE_ROOM_8:
    case ROOM_UNLOAD:
    case ROOM_MENU:
    case ROOM_FLAG:
    case ROOM_SIGN:
    case ROOM_SCENE_MODE2:
    case ROOM_GAME_OVER:
    case ROOM_ENDING:
    case ROOM_SWITCH_ROOM:
        if (!(obj->fadedOut))
        {
            if ((u8)object_mode_check(obj))
                break;
            set_0d80_slot(NULL, 0);
            dma_cnt_stop((u8 *)0x040000B0);
            obj->fadedOut = 1;
            break;
        }
        switch (obj->phase)
        {
        case ROOM_CHANGE_ROOM:
        case ROOM_CHANGE_ROOM_8:
            if (obj->pairMove == PAIR_MOVE_7 && obj->phase != ROOM_CHANGE_ROOM_8)
            {
                obj->exitDir = obj->subA->dir;
                obj->exitHeading = obj->subA->heading;
            }
            obj->subA->u.bro.busy = 0;
            draw_entity_sprite(obj);
            obj->unk2B8_6 = (obj->phase == ROOM_CHANGE_ROOM_8);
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
        case ROOM_FLAG:
            set_obj_flags_12c_bit0(obj);
            object_start_flag(obj);
            obj->suspended = 1;
            break;
        case ROOM_SIGN:
            set_obj_flags_12c_bit1(obj);
            object_start_sign(obj);
            obj->suspended = 1;
            break;
        case ROOM_SCENE_MODE2:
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

            advance_anim_frame(obj, obj->subA, 0, 0);
            advance_anim_frame(obj, obj->subB, 0, 0);
            one[0] = 1;
            obj->leader ^= 1;
            gEffectState->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)] = obj->leader;
            obj->subB = obj->entries[obj->leader ^ 1];
            {
                u16 id = obj->leftBroRoom;
                u8 dir = obj->leftBroDir;
                s32 x = obj->leftBroX;
                s32 y = obj->leftBroY;
                s32 z = obj->leftBroZ;
                s32 zb = obj->leftBroZOffset;

                obj->leftBro = one[0] ^ obj->leader;
                obj->leftBroRoom = obj->room;
                obj->leftBroDir = obj->subB->dir;
                obj->leftBroX = obj->subB->posX;
                obj->leftBroY = obj->subB->posY;
                obj->leftBroZ = obj->subB->posZ;
                obj->leftBroZOffset = obj->subB->zOffset;
                obj->subA->u.bro.busy = 0;
                obj->subB->u.bro.busy = 0;
                obj_reinit(obj, id, 0, dir, x, y, z + zb, 0, 0, -1, (u8)1);
                obj->subA->u.bro.leads = 1;
                obj->subB->u.bro.leads = 0;
            }
            break;
        }
        }
        obj->phase = ROOM_IDLE;
        return;
    case ROOM_BATTLE:
        if (obj->fadedOut)
            break;
        update_obj_pair_anim(obj);
        if (obj_flag_291_bit0(obj))
            break;
        obj->fadedOut = 1;
        if (!(obj->transitionToBattle))
            break;
        obj_set_draw_attrs(obj, obj->touchedBattleId, obj->battleEntry, obj->battleBody != 0,
                           obj->battleStart, -1, -1, 0, 0, 0, obj->battleBro);
        obj_start_battle(obj);
        obj->phase = ROOM_IDLE;
        return;
    }

    update_sub_objects(obj);
    step_offset_244(obj);
    if (obj->phase == ROOM_PLAY)
    {
        if (obj_test_mode(obj, 4) && !(obj->changingPlaces) && obj->subA->jumpFrame == -1 &&
            obj->subB->jumpFrame == -1 && ((s16)obj->subA->action) <= 1 && ((s16)obj->subB->action) <= 1)
        {
            if (obj->maySwitch)
            {
                if (obj->together)
                {
                    if (obj_compare_depth(obj->subA, obj->subB) == 0)
                    {
                        set_slot_value(!ROOM_LUIGI_LEADS(obj) ? 0x1B : 9, -1);
                        swap_sub_pair(obj, 0);
                    }
                }
                else
                {
                    if (obj->leftBro == 0x1F)
                        set_slot_value(!ROOM_LUIGI_LEADS(obj) ? 0x1B : 9, -1);
                    else if (obj->subB->u.bro.slot->savedPosB[0] != -1)
                    {
                        obj->subB->u.bro.slot->listPos[0] = obj->subB->u.bro.slot->savedPosB[0];
                        obj->subB->u.bro.slot->savedPosB[0] = -1;
                    }
                    start_sub_pair_step(obj, 0);
                    if (obj->leftBro != 0x1F)
                    {
                        obj->subA->u.bro.slot->savedPosB[0] = obj->subA->u.bro.slot->listPos[0];
                        obj->subA->u.bro.slot->listPos[0] = 0;
                    }
                }
            }
            else
                reset_slot_50(obj);
        }
        if (obj_test_mode(obj, 5) && test_flag(gSaveData->roomFlags, NULL, 0x224))
        {
            if (!(obj->inAction))
            {
                set_object_mode(obj, 2, 8, 0, 0xFFFF, 0xFFFF);
                set_slot_value(0x54, -1);
                obj->phase = ROOM_MENU;
            }
            else
                reset_slot_50(obj);
        }
    }

    if (!(obj->inTransition) || (s8)obj->gfxState < 0)
    {
        parts = obj->entries;
        {
            s32 j = obj->entryCount;

            for (; j != 0; j--, parts++)
            {
                if (*parts != NULL)
                {
                    OBJ_CALL(*parts, resetLinks);
                    OBJ_CALL(*parts, stepSequence);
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
                    obj_step_anim(*list, obj->task.runCount);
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
                    motion_obj_step_motion(*parts);
            }
        }
        if (obj->changingPlaces)
            refresh_sub_pair_lists(obj);
        if (!(obj->battleScrolling))
        {
            if (obj->inTransition)
                step_sub_pair(obj);
            else if (obj->subA->u.bro.joined)
                obj_pair_tick(obj);
            else
                pair_frame_update(obj);
        }
        update_sub_pair_layers(obj);
        obj_select_state_code(obj->subA, obj->pairMove);
        obj_select_state_code(obj->subB, obj->pairMove);
        if (obj->enemyCount != 0)
        {
            struct FieldObj **list = &obj->entries[obj->enemyStart];
            s32 j = obj->enemyCount;

            for (; j != 0; j--, list++)
                obj_update_mode(*list);
        }
        {
            s32 i;

            p = obj->shots;
            for (i = 0; i < 8; i++, p++)
                obj_advance_step((*p), obj->entries, obj->entryCount);
        }
    }

    if (!(obj->inTransition) || (s8)obj->gfxState <= 0)
    {
        if (obj->phase != ROOM_CHANGE_ROOM && obj->phase != ROOM_CHANGE_ROOM_8 && obj->cameraFollows &&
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
        if (!(obj->inTransition))
        {
            s32 j = obj->entryCount;

            for (; j != 0; j--, parts++)
            {
                OBJ_CALL(*parts, placeSprite, obj->camX, obj->camY, obj->entries);
                OBJ_CALL(*parts, refreshMotion, 0);
                OBJ_CALL(*parts, updateCellLevels);
            }
        }
        else
        {
            s32 j = obj->entryCount;

            for (; j != 0; j--, parts++)
            {
                OBJ_CALL(*parts, placeSprite, obj->camX, obj->camY, obj->entries);
                OBJ_CALL(*parts, updateCellLevels);
            }
        }
        {
            s32 j;

            p = obj->shots;
            j = 8;
            for (; j != 0; j--, p++)
            {
                write_oam_entry(*p, obj->camX, obj->camY);
                update_footprint_level((*p));
            }
        }
    }

    if (!(obj->inTransition) || (s8)obj->gfxState < 0)
    {
        if ((obj->together) && obj->subA->posY == obj->subB->posY)
        {
            if ((*(u32 *)&ROOM_BYTE(obj, 0x208) & 0x18000) == 0x8000)
                obj->subA->sprite->depth--;
            else if ((*(u32 *)&ROOM_BYTE(obj, 0x208) & 0x18000) == 0x10000)
                obj->subB->sprite->depth--;
        }
        if (obj->subA->standingOn != -1)
        {
            linked = obj->entries[obj->subA->standingOn];
            lvl = (u8)(linked->sprite->priority.bits.prio1 > linked->sprite->priority.bits.prio0
                           ? linked->sprite->priority.bits.prio0
                           : linked->sprite->priority.bits.prio1);
            if (lvl < obj->subA->sprite->priority.bits.prio0)
                obj->subA->sprite->priority.bits.prio0 = lvl;
            if (lvl < obj->subA->sprite->priority.bits.prio1)
                obj->subA->sprite->priority.bits.prio1 = lvl;
            if (lvl < obj->subA->u.bro.attached->priority.bits.prio0)
                obj->subA->u.bro.attached->priority.bits.prio0 = lvl;
            if (lvl < obj->subA->u.bro.attached->priority.bits.prio1)
                obj->subA->u.bro.attached->priority.bits.prio1 = lvl;
            if (obj->subA->sprite->depth >= linked->sprite->depth)
                obj->subA->sprite->depth = linked->sprite->depth - 1;
            if (obj->subA->u.bro.attached->depth >= linked->sprite->depth)
                obj->subA->u.bro.attached->depth = linked->sprite->depth - 1;
        }
        if (obj->subB->standingOn != -1)
        {
            linked = obj->entries[obj->subB->standingOn];
            lvl = (u8)(linked->sprite->priority.bits.prio1 > linked->sprite->priority.bits.prio0
                           ? linked->sprite->priority.bits.prio0
                           : linked->sprite->priority.bits.prio1);
            if (lvl < obj->subB->sprite->priority.bits.prio0)
                obj->subB->sprite->priority.bits.prio0 = lvl;
            if (lvl < obj->subB->sprite->priority.bits.prio1)
                obj->subB->sprite->priority.bits.prio1 = lvl;
            if (lvl < obj->subB->u.bro.attached->priority.bits.prio0)
                obj->subB->u.bro.attached->priority.bits.prio0 = lvl;
            if (lvl < obj->subB->u.bro.attached->priority.bits.prio1)
                obj->subB->u.bro.attached->priority.bits.prio1 = lvl;
            if (obj->subB->sprite->depth >= linked->sprite->depth)
                obj->subB->sprite->depth = linked->sprite->depth - 1;
            if (obj->subB->u.bro.attached->depth >= linked->sprite->depth)
                obj->subB->u.bro.attached->depth = linked->sprite->depth - 1;
        }
        if ((a = obj->subA->posY) / 256 < (b = obj->subB->posY) / 256 ||
            (a / 256 == b / 256 && (*(u32 *)&ROOM_BYTE(obj, 0x208) & 0x18000) == 0x10000))
        {
            sync_levels_with_list(obj->subA, obj->entries, obj->entryCount);
            sync_levels_with_list(obj->subB, obj->entries, obj->entryCount);
        }
        else
        {
            sync_levels_with_list(obj->subB, obj->entries, obj->entryCount);
            {
                struct FieldObj **list = obj->entries;

                sync_levels_with_list(obj->subA, (obj->pairMove == PAIR_MOVE_UNDERGROUND ? list + 1 : list),
                                      obj->pairMove == PAIR_MOVE_UNDERGROUND ? obj->entryCount - 1
                                                                             : obj->entryCount);
            }
        }
        update_entry_sprites(obj);
        update_obj_list();
        if (obj->subA->u.bro.sides || obj->subA->u.bro.kind)
            obj->contactKeys = *obj->keys;
    }

    clamp_camera_to_map(obj->map, obj->camX, obj->camY);
    if (obj->messageDue)
    {
        u8 *text = (u8 *)obj->table + 0x27C;

        show_text_window((u32)obj->effect31C, !(obj->messageAtBottom) ? 4 : 0x74, text, 0);
        obj->messageDue = 0;
    }
}

/* Saves the scene object's state into its save block (attrPtr): copies the 0x574-byte work buffer
   at gSaveData (cpu_set, 0x15D words) to attrPtr + 4, puts attrs bits 0-4 into the block's
   flag byte as bits 1-5 (bits 6 and 7 stay where they are) and sets bit 0 to mark the block as
   holding a copy. obj_pack_attrs does the reverse. */
void scene_obj_return_copy(struct PackObj *obj)
{
    cpu_set(gSaveData, obj->attrPtr + 4, 0x0400015D);
    ((struct AttrBits *)obj->attrPtr)->b1 = obj->attrs.b0;
    ((struct AttrBits *)obj->attrPtr)->b2 = obj->attrs.b1;
    ((struct AttrBits *)obj->attrPtr)->b3 = obj->attrs.b2;
    ((struct AttrBits *)obj->attrPtr)->b4 = obj->attrs.b3;
    ((struct AttrBits *)obj->attrPtr)->b5 = obj->attrs.b4;
    ((struct AttrBits *)obj->attrPtr)->b6 = (u8)(*(u8 *)&obj->attrs << 1) >> 7;
    ((struct AttrBits *)obj->attrPtr)->b7 = obj->attrs.b7;
    ((struct AttrBits *)obj->attrPtr)->b0 = 1;
}

/* Restores the scene object's state from its save block (attrPtr), the reverse of
   scene_obj_return_copy: copies the 0x15D words at attrPtr + 4 back into the work buffer at
   gSaveData, takes the block's flag bits 1-5 back into attrs bits 0-4 and its bits 6-7 into
   attrs bits 6-7, and clears bit 0: the block no longer holds a copy. */
void obj_pack_attrs(struct PackObj *obj)
{
    cpu_set(obj->attrPtr + 4, gSaveData, 0x0400015D); /* 32-bit words, 0x15D of them */
    obj->attrs.b0 = (*obj->attrPtr << 30) >> 31;
    obj->attrs.b1 = (*obj->attrPtr << 29) >> 31;
    obj->attrs.b2 = (*obj->attrPtr << 28) >> 31;
    obj->attrs.b3 = (*obj->attrPtr << 27) >> 31;
    obj->attrs.b4 = (*obj->attrPtr << 26) >> 31;
    obj->attrs.b6 = (u8)(*obj->attrPtr << 1) >> 7;
    obj->attrs.b7 = ((u32)*obj->attrPtr << 24) >> 31;
    ((struct AttrBits *)obj->attrPtr)->b0 = 0;
}
