/* One frame of the bros on the map: their joint moves, the exhausted bro and walking. */

#include "global.h"
#include "field/bros/bro_class.h"
#include "field/bros/bro_walls.h"
#include "field/bros/bros_state.h"
#include "field/bros/bros_update.h"
#include "field/bros/bros_walk.h"
#include "field/obj.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/room_build.h"
#include "field/room_update.h"
#include "gfx/sprite_alloc.h"
#include "script/script_vars.h"
#include "struct/bean_spot.h"
#include "struct/bro_action.h"
#include "struct/bro_button.h"
#include "struct/bro_sprite.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "struct/stack_arg.h"
#include "struct/sys.h"
#include "struct/vtable.h"
#include "system/gbplayer.h"

/* Gives the bro's button a new set of actions; while he can talk or look at something, the new one comes
 * next. */
#define BRO_SET_NEXT_ACTIONS(slot, set)                                         \
    if ((slot)->actionSet == ACTIONS_TALK || (slot)->actionSet == ACTIONS_LOOK) \
        (slot)->nextActionSet = (set);                                          \
    else                                                                        \
        (slot)->actionSet = (set)

static inline void bro_set_speed(struct FieldObj *sub, s32 speed)
{
    sub->savedMoveSpeed = speed;
    sub->moveSpeed = speed;
    sub->walkSpeed = speed;
}

static inline void sprite_reset_scale(struct Sprite *sprite)
{
    sprite->scaleY = FIXED(1);
    sprite->scaleX = FIXED(1);
}

static inline void bro_reset_speed(struct Room *room, struct FieldObj *who)
{
    who->savedMoveSpeed = room->walkSpeed;
    who->moveSpeed = room->walkSpeed;
    who->walkSpeed = room->walkSpeed;
}

/* Keeps the action the button had, for the end of the technique. The bro who stays behind alone has another
 * one to go back to. */
#define BRO_SAVE_ACTION(room, who)                                                \
    if ((room)->together || (who)->u.bro.leads)                                   \
    {                                                                             \
        if ((who)->u.bro.button->savedPos[0] == -1)                               \
            (who)->u.bro.button->savedPos[0] = (who)->u.bro.button->listPos[0];   \
    }                                                                             \
    else                                                                          \
    {                                                                             \
        if ((who)->u.bro.button->savedPosB[0] != -1)                              \
            (who)->u.bro.button->savedPos[0] = (who)->u.bro.button->savedPosB[0]; \
        (who)->u.bro.button->savedPosB[0] = (who)->u.bro.button->listPos[0];      \
    }

/* Puts both bros into the state `mode` (enum PairMove): their sprites, speeds, buttons and what they can
 * pass. PAIR_MOVE_NONE ends all of it; with `unstick` the one behind is put onto the other if he is stuck
 * there. */
