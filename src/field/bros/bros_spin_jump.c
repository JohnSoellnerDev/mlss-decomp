/* The spin jump: Luigi jumps over to Mario and whirls him around, over gaps, onto a peg or into a
 * whirlwind. */

#include "global.h"
#include "field/bros/bro_class.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bros.h"
#include "field/bros/bros_pair_move.h"
#include "field/bros/bros_spin_jump.h"
#include "field/bros/bros_walk.h"
#include "field/obj.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/room_update.h"
#include "math/motion.h"
#include "struct/bro_action.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/vtable.h"
#include "system/sound.h"

/* The object the bro touches */
static inline struct FieldObj *bro_touched_obj(struct Room *room, struct FieldObj *bro)
{
    return room->entries[bro->u.bro.contactIndex];
}

/* Spin jump: Luigi jumps over to Mario and whirls him around. */
void bros_start_spin_jump(struct Room *room)
{
    s32 maxHeight;
    s32 jumpHeight;

    bros_stop(room, 1, 1);
    bros_update_buttons(room, 1);
    room->orderSwitched = 0;
    BACK_BRO_NOTE_RETURN(room);
    BROS_SET_BUTTONS(room, ACTIONS_SPIN_JUMP);
    BROS_SET_ACTION(room, BRO_SPIN_ON_UP);
    BROS_ENGAGE(room);
    room->spinPad = 0;
    room->savedDir = room->front->dir;

    /* 36 pixels higher than the other stands */
    maxHeight = 36;

    if (OBJ_Z(room->front) > OBJ_Z(room->back))
    {
        if (room->front->layers & room->back->layers)
            maxHeight = room->front->posZ - room->back->posZ + 36;
    }

    jumpHeight = TO_PIXELS((OBJ_Z(room->front)) - (OBJ_Z(room->back))) + 36;
    if (jumpHeight > maxHeight)
        jumpHeight = maxHeight;

    BACK_BRO_JUMP_ONTO_FRONT(room, jumpHeight, 8);
    room->inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

/* While the bros spin low enough over the peg they touch they go on turning on it. */
void bros_spin_onto_peg(struct Room *room)
{
    struct FieldObj *peg;
    s32 brosZ;
    s32 pegZ;

    if (room->front->action != BRO_SPIN_FLY && room->front->action != BRO_SPIN_FROM_PEG)
        return;

    brosZ = TO_PIXELS(OBJ_Z(room->front));

    peg = bro_touched_obj(room, room->front);
    pegZ = OBJ_Z(peg);
    if (pegZ < 0)
        pegZ += ONE_PIXEL - 1;
    pegZ >>= 8;

    if (brosZ + 8 < pegZ)
        return;
    if (brosZ - 8 > pegZ)
        return;

    BROS_SET_ACTION(room, BRO_SPIN_TO_PEG);
    room->back->u.bro.busy = room->front->u.bro.busy = 1;
    peg = bro_touched_obj(room, room->front);
    obj_start_straight_move(room->front, MOVE_BY_SPEED, 0, TO_PIXELS(peg->posX), TO_PIXELS(peg->posY),
                            TO_PIXELS(OBJ_Z(room->front)), 0);
    room->iconsForce = ICONS_STAY;
    room->front->stoppedByObjs = 1;
    room->front->autoPriority = 0;

    /* the peg is drawn between the two */
    {
        struct Sprite *sprite = room->front->sprite;

        sprite->priority.prio0 = sprite->priority.prio1 =
            bro_touched_obj(room, room->front)->sprite->priority.prio1;
    }

    room->back->autoPriority = 0;

    {
        struct Sprite *sprite = room->back->sprite;

        sprite->priority.prio0 = sprite->priority.prio1 =
            bro_touched_obj(room, room->front)->sprite->priority.prio0;
    }

    sound_stop_song(SOUND_SPIN);
    play_sound(SOUND_PEG, -1);
}

/* A whirlwind takes the spinning bros up; it carries them 96 pixels high. */
void bros_spin_into_whirl(struct Room *room)
{
    struct FieldObj *whirlwind;

    if ((room->front->action < BRO_SPIN_READY || room->front->action > BRO_SPIN_FALL) &&
        room->front->action != BRO_SPIN_WHIRL_GLIDE)
    {
        return;
    }

    whirlwind = room->entries[room->front->u.bro.contactIndex];
    room->spinEntry = room->front->u.bro.contactIndex;
    room->spinZ = OBJ_Z(whirlwind) + PIXELS(96);
    BROS_SET_ACTION(room, BRO_SPIN_TO_WHIRL);
    room->back->u.bro.busy = room->front->u.bro.busy = 1;
    obj_start_straight_move(room->front, MOVE_BY_SPEED, 0, TO_PIXELS(whirlwind->posX),
                            TO_PIXELS(whirlwind->posY), TO_PIXELS(OBJ_Z(room->front)), 0);

    room->iconsForce = ICONS_STAY;
    room->spinTimer = 2;
    room->front->stoppedByObjs = 1;
    room->front->autoPriority = 0;
    room->front->sprite->priority.prio0 = room->front->sprite->priority.prio1 =
        whirlwind->sprite->priority.prio1;

    room->back->autoPriority = 0;
    room->back->sprite->priority.prio0 = room->back->sprite->priority.prio1 =
        whirlwind->sprite->priority.prio1;

    /* the whirlwind is drawn behind them */
    whirlwind->sprite->priority.prio0 = whirlwind->sprite->priority.prio1 - 1;
    whirlwind->autoPriority = 0;
    room->front->followsFloor = 0;
    room->back->state = room->front->state = OBJ_STATE_WALK;
}

/* One frame of the spin jump, also on a peg and in a whirlwind. */
void bros_step_spin_jump(struct Room *room)
{
    u32 pad;

    switch (room->back->action)
    {
    case BRO_SPIN_ON_UP:
    case BRO_SPIN_ON_DOWN:
    case BRO_SPIN_BLOCKED_UP:
    case BRO_SPIN_BLOCKED_DOWN:
    case BRO_SPIN_OFF_UP:
    case BRO_SPIN_OFF_DOWN:
        back_bro_step_jump(room);
        break;

    case BRO_SPIN_READY:
    {
        u8 heading; /* the pad says where they will fly */

        pad = (room->keys->held & DPAD_ANY) >> 4;
        heading = gDpadHeadingTable[pad];
        if (heading == NO_HEADING)
            break;

        room->front->heading = heading;
        room->savedDir = heading >> 5;
        break;
    }

    case BRO_SPIN_LIFT:
        room->front->zOffset += PIXELS(2);
        break;

    case BRO_SPIN_FLY:
        room->flightTime--;
        front_bro_steer(room, room->keys);
        bro_step_motion(room->front, room->entries);
        if (room->front->speedX != 0 || room->front->speedY != 0)
            room->savedDir = room->front->heading >> 5;
        break;

    case BRO_SPIN_FALL:
        obj_step_jump(room->front);
        break;

    case BRO_SPIN_TO_PEG:
        obj_step_move(room->front, room->entries);
        break;

    case BRO_SPIN_FROM_PEG:
        room->flightTime--;

    case BRO_SPIN_ON_PEG:
        pad = (room->keys->held & DPAD_ANY) >> 4;
        if (gTileCodeOffsets[pad * 2] || gTileCodeOffsets[pad * 2 + 1])
        {
            room->spinPad = pad;
            room->back->u.bro.busy = room->front->u.bro.busy = 0;
        }

        if (room->back->action == BRO_SPIN_FROM_PEG)
        {
            room->front->speedX = room->front->moveSpeed * gTileCodeOffsets[room->spinPad * 2] / 256;
            room->front->speedY = room->front->moveSpeed * gTileCodeOffsets[room->spinPad * 2 + 1] / 256;
            bro_step_motion(room->front, room->entries);
        }
        break;

    case BRO_SPIN_TO_WHIRL:
        obj_step_move(room->front, room->entries);
        break;

    case BRO_SPIN_WHIRL_GLIDE:
        front_bro_steer(room, room->keys);
        bro_step_motion(room->front, room->entries);
        if (room->front->speedX != 0 || room->front->speedY != 0)
            room->savedDir = room->front->heading >> 5;
        break;
    }

    bro_resolve_room_contacts(room, room->front);
    obj_check_move_end(room->front);

    OBJ_CALL(room->front, stopAtTiles);
    if (room->front->action != BRO_SPIN_LIFT)
        bro_settle_on_floor(room->front, room->entries, 0, 0);

    if ((room->back->action >= BRO_SPIN_READY && room->back->action <= BRO_SPIN_FALL) ||
        (room->back->action >= BRO_SPIN_TO_PEG && room->back->action <= BRO_SPIN_FROM_PEG) ||
        (room->back->action >= BRO_SPIN_TO_WHIRL && room->back->action <= BRO_SPIN_WHIRL_GLIDE))
    {
        /* they whirl around: every two frames another direction, on the peg every frame */
        if (room->back->action > BRO_SPIN_READY && --room->spinTimer == 0)
        {
            room->front->dir++;

            if (room->back->action > BRO_SPIN_FROM_PEG)
            {
                room->spinTimer = 2;
            }
            else
            {
                room->spinTimer = room->front->action > BRO_SPIN_TO_PEG ? 1 : 2;
                room->spinTimer <<= room->underwater;
            }
        }

        room->back->onUpperFloor = room->front->onUpperFloor;
        room->back->heading = room->front->heading;
        room->back->dir = room->front->dir;
        BACK_BRO_RIDE(room, PIXELS(32));
    }
    else
    {
        BRO_SETTLE_IN_ROOM(room, room->back);
    }

    switch (room->back->action)
    {
    case BRO_SPIN_ON_UP:
        BACK_BRO_CHECK_JUMP_ONTO(room, BRO_SPIN_ON_DOWN, BRO_SPIN_BLOCKED_UP, BRO_SPIN_BLOCKED_DOWN);
        break;

    case BRO_SPIN_ON_DOWN:
        if (obj_move_running(room->back))
            break;

        room->back->shadowKind = SHADOW_NONE;
        BROS_SET_ACTION(room, BRO_SPIN_READY);
        break;

    case BRO_SPIN_READY:
        if (room->fastMoves || room_test_keys(room, KEYS_FRONT_BUTTON))
        {
            BACK_BRO_JUMP_BACK(room, 4, 8);

            room->back->shadowKind = SHADOW_SMALL;
            room->back->state = OBJ_STATE_WALK;
            room->front->heading = DIR8_HEADING(room->front->dir);
            room->front->state = OBJ_STATE_TURN_WALK;
            room->back->linkIndex = room->front->linkIndex;
            BROS_SET_ACTION(room, BRO_SPIN_OFF_UP);
            play_sound(SOUND_BRO_JUMP, -1);
        }
        else if (room_test_keys(room, KEYS_BACK_BUTTON))
        {
            room->spinTimer = 2 << room->underwater;
            room->spinZ = OBJ_Z(room->front) + PIXELS(12);
            room->front->followsFloor = 0;
            room->back->u.bro.canTurn = room->front->u.bro.canTurn = 0;
            room->back->u.bro.slowdown = room->front->u.bro.slowdown = 0;
            room->back->state = room->front->state = OBJ_STATE_WALK;
            BROS_SET_ACTION(room, BRO_SPIN_LIFT);
            play_sound(SOUND_SPIN, -1);
        }
        break;

    case BRO_SPIN_LIFT:
        if (OBJ_Z(room->front) < room->spinZ)
            break;

        room->front->zOffset = room->spinZ - room->front->posZ;
        room->flightTime = 48 << ROOM_UNDERWATER_U32(room);
        room->back->u.bro.busy = room->front->u.bro.busy = 0;
        room->front->jumpStartZ = room->front->posZ;
        room->front->jumpStartOffset = room->front->zOffset;
        room->front->moveSpeed = PIXELS(2) >> ROOM_UNDERWATER_U32(room);
        BROS_JOIN_BOXES(room);
        BROS_SET_ACTION(room, BRO_SPIN_FLY);
        break;

    case BRO_SPIN_FROM_PEG:
        if (room->front->u.bro.contactIndex == -1)
        {
            room->back->autoPriority = 1;
            room->front->autoPriority = 1;
        }

    case BRO_SPIN_FLY:
        if (!room->fastMoves && room->flightTime != 0)
            break;

        room->front->followsFloor = 1;
        room->front->moveSpeed = room->walkSpeed;
        room->back->u.bro.busy = room->front->u.bro.busy = 1;
        BROS_SET_ACTION(room, BRO_SPIN_FALL);
        break;

    case BRO_SPIN_FALL:
    case BRO_SPIN_WHIRL_GLIDE:
    {
        s32 x;
        s32 y;
        s32 dy;
        u32 dir;

        if (room->front->jumpFrame != -1)
            break;
        if (room->front->standingOn != -1 && room->entries[room->front->standingOn]->type == FIELD_OBJ_ENEMY)
            break;

        room->back->dir = room->front->dir = room->savedDir;

        room->back->heading = room->front->heading = DIR8_HEADING(room->savedDir);

        bro_update_slowdown(room->front); /* the one behind jumps down behind the other */
        x = TO_PIXELS(room->back->posX) + gDirVectors[(dir = room->back->dir, dir ^= 4) * 2] / 16;
        dy = gDirVectors[dir * 2 + 1];
        y = TO_PIXELS(room->back->posY) + (room->front->u.bro.slowdown ? dy / 32 : dy / 16);

        obj_jump_to_height(room->back, 4, BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
        obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, x, y, 0, JUMP_FRAMES(room, 8));
        room->back->shadowKind = SHADOW_SMALL;
        room->back->u.bro.canTurn = room->front->u.bro.canTurn = 1;
        room->back->speedX = room->back->speedY = 0;
        room->front->speedX = room->front->speedY = 0;
        BROS_PART_BOXES(room);

        room->front->heading = DIR8_HEADING(room->front->dir);
        room->front->state = OBJ_STATE_TURN_WALK;
        room->back->linkIndex = room->front->linkIndex;
        BROS_SET_ACTION(room, BRO_SPIN_OFF_UP);
        play_sound(SOUND_BRO_JUMP, -1);
        break;
    }

    case BRO_SPIN_BLOCKED_UP:
        BACK_BRO_FALL_BACK(room);

    case BRO_SPIN_OFF_UP:
        if (room->back->speedZ < 0)
        {
            BROS_NEXT_ACTION(room->back, room->front);
        }

    case BRO_SPIN_BLOCKED_DOWN:
    case BRO_SPIN_OFF_DOWN:
    {
        u8 cameDown;

        if (!room->orderSwitched && obj_compare_depth(room->back, room->front))
        {
            BACK_BRO_UNDO_STEP_AT_HEIGHT(room);
            obj_end_move(room->back);
            room->back->linkIndex = room->back->u.bro.prevLinkIndex;
            room->orderSwitched = 1;
        }

        if (room->back->jumpFrame != -1)
            break;

        cameDown = room->back->action == BRO_SPIN_OFF_DOWN;
        BROS_SET_BUTTONS(room, ACTIONS_NORMAL);
        BROS_LAND(room);

        if (cameDown)
            bros_line_up(room, 0);
        break;
    }

    case BRO_SPIN_TO_PEG:
        if (obj_move_running(room->front))
            break;

        BROS_SET_ACTION(room, BRO_SPIN_ON_PEG);
        room->flightTime = 20;
        room->spinTimer = 1;
        break;

    case BRO_SPIN_ON_PEG:
        if (!(gSys.keys[0].pressed & DPAD_ANY))
            break;

        BROS_SET_ACTION(room, BRO_SPIN_FROM_PEG);
        room->front->moveSpeed = PIXELS(3) >> room->underwater;
        room->flightTime = 64;
        sound_stop_song(SOUND_PEG);
        play_sound(SOUND_SPIN, -1);
        break;

    case BRO_SPIN_TO_WHIRL:
        if (obj_move_running(room->front))
            break;

        BROS_SET_ACTION(room, BRO_SPIN_WHIRL_UP);
        room->timer = 8;
        room->whirlSpeed = FIXED(0.5);
        break;

    case BRO_SPIN_WHIRL_UP:
        /* the whirlwind lifts them, twice as fast every 8 frames */
        room->front->zOffset += room->whirlSpeed;

        if (OBJ_Z(room->front) >= room->spinZ)
        {
            BROS_SET_ACTION(room, BRO_SPIN_WHIRL_GLIDE);
            room->front->followsFloor = 1;
            room->entries[room->spinEntry]->autoPriority = 1;
            room->entries[room->spinEntry]->updateLevels = 1;
            room->back->autoPriority = 1;
            room->front->autoPriority = 1;

            obj_jump_at_speed(room->front, 282, 10, -1);
            room->back->u.bro.busy = room->front->u.bro.busy = 0;
            break;
        }

        if (room->whirlSpeed >= 512)
            break;
        if (--room->timer != 0)
            break;

        switch (room->whirlSpeed)
        {
        case FIXED(0.5):
            room->whirlSpeed = FIXED(1);
            break;
        case FIXED(1):
            room->whirlSpeed = FIXED(2);
            break;
        }

        room->timer = 8;
        break;
    }
}
