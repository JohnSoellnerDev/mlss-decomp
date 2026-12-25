/* Luigi electrifies Mario, and both walk in step. */

#include "global.h"
#include "field/bros/bro_class.h"
#include "field/bros/bro_contacts.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bro_walls.h"
#include "field/bros/bros.h"
#include "field/bros/bros_pair_move.h"
#include "field/bros/bros_sync.h"
#include "field/bros/bros_walk.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/room_state.h"
#include "field/room_update.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/motion.h"
#include "struct/bro_action.h"
#include "struct/bro_sprite.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "struct/vtable.h"
#include "system/sound.h"

extern struct GlowStep gSyncChargeSteps[];

/* How long the bros walk in step */
#define SYNC_FRAMES 240

/* How it goes on after a frame */
enum SyncChange
{
    SYNC_GOES_ON,
    SYNC_WALK_BACK, /* unused: ends it with the one behind walking up to the other */
    SYNC_ENDS
};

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

    BROS_SET_BUTTONS(room, ACTIONS_SYNC);
    BROS_SET_ACTION(room, BRO_SYNC_CHARGE);
    BROS_ENGAGE(room);
    room->back->airborne = 1;
    room->back->followsFloor = 0;
    room->back->u.bro.insideObj = 1;
    room->back->u.bro.onTileCorners = 1;
    bro_attach_glow(room->back, GLOW_BEHIND);

    room->syncStays = 0;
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
    s32 change;

    if (room->phase > ROOM_ENTER)
    {
        if (room->front->action >= BRO_SYNC_STAND && room->front->action <= BRO_SYNC_WALK &&
            room->back->action > BRO_SYNC_FLAME && room->back->action <= BRO_SYNC_WALK)
        {
            u16 speedX = 0;
            u16 speedY = 0;
            u8 heading;

            if (!room->front->u.bro.busy && room->keys != NULL)
            {
                u32 pad = (room->keys->held & DPAD_ANY) >> 4;

                heading = gDpadHeadingTable[pad];
                if (heading != NO_HEADING)
                {
                    speedX = gTileCodeOffsets[pad * 2];
                    speedY = gTileCodeOffsets[pad * 2 + 1];
                }
            }

            room->front->speedX = room->back->speedX = speedX;
            room->front->speedY = room->back->speedY = speedY;
            if (speedX != 0 || speedY != 0)
            {
                room->front->action = room->back->action = BRO_SYNC_WALK;
                room->front->heading = room->back->heading = heading;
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
            room->front->u.bro.wasInZone = room->back->u.bro.wasInZone = 1;
        if (!BRO_CHECK_EXIT(room, room->front, room->front->action == BRO_SYNC_WALK, true, false))
            BRO_CHECK_EXIT(room, room->back, room->front->action == BRO_SYNC_WALK, true, false);

        { /* what stops one of them holds the other back as far; first the one who walks in front */
            struct FieldObj *first;
            struct FieldObj *second;
            s32 x;
            s32 y;

            if (room->back->action == BRO_SYNC_FALL || room->back->action > BRO_SYNC_FOLLOW)
            {
                first = room->back;
                second = room->front;
            }
            else
            {
                first = room->front;
                second = room->back;
            }

            x = first->posX;
            y = first->posY;

            bro_resolve_room_contacts(room, first);
            obj_check_move_end(first);
            obj_check_move_end(second);
            OBJ_CALL(first, stopAtTiles);

            second->posX -= x - first->posX;
            second->posY -= y - first->posY;
            x = second->posX;
            y = second->posY;

            bro_resolve_room_contacts(room, second);
            OBJ_CALL(second, stopAtTiles);
            if (second->action == BRO_SYNC_FOLLOW && HIT_TILE(second))
            {
                second->posX = first->posX;
                second->posY = first->posY;
            }
            else
            {
                first->posX -= x - second->posX;
                first->posY -= y - second->posY;
            }
        }

        bro_settle_on_floor(room->front, room->entries, 0, 0);
        bro_settle_on_floor(room->back, room->entries, 0, 0);
        bro_mark_link(room, room->front);
        bro_mark_link(room, room->back);
    }

    change = SYNC_GOES_ON;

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
            room->front->speedX = room->front->speedY = change;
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
        change = SYNC_ENDS;
    }
    else if (room->front->slopeDir || room->back->slopeDir)
    {
        change = SYNC_ENDS;
    }
    else if (room->phase <= ROOM_PLAY)
    {
        switch (room->back->action)
        {
        case BRO_SYNC_CHARGE:
            if (room->timer < HAND_CHARGE_FRAMES)
            {
                struct GlowStep *step;
                u32 i;

                room->timer++;
                step = gSyncChargeSteps;
                for (i = 0; i < 4; i++, step++)
                {
                    if (step->frame == room->timer)
                    {
                        sprite_set_anim(room->back->u.bro.attached, step->anim, 0, NULL, 0);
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
                change = SYNC_ENDS;
                break;
            }

            if (room->keys->held & room->back->u.bro.button->key)
                break;
            if (room->timer < HAND_CHARGE_FRAMES)
            {
                sound_stop_song(SOUND_THUNDER_CHARGE);
                change = SYNC_ENDS;
                break;
            }

            sound_stop_song(SOUND_THUNDER_READY);
            BROS_SET_ACTION(room, BRO_SYNC_THROW);
            OBJ_CALL(room->back, syncFacing, 1);
            room->back->sprite->flags.mode = ANIM_HOLD_LAST;
            play_sound(SOUND_SYNC, -1);
            break;

        case BRO_SYNC_THROW:
            if (!room->back->sprite->flags.animDone)
                break;

            room->back->state = OBJ_STATE_STILL;
            BROS_SET_ACTION(room, BRO_SYNC_FLAME);
            BRO_THROW_GLOW(room->back);
            break;

        case BRO_SYNC_FLAME:
        {
            struct FieldObj **entry;
            s32 i;

            if (room->back->u.bro.attached->anim != GLOW_THROWN)
                break;
            if (!room->back->u.bro.attached->flags.animDone)
                break;

            room->back->u.bro.busy = room->front->u.bro.busy = 0;
            room->front->action = room->back->action = BRO_SYNC_STAND;
            bros_line_up(room, 0);
            room->front->state = OBJ_STATE_PLAY;
            room->back->state = OBJ_STATE_WALK;

            sprite_set_anim(room->back->u.bro.attached, GLOW_OUT, 0, NULL, 0);
            bro_set_sprite(room->front, BRO_SPRITE_MARIO_ZAPPED);
            bro_set_sprite(room->back, BRO_SPRITE_LUIGI_SYNC);

            room->timer = SYNC_FRAMES;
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
            {
                play_buzzer(room);
            }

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

            if (room->back->u.bro.onTileCorners != 0u)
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

            if (!room->syncStays)
                room->timer--;
            if (!room->fastMoves && room->timer > 0)
                break;
            change = SYNC_ENDS;
            break;

        case BRO_SYNC_BACK:
            if (BRO_IS_CLEAR(room, room->back))
            {
                BRO_STOP_ON_PIXEL(room->back);
                change = SYNC_ENDS;
            }
            else
            {
                BRO_WALK_ON(room, room->back);
            }
            break;
        }
    }

    if (change != SYNC_GOES_ON)
    {
        BROS_SET_WALK_SPEED(room, room->walkSpeed);

        room->back->heading = DIR8_HEADING(room->back->dir);
        room->front->heading = DIR8_HEADING(room->front->dir);
        room->back->state = OBJ_STATE_TURN_WALK;
        room->front->state = OBJ_STATE_TURN_WALK;

        bro_set_sprite(room->back, BRO_SPRITE_LUIGI);
        bro_set_sprite(room->front, BRO_SPRITE_MARIO);
        sprite_delist(room->back->u.bro.attached);
        sound_stop_song(SOUND_THUNDER_READY);
        sound_stop_song(SOUND_SYNC);

        if (change == SYNC_WALK_BACK)
        {
            room->back->followsFloor = 0;
            room->front->speedX = room->back->speedX = 0;
            room->front->speedY = room->back->speedY = 0;
            BACK_BRO_WALK_TO_FRONT(room, TO_PIXELS(OBJ_Z(room->front)), room->walkSpeed);
            BROS_SET_ACTION(room, BRO_SYNC_BACK);
        }
        else
        {
            BROS_SET_BUTTONS(room, ACTIONS_NORMAL);
            BROS_SET_ACTION(room, ACTION_STAND);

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
