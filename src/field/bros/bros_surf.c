/* Surfing on Luigi. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/bros/bro_class.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bros.h"
#include "field/bros/bros_surf.h"
#include "field/bros/bros_walk.h"
#include "field/field_map_load.h"
#include "field/obj.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/room_change.h"
#include "field/room_state.h"
#include "field/room_update.h"
#include "math/motion.h"
#include "struct/bro_action.h"
#include "struct/bro_sprite.h"
#include "struct/field_obj.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "struct/vtable.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* Speeds on the board, 8.8 pixels per frame */
#define SURF_START_SPEED    FIXED(0.6)
#define SURF_MAX_SPEED      PIXELS(3)
#define SURF_ACCEL          FIXED(0.1)
#define SURF_BRAKE          12   /* down to one pixel per frame */
#define SURF_MIN_TURN_SPEED 0x18 /* slower the board does not turn */
#define SURF_ASHORE_SPEED   PIXELS(2)

/* How far a turn has come (8.8 of a heading) when the board shows the next direction */
#define TURN_SHOWS_FIRST  0x1555
#define TURN_SHOWS_SECOND 0x3555

/* Where the whirlpool of a room leads */
struct WhirlpoolExit
{
    u16 room; /* the one the whirlpool is in */
    u16 filler2;
    struct RoomExit exit;
};

static inline void room_set_leaves_by_whirlpool(struct Room *room, u32 leaves)
{
    room->leavesByWhirlpool = leaves;
}

/* The bros get onto their surfboards. */
void bros_start_surf(struct Room *room)
{
    bros_stop(room, 1, 1);

    BROS_SET_BUTTONS(room, ACTIONS_SURF);
    BROS_SET_ACTION(room, BRO_SURF_SET_OUT);
    room->back->u.bro.joined = room->front->u.bro.joined = 1;
    room->back->state = room->front->state = OBJ_STATE_PLAY;

    bro_set_sprite(room->back, BRO_SPRITE_MARIO_BOARDS);
    bro_set_sprite(room->front, BRO_SPRITE_LUIGI_BOARD_FALLS);
    obj_restart_anim(room->back, 1, 1, -1);
    obj_restart_anim(room->front, 1, 2, -1);

    room->back->stoppedByTiles = room->front->stoppedByTiles = 0;
    room->front->speedX = SURF_START_SPEED;
    room->front->speedY = 0;
    room->front->cellX = room->front->cellY = room->back->cellX = room->back->cellY = -1;

    room->back->depthLayer = DEPTH_LAYER_USUAL;
    room->timer = 0;
    room->turned = 0;
    room->turnSpeed = 0;
    room->turnAngle = 0;
    room->braking = 0;
    room->drawnInFront = 2;
    room->pairMove = PAIR_MOVE_SURF;
    play_sound(SOUND_SURF_BOARD, -1);
}

/* The bros wait on their boards for the start; the buttons are put away. */
void bros_ready_surf(struct Room *room)
{
    room->together = 1;
    bros_stop(room, 1, 1);
    bros_update_buttons(room, 3);
    BROS_SET_BUTTONS(room, ACTIONS_SURF_READY);
    BROS_SET_ACTION(room, BRO_SURF_READY);
    room->back->u.bro.joined = room->front->u.bro.joined = 1;
    FRONT_BRO_KEEP_BUTTON(room);
    room->back->u.bro.button->savedPosB[1] = room->back->u.bro.button->listPos[1];
    room->back->u.bro.button->listPos[1] = 0;

    room->maySwitch = 0;
    room->drawnInFront = 2;
    room->pairMove = PAIR_MOVE_SURF;
}