void bros_set_pair_move(struct Room *room, u32 mode, u32 unstick)
{
    struct FieldObj *mario;
    struct FieldObj *luigi;
    u16 slots;
    u32 together;

    room->pairMove = mode;
    together = room->together;
    room->maySwitch = together ^ 1;
    room->inAction = 0;
    room->backApproaches = 0;
    room->front->u.bro.drawnBelowAll = 0;

    if (room->front->index == 0)
    {
        mario = room->front;
        luigi = room->back;
    }
    else
    {
        luigi = room->front;
        mario = room->back;
    }

    room->waterShots = 0;
    bros_stop_hand_sounds(room);

    switch (mode)
    {
    case PAIR_MOVE_NONE:
        if (unstick && bro_is_stuck(room, room->back))
        {
            room->back->posX = room->front->posX;
            room->back->posY = room->front->posY;
            room->back->posZ = room->front->posZ;
            room->back->zOffset = room->front->zOffset;

            room->back->prev.posX = room->front->prev.posX;
            room->back->prev.posY = room->front->prev.posY;
            room->back->prev.posZ = room->front->prev.posZ;
            room->back->prev.zOffset = room->front->prev.zOffset;
        }

        BRO_SET_NEXT_ACTIONS(room->front->u.bro.button, ACTIONS_NORMAL);

        {
            struct FieldObj *sub = room->front;

            sub->savedMoveSpeed = room->walkSpeed;
            sub->moveSpeed = room->walkSpeed;
            sub->walkSpeed = room->walkSpeed;
        }

        room->front->u.bro.joined = 0;
        room->front->u.bro.busy = 0;
        room->front->passesHardFloor = 1;
        room->front->passesLedges = 1;
        room->front->airborne = 0;
        room->front->followsFloor = 1;

        bro_set_sprite(room->front, BRO_SPRITE_NORMAL(room->front));
        sprite_reset_scale(room->front->sprite);
        room->front->shadowOnGround = 0;
        room->front->spriteOfsY = 0;
        room->front->u.bro.mini = 0;
        room->front->u.bro.underground = 0;
        room->front->u.bro.waterFilled = 0;
        room->front->u.bro.inBarrel = 0;
        room->front->u.bro.onlyMeetsBoards = 0;

        room->back->u.bro.insideObj = 0;
        room->back->u.bro.onTileCorners = 0;

        if (room->front->u.bro.button->savedPos[0] != -1)
        {
            room->front->u.bro.button->listPos[0] = room->front->u.bro.button->savedPos[0];
            room->front->u.bro.button->savedPos[0] = -1;
        }

        room->maySwitch = 1;
        room->resumesPairMove = 0;
        BRO_SET_NEXT_ACTIONS(room->back->u.bro.button, ACTIONS_NORMAL);
        room->back->u.bro.joined = 0;
        room->back->u.bro.busy = 0;
        room->back->airborne = 0;
        room->back->followsFloor = 1;

        bro_set_sprite(room->back, BRO_SPRITE_NORMAL(room->back));
        sprite_reset_scale(room->back->sprite);
        room->back->shadowOnGround = 0;
        room->back->spriteOfsY = 0;
        room->back->u.bro.onTileCorners = 0;

        if (room->together)
        {
            if (room->back->u.bro.button->savedPos[0] != -1)
            {
                room->back->u.bro.button->listPos[0] = room->back->u.bro.button->savedPos[0];
                room->back->u.bro.button->savedPos[0] = -1;
            }
        }
        else if (room->back->u.bro.button->savedPos[0] != -1)
        {
            room->back->u.bro.button->savedPosB[0] = room->back->u.bro.button->savedPos[0];
            room->back->u.bro.button->savedPos[0] = -1;
        }

        room->back->u.bro.mini = 0;
        room->back->u.bro.underground = 0;
        room->back->u.bro.waterFilled = 0;
        room->back->u.bro.inBarrel = 0;
        room->back->u.bro.onlyMeetsBoards = 0;

        if (room->together)
            bro_reset_speed(room, room->back);
        break;

    case PAIR_MOVE_WATER:
        if (mario->u.bro.exhausted)
            bro_end_exhausted(mario);

        obj_palettes_load(0, PALETTES_WATER, 0, 0, 0, &slots, 12);
        BRO_SET_NEXT_ACTIONS(mario->u.bro.button, ACTIONS_WATER);
        bro_set_speed(mario, FIXED(1) >> room->underwater);
        mario->u.bro.mini = 0;
        mario->u.bro.waterFilled = 1;
        bro_set_sprite(mario, BRO_SPRITE_MARIO_FULL);

        if (room->waterShots == 0)
            room->waterShots = 3;
        if (!room->together && room->leftBro == NO_BRO_LEFT)
            bros_join(room, 0);
        if (mario->u.bro.button->savedPos[0] == -1)
            mario->u.bro.button->savedPos[0] = mario->u.bro.button->listPos[0];

        mario->u.bro.button->listPos[0] = 0;
        BRO_SET_NEXT_ACTIONS(luigi->u.bro.button, ACTIONS_WATER);
        luigi->u.bro.underground = 0;
        luigi->u.bro.inBarrel = 0;
        luigi->u.bro.onlyMeetsBoards = 0;

        if (room->together)
            bro_set_speed(luigi, FIXED(1) >> room->underwater);
        break;

    case PAIR_MOVE_MINI:
        if (mario->u.bro.exhausted)
            bro_end_exhausted(mario);

        BRO_SET_NEXT_ACTIONS(mario->u.bro.button, ACTIONS_MINI);
        bro_set_speed(mario, FIXED(2) >> room->underwater);
        mario->u.bro.mini = 1;
        mario->u.bro.waterFilled = 0;
        bro_set_sprite(mario, BRO_SPRITE_MINI_MARIO);
        BRO_SET_NEXT_ACTIONS(luigi->u.bro.button, ACTIONS_MINI);
        luigi->u.bro.underground = 0;
        luigi->u.bro.inBarrel = 0;
        luigi->u.bro.onlyMeetsBoards = 0;

        if (room->together)
            bro_set_speed(luigi, FIXED(2) >> room->underwater);
        break;

    case PAIR_MOVE_UNDERGROUND:
        if (luigi->u.bro.exhausted)
            bro_end_exhausted(luigi);

        BRO_SET_NEXT_ACTIONS(luigi->u.bro.button, ACTIONS_UNDERGROUND);

        bro_set_speed(luigi, FIXED(1) >> room->underwater);
        bro_set_sprite(luigi, BRO_SPRITE_LUIGI_BURIED);
        luigi->u.bro.underground = 1;
        luigi->u.bro.inBarrel = 0;
        luigi->airborne = 1;
        luigi->passesHardFloor = 0;
        luigi->passesLedges = 0;
        luigi->u.bro.drawnBelowAll = 1;
        luigi->u.bro.onlyMeetsBoards = 0;
        BRO_SAVE_ACTION(room, luigi)
        luigi->u.bro.button->listPos[0] = 0;

        BRO_SET_NEXT_ACTIONS(mario->u.bro.button, ACTIONS_UNDERGROUND);
        mario->u.bro.mini = 0;
        mario->u.bro.waterFilled = 0;

        if (room->together)
            bro_set_speed(mario, FIXED(1) >> room->underwater);
        break;

    case PAIR_MOVE_BARREL:
        if (luigi->u.bro.exhausted)
            bro_end_exhausted(luigi);

        BRO_SET_NEXT_ACTIONS(luigi->u.bro.button, ACTIONS_BARREL);

        bro_set_speed(luigi, FIXED(1) >> room->underwater);
        luigi->u.bro.underground = 0;
        luigi->u.bro.inBarrel = 1;
        luigi->u.bro.onlyMeetsBoards = 1;
        bro_set_sprite(luigi, BRO_SPRITE_LUIGI_BARREL);
        BRO_SAVE_ACTION(room, luigi)
        luigi->u.bro.button->listPos[0] = 0;

        BRO_SET_NEXT_ACTIONS(mario->u.bro.button, ACTIONS_BARREL);
        mario->u.bro.mini = 0;
        mario->u.bro.waterFilled = 0;

        if (room->together)
            bro_set_speed(mario, FIXED(1) >> room->underwater);
        break;
    }

    room->flying = 0;
    room->front->action = ACTION_STAND;
    room->front->state = OBJ_STATE_TURN_WALK;

    if (room->together || room->back->action > BRO_HAND_FLAME)
    {
        room->back->action = ACTION_STAND;
        room->back->state = OBJ_STATE_TURN_WALK;
    }

    sprite_delist(room->front->u.bro.attached);
    sprite_delist(room->back->u.bro.attached);
    bro_update_button(room, room->front, 0, 0);
    bro_update_button(room, room->back, room->together, 0);
    bros_line_up(room, 0);
}

