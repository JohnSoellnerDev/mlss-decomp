/* Mini Mario: Luigi shrinks him with the hammer, he grows again, and Luigi jumps on him. */

#include "global.h"
#include "field/bros/bro_class.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bros.h"
#include "field/bros/bros_hand_no_effect.h"
#include "field/bros/bros_mini.h"
#include "field/bros/bros_pair_move.h"
#include "field/bros/bros_walk.h"
#include "field/obj.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/room_build.h"
#include "field/room_state.h"
#include "field/room_update.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "struct/bro_action.h"
#include "struct/bro_sprite.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "struct/vtable.h"
#include "system/sound.h"

extern u16 gShrinkHammerHeights[];
extern u16 gGrowHammerHeights[];
extern s8 gGrowHeights[]; /* of Mario while he grows, frame by frame, in 16ths */
extern s8 gGrowWidths[];

/* gGrowWidths begins one frame before gGrowHeights */
#define GROW_WIDTHS (gGrowWidths + 1)
#define GROW_FRAMES 17

/* Luigi shrinks Mario with the hammer, or a mini Mario grows again. */
void bros_start_resize(struct Room *room)
{
    struct FieldObj *mario;
    struct FieldObj *luigi;

    if (room->front->index == 0)
    {
        mario = room->front;
        luigi = room->back;
        bros_halt(room);
    }
    else
    {
        mario = room->back;
        luigi = room->front;
    }

    if (room->pairMove == PAIR_MOVE_MINI)
    {
        luigi->action = mario->action = BRO_GROW_SWING;

        /* the sign that shows him a hidden bean */
        if (!mario->u.bro.attached->flags.hidden && mario->u.bro.attached->spriteId == SPRITE_BEAN_SIGN)
            sprite_delist(mario->u.bro.attached);
        room->soundTimer = !room->underwater ? 30 : 20;
    }
    else
    {
        luigi->action = mario->action = BRO_SHRINK_SWING;
        room->soundTimer = !room->underwater ? 10 : 20;
    }

    luigi->u.bro.button->actionSet = mario->u.bro.button->actionSet = ACTIONS_MINI;
    luigi->u.bro.busy = mario->u.bro.busy = 1;
    luigi->u.bro.joined = mario->u.bro.joined = 1;
    luigi->airborne = 1;
    luigi->u.bro.onTileCorners = 1;
    luigi->shadowOnGround = 1;
    room->maySwitch = 0;
    room->inAction = 1;
    luigi->state = OBJ_STATE_PLAY;

    if (room->front->index == 1)
        luigi->dir += 4;

    bro_set_sprite(luigi, BRO_SPRITE_LUIGI_HAMMER);
    obj_jump_to_height(luigi, 16, BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
    luigi->sprite->flags.mode = ANIM_HOLD_LAST;
    luigi->sprite->animSpeed = room->animSpeed << room->fastMoves;
    room->pairMove = PAIR_MOVE_MINI;
    play_sound(SOUND_HAMMER_SWING, -1);
}

/* Luigi jumps to mini Mario to pick him up. */
void bros_start_mini_jump(struct Room *room)
{
    s32 maxHeight;
    s32 frontZ;
    s32 backZ;
    s32 jumpHeight;

    bros_halt(room);
    room->orderSwitched = 0;
    BACK_BRO_NOTE_RETURN(room);
    BACK_BRO_STAND_FOR_JUMP(room);
    BROS_SET_ACTION(room, BRO_MINI_JUMP);
    BROS_ENGAGE(room);

    /* 48 pixels higher than the other stands */
    maxHeight = 48;
    frontZ = OBJ_Z(room->front);
    backZ = OBJ_Z(room->back);
    if (frontZ > backZ && (room->front->layers & room->back->layers) != 0)
        maxHeight = frontZ - backZ + 48;

    jumpHeight = TO_PIXELS((OBJ_Z(room->front)) - (OBJ_Z(room->back))) + 48;
    if (jumpHeight > maxHeight)
        jumpHeight = maxHeight;
    obj_jump_to_height(room->back, jumpHeight, room->underwater ? 53 : 107, room->walkSpeed);
    obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, TO_PIXELS(room->front->posX),
                            TO_PIXELS(room->front->posY), 0, JUMP_FRAMES(room, 10));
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

        BRO_SETTLE_IN_ROOM(room, room->front);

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

                    BROS_SET_ACTION(room, BRO_MINI_JUMP_BLOCKED_DOWN);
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
                    BROS_SET_ACTION(room, BRO_MINI_JUMP_BLOCKED_UP);
                    obj_end_move(room->back);
                    bro_set_sprite(room->back, BRO_SPRITE_LUIGI);
                }

                /* mini Mario can jump up to meet him */
                if (!room->fastMoves)
                {
                    if (room->front->jumpFrame == -1 && room_test_keys(room, KEYS_FRONT_BUTTON))
                    {
                        obj_jump_to_height(room->front, 32, DEFAULT_GRAVITY, room->walkSpeed);
                        play_sound(SOUND_MINI_JUMP, -1);
                    }
                }

                if (room->back->action != BRO_MINI_JUMP)
                    break;

                /* they meet in the air: Luigi bounces off him, up to 64 pixels above where Mario began,
                 * and a coin comes out for a hit point */
                if (room->front->jumpFrame != -1 && room->back->jumpFrame != -1 &&
                    OBJ_Z(room->back) <= OBJ_Z(room->front))
                {
                    s32 height = 64 - TO_PIXELS(room->back->zOffset - room->front->jumpStartOffset);

                    room->back->dir = room->front->dir;
                    room->back->heading = room->front->heading;
                    bro_set_sprite(room->back, BRO_SPRITE_LUIGI_BOUNCE);
                    obj_jump_to_height(room->back, height, room->underwater ? 48 : 97, room->walkSpeed);
                    room->front->speedZ = 0;

                    if (gParty->bros[PARTY_LUIGI].hp > 1)
                    {
                        if (gParty->coins < MAX_COINS)
                            gParty->coins++;

                        gParty->bros[PARTY_LUIGI].hp--;
                        room_show_popup_above(room, room->front, DROP_COIN, true, 0, false);
                        play_sound(SOUND_BOUNCE_COIN, -1);
                    }
                    else
                    {
                        play_sound(SOUND_BOUNCE_NO_COIN, -1);
                    }
                }

                OBJ_CALL(room->front, syncFacing, 1);
                if (room->front->jumpFrame != -1)
                    break;
                if (room->back->speedZ >= 0)
                    break;
                if (OBJ_Z(room->back) > OBJ_Z(room->front) + room->front->boxHeight)
                    break;

                bro_set_sprite(room->back, BRO_SPRITE_LUIGI);
                room->back->zOffset = OBJ_Z(room->front) + room->front->boxHeight - room->back->posZ;
                room->back->u.bro.busy = room->front->u.bro.busy = 1;
                BROS_SET_ACTION(room, BRO_MINI_JUMP_LAND);
                break;

            case BRO_MINI_JUMP_LAND:

                BACK_BRO_JUMP_BACK(room, 4, 10);

                room->back->shadowKind = SHADOW_SMALL;
                room->back->state = OBJ_STATE_WALK;
                BROS_SET_ACTION(room, BRO_MINI_JUMP_OFF_UP);
                break;

            case BRO_MINI_JUMP_BLOCKED_UP:
            case BRO_MINI_JUMP_OFF_UP:

                if (room->back->speedZ < 0)
                {
                    BROS_NEXT_ACTION(room->back, room->front);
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

                BROS_SET_ACTION(room, ACTION_STAND);
                BROS_RELEASE(room);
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
        struct FieldObj *mario;
        struct FieldObj *luigi;

        if (room->front->index == 0)
        {
            mario = room->front;
            luigi = room->back;
        }
        else
        {
            mario = room->back;
            luigi = room->front;
        }

        bro_resolve_room_contacts(room, mario);

        if (luigi->action == BRO_GROW_STRETCH)
        {
            luigi->zOffset += PIXELS(4) << room->fastMoves;
        }
        else if (luigi->action == BRO_SHRINK_SWING || luigi->action == BRO_GROW_SWING ||
                 (luigi->action == BRO_GROW_SETTLE && luigi->state == OBJ_STATE_STILL))
        {
            obj_step_jump(luigi);
            if (room->fastMoves)
                obj_step_jump(luigi);
            if (!room->noCombos && OBJ_Z(luigi) < OBJ_Z(mario))
                luigi->zOffset = OBJ_Z(mario) - luigi->posZ;
        }

        bro_resolve_room_contacts(room, luigi);

        switch (room->back->action)
        {
        case BRO_SHRINK_SWING:

            if (room->back->linkIndex == -1)
                room->back->linkIndex = room->back->u.bro.prevLinkIndex;
            if (room->back->sprite->frameTime == room->animSpeed)
                room->front->sprite->scaleY = gShrinkHammerHeights[room->back->sprite->frame];
            if (room->front->sprite->scaleY < FIXED(1))
                room->front->spriteOfsY = -1;
            if (!room->back->sprite->flags.animDone)
                break;

            room->timer = 20;
            sprite_set_anim(room->back->sprite, room->back->sprite->anim + 5, 0, NULL, 0);
            BROS_SET_ACTION(room, BRO_SHRINK_PAUSE);
            break;

        case BRO_SHRINK_PAUSE:
            if (--room->timer != 0)
                break;

            room->back->state = OBJ_STATE_TURN_WALK;
            bro_set_sprite(room->back, BRO_SPRITE_LUIGI);
            bro_set_sprite(room->front, BRO_SPRITE_MINI_MARIO);
            BROS_SET_WALK_SPEED(room, FIXED(2) >> room->underwater);
            room->front->sprite->scaleY = FIXED(1);
            room->front->spriteOfsY = 0;
            room->back->shadowOnGround = 0;
            room->back->followsFloor = 0;

            if (!room->noCombos)
                BACK_BRO_WALK_TO_FRONT(room, TO_PIXELS(OBJ_Z(room->front)), room->walkSpeed);
            BROS_SET_ACTION(room, BRO_SHRINK_BACK);
            break;

        case BRO_SHRINK_BACK:
            if (BRO_IS_CLEAR(room, room->back))
            {
                BRO_STOP_ON_PIXEL(room->back);

                BROS_SET_ACTION(room, ACTION_STAND);
                BROS_RELEASE(room);
                BRO_STAND_ON_FLOOR(room->back);
                room->front->u.bro.mini = 1;
                room->inAction = 0;
                room->flying = 0;
                bro_settle_on_floor(room->back, room->entries, 0, 0);
                bros_line_up(room, 0);
            }
            else
            {
                BRO_WALK_ON(room, room->back);
            }
            break;

        case BRO_GROW_SWING:

            if (luigi->linkIndex == -1)
                luigi->linkIndex = luigi->u.bro.prevLinkIndex;
            if (luigi->sprite->frameTime == room->animSpeed << room->fastMoves)
                mario->sprite->scaleY = gGrowHammerHeights[room->back->sprite->frame];
            if (mario->sprite->scaleY < FIXED(1))
                mario->spriteOfsY = -1;
            if (!luigi->sprite->flags.animDone)
                break;

            luigi->action = mario->action = BRO_GROW_FLAT;

            luigi->state = OBJ_STATE_STILL;
            luigi->sprite->flags.mode = ANIM_HOLD_LAST;
            mario->sprite->flags.mode = ANIM_HOLD_LAST;
            mario->state = OBJ_STATE_TURN_WALK;
            bro_set_sprite(mario, BRO_SPRITE_MARIO);
            mario->sprite->scaleY = gGrowHeights[0] << 4;
            mario->sprite->scaleX = GROW_WIDTHS[0] << 4;
            room->timer = 0;
            break;

        case BRO_GROW_FLAT:
        {
            struct Sprite *sprite = mario->sprite;
            s8 *widths = GROW_WIDTHS;

            sprite->scaleX = widths[room->timer] << 4;
        }

            room->timer += 1 << room->fastMoves;
            if ((u16)room->timer < GROW_FRAMES)
                break;

            luigi->action = mario->action = BRO_GROW_STRETCH;
            luigi->state = OBJ_STATE_STILL;
            room->timer = 0;
            room->pauseTimer = 0;
            luigi->followsFloor = 0;
            break;

        case BRO_GROW_STRETCH:
            mario->sprite->scaleY = gGrowHeights[room->timer] << 4;
            if (mario->sprite->scaleY >= FIXED(1))
                mario->spriteOfsY = 0;
            if ((u16)room->timer < GROW_FRAMES)
                room->timer += 1 << room->fastMoves;

            room->pauseTimer += PIXELS(4) << room->fastMoves;
            if (room->pauseTimer < PIXELS(18))
                break;

            luigi->action = mario->action = BRO_GROW_SETTLE;
            luigi->state = OBJ_STATE_PLAY;
            luigi->sprite->animSpeed = -(room->animSpeed << room->fastMoves);
            luigi->followsFloor = 1;
            break;

        case BRO_GROW_SETTLE:
            mario->sprite->scaleY = gGrowHeights[room->timer] << 4;
            if (mario->sprite->scaleY >= FIXED(1))
                mario->spriteOfsY = 0;

            if (luigi->state == OBJ_STATE_STILL)
            {
                if (!room->noCombos)
                {
                    s32 headZ = OBJ_Z(mario) - luigi->posZ;

                    if (luigi->zOffset <= headZ)
                    {
                        luigi->zOffset = headZ;
                        luigi->jumpFrame = -1;
                    }
                }
            }
            else if (room->timer == 14)
            {
                luigi->state = OBJ_STATE_STILL;
                bro_set_sprite(luigi, BRO_SPRITE_LUIGI);
                luigi->shadowOnGround = 0;
                obj_jump_at_speed(luigi, 0, -1, -1);
                luigi->jumpStartZ = mario->posZ;
            }

            if ((u16)room->timer < GROW_FRAMES)
            {
                room->timer += 1 << room->fastMoves;
                if ((u16)room->timer < GROW_FRAMES)
                    break;
            }

            if (luigi->jumpFrame != -1)
                break;

            luigi->state = OBJ_STATE_TURN_WALK;
            BROS_SET_WALK_SPEED(room, room->walkSpeed);
            mario->sprite->scaleY = FIXED(1);
            mario->spriteOfsY = 0;

            if (room->front->index == 0 && !room->noCombos)
            {
                luigi->followsFloor = 0;
                obj_start_straight_move(luigi, MOVE_BY_SPEED, 0, TO_PIXELS(mario->posX),
                                        TO_PIXELS(mario->posY), TO_PIXELS(OBJ_Z(mario)), room->walkSpeed);
            }

            luigi->action = mario->action = BRO_GROW_BACK;
            break;

        case BRO_GROW_BACK:
            if (BRO_IS_CLEAR(room, luigi))
            {
                BRO_STOP_ON_PIXEL(luigi);

                luigi->u.bro.button->actionSet = mario->u.bro.button->actionSet = ACTIONS_NORMAL;
                luigi->action = mario->action = ACTION_STAND;
                luigi->u.bro.joined = mario->u.bro.joined = 0;
                luigi->u.bro.busy = mario->u.bro.busy = 0;
                BRO_STAND_ON_FLOOR(luigi);
                mario->u.bro.mini = 0;
                room->flying = 0;
                room->inAction = 0;
                room->maySwitch = 1;
                room->pairMove = PAIR_MOVE_NONE;
                room->resumesPairMove = 0;
                bro_settle_on_floor(luigi, room->entries, 0, 0);
                bros_line_up(room, 0);

                if (luigi->zOffset < 0)
                    luigi->zOffset = 0;
            }
            else
            {
                BRO_WALK_ON(room, luigi);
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
                play_sound(SOUND_SHRINK, -1);
        }
        else if (room->back->action >= BRO_GROW_SWING && room->back->action <= BRO_GROW_SETTLE)
        {
            if (--room->soundTimer == 0)
                play_sound(SOUND_HAMMER_FLATTENS, -1);
        }
    }
}
