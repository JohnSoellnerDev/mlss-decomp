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
#include "struct/bro_slot.h"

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
    update_pair_facing(obj, 1, 1);
    obj_shift_state_slots(obj->subA);
    advance_anim_frame(obj, obj->subA, 0, 0);
}

/* Luigi shrinks Mario with the hammer, or a mini Mario grows again. */
void bros_start_resize(struct Room *obj)
{
    struct FieldObj *other;
    struct FieldObj *mover;
    struct BroSlot *fm;

    if (obj->subA->index == 0)
    {
        other = obj->subA;
        mover = obj->subB;
        pair_start_anim(obj);
    }
    else
    {
        other = obj->subB;
        mover = obj->subA;
    }
    if (obj->pairMove == PAIR_MOVE_MINI)
    {
        mover->action = other->action = BRO_GROW_SWING;
        if (!other->u.bro.attached->flags.bits.refresh && other->u.bro.attached->spriteId == 0x54)
            unlink_d54(other->u.bro.attached);
        obj->timer272 = !obj->underwater ? 0x1E : 0x14;
    }
    else
    {
        mover->action = other->action = BRO_SHRINK_SWING;
        obj->timer272 = !obj->underwater ? 0xA : 0x14;
    }
    fm = mover->u.bro.slot;
    other->u.bro.slot->actionSet = ACTIONS_MINI;
    fm->actionSet = ACTIONS_MINI;
    mover->u.bro.busy = other->u.bro.busy = 1;
    mover->u.bro.joined = other->u.bro.joined = 1;
    mover->airborne = 1;
    mover->u.bro.onTileCorners = 1;
    mover->shadowOnGround = 1;
    obj->maySwitch = 0;
    obj->inAction = 1;
    mover->state = 1;
    if (obj->subA->index == 1)
        mover->dir += 4;
    bro_set_sprite(mover, 0x103F);
    motion_obj_set_move_target(mover, 16, PAIR_JUMP_GRAVITY >> obj->underwater, obj->move100);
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
    obj->pixX = obj->subB->posX / 0x100;
    obj->pixY = obj->subB->posY / 0x100;
    obj->subB->posX &= ~0xFF;
    obj->subB->posY &= ~0xFF;
    obj->subB->prev.posX = obj->subB->posX;
    obj->subB->prev.posY = obj->subB->posY;
    if (obj->subB->posX >= obj->subA->posX - 0x400 && obj->subB->posX <= obj->subA->posX + 0x400 &&
        obj->subB->posY >= obj->subA->posY - 0x400 && obj->subB->posY <= obj->subA->posY + 0x400)
    {
        obj->subB->posX = obj->subA->posX;
        obj->subB->posY = obj->subA->posY;
    }
    obj->subB->action = obj->subA->action = BRO_MINI_JUMP;
    obj->subB->u.bro.busy = obj->subA->u.bro.busy = 1;
    obj->subB->u.bro.joined = obj->subA->u.bro.joined = 1;
    limit = 0x30;
    aTop = obj->subA->posZ + obj->subA->zOffset;
    bTop = obj->subB->posZ + obj->subB->zOffset;
    if (aTop > bTop && (obj->subA->layers & obj->subB->layers) != 0)
        limit = aTop - bTop + 0x30;
    height = ((obj->subA->posZ + obj->subA->zOffset) - (obj->subB->posZ + obj->subB->zOffset)) / 0x100 + 0x30;
    if (height > limit)
        height = limit;
    motion_obj_set_move_target(obj->subB, height, obj->underwater ? 0x35 : 0x6B, obj->move100);
    obj_start_straight_move(obj->subB, MOVE_BY_FRAMES, 0, obj->subA->posX / 0x100, obj->subA->posY / 0x100, 0,
                            obj->underwater ? 16 : 10);
    obj->inAction = 1;
    play_sound(0x2B, -1);
}

