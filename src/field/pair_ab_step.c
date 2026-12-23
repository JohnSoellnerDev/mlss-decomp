/* Mini Mario: Luigi shrinks him with the hammer, he grows again, and Luigi jumps on him. */

#include "global.h"
#include "field/bros.h"
#include "struct/room.h"
#include "struct/vtable.h"
#include "field/pair_ab_step.h"
#include "field/pair_state_4d_64.h"
#include "field/pair_steps.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "scene/entity_update.h"
#include "system/agb_main.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"
#include "scene/scene_obj_state.h"
#include "struct/party.h"
#include "globals.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "struct/bro_button.h"
#include "struct/bro_sprite.h"

extern u16 gShrinkHammerHeights[];
extern u16 gGrowHammerHeights[];
extern s8 gGrowHeights[];
extern s8 gGrowWidths[];

/* how wide Mario gets, frame by frame */
#define ZOOM_STEPS (gGrowWidths + 1)

/* Luigi shrinks Mario with the hammer, or a mini Mario grows again. */
void bros_start_resize(struct Room *room)
{
    struct FieldObj *other;
    struct FieldObj *mover;

    if (room->front->index == 0)
    {
        other = room->front;
        mover = room->back;
        bros_halt(room);
    }
    else
    {
        other = room->back;
        mover = room->front;
    }
    if (room->pairMove == PAIR_MOVE_MINI)
    {
        mover->action = other->action = BRO_GROW_SWING;
        if (!other->u.bro.attached->flags.bits.hidden && other->u.bro.attached->spriteId == 0x54)
            sprite_delist(other->u.bro.attached);
        room->soundTimer = !room->underwater ? 0x1E : 0x14;
    }
    else
    {
        mover->action = other->action = BRO_SHRINK_SWING;
        room->soundTimer = !room->underwater ? 0xA : 0x14;
    }
    mover->u.bro.button->actionSet = other->u.bro.button->actionSet = ACTIONS_MINI;
    mover->u.bro.busy = other->u.bro.busy = 1;
    mover->u.bro.joined = other->u.bro.joined = 1;
    mover->airborne = 1;
    mover->u.bro.onTileCorners = 1;
    mover->shadowOnGround = 1;
    room->maySwitch = 0;
    room->inAction = 1;
    mover->state = OBJ_STATE_PLAY;
    if (room->front->index == 1)
        mover->dir += 4;
    bro_set_sprite(mover, BRO_SPRITE_LUIGI_HAMMER);
    obj_jump_to_height(mover, 16, BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
    mover->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    mover->sprite->animSpeed = room->animSpeed << room->fastMoves;
    room->pairMove = PAIR_MOVE_MINI;
    play_sound(SOUND_HAMMER_SWING, -1);
}

/* Luigi jumps to mini Mario to pick him up. */
void bros_start_mini_jump(struct Room *room)
{
    s32 limit;
    s32 aTop;
    s32 bTop;
    s32 height;

    bros_halt(room);
    room->orderSwitched = 0;
    room->returnX = TO_PIXELS(room->back->posX);
    room->returnY = TO_PIXELS(room->back->posY);
    BRO_SNAP_TO_PIXEL(room->back);
    room->back->prev.posX = room->back->posX;
    room->back->prev.posY = room->back->posY;
    if (room->back->posX >= room->front->posX - 0x400 && room->back->posX <= room->front->posX + 0x400 &&
        room->back->posY >= room->front->posY - 0x400 && room->back->posY <= room->front->posY + 0x400)
    {
        room->back->posX = room->front->posX;
        room->back->posY = room->front->posY;
    }
    room->back->action = room->front->action = BRO_MINI_JUMP;
    BROS_ENGAGE(room);
    limit = 0x30;
    aTop = room->front->posZ + room->front->zOffset;
    bTop = room->back->posZ + room->back->zOffset;
    if (aTop > bTop && (room->front->layers & room->back->layers) != 0)
        limit = aTop - bTop + 0x30;
    height =
        TO_PIXELS((room->front->posZ + room->front->zOffset) - (room->back->posZ + room->back->zOffset)) +
        0x30;
    if (height > limit)
        height = limit;
    obj_jump_to_height(room->back, height, room->underwater ? 0x35 : 0x6B, room->walkSpeed);
    obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, TO_PIXELS(room->front->posX),
                            TO_PIXELS(room->front->posY), 0, room->underwater ? 16 : 10);
    room->inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

/* One frame of shrinking, growing and the jump to mini Mario. */
void bros_step_mini(struct Room *room)
{
    if (room->back->action > BRO_MINI_HAND_BACK)
    {
        switch (room->back->action)
        {
        case BRO_MINI_JUMP:
        case BRO_MINI_JUMP_BLOCKED_UP:
        case BRO_MINI_JUMP_BLOCKED_DOWN:
        case BRO_MINI_JUMP_OFF_UP:
        case BRO_MINI_JUMP_OFF_DOWN:
            obj_step_jump(room->back);
            obj_step_move(room->back, room->entries);
            obj_step_jump(room->front);
            if (room->fastMoves)
            {
                obj_step_jump(room->back);
                obj_step_move(room->back, room->entries);
                obj_step_jump(room->front);
            }
            break;
        }

        {
            BRO_SETTLE_IN_ROOM(room, room->front);
        }

        {
            obj_check_move_end(room->back);
            bro_resolve_room_contacts(room, room->back);
            OBJ_CALL(room->back, stopAtTiles);
            bro_settle_on_floor(room->back, room->entries, 0, 0);

            switch (room->back->action)
            {
            case BRO_MINI_JUMP:
                if (room->back->speedZ < 0 && HIT_ABOVE(room->back))
                {
                    u16 frames;

                    room->back->action = room->front->action = BRO_MINI_JUMP_BLOCKED_DOWN;
                    frames = room->back->moveTime;
                    obj_end_move(room->back);
                    obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, room->returnX, room->returnY, 0,
                                            frames);
                    bro_set_sprite(room->back, BRO_SPRITE_LUIGI);
                    room->back->state = OBJ_STATE_WALK;
                }
                if (room->back->action != BRO_MINI_JUMP_BLOCKED_DOWN &&
                    (room->back->objSides || room->back->tileSides))
                {
                    room->back->action = room->front->action = BRO_MINI_JUMP_BLOCKED_UP;
                    obj_end_move(room->back);
                    bro_set_sprite(room->back, BRO_SPRITE_LUIGI);
                }
                if (!room->fastMoves)
                {
                    s32 idx = room->front->jumpFrame;

                    if (idx == -1 && room_test_keys(room, KEYS_FRONT_BUTTON))
                    {
                        obj_jump_to_height(room->front, 0x20, 0x75, room->walkSpeed);
                        play_sound(SOUND_MINI_JUMP, idx);
                    }
                }

                if (room->back->action != BRO_MINI_JUMP)
                    break;
                if (room->front->jumpFrame != -1 && room->back->jumpFrame != -1 &&
                    room->back->posZ + room->back->zOffset <= room->front->posZ + room->front->zOffset)
                {
                    s32 height = 0x40 - TO_PIXELS(room->back->zOffset - room->front->jumpStartOffset);

                    room->back->dir = room->front->dir;
                    room->back->heading = room->front->heading;
                    bro_set_sprite(room->back, BRO_SPRITE_LUIGI_BOUNCE);
                    obj_jump_to_height(room->back, height, room->underwater ? 0x30 : 0x61, room->walkSpeed);
                    room->front->speedZ = 0;
                    if (gParty->bros[1].hp > 1)
                    {
                        if (gParty->coins < 0x270F)
                            gParty->coins++;
                        gParty->bros[1].hp--;
                        room_show_popup_above(room, room->front, 1, (u8)1, 0, (u8)0);
                        play_sound(0x2C, -1);
                    }
                    else
                    {
                        play_sound(0x104, -1);
                    }
                }

                OBJ_CALL(room->front, syncFacing, 1);
                if (room->front->jumpFrame != -1)
                    break;
                if (room->back->speedZ >= 0)
                    break;
                if (room->back->posZ + room->back->zOffset >
                    room->front->posZ + room->front->zOffset + room->front->boxHeight)
                    break;
                bro_set_sprite(room->back, BRO_SPRITE_LUIGI);
                room->back->zOffset =
                    room->front->posZ + room->front->zOffset + room->front->boxHeight - room->back->posZ;
                room->back->u.bro.busy = room->front->u.bro.busy = 1;
                room->back->action = room->front->action = BRO_MINI_JUMP_LAND;
                break;
            case BRO_MINI_JUMP_LAND:

                obj_jump_to_height(room->back, 4, BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
                obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, room->returnX, room->returnY, 0,
                                        room->underwater ? 16 : 10);

                room->back->shadowKind = 1;
                room->back->state = OBJ_STATE_WALK;
                room->back->action = room->front->action = BRO_MINI_JUMP_OFF_UP;
                break;
            case BRO_MINI_JUMP_BLOCKED_UP:
            case BRO_MINI_JUMP_OFF_UP:

                if (room->back->speedZ < 0)
                {
                    room->back->action++;
                    room->front->action++;
                }
            case BRO_MINI_JUMP_BLOCKED_DOWN:
            case BRO_MINI_JUMP_OFF_DOWN:
                if (!room->orderSwitched && obj_compare_depth(room->back, room->front) != 0)
                {
                    BACK_BRO_UNDO_STEP(room);
                    obj_end_move(room->back);
                    room->orderSwitched = 1;
                }
                if (room->back->zOffset > 0 && room->back->prev.standingOn == -1)
                    break;
                room->back->action = room->front->action = ACTION_STAND;
                room->back->u.bro.joined = room->front->u.bro.joined = 0;
                room->back->u.bro.busy = room->front->u.bro.busy = 0;
                room->back->state = OBJ_STATE_TURN_WALK;
                obj_end_move(room->back);

                room->back->heading = DIR8_HEADING(room->back->dir);
                bros_line_up(room, 0);
                room->inAction = 0;
                if (room->fastMoves)
                    bros_start_resize(room);
                break;
            }
        }
    }
    else
    {
        struct FieldObj *partner;
        struct FieldObj *mover;
        s16 state;

        if (room->front->index == 0)
        {
            partner = room->front;
            mover = room->back;
        }
        else
        {
            partner = room->back;
            mover = room->front;
        }
        bro_resolve_room_contacts(room, partner);
        state = mover->action;
        if (state == BRO_GROW_STRETCH)
        {
            mover->zOffset += 0x400 << room->fastMoves;
        }
        else if (state == BRO_SHRINK_SWING || state == BRO_GROW_SWING ||
                 (state == BRO_GROW_SETTLE && !mover->state))
        {
            obj_step_jump(mover);
            if (room->fastMoves)
                obj_step_jump(mover);
            if (!room->noCombos && mover->posZ + mover->zOffset < partner->posZ + partner->zOffset)
                mover->zOffset = partner->posZ + partner->zOffset - mover->posZ;
        }
        bro_resolve_room_contacts(room, mover);

        switch (room->back->action)
        {
        case BRO_SHRINK_SWING:
        {
            struct FieldObj *back = room->back;
            s8 *link = &back->linkIndex;

            if (*link == -1)
                *link = back->u.bro.prevLinkIndex;
            if (room->back->sprite->frameTime == room->animSpeed)
                room->front->sprite->scaleY = gShrinkHammerHeights[room->back->sprite->frame];
            if (room->front->sprite->scaleY <= 0xFF)
                room->front->spriteOfsY = 0xFF;
            if (!room->back->sprite->flags.bits.animDone)
                break;
            room->timer = 0x14;
            sprite_set_anim(room->back->sprite, room->back->sprite->anim + 5, 0, NULL, 0);
            room->back->action = room->front->action = BRO_SHRINK_PAUSE;
            break;
        }
        case BRO_SHRINK_PAUSE:
            if (--room->timer != 0)
                break;
            room->back->state = OBJ_STATE_TURN_WALK;
            bro_set_sprite(room->back, BRO_SPRITE_LUIGI);
            bro_set_sprite(room->front, BRO_SPRITE_MINI_MARIO);
            room->back->walkSpeed = room->front->walkSpeed = room->back->moveSpeed = room->front->moveSpeed =
                0x200 >> room->underwater;
            room->front->sprite->scaleY = 0x100;
            room->front->spriteOfsY = 0;
            room->back->shadowOnGround = 0;
            room->back->followsFloor = 0;
            if (!room->noCombos)
                obj_start_straight_move(room->back, MOVE_BY_SPEED, 0, TO_PIXELS(room->front->posX),
                                        TO_PIXELS(room->front->posY),
                                        TO_PIXELS(room->front->posZ + room->front->zOffset), room->walkSpeed);
            room->back->action = room->front->action = BRO_SHRINK_BACK;
            break;
        case BRO_SHRINK_BACK:
            if ((bro_is_stuck(room, room->back) == 0 &&
                 (room->back->zOffset == 0 || room->back->standingOn != -1)) ||
                obj_move_running(room->back) == 0)
            {
                if (obj_move_running(room->back) == 1)
                {
                    BRO_SNAP_TO_PIXEL(room->back);
                }
                obj_end_move(room->back);
                room->back->action = room->front->action = ACTION_STAND;
                room->back->u.bro.joined = room->front->u.bro.joined = 0;
                room->back->u.bro.busy = room->front->u.bro.busy = 0;
                room->back->airborne = 0;
                room->back->followsFloor = 1;
                room->back->u.bro.onTileCorners = 0;
                room->front->u.bro.mini = 1;
                room->inAction = 0;
                room->flying = 0;
                bro_settle_on_floor(room->back, room->entries, 0, 0);
                bros_line_up(room, 0);
            }
            else
            {
                obj_step_move(room->back, room->entries);
                obj_check_move_end(room->back);
                bro_settle_on_floor(room->back, room->entries, 0, 0);
            }
            break;
        case BRO_GROW_SWING:
        {
            s8 *link = &mover->linkIndex;

            if (*link == -1)
                *link = mover->u.bro.prevLinkIndex;
            if (mover->sprite->frameTime == room->animSpeed << room->fastMoves)
                partner->sprite->scaleY = gGrowHammerHeights[room->back->sprite->frame];
            if (partner->sprite->scaleY <= 0xFF)
                partner->spriteOfsY = 0xFF;
            if (!mover->sprite->flags.bits.animDone)
                break;
            mover->action = partner->action = BRO_GROW_FLAT;
            mover->state = OBJ_STATE_STILL;
            mover->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            partner->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            partner->state = OBJ_STATE_TURN_WALK;
            bro_set_sprite(partner, BRO_SPRITE_MARIO);
            partner->sprite->scaleY = gGrowHeights[0] << 4;
            partner->sprite->scaleX = ZOOM_STEPS[0] << 4;
            room->timer = 0;
            break;
        }
        case BRO_GROW_FLAT:
        {
            struct Sprite *sprite = partner->sprite;
            s8 *steps = ZOOM_STEPS;

            sprite->scaleX = steps[room->timer] << 4;
        }
            room->timer += 1 << room->fastMoves;
            if ((u16)room->timer <= 0x10)
                break;
            mover->action = partner->action = BRO_GROW_STRETCH;
            mover->state = OBJ_STATE_STILL;
            room->timer = 0;
            room->pauseTimer = 0;
            mover->followsFloor = 0;
            break;
        case BRO_GROW_STRETCH:
            partner->sprite->scaleY = gGrowHeights[room->timer] << 4;
            if (partner->sprite->scaleY > 0xFF)
                partner->spriteOfsY = 0;
            if ((u16)room->timer <= 0x10)
                room->timer += 1 << room->fastMoves;
            room->pauseTimer += 0x400 << room->fastMoves;
            if (room->pauseTimer <= 0x11FF)
                break;
            mover->action = partner->action = BRO_GROW_SETTLE;
            mover->state = OBJ_STATE_PLAY;
            mover->sprite->animSpeed = -(room->animSpeed << room->fastMoves);
            mover->followsFloor = 1;
            break;
        case BRO_GROW_SETTLE:
            partner->sprite->scaleY = gGrowHeights[room->timer] << 4;
            if (partner->sprite->scaleY > 0xFF)
                partner->spriteOfsY = 0;
            if (!mover->state)
            {
                if (!room->noCombos)
                {
                    s32 headZ = partner->posZ + partner->zOffset - mover->posZ;

                    if (mover->zOffset <= headZ)
                    {
                        mover->zOffset = headZ;
                        mover->jumpFrame = -1;
                    }
                }
            }
            else if (room->timer == 0xE)
            {
                mover->state = OBJ_STATE_STILL;
                bro_set_sprite(mover, BRO_SPRITE_LUIGI);
                mover->shadowOnGround = 0;
                obj_jump_at_speed(mover, 0, -1, -1);
                mover->jumpStartZ = partner->posZ;
            }
            if ((u16)room->timer <= 0x10)
            {
                room->timer += 1 << room->fastMoves;
                if ((u16)room->timer <= 0x10)
                    break;
            }
            if (mover->jumpFrame != -1)
                break;
            mover->state = OBJ_STATE_TURN_WALK;
            room->back->walkSpeed = room->front->walkSpeed = room->back->moveSpeed = room->front->moveSpeed =
                room->walkSpeed;
            partner->sprite->scaleY = 0x100;
            partner->spriteOfsY = 0;
            if (room->front->index == 0 && !room->noCombos)
            {
                mover->followsFloor = 0;
                obj_start_straight_move(mover, MOVE_BY_SPEED, 0, TO_PIXELS(partner->posX),
                                        TO_PIXELS(partner->posY), TO_PIXELS(partner->posZ + partner->zOffset),
                                        room->walkSpeed);
            }
            mover->action = partner->action = BRO_GROW_BACK;
            break;
        case BRO_GROW_BACK:
            if ((bro_is_stuck(room, mover) == 0 && (mover->zOffset == 0 || mover->standingOn != -1)) ||
                obj_move_running(mover) == 0)
            {
                if (obj_move_running(mover) == 1)
                {
                    BRO_SNAP_TO_PIXEL(mover);
                }
                obj_end_move(mover);
                mover->u.bro.button->actionSet = partner->u.bro.button->actionSet = ACTIONS_NORMAL;
                mover->action = partner->action = ACTION_STAND;
                mover->u.bro.joined = partner->u.bro.joined = 0;
                mover->u.bro.busy = partner->u.bro.busy = 0;
                mover->airborne = 0;
                mover->followsFloor = 1;
                mover->u.bro.onTileCorners = 0;
                partner->u.bro.mini = 0;
                room->flying = 0;
                room->inAction = 0;
                room->maySwitch = 1;
                room->pairMove = PAIR_MOVE_NONE;
                room->resumesPairMove = 0;
                bro_settle_on_floor(mover, room->entries, 0, 0);
                bros_line_up(room, 0);
                if (mover->zOffset < 0)
                    mover->zOffset = 0;
            }
            else
            {
                obj_step_move(mover, room->entries);
                obj_check_move_end(mover);
                bro_settle_on_floor(mover, room->entries, 0, 0);
            }
            break;
        case BRO_MINI_HAND_CHARGE:
        case BRO_MINI_HAND_THROW:
        case BRO_MINI_HAND_FLAME:
        case BRO_MINI_HAND_BACK:
            bros_step_hand_no_effect(room);
            break;
        }
        if (room->back->action >= BRO_SHRINK_SWING && room->back->action <= BRO_SHRINK_PAUSE)
        {
            if (--room->soundTimer == 0)
                play_sound(0, -1);
        }
        else if (room->back->action >= BRO_GROW_SWING && room->back->action <= BRO_GROW_SETTLE)
        {
            if (--room->soundTimer == 0)
                play_sound(0xD6, -1);
        }
    }
}
