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
void bros_start_surf(struct Room *obj)
{
    bros_stop(obj, 1, 1);
    obj->back->u.bro.button->actionSet = obj->front->u.bro.button->actionSet = ACTIONS_SURF;
    obj->back->action = obj->front->action = BRO_SURF_SET_OUT;
    obj->back->u.bro.joined = obj->front->u.bro.joined = 1;
    obj->back->state = obj->front->state = OBJ_STATE_PLAY;
    bro_set_sprite(obj->back, BRO_SPRITE_MARIO_BOARDS);
    bro_set_sprite(obj->front, BRO_SPRITE_LUIGI_BOARD_FALLS);
    obj_restart_anim(obj->back, 1, 1, -1);
    obj_restart_anim(obj->front, 1, 2, -1);
    obj->back->stoppedByTiles = obj->front->stoppedByTiles = 0;
    obj->front->speedX = 0x99;
    obj->front->speedY = 0;
    obj->front->cellX = obj->front->cellY = obj->back->cellX = obj->back->cellY = -1;
    obj->back->depthLayer = 0xe;
    obj->timer = 0;
    obj->turned = 0;
    obj->turnSpeed = 0;
    obj->turnAngle = 0;
    obj->braking = 0;
    obj->drawnInFront = 2;
    obj->pairMove = PAIR_MOVE_SURF;
    play_sound(0x59, -1);
}

/* The bros wait on their boards for the start; the buttons are put away. */
void bros_ready_surf(struct Room *obj)
{
    obj->together = 1;
    bros_stop(obj, 1, 1);
    bros_update_buttons(obj, 3);
    obj->back->u.bro.button->actionSet = obj->front->u.bro.button->actionSet = ACTIONS_SURF_READY;
    obj->back->action = obj->front->action = BRO_SURF_READY;
    obj->back->u.bro.joined = obj->front->u.bro.joined = 1;
    obj->front->u.bro.button->savedPos[0] = obj->front->u.bro.button->listPos[0];
    obj->front->u.bro.button->listPos[0] = 0;
    obj->back->u.bro.button->savedPosB[1] = obj->back->u.bro.button->listPos[1];
    obj->back->u.bro.button->listPos[1] = 0;

    obj->maySwitch = 0;
    obj->drawnInFront = 2;
    obj->pairMove = PAIR_MOVE_SURF;
}

/* The whirlpool they touch pulls the bros in. */
void bros_surf_into_whirlpool(struct Room *obj, u8 leavesRoom)
{
    struct FieldObj *entry;

    obj->back->action = obj->front->action = BRO_SURF_TO_WHIRLPOOL;
    entry = obj->entries[obj->front->u.bro.contactIndex];
    obj_start_straight_move(obj->front, MOVE_BY_SPEED, 0, TO_PIXELS(entry->posX), TO_PIXELS(entry->posY), 0,
                            0x200);
    room_set_leaves_by_whirlpool(obj, leavesRoom);

    obj->inAction = 1;
}

/* The bros get off their boards and walk again. */
void bros_end_surf(struct Room *obj)
{
    obj->together = 0;
    obj->back->u.bro.button->actionSet = obj->front->u.bro.button->actionSet = ACTIONS_NORMAL;
    obj->back->action = obj->front->action = ACTION_STAND;
    obj->back->u.bro.busy = obj->front->u.bro.busy = 0;
    obj->back->u.bro.joined = obj->front->u.bro.joined = 0;
    obj->back->blockedByOpenTop = obj->front->blockedByOpenTop = 1;
    obj->back->airborne = obj->front->airborne = 0;
    obj->front->walkSpeed = obj->front->moveSpeed = obj->walkSpeed;
    obj->maySwitch = 1;
    obj->back->state = OBJ_STATE_TURN_WALK;
    obj->front->state = OBJ_STATE_TURN_WALK;
    obj->drawnInFront = 0;
    obj->pairMove = PAIR_MOVE_NONE;

    obj->front->u.bro.button->listPos[0] = obj->front->u.bro.button->savedPos[0];
    obj->front->u.bro.button->savedPos[0] = 0xFF;
    obj->back->u.bro.button->listPos[1] = obj->back->u.bro.button->savedPosB[1];
    obj->back->u.bro.button->savedPosB[1] = -1;
    bro_set_sprite(obj->back, BRO_SPRITE_MARIO);
    bro_set_sprite(obj->front, BRO_SPRITE_LUIGI);
    bros_join(obj, 1);
}

