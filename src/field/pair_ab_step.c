/* Pair starts for states 0x59 and 0x65 and the B-part step for states 0x59 to 0x6A. */

#include "global.h"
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

enum MoveKind
{
    MOVE_BY_SPEED = 1,  /* a fixed step every frame */
    MOVE_BY_FRAMES = 2, /* arrive after a fixed number of frames */
};

extern u16 gScaleTable130c[];
extern u16 gScaleTable132c[];
extern s8 gSprite06Offsets[];
extern s8 gPairZoomStepTable[];

/* the gravity of a pair jump, halved under water */
#define PAIR_JUMP_GRAVITY 0xEE
/* the partner's zoom steps while the mover is lifted (17 entries at 0x083A0E89) */
#define ZOOM_STEPS (gPairZoomStepTable + 1)

/* The same for the one in front alone. */
static inline void pair_start_anim(struct Room *obj)
{
    bros_stop(obj, 1, 1);
    bro_restore_action_set(obj->front);
    bro_update_button(obj, obj->front, 0, 0);
}

/* Luigi shrinks Mario with the hammer, or a mini Mario grows again. */
void bros_start_resize(struct Room *obj)
{
    struct FieldObj *other;
    struct FieldObj *mover;
    struct BroButtonState *fm;

    if (obj->front->index == 0)
    {
        other = obj->front;
        mover = obj->back;
        pair_start_anim(obj);
    }
    else
    {
        other = obj->back;
        mover = obj->front;
    }
    if (obj->pairMove == PAIR_MOVE_MINI)
    {
        mover->action = other->action = BRO_GROW_SWING;
        if (!other->u.bro.attached->flags.bits.refresh && other->u.bro.attached->spriteId == 0x54)
            unlink_d54(other->u.bro.attached);
        obj->soundTimer = !obj->underwater ? 0x1E : 0x14;
    }
    else
    {
        mover->action = other->action = BRO_SHRINK_SWING;
        obj->soundTimer = !obj->underwater ? 0xA : 0x14;
    }
    fm = mover->u.bro.button;
    other->u.bro.button->actionSet = ACTIONS_MINI;
    fm->actionSet = ACTIONS_MINI;
    mover->u.bro.busy = other->u.bro.busy = 1;
    mover->u.bro.joined = other->u.bro.joined = 1;
    mover->airborne = 1;
    mover->u.bro.onTileCorners = 1;
    mover->shadowOnGround = 1;
    obj->maySwitch = 0;
    obj->inAction = 1;
    mover->state = 1;
    if (obj->front->index == 1)
        mover->dir += 4;
    bro_set_sprite(mover, 0x103F);
    obj_jump_to_height(mover, 16, PAIR_JUMP_GRAVITY >> obj->underwater, obj->walkSpeed);
    mover->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    mover->sprite->animSpeed = obj->animSpeed << obj->fastMoves;
    obj->pairMove = PAIR_MOVE_MINI;
    play_sound(0x3C, -1);
}

/* Luigi jumps to mini Mario to pick him up. */
void bros_start_mini_jump(struct Room *obj)
{
    s32 limit;
    s32 aTop;
    s32 bTop;
    s32 height;

    pair_start_anim(obj);
    obj->orderSwitched = 0;
    obj->returnX = obj->back->posX / 0x100;
    obj->returnY = obj->back->posY / 0x100;
    obj->back->posX &= ~0xFF;
    obj->back->posY &= ~0xFF;
    obj->back->prev.posX = obj->back->posX;
    obj->back->prev.posY = obj->back->posY;
    if (obj->back->posX >= obj->front->posX - 0x400 && obj->back->posX <= obj->front->posX + 0x400 &&
        obj->back->posY >= obj->front->posY - 0x400 && obj->back->posY <= obj->front->posY + 0x400)
    {
        obj->back->posX = obj->front->posX;
        obj->back->posY = obj->front->posY;
    }
    obj->back->action = obj->front->action = BRO_MINI_JUMP;
    obj->back->u.bro.busy = obj->front->u.bro.busy = 1;
    obj->back->u.bro.joined = obj->front->u.bro.joined = 1;
    limit = 0x30;
    aTop = obj->front->posZ + obj->front->zOffset;
    bTop = obj->back->posZ + obj->back->zOffset;
    if (aTop > bTop && (obj->front->layers & obj->back->layers) != 0)
        limit = aTop - bTop + 0x30;
    height =
        ((obj->front->posZ + obj->front->zOffset) - (obj->back->posZ + obj->back->zOffset)) / 0x100 + 0x30;
    if (height > limit)
        height = limit;
    obj_jump_to_height(obj->back, height, obj->underwater ? 0x35 : 0x6B, obj->walkSpeed);
    obj_start_straight_move(obj->back, MOVE_BY_FRAMES, 0, obj->front->posX / 0x100, obj->front->posY / 0x100,
                            0, obj->underwater ? 16 : 10);
    obj->inAction = 1;
    play_sound(0x2B, -1);
}

