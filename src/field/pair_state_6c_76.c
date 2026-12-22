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
#include "struct/bro_button.h"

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

u8 bro_check_exit(void *obj, void *sub, u8 engage, u8 zoneFlag, ByteArg flag2);
extern struct CellRecord gRomCellRecord[];
extern u16 gRomCellMasks[];

/* Facing, slot shift and animation step for A at the start of a pair state. */
static inline void pair_start_anim(struct Room *obj)
{
    bros_stop(obj, 1, 1);
    bro_restore_action_set(obj->front);
    bro_update_button(obj, obj->front, 0, 0);
}

/* Dash technique: Luigi burns Mario, who runs off. */
void bros_start_dash(struct Room *obj)
{
    pair_start_anim(obj);
    obj->back->u.bro.button->actionSet = obj->front->u.bro.button->actionSet = ACTIONS_DASH;
    obj->back->action = obj->front->action = BRO_DASH_CHARGE;
    obj->back->u.bro.busy = obj->front->u.bro.busy = 1;
    obj->back->u.bro.joined = obj->front->u.bro.joined = 1;
    obj->back->u.bro.onTileCorners = 1;
    bro_attach_glow(obj->back, 2);
    obj->timer = 0;
    obj->maySwitch = 0;
    obj->inAction = 1;
    obj->front->state = 4;
    bro_set_sprite(obj->front, 0x104D);
    obj->back->state = 4;
    bro_set_sprite(obj->back, 0x1026);
    obj->front->animSpeed = obj->front->sprite->animSpeed = 8;
    obj->pairMove = PAIR_MOVE_DASH;
    play_sound(0x157, -1);
}

/* Plays sound `id` on the default slot. */
static inline void play_pair_sound(u32 id)
{
    play_sound(id, -1);
}

