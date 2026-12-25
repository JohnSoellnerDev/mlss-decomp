/* The water that Mario drinks and spits out again when Luigi hits him with the hammer. */

#include "global.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bros.h"
#include "field/bros/bros_walk.h"
#include "field/bros/bros_water.h"
#include "field/obj.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/shot.h"
#include "gfx/sprite.h"
#include "struct/bro_action.h"
#include "struct/bro_sprite.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "struct/water_shot.h"
#include "system/sound.h"

/* Luigi jumps onto Mario to press the water out of him. */
void bros_start_spray(struct Room *room)
{
    bros_halt(room);
    room->orderSwitched = 0;
    BACK_BRO_NOTE_RETURN(room);
    BROS_SET_ACTION(room, BRO_SPRAY_ON_UP);
    BROS_ENGAGE(room);
    BACK_BRO_JUMP_ONTO_FRONT(room, TO_PIXELS(room->front->posZ - room->back->posZ) + 32, 10);
    BROS_RESET_ANIM_SPEED(room);
    room->inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

/* Luigi hits Mario with the hammer so that he spits the water out. */
void bros_start_spit(struct Room *room)
{
    bros_halt(room);

    room->back->shadowOnGround = 1;
    BROS_SET_ACTION(room, BRO_SPIT_SWING);
    BROS_ENGAGE(room);
    room->back->airborne = 1;
    room->back->u.bro.onTileCorners = 0;
    room->back->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->back, BRO_SPRITE_LUIGI_HAMMER);

    obj_jump_to_height(room->back, 16, BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
    BROS_RESET_ANIM_SPEED(room);
    room->back->sprite->flags.mode = ANIM_HOLD_LAST;
    room->inAction = 1;
    play_sound(SOUND_HAMMER_SWING, -1);
}

/* Mario spits everything out because he has had enough, or because something else begins. */
void bros_start_spit_out(struct Room *room)
{
    bros_halt(room);

    BROS_SET_ACTION(room, BRO_SPIT_ALL);
    BROS_ENGAGE(room);
    room->back->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->back, BRO_SPRITE_LUIGI_WAITS_FOR_WATER);
    room->front->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->front, BRO_SPRITE_MARIO_SPIT);

    BROS_RESET_ANIM_SPEED(room);
    shot_start(room->shots[0], TOOL_SPIT_ALL, room->front, 0);
    room->timer = 70;
    room->inAction = 1;
    play_sound(SOUND_SPRAY, -1);
}

/* The same for one bro on his own. */
void bro_start_spit_out(struct Room *room, struct FieldObj *bro)
{
    bros_stop(room, 1, 1);

    bro->action = BRO_SPIT_ALL;
    bro->u.bro.busy = 1;
    bro->spriteOfsY = 0;
    bro->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(bro, BRO_SPRITE_MARIO_SPIT);

    bro->animSpeed = bro->sprite->animSpeed = room->animSpeed;
    shot_start(room->shots[0], TOOL_SPIT_ALL, room->front, 0);
    bro->u.bro.counter = 70;
    room->inAction = 1;
    play_sound(SOUND_SPRAY, -1);
}

/* For the scripts: what comes out of the bros' shot now. The first shot that flies counts. */
u32 bros_shot_state(struct Room *room)
{
    s32 slot;

    for (slot = 0; slot < ROOM_SHOTS; slot++)
    {
        if (room->shots[slot]->active)
        {
            return room->shots[slot]->kind == TOOL_SPRAY  ? TOOL_SPRAY
                   : room->shots[slot]->kind == TOOL_SPIT ? TOOL_SPIT
                                                          : TOOL_SPIT_ALL;
        }
    }

    return room->pairMove == PAIR_MOVE_WATER;
}

extern const u16 gSpitHammerHeights[];
extern const u16 gSpraySizes[]; /* how high the one behind stands, and how wide Mario gets, for each step */

/* Mario gets lower and wider the more the one behind presses him down. */
#define SQUEEZE_FRONT_BRO(room)                                                                 \
    {                                                                                           \
        height = PIXELS(gSpraySizes[(SPRAY_STEPS - (room)->curveStep) * 2]);                    \
        (room)->back->zOffset = height - PIXELS(4);                                             \
        (room)->front->sprite->scaleY = height / 32;                                            \
        (room)->front->sprite->scaleX = gSpraySizes[(SPRAY_STEPS - (room)->curveStep) * 2 + 1]; \
    }