#define FACES_SIDEWAYS(dir8) ((dir8) == DIR8_LEFT || (dir8) == DIR8_RIGHT)

/* How much the stairs slow the bro behind down, so that he keeps up with the one in front. */
void back_bro_update_slowdown(struct Room *room)
{
    u8 facing;

    facing = room->back->heading >> 5;

    if (room->front->u.bro.slowdown != 0)
    {
        if (room->front->slopeDir == SLOPE_RISES_BACK)
        {
            if (room->front->u.bro.slowdown == 1)
            {
                if (room->back->slopeDir == SLOPE_RISES_BACK)
                {
                    if (room->front->jumpFrame == -1)
                    {
                        if (FACES_SIDEWAYS(facing))
                            room->back->u.bro.slowdown = 0;
                        else
                            room->back->u.bro.slowdown = 1;
                    }
                    else if (FACES_SIDEWAYS(facing))
                    {
                        room->back->u.bro.slowdown = room->front->u.bro.slowdown;
                    }
                    else
                    {
                        room->back->u.bro.slowdown = room->front->u.bro.slowdown + 1;
                    }
                }
                else
                {
                    room->back->u.bro.slowdown = 0;
                }
            }
            else if (room->back->slopeDir == SLOPE_RISES_BACK)
            {
                if (FACES_SIDEWAYS(facing))
                    room->back->u.bro.slowdown = 1;
                else
                    room->back->u.bro.slowdown = 2;
            }
            else
            {
                room->back->u.bro.slowdown = 1;
            }
        }
        else
        {
            room->back->u.bro.slowdown = room->front->u.bro.slowdown;
        }
    }
    else if (room->back->slopeDir == SLOPE_RISES_BACK)
    {
        if (FACES_SIDEWAYS(facing))
            room->back->u.bro.slowdown = room->front->u.bro.slowdown;
        else
            room->back->u.bro.slowdown = room->front->u.bro.slowdown + 1;
    }
    else
    {
        room->back->u.bro.slowdown = 0;
    }
}