/* One frame of shrinking, growing and the jump to mini Mario (BRO_SHRINK and on). */
void bros_step_mini(struct Room *obj)
{
    struct BroSlot *fm;

    if (obj->subB->action > BRO_MINI_HAND_BACK)
    {
        switch (obj->subB->action)
        {
        case BRO_MINI_JUMP:
        case BRO_MINI_JUMP_BLOCKED_UP:
        case BRO_MINI_JUMP_BLOCKED_DOWN:
        case BRO_MINI_JUMP_OFF_UP:
        case BRO_MINI_JUMP_OFF_DOWN:
        {
            struct FieldObj **slotA;

            motion_obj_step_motion(obj->subB);
            obj_step_move(obj->subB, obj->entries);
            slotA = &obj->subA;
            motion_obj_step_motion(*slotA);
            if (obj->fastMoves)
            {
                motion_obj_step_motion(obj->subB);
                obj_step_move(obj->subB, obj->entries);
                motion_obj_step_motion(*slotA);
            }
            break;
        }
        }

        {
            struct FieldObj **slotA = &obj->subA;

            bro_resolve_contacts(obj, *slotA);
            obj_check_move_end(*slotA);
            OBJ_CALL(*slotA, stepTowardGoal);
            update_linked_pos(*slotA, obj->entries, 0, 0);
        }

        {
            struct FieldObj **slotB = &obj->subB;

            obj_check_move_end(*slotB);
            bro_resolve_contacts(obj, *slotB);
            OBJ_CALL(*slotB, stepTowardGoal);
            update_linked_pos(*slotB, obj->entries, 0, 0);

            switch ((*slotB)->action)
            {
            case BRO_MINI_JUMP:
            {
                struct FieldObj **slotB2 = &obj->subB;

                if ((*slotB2)->speedZ < 0 && HIT_ABOVE(*slotB2))
                {
                    u16 frames;

                    (*slotB2)->action = obj->subA->action = BRO_MINI_JUMP_BLOCKED_DOWN;
                    frames = (*slotB2)->moveTime;
                    obj_end_move(*slotB2);
                    obj_start_straight_move(*slotB2, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0, frames);
                    bro_set_sprite(*slotB2, 0x1002);
                    (*slotB2)->state = 2;
                }
            }
                {
                    struct FieldObj **slotB2 = &obj->subB;

                    if ((s16)(*slotB2)->action != BRO_MINI_JUMP_BLOCKED_DOWN &&
                        ((*slotB2)->objSides || (*slotB2)->tileSides))
                    {
                        (*slotB2)->action = obj->subA->action = BRO_MINI_JUMP_BLOCKED_UP;
                        obj_end_move(*slotB2);
                        bro_set_sprite(*slotB2, 0x1002);
                    }
                }
                if (!obj->fastMoves)
                {
                    s32 idx = obj->subA->jumpFrame;

                    if (idx == -1 && obj_test_mode(obj, 0))
                    {
                        motion_obj_set_move_target(obj->subA, 0x20, 0x75, obj->move100);
                        play_sound(0x2F, idx);
                    }
                }

                if (obj->subB->action != BRO_MINI_JUMP)
                    break;
                if (obj->subA->jumpFrame != -1 && obj->subB->jumpFrame != -1 &&
                    obj->subB->posZ + obj->subB->zOffset <= obj->subA->posZ + obj->subA->zOffset)
                {
                    s32 height;

                    height = 0x40 - (obj->subB->zOffset - obj->subA->jumpStartOffset) / 0x100;
                    obj->subB->dir = obj->subA->dir;
                    obj->subB->heading = obj->subA->heading;
                    bro_set_sprite(obj->subB, 0x104A);
                    motion_obj_set_move_target(obj->subB, height, obj->underwater ? 0x30 : 0x61,
                                               obj->move100);
                    obj->subA->speedZ = 0;
                    if (gParty->bros[1].hp > 1)
                    {
                        if (gParty->coins < 0x270F)
                            gParty->coins++;
                        gParty->bros[1].hp--;
                        draw_desc_with_offset(obj, obj->subA, 1, (u8)1, 0, (u8)0);
                        play_sound(0x2C, -1);
                    }
                    else
                    {
                        play_sound(0x104, -1);
                    }
                }

                OBJ_CALL(obj->subA, syncFacing, 1);
                if (obj->subA->jumpFrame != -1)
                    break;
                if (obj->subB->speedZ >= 0)
                    break;
                if (obj->subB->posZ + obj->subB->zOffset >
                    obj->subA->posZ + obj->subA->zOffset + obj->subA->boxHeight)
                    break;
                bro_set_sprite(obj->subB, 0x1002);
                obj->subB->zOffset =
                    obj->subA->posZ + obj->subA->zOffset + obj->subA->boxHeight - obj->subB->posZ;
                obj->subB->u.bro.busy = obj->subA->u.bro.busy = 1;
                obj->subB->action = obj->subA->action = BRO_MINI_JUMP_LAND;
                break;
            case BRO_MINI_JUMP_LAND:

                motion_obj_set_move_target(obj->subB, 4, PAIR_JUMP_GRAVITY >> obj->underwater, obj->move100);
                obj_start_straight_move(obj->subB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0,
                                        obj->underwater ? 16 : 10);

                obj->subB->shadowKind = 1;
                obj->subB->state = 2;
                obj->subB->action = obj->subA->action = BRO_MINI_JUMP_OFF_UP;
                break;
            case BRO_MINI_JUMP_BLOCKED_UP:
            case BRO_MINI_JUMP_OFF_UP:

                if (obj->subB->speedZ < 0)
                {
                    obj->subB->action++;
                    obj->subA->action++;
                }
            case BRO_MINI_JUMP_BLOCKED_DOWN:
            case BRO_MINI_JUMP_OFF_DOWN:
            {
                struct FieldObj **slotB2;
                if (!obj->orderSwitched && obj_compare_depth(obj->subB, obj->subA) != 0)
                {
                    obj->subB->posX = obj->subB->prev.posX;
                    obj->subB->posY = obj->subB->prev.posY;
                    obj->subB->posZ = obj->subB->prev.posZ;
                    obj->subB->zOffset = obj->subB->prev.zOffset;
                    obj_end_move(obj->subB);
                    obj->orderSwitched = 1;
                }
                slotB2 = &obj->subB;
                if ((*slotB2)->zOffset > 0 && (*slotB2)->prev.standingOn == -1)
                    break;
                (*slotB2)->action = obj->subA->action = ACTION_STAND;
                (*slotB2)->u.bro.joined = obj->subA->u.bro.joined = 0;
                (*slotB2)->u.bro.busy = obj->subA->u.bro.busy = 0;
                (*slotB2)->state = 3;
                obj_end_move(*slotB2);

                (*slotB2)->heading = (*slotB2)->dir << 5;
                pair_turn_and_sample(obj, 0);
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

        if (obj->subA->index == 0)
        {
            partner = obj->subA;
            mover = obj->subB;
        }
        else
        {
            partner = obj->subB;
            mover = obj->subA;
        }
        bro_resolve_contacts(obj, partner);
        state = mover->action;
        if (state == BRO_GROW_STRETCH)
        {
            mover->zOffset += 0x400 << obj->fastMoves;
        }
        else if (state == BRO_SHRINK_SWING || state == BRO_GROW_SWING ||
                 (state == BRO_GROW_SETTLE && !mover->state))
        {
            motion_obj_step_motion(mover);
            if (obj->fastMoves)
                motion_obj_step_motion(mover);
            if (!obj->noCombos && mover->posZ + mover->zOffset < partner->posZ + partner->zOffset)
                mover->zOffset = partner->posZ + partner->zOffset - mover->posZ;
        }
        bro_resolve_contacts(obj, mover);

        switch (obj->subB->action)
        {
        case BRO_SHRINK_SWING:
        {
            struct FieldObj *subB;
            s8 *link;

            subB = obj->subB;
            link = &subB->linkIndex;
            if (*link == -1)
                *link = subB->u.bro.prevLinkIndex;
            if (obj->subB->sprite->frameTime == obj->animSpeed)
                obj->subA->sprite->scaleY = gScaleTable130c[obj->subB->sprite->frame];
            if (obj->subA->sprite->scaleY <= 0xFF)
                obj->subA->spriteOfsY = 0xFF;
            if (!obj->subB->sprite->flags.bits.animDone)
                break;
            obj->timer26E = 0x14;
            obj_load_record(obj->subB->sprite, obj->subB->sprite->anim + 5, 0, NULL, 0);
            obj->subB->action = obj->subA->action = BRO_SHRINK_PAUSE;
            break;
        }
        case BRO_SHRINK_PAUSE:
        {
            struct FieldObj *subA;
            struct FieldObj *subB;
            s32 move;

            if (--obj->timer26E != 0)
                break;
            obj->subB->state = 3;
            bro_set_sprite(obj->subB, 0x1002);
            bro_set_sprite(obj->subA, 0x1028);
            subB = obj->subB;
            subA = obj->subA;
            move = 0x200 >> obj->underwater;
            subB->moveSpeed = subA->moveSpeed = move;
            subB->walkSpeed = subA->walkSpeed = move;
            obj->subA->sprite->scaleY = 0x100;
            obj->subA->spriteOfsY = 0;
            obj->subB->shadowOnGround = 0;
            obj->subB->followsFloor = 0;
            if (!obj->noCombos)
                obj_start_straight_move(obj->subB, MOVE_BY_SPEED, 0, obj->subA->posX / 0x100,
                                        obj->subA->posY / 0x100,
                                        (obj->subA->posZ + obj->subA->zOffset) / 0x100, obj->move100);
            obj->subB->action = obj->subA->action = BRO_SHRINK_BACK;
            break;
        }
        case BRO_SHRINK_BACK:
            if ((overlaps_entry_lists(obj, obj->subB) == 0 &&
                 (obj->subB->zOffset == 0 || obj->subB->standingOn != -1)) ||
                obj_move_running(obj->subB) == 0)
            {
                struct FieldObj **slotB;

                slotB = &obj->subB;
                if (obj_move_running(*slotB) == 1)
                {
                    obj->subB->posX &= ~0xFF;
                    obj->subB->posY &= ~0xFF;
                }
                obj_end_move(*slotB);
                (*slotB)->action = obj->subA->action = ACTION_STAND;
                (*slotB)->u.bro.joined = obj->subA->u.bro.joined = 0;
                (*slotB)->u.bro.busy = obj->subA->u.bro.busy = 0;
                (*slotB)->airborne = 0;
                (*slotB)->followsFloor = 1;
                (*slotB)->u.bro.onTileCorners = 0;
                obj->subA->u.bro.mini = 1;
                obj->inAction = 0;
                obj->flying = 0;
                update_linked_pos(*slotB, obj->entries, 0, 0);
                pair_turn_and_sample(obj, 0);
            }
            else
            {
                obj_step_move(obj->subB, obj->entries);
                obj_check_move_end(obj->subB);
                update_linked_pos(obj->subB, obj->entries, 0, 0);
            }
            break;
        case BRO_GROW_SWING:
        {
            s8 *link;

            link = &mover->linkIndex;
            if (*link == -1)
                *link = mover->u.bro.prevLinkIndex;
            if (mover->sprite->frameTime == obj->animSpeed << obj->fastMoves)
                partner->sprite->scaleY = gScaleTable132c[obj->subB->sprite->frame];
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
            obj->timer26E = 0;
            break;
        }
        case BRO_GROW_FLAT:
        {
            struct Sprite *sprite;
            s8 *steps;

            sprite = partner->sprite;
            steps = ZOOM_STEPS;
            sprite->scaleX = steps[obj->timer26E] << 4;
        }
            obj->timer26E += 1 << obj->fastMoves;
            if ((u16)obj->timer26E <= 0x10)
                break;
            mover->action = partner->action = BRO_GROW_STRETCH;
            mover->state = 0;
            obj->timer26E = 0;
            obj->count270 = 0;
            mover->followsFloor = 0;
            break;
        case BRO_GROW_STRETCH:
            partner->sprite->scaleY = gSprite06Offsets[obj->timer26E] << 4;
            if (partner->sprite->scaleY > 0xFF)
                partner->spriteOfsY = 0;
            if ((u16)obj->timer26E <= 0x10)
                obj->timer26E += 1 << obj->fastMoves;
            obj->count270 += 0x400 << obj->fastMoves;
            if (obj->count270 <= 0x11FF)
                break;
            mover->action = partner->action = BRO_GROW_SETTLE;
            mover->state = 1;
            mover->sprite->animSpeed = -(obj->animSpeed << obj->fastMoves);
            mover->followsFloor = 1;
            break;
        case BRO_GROW_SETTLE:
            partner->sprite->scaleY = gSprite06Offsets[obj->timer26E] << 4;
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
            else if (obj->timer26E == 0xE)
            {
                mover->state = 0;
                bro_set_sprite(mover, 0x1002);
                mover->shadowOnGround = 0;
                obj_init_motion(mover, 0, -1, -1);
                mover->jumpStartZ = partner->posZ;
            }
            if ((u16)obj->timer26E <= 0x10)
            {
                obj->timer26E += 1 << obj->fastMoves;
                if ((u16)obj->timer26E <= 0x10)
                    break;
            }
            if (mover->jumpFrame != -1)
                break;
            {
                struct FieldObj *subB;
                struct FieldObj *subA;

                mover->state = 3;
                subB = obj->subB;
                subA = obj->subA;
                subB->moveSpeed = subA->moveSpeed = obj->move100;
                subB->walkSpeed = subA->walkSpeed = obj->move100;
                partner->sprite->scaleY = 0x100;
                partner->spriteOfsY = 0;
                if (obj->subA->index == 0 && !obj->noCombos)
                {
                    mover->followsFloor = 0;
                    obj_start_straight_move(mover, MOVE_BY_SPEED, 0, partner->posX / 0x100,
                                            partner->posY / 0x100, (partner->posZ + partner->zOffset) / 0x100,
                                            obj->move100);
                }
                mover->action = partner->action = BRO_GROW_BACK;
            }
            break;
        case BRO_GROW_BACK:
            if ((overlaps_entry_lists(obj, mover) == 0 && (mover->zOffset == 0 || mover->standingOn != -1)) ||
                obj_move_running(mover) == 0)
            {
                if (obj_move_running(mover) == 1)
                {
                    mover->posX &= ~0xFF;
                    mover->posY &= ~0xFF;
                }
                obj_end_move(mover);
                fm = mover->u.bro.slot;
                partner->u.bro.slot->actionSet = ACTIONS_NORMAL;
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
                update_linked_pos(mover, obj->entries, 0, 0);
                pair_turn_and_sample(obj, 0);
                if (mover->zOffset < 0)
                    mover->zOffset = 0;
            }
            else
            {
                obj_step_move(mover, obj->entries);
                obj_check_move_end(mover);
                update_linked_pos(mover, obj->entries, 0, 0);
            }
            break;
        case BRO_MINI_HAND_CHARGE:
        case BRO_MINI_HAND_THROW:
        case BRO_MINI_HAND_FLAME:
        case BRO_MINI_HAND_BACK:
            bros_step_hand_no_effect(obj);
            break;
        }
        if (obj->subB->action >= BRO_SHRINK_SWING && obj->subB->action <= BRO_SHRINK_PAUSE)
        {
            if (--obj->timer272 == 0)
                play_sound(0, -1);
        }
        else if (obj->subB->action >= BRO_GROW_SWING && obj->subB->action <= BRO_GROW_SETTLE)
        {
            if (--obj->timer272 == 0)
                play_sound(0xD6, -1);
        }
    }
}
