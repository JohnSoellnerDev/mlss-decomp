/* Luigi electrifies Mario, and both walk in step. */

#include "global.h"
#include "field/bros.h"
#include "struct/room.h"
#include "struct/stack_arg.h"
#include "field/map_loader.h"
#include "field/pair_steps.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "field/obj_boxes.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "field/obj_tile_collide.h"
#include "scene/entity_update.h"
#include "scene/scene_obj_state.h"
#include "system/agb_main.h"
#include "field/obj_move.h"
#include "field/pair_state_77_7f.h"
#include "globals.h"
#include "struct/vtable.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "struct/bro_sprite.h"

extern struct GlowStep gSyncChargeSteps[];

u8 bro_check_exit(void *obj, void *sub, u8 engage, u8 zoneFlag, ByteArg flag2);

/* bros_update_buttons, whose argument has to be a byte here to match */
static inline void bros_update_buttons_u8(struct Room *room, u8 which)
{
    if (which & 1)
    {
        bro_restore_action_set(room->front);
        bro_update_button(room, room->front, 0, 0);
    }
    if (which > 1)
    {
        bro_restore_action_set(room->back);
        bro_update_button(room, room->back, room->together, 0);
    }
}

/* Sync technique: Mario electrifies Luigi, who then does what Mario does. */
void bros_start_sync(struct Room *room)
{
    bros_stop(room, 1, 1);
    bros_update_buttons_u8(room, 1);

    room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_SYNC;
    room->back->action = room->front->action = BRO_SYNC_CHARGE;
    BROS_ENGAGE(room);
    room->back->airborne = 1;
    room->back->followsFloor = 0;
    room->back->u.bro.insideObj = 1;
    room->back->u.bro.onTileCorners = 1;
    bro_attach_glow(room->back, GLOW_BEHIND);

    room->unk26A_6 = 0;
    room->timer = 0;
    room->maySwitch = 0;
    room->inAction = 1;
    room->front->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->front, BRO_SPRITE_MARIO_GETS_ZAPPED);
    room->back->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->back, BRO_SPRITE_LUIGI_HAND);
    room->pairMove = PAIR_MOVE_SYNC;
    play_sound(SOUND_THUNDER_CHARGE, -1);
}

