/* The dash: Mario burns Luigi, who runs off with him. */

#include "global.h"
#include "field/bros/bro_class.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bro_walls.h"
#include "field/bros/bros.h"
#include "field/bros/bros_dash.h"
#include "field/bros/bros_pair_move.h"
#include "field/bros/bros_update.h"
#include "field/bros/bros_walk.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/room_state.h"
#include "field/room_update.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "struct/bro_action.h"
#include "struct/bro_sprite.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "struct/vtable.h"
#include "system/gbplayer.h"
#include "system/sound.h"

extern struct ComboGlowStep gDashChargeSteps[];
extern u16 gDashSteerKeys[]; /* 3 for each direction: the pad may point there without slowing the bros down */

#define DASH_SPEED PIXELS(4)

/* How the dash goes on after a frame */
enum DashChange
{
    DASH_GOES_ON,
    DASH_SLOWS_DOWN,
    DASH_WALK_BACK, /* unused: ends it with the one behind walking up to the other */
    DASH_ENDS
};

/* Dash technique: Mario burns Luigi, who runs off with him. */
void bros_start_dash(struct Room *room)
{
    bros_halt(room);
    BROS_SET_BUTTONS(room, ACTIONS_DASH);
    BROS_SET_ACTION(room, BRO_DASH_CHARGE);
    BROS_ENGAGE(room);

    room->back->u.bro.onTileCorners = 1;
    bro_attach_glow(room->back, GLOW_BEHIND);
    room->timer = 0;
    room->maySwitch = 0;
    room->inAction = 1;

    room->front->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->front, BRO_SPRITE_LUIGI_GETS_BURNT);
    room->back->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->back, BRO_SPRITE_MARIO_HAND);

    room->front->animSpeed = room->front->sprite->animSpeed = ANIM_SPEED(0.5);
    room->pairMove = PAIR_MOVE_DASH;
    play_sound(SOUND_FIRE_CHARGE, -1);
}

