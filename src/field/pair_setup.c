/* Surfing on Luigi. */

#include "global.h"
#include "field/bros.h"
#include "struct/room.h"
#include "struct/stack_arg.h"
#include "field/map_loader.h"
#include "field/obj_motion.h"
#include "field/pair_setup.h"
#include "hero/hero_follow.h"
#include "scene/scene_modes.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "scene/entity_update.h"
#include "scene/scene_obj_state.h"
#include "system/agb_main.h"
#include "field/obj_move.h"
#include "system/ram_routines.h"
#include "agb/libagbsyscall.h"
#include "struct/vtable.h"
#include "globals.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "struct/map_tile.h"
#include "struct/bro_sprite.h"

struct Lo3BitsU
{
    u32 lo3 : 3;
    u32 rest : 5;
} __attribute__((packed));

static inline void room_set_leaves_by_whirlpool(struct Room *room, u32 leaves)
{
    room->leavesByWhirlpool = leaves;
}

/* The bros get onto their surfboards. */
void bros_start_surf(struct Room *room)
{
    bros_stop(room, 1, 1);
    room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_SURF;
    room->back->action = room->front->action = BRO_SURF_SET_OUT;
    room->back->u.bro.joined = room->front->u.bro.joined = 1;
    room->back->state = room->front->state = OBJ_STATE_PLAY;
    bro_set_sprite(room->back, BRO_SPRITE_MARIO_BOARDS);
    bro_set_sprite(room->front, BRO_SPRITE_LUIGI_BOARD_FALLS);
    obj_restart_anim(room->back, 1, 1, -1);
    obj_restart_anim(room->front, 1, 2, -1);
    room->back->stoppedByTiles = room->front->stoppedByTiles = 0;
    room->front->speedX = 0x99;
    room->front->speedY = 0;
    room->front->cellX = room->front->cellY = room->back->cellX = room->back->cellY = -1;
    room->back->depthLayer = 0xe;
    room->timer = 0;
    room->turned = 0;
    room->turnSpeed = 0;
    room->turnAngle = 0;
    room->braking = 0;
    room->drawnInFront = 2;
    room->pairMove = PAIR_MOVE_SURF;
    play_sound(0x59, -1);
}

/* The bros wait on their boards for the start; the buttons are put away. */
void bros_ready_surf(struct Room *room)
{
    room->together = 1;
    bros_stop(room, 1, 1);
    bros_update_buttons(room, 3);
    room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_SURF_READY;
    room->back->action = room->front->action = BRO_SURF_READY;
    room->back->u.bro.joined = room->front->u.bro.joined = 1;
    room->front->u.bro.button->savedPos[0] = room->front->u.bro.button->listPos[0];
    room->front->u.bro.button->listPos[0] = 0;
    room->back->u.bro.button->savedPosB[1] = room->back->u.bro.button->listPos[1];
    room->back->u.bro.button->listPos[1] = 0;

    room->maySwitch = 0;
    room->drawnInFront = 2;
    room->pairMove = PAIR_MOVE_SURF;
}

/* The whirlpool they touch pulls the bros in. */
void bros_surf_into_whirlpool(struct Room *room, u8 leavesRoom)
{
    struct FieldObj *entry;

    room->back->action = room->front->action = BRO_SURF_TO_WHIRLPOOL;
    entry = room->entries[room->front->u.bro.contactIndex];
    obj_start_straight_move(room->front, MOVE_BY_SPEED, 0, TO_PIXELS(entry->posX), TO_PIXELS(entry->posY), 0,
                            0x200);
    room_set_leaves_by_whirlpool(room, leavesRoom);

    room->inAction = 1;
}

/* The bros get off their boards and walk again. */
void bros_end_surf(struct Room *room)
{
    room->together = 0;
    room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_NORMAL;
    room->back->action = room->front->action = ACTION_STAND;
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

    room->front->u.bro.button->listPos[0] = room->front->u.bro.button->savedPos[0];
    room->front->u.bro.button->savedPos[0] = 0xFF;
    room->back->u.bro.button->listPos[1] = room->back->u.bro.button->savedPosB[1];
    room->back->u.bro.button->savedPosB[1] = -1;
    bro_set_sprite(room->back, BRO_SPRITE_MARIO);
    bro_set_sprite(room->front, BRO_SPRITE_LUIGI);
    bros_join(room, 1);
}