/* One frame of shrinking, growing and the jump to mini Mario (BRO_SHRINK and on). */
void bros_step_mini(struct Room *obj)
{
    struct BroButtonState *fm;

    if (obj->back->action > BRO_MINI_HAND_BACK)
    {
        switch (obj->back->action)
        {
        case BRO_MINI_JUMP:
        case BRO_MINI_JUMP_BLOCKED_UP:
        case BRO_MINI_JUMP_BLOCKED_DOWN:
        case BRO_MINI_JUMP_OFF_UP:
        case BRO_MINI_JUMP_OFF_DOWN:
        {
            struct FieldObj **slotA;

            obj_step_jump(obj->back);
            obj_step_move(obj->back, obj->entries);
            slotA = &obj->front;
            obj_step_jump(*slotA);
            if (obj->fastMoves)
            {
                obj_step_jump(obj->back);
                obj_step_move(obj->back, obj->entries);
                obj_step_jump(*slotA);
            }
            break;
        }
        }

        {
            struct FieldObj **slotA = &obj->front;

            bro_resolve_room_contacts(obj, *slotA);
            obj_check_move_end(*slotA);
            OBJ_CALL(*slotA, stopAtTiles);
            bro_settle_on_floor(*slotA, obj->entries, 0, 0);
        }

        {
            struct FieldObj **slotB = &obj->back;

            obj_check_move_end(*slotB);
            bro_resolve_room_contacts(obj, *slotB);
            OBJ_CALL(*slotB, stopAtTiles);
            bro_settle_on_floor(*slotB, obj->entries, 0, 0);

            switch ((*slotB)->action)
            {
            case BRO_MINI_JUMP:
            {
                struct FieldObj **slotB2 = &obj->back;

                if ((*slotB2)->speedZ < 0 && HIT_ABOVE(*slotB2))
                {
                    u16 frames;

                    (*slotB2)->action = obj->front->action = BRO_MINI_JUMP_BLOCKED_DOWN;
                    frames = (*slotB2)->moveTime;
                    obj_end_move(*slotB2);
                    obj_start_straight_move(*slotB2, MOVE_BY_FRAMES, 0, obj->returnX, obj->returnY, 0,
                                            frames);
                    bro_set_sprite(*slotB2, 0x1002);
                    (*slotB2)->state = 2;
                }
            }
                {
                    struct FieldObj **slotB2 = &obj->back;

                    if ((s16)(*slotB2)->action != BRO_MINI_JUMP_BLOCKED_DOWN &&
                        ((*slotB2)->objSides || (*slotB2)->tileSides))
                    {
                        (*slotB2)->action = obj->front->action = BRO_MINI_JUMP_BLOCKED_UP;
                        obj_end_move(*slotB2);
                        bro_set_sprite(*slotB2, 0x1002);
                    }
                }
                if (!obj->fastMoves)
                {
                    s32 idx = obj->front->jumpFrame;

                    if (idx == -1 && room_test_keys(obj, 0))
                    {
                        obj_jump_to_height(obj->front, 0x20, 0x75, obj->walkSpeed);
                        play_sound(0x2F, idx);
                    }
                }

                if (obj->back->action != BRO_MINI_JUMP)
                    break;
                if (obj->front->jumpFrame != -1 && obj->back->jumpFrame != -1 &&
                    obj->back->posZ + obj->back->zOffset <= obj->front->posZ + obj->front->zOffset)
                {
                    s32 height;

                    height = 0x40 - (obj->back->zOffset - obj->front->jumpStartOffset) / 0x100;
                    obj->back->dir = obj->front->dir;
                    obj->back->heading = obj->front->heading;
                    bro_set_sprite(obj->back, 0x104A);
                    obj_jump_to_height(obj->back, height, obj->underwater ? 0x30 : 0x61, obj->walkSpeed);
                    obj->front->speedZ = 0;
                    if (gParty->bros[1].hp > 1)
                    {
                        if (gParty->coins < 0x270F)
                            gParty->coins++;
                        gParty->bros[1].hp--;
                        draw_desc_with_offset(obj, obj->front, 1, (u8)1, 0, (u8)0);
                        play_sound(0x2C, -1);
                    }
                    else
                    {
                        play_sound(0x104, -1);
                    }
                }

                OBJ_CALL(obj->front, syncFacing, 1);
                if (obj->front->jumpFrame != -1)
                    break;
                if (obj->back->speedZ >= 0)
                    break;
                if (obj->back->posZ + obj->back->zOffset >
                    obj->front->posZ + obj->front->zOffset + obj->front->boxHeight)
                    break;
                bro_set_sprite(obj->back, 0x1002);
                obj->back->zOffset =
                    obj->front->posZ + obj->front->zOffset + obj->front->boxHeight - obj->back->posZ;
                obj->back->u.bro.busy = obj->front->u.bro.busy = 1;
                obj->back->action = obj->front->action = BRO_MINI_JUMP_LAND;
                break;
            case BRO_MINI_JUMP_LAND:

                obj_jump_to_height(obj->back, 4, PAIR_JUMP_GRAVITY >> obj->underwater, obj->walkSpeed);
                obj_start_straight_move(obj->back, MOVE_BY_FRAMES, 0, obj->returnX, obj->returnY, 0,
                                        obj->underwater ? 16 : 10);

                obj->back->shadowKind = 1;
                obj->back->state = 2;
                obj->back->action = obj->front->action = BRO_MINI_JUMP_OFF_UP;
                break;
            case BRO_MINI_JUMP_BLOCKED_UP:
            case BRO_MINI_JUMP_OFF_UP:

                if (obj->back->speedZ < 0)
                {
                    obj->back->action++;
                    obj->front->action++;
                }
            case BRO_MINI_JUMP_BLOCKED_DOWN:
            case BRO_MINI_JUMP_OFF_DOWN:
            {
                struct FieldObj **slotB2;
                if (!obj->orderSwitched && obj_compare_depth(obj->back, obj->front) != 0)
                {
                    obj->back->posX = obj->back->prev.posX;
                    obj->back->posY = obj->back->prev.posY;
                    obj->back->posZ = obj->back->prev.posZ;
                    obj->back->zOffset = obj->back->prev.zOffset;
                    obj_end_move(obj->back);
                    obj->orderSwitched = 1;
                }
                slotB2 = &obj->back;
                if ((*slotB2)->zOffset > 0 && (*slotB2)->prev.standingOn == -1)
                    break;
                (*slotB2)->action = obj->front->action = ACTION_STAND;
                (*slotB2)->u.bro.joined = obj->front->u.bro.joined = 0;
                (*slotB2)->u.bro.busy = obj->front->u.bro.busy = 0;
                (*slotB2)->state = 3;
                obj_end_move(*slotB2);

                (*slotB2)->heading = (*slotB2)->dir << 5;
                bros_line_up(obj, 0);
                obj->inAction = 0;
                if (obj->fastMoves)
                    bros_start_resize(obj);
                break;
            }
            }
        }
    }
    else
    {
        struct FieldObj *partner;
        struct FieldObj *mover;
        s16 state;

        if (obj->front->index == 0)
        {
            partner = obj->front;
            mover = obj->back;
        }
        else
        {
            partner = obj->back;
            mover = obj->front;
        }
        bro_resolve_room_contacts(obj, partner);
        state = mover->action;
        if (state == BRO_GROW_STRETCH)
        {
            mover->zOffset += 0x400 << obj->fastMoves;
        }
        else if (state == BRO_SHRINK_SWING || state == BRO_GROW_SWING ||
                 (state == BRO_GROW_SETTLE && !mover->state))
        {
            obj_step_jump(mover);
            if (obj->fastMoves)
                obj_step_jump(mover);
            if (!obj->noCombos && mover->posZ + mover->zOffset < partner->posZ + partner->zOffset)
                mover->zOffset = partner->posZ + partner->zOffset - mover->posZ;
        }
        bro_resolve_room_contacts(obj, mover);

        switch (obj->back->action)
        {
        case BRO_SHRINK_SWING:
        {
            struct FieldObj *back;
            s8 *link;

            back = obj->back;
            link = &back->linkIndex;
            if (*link == -1)
                *link = back->u.bro.prevLinkIndex;
            if (obj->back->sprite->frameTime == obj->animSpeed)
                obj->front->sprite->scaleY = gScaleTable130c[obj->back->sprite->frame];
            if (obj->front->sprite->scaleY <= 0xFF)
                obj->front->spriteOfsY = 0xFF;
            if (!obj->back->sprite->flags.bits.animDone)
                break;
            obj->timer = 0x14;
            obj_load_record(obj->back->sprite, obj->back->sprite->anim + 5, 0, NULL, 0);
            obj->back->action = obj->front->action = BRO_SHRINK_PAUSE;
            break;
        }
        case BRO_SHRINK_PAUSE:
        {
            struct FieldObj *front;
            struct FieldObj *back;
            s32 move;

            if (--obj->timer != 0)
                break;
            obj->back->state = 3;
            bro_set_sprite(obj->back, 0x1002);
            bro_set_sprite(obj->front, 0x1028);
            back = obj->back;
            front = obj->front;
            move = 0x200 >> obj->underwater;
            back->moveSpeed = front->moveSpeed = move;
            back->walkSpeed = front->walkSpeed = move;
            obj->front->sprite->scaleY = 0x100;
            obj->front->spriteOfsY = 0;
            obj->back->shadowOnGround = 0;
            obj->back->followsFloor = 0;
            if (!obj->noCombos)
                obj_start_straight_move(obj->back, MOVE_BY_SPEED, 0, obj->front->posX / 0x100,
                                        obj->front->posY / 0x100,
                                        (obj->front->posZ + obj->front->zOffset) / 0x100, obj->walkSpeed);
            obj->back->action = obj->front->action = BRO_SHRINK_BACK;
            break;
        }
        case BRO_SHRINK_BACK:
            if ((bro_is_stuck(obj, obj->back) == 0 &&
                 (obj->back->zOffset == 0 || obj->back->standingOn != -1)) ||
                obj_move_running(obj->back) == 0)
            {
                struct FieldObj **slotB;

                slotB = &obj->back;
                if (obj_move_running(*slotB) == 1)
                {
                    obj->back->posX &= ~0xFF;
                    obj->back->posY &= ~0xFF;
                }
                obj_end_move(*slotB);
                (*slotB)->action = obj->front->action = ACTION_STAND;
                (*slotB)->u.bro.joined = obj->front->u.bro.joined = 0;
                (*slotB)->u.bro.busy = obj->front->u.bro.busy = 0;
                (*slotB)->airborne = 0;
                (*slotB)->followsFloor = 1;
                (*slotB)->u.bro.onTileCorners = 0;
                obj->front->u.bro.mini = 1;
                obj->inAction = 0;
                obj->flying = 0;
                bro_settle_on_floor(*slotB, obj->entries, 0, 0);
                bros_line_up(obj, 0);
            }
            else
            {
                obj_step_move(obj->back, obj->entries);
                obj_check_move_end(obj->back);
                bro_settle_on_floor(obj->back, obj->entries, 0, 0);
            }
            break;
        case BRO_GROW_SWING:
        {
            s8 *link;

            link = &mover->linkIndex;
            if (*link == -1)
                *link = mover->u.bro.prevLinkIndex;
            if (mover->sprite->frameTime == obj->animSpeed << obj->fastMoves)
                partner->sprite->scaleY = gScaleTable132c[obj->back->sprite->frame];
            if (partner->sprite->scaleY <= 0xFF)
                partner->spriteOfsY = 0xFF;
            if (!mover->sprite->flags.bits.animDone)
                break;
            mover->action = partner->action = BRO_GROW_FLAT;
            mover->state = 0;
            mover->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            partner->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            partner->state = 3;
            bro_set_sprite(partner, 0x1001);
            partner->sprite->scaleY = gSprite06Offsets[0] << 4;
            partner->sprite->scaleX = ZOOM_STEPS[0] << 4;
            obj->timer = 0;
            break;
        }
        case BRO_GROW_FLAT:
        {
            struct Sprite *sprite;
            s8 *steps;

            sprite = partner->sprite;
            steps = ZOOM_STEPS;
            sprite->scaleX = steps[obj->timer] << 4;
        }
            obj->timer += 1 << obj->fastMoves;
            if ((u16)obj->timer <= 0x10)
                break;
            mover->action = partner->action = BRO_GROW_STRETCH;
            mover->state = 0;
            obj->timer = 0;
            obj->pauseTimer = 0;
            mover->followsFloor = 0;
            break;
        case BRO_GROW_STRETCH:
            partner->sprite->scaleY = gSprite06Offsets[obj->timer] << 4;
            if (partner->sprite->scaleY > 0xFF)
                partner->spriteOfsY = 0;
            if ((u16)obj->timer <= 0x10)
                obj->timer += 1 << obj->fastMoves;
            obj->pauseTimer += 0x400 << obj->fastMoves;
            if (obj->pauseTimer <= 0x11FF)
                break;
            mover->action = partner->action = BRO_GROW_SETTLE;
            mover->state = 1;
            mover->sprite->animSpeed = -(obj->animSpeed << obj->fastMoves);
            mover->followsFloor = 1;
            break;
        case BRO_GROW_SETTLE:
            partner->sprite->scaleY = gSprite06Offsets[obj->timer] << 4;
            if (partner->sprite->scaleY > 0xFF)
                partner->spriteOfsY = 0;
            if (!mover->state)
            {
                if (!obj->noCombos)
                {
                    s32 posZB = partner->posZ + partner->zOffset - mover->posZ;

                    if (mover->zOffset <= posZB)
                    {
                        mover->zOffset = posZB;
                        mover->jumpFrame = -1;
                    }
                }
            }
            else if (obj->timer == 0xE)
            {
                mover->state = 0;
                bro_set_sprite(mover, 0x1002);
                mover->shadowOnGround = 0;
                obj_jump_at_speed(mover, 0, -1, -1);
                mover->jumpStartZ = partner->posZ;
            }
            if ((u16)obj->timer <= 0x10)
            {
                obj->timer += 1 << obj->fastMoves;
                if ((u16)obj->timer <= 0x10)
                    break;
            }
            if (mover->jumpFrame != -1)
                break;
            {
                struct FieldObj *back;
                struct FieldObj *front;

                mover->state = 3;
                back = obj->back;
                front = obj->front;
                back->moveSpeed = front->moveSpeed = obj->walkSpeed;
                back->walkSpeed = front->walkSpeed = obj->walkSpeed;
                partner->sprite->scaleY = 0x100;
                partner->spriteOfsY = 0;
                if (obj->front->index == 0 && !obj->noCombos)
                {
                    mover->followsFloor = 0;
                    obj_start_straight_move(mover, MOVE_BY_SPEED, 0, partner->posX / 0x100,
                                            partner->posY / 0x100, (partner->posZ + partner->zOffset) / 0x100,
                                            obj->walkSpeed);
                }
                mover->action = partner->action = BRO_GROW_BACK;
            }
            break;
        case BRO_GROW_BACK:
            if ((bro_is_stuck(obj, mover) == 0 && (mover->zOffset == 0 || mover->standingOn != -1)) ||
                obj_move_running(mover) == 0)
            {
                if (obj_move_running(mover) == 1)
                {
                    mover->posX &= ~0xFF;
                    mover->posY &= ~0xFF;
                }
                obj_end_move(mover);
                fm = mover->u.bro.button;
                partner->u.bro.button->actionSet = ACTIONS_NORMAL;
                fm->actionSet = ACTIONS_NORMAL;
                mover->action = partner->action = ACTION_STAND;
                mover->u.bro.joined = partner->u.bro.joined = 0;
                mover->u.bro.busy = partner->u.bro.busy = 0;
                mover->airborne = 0;
                mover->followsFloor = 1;
                mover->u.bro.onTileCorners = 0;
                partner->u.bro.mini = 0;
                obj->flying = 0;
                obj->inAction = 0;
                obj->maySwitch = 1;
                obj->pairMove = PAIR_MOVE_NONE;
                obj->resumesPairMove = 0;
                bro_settle_on_floor(mover, obj->entries, 0, 0);
                bros_line_up(obj, 0);
                if (mover->zOffset < 0)
                    mover->zOffset = 0;
            }
            else
            {
                obj_step_move(mover, obj->entries);
                obj_check_move_end(mover);
                bro_settle_on_floor(mover, obj->entries, 0, 0);
            }
            break;
        case BRO_MINI_HAND_CHARGE:
        case BRO_MINI_HAND_THROW:
        case BRO_MINI_HAND_FLAME:
        case BRO_MINI_HAND_BACK:
            bros_step_hand_no_effect(obj);
            break;
        }
        if (obj->back->action >= BRO_SHRINK_SWING && obj->back->action <= BRO_SHRINK_PAUSE)
        {
            if (--obj->soundTimer == 0)
                play_sound(0, -1);
        }
        else if (obj->back->action >= BRO_GROW_SWING && obj->back->action <= BRO_GROW_SETTLE)
        {
            if (--obj->soundTimer == 0)
                play_sound(0xD6, -1);
        }
    }
}