/* The whirlpool they touch pulls the bros in. */
void bros_surf_into_whirlpool(struct Room *room, u8 leavesRoom)
{
    struct FieldObj *whirlpool;

    BROS_SET_ACTION(room, BRO_SURF_TO_WHIRLPOOL);
    whirlpool = room->entries[room->front->u.bro.contactIndex];
    obj_start_straight_move(room->front, MOVE_BY_SPEED, 0, TO_PIXELS(whirlpool->posX),
                            TO_PIXELS(whirlpool->posY), 0, PIXELS(2));
    room_set_leaves_by_whirlpool(room, leavesRoom);

    room->inAction = 1;
}

/* The bros get off their boards and walk again. */
void bros_end_surf(struct Room *room)
{
    room->together = 0;

    BROS_SET_BUTTONS(room, ACTIONS_NORMAL);
    BROS_SET_ACTION(room, ACTION_STAND);
    room->back->u.bro.busy = room->front->u.bro.busy = 0;
    room->back->u.bro.joined = room->front->u.bro.joined = 0;
    room->back->blockedByOpenTop = room->front->blockedByOpenTop = 1;
    room->back->airborne = room->front->airborne = 0;
    room->front->walkSpeed = room->front->moveSpeed = room->walkSpeed;
    room->maySwitch = 1;

    room->back->state = OBJ_STATE_TURN_WALK;
    room->front->state = OBJ_STATE_TURN_WALK;
    room->drawnInFront = 0;
    room->pairMove = PAIR_MOVE_NONE;

    FRONT_BRO_RESTORE_BUTTON(room);
    room->back->u.bro.button->listPos[1] = room->back->u.bro.button->savedPosB[1];
    room->back->u.bro.button->savedPosB[1] = -1;
    bro_set_sprite(room->back, BRO_SPRITE_MARIO);
    bro_set_sprite(room->front, BRO_SPRITE_LUIGI);
    bros_join(room, 1);
}

extern s8 gSurfTurnAngles[];
extern u16 gSurfTurnKeys[];
extern u16 gSurfBrakeKeys[];
extern struct WhirlpoolExit gWhirlpoolExits[];