/* One frame of the dash. */
void bros_step_dash(struct Room *room)
{
    u32 moved = 0;
    u32 change;

    if (room->entering)
    {
        room->front->stoppedByTiles = 0;
        room->back->stoppedByTiles = 0;
    }

    switch (room->front->action)
    {
    case BRO_DASH_CHARGE:
    case BRO_DASH_THROW:
    case BRO_DASH_FLAME:
    case BRO_DASH_CRASH:
    case BRO_DASH_CRASH_PAUSE:
        break;

    case BRO_DASH_SPEED_UP:
    case BRO_DASH_RUN:
    case BRO_DASH_SLOW_DOWN:
        if (room->front->u.bro.busy)
            break;

    case BRO_DASH_FALL:
        front_bro_set_heading(room, room->front->heading);
        bro_step_motion(room->front, room->entries);
        moved = 1;
        break;
    }

    if (room->entering)
    {
        bros_check_on_map(room);
        if (!room->front->u.bro.offMap)
            bro_settle_on_floor(room->front, room->entries, 0, 1);
        bros_extend_trail(room);
    }
    else
    {
        bro_resolve_room_contacts(room, room->front);
        obj_check_move_end(room->front);
        OBJ_CALL(room->front, stopAtTiles);

        if (moved)
        {
            bro_slip_around_corner(room->front);
            bro_settle_on_floor(room->front, room->entries, 0, 0);
            bro_mark_link(room, room->front);
            bros_extend_trail(room);

            if (room->front->u.bro.canTurn)
                bro_update_slowdown(room->front);
        }
        else if (room->front->action == BRO_DASH_LANDED)
        {
            bro_settle_on_floor(room->front, room->entries, 0, 0);
        }
    }

    if (((room->front->action >= BRO_DASH_SPEED_UP && room->front->action <= BRO_DASH_SLOW_DOWN) ||
         room->front->action == BRO_DASH_LANDED) &&
        room->front->jumpFrame >= 0)
    {
        room->front->state = OBJ_STATE_TURN_WALK;
        room->front->action = BRO_DASH_FALL;
        bro_set_sprite(room->front, BRO_SPRITE_LUIGI);

        room->back->followsFloor = 1;
        sprite_delist(room->back->u.bro.attached);
    }

    {
        if (room->front->action == BRO_DASH_FALL && room->front->jumpFrame == -1)
        {
            room->front->speedX = room->front->speedY = 0;
            room->front->action = BRO_DASH_LANDED;
        }
    }

    switch (room->back->action)
    {
    case BRO_DASH_CHARGE:
    case BRO_DASH_THROW:
    case BRO_DASH_FLAME:
    case BRO_DASH_CRASH:
    case BRO_DASH_CRASH_PAUSE:
        break;

    case BRO_DASH_SPEED_UP:
    case BRO_DASH_RUN:
    case BRO_DASH_SLOW_DOWN:
    case BRO_DASH_FALL:
        back_bro_follow_trail(room);
        bro_step_motion(room->back, room->entries);
        break;
    }

    if (room->entering)
    {
        if (!room->back->u.bro.offMap)
            bro_settle_on_floor(room->back, room->entries, 0, 1);
    }
    else
    {
        BRO_SETTLE_IN_ROOM(room, room->back);
        back_bro_update_slowdown(room);
        if (room->front->action <= BRO_DASH_CRASH_PAUSE && room->front->jumpFrame == -1)
            room->back->jumpFrame = room->front->jumpFrame;
    }

    change = DASH_GOES_ON;

    switch (room->back->action)
    {
    case BRO_DASH_CHARGE:
        if (room->timer < HAND_CHARGE_FRAMES)
        {
            struct ComboGlowStep *step;
            u32 i;

            room->timer++;
            step = gDashChargeSteps;
            for (i = 0; i < 4; i++, step++)
            {
                if (step->frame == room->timer)
                {
                    sprite_set_anim(room->back->u.bro.attached, step->anim, 0, NULL, 0);
                    room->front->animSpeed = room->front->sprite->animSpeed = step->frontAnimSpeed;

                    if (room->timer == HAND_CHARGE_FRAMES - 1)
                    {
                        sound_stop_song(SOUND_FIRE_CHARGE);
                        play_sound(SOUND_FIRE_READY, -1);
                    }
                }
            }
        }

        if (room->fastMoves)
        {
            change = DASH_ENDS;
            break;
        }

        if (room->keys->held & room->back->u.bro.button->key)
            break;
        if (room->timer < HAND_CHARGE_FRAMES)
        {
            sound_stop_song(SOUND_FIRE_CHARGE);
            change = DASH_ENDS;
            break;
        }

        sound_stop_song(SOUND_FIRE_READY);
        BROS_SET_ACTION(room, BRO_DASH_THROW);
        OBJ_CALL(room->back, syncFacing, 1);
        room->back->sprite->flags.mode = ANIM_HOLD_LAST;
        play_sound(SOUND_FIRE_THROW, -1);
        break;

    case BRO_DASH_THROW:
        if (!room->back->sprite->flags.animDone)
            break;

        room->back->state = OBJ_STATE_STILL;
        BROS_SET_ACTION(room, BRO_DASH_FLAME);
        BRO_THROW_GLOW(room->back);
        break;

    case BRO_DASH_FLAME:
        if (room->back->u.bro.attached->anim != GLOW_THROWN)
            break;
        if (!room->back->u.bro.attached->flags.animDone)
            break;

        BROS_SET_WALK_SPEED(room, PIXELS(1));
        room->back->u.bro.busy = room->front->u.bro.busy = 0;
        room->timer = 4;
        room->front->action = room->back->action = BRO_DASH_SPEED_UP;
        bros_line_up(room, 0);
        room->back->state = OBJ_STATE_TURN_PLAY;
        sprite_set_anim(room->back->u.bro.attached, GLOW_DASH, 0, NULL, 0);

        bro_set_sprite(room->front, BRO_SPRITE_LUIGI_BURNS);
        bro_set_sprite(room->back, BRO_SPRITE_MARIO_DASH);
        room->flying = 0;

        room->front->animSpeed = room->front->sprite->animSpeed = room->animSpeed;
        play_sound(SOUND_DASH, -1);
        break;

    case BRO_DASH_SPEED_UP:
    case BRO_DASH_SLOW_DOWN:
        if (room->front->action <= BRO_DASH_CRASH_PAUSE)
        {
            if (room->fastMoves)
            {
                BROS_SET_WALK_SPEED(room, 0);
                change = DASH_ENDS;
            }
            else if (--room->timer == 0)
            {
                room->front->moveSpeed +=
                    (room->back->action == BRO_DASH_SPEED_UP ? PIXELS(1) : -PIXELS(1)) >> room->underwater;
                room->back->walkSpeed = room->front->walkSpeed = room->back->moveSpeed =
                    room->front->moveSpeed;

                if (room->front->moveSpeed <= 0)
                {
                    BROS_SET_WALK_SPEED(room, 0);
                    change = DASH_ENDS;
                }
                else if (room->front->moveSpeed == (DASH_SPEED >> room->underwater))
                {
                    room->front->action = room->back->action = BRO_DASH_RUN;
                }
                else
                {
                    room->timer = 4;
                }
            }
        }
        /* fallthrough */

    case BRO_DASH_RUN:
        if (room->back->jumpFrame >= 0)
        {
            room->back->state = OBJ_STATE_TURN_WALK;
            room->back->action = BRO_DASH_FALL;
            bro_set_sprite(room->back, BRO_SPRITE_MARIO);
            break;
        }

        if (room->fastMoves)
        {
            change = DASH_ENDS;
            break;
        }

        if (room->phase > ROOM_PLAY)
            break;

        if (room_test_keys(room, KEYS_CHANGE_PLACES) || room_test_keys(room, KEYS_BACK_BUTTON) ||
            room_test_keys(room, KEYS_FRONT_SWITCH) || room_test_keys(room, KEYS_BACK_SWITCH))
        {
            play_buzzer(room);
        }

        /* something is in the way of both */
        if (OBJ_Z(room->front) == room->front->prev.posZ + room->front->prev.zOffset &&
            (room->front->zOffset == 0 || room->front->standingOn != -1) &&
            (room->back->zOffset == 0 || room->back->standingOn != -1) &&
            (room->front->objSides || room->front->tileSides) &&
            ((room->front->speedX != 0 && room->front->speedY != 0) ||
             (room->front->posX == room->front->prev.posX && room->front->posY == room->front->prev.posY)))
        {
            s16 action;

            sound_stop_song(SOUND_DASH);
            action = room->front->action;
            if (action == BRO_DASH_RUN)
            {
                u32 heldUp = 0; /* straight on, and not as far as the speed says */
                s16 speedX = room->front->speedX;

                if (speedX == 0)
                {
                    s32 dy = room->front->posY - room->front->prev.posY;

                    if (room->front->speedY < 0)
                    {
                        if (dy > room->front->speedY)
                            heldUp = 1;
                    }
                    else if (dy < room->front->speedY)
                    {
                        heldUp = 1;
                    }
                }
                else if (room->front->speedY == 0)
                {
                    s32 dx = room->front->posX - room->front->prev.posX;

                    if (speedX < 0)
                    {
                        if (dx > room->front->speedX)
                            heldUp = 1;
                    }
                    else if (dx < room->front->speedX)
                    {
                        heldUp = 1;
                    }
                }

                /* a rock or a hard tile: they crash into it; anything else ends the dash */
                if (room->front->objSides)
                {
                    if (heldUp)
                    {
                        if (room->front->posX == room->front->prev.posX &&
                            room->front->posY == room->front->prev.posY)
                        {
                            if (room->entries[room->front->u.bro.contactIndex]->type == FIELD_OBJ_ROCK)
                            {
                                BROS_SET_ACTION(room, BRO_DASH_CRASH);
                            }
                            else
                            {
                                change = DASH_ENDS;
                            }
                        }
                    }
                    else if ((room->front->posX == room->front->prev.posX && room->front->speedX != 0) ||
                             (room->front->posY == room->front->prev.posY && room->front->speedY != 0))
                    {
                        change = DASH_ENDS;
                    }
                }
                else if (room->front->hitTile->openTop && room->front->hitTile->floor +
                                                                  room->front->hitTile->height +
                                                                  room->front->hitTile->top <=
                                                              1U)
                {
                    change = DASH_ENDS;
                }
                else if (heldUp)
                {
                    BROS_SET_ACTION(room, BRO_DASH_CRASH);
                }
                else
                {
                    change = DASH_ENDS;
                }

                if (room->back->action == BRO_DASH_CRASH)
                {
                    bro_set_sprite(room->front, BRO_SPRITE_LUIGI_CRASH);
                    sprite_delist(room->back->u.bro.attached);
                    room->back->dir = room->front->dir;
                    room->back->posX = room->front->posX - (gDirVectors[room->front->dir * 2] * 4);
                    room->back->posY = room->front->posY - (gDirVectors[room->front->dir * 2 + 1] * 4);
                    room->timer = 15;
                    room->soundTimer = 8;
                }
            }
            else if (action == BRO_DASH_SPEED_UP)
            {
                change = DASH_ENDS;
            }
        }
        else if (room->back->action == BRO_DASH_RUN)
        {
            u16 pad = room->keys->held & DPAD_ANY;

            if (pad)
            {
                u16 *keys = &gDashSteerKeys[room->front->dir * 3];
                s32 i;

                for (i = 3; i != 0; i--, keys++)
                {
                    if (pad == *keys)
                        break;
                }

                if (i == 0)
                    change = DASH_SLOWS_DOWN;
            }

            if (room->keys->held & room->front->u.bro.button->key)
                change = DASH_SLOWS_DOWN;
        }

        if (room->back->action <= BRO_DASH_RUN && room->front->slopeDir)
            change = DASH_SLOWS_DOWN;
        break;

    case BRO_DASH_CRASH:
        if (--room->soundTimer == 0)
            play_sound(SOUND_DASH_CRASH, -1);
        if (--room->timer != 0)
            break;

        room->back->posX = room->front->posX - (gDirVectors[room->front->dir * 2] * 16);
        room->back->posY = room->front->posY - (gDirVectors[room->front->dir * 2 + 1] * 16);
        BROS_SET_ACTION(room, BRO_DASH_CRASH_PAUSE);
        room->timer = 20;
        OBJ_CALL(room->front, syncFacing, 1);
        rumble_start(0, 20, 0);
        break;

    case BRO_DASH_CRASH_PAUSE:
        if (--room->timer != 0)
            break;

        BROS_RESET_SPEED(room);
        change = DASH_ENDS;
        break;

    case BRO_DASH_FALL:
        if (room->back->jumpFrame == -1)
            room->back->action = BRO_DASH_LANDED;
        break;

    case BRO_DASH_BACK:
        if (BRO_IS_CLEAR(room, room->back))
        {
            BRO_STOP_ON_PIXEL(room->back);
            change = DASH_ENDS;
        }
        else
        {
            BRO_WALK_ON(room, room->back);
        }
        break;
    }

    if (room->front->action <= BRO_DASH_CRASH_PAUSE && room->back->action <= BRO_DASH_CRASH_PAUSE)
    {
        BRO_CHECK_EXIT(room, room->front, true, true, false);
        if (room->back->u.bro.onTileCorners != 0u)
        {
            room->back->u.bro.onTileCorners = bro_hits_tile(room->back);
            room->back->airborne = room->back->u.bro.onTileCorners;
        }
    }

    if (room->front->action == BRO_DASH_LANDED && room->back->action == BRO_DASH_LANDED)
        change = DASH_ENDS;

    if ((room->phase <= ROOM_PLAY || room->phase == ROOM_MENU) && change != DASH_GOES_ON)
    {
        if (change == DASH_SLOWS_DOWN)
        {
            room->front->moveSpeed -= PIXELS(1);
            room->back->walkSpeed = room->front->walkSpeed = room->back->moveSpeed = room->front->moveSpeed;
            room->timer = 4;
            room->front->action = room->back->action = BRO_DASH_SLOW_DOWN;
        }
        else
        {
            BROS_SET_WALK_SPEED(room, room->walkSpeed);

            room->back->heading = DIR8_HEADING(room->back->dir);

            room->front->heading = DIR8_HEADING(room->front->dir);
            room->back->state = OBJ_STATE_TURN_WALK;
            room->front->state = OBJ_STATE_TURN_WALK;
            bro_set_sprite(room->back, BRO_SPRITE_MARIO);
            bro_set_sprite(room->front, BRO_SPRITE_LUIGI);
            sprite_delist(room->back->u.bro.attached);

            room->front->animSpeed = room->front->sprite->animSpeed = room->animSpeed;
            sound_stop_song(SOUND_FIRE_READY);
            sound_stop_song(SOUND_DASH);

            if (!room->entering && change == DASH_WALK_BACK)
            {
                room->back->followsFloor = 0;

                BACK_BRO_WALK_TO_FRONT(room, TO_PIXELS(room->front->posZ), room->walkSpeed);
                BROS_SET_ACTION(room, BRO_DASH_BACK);
            }
            else
            {
                BROS_SET_BUTTONS(room, ACTIONS_NORMAL);
                BROS_SET_ACTION(room, ACTION_STAND);
                room->back->u.bro.busy = room->front->u.bro.busy = 0;
                room->back->u.bro.joined = room->front->u.bro.joined = 0;

                BRO_STAND_ON_FLOOR(room->back);
                room->pairMove = PAIR_MOVE_NONE;
                room->maySwitch = 1;
                room->inAction = 0;
                room->flying = 0;

                if (room->dashesIn)
                {
                    room->dashesIn = 0;
                    room->entering = 0;
                    room->front->stoppedByTiles = 1;
                    room->back->stoppedByTiles = 1;
                }

                room->back->hasShadow = room->front->hasShadow = 1;
                bros_line_up(room, 0);
            }
        }
    }

    if (room->back->action >= BRO_DASH_SPEED_UP && room->back->action <= BRO_DASH_SLOW_DOWN)
        room->back->sprite->animSpeed = room->back->moveSpeed / 16;
    else
        room->back->sprite->animSpeed = room->animSpeed;
}