#define BRO_IS_NORMAL(who) \
    (!(who)->u.bro.mini && !(who)->u.bro.underground && !(who)->u.bro.waterFilled && !(who)->u.bro.inBarrel)

#define BRO_UPDATE_EXHAUSTED(who)                                                                  \
    if (BRO_IS_NORMAL(who) && (who)->action == ACTION_STAND && gParty->bros[(who)->index].hp <= 1) \
        bro_start_exhausted(who);                                                                  \
    else if ((who)->u.bro.exhausted)                                                               \
    bro_end_exhausted(who)

/* A bro with at most 1 HP bends over while he stands still. */
void bros_update_exhausted(struct Room *room)
{
    if (room->front->u.bro.joined ||
        (gSys.keyMask & (A_BUTTON | B_BUTTON | DPAD_ANY)) != (A_BUTTON | B_BUTTON | DPAD_ANY))
    {
        if (room->front->u.bro.exhausted)
            bro_end_exhausted(room->front);
        if (room->back->u.bro.exhausted)
            bro_end_exhausted(room->back);
    }
    else
    {
        BRO_UPDATE_EXHAUSTED(room->front);
        BRO_UPDATE_EXHAUSTED(room->back);
    }
}

/* The actions with a course of their own; bro_step_action does them. */
#define CASE_BRO_ACTIONS        \
    case BRO_HAMMER_SWING:      \
    case BRO_HAMMER_STOP_HIGH:  \
    case BRO_HAMMER_STOP_LOW:   \
    case BRO_HAMMER_HIT_HIGH:   \
    case BRO_HAMMER_HIT_LOW:    \
    case BRO_HAND_CHARGE:       \
    case BRO_HAND_THROW:        \
    case BRO_HAND_FLAME:        \
    case BRO_SPIT_ALL:          \
    case BRO_DIG_OUT:           \
    case BRO_DIG_OUT_JUMP:      \
    case BRO_BARREL_ENTER:      \
    case BRO_BARREL_ENTER_JUMP: \
    case BRO_BARREL_BREAK

#define WATER_FALL_SPEED         -FIXED(2)
#define BRO_MOVES_BY_ITSELF(who) ((who)->moveMode || (who)->jumpRuns)

/* Moves a bro who falls, swims or walks. In water he sinks slowly and does not rise above the surface. */
#define BRO_FALL_AND_SWIM(room, who)                                                \
    if ((who)->action == ACTION_FALL || (who)->action == BRO_SWIM)                  \
    {                                                                               \
        s32 slowest = (room)->underwater ? WATER_FALL_SPEED : 0;                    \
                                                                                    \
        if (slowest != 0 && (who)->speedZ < slowest)                                \
            (who)->speedZ = slowest;                                                \
    }                                                                               \
                                                                                    \
    bro_step_motion(who, (room)->entries);                                          \
    if ((who)->action == BRO_SWIM && !BRO_MOVES_BY_ITSELF(who))                     \
    {                                                                               \
        if ((who)->state == OBJ_STATE_TURN_PLAY && (who)->sprite->flags.animDone && \
            --(who)->u.bro.counter == 0)                                            \
        {                                                                           \
            (who)->state = OBJ_STATE_TURN_STILL;                                    \
        }                                                                           \
                                                                                    \
        if ((who)->posZ + (who)->zOffset > (who)->u.bro.maxZ)                       \
            (who)->zOffset = (who)->u.bro.maxZ - (who)->posZ;                       \
    }