extern s8 gSurfTurnAngles[];
extern u16 gSurfTurnKeys[];
extern u16 gSurfBrakeKeys[];
extern u16 gWhirlpoolExits[];
u8 bro_check_exit(void *obj, void *sub, u8 engage, u8 zoneFlag, ByteArg flag2);

/* One frame of surfing (BRO_SURF and on). */
void bros_step_surf(struct Room *obj)
{
    s32 i;
    s32 oldTurn;
    u8 f;
    u8 one;
    u16 *p;
    struct FieldObj *back;

    if (obj->back->u.bro.button->actionSet == ACTIONS_SURF_READY)
    {
        if (obj->back->jumpFrame >= 0)
            OBJ_CALL(obj->back, syncFacing, 1);
    }
    else
    {
        if (obj->phase != ROOM_IDLE && obj->entering)
        {
            obj->front->stoppedByTiles = 0;
            obj_step_move(obj->front, obj->entries);
            obj_check_move_end(obj->front);
            obj->entering = obj_move_running(obj->front);
            if (obj->entering == 0)
            {
                obj->front->stoppedByTiles = 1;
                obj->front->followsFloor = 1;
                obj->front->airborne = 0;
                obj->back->hasShadow = obj->front->hasShadow = 1;
            }
        }

        if (obj->phase >= ROOM_PLAY)
        {
            switch (obj->back->action)
            {
            case BRO_SURF_SET_OUT:
                bro_step_motion(obj->front, obj->entries);
                obj->timer += obj->front->speedX;
                if (obj->timer <= 0x1FFF)
                    break;
                obj->back->stoppedByTiles = obj->front->stoppedByTiles = 1;
                obj->back->airborne = obj->front->airborne = 1;
                obj->back->blockedByOpenTop = obj->front->blockedByOpenTop = 0;
                obj->front->moveSpeed = obj->front->walkSpeed = 0;
                obj->back->action = obj->front->action = BRO_SURF_LIE_DOWN;
                OBJ_CALL(obj->back, syncFacing, 1);
                obj->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                obj->timer = 0;
                break;

            case BRO_SURF_LIE_DOWN:
                if (!obj->front->sprite->flags.bits.animDone)
                    break;
                obj->back->action = obj->front->action = BRO_SURF_PUSH_OFF;
                OBJ_CALL(obj->back, syncFacing, 1);
                obj->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                play_sound(0x58, -1);
                break;

            case BRO_SURF_PUSH_OFF:
                if (!obj->front->sprite->flags.bits.animDone)
                    break;
                bro_set_sprite(obj->back, BRO_SPRITE_MARIO_SURF);
                bro_set_sprite(obj->front, BRO_SPRITE_LUIGI_BOARD);
                obj->back->airborne = obj->front->airborne = 0;
                obj->back->action = obj->front->action = BRO_SURF;
                /* fall through */
            case BRO_SURF:
                if (obj->phase == ROOM_PLAY)
                {
                    if (obj->front->zOffset == 0 && room_test_keys(obj, KEYS_FRONT_BUTTON))
                    {
                        if (obj->braking)
                        {
                            obj_jump_at_speed(obj->front, 0x200, 0x3F, obj->front->moveSpeed);
                            obj->lowJump = 1;
                        }
                        else
                        {
                            obj_jump_at_speed(obj->front, 0x3F8, 0x3F, obj->front->moveSpeed);
                            obj->lowJump = 0;
                        }
                        play_sound(SOUND_BRO_JUMP, -1);
                    }
                    if (room_test_keys(obj, KEYS_CHANGE_PLACES) || room_test_keys(obj, KEYS_BACK_BUTTON))
                        play_buzzer(obj);
                }
                if (obj->front->jumpFrame != -1)
                    obj->back->action = obj->front->action = BRO_SURF_RISE;
                /* fall through */
            case BRO_SURF_RISE:
            case BRO_SURF_FALL:
            case BRO_SURF_SPLASH:
                if (obj->back->action == BRO_SURF_SPLASH)
                {
                    s32 spd = obj->front->moveSpeed;
                    s32 slowed;

                    if (obj_dir(obj->front) == (obj->front->heading >> 5))
                        slowed = spd - 0xC;
                    else
                        slowed = spd - 0x80;
                    obj->front->moveSpeed = slowed;
                    if (obj->front->moveSpeed < 0)
                        obj->front->moveSpeed = 0;
                }
                if (obj->timer > 0)
                    obj->timer--;
                if (obj->phase == ROOM_PLAY && !obj->front->moveMode && !obj->front->moveHeld)
                {
                    if (obj->timer == 0 && obj->front->moveSpeed > 0x18)
                    {
                        if (obj->front->action == BRO_SURF)
                        {
                            u16 *row = &gSurfTurnKeys[obj->front->dir * 4];
                            s32 j;

                            for (j = 0; j < 4; j++, row++)
                            {
                                if ((obj->keys->held & DPAD_ANY) == *row)
                                {
                                    ((struct Lo3BitsU *)&FIELD_OBJ_BYTE(obj->front, 0x24))->lo3 +=
                                        gSurfTurnAngles[j] / 32;
                                    break;
                                }
                            }
                        }
                        else if (obj->front->action >= BRO_SURF_RISE && obj->front->action <= BRO_SURF_FALL)
                        {
                            u8 dirv = *(gDpadHeadingTable + ((obj->keys->held & DPAD_ANY) >> 4));

                            if (dirv != 0xFF)
                                obj->front->dir = dirv >> 5;
                        }
                    }
                    if (obj->front->action == BRO_SURF && obj->turnAngle == 0)
                        obj->front->heading = DIR8_HEADING(obj->front->dir);
                    obj->braking = 0;
                    if (obj->front->moveSpeed > 0xFF && obj->turnAngle == 0)
                    {
                        u16 *row = &gSurfBrakeKeys[obj->front->dir * 3];
                        s32 j;

                        for (j = 0; j < 3; j++, row++)
                        {
                            if ((obj->keys->held & DPAD_ANY) == *row)
                            {
                                obj->braking = 1;
                                obj->front->moveSpeed -= 12;
                                if (obj->front->moveSpeed <= 0xFF)
                                    obj->front->moveSpeed = 0x100;
                                break;
                            }
                        }
                    }
                    if (obj->front->action == BRO_SURF && !obj->braking)
                    {
                        obj->front->moveSpeed += 0x19;
                        if (obj->front->moveSpeed > 0x300)
                            obj->front->moveSpeed = 0x300;
                    }
                }
                if (obj->turnAngle != 0)
                {
                    obj->turnSpeed = arc_tan2(obj->front->moveSpeed, 0x1D);
                    if (obj->turnAngle < 0)
                        obj->turnSpeed = -obj->turnSpeed;
                    oldTurn = obj->turned;
                    obj->turned = oldTurn + obj->turnSpeed;
                    obj->front->heading = obj->turnFrom + obj->turned / 256;
                    if (obj->turnAngle > 0)
                    {
                        if (oldTurn <= 0x1554)
                        {
                            if (obj->turned > 0x1554)
                                obj->front->dir = obj->turnFrom / 32 + 1;
                        }
                        else if (oldTurn <= 0x3554 && obj->turned > 0x3554)
                            obj->front->dir = obj->turnFrom / 32 + 2;
                    }
                    else if (oldTurn > -0x1555)
                    {
                        if (obj->turned <= -0x1555)
                            obj->front->dir = obj->turnFrom / 32 - 1;
                    }
                    else if (oldTurn > -0x3555 && obj->turned <= -0x3555)
                        obj->front->dir = obj->turnFrom / 32 - 2;
                    if ((obj->turnAngle > 0 && (obj->turnAngle << 8) <= obj->turned) ||
                        (obj->turnAngle < 0 && (obj->turnAngle << 8) >= obj->turned))
                    {
                        obj->front->heading = obj->turnFrom + obj->turnAngle;
                        obj->front->dir = obj->front->heading >> 5;
                        obj->turnAngle = 0;
                        obj->turnSpeed = 0;
                        obj->turned = 0;
                    }
                }
                obj->front->speedX = obj->front->moveSpeed * gSineTable[obj->front->heading] / 0x4000;
                obj->front->speedY = -obj->front->moveSpeed * gCosineTable[obj->front->heading] / 0x4000;
                bro_step_motion(obj->front, obj->entries);
                switch (obj->back->action)
                {
                case BRO_SURF_RISE:
                    if (obj->front->speedZ < 0)
                        obj->back->action = obj->front->action = BRO_SURF_FALL;
                    break;
                case BRO_SURF_FALL:
                    if (obj->front->jumpFrame == -1)
                    {
                        obj->back->action = obj->front->action = BRO_SURF_SPLASH;
                        play_sound(SOUND_SPLASH, -1);
                    }
                    else if (obj->front->speedZ > 0)
                        obj->back->action = obj->front->action = BRO_SURF_RISE;
                    break;
                case BRO_SURF_SPLASH:
                    if (obj->front->sprite->flags.bits.animDone)
                        obj->back->action = obj->front->action = BRO_SURF;
                    else if (obj->front->speedZ > 0)
                        obj->back->action = obj->front->action = BRO_SURF_RISE;
                    break;
                }
                if (obj->front->action == obj->front->prev.action && obj->front->dir == obj->front->prev.dir)
                    break;
                OBJ_CALL(obj->front, syncFacing, 1);
                OBJ_CALL(obj->back, syncFacing, 1);
                if (obj->front->action != BRO_SURF_SPLASH)
                    break;
                obj->front->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                obj->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                break;

            case BRO_SURF_TO_WHIRLPOOL:
                obj_step_move(obj->front, obj->entries);
                if (obj_move_running(obj->front))
                    break;
                obj->timer = 0x3C;
                obj->back->action = obj->front->action = BRO_SURF_WHIRL;
                break;

            case BRO_SURF_WHIRL:
                if ((obj->timer % 2) == 0)
                    obj->front->dir += 1;
                if (obj->timer > 0)
                    obj->timer--;
                if (obj->timer != 0)
                    break;
                obj->back->action = obj->front->action = BRO_SURF_SINK;
                bro_set_sprite(obj->back, BRO_SPRITE_MARIO_SINK);
                bro_set_sprite(obj->front, BRO_SPRITE_LUIGI_BOARD_SINKS);
                obj_restart_anim(obj->back, 1, -1, -1);
                obj_restart_anim(obj->front, 1, -1, -1);
                obj->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                obj->front->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                break;

            case BRO_SURF_SINK:
                if (obj->front->sprite->flags.bits.animDone)
                {
                    obj_set_visible(obj->front, 0);
                    obj_set_active(obj->front, 0);
                }
                if (obj->back->sprite->flags.bits.animDone)
                {
                    obj_set_visible(obj->back, 0);
                    obj_set_active(obj->back, 0);
                }
                if (obj->front->visible || obj->back->visible || !obj->leavesByWhirlpool)
                    break;
                p = gWhirlpoolExits;

                while (*p != obj->room)
                    p += 8;
                *(u8 **)((u8 *)obj + 0xE4) = (u8 *)p + 4;
                bros_end_surf(obj);
                room_start_fade(obj, 2, 0x10, 0, 0xFFFF, 0xFFFF);
                obj->front->u.bro.busy = 1;
                obj->back->u.bro.busy = 1;
                obj->inAction = 0;
                obj->phase = ROOM_CHANGE_ROOM_SURFING;
                break;

            case BRO_SURF_ASHORE:
                if (obj->timer > 0xFFF)
                {
                    obj->front->moveSpeed -= 8;
                    if (obj->front->moveSpeed <= 7)
                        obj->front->moveSpeed = 8;
                    obj->front->speedX = obj->front->moveSpeed * gSineTable[obj->front->heading] / 0x4000;
                    obj->front->speedY = -obj->front->moveSpeed * gCosineTable[obj->front->heading] / 0x4000;
                }
                obj->timer += obj->front->moveSpeed;
                bro_step_motion(obj->front, obj->entries);
                if (obj->timer > 0x4FFF)
                {
                    obj->back->blockedByOpenTop = obj->front->blockedByOpenTop = 1;
                    obj->back->airborne = obj->front->airborne = 0;
                    obj->front->state = OBJ_STATE_TURN_WALK;
                    bro_set_sprite(obj->back, BRO_SPRITE_MARIO);
                    obj_start_straight_move(obj->back, MOVE_BY_FRAMES, 1,
                                            -(gSineTable[obj->front->heading] * 24) / 0x4000,
                                            gCosineTable[obj->front->heading] * 24 / 0x4000, 0, 0x19);
                    obj_start_jump(obj->back, 1, 0x20);
                    obj->back->action = obj->front->action = BRO_SURF_OFF_UP;
                    OBJ_CALL(obj->back, syncFacing, 1);
                    play_sound(SOUND_BRO_JUMP, -1);
                }
                break;

            case BRO_SURF_OFF_UP:
                if (obj->back->speedZ < 0)
                {
                    obj->back->action = obj->front->action = BRO_SURF_OFF_DOWN;
                    OBJ_CALL(obj->back, syncFacing, 1);
                }
                /* fall through */
            case BRO_SURF_OFF_DOWN:
                obj_step_move(obj->back, obj->entries);
                obj_check_move_end(obj->back);
                bro_settle_on_floor(obj->back, obj->entries, 0, 0);
                if (obj->back->jumpFrame != -1)
                    break;
                obj_end_move(obj->back);
                obj->back->heading = DIR8_HEADING(obj->back->dir);
                obj->back->state = OBJ_STATE_TURN_WALK;
                obj->front->state = OBJ_STATE_PLAY;
                obj->back->action = obj->front->action = BRO_SURF_LIFT_HEAD;
                OBJ_CALL(obj->front, syncFacing, 1);
                obj->front->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                break;

            case BRO_SURF_LIFT_HEAD:
                if (!obj->front->sprite->flags.bits.animDone)
                    break;
                obj->back->state = OBJ_STATE_PLAY;
                obj->front->state = OBJ_STATE_STILL;
                obj->back->action = obj->front->action = BRO_SURF_PULL_UP;
                bro_set_sprite(obj->back, BRO_SPRITE_MARIO_SURF);
                OBJ_CALL(obj->back, syncFacing, 1);
                obj->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                break;

            case BRO_SURF_PULL_UP:
                if (!obj->back->sprite->flags.bits.animDone)
                    break;
                obj->back->state = OBJ_STATE_PLAY;
                obj->front->state = OBJ_STATE_PLAY;
                obj->back->action = obj->front->action = BRO_SURF_SHAKE_OFF;
                OBJ_CALL(obj->back, syncFacing, 1);
                OBJ_CALL(obj->front, syncFacing, 1);
                obj->front->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                play_sound(SOUND_SWIM, -1);
                break;

            case BRO_SURF_SHAKE_OFF:
                if (!obj->front->sprite->flags.bits.animDone)
                    break;
                obj->back->state = OBJ_STATE_TURN_WALK;
                obj->front->state = OBJ_STATE_TURN_WALK;
                obj->front->dir += 4;
                obj->front->heading = DIR8_HEADING(obj->front->dir);
                bro_set_sprite(obj->back, BRO_SPRITE_MARIO);
                bro_set_sprite(obj->front, BRO_SPRITE_LUIGI);
                sound_stop_song(SOUND_SWIM);
                {
                    s32 px = obj->front->posX;
                    s32 py = obj->front->posY;
                    u8 dir = DIR8_HEADING(obj->front->dir ^ 4);
                    s32 spd = obj->followDistance;

                    px += gSineTable[dir] * spd / 0x4000;
                    py -= gCosineTable[dir] * spd / 0x4000;
                    obj_start_straight_move(obj->back, MOVE_BY_SPEED, 0, px / 256, py / 256, 0,
                                            obj->back->moveSpeed);
                }
                back = obj->back;

                back->moveStopsAtTiles = 1;
                back->moveStopsAtObjs = 1;
                obj->front->u.bro.busy = 1;
                obj->front->speedX = obj->front->speedY = 0;
                obj->back->action = obj->front->action = BRO_SURF_BACK;
                break;

            case BRO_SURF_BACK:
                obj_step_move(obj->back, obj->entries);
                obj_check_move_end(obj->back);
                if (obj_move_running(obj->back))
                    break;
                obj_end_move(obj->back);
                bros_end_surf(obj);
                return;

            case BRO_SURF_STOP:
            default:
                break;
            }
        }
        if ((obj->phase <= ROOM_PLAY || obj->phase == ROOM_CHANGE_ROOM || obj->phase == ROOM_MENU) &&
            !obj->entering && obj->back->action > BRO_SURF_PUSH_OFF && obj->back->action <= BRO_SURF_SPLASH)
        {
            s32 saved18 = obj->front->zOffset;

            obj->front->zOffset = 0;
            f = OBJ_CALL(obj->front, stopAtTiles);
            obj->front->zOffset = saved18;
            if (obj->back->action == BRO_SURF && f != 0)
            {
                if (((obj->front->dir ^ 1) & 1) != 0)
                {
                    if (((f >> (obj->front->dir >> 1)) & 1) != 0)
                    {
                        s32 ok;

                        if (obj->front->dir == DIR8_UP || obj->front->dir == DIR8_LEFT ||
                            obj->front->dir == DIR8_RIGHT)
                        {
                            s32 nx, ny;
                            nx = obj->front->posX + (obj->front->dir == DIR8_RIGHT
                                                         ? obj->front->tileBoxWidth
                                                         : -obj->front->tileBoxWidth) /
                                                        2;
                            ny = obj->front->posY + obj->front->boxOfsY - obj->front->tileBoxDepth;
                            switch ((u32)obj->front->dir)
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
                                struct MapTile *tile = field_map_tile_at(obj->map, TO_CELL(nx), TO_CELL(ny));

                                if (tile->kind != 2 ||
                                    (obj->front->dir == DIR8_UP && tile->floorSlope != 6) ||
                                    (obj->front->dir == DIR8_LEFT && tile->floorSlope != 5) ||
                                    (obj->front->dir == DIR8_RIGHT && tile->floorSlope != 4))
                                {
                                    ok = FALSE;
                                    break;
                                }
                                if (obj->front->dir == DIR8_UP)
                                    nx += obj->front->tileBoxWidth;
                                else
                                    ny += obj->front->tileBoxDepth;
                            }
                        }
                        else
                            ok = FALSE;
                        if (ok)
                        {
                            obj->timer = 0;
                            obj->front->heading = DIR8_HEADING(obj->front->dir);
                            obj->front->speedX = gSineTable[obj->front->heading] * 0x200 / 0x4000;
                            obj->front->speedY = -(gCosineTable[obj->front->heading] * 0x200) / 0x4000;
                            obj->front->walkSpeed = obj->front->moveSpeed = 0x200;
                            obj->back->action = obj->front->action = BRO_SURF_ASHORE;
                            OBJ_CALL(obj->back, syncFacing, 1);
                            OBJ_CALL(obj->front, syncFacing, 1);
                            play_sound(0x8A, -1);
                        }
                        else
                            obj->front->moveSpeed = 0x19;
                    }
                    else
                        obj->front->moveSpeed = 0x19;
                }
                else
                    obj->front->moveSpeed = 0x19;
            }
            one = 1;
            if (obj->front->zOffset < 0)
                obj->front->zOffset = 0;
            if (obj->front->action == BRO_SURF)
                bro_check_exit(obj, obj->front, 1, 1, one);
        }
        if (obj->back->action <= BRO_SURF_ASHORE)
        {
            BACK_BRO_PUT_ONTO_FRONT(obj);
            obj->back->dir = obj->front->dir;
            obj->back->heading = obj->front->heading;
        }
    }
    obj_check_move_end(obj->front);
    obj_check_move_end(obj->back);
}
