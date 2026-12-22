/* Pair start for state 0x6C and the step for states 0x6C to 0x76. */

#include "global.h"
#include "struct/room.h"
#include "struct/vtable.h"
#include "struct/stack_arg.h"
#include "field/map_loader.h"
#include "field/pair_steps.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "scene/pair_frame.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "field/obj_tile_collide.h"
#include "scene/entity_update.h"
#include "scene/scene_obj_state.h"
#include "system/agb_main.h"
#include "field/obj_move.h"
#include "field/pair_state_6c_76.h"
#include "struct/map_tile.h"
#include "globals.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "struct/bro_slot.h"

/* A row of gRomCellRecord: at `tick` load record `rec` and show `value`. */
struct CellRecord
{
    u16 tick;
    u16 rec;
    u16 value;
} __attribute__((packed, aligned(2)));

enum MoveKind
{
    MOVE_BY_SPEED = 1,  /* a fixed step every frame */
    MOVE_BY_FRAMES = 2, /* arrive after a fixed number of frames */
};

u8 try_engage_pair(void *obj, void *sub, u8 engage, u8 zoneFlag, ByteArg flag2);
extern struct CellRecord gRomCellRecord[];
extern u16 gRomCellMasks[];

/* Facing, slot shift and animation step for A at the start of a pair state. */
static inline void pair_start_anim(struct Room *obj)
{
    update_pair_facing(obj, 1, 1);
    obj_shift_state_slots(obj->subA);
    advance_anim_frame(obj, obj->subA, 0, 0);
}

/*
 * A and B start state 0x6C: both frame bytes become 0x0C, B gets its aux sprite, A object id
 * 0x104D and B 0x1026 (sprite mode 4), A's sprite +0x20 and +0x239 become 8, the pair action
 * becomes 5 and slot 0x157 is set.
 */
void pair_begin_state_6c(struct Room *obj)
{
    pair_start_anim(obj);
    obj->subB->u.bro.slot->actionSet = obj->subA->u.bro.slot->actionSet = ACTIONS_DASH;
    obj->subB->action = obj->subA->action = BRO_DASH_CHARGE;
    obj->subB->u.bro.busy = obj->subA->u.bro.busy = 1;
    obj->subB->u.bro.joined = obj->subA->u.bro.joined = 1;
    obj->subB->u.bro.onTileCorners = 1;
    bro_attach_glow(obj->subB, 2);
    obj->timer26E = 0;
    obj->maySwitch = 0;
    obj->inAction = 1;
    obj->subA->state = 4;
    bro_set_sprite(obj->subA, 0x104D);
    obj->subB->state = 4;
    bro_set_sprite(obj->subB, 0x1026);
    obj->subA->animSpeed = obj->subA->sprite->animSpeed = 8;
    obj->pairMove = PAIR_MOVE_5;
    play_sound(0x157, -1);
}

/* Plays sound `id` on the default slot. */
static inline void play_pair_sound(u32 id)
{
    play_sound(id, -1);
}