/* One frame of surfing (BRO_SURF and on). */
void bros_step_surf(struct Room *room)
{
    s32 i;
    s32 oldTurn;
    u8 stoppedSides;
    struct WhirlpoolExit *way;

    if (room->back->u.bro.button->actionSet == ACTIONS_SURF_READY)
    {
        if (room->back->jumpFrame >= 0)
            OBJ_CALL(room->back, syncFacing, 1);
    }
    else
    {
        /* they come in from the edge of the map */
        if (room->phase != ROOM_IDLE && room->entering)
        {
            room->front->stoppedByTiles = 0;
            obj_step_move(room->front, room->entries);
            obj_check_move_end(room->front);
            room->entering = obj_move_running(room->front);
            if (room->entering == 0)
            {
                room->front->stoppedByTiles = 1;

                room->front->followsFloor = 1;
                room->front->airborne = 0;
                room->back->hasShadow = room->front->hasShadow = 1;
            }
        }

        if (room->phase >= ROOM_PLAY)
        {
            switch (room->back->action)
            {
            case BRO_SURF_SET_OUT:
                bro_step_motion(room->front, room->entries);
                room->timer += room->front->speedX;
                if (room->timer < PIXELS(32))
                    break;

                room->back->stoppedByTiles = room->front->stoppedByTiles = 1;
                room->back->airborne = room->front->airborne = 1;
                room->back->blockedByOpenTop = room->front->blockedByOpenTop = 0;
                room->front->moveSpeed = room->front->walkSpeed = 0;
                BROS_SET_ACTION(room, BRO_SURF_LIE_DOWN);
                OBJ_CALL(room->back, syncFacing, 1);
                room->back->sprite->flags.mode = ANIM_HOLD_LAST;
                room->timer = 0;
                break;

            case BRO_SURF_LIE_DOWN:
                if (!room->front->sprite->flags.animDone)
                    break;

                BROS_SET_ACTION(room, BRO_SURF_PUSH_OFF);
                OBJ_CALL(room->back, syncFacing, 1);
                room->back->sprite->flags.mode = ANIM_HOLD_LAST;
                play_sound(SOUND_SURF_PUSH_OFF, -1);
                break;

            case BRO_SURF_PUSH_OFF:
                if (!room->front->sprite->flags.animDone)
                    break;

                bro_set_sprite(room->back, BRO_SPRITE_MARIO_SURF);
                bro_set_sprite(room->front, BRO_SPRITE_LUIGI_BOARD);
                room->back->airborne = room->front->airborne = 0;
                BROS_SET_ACTION(room, BRO_SURF);
                /* fall through */

            case BRO_SURF:
                if (room->phase == ROOM_PLAY)
                {
                    /* the jump is lower while they brake */
                    if (room->front->zOffset == 0 && room_test_keys(room, KEYS_FRONT_BUTTON))
                    {
                        if (room->braking)
                        {
                            obj_jump_at_speed(room->front, FIXED(2), FIXED(0.247), room->front->moveSpeed);
                            room->lowJump = 1;
                        }
                        else
                        {
                            obj_jump_at_speed(room->front, FIXED(3.97), FIXED(0.247), room->front->moveSpeed);
                            room->lowJump = 0;
                        }

                        play_sound(SOUND_BRO_JUMP, -1);
                    }

                    if (room_test_keys(room, KEYS_CHANGE_PLACES) || room_test_keys(room, KEYS_BACK_BUTTON))
                        play_buzzer(room);
                }

                if (room->front->jumpFrame != -1)
                    BROS_SET_ACTION(room, BRO_SURF_RISE);
                /* fall through */

            case BRO_SURF_RISE:
            case BRO_SURF_FALL:
            case BRO_SURF_SPLASH:
                if (room->back->action == BRO_SURF_SPLASH)
                {
                    /* most if the board has turned in the air */
                    s32 speed = room->front->moveSpeed;
                    s32 slowed;

                    if (obj_dir(room->front) == (room->front->heading >> 5))
                        slowed = speed - 12;
                    else
                        slowed = speed - 128;

                    room->front->moveSpeed = slowed;
                    if (room->front->moveSpeed < 0)
                        room->front->moveSpeed = 0;
                }

                if (room->timer > 0)
                    room->timer--;

                if (room->phase == ROOM_PLAY && !room->front->moveMode && !room->front->jumpRuns)
                {
                    /* the pad turns the board, in the air to any direction */
                    if (room->timer == 0 && room->front->moveSpeed > SURF_MIN_TURN_SPEED)
                    {
                        if (room->front->action == BRO_SURF)
                        {
                            u16 *row = &gSurfTurnKeys[room->front->dir * 4];
                            s32 j;

                            for (j = 0; j < 4; j++, row++)
                            {
                                if ((room->keys->held & DPAD_ANY) == *row)
                                {
                                    room->front->dir -= gSurfTurnAngles[j] / -32;
                                    break;
                                }
                            }
                        }
                        else if (room->front->action >= BRO_SURF_RISE && room->front->action <= BRO_SURF_FALL)
                        {
                            u8 heading = *(gDpadHeadingTable + ((room->keys->held & DPAD_ANY) >> 4));

                            if (heading != NO_HEADING)
                                room->front->dir = heading >> 5;
                        }
                    }

                    if (room->front->action == BRO_SURF && room->turnAngle == 0)
                        room->front->heading = DIR8_HEADING(room->front->dir);

                    /* back on the pad brakes */
                    room->braking = 0;

                    if (room->front->moveSpeed >= PIXELS(1) && room->turnAngle == 0)
                    {
                        u16 *row = &gSurfBrakeKeys[room->front->dir * 3];
                        s32 j;

                        for (j = 0; j < 3; j++, row++)
                        {
                            if ((room->keys->held & DPAD_ANY) == *row)
                            {
                                room->braking = 1;
                                room->front->moveSpeed -= SURF_BRAKE;
                                if (room->front->moveSpeed < PIXELS(1))
                                    room->front->moveSpeed = PIXELS(1);
                                break;
                            }
                        }
                    }

                    if (room->front->action == BRO_SURF && !room->braking)
                    {
                        room->front->moveSpeed += SURF_ACCEL;
                        if (room->front->moveSpeed > SURF_MAX_SPEED)
                            room->front->moveSpeed = SURF_MAX_SPEED;
                    }
                }

                /* a turn in the course goes on by itself */
                if (room->turnAngle != 0)
                {
                    room->turnSpeed = arc_tan2(room->front->moveSpeed, 29);
                    if (room->turnAngle < 0)
                        room->turnSpeed = -room->turnSpeed;

                    oldTurn = room->turned;
                    room->turned += room->turnSpeed;
                    room->front->heading = room->turnFrom + room->turned / 256;

                    if (room->turnAngle > 0)
                    {
                        if (oldTurn < TURN_SHOWS_FIRST)
                        {
                            if (room->turned >= TURN_SHOWS_FIRST)
                                room->front->dir = room->turnFrom / 32 + 1;
                        }
                        else if (oldTurn < TURN_SHOWS_SECOND && room->turned >= TURN_SHOWS_SECOND)
                        {
                            room->front->dir = room->turnFrom / 32 + 2;
                        }
                    }
                    else if (oldTurn > -TURN_SHOWS_FIRST)
                    {
                        if (room->turned <= -TURN_SHOWS_FIRST)
                            room->front->dir = room->turnFrom / 32 - 1;
                    }
                    else if (oldTurn > -TURN_SHOWS_SECOND && room->turned <= -TURN_SHOWS_SECOND)
                    {
                        room->front->dir = room->turnFrom / 32 - 2;
                    }

                    if ((room->turnAngle > 0 && (room->turnAngle << 8) <= room->turned) ||
                        (room->turnAngle < 0 && (room->turnAngle << 8) >= room->turned))
                    {
                        room->front->heading = room->turnFrom + room->turnAngle;
                        room->front->dir = room->front->heading >> 5;
                        room->turnAngle = 0;
                        room->turnSpeed = 0;
                        room->turned = 0;
                    }
                }

                room->front->speedX = room->front->moveSpeed * gSineTable[room->front->heading] / SINE_ONE;
                room->front->speedY = -room->front->moveSpeed * gCosineTable[room->front->heading] / SINE_ONE;

                bro_step_motion(room->front, room->entries);
                switch (room->back->action)
                {
                case BRO_SURF_RISE:
                    if (room->front->speedZ < 0)
                        BROS_SET_ACTION(room, BRO_SURF_FALL);
                    break;

                case BRO_SURF_FALL:
                    if (room->front->jumpFrame == -1)
                    {
                        BROS_SET_ACTION(room, BRO_SURF_SPLASH);
                        play_sound(SOUND_SPLASH, -1);
                    }
                    else if (room->front->speedZ > 0)
                    {
                        BROS_SET_ACTION(room, BRO_SURF_RISE);
                    }
                    break;

                case BRO_SURF_SPLASH:
                    if (room->front->sprite->flags.animDone)
                        BROS_SET_ACTION(room, BRO_SURF);
                    else if (room->front->speedZ > 0)
                        BROS_SET_ACTION(room, BRO_SURF_RISE);
                    break;
                }

                if (room->front->action == room->front->prev.action &&
                    room->front->dir == room->front->prev.dir)
                {
                    break;
                }

                OBJ_CALL(room->front, syncFacing, 1);
                OBJ_CALL(room->back, syncFacing, 1);
                if (room->front->action != BRO_SURF_SPLASH)
                    break;

                room->front->sprite->flags.mode = ANIM_HOLD_LAST;
                room->back->sprite->flags.mode = ANIM_HOLD_LAST;
                break;

            case BRO_SURF_TO_WHIRLPOOL:
                obj_step_move(room->front, room->entries);
                if (obj_move_running(room->front))
                    break;

                room->timer = 60;
                BROS_SET_ACTION(room, BRO_SURF_WHIRL);
                break;

            case BRO_SURF_WHIRL:
                if (room->timer % 2 == 0)
                    room->front->dir += 1;
                if (room->timer > 0)
                    room->timer--;
                if (room->timer != 0)
                    break;

                BROS_SET_ACTION(room, BRO_SURF_SINK);
                bro_set_sprite(room->back, BRO_SPRITE_MARIO_SINK);
                bro_set_sprite(room->front, BRO_SPRITE_LUIGI_BOARD_SINKS);
                obj_restart_anim(room->back, 1, -1, -1);
                obj_restart_anim(room->front, 1, -1, -1);

                room->back->sprite->flags.mode = ANIM_HOLD_LAST;
                room->front->sprite->flags.mode = ANIM_HOLD_LAST;
                break;

            case BRO_SURF_SINK:
                if (room->front->sprite->flags.animDone)
                {
                    obj_set_visible(room->front, 0);
                    obj_set_active(room->front, 0);
                }

                if (room->back->sprite->flags.animDone)
                {
                    obj_set_visible(room->back, 0);
                    obj_set_active(room->back, 0);
                }

                if (room->front->visible || room->back->visible || !room->leavesByWhirlpool)
                    break;

                for (way = gWhirlpoolExits; way->room != room->room; way++)
                    ;

                room->exit = &way->exit;
                bros_end_surf(room);
                room_start_fade(room, FADE_OUT, 16, RGB_BLACK, ALL_PALETTES, ALL_PALETTES);
                room->front->u.bro.busy = 1;
                room->back->u.bro.busy = 1;
                room->inAction = 0;

                room->phase = ROOM_CHANGE_ROOM_SURFING;
                break;

            case BRO_SURF_ASHORE:
                /* after 16 pixels they get slower */
                if (room->timer >= PIXELS(16))
                {
                    room->front->moveSpeed -= 8;
                    if (room->front->moveSpeed <= 7)
                        room->front->moveSpeed = 8;

                    room->front->speedX =
                        room->front->moveSpeed * gSineTable[room->front->heading] / SINE_ONE;
                    room->front->speedY =
                        -room->front->moveSpeed * gCosineTable[room->front->heading] / SINE_ONE;
                }

                room->timer += room->front->moveSpeed;

                bro_step_motion(room->front, room->entries);
                if (room->timer >= PIXELS(80))
                {
                    room->back->blockedByOpenTop = room->front->blockedByOpenTop = 1;
                    room->back->airborne = room->front->airborne = 0;
                    room->front->state = OBJ_STATE_TURN_WALK;
                    bro_set_sprite(room->back, BRO_SPRITE_MARIO);
                    obj_start_straight_move(room->back, MOVE_BY_FRAMES, 1,
                                            -(gSineTable[room->front->heading] * 24) / SINE_ONE,
                                            gCosineTable[room->front->heading] * 24 / SINE_ONE, 0, 25);

                    obj_start_jump(room->back, 1, 32);
                    BROS_SET_ACTION(room, BRO_SURF_OFF_UP);
                    OBJ_CALL(room->back, syncFacing, 1);
                    play_sound(SOUND_BRO_JUMP, -1);
                }
                break;

            case BRO_SURF_OFF_UP:
                if (room->back->speedZ < 0)
                {
                    BROS_SET_ACTION(room, BRO_SURF_OFF_DOWN);
                    OBJ_CALL(room->back, syncFacing, 1);
                }
                /* fall through */

            case BRO_SURF_OFF_DOWN:
                BRO_WALK_ON(room, room->back);
                if (room->back->jumpFrame != -1)
                    break;

                obj_end_move(room->back);
                room->back->heading = DIR8_HEADING(room->back->dir);
                room->back->state = OBJ_STATE_TURN_WALK;
                room->front->state = OBJ_STATE_PLAY;
                BROS_SET_ACTION(room, BRO_SURF_LIFT_HEAD);
                OBJ_CALL(room->front, syncFacing, 1);

                room->front->sprite->flags.mode = ANIM_HOLD_LAST;
                break;

            case BRO_SURF_LIFT_HEAD:
                if (!room->front->sprite->flags.animDone)
                    break;

                room->back->state = OBJ_STATE_PLAY;
                room->front->state = OBJ_STATE_STILL;
                BROS_SET_ACTION(room, BRO_SURF_PULL_UP);
                bro_set_sprite(room->back, BRO_SPRITE_MARIO_SURF);
                OBJ_CALL(room->back, syncFacing, 1);

                room->back->sprite->flags.mode = ANIM_HOLD_LAST;
                break;

            case BRO_SURF_PULL_UP:
                if (!room->back->sprite->flags.animDone)
                    break;

                room->back->state = OBJ_STATE_PLAY;
                room->front->state = OBJ_STATE_PLAY;
                BROS_SET_ACTION(room, BRO_SURF_SHAKE_OFF);
                OBJ_CALL(room->back, syncFacing, 1);
                OBJ_CALL(room->front, syncFacing, 1);
                room->front->sprite->flags.mode = ANIM_HOLD_LAST;
                play_sound(SOUND_SWIM, -1);
                break;

            case BRO_SURF_SHAKE_OFF:
                if (!room->front->sprite->flags.animDone)
                    break;

                room->back->state = OBJ_STATE_TURN_WALK;
                room->front->state = OBJ_STATE_TURN_WALK;
                room->front->dir += 4;
                room->front->heading = DIR8_HEADING(room->front->dir);
                bro_set_sprite(room->back, BRO_SPRITE_MARIO);
                bro_set_sprite(room->front, BRO_SPRITE_LUIGI);
                sound_stop_song(SOUND_SWIM);

                {
                    /* Mario goes to his place behind Luigi */
                    s32 x = room->front->posX;
                    s32 y = room->front->posY;
                    u8 heading = DIR8_HEADING(room->front->dir ^ 4);
                    s32 distance = room->followDistance;

                    x += gSineTable[heading] * distance / SINE_ONE;
                    y -= gCosineTable[heading] * distance / SINE_ONE;
                    obj_start_straight_move(room->back, MOVE_BY_SPEED, 0, TO_PIXELS(x), TO_PIXELS(y), 0,
                                            room->back->moveSpeed);
                }

                {
                    struct FieldObj *mario = room->back;

                    mario->moveStopsAtTiles = 1;
                    mario->moveStopsAtObjs = 1;
                }

                room->front->u.bro.busy = 1;
                room->front->speedX = room->front->speedY = 0;
                BROS_SET_ACTION(room, BRO_SURF_BACK);
                break;

            case BRO_SURF_BACK:
                obj_step_move(room->back, room->entries);
                obj_check_move_end(room->back);
                if (obj_move_running(room->back))
                    break;

                obj_end_move(room->back);
                bros_end_surf(room);
                return;

            case BRO_SURF_STOP:
            default:
                break;
            }
        }

        if ((room->phase <= ROOM_PLAY || room->phase == ROOM_CHANGE_ROOM || room->phase == ROOM_MENU) &&
            !room->entering && room->back->action > BRO_SURF_PUSH_OFF &&
            room->back->action <= BRO_SURF_SPLASH)
        {
            /* the shore stops the board also in the air. Where it slopes up on the whole width in front
             * of them, they slide onto the land; anywhere else they nearly stop. */
            s32 zOffset = room->front->zOffset;

            room->front->zOffset = 0;
            stoppedSides = OBJ_CALL(room->front, stopAtTiles);
            room->front->zOffset = zOffset;

            if (room->back->action == BRO_SURF && stoppedSides != 0)
            {
                if (((room->front->dir ^ 1) & 1) != 0)
                {
                    if ((stoppedSides >> (room->front->dir >> 1)) & 1)
                    {
                        s32 reachesLand;

                        if (room->front->dir == DIR8_UP || room->front->dir == DIR8_LEFT ||
                            room->front->dir == DIR8_RIGHT)
                        {
                            s32 tileX;
                            s32 tileY;

                            tileX = room->front->posX + (room->front->dir == DIR8_RIGHT
                                                             ? room->front->tileBoxWidth
                                                             : -room->front->tileBoxWidth) /
                                                            2;
                            tileY = room->front->posY + room->front->boxOfsY - room->front->tileBoxDepth;

                            switch ((u32)room->front->dir)
                            {
                            case DIR8_UP:
                                tileY -= ONE_PIXEL;
                                break;
                            case DIR8_LEFT:
                                tileX -= ONE_PIXEL;
                                break;
                            case DIR8_RIGHT:
                                tileX += ONE_PIXEL;
                                break;
                            }

                            reachesLand = true;
                            tileX = WHOLE_PIXELS(tileX + ONE_PIXEL - 1);
                            tileY = WHOLE_PIXELS(tileY + ONE_PIXEL - 1);
                            for (i = 2; i != 0; i--)
                            {
                                struct MapTile *tile =
                                    field_map_tile_at(room->map, TO_CELL(tileX), TO_CELL(tileY));

                                if (tile->kind != TILE_KIND_SURF_SLOPE ||
                                    (room->front->dir == DIR8_UP && tile->floorSlope != TILE_RISES_BACK) ||
                                    (room->front->dir == DIR8_LEFT && tile->floorSlope != TILE_RISES_LEFT) ||
                                    (room->front->dir == DIR8_RIGHT && tile->floorSlope != TILE_RISES_RIGHT))
                                {
                                    reachesLand = false;
                                    break;
                                }

                                if (room->front->dir == DIR8_UP)
                                    tileX += room->front->tileBoxWidth;
                                else
                                    tileY += room->front->tileBoxDepth;
                            }
                        }
                        else
                        {
                            reachesLand = false;
                        }

                        if (reachesLand)
                        {
                            room->timer = 0;

                            room->front->heading = DIR8_HEADING(room->front->dir);
                            room->front->speedX =
                                gSineTable[room->front->heading] * SURF_ASHORE_SPEED / SINE_ONE;
                            room->front->speedY =
                                -(gCosineTable[room->front->heading] * SURF_ASHORE_SPEED) / SINE_ONE;
                            room->front->walkSpeed = room->front->moveSpeed = SURF_ASHORE_SPEED;

                            BROS_SET_ACTION(room, BRO_SURF_ASHORE);
                            OBJ_CALL(room->back, syncFacing, 1);
                            OBJ_CALL(room->front, syncFacing, 1);
                            play_sound(SOUND_SURF_ASHORE, -1);
                        }
                        else
                        {
                            room->front->moveSpeed = SURF_ACCEL;
                        }
                    }
                    else
                    {
                        room->front->moveSpeed = SURF_ACCEL;
                    }
                }
                else
                {
                    room->front->moveSpeed = SURF_ACCEL;
                }
            }

            if (room->front->zOffset < 0)
                room->front->zOffset = 0;
            if (room->front->action == BRO_SURF)
                BRO_CHECK_EXIT(room, room->front, true, true, true);
        }

        if (room->back->action <= BRO_SURF_ASHORE)
        {
            BACK_BRO_PUT_ONTO_FRONT(room);
            room->back->dir = room->front->dir;
            room->back->heading = room->front->heading;
        }
    }

    obj_check_move_end(room->front);
    obj_check_move_end(room->back);
}

void bros_stop_surf(struct Room *room)
{
    BROS_SET_ACTION(room, BRO_SURF_STOP);
}