/* One frame of the dash (BRO_DASH and on). */
void bros_step_dash(struct Room *obj)
{
    u32 moved;
    u32 mode;
    u8 zero;

    moved = 0;
    if (obj->entering)
    {
        obj->front->stoppedByTiles = 0;
        obj->back->stoppedByTiles = 0;
    }

    switch (obj->front->action)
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
        if (obj->front->u.bro.busy)
            break;
    case BRO_DASH_FALL:

        front_bro_set_heading(obj, obj->front->heading);
        bro_step_motion(obj->front, obj->entries);
        moved = 1;
        break;
    }

    if (obj->entering)
    {
        bros_check_on_map(obj);
        if (!obj->front->u.bro.offMap)
            bro_settle_on_floor(obj->front, obj->entries, 0, 1);
        bros_extend_trail(obj);
    }
    else
    {
        struct FieldObj **slotA = &obj->front;

        bro_resolve_room_contacts(obj, *slotA);
        obj_check_move_end(*slotA);
        OBJ_CALL(*slotA, stopAtTiles);
        if (moved)
        {
            s32 idx;

            bro_slip_around_corner(*slotA);
            bro_settle_on_floor(*slotA, obj->entries, 0, 0);
            idx = obj_link_on_floor(*slotA);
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
            bros_extend_trail(obj);

            if (obj->front->u.bro.canTurn)
                bro_update_slowdown(obj->front);
        }
        else
        {
            if ((s16)(*slotA)->action == BRO_DASH_LANDED)
                bro_settle_on_floor(*slotA, obj->entries, 0, 0);
        }
    }

    if (((obj->front->action >= BRO_DASH_SPEED_UP && obj->front->action <= BRO_DASH_SLOW_DOWN) ||
         obj->front->action == BRO_DASH_LANDED) &&
        obj->front->jumpFrame >= 0)
    {
        obj->front->state = 3;
        obj->front->action = BRO_DASH_FALL;
        bro_set_sprite(obj->front, 0x1002);

        obj->back->followsFloor = 1;
        unlink_d54(obj->back->u.bro.attached);
    }

    {
        struct FieldObj *a = obj->front;

        if (a->action == BRO_DASH_FALL && a->jumpFrame == -1)
        {
            a->speedY = 0;
            a->speedX = 0;
            obj->front->action = BRO_DASH_LANDED;
        }
    }

    switch (obj->back->action)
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
        back_bro_follow_trail(obj);
        bro_step_motion(obj->back, obj->entries);
        break;
    }

    if (obj->entering)
    {
        if (!obj->back->u.bro.offMap)
            bro_settle_on_floor(obj->back, obj->entries, 0, 1);
    }
    else
    {
        struct FieldObj **slotB = &obj->back;

        bro_resolve_room_contacts(obj, *slotB);
        obj_check_move_end(*slotB);
        OBJ_CALL(*slotB, stopAtTiles);
        bro_settle_on_floor(*slotB, obj->entries, 0, 0);
        back_bro_update_slowdown(obj);
        if (obj->front->action <= BRO_DASH_CRASH_PAUSE && obj->front->jumpFrame == -1)
            (*slotB)->jumpFrame = obj->front->jumpFrame;
    }

    mode = 0;
    switch (obj->back->action)
    {
    case BRO_DASH_CHARGE:
        if (obj->timer < 60)
        {
            struct CellRecord *row;
            u32 i;

            obj->timer++;
            row = gRomCellRecord;
            for (i = 0; i < 4; i++, row++)
            {
                if (row->tick == obj->timer)
                {
                    obj_load_record(obj->back->u.bro.attached, row->rec, 0, NULL, 0);
                    obj->front->animSpeed = obj->front->sprite->animSpeed = row->value;
                    if (obj->timer == 59)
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

        if (obj->keys->held & obj->back->u.bro.button->key)
            break;
        if (obj->timer < 60)
        {
            sound_stop_song(0x157);
            mode = 3;
            break;
        }
        sound_stop_song(0x158);
        obj->back->action = obj->front->action = BRO_DASH_THROW;
        OBJ_CALL(obj->back, syncFacing, 1);
        obj->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        play_sound(0x9C, -1);
        break;

    case BRO_DASH_THROW:

        if (!obj->back->sprite->flags.bits.animDone)
            break;
        obj->back->state = 0;
        obj->back->action = obj->front->action = BRO_DASH_FLAME;
        obj_load_record(obj->back->u.bro.attached, 5, 0, NULL, 0);
        obj->back->u.bro.attached->flags.bits.mode = ANIM_HOLD_LAST;
        break;

    case BRO_DASH_FLAME:
    {
        struct FieldObj *b = obj->back;
        struct FieldObj *a;

        if (b->u.bro.attached->anim != 5)
            break;
        if (!b->u.bro.attached->flags.bits.animDone)
            break;
        a = obj->front;
        b->moveSpeed = a->moveSpeed = 0x100;
        b->walkSpeed = a->walkSpeed = 0x100;
        obj->back->u.bro.busy = obj->front->u.bro.busy = 0;
        obj->timer = 4;
        obj->front->action = obj->back->action = BRO_DASH_SPEED_UP;
        bros_line_up(obj, 0);
        obj->back->state = 4;
        obj_load_record(obj->back->u.bro.attached, 7, 0, NULL, 0);
        bro_set_sprite(obj->front, 0x104E);
        bro_set_sprite(obj->back, 0x1033);
        obj->flying = 0;

        obj->front->animSpeed = obj->front->sprite->animSpeed = obj->animSpeed;
        play_sound(0xDB, -1);
        break;
    }

    case BRO_DASH_SPEED_UP:
    case BRO_DASH_SLOW_DOWN:
    {
        struct FieldObj *a = obj->front;

        if (a->action <= BRO_DASH_CRASH_PAUSE)
        {
            if (obj->fastMoves)
            {
                struct FieldObj *b = obj->back;

                b->moveSpeed = a->moveSpeed = 0;
                b->walkSpeed = a->walkSpeed = 0;
                mode = 3;
            }
            else if (--obj->timer == 0)
            {
                a = obj->front;
                a->moveSpeed += (obj->back->action == BRO_DASH_SPEED_UP ? 0x100 : -0x100) >> obj->underwater;
                {
                    struct FieldObj *a3;

                    {
                        struct FieldObj *b = obj->back;
                        struct FieldObj *a2;

                        a2 = obj->front;
                        b->moveSpeed = a2->moveSpeed;
                        b->walkSpeed = a2->walkSpeed = a2->moveSpeed;
                    }

                    a3 = obj->front;
                    if (a3->moveSpeed <= 0)
                    {
                        struct FieldObj *b2 = obj->back;

                        b2->moveSpeed = a3->moveSpeed = 0;
                        b2->walkSpeed = a3->walkSpeed = 0;
                        mode = 3;
                    }
                    else if (a3->moveSpeed == (0x400 >> obj->underwater))
                    {
                        a3->action = obj->back->action = BRO_DASH_RUN;
                    }
                    else
                    {
                        obj->timer = 4;
                    }
                }
            }
        }
    }
        /* fallthrough */
    case BRO_DASH_RUN:

        if (obj->back->jumpFrame >= 0)
        {
            obj->back->state = 3;
            obj->back->action = BRO_DASH_FALL;
            bro_set_sprite(obj->back, 0x1001);
            break;
        }
        if (obj->fastMoves)
        {
            mode = 3;
            break;
        }
        if (obj->phase > ROOM_PLAY)
            break;
        if (room_test_keys(obj, 4) || room_test_keys(obj, 1) || room_test_keys(obj, 2) ||
            room_test_keys(obj, 3))
            play_buzzer(obj);

        if (obj->front->posZ + obj->front->zOffset == obj->front->prev.posZ + obj->front->prev.zOffset &&
            (obj->front->zOffset == 0 || obj->front->standingOn != -1) &&
            (obj->back->zOffset == 0 || obj->back->standingOn != -1) &&
            (obj->front->objSides || obj->front->tileSides) &&
            ((obj->front->speedX != 0 && obj->front->speedY != 0) ||
             (obj->front->posX == obj->front->prev.posX && obj->front->posY == obj->front->prev.posY)))
        {
            s16 state;

            sound_stop_song(0xDB);
            state = obj->front->action;
            if (state == BRO_DASH_RUN)
            {
                u32 inRange = 0;
                s16 vx = obj->front->speedX;

                if (vx == 0)
                {
                    s32 dy = obj->front->posY - obj->front->prev.posY;

                    if (obj->front->speedY < 0)
                    {
                        if (dy > obj->front->speedY)
                            inRange = 1;
                    }
                    else if (dy < obj->front->speedY)
                        inRange = 1;
                }
                else if (obj->front->speedY == 0)
                {
                    s32 dx = obj->front->posX - obj->front->prev.posX;

                    if (vx < 0)
                    {
                        if (dx > obj->front->speedX)
                            inRange = 1;
                    }
                    else if (dx < obj->front->speedX)
                        inRange = 1;
                }

                if (obj->front->objSides)
                {
                    if (inRange)
                    {
                        if (obj->front->posX == obj->front->prev.posX &&
                            obj->front->posY == obj->front->prev.posY)
                        {
                            if (obj->entries[obj->front->u.bro.contactIndex]->type == 5)
                            {
                                obj->back->action = obj->front->action = BRO_DASH_CRASH;
                            }
                            else
                                mode = 3;
                        }
                    }
                    else if ((obj->front->posX == obj->front->prev.posX && obj->front->speedX != 0) ||
                             (obj->front->posY == obj->front->prev.posY && obj->front->speedY != 0))
                        mode = 3;
                }
                else
                {
                    if (obj->front->hitTile->openTop &&
                        obj->front->hitTile->floor + obj->front->hitTile->height + obj->front->hitTile->top <=
                            1U)
                        mode = 3;
                    else if (inRange)
                    {
                        obj->back->action = obj->front->action = BRO_DASH_CRASH;
                    }
                    else
                        mode = 3;
                }

                if (obj->back->action == BRO_DASH_CRASH)
                {
                    bro_set_sprite(obj->front, 0x1049);
                    unlink_d54(obj->back->u.bro.attached);
                    obj->back->dir = obj->front->dir;
                    obj->back->posX = obj->front->posX - (gDirVectors[obj->front->dir * 2] << 2);
                    obj->back->posY = obj->front->posY - (gDirVectors[obj->front->dir * 2 + 1] << 2);
                    obj->timer = 15;
                    obj->soundTimer = 8;
                }
            }
            else if (state == BRO_DASH_SPEED_UP)
                mode = 3;
        }
        else if (obj->back->action == BRO_DASH_RUN)
        {
            u16 mask = obj->keys->held & DPAD_ANY;

            if (mask)
            {
                u16 *row = &gRomCellMasks[obj->front->dir * 3];
                s32 i;

                for (i = 3; i != 0; i--, row++)
                {
                    if (mask == *row)
                        break;
                }
                if (i == 0)
                    mode = 1;
            }
            if (obj->keys->held & obj->front->u.bro.button->key)
                mode = 1;
        }
        if (obj->back->action <= BRO_DASH_RUN && obj->front->slopeDir)
            mode = 1;
        break;

    case BRO_DASH_CRASH:
        if (--obj->soundTimer == 0)
            play_sound(0x43, -1);
        if (--obj->timer != 0)
            break;
        obj->back->posX = obj->front->posX - (gDirVectors[obj->front->dir * 2] << 4);
        obj->back->posY = obj->front->posY - (gDirVectors[obj->front->dir * 2 + 1] << 4);
        obj->back->action = obj->front->action = BRO_DASH_CRASH_PAUSE;
        obj->timer = 20;
        OBJ_CALL(obj->front, syncFacing, 1);
        serial_schedule(0, 20, 0);
        break;

    case BRO_DASH_CRASH_PAUSE:
        if (--obj->timer != 0)
            break;
        {
            struct FieldObj *b = obj->back;
            struct FieldObj *a = obj->front;

            b->moveSpeed = a->moveSpeed = obj->walkSpeed;
            b->walkSpeed = a->walkSpeed = obj->walkSpeed;
        }
        mode = 3;
        break;

    case BRO_DASH_FALL:

        if (obj->back->jumpFrame == -1)
            obj->back->action = BRO_DASH_LANDED;
        break;

    case BRO_DASH_BACK:
    {
        struct FieldObj **slotB = &obj->back;

        if ((bro_is_stuck(obj, *slotB) == 0 && ((*slotB)->zOffset == 0 || (*slotB)->standingOn != -1)) ||
            obj_move_running(*slotB) == 0)
        {
            if (obj_move_running(obj->back) == 1)
            {
                obj->back->posX &= ~0xFF;
                obj->back->posY &= ~0xFF;
            }
            obj_end_move(obj->back);
            mode = 3;
        }
        else
        {
            obj_step_move(*slotB, obj->entries);
            obj_check_move_end(*slotB);
            bro_settle_on_floor(*slotB, obj->entries, 0, 0);
        }
        break;
    }
    }

    zero = 0;
    if (obj->front->action <= BRO_DASH_CRASH_PAUSE && obj->back->action <= BRO_DASH_CRASH_PAUSE)
    {
        bro_check_exit(obj, obj->front, 1, 1, zero);
        if (FIELD_OBJ_BYTE(obj->back, 0x35A) & 2)
        {
            obj->back->u.bro.onTileCorners = bro_hits_tile(obj->back);
            obj->back->airborne = obj->back->u.bro.onTileCorners;
        }
    }
    if (obj->front->action == BRO_DASH_LANDED && obj->back->action == BRO_DASH_LANDED)
        mode = 3;

    if ((obj->phase <= ROOM_PLAY || obj->phase == ROOM_MENU) && mode != 0)
    {
        if (mode == 1)
        {
            obj->front->moveSpeed -= 0x100;
            {
                struct FieldObj *b = obj->back;
                struct FieldObj *a = obj->front;

                b->moveSpeed = a->moveSpeed;
                b->walkSpeed = a->walkSpeed = a->moveSpeed;
            }
            obj->timer = 4;
            obj->front->action = obj->back->action = BRO_DASH_SLOW_DOWN;
        }
        else
        {
            {
                struct FieldObj *b = obj->back;
                struct FieldObj *a;

                a = obj->front;
                b->moveSpeed = a->moveSpeed = obj->walkSpeed;
                b->walkSpeed = a->walkSpeed = obj->walkSpeed;
            }

            obj->back->heading = obj->back->dir << 5;

            obj->front->heading = obj->front->dir << 5;
            obj->back->state = 3;
            obj->front->state = 3;
            bro_set_sprite(obj->back, 0x1001);
            bro_set_sprite(obj->front, 0x1002);
            unlink_d54(obj->back->u.bro.attached);

            obj->front->animSpeed = obj->front->sprite->animSpeed = obj->animSpeed;
            sound_stop_song(0x158);
            sound_stop_song(0xDB);
            if (!obj->entering && mode == 2)
            {
                obj->back->followsFloor = 0;

                obj_start_straight_move(obj->back, MOVE_BY_SPEED, 0, obj->front->posX / 0x100,
                                        obj->front->posY / 0x100, obj->front->posZ / 0x100, obj->walkSpeed);
                obj->back->action = obj->front->action = BRO_DASH_BACK;
            }
            else
            {
                obj->back->u.bro.button->actionSet = obj->front->u.bro.button->actionSet = ACTIONS_NORMAL;
                obj->back->action = obj->front->action = ACTION_STAND;
                obj->back->u.bro.busy = obj->front->u.bro.busy = 0;
                obj->back->u.bro.joined = obj->front->u.bro.joined = 0;
                obj->back->airborne = 0;
                obj->back->followsFloor = 1;
                obj->back->u.bro.onTileCorners = 0;
                obj->pairMove = PAIR_MOVE_NONE;
                obj->maySwitch = 1;
                obj->inAction = 0;
                obj->flying = 0;
                if (obj->dashesIn)
                {
                    obj->dashesIn = 0;
                    obj->entering = 0;
                    obj->front->stoppedByTiles = 1;
                    obj->back->stoppedByTiles = 1;
                }
                obj->back->hasShadow = obj->front->hasShadow = 1;
                bros_line_up(obj, 0);
            }
        }
    }

    if (obj->back->action >= BRO_DASH_SPEED_UP && obj->back->action <= BRO_DASH_SLOW_DOWN)
        obj->back->sprite->animSpeed = obj->back->moveSpeed / 16;
    else
        obj->back->sprite->animSpeed = obj->animSpeed;
}