/* Pair states 0x6C-0x76: both parts step, then part B's state picks how the step ends (mode). */
void pair_state_6c_76_step(struct Room *obj)
{
    u32 moved;
    u32 mode;
    u8 zero;

    moved = 0;
    if (obj->entering)
    {
        obj->subA->stoppedByTiles = 0;
        obj->subB->stoppedByTiles = 0;
    }

    switch (obj->subA->action)
    {
    case BRO_DASH_CHARGE:
    case BRO_DASH_THROW:
    case BRO_DASH_FLAME:
    case BRO_DASH_CRASH:
    case BRO_DASH_CRASH_PAUSE:
        break;
    case BRO_DASH_SPEED_UP:
    case BRO_DASH_RUN:
    case BRO_DASH_SLOW_DOWN:
        if (obj->subA->u.bro.busy)
            break;
    case BRO_DASH_FALL:

        set_dir_and_offsets(obj, obj->subA->heading);
        child_forward_obj_step_motion(obj->subA, obj->entries);
        moved = 1;
        break;
    }

    if (obj->entering)
    {
        update_sub_bounds(obj);
        if (!obj->subA->u.bro.offMap)
            update_linked_pos(obj->subA, obj->entries, 0, 1);
        queue_sub_motion(obj);
    }
    else
    {
        struct FieldObj **slotA = &obj->subA;

        pair_call_entry_routine(obj, *slotA);
        obj_check_move_end(*slotA);
        OBJ_CALL(*slotA, stepTowardGoal);
        if (moved)
        {
            s32 idx;

            snap_to_tile_edge(*slotA);
            update_linked_pos(*slotA, obj->entries, 0, 0);
            idx = obj_link_index(*slotA);
            if (idx >= 0)
            {
                u32 linked = obj->linksReported;
                s32 bit = 1 << idx;

                if (!(linked & bit))
                {
                    layer3_entries_by_attr(obj->map, idx);
                    obj->linksReported |= bit;
                    play_pair_sound(0x53);
                }
            }
            queue_sub_motion(obj);

            if (obj->subA->u.bro.canTurn)
                update_facing_bits(obj->subA);
        }
        else
        {
            if ((s16)(*slotA)->action == BRO_DASH_LANDED)
                update_linked_pos(*slotA, obj->entries, 0, 0);
        }
    }

    if (((obj->subA->action >= BRO_DASH_SPEED_UP && obj->subA->action <= BRO_DASH_SLOW_DOWN) ||
         obj->subA->action == BRO_DASH_LANDED) &&
        obj->subA->jumpFrame >= 0)
    {
        obj->subA->state = 3;
        obj->subA->action = BRO_DASH_FALL;
        bro_set_sprite(obj->subA, 0x1002);

        obj->subB->followsFloor = 1;
        unlink_d54(obj->subB->u.bro.attached);
    }

    {
        struct FieldObj *a = obj->subA;

        if (a->action == BRO_DASH_FALL && a->jumpFrame == -1)
        {
            a->speedY = 0;
            a->speedX = 0;
            obj->subA->action = BRO_DASH_LANDED;
        }
    }

    switch (obj->subB->action)
    {
    case BRO_DASH_CHARGE:
    case BRO_DASH_THROW:
    case BRO_DASH_FLAME:
    case BRO_DASH_CRASH:
    case BRO_DASH_CRASH_PAUSE:
        break;
    case BRO_DASH_SPEED_UP:
    case BRO_DASH_RUN:
    case BRO_DASH_SLOW_DOWN:
    case BRO_DASH_FALL:
        anchor_frame_update(obj);
        child_forward_obj_step_motion(obj->subB, obj->entries);
        break;
    }

    if (obj->entering)
    {
        if (!obj->subB->u.bro.offMap)
            update_linked_pos(obj->subB, obj->entries, 0, 1);
    }
    else
    {
        struct FieldObj **slotB = &obj->subB;

        pair_call_entry_routine(obj, *slotB);
        obj_check_move_end(*slotB);
        OBJ_CALL(*slotB, stepTowardGoal);
        update_linked_pos(*slotB, obj->entries, 0, 0);
        sync_mode_353(obj);
        if (obj->subA->action <= BRO_DASH_CRASH_PAUSE && obj->subA->jumpFrame == -1)
            (*slotB)->jumpFrame = obj->subA->jumpFrame;
    }

    mode = 0;
    switch (obj->subB->action)
    {
    case BRO_DASH_CHARGE:
        if (obj->timer26E < 60)
        {
            struct CellRecord *row;
            u32 i;

            obj->timer26E++;
            row = gRomCellRecord;
            for (i = 0; i < 4; i++, row++)
            {
                if (row->tick == obj->timer26E)
                {
                    obj_load_record(obj->subB->u.bro.attached, row->rec, 0, NULL, 0);
                    obj->subA->animSpeed = obj->subA->sprite->animSpeed = row->value;
                    if (obj->timer26E == 59)
                    {
                        sound_stop_song(0x157);
                        play_pair_sound(0x158);
                    }
                }
            }
        }
        if (obj->fastMoves)
        {
            mode = 3;
            break;
        }

        if (obj->keys->held & obj->subB->u.bro.slot->button)
            break;
        if (obj->timer26E < 60)
        {
            sound_stop_song(0x157);
            mode = 3;
            break;
        }
        sound_stop_song(0x158);
        obj->subB->action = obj->subA->action = BRO_DASH_THROW;
        OBJ_CALL(obj->subB, syncFacing, 1);
        obj->subB->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        play_sound(0x9C, -1);
        break;

    case BRO_DASH_THROW:

        if (!obj->subB->sprite->flags.bits.animDone)
            break;
        obj->subB->state = 0;
        obj->subB->action = obj->subA->action = BRO_DASH_FLAME;
        obj_load_record(obj->subB->u.bro.attached, 5, 0, NULL, 0);
        obj->subB->u.bro.attached->flags.bits.mode = ANIM_HOLD_LAST;
        break;

    case BRO_DASH_FLAME:
    {
        struct FieldObj *b = obj->subB;
        struct FieldObj *a;

        if (b->u.bro.attached->anim != 5)
            break;
        if (!b->u.bro.attached->flags.bits.animDone)
            break;
        a = obj->subA;
        b->moveSpeed = a->moveSpeed = 0x100;
        b->walkSpeed = a->walkSpeed = 0x100;
        obj->subB->u.bro.busy = obj->subA->u.bro.busy = 0;
        obj->timer26E = 4;
        obj->subA->action = obj->subB->action = BRO_DASH_SPEED_UP;
        pair_turn_and_sample(obj, 0);
        obj->subB->state = 4;
        obj_load_record(obj->subB->u.bro.attached, 7, 0, NULL, 0);
        bro_set_sprite(obj->subA, 0x104E);
        bro_set_sprite(obj->subB, 0x1033);
        obj->flying = 0;

        obj->subA->animSpeed = obj->subA->sprite->animSpeed = obj->animSpeed;
        play_sound(0xDB, -1);
        break;
    }

    case BRO_DASH_SPEED_UP:
    case BRO_DASH_SLOW_DOWN:
    {
        struct FieldObj *a = obj->subA;

        if (a->action <= BRO_DASH_CRASH_PAUSE)
        {
            if (obj->fastMoves)
            {
                struct FieldObj *b = obj->subB;

                b->moveSpeed = a->moveSpeed = 0;
                b->walkSpeed = a->walkSpeed = 0;
                mode = 3;
            }
            else if (--obj->timer26E == 0)
            {
                a = obj->subA;
                a->moveSpeed += (obj->subB->action == BRO_DASH_SPEED_UP ? 0x100 : -0x100) >> obj->underwater;
                {
                    struct FieldObj *a3;

                    {
                        struct FieldObj *b = obj->subB;
                        struct FieldObj *a2;

                        a2 = obj->subA;
                        b->moveSpeed = a2->moveSpeed;
                        b->walkSpeed = a2->walkSpeed = a2->moveSpeed;
                    }

                    a3 = obj->subA;
                    if (a3->moveSpeed <= 0)
                    {
                        struct FieldObj *b2 = obj->subB;

                        b2->moveSpeed = a3->moveSpeed = 0;
                        b2->walkSpeed = a3->walkSpeed = 0;
                        mode = 3;
                    }
                    else if (a3->moveSpeed == (0x400 >> obj->underwater))
                    {
                        a3->action = obj->subB->action = BRO_DASH_RUN;
                    }
                    else
                    {
                        obj->timer26E = 4;
                    }
                }
            }
        }
    }
        /* fallthrough */
    case BRO_DASH_RUN:

        if (obj->subB->jumpFrame >= 0)
        {
            obj->subB->state = 3;
            obj->subB->action = BRO_DASH_FALL;
            bro_set_sprite(obj->subB, 0x1001);
            break;
        }
        if (obj->fastMoves)
        {
            mode = 3;
            break;
        }
        if (obj->phase > ROOM_PLAY)
            break;
        if (obj_test_mode(obj, 4) || obj_test_mode(obj, 1) || obj_test_mode(obj, 2) || obj_test_mode(obj, 3))
            reset_slot_50(obj);

        if (obj->subA->posZ + obj->subA->zOffset == obj->subA->prev.posZ + obj->subA->prev.zOffset &&
            (obj->subA->zOffset == 0 || obj->subA->standingOn != -1) &&
            (obj->subB->zOffset == 0 || obj->subB->standingOn != -1) &&
            (obj->subA->objSides || obj->subA->tileSides) &&
            ((obj->subA->speedX != 0 && obj->subA->speedY != 0) ||
             (obj->subA->posX == obj->subA->prev.posX && obj->subA->posY == obj->subA->prev.posY)))
        {
            s16 state;

            sound_stop_song(0xDB);
            state = obj->subA->action;
            if (state == BRO_DASH_RUN)
            {
                u32 inRange = 0;
                s16 vx = obj->subA->speedX;

                if (vx == 0)
                {
                    s32 dy = obj->subA->posY - obj->subA->prev.posY;

                    if (obj->subA->speedY < 0)
                    {
                        if (dy > obj->subA->speedY)
                            inRange = 1;
                    }
                    else if (dy < obj->subA->speedY)
                        inRange = 1;
                }
                else if (obj->subA->speedY == 0)
                {
                    s32 dx = obj->subA->posX - obj->subA->prev.posX;

                    if (vx < 0)
                    {
                        if (dx > obj->subA->speedX)
                            inRange = 1;
                    }
                    else if (dx < obj->subA->speedX)
                        inRange = 1;
                }

                if (obj->subA->objSides)
                {
                    if (inRange)
                    {
                        if (obj->subA->posX == obj->subA->prev.posX &&
                            obj->subA->posY == obj->subA->prev.posY)
                        {
                            if (obj->entries[obj->subA->u.bro.contactIndex]->type == 5)
                            {
                                obj->subB->action = obj->subA->action = BRO_DASH_CRASH;
                            }
                            else
                                mode = 3;
                        }
                    }
                    else if ((obj->subA->posX == obj->subA->prev.posX && obj->subA->speedX != 0) ||
                             (obj->subA->posY == obj->subA->prev.posY && obj->subA->speedY != 0))
                        mode = 3;
                }
                else
                {
                    if (obj->subA->hitTile->openTop &&
                        obj->subA->hitTile->floor + obj->subA->hitTile->height + obj->subA->hitTile->top <=
                            1U)
                        mode = 3;
                    else if (inRange)
                    {
                        obj->subB->action = obj->subA->action = BRO_DASH_CRASH;
                    }
                    else
                        mode = 3;
                }

                if (obj->subB->action == BRO_DASH_CRASH)
                {
                    bro_set_sprite(obj->subA, 0x1049);
                    unlink_d54(obj->subB->u.bro.attached);
                    obj->subB->dir = obj->subA->dir;
                    obj->subB->posX = obj->subA->posX - (gDirVectors[obj->subA->dir * 2] << 2);
                    obj->subB->posY = obj->subA->posY - (gDirVectors[obj->subA->dir * 2 + 1] << 2);
                    obj->timer26E = 15;
                    obj->timer272 = 8;
                }
            }
            else if (state == BRO_DASH_SPEED_UP)
                mode = 3;
        }
        else if (obj->subB->action == BRO_DASH_RUN)
        {
            u16 mask = obj->keys->held & DPAD_ANY;

            if (mask)
            {
                u16 *row = &gRomCellMasks[obj->subA->dir * 3];
                s32 i;

                for (i = 3; i != 0; i--, row++)
                {
                    if (mask == *row)
                        break;
                }
                if (i == 0)
                    mode = 1;
            }
            if (obj->keys->held & obj->subA->u.bro.slot->button)
                mode = 1;
        }
        if (obj->subB->action <= BRO_DASH_RUN && obj->subA->slopeDir)
            mode = 1;
        break;

    case BRO_DASH_CRASH:
        if (--obj->timer272 == 0)
            play_sound(0x43, -1);
        if (--obj->timer26E != 0)
            break;
        obj->subB->posX = obj->subA->posX - (gDirVectors[obj->subA->dir * 2] << 4);
        obj->subB->posY = obj->subA->posY - (gDirVectors[obj->subA->dir * 2 + 1] << 4);
        obj->subB->action = obj->subA->action = BRO_DASH_CRASH_PAUSE;
        obj->timer26E = 20;
        OBJ_CALL(obj->subA, syncFacing, 1);
        serial_schedule(0, 20, 0);
        break;

    case BRO_DASH_CRASH_PAUSE:
        if (--obj->timer26E != 0)
            break;
        {
            struct FieldObj *b = obj->subB;
            struct FieldObj *a = obj->subA;

            b->moveSpeed = a->moveSpeed = obj->move100;
            b->walkSpeed = a->walkSpeed = obj->move100;
        }
        mode = 3;
        break;

    case BRO_DASH_FALL:

        if (obj->subB->jumpFrame == -1)
            obj->subB->action = BRO_DASH_LANDED;
        break;

    case BRO_DASH_BACK:
    {
        struct FieldObj **slotB = &obj->subB;

        if ((overlaps_entry_lists(obj, *slotB) == 0 &&
             ((*slotB)->zOffset == 0 || (*slotB)->standingOn != -1)) ||
            obj_move_running(*slotB) == 0)
        {
            if (obj_move_running(obj->subB) == 1)
            {
                obj->subB->posX &= ~0xFF;
                obj->subB->posY &= ~0xFF;
            }
            obj_end_move(obj->subB);
            mode = 3;
        }
        else
        {
            obj_step_move(*slotB, obj->entries);
            obj_check_move_end(*slotB);
            update_linked_pos(*slotB, obj->entries, 0, 0);
        }
        break;
    }
    }

    zero = 0;
    if (obj->subA->action <= BRO_DASH_CRASH_PAUSE && obj->subB->action <= BRO_DASH_CRASH_PAUSE)
    {
        try_engage_pair(obj, obj->subA, 1, 1, zero);
        if (FIELD_OBJ_BYTE(obj->subB, 0x35A) & 2)
        {
            obj->subB->u.bro.onTileCorners = obj_tile_corners_check(obj->subB);
            obj->subB->airborne = obj->subB->u.bro.onTileCorners;
        }
    }
    if (obj->subA->action == BRO_DASH_LANDED && obj->subB->action == BRO_DASH_LANDED)
        mode = 3;

    if ((obj->phase <= ROOM_PLAY || obj->phase == ROOM_MENU) && mode != 0)
    {
        if (mode == 1)
        {
            obj->subA->moveSpeed -= 0x100;
            {
                struct FieldObj *b = obj->subB;
                struct FieldObj *a = obj->subA;

                b->moveSpeed = a->moveSpeed;
                b->walkSpeed = a->walkSpeed = a->moveSpeed;
            }
            obj->timer26E = 4;
            obj->subA->action = obj->subB->action = BRO_DASH_SLOW_DOWN;
        }
        else
        {
            {
                struct FieldObj *b = obj->subB;
                struct FieldObj *a;

                a = obj->subA;
                b->moveSpeed = a->moveSpeed = obj->move100;
                b->walkSpeed = a->walkSpeed = obj->move100;
            }

            obj->subB->heading = obj->subB->dir << 5;

            obj->subA->heading = obj->subA->dir << 5;
            obj->subB->state = 3;
            obj->subA->state = 3;
            bro_set_sprite(obj->subB, 0x1001);
            bro_set_sprite(obj->subA, 0x1002);
            unlink_d54(obj->subB->u.bro.attached);

            obj->subA->animSpeed = obj->subA->sprite->animSpeed = obj->animSpeed;
            sound_stop_song(0x158);
            sound_stop_song(0xDB);
            if (!obj->entering && mode == 2)
            {
                obj->subB->followsFloor = 0;

                obj_start_straight_move(obj->subB, MOVE_BY_SPEED, 0, obj->subA->posX / 0x100,
                                        obj->subA->posY / 0x100, obj->subA->posZ / 0x100, obj->move100);
                obj->subB->action = obj->subA->action = BRO_DASH_BACK;
            }
            else
            {
                obj->subB->u.bro.slot->actionSet = obj->subA->u.bro.slot->actionSet = ACTIONS_NORMAL;
                obj->subB->action = obj->subA->action = ACTION_STAND;
                obj->subB->u.bro.busy = obj->subA->u.bro.busy = 0;
                obj->subB->u.bro.joined = obj->subA->u.bro.joined = 0;
                obj->subB->airborne = 0;
                obj->subB->followsFloor = 1;
                obj->subB->u.bro.onTileCorners = 0;
                obj->pairMove = PAIR_MOVE_NONE;
                obj->maySwitch = 1;
                obj->inAction = 0;
                obj->flying = 0;
                if (obj->unk20B_6)
                {
                    obj->unk20B_6 = 0;
                    obj->entering = 0;
                    obj->subA->stoppedByTiles = 1;
                    obj->subB->stoppedByTiles = 1;
                }
                obj->subB->hasShadow = obj->subA->hasShadow = 1;
                pair_turn_and_sample(obj, 0);
            }
        }
    }

    if (obj->subB->action >= BRO_DASH_SPEED_UP && obj->subB->action <= BRO_DASH_SLOW_DOWN)
        obj->subB->sprite->animSpeed = obj->subB->moveSpeed / 16;
    else
        obj->subB->sprite->animSpeed = obj->animSpeed;
}
