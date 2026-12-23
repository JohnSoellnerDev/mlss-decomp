/* The dash: Mario burns Luigi, who runs off with him. */

#include "global.h"
#include "field/bros.h"
#include "struct/room.h"
#include "struct/vtable.h"
#include "struct/stack_arg.h"
#include "field/map_loader.h"
#include "field/pair_steps.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "scene/pair_frame.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "field/obj_tile_collide.h"
#include "scene/entity_update.h"
#include "scene/scene_obj_state.h"
#include "system/agb_main.h"
#include "field/obj_move.h"
#include "field/pair_state_6c_76.h"
#include "struct/map_tile.h"
#include "globals.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "struct/bro_button.h"
#include "struct/bro_sprite.h"

u8 bro_check_exit(void *obj, void *sub, u8 engage, u8 zoneFlag, ByteArg flag2);
extern struct ComboGlowStep gDashChargeSteps[];
extern u16 gDashSteerKeys[];

/* Dash technique: Luigi burns Mario, who runs off. */
void bros_start_dash(struct Room *room)
{
    bros_halt(room);
    room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_DASH;
    room->back->action = room->front->action = BRO_DASH_CHARGE;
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
    room->front->animSpeed = room->front->sprite->animSpeed = 8;
    room->pairMove = PAIR_MOVE_DASH;
    play_sound(SOUND_FIRE_CHARGE, -1);
}