extern s8 gSurfTurnAngles[];
extern u16 gSurfTurnKeys[];
extern u16 gSurfBrakeKeys[];
extern u16 gWhirlpoolExits[];
u8 bro_check_exit(void *obj, void *sub, u8 engage, u8 zoneFlag, ByteArg flag2);

/* One frame of surfing (BRO_SURF and on). */
void bros_step_surf(struct Room *room)
{
    s32 i;
    s32 oldTurn;
    u8 f;
    u8 one;
    u16 *p;
    struct FieldObj *back;

    if (room->back->u.bro.button->actionSet == ACTIONS_SURF_READY)
    {
        if (room->back->jumpFrame >= 0)
            OBJ_CALL(room->back, syncFacing, 1);
    }
    else
    {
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
                if (room->timer <= 0x1FFF)
                    break;
                room->back->stoppedByTiles = room->front->stoppedByTiles = 1;
                room->back->airborne = room->front->airborne = 1;
                room->back->blockedByOpenTop = room->front->blockedByOpenTop = 0;
                room->front->moveSpeed = room->front->walkSpeed = 0;
                room->back->action = room->front->action = BRO_SURF_LIE_DOWN;
                OBJ_CALL(room->back, syncFacing, 1);
                room->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                room->timer = 0;
                break;

            case BRO_SURF_LIE_DOWN:
                if (!room->front->sprite->flags.bits.animDone)
                    break;
                room->back->action = room->front->action = BRO_SURF_PUSH_OFF;
                OBJ_CALL(room->back, syncFacing, 1);
                room->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                play_sound(0x58, -1);
                break;

            case BRO_SURF_PUSH_OFF:
                if (!room->front->sprite->flags.bits.animDone)
                    break;
                bro_set_sprite(room->back, BRO_SPRITE_MARIO_SURF);
                bro_set_sprite(room->front, BRO_SPRITE_LUIGI_BOARD);
                room->back->airborne = room->front->airborne = 0;
                room->back->action = room->front->action = BRO_SURF;
                /* fall through */
            case BRO_SURF:
                if (room->phase == ROOM_PLAY)
                {
                    if (room->front->zOffset == 0 && room_test_keys(room, KEYS_FRONT_BUTTON))
                    {
                        if (room->braking)
                        {
                            obj_jump_at_speed(room->front, 0x200, 0x3F, room->front->moveSpeed);
                            room->lowJump = 1;
                        }
                        else
                        {
                            obj_jump_at_speed(room->front, 0x3F8, 0x3F, room->front->moveSpeed);
                            room->lowJump = 0;
                        }
                        play_sound(SOUND_BRO_JUMP, -1);
                    }
                    if (room_test_keys(room, KEYS_CHANGE_PLACES) || room_test_keys(room, KEYS_BACK_BUTTON))
                        play_buzzer(room);
                }
                if (room->front->jumpFrame != -1)
                    room->back->action = room->front->action = BRO_SURF_RISE;
                /* fall through */
            case BRO_SURF_RISE:
            case BRO_SURF_FALL:
            case BRO_SURF_SPLASH:
                if (room->back->action == BRO_SURF_SPLASH)
                {
                    s32 spd = room->front->moveSpeed;
                    s32 slowed;

                    if (obj_dir(room->front) == (room->front->heading >> 5))
                        slowed = spd - 0xC;
                    else
                        slowed = spd - 0x80;
                    room->front->moveSpeed = slowed;
                    if (room->front->moveSpeed < 0)
                        room->front->moveSpeed = 0;
                }
                if (room->timer > 0)
                    room->timer--;
                if (room->phase == ROOM_PLAY && !room->front->moveMode && !room->front->moveHeld)
                {
                    if (room->timer == 0 && room->front->moveSpeed > 0x18)
                    {
                        if (room->front->action == BRO_SURF)
                        {
                            u16 *row = &gSurfTurnKeys[room->front->dir * 4];
                            s32 j;

                            for (j = 0; j < 4; j++, row++)
                            {
                                if ((room->keys->held & DPAD_ANY) == *row)
                                {
                                    ((struct Lo3BitsU *)&FIELD_OBJ_BYTE(room->front, 0x24))->lo3 +=
                                        gSurfTurnAngles[j] / 32;
                                    break;
                                }
                            }
                        }
                        else if (room->front->action >= BRO_SURF_RISE && room->front->action <= BRO_SURF_FALL)
                        {
                            u8 dirv = *(gDpadHeadingTable + ((room->keys->held & DPAD_ANY) >> 4));

                            if (dirv != 0xFF)
                                room->front->dir = dirv >> 5;
                        }
                    }
                    if (room->front->action == BRO_SURF && room->turnAngle == 0)
                        room->front->heading = DIR8_HEADING(room->front->dir);
                    room->braking = 0;
                    if (room->front->moveSpeed > 0xFF && room->turnAngle == 0)
                    {
                        u16 *row = &gSurfBrakeKeys[room->front->dir * 3];
                        s32 j;

                        for (j = 0; j < 3; j++, row++)
                        {
                            if ((room->keys->held & DPAD_ANY) == *row)
                            {
                                room->braking = 1;
                                room->front->moveSpeed -= 12;
                                if (room->front->moveSpeed <= 0xFF)
                                    room->front->moveSpeed = 0x100;
                                break;
                            }
                        }
                    }
                    if (room->front->action == BRO_SURF && !room->braking)
                    {
                        room->front->moveSpeed += 0x19;
                        if (room->front->moveSpeed > 0x300)
                            room->front->moveSpeed = 0x300;
                    }
                }
                if (room->turnAngle != 0)
                {
                    room->turnSpeed = arc_tan2(room->front->moveSpeed, 0x1D);
                    if (room->turnAngle < 0)
                        room->turnSpeed = -room->turnSpeed;
                    oldTurn = room->turned;
                    room->turned = oldTurn + room->turnSpeed;
                    room->front->heading = room->turnFrom + room->turned / 256;
                    if (room->turnAngle > 0)
                    {
                        if (oldTurn <= 0x1554)
                        {
                            if (room->turned > 0x1554)
                                room->front->dir = room->turnFrom / 32 + 1;
                        }
                        else if (oldTurn <= 0x3554 && room->turned > 0x3554)
                            room->front->dir = room->turnFrom / 32 + 2;
                    }
                    else if (oldTurn > -0x1555)
                    {
                        if (room->turned <= -0x1555)
                            room->front->dir = room->turnFrom / 32 - 1;
                    }
                    else if (oldTurn > -0x3555 && room->turned <= -0x3555)
                        room->front->dir = room->turnFrom / 32 - 2;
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
                room->front->speedX = room->front->moveSpeed * gSineTable[room->front->heading] / 0x4000;
                room->front->speedY = -room->front->moveSpeed * gCosineTable[room->front->heading] / 0x4000;
                bro_step_motion(room->front, room->entries);
                switch (room->back->action)
                {
                case BRO_SURF_RISE:
                    if (room->front->speedZ < 0)
                        room->back->action = room->front->action = BRO_SURF_FALL;
                    break;
                case BRO_SURF_FALL:
                    if (room->front->jumpFrame == -1)
                    {
                        room->back->action = room->front->action = BRO_SURF_SPLASH;
                        play_sound(SOUND_SPLASH, -1);
                    }
                    else if (room->front->speedZ > 0)
                        room->back->action = room->front->action = BRO_SURF_RISE;
                    break;
                case BRO_SURF_SPLASH:
                    if (room->front->sprite->flags.bits.animDone)
                        room->back->action = room->front->action = BRO_SURF;
                    else if (room->front->speedZ > 0)
                        room->back->action = room->front->action = BRO_SURF_RISE;
                    break;
                }
                if (room->front->action == room->front->prev.action &&
                    room->front->dir == room->front->prev.dir)
                    break;
                OBJ_CALL(room->front, syncFacing, 1);
                OBJ_CALL(room->back, syncFacing, 1);
                if (room->front->action != BRO_SURF_SPLASH)
                    break;
                room->front->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                room->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                break;

            case BRO_SURF_TO_WHIRLPOOL:
                obj_step_move(room->front, room->entries);
                if (obj_move_running(room->front))
                    break;
                room->timer = 0x3C;
                room->back->action = room->front->action = BRO_SURF_WHIRL;
                break;

            case BRO_SURF_WHIRL:
                if ((room->timer % 2) == 0)
                    room->front->dir += 1;
                if (room->timer > 0)
                    room->timer--;
                if (room->timer != 0)
                    break;
                room->back->action = room->front->action = BRO_SURF_SINK;
                bro_set_sprite(room->back, BRO_SPRITE_MARIO_SINK);
                bro_set_sprite(room->front, BRO_SPRITE_LUIGI_BOARD_SINKS);
                obj_restart_anim(room->back, 1, -1, -1);
                obj_restart_anim(room->front, 1, -1, -1);
                room->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                room->front->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                break;

            case BRO_SURF_SINK:
                if (room->front->sprite->flags.bits.animDone)
                {
                    obj_set_visible(room->front, 0);
                    obj_set_active(room->front, 0);
                }
                if (room->back->sprite->flags.bits.animDone)
                {
                    obj_set_visible(room->back, 0);
                    obj_set_active(room->back, 0);
                }
                if (room->front->visible || room->back->visible || !room->leavesByWhirlpool)
                    break;
                p = gWhirlpoolExits;

                while (*p != room->room)
                    p += 8;
                *(u8 **)((u8 *)room + 0xE4) = (u8 *)p + 4;
                bros_end_surf(room);
                room_start_fade(room, 2, 0x10, 0, 0xFFFF, 0xFFFF);
                room->front->u.bro.busy = 1;
                room->back->u.bro.busy = 1;
                room->inAction = 0;
                room->phase = ROOM_CHANGE_ROOM_SURFING;
                break;

            case BRO_SURF_ASHORE:
                if (room->timer > 0xFFF)
                {
                    room->front->moveSpeed -= 8;
                    if (room->front->moveSpeed <= 7)
                        room->front->moveSpeed = 8;
                    room->front->speedX = room->front->moveSpeed * gSineTable[room->front->heading] / 0x4000;
                    room->front->speedY =
                        -room->front->moveSpeed * gCosineTable[room->front->heading] / 0x4000;
                }
                room->timer += room->front->moveSpeed;
                bro_step_motion(room->front, room->entries);
                if (room->timer > 0x4FFF)
                {
                    room->back->blockedByOpenTop = room->front->blockedByOpenTop = 1;
                    room->back->airborne = room->front->airborne = 0;
                    room->front->state = OBJ_STATE_TURN_WALK;
                    bro_set_sprite(room->back, BRO_SPRITE_MARIO);
                    obj_start_straight_move(room->back, MOVE_BY_FRAMES, 1,
                                            -(gSineTable[room->front->heading] * 24) / 0x4000,
                                            gCosineTable[room->front->heading] * 24 / 0x4000, 0, 0x19);
                    obj_start_jump(room->back, 1, 0x20);
                    room->back->action = room->front->action = BRO_SURF_OFF_UP;
                    OBJ_CALL(room->back, syncFacing, 1);
                    play_sound(SOUND_BRO_JUMP, -1);
                }
                break;

            case BRO_SURF_OFF_UP:
                if (room->back->speedZ < 0)
                {
                    room->back->action = room->front->action = BRO_SURF_OFF_DOWN;
                    OBJ_CALL(room->back, syncFacing, 1);
                }
                /* fall through */
            case BRO_SURF_OFF_DOWN:
                obj_step_move(room->back, room->entries);
                obj_check_move_end(room->back);
                bro_settle_on_floor(room->back, room->entries, 0, 0);
                if (room->back->jumpFrame != -1)
                    break;
                obj_end_move(room->back);
                room->back->heading = DIR8_HEADING(room->back->dir);
                room->back->state = OBJ_STATE_TURN_WALK;
                room->front->state = OBJ_STATE_PLAY;
                room->back->action = room->front->action = BRO_SURF_LIFT_HEAD;
                OBJ_CALL(room->front, syncFacing, 1);
                room->front->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                break;

            case BRO_SURF_LIFT_HEAD:
                if (!room->front->sprite->flags.bits.animDone)
                    break;
                room->back->state = OBJ_STATE_PLAY;
                room->front->state = OBJ_STATE_STILL;
                room->back->action = room->front->action = BRO_SURF_PULL_UP;
                bro_set_sprite(room->back, BRO_SPRITE_MARIO_SURF);
                OBJ_CALL(room->back, syncFacing, 1);
                room->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                break;

            case BRO_SURF_PULL_UP:
                if (!room->back->sprite->flags.bits.animDone)
                    break;
                room->back->state = OBJ_STATE_PLAY;
                room->front->state = OBJ_STATE_PLAY;
                room->back->action = room->front->action = BRO_SURF_SHAKE_OFF;
                OBJ_CALL(room->back, syncFacing, 1);
                OBJ_CALL(room->front, syncFacing, 1);
                room->front->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                play_sound(SOUND_SWIM, -1);
                break;

            case BRO_SURF_SHAKE_OFF:
                if (!room->front->sprite->flags.bits.animDone)
                    break;
                room->back->state = OBJ_STATE_TURN_WALK;
                room->front->state = OBJ_STATE_TURN_WALK;
                room->front->dir += 4;
                room->front->heading = DIR8_HEADING(room->front->dir);
                bro_set_sprite(room->back, BRO_SPRITE_MARIO);
                bro_set_sprite(room->front, BRO_SPRITE_LUIGI);
                sound_stop_song(SOUND_SWIM);
                {
                    s32 px = room->front->posX;
                    s32 py = room->front->posY;
                    u8 dir = DIR8_HEADING(room->front->dir ^ 4);
                    s32 spd = room->followDistance;

                    px += gSineTable[dir] * spd / 0x4000;
                    py -= gCosineTable[dir] * spd / 0x4000;
                    obj_start_straight_move(room->back, MOVE_BY_SPEED, 0, px / 256, py / 256, 0,
                                            room->back->moveSpeed);
                }
                back = room->back;

                back->moveStopsAtTiles = 1;
                back->moveStopsAtObjs = 1;
                room->front->u.bro.busy = 1;
                room->front->speedX = room->front->speedY = 0;
                room->back->action = room->front->action = BRO_SURF_BACK;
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
            s32 saved18 = room->front->zOffset;

            room->front->zOffset = 0;
            f = OBJ_CALL(room->front, stopAtTiles);
            room->front->zOffset = saved18;
            if (room->back->action == BRO_SURF && f != 0)
            {
                if (((room->front->dir ^ 1) & 1) != 0)
                {
                    if (((f >> (room->front->dir >> 1)) & 1) != 0)
                    {
                        s32 ok;

                        if (room->front->dir == DIR8_UP || room->front->dir == DIR8_LEFT ||
                            room->front->dir == DIR8_RIGHT)
                        {
                            s32 nx, ny;
                            nx = room->front->posX + (room->front->dir == DIR8_RIGHT
                                                          ? room->front->tileBoxWidth
                                                          : -room->front->tileBoxWidth) /
                                                         2;
                            ny = room->front->posY + room->front->boxOfsY - room->front->tileBoxDepth;
                            switch ((u32)room->front->dir)
                            {
                            case 0:
                                ny -= 0x100;
                                break;
                            case 6:
                                nx -= 0x100;
                                break;
                            case 2:
                                nx += 0x100;
                                break;
                            }
                            ok = TRUE;
                            nx = (nx + 0xFF) & ~0xFF;
                            ny = (ny + 0xFF) & ~0xFF;
                            for (i = 2; i != 0; i--)
                            {
                                struct MapTile *tile = field_map_tile_at(room->map, TO_CELL(nx), TO_CELL(ny));

                                if (tile->kind != 2 ||
                                    (room->front->dir == DIR8_UP && tile->floorSlope != 6) ||
                                    (room->front->dir == DIR8_LEFT && tile->floorSlope != 5) ||
                                    (room->front->dir == DIR8_RIGHT && tile->floorSlope != 4))
                                {
                                    ok = FALSE;
                                    break;
                                }
                                if (room->front->dir == DIR8_UP)
                                    nx += room->front->tileBoxWidth;
                                else
                                    ny += room->front->tileBoxDepth;
                            }
                        }
                        else
                            ok = FALSE;
                        if (ok)
                        {
                            room->timer = 0;
                            room->front->heading = DIR8_HEADING(room->front->dir);
                            room->front->speedX = gSineTable[room->front->heading] * 0x200 / 0x4000;
                            room->front->speedY = -(gCosineTable[room->front->heading] * 0x200) / 0x4000;
                            room->front->walkSpeed = room->front->moveSpeed = 0x200;
                            room->back->action = room->front->action = BRO_SURF_ASHORE;
                            OBJ_CALL(room->back, syncFacing, 1);
                            OBJ_CALL(room->front, syncFacing, 1);
                            play_sound(0x8A, -1);
                        }
                        else
                            room->front->moveSpeed = 0x19;
                    }
                    else
                        room->front->moveSpeed = 0x19;
                }
                else
                    room->front->moveSpeed = 0x19;
            }
            one = 1;
            if (room->front->zOffset < 0)
                room->front->zOffset = 0;
            if (room->front->action == BRO_SURF)
                bro_check_exit(room, room->front, 1, 1, one);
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