/* Barrels, rocks and blocks are the last of the room's objects. */
#define FIRST_OBSTACLE(first)       \
    if (room->barrelStart != 0)     \
        first = room->barrelStart;  \
    else if (room->rockStart != 0)  \
        first = room->rockStart;    \
    else if (room->blockStart != 0) \
        first = room->blockStart;   \
    else                            \
        first = 0;

/* bro_check_exit with every truth value as a byte, as C++ passes a bool (struct/stack_arg.h) */
#define BRO_CHECK_EXIT_BOOLS \
    ((bool (*)(struct Room *, struct FieldObj *, BoolArg, BoolArg, BoolArg))bro_check_exit)

/* One frame of the bros while they do nothing together: buttons, walking, following and what they touch. */
void bros_step_walking(struct Room *room)
{
    s32 locked;
    s32 i;
    s32 first;
    s32 hit;
    u8 fell;
    s32 link;
    struct FieldObj **entries;

    if (GAME_FLAG(FLAG_ACTIONS_OFF))
    {
        room->front->u.bro.button->blockReasons |= BLOCK_ALL;
        room->back->u.bro.button->blockReasons |= BLOCK_ALL;
    }
    else
    {
        room->front->u.bro.button->blockReasons = 0;
        room->back->u.bro.button->blockReasons = 0;
    }

    locked = room->entering != 0;

    if (room->phase != ROOM_IDLE)
    {
        if (room->entering)
        {
            bros_step_entering(room);
            if (!room->front->u.bro.offMap)
                bro_settle_on_floor(room->front, room->entries, 0, room_above_water(room));
            if (room->together && !room->back->u.bro.offMap)
                bro_settle_on_floor(room->back, room->entries, 0, room_above_water(room));
            if (room->back->prev.zOffset < 0 && room->back->zOffset == 0)
                room->back->zOffset = room->front->zOffset;
        }

        for (i = 2, entries = room->entries; i < room->entryCount; i++)
            obj_ride_platform(room->entries[i], room->entries);

        room_step_contacts(room);
        room_step_entries(room);
        obj_ride_platform(entries[0], entries);
        obj_ride_platform(entries[1], entries);
    }

    if (room->underwater && !BRO_MOVES_BY_ITSELF(room->front) && !BRO_MOVES_BY_ITSELF(room->back))
    {
        if (room->front->action <= ACTION_WALK)
            room->front->u.bro.maxZ = room->front->posZ + PIXELS(30);
        if (room->back->action <= ACTION_WALK)
            room->back->u.bro.maxZ = room->back->posZ + PIXELS(30);

        if (room->front->action == BRO_SWIM && room->back->action == BRO_SWIM)
        {
            room->front->walkSpeed = FIXED(2);
            room->back->walkSpeed = FIXED(2);
        }
        else if (room->front->action <= ACTION_WALK || room->back->action <= ACTION_WALK)
        {
            room->front->walkSpeed = FIXED(1);
            room->back->walkSpeed = FIXED(1);
        }

        if (room->front->moveSpeed < room->front->walkSpeed)
        {
            room->front->moveSpeed += FIXED(0.0625);
            if (room->front->moveSpeed > room->front->walkSpeed)
                room->front->moveSpeed = room->front->walkSpeed;
        }
        else if (room->front->moveSpeed > room->front->walkSpeed)
        {
            room->front->moveSpeed -= 8;
            if (room->front->moveSpeed < room->front->walkSpeed)
                room->front->moveSpeed = room->front->walkSpeed;
        }

        room->back->moveSpeed = room->front->moveSpeed;
    }

    if ((room->phase >= ROOM_ENTER && room->phase <= ROOM_FILL_WATER) || room->phase == ROOM_BATTLE ||
        room->phase == ROOM_MENU || room->phase == ROOM_SAVE_MENU || room->phase == ROOM_MAP ||
        room->phase == ROOM_SHOP)
    {
        switch (room->front->action)
        {
        CASE_BRO_ACTIONS:
            bro_step_action(room, room->front);
            break;
        default:
            front_bro_steer(room, room->keys);
            BRO_FALL_AND_SWIM(room, room->front);
            break;
        }

        if (!room->entering)
            bro_step_collisions(room, room->front);
        if (room->front->u.bro.mini && room->front->action <= BRO_SWIM)
        {
            hit = room_find_bean_spot(room, room->front);
            if (hit != -1)
            {
                if (room->front->u.bro.attached->flags.hidden ||
                    room->front->u.bro.attached->spriteId != SPRITE_BEAN_SIGN)
                {
                    bro_attach_bean_sign(room->front);
                    rumble_start(0, 30, 0);
                }

                if (hit & BEAN_SPOT_NEAR)
                {
                    room->front->u.bro.attached->scaleX = FIXED(1) * 7 / 10;
                    room->front->u.bro.attached->scaleY = FIXED(1) * 7 / 10;
                }
                else
                {
                    room->front->u.bro.attached->scaleX = FIXED(1);
                    room->front->u.bro.attached->scaleY = FIXED(1);
                }
            }
            else
            {
                if (!room->front->u.bro.attached->flags.hidden &&
                    room->front->u.bro.attached->spriteId == SPRITE_BEAN_SIGN)
                {
                    sprite_delist(room->front->u.bro.attached);
                    rumble_brake();
                }
            }
        }

        room_mark_link(room, room->front);
        if (!room->entering)
        {
            if (!locked)
                bros_extend_trail(room);
            if (!room->entering && room->front->u.bro.canTurn && room->front->jumpFrame == -1 &&
                !room->front->moveMode)
            {
                bro_update_slowdown(room->front);
            }
        }

        if (room->together)
        {
            if (!(room->back->kindSaved0 || room->back->kindSaved1))
            {
                room->back->animSpeed = room->back->sprite->animSpeed =
                    (room->back->action == ACTION_WALK) ? (room->back->moveSpeed / 32) : room->animSpeed;
            }
        }

        switch (room->back->action)
        {
        CASE_BRO_ACTIONS:
            bro_step_action(room, room->back);
            break;
        default:
            back_bro_follow_trail(room);
            BRO_FALL_AND_SWIM(room, room->back);
            break;
        }

        if (!room->together)
        {
            bro_step_collisions(room, room->back);
            if (!room->entering && room->back->u.bro.canTurn)
                bro_update_slowdown(room->back);

            bro_check_dig_out(room, room->front);
            bro_check_dig_out(room, room->back);
        }
        else if (!room->entering)
        {
            if (room->back->solidToBros || room->back->stoppedByBros)
                OBJ_CALL(room->back, resolveContacts, &room->entries[room->leader], 1, 0);
            if (room->pairMove == PAIR_MOVE_UNDERGROUND && room->charStart != 0)
                OBJ_CALL(room->back, resolveContacts, &room->entries[room->charStart], room->charCount, 0);
            if (room->boardStart != 0)
                OBJ_CALL(room->back, resolveContacts, &room->entries[room->boardStart], room->boardCount, 0);

            FIRST_OBSTACLE(first)
            if (first > 0)
                OBJ_CALL(room->back, resolveContacts, &room->entries[first], room->entryCount - first, 0);
            if (room->back->jumpRuns && room->back->jumpFrame == -1)
            {
                obj_end_jump(room->back);
                room->back->moveSpeed = room->front->moveSpeed;
            }

            OBJ_CALL(room->back, stopAtTiles);
            fell = bros_limit_distance(room);

            bro_settle_on_floor(room->back, room->entries, 0, 0);
            if (!room->front->slopeDir && !room->back->slopeDir &&
                (room->front->prev.slopeDir == SLOPE_RISES_BACK ||
                 room->back->prev.slopeDir == SLOPE_RISES_BACK))
            {
                room->back->posX = room->back->prev.posX;
                room->back->posY = room->back->prev.posY;
                bros_line_up(room, 0);
            }

            back_bro_update_slowdown(room);
            if (fell)
                room->back->zOffset = 0;
            if (room->catchUp && ((room->back->prev.zOffset == 0 && room->back->zOffset > 0 &&
                                   room->back->posZ + room->back->zOffset <= room->back->prev.posZ) ||
                                  room->front->posZ == room->back->posZ))
            {
                room->catchUp = 0;
            }

            if (room->together && !room->front->u.bro.queueing && room->back->jumpFrame == -1 &&
                room->front->posZ + room->front->zOffset < room->back->posZ + room->back->zOffset &&
                obj_compare_depth(room->front, room->back))
            {
                room->catchUp = 1;
            }

            bro_check_dig_out(room, room->front);
        }

        if (!(room->suspended || room->noContacts))
        {
            bro_update_contacts(room, room->front, room->changingPlaces != 0);
            bro_update_contacts(room, room->back, room->changingPlaces != 0);
        }

        if (room->phase == ROOM_PLAY && (room->joinsOnTouch && !room->together) &&
            room->pairMove != PAIR_MOVE_UNDERGROUND && !bro_in_mini_passage(room->back) &&
            (room->front->zOffset == 0 || room->front->standingOn != -1) &&
            (room->back->zOffset == 0 || room->back->standingOn != -1) &&
            (room->front->posZ + room->front->zOffset == room->back->posZ + room->back->zOffset ||
             (room->front->layers & room->back->layers) != 0))
        {
            link = room->front->u.bro.contactIndex;
            if (link == (room->leader ^ 1) && room->front->u.bro.prevContactIndex == link &&
                room->front->u.bro.contactTool == -1)
            {
                bro_restore_action_set(room->front);
                room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet;

                if (room->front->u.bro.button->savedPosB[0] != -1)
                {
                    room->front->u.bro.button->listPos[0] = room->front->u.bro.button->savedPosB[0];
                    room->front->u.bro.button->savedPosB[0] = -1;
                }

                if (room->back->u.bro.button->savedPosB[0] != -1)
                {
                    room->back->u.bro.button->listPos[0] = room->back->u.bro.button->savedPosB[0];
                    room->back->u.bro.button->savedPosB[0] = -1;
                }

                bros_stop(room, 1, 1);
                bros_join(room, 0);
            }
        }

        if (!room->changingPlaces &&
            BRO_CHECK_EXIT_BOOLS(room, room->front, true, (bool)!room->underwater, false))
        {
            room->front->speedX = room->front->speedY = 0;
            room->back->speedX = room->back->speedY = 0;
        }
    }
    else
    {
        room_step_entries(room);
        bro_restore_action_set(room->front);
        bro_restore_action_set(room->back);
    }

    if (room->front->action <= BRO_SWIM)
        bro_update_action(room->front, room->underwater != 0);
    if (room->back->action <= BRO_SWIM)
        bro_update_action(room->back, room->underwater != 0);
    if (room->underwater && room->together && !BRO_MOVES_BY_ITSELF(room->front) &&
        !BRO_MOVES_BY_ITSELF(room->back) && room->front->action <= ACTION_WALK &&
        room->back->action <= ACTION_WALK &&
        (room->front->prev.action == BRO_SWIM || room->back->prev.action == BRO_SWIM))
    {
        bros_line_up(room, 0);
    }
}