/* One frame of the dash. */
void bros_step_dash(struct Room *room)
{
    u32 moved = 0;
    u32 mode;
    u8 zero;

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
            bro_settle_on_floor(room->front, room->entries, 0, 0);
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

    mode = 0;
    switch (room->back->action)
    {
    case BRO_DASH_CHARGE:
        if (room->timer < HAND_CHARGE_FRAMES)
        {
            struct ComboGlowStep *row;
            u32 i;

            room->timer++;
            row = gDashChargeSteps;
            for (i = 0; i < 4; i++, row++)
            {
                if (row->frame == room->timer)
                {
                    sprite_set_anim(room->back->u.bro.attached, row->anim, 0, NULL, 0);
                    room->front->animSpeed = room->front->sprite->animSpeed = row->frontAnimSpeed;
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
            mode = 3;
            break;
        }

        if (room->keys->held & room->back->u.bro.button->key)
            break;
        if (room->timer < HAND_CHARGE_FRAMES)
        {
            sound_stop_song(SOUND_FIRE_CHARGE);
            mode = 3;
            break;
        }
        sound_stop_song(SOUND_FIRE_READY);
        room->back->action = room->front->action = BRO_DASH_THROW;
        OBJ_CALL(room->back, syncFacing, 1);
        room->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        play_sound(SOUND_FIRE_THROW, -1);
        break;

    case BRO_DASH_THROW:

        if (!room->back->sprite->flags.bits.animDone)
            break;
        room->back->state = OBJ_STATE_STILL;
        room->back->action = room->front->action = BRO_DASH_FLAME;
        sprite_set_anim(room->back->u.bro.attached, GLOW_THROWN, 0, NULL, 0);
        room->back->u.bro.attached->flags.bits.mode = ANIM_HOLD_LAST;
        break;

    case BRO_DASH_FLAME:
        if (room->back->u.bro.attached->anim != GLOW_THROWN)
            break;
        if (!room->back->u.bro.attached->flags.bits.animDone)
            break;
        room->back->walkSpeed = room->front->walkSpeed = room->back->moveSpeed = room->front->moveSpeed =
            0x100;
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
                room->back->walkSpeed = room->front->walkSpeed = room->back->moveSpeed =
                    room->front->moveSpeed = 0;
                mode = 3;
            }
            else if (--room->timer == 0)
            {
                room->front->moveSpeed +=
                    (room->back->action == BRO_DASH_SPEED_UP ? 0x100 : -0x100) >> room->underwater;
                room->back->walkSpeed = room->front->walkSpeed = room->back->moveSpeed =
                    room->front->moveSpeed;

                if (room->front->moveSpeed <= 0)
                {
                    room->back->walkSpeed = room->front->walkSpeed = room->back->moveSpeed =
                        room->front->moveSpeed = 0;
                    mode = 3;
                }
                else if (room->front->moveSpeed == (0x400 >> room->underwater))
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
            mode = 3;
            break;
        }
        if (room->phase > ROOM_PLAY)
            break;
        if (room_test_keys(room, KEYS_CHANGE_PLACES) || room_test_keys(room, KEYS_BACK_BUTTON) ||
            room_test_keys(room, KEYS_FRONT_SWITCH) || room_test_keys(room, KEYS_BACK_SWITCH))
            play_buzzer(room);

        if (room->front->posZ + room->front->zOffset == room->front->prev.posZ + room->front->prev.zOffset &&
            (room->front->zOffset == 0 || room->front->standingOn != -1) &&
            (room->back->zOffset == 0 || room->back->standingOn != -1) &&
            (room->front->objSides || room->front->tileSides) &&
            ((room->front->speedX != 0 && room->front->speedY != 0) ||
             (room->front->posX == room->front->prev.posX && room->front->posY == room->front->prev.posY)))
        {
            s16 state;

            sound_stop_song(SOUND_DASH);
            state = room->front->action;
            if (state == BRO_DASH_RUN)
            {
                u32 inRange = 0;
                s16 vx = room->front->speedX;

                if (vx == 0)
                {
                    s32 dy = room->front->posY - room->front->prev.posY;

                    if (room->front->speedY < 0)
                    {
                        if (dy > room->front->speedY)
                            inRange = 1;
                    }
                    else if (dy < room->front->speedY)
                        inRange = 1;
                }
                else if (room->front->speedY == 0)
                {
                    s32 dx = room->front->posX - room->front->prev.posX;

                    if (vx < 0)
                    {
                        if (dx > room->front->speedX)
                            inRange = 1;
                    }
                    else if (dx < room->front->speedX)
                        inRange = 1;
                }

                if (room->front->objSides)
                {
                    if (inRange)
                    {
                        if (room->front->posX == room->front->prev.posX &&
                            room->front->posY == room->front->prev.posY)
                        {
                            if (room->entries[room->front->u.bro.contactIndex]->type == FIELD_OBJ_ROCK)
                            {
                                room->back->action = room->front->action = BRO_DASH_CRASH;
                            }
                            else
                                mode = 3;
                        }
                    }
                    else if ((room->front->posX == room->front->prev.posX && room->front->speedX != 0) ||
                             (room->front->posY == room->front->prev.posY && room->front->speedY != 0))
                        mode = 3;
                }
                else if (room->front->hitTile->openTop && room->front->hitTile->floor +
                                                                  room->front->hitTile->height +
                                                                  room->front->hitTile->top <=
                                                              1U)
                    mode = 3;
                else if (inRange)
                {
                    room->back->action = room->front->action = BRO_DASH_CRASH;
                }
                else
                    mode = 3;

                if (room->back->action == BRO_DASH_CRASH)
                {
                    bro_set_sprite(room->front, BRO_SPRITE_LUIGI_CRASH);
                    sprite_delist(room->back->u.bro.attached);
                    room->back->dir = room->front->dir;
                    room->back->posX = room->front->posX - (gDirVectors[room->front->dir * 2] << 2);
                    room->back->posY = room->front->posY - (gDirVectors[room->front->dir * 2 + 1] << 2);
                    room->timer = 15;
                    room->soundTimer = 8;
                }
            }
            else if (state == BRO_DASH_SPEED_UP)
                mode = 3;
        }
        else if (room->back->action == BRO_DASH_RUN)
        {
            u16 mask = room->keys->held & DPAD_ANY;

            if (mask)
            {
                u16 *row = &gDashSteerKeys[room->front->dir * 3];
                s32 i;

                for (i = 3; i != 0; i--, row++)
                {
                    if (mask == *row)
                        break;
                }
                if (i == 0)
                    mode = 1;
            }
            if (room->keys->held & room->front->u.bro.button->key)
                mode = 1;
        }
        if (room->back->action <= BRO_DASH_RUN && room->front->slopeDir)
            mode = 1;
        break;

    case BRO_DASH_CRASH:
        if (--room->soundTimer == 0)
            play_sound(0x43, -1);
        if (--room->timer != 0)
            break;
        room->back->posX = room->front->posX - (gDirVectors[room->front->dir * 2] << 4);
        room->back->posY = room->front->posY - (gDirVectors[room->front->dir * 2 + 1] << 4);
        room->back->action = room->front->action = BRO_DASH_CRASH_PAUSE;
        room->timer = 20;
        OBJ_CALL(room->front, syncFacing, 1);
        rumble_start(0, 20, 0);
        break;

    case BRO_DASH_CRASH_PAUSE:
        if (--room->timer != 0)
            break;
        BROS_RESET_SPEED(room);
        mode = 3;
        break;

    case BRO_DASH_FALL:

        if (room->back->jumpFrame == -1)
            room->back->action = BRO_DASH_LANDED;
        break;

    case BRO_DASH_BACK:
        if ((bro_is_stuck(room, room->back) == 0 &&
             (room->back->zOffset == 0 || room->back->standingOn != -1)) ||
            obj_move_running(room->back) == 0)
        {
            if (obj_move_running(room->back) == 1)
            {
                BRO_SNAP_TO_PIXEL(room->back);
            }
            obj_end_move(room->back);
            mode = 3;
        }
        else
        {
            obj_step_move(room->back, room->entries);
            obj_check_move_end(room->back);
            bro_settle_on_floor(room->back, room->entries, 0, 0);
        }
        break;
    }

    zero = 0;
    if (room->front->action <= BRO_DASH_CRASH_PAUSE && room->back->action <= BRO_DASH_CRASH_PAUSE)
    {
        bro_check_exit(room, room->front, 1, 1, zero);
        if (FIELD_OBJ_BYTE(room->back, 0x35A) & 2)
        {
            room->back->u.bro.onTileCorners = bro_hits_tile(room->back);
            room->back->airborne = room->back->u.bro.onTileCorners;
        }
    }
    if (room->front->action == BRO_DASH_LANDED && room->back->action == BRO_DASH_LANDED)
        mode = 3;

    if ((room->phase <= ROOM_PLAY || room->phase == ROOM_MENU) && mode != 0)
    {
        if (mode == 1)
        {
            room->front->moveSpeed -= 0x100;
            room->back->walkSpeed = room->front->walkSpeed = room->back->moveSpeed = room->front->moveSpeed;
            room->timer = 4;
            room->front->action = room->back->action = BRO_DASH_SLOW_DOWN;
        }
        else
        {
            room->back->walkSpeed = room->front->walkSpeed = room->back->moveSpeed = room->front->moveSpeed =
                room->walkSpeed;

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
            if (!room->entering && mode == 2)
            {
                room->back->followsFloor = 0;

                obj_start_straight_move(room->back, MOVE_BY_SPEED, 0, TO_PIXELS(room->front->posX),
                                        TO_PIXELS(room->front->posY), TO_PIXELS(room->front->posZ),
                                        room->walkSpeed);
                room->back->action = room->front->action = BRO_DASH_BACK;
            }
            else
            {
                room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_NORMAL;
                room->back->action = room->front->action = ACTION_STAND;
                room->back->u.bro.busy = room->front->u.bro.busy = 0;
                room->back->u.bro.joined = room->front->u.bro.joined = 0;
                room->back->airborne = 0;
                room->back->followsFloor = 1;
                room->back->u.bro.onTileCorners = 0;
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