#define SPRAY_STEPS 8

/* One frame of drinking, spraying and spitting. */
void bros_step_water(struct Room *room)
{
    s32 height;
    u32 cameDown;

    if (room->back->action == BRO_SPIT_ALL)
    {
        if (--room->timer != 0)
            return;

        BROS_SET_BUTTONS(room, ACTIONS_NORMAL);
        BROS_SET_ACTION(room, ACTION_STAND);
        BROS_RESET_SPEED(room);
        BROS_RELEASE(room);
        room->front->u.bro.waterFilled = 0;
        room->pairMove = PAIR_MOVE_NONE;
        room->maySwitch = 1;
        room->inAction = 0;

        room->back->state = OBJ_STATE_TURN_WALK;
        bro_set_sprite(room->back, BRO_SPRITE_LUIGI);
        room->front->state = OBJ_STATE_TURN_WALK;
        bro_set_sprite(room->front, BRO_SPRITE_MARIO);

        FRONT_BRO_RESTORE_BUTTON(room);
        bro_update_button(room, room->front, 0, 0);
        shot_end(room->shots[0]);
        bros_line_up(room, 0);
        return;
    }

    if (room->back->action >= BRO_SPIT_SWING && room->back->action <= BRO_SPIT_BACK)
    {
        obj_check_move_end(room->front);
        switch (room->back->action)
        {
        case BRO_SPIT_SWING:
            obj_step_jump(room->back);
            if (room->fastMoves)
                obj_step_jump(room->back);

            BACK_BRO_STAY_ABOVE_FRONT(room);

            /* a new frame of the hammer; with frame 4 it hits */
            if (room->back->sprite->frameTime <= (u32)room->animSpeed)
            {
                room->front->sprite->scaleY = gSpitHammerHeights[room->back->sprite->frame];

                if (room->back->sprite->frame == 4)
                {
                    room->waterShots--;
                    shot_start(room->shots[room->waterShots], TOOL_SPIT, room->front, 0);
                    play_sound(SOUND_SPLASH, -1);
                }
            }

            if (!room->back->sprite->flags.animDone)
                return;

            room->timer = 20;

            sprite_set_anim(room->back->sprite, room->back->sprite->anim + 5, 0, NULL, 0);
            BROS_SET_ACTION(room, BRO_SPIT_PAUSE);
            return;

        case BRO_SPIT_PAUSE:
            room->timer -= 1 << room->fastMoves;
            if (room->timer > 0)
                return;

            room->timer = 0;
            room->front->sprite->scaleY = FIXED(1);
            room->back->state = OBJ_STATE_TURN_WALK;
            bro_set_sprite(room->back, BRO_SPRITE_LUIGI);
            if (!room->noCombos)
                BACK_BRO_WALK_TO_FRONT(room, TO_PIXELS(room->front->posZ), room->walkSpeed);

            BROS_SET_ACTION(room, BRO_SPIT_BACK);
            room->back->shadowOnGround = 0;
            if (room->waterShots != 0)
                return;

            bro_set_sprite(room->front, BRO_SPRITE_MARIO);
            room->front->sprite->scaleY = FIXED(1);
            return;

        case BRO_SPIT_BACK:
            if ((!bro_is_stuck(room, room->back) && room->back->zOffset == 0) ||
                obj_move_running(room->back) == 0)
            {
                BRO_STOP_ON_PIXEL(room->back);
                BROS_SET_ACTION(room, ACTION_STAND);
                BROS_RELEASE(room);
                BRO_STAND_ON_FLOOR(room->back);
                bros_line_up(room, 0);
                room->inAction = 0;

                if (room->waterShots == 0)
                {
                    BROS_SET_BUTTONS(room, ACTIONS_NORMAL);

                    {
                        struct FieldObj *back = room->back;
                        struct FieldObj *front = room->front;

                        back->savedMoveSpeed = front->savedMoveSpeed = room->walkSpeed;
                        back->moveSpeed = front->moveSpeed = room->walkSpeed;
                        back->walkSpeed = front->walkSpeed = room->walkSpeed;
                    }

                    FRONT_BRO_LOSE_WATER(room);
                    room->maySwitch = 1;
                    room->pairMove = PAIR_MOVE_NONE;
                }
                else if (room->fastMoves)
                {
                    bro_start_spit_out(room, room->front);
                }
            }
            else
            {
                BRO_WALK_ON(room, room->back);
            }

            return;
        }

        return;
    }

    switch (room->back->action)
    {
    case BRO_SPRAY_ON_UP:
    case BRO_SPRAY_ON_DOWN:
    case BRO_SPRAY_BLOCKED_UP:
    case BRO_SPRAY_BLOCKED_DOWN:
    case BRO_SPRAY_OFF_UP:
    case BRO_SPRAY_OFF_DOWN:
        back_bro_step_jump(room);
        break;

    case BRO_SPRAY_PRESS:
        room->curveStep--;
        room->timer--;

        if (room->curveStep >= 0)
        {
            SQUEEZE_FRONT_BRO(room);
        }
        break;

    case BRO_SPRAY_OUT:
        room->timer--;
        break;

    case BRO_SPRAY_STRETCH:
        room->curveStep++;
        SQUEEZE_FRONT_BRO(room);
        break;
    }

    BRO_SETTLE_IN_ROOM(room, room->front);
    BRO_SETTLE_IN_ROOM(room, room->back);
    switch (room->back->action)
    {
    case BRO_SPRAY_ON_UP:
        BACK_BRO_CHECK_JUMP_ONTO(room, BRO_SPRAY_ON_DOWN, BRO_SPRAY_BLOCKED_UP, BRO_SPRAY_BLOCKED_DOWN);
        break;

    case BRO_SPRAY_ON_DOWN:
        if (obj_move_running(room->back))
            break;

        BROS_SET_ACTION(room, BRO_SPRAY_PRESS);
        room->curveStep = SPRAY_STEPS;
        room->back->heading = room->front->heading;
        room->back->dir = room->front->dir;
        room->soundTimer = 4;
        break;

    case BRO_SPRAY_PRESS:
        if (--room->soundTimer == 0)
            play_sound(SOUND_SPRAY, -1);
        if (room->curveStep >= 0)
            break;

        BROS_SET_ACTION(room, BRO_SPRAY_OUT);
        room->waterShots = 0;
        room->timer = 60;
        break;

    case BRO_SPRAY_OUT:
        if (room->timer < 0)
        {
            room->maySwitch = 1;
            bro_set_sprite(room->front, BRO_SPRITE_MARIO);
            room->front->spriteKind = BRO_SPRITE_MARIO;
            room->front->kindSaved0 = 0;
            room->front->stateChanged = 0;
            BROS_SET_ACTION(room, BRO_SPRAY_STRETCH);
            break;
        }

        shot_start(room->shots[room->waterShots], TOOL_SPRAY, room->front, room->timer / 4);
        room->waterShots++;
        break;

    case BRO_SPRAY_STRETCH:
        if (room->curveStep != SPRAY_STEPS)
            break;

        BACK_BRO_JUMP_BACK(room, 4, 10);
        room->back->state = OBJ_STATE_WALK;
        BROS_SET_ACTION(room, BRO_SPRAY_OFF_UP);
        break;

    case BRO_SPRAY_BLOCKED_UP:
        BACK_BRO_FALL_BACK(room);
        /* fall through */

    case BRO_SPRAY_OFF_UP:
        if (room->back->speedZ < 0)
        {
            BROS_NEXT_ACTION(room->back, room->front);
        }
        /* fall through */

    case BRO_SPRAY_BLOCKED_DOWN:
    case BRO_SPRAY_OFF_DOWN:
        if (!room->orderSwitched && obj_compare_depth(room->back, room->front))
        {
            BACK_BRO_UNDO_STEP(room);
            obj_end_move(room->back);
            room->orderSwitched = 1;
        }

        if (room->back->jumpFrame != -1)
            break;

        if (room->back->action == BRO_SPRAY_OFF_DOWN)
        {
            BROS_SET_BUTTONS(room, ACTIONS_NORMAL);
            BROS_RESET_SPEED(room);
            FRONT_BRO_LOSE_WATER(room);
            room->waterShots = 0;
            room->pairMove = PAIR_MOVE_NONE;
            cameDown = 1;
        }
        else
        {
            cameDown = 0;
        }

        BROS_LAND(room);
        if (cameDown)
            bros_line_up(room, 0);
        if (room->fastMoves)
            bro_start_spit_out(room, room->front);
        break;
    }
}