/* Stops the bro at the objects and tiles of the room and puts him on the floor. */
void bro_step_collisions(struct Room *room, struct FieldObj *bro)
{
    s32 first;

    if (bro->u.bro.underground)
    {
        if (bro->u.bro.partner != NULL)
            OBJ_CALL(bro, resolveContacts, &bro->u.bro.partner, 1, 0);

        OBJ_CALL(bro, resolveContacts, room->entries, room->entryCount, 1);
    }
    else
    {
        if (!room->changingPlaces && room->charStart != 0)
            OBJ_CALL(bro, resolveContacts, &room->entries[room->charStart], room->charCount, 0);
        if (room->boardStart != 0)
            OBJ_CALL(bro, resolveContacts, &room->entries[room->boardStart], room->boardCount, 0);

        if (room->enemyStart != 0 && bro->index == 1 && room->pairMove == PAIR_MOVE_BARREL)
            first = room->enemyStart;
        else
            FIRST_OBSTACLE(first)

        if (first > 0)
            OBJ_CALL(bro, resolveContacts, &room->entries[first], room->entryCount - first, 0);
    }

    obj_check_move_end(bro);
    OBJ_CALL(bro, stopAtTiles);
    bro_slip_around_corner(bro);
    bro_settle_on_floor(bro, room->entries, 0, 0);
}