/* One frame of walking in step. */
void bros_step_sync(struct Room *room)
{
    s32 settle;

    if (room->phase > ROOM_ENTER)
    {
        if ((room->front->action >= BRO_SYNC_STAND && room->front->action <= BRO_SYNC_WALK) &&
            room->back->action > BRO_SYNC_FLAME && room->back->action <= BRO_SYNC_WALK)
        {
            u16 ofsX = 0;
            u16 ofsY = 0;
            u8 dir;

            if (!room->front->u.bro.busy && room->keys != NULL)
            {
                u32 code = (room->keys->held & DPAD_ANY) >> 4;

                dir = gDpadHeadingTable[code];
                if (dir != 0xFF)
                {
                    ofsX = gTileCodeOffsets[code * 2];
                    ofsY = gTileCodeOffsets[code * 2 + 1];
                }
            }
            room->front->speedX = room->back->speedX = ofsX;
            room->front->speedY = room->back->speedY = ofsY;
            if (ofsX != 0 || ofsY != 0)
            {
                room->front->action = room->back->action = BRO_SYNC_WALK;
                room->front->heading = room->back->heading = dir;
            }
            else
            {
                room->front->action = room->back->action = BRO_SYNC_STAND;
            }
        }
        else if (room->front->action == BRO_SYNC_FOLLOW || room->back->action == BRO_SYNC_FOLLOW)
        {
            back_bro_follow_trail(room);
        }

        bro_step_motion(room->front, room->entries);
        bro_step_motion(room->back, room->entries);

        if (room->front->u.bro.wasInZone || room->back->u.bro.wasInZone)
        {
            room->front->u.bro.wasInZone = room->back->u.bro.wasInZone = 1;
        }
        {
            u8 zero = 0;
            u8 engaged = bro_check_exit(room, room->front, room->front->action == BRO_SYNC_WALK, 1, zero);

            if (engaged == 0)
                bro_check_exit(room, room->back, room->front->action == BRO_SYNC_WALK, 1, engaged);
        }
        {
            struct FieldObj *lead;
            struct FieldObj *follow;
            s32 x;
            s32 y;

            if (room->back->action == BRO_SYNC_FALL || room->back->action > BRO_SYNC_FOLLOW)
            {
                lead = room->back;
                follow = room->front;
            }
            else
            {
                lead = room->front;
                follow = room->back;
            }
            x = lead->posX;
            y = lead->posY;
            bro_resolve_room_contacts(room, lead);
            obj_check_move_end(lead);
            obj_check_move_end(follow);
            OBJ_CALL(lead, stopAtTiles);
            follow->posX -= x - lead->posX;
            follow->posY -= y - lead->posY;
            x = follow->posX;
            y = follow->posY;
            bro_resolve_room_contacts(room, follow);
            OBJ_CALL(follow, stopAtTiles);
            if (follow->action == BRO_SYNC_FOLLOW && HIT_TILE(follow))
            {
                follow->posX = lead->posX;
                follow->posY = lead->posY;
            }
            else
            {
                lead->posX -= x - follow->posX;
                lead->posY -= y - follow->posY;
            }
        }
        bro_settle_on_floor(room->front, room->entries, 0, 0);
        bro_settle_on_floor(room->back, room->entries, 0, 0);
        bro_mark_link(room, room->front);
        bro_mark_link(room, room->back);
    }
    settle = 0;

    switch (room->front->action)
    {
    case BRO_SYNC_FALL:
        if (room->front->jumpFrame == -1)
            room->front->action = BRO_SYNC_LANDED;
        else if (room->back->action == BRO_SYNC_FOLLOW)
            bros_extend_trail(room);
        break;
    case BRO_SYNC_FOLLOW:
        if (room->front->jumpFrame >= 0)
        {
            room->front->action = BRO_SYNC_FALL;
            room->front->speedX = room->front->speedY = settle;
        }
        break;
    }

    switch (room->back->action)
    {
    case BRO_SYNC_FALL:
        if (room->back->jumpFrame == -1)
            room->back->action = BRO_SYNC_LANDED;
        else if (room->front->action == BRO_SYNC_FOLLOW)
            bros_extend_trail(room);
        break;
    case BRO_SYNC_FOLLOW:
        if (room->back->jumpFrame >= 0)
        {
            room->back->action = BRO_SYNC_FALL;
            room->back->speedX = room->back->speedY = 0;
        }
        break;
    }

    if (room->front->action == BRO_SYNC_LANDED && room->back->action == BRO_SYNC_LANDED)
    {
        settle = 2;
    }
    else if (room->front->slopeDir || room->back->slopeDir)
    {
        settle = 2;
    }
    else if (room->phase <= ROOM_PLAY)
    {
        switch (room->back->action)
        {
        case BRO_SYNC_CHARGE:
            if (room->timer < HAND_CHARGE_FRAMES)
            {
                struct GlowStep *entry;
                u32 i;

                room->timer++;
                entry = gSyncChargeSteps;
                for (i = 0; i < 4; i++, entry++)
                {
                    if (entry->frame == room->timer)
                    {
                        sprite_set_anim(room->back->u.bro.attached, entry->anim, 0, NULL, 0);
                        if (room->timer == HAND_CHARGE_FRAMES - 1)
                        {
                            sound_stop_song(SOUND_THUNDER_CHARGE);
                            play_sound(SOUND_THUNDER_READY, -1);
                        }
                    }
                }
            }
            if (room->fastMoves)
            {
                settle = 2;
                break;
            }

            if (room->keys->held & room->back->u.bro.button->key)
                break;
            if (room->timer < HAND_CHARGE_FRAMES)
            {
                sound_stop_song(SOUND_THUNDER_CHARGE);
                settle = 2;
                break;
            }
            sound_stop_song(SOUND_THUNDER_READY);
            room->back->action = room->front->action = BRO_SYNC_THROW;
            OBJ_CALL(room->back, syncFacing, 1);
            room->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            play_sound(SOUND_SYNC, -1);
            break;
        case BRO_SYNC_THROW:

            if (!room->back->sprite->flags.bits.animDone)
                break;
            room->back->state = OBJ_STATE_STILL;
            room->back->action = room->front->action = BRO_SYNC_FLAME;
            sprite_set_anim(room->back->u.bro.attached, GLOW_THROWN, 0, NULL, 0);
            room->back->u.bro.attached->flags.bits.mode = ANIM_HOLD_LAST;
            break;
        case BRO_SYNC_FLAME:
        {
            struct FieldObj **entry;
            s32 i;

            if (room->back->u.bro.attached->anim != GLOW_THROWN)
                break;
            if (!room->back->u.bro.attached->flags.bits.animDone)
                break;
            room->back->u.bro.busy = room->front->u.bro.busy = 0;
            room->front->action = room->back->action = BRO_SYNC_STAND;
            bros_line_up(room, 0);
            room->front->state = OBJ_STATE_PLAY;
            room->back->state = OBJ_STATE_WALK;
            sprite_set_anim(room->back->u.bro.attached, GLOW_OUT, 0, NULL, 0);
            bro_set_sprite(room->front, BRO_SPRITE_MARIO_ZAPPED);
            bro_set_sprite(room->back, BRO_SPRITE_LUIGI_SYNC);
            room->timer = 0xF0;
            room->back->u.bro.onTileCorners = bro_hits_tile(room->back);
            room->back->airborne = room->back->u.bro.onTileCorners;
            entry = &room->entries[2];
            for (i = 0; i < room->entryCount - 2; i++, entry++)
            {
                if (bro_overlaps_obj(room->back, *entry))
                    break;
            }
            if (i == room->entryCount - 2)
                room->back->u.bro.insideObj = 0;
            room->flying = 0;
            break;
        }
        case BRO_SYNC_STAND:
        case BRO_SYNC_WALK:
            if (room->phase <= ROOM_ENTER)
                break;
            if (room_test_keys(room, KEYS_CHANGE_PLACES) || room_test_keys(room, KEYS_FRONT_BUTTON) ||
                room_test_keys(room, KEYS_BACK_BUTTON) || room_test_keys(room, KEYS_FRONT_SWITCH) ||
                room_test_keys(room, KEYS_BACK_SWITCH))
                play_buzzer(room);

            if (room->front->jumpFrame >= 0)
            {
                room->front->action = BRO_SYNC_FALL;
            }
            else if (room->back->jumpFrame >= 0)
            {
                bros_line_up(room, 1);
                room->front->action = BRO_SYNC_FOLLOW;
                room->catchUp = 1;
            }
            if (room->back->jumpFrame >= 0)
            {
                room->back->action = BRO_SYNC_FALL;
            }
            else if (room->front->jumpFrame >= 0)
            {
                if (bro_hits_tile(room->back))
                {
                    BACK_BRO_PUT_ONTO_FRONT(room);
                }
                bros_line_up(room, 0);
                room->back->action = BRO_SYNC_FOLLOW;
                room->catchUp = 1;
            }

            if (room->back->zOffset == 0)
                room->back->followsFloor = 1;
            if (FIELD_OBJ_BYTE(room->back, 0x35A) & 2)
            {
                room->back->u.bro.onTileCorners = bro_hits_tile(room->back);
                room->back->airborne = room->back->u.bro.onTileCorners;
            }
            if (room->back->u.bro.insideObj)
            {
                struct FieldObj **entry = &room->entries[2];
                s32 i;

                for (i = 0; i < room->entryCount - 2; i++, entry++)
                {
                    if (bro_overlaps_obj(room->back, *entry))
                        break;
                }
                if (i == room->entryCount - 2)
                    room->back->u.bro.insideObj = 0;
            }

            if (room->front->action > BRO_SYNC_WALK || room->back->action > BRO_SYNC_WALK)
            {
                bro_set_sprite(room->back, BRO_SPRITE_LUIGI);
                bro_set_sprite(room->front, BRO_SPRITE_MARIO);
                room->back->state = OBJ_STATE_WALK;
                room->front->state = OBJ_STATE_WALK;
                sprite_delist(room->back->u.bro.attached);
                room->back->followsFloor = 1;
                room->front->speedX = room->front->speedY = room->back->speedX = room->back->speedY = 0;
                sound_stop_song(SOUND_SYNC);
                break;
            }
            if (!room->unk26A_6)
                room->timer--;
            if (!room->fastMoves && room->timer > 0)
                break;
            settle = 2;
            break;
        case BRO_SYNC_BACK:
            if (!((bro_is_stuck(room, room->back) ||
                   (room->back->zOffset != 0 && room->back->standingOn == -1)) &&
                  obj_move_running(room->back)))
            {
                if (obj_move_running(room->back) == 1)
                {
                    BRO_SNAP_TO_PIXEL(room->back);
                }
                obj_end_move(room->back);
                settle = 2;
            }
            else
            {
                obj_step_move(room->back, room->entries);
                obj_check_move_end(room->back);
                bro_settle_on_floor(room->back, room->entries, 0, 0);
            }
            break;
        }
    }

    if (settle != 0)
    {
        room->back->walkSpeed = room->front->walkSpeed = room->back->moveSpeed = room->front->moveSpeed =
            room->walkSpeed;
        room->back->heading = DIR8_HEADING(room->back->dir);
        room->front->heading = DIR8_HEADING(room->front->dir);
        room->back->state = OBJ_STATE_TURN_WALK;
        room->front->state = OBJ_STATE_TURN_WALK;
        bro_set_sprite(room->back, BRO_SPRITE_LUIGI);
        bro_set_sprite(room->front, BRO_SPRITE_MARIO);
        sprite_delist(room->back->u.bro.attached);
        sound_stop_song(SOUND_THUNDER_READY);
        sound_stop_song(SOUND_SYNC);
        if (settle == 1)
        {
            room->back->followsFloor = 0;
            room->front->speedX = room->back->speedX = 0;
            room->front->speedY = room->back->speedY = 0;
            obj_start_straight_move(room->back, MOVE_BY_SPEED, 0, TO_PIXELS(room->front->posX),
                                    TO_PIXELS(room->front->posY),
                                    TO_PIXELS(room->front->posZ + room->front->zOffset), room->walkSpeed);
            room->back->action = room->front->action = BRO_SYNC_BACK;
        }
        else
        {
            room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_NORMAL;
            room->back->action = room->front->action = ACTION_STAND;
            room->back->u.bro.busy = room->front->u.bro.busy = 0;
            room->back->u.bro.joined = room->front->u.bro.joined = 0;
            room->back->airborne = 0;
            room->back->followsFloor = 1;
            room->back->u.bro.insideObj = 0;
            room->back->u.bro.onTileCorners = 0;
            room->pairMove = PAIR_MOVE_NONE;
            room->inAction = 0;
            room->maySwitch = 1;
            room->flying = 0;
            bros_line_up(room, 0);
        }
    }
}
