/* Pair start for state 0x77 and the push and carry states 0x77 to 0x7F. */

#include "global.h"
#include "struct/room.h"
#include "struct/stack_arg.h"
#include "field/map_loader.h"
#include "field/pair_steps.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "field/obj_boxes.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "field/obj_tile_collide.h"
#include "scene/entity_update.h"
#include "scene/scene_obj_state.h"
#include "system/agb_main.h"
#include "field/obj_move.h"
#include "field/pair_state_77_7f.h"
#include "globals.h"
#include "struct/vtable.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"

/* A key tick of timer26E and the record B loads at that tick. */
struct TimerEntry
{
    u16 tick;
    u16 rec;
};

extern struct TimerEntry gRomTimerTable[];

u8 try_engage_pair(void *obj, void *sub, u8 engage, u8 zoneFlag, ByteArg flag2);

/* Steps the state slots and the animation of A (which bit 0) and/or B (which 2 or 3). */
static inline void pair_shift_advance(struct Room *obj, u8 which)
{
    if (which & 1)
    {
        obj_shift_state_slots(obj->subA);
        advance_anim_frame(obj, obj->subA, 0, 0);
    }
    if (which > 1)
    {
        obj_shift_state_slots(obj->subB);
        advance_anim_frame(obj, obj->subB, obj->together, 0);
    }
}

/* Sync technique: Mario electrifies Luigi, who then does what Mario does. */
void bros_start_sync(struct Room *obj)
{
    u8 *fa;
    u8 *fb;
    u16 zero;

    update_pair_facing(obj, 1, 1);
    pair_shift_advance(obj, 1);

    fb = (u8 *)(obj->subB)->u.bro.slot;
    fa = (u8 *)(obj->subA)->u.bro.slot;
    zero = 0;
    fa[0] = 0xD;
    fb[0] = 0xD;
    obj->subB->action = obj->subA->action = BRO_SYNC_CHARGE;
    obj->subB->u.bro.busy = obj->subA->u.bro.busy = 1;
    obj->subB->u.bro.joined = obj->subA->u.bro.joined = 1;
    obj->subB->airborne = 1;
    obj->subB->followsFloor = 0;
    obj->subB->u.bro.insideObj = 1;
    obj->subB->u.bro.onTileCorners = 1;
    bro_attach_glow(obj->subB, 2);

    obj->unk26A_6 = 0;
    obj->timer26E = zero;
    obj->maySwitch = 0;
    obj->inAction = 1;
    obj->subA->state = 4;
    bro_set_sprite(obj->subA, 0x1034);
    obj->subB->state = 4;
    bro_set_sprite(obj->subB, 0x1040);
    obj->pairMove = PAIR_MOVE_SYNC;
    play_sound(0x87, -1);
}

/* The bro steps on a spot that shows something on layer 3 for the first time. */
static inline void bro_mark_link(struct Room *obj, struct FieldObj *sub)
{
    s32 idx = obj_link_index(sub);

    if (idx >= 0)
    {
        s32 mask;

        if (!(obj->linksReported & (mask = 1 << idx)))
        {
            u32 lo;

            layer3_entries_by_attr(obj->map, idx);
            lo = obj->linksReported;
            obj->linksReported = lo | mask;
            play_sound(0x53, -1);
        }
    }
}

/* One frame of walking in step (BRO_SYNC and on). */
void bros_step_sync(struct Room *obj)
{
    s32 settle;

    if (obj->phase > ROOM_ENTER)
    {
        if ((obj->subA->action >= BRO_SYNC_STAND && obj->subA->action <= BRO_SYNC_WALK) &&
            obj->subB->action > BRO_SYNC_FLAME && obj->subB->action <= BRO_SYNC_WALK)
        {
            u16 ofsX = 0;
            u16 ofsY = 0;
            u8 dir;

            if (!obj->subA->u.bro.busy && obj->keys != NULL)
            {
                u32 code = (obj->keys->held & DPAD_ANY) >> 4;

                dir = gNibbleDirTable[code];
                if (dir != 0xFF)
                {
                    ofsX = gTileCodeOffsets[code * 2];
                    ofsY = gTileCodeOffsets[code * 2 + 1];
                }
            }
            obj->subA->speedX = obj->subB->speedX = ofsX;
            obj->subA->speedY = obj->subB->speedY = ofsY;
            if (ofsX != 0 || ofsY != 0)
            {
                obj->subA->action = obj->subB->action = BRO_SYNC_WALK;
                obj->subA->heading = obj->subB->heading = dir;
            }
            else
            {
                obj->subA->action = obj->subB->action = BRO_SYNC_STAND;
            }
        }
        else if (obj->subA->action == BRO_SYNC_FOLLOW || obj->subB->action == BRO_SYNC_FOLLOW)
        {
            anchor_frame_update(obj);
        }

        child_forward_obj_step_motion(obj->subA, obj->entries);
        child_forward_obj_step_motion(obj->subB, obj->entries);

        if (obj->subA->u.bro.wasInZone || obj->subB->u.bro.wasInZone)
        {
            obj->subA->u.bro.wasInZone = obj->subB->u.bro.wasInZone = 1;
        }
        {
            u8 zero = 0;
            u8 engaged;

            engaged = try_engage_pair(obj, obj->subA, obj->subA->action == BRO_SYNC_WALK, 1, zero);
            if (engaged == 0)
                try_engage_pair(obj, obj->subB, obj->subA->action == BRO_SYNC_WALK, 1, engaged);
        }
        {
            struct FieldObj *lead;
            struct FieldObj *follow;
            s32 x;
            s32 y;

            if (obj->subB->action == BRO_SYNC_FALL || obj->subB->action > BRO_SYNC_FOLLOW)
            {
                lead = obj->subB;
                follow = obj->subA;
            }
            else
            {
                lead = obj->subA;
                follow = obj->subB;
            }
            x = lead->posX;
            y = lead->posY;
            bro_resolve_contacts(obj, lead);
            obj_check_move_end(lead);
            obj_check_move_end(follow);
            OBJ_CALL(lead, stepTowardGoal);
            follow->posX -= x - lead->posX;
            follow->posY -= y - lead->posY;
            x = follow->posX;
            y = follow->posY;
            bro_resolve_contacts(obj, follow);
            OBJ_CALL(follow, stepTowardGoal);
            if (follow->action == BRO_SYNC_FOLLOW && HIT_TILE(follow))
            {
                follow->posX = lead->posX;
                follow->posY = lead->posY;
            }
            else
            {
                lead->posX -= x - follow->posX;
                lead->posY -= y - follow->posY;
            }
        }
        update_linked_pos(obj->subA, obj->entries, 0, 0);
        update_linked_pos(obj->subB, obj->entries, 0, 0);
        bro_mark_link(obj, obj->subA);
        bro_mark_link(obj, obj->subB);
    }
    /* A part in 0x7C whose entry is gone ends its move (0x7E); one in 0x7D that found an entry
       goes back to 0x7C and stops. */
    settle = 0;

    switch (obj->subA->action)
    {
    case BRO_SYNC_FALL:
        if (obj->subA->jumpFrame == -1)
            obj->subA->action = BRO_SYNC_LANDED;
        else if (obj->subB->action == BRO_SYNC_FOLLOW)
            queue_sub_motion(obj);
        break;
    case BRO_SYNC_FOLLOW:
        if (obj->subA->jumpFrame >= 0)
        {
            struct FieldObj *a2;

            obj->subA->action = BRO_SYNC_FALL;
            a2 = obj->subA;
            a2->speedY = settle;
            a2->speedX = settle;
        }
        break;
    }

    switch (obj->subB->action)
    {
    case BRO_SYNC_FALL:
        if (obj->subB->jumpFrame == -1)
            obj->subB->action = BRO_SYNC_LANDED;
        else if (obj->subA->action == BRO_SYNC_FOLLOW)
            queue_sub_motion(obj);
        break;
    case BRO_SYNC_FOLLOW:
        if (obj->subB->jumpFrame >= 0)
        {
            struct FieldObj *b2;

            obj->subB->action = BRO_SYNC_FALL;
            b2 = obj->subB;
            b2->speedY = 0;
            b2->speedX = 0;
        }
        break;
    }

    if (obj->subA->action == BRO_SYNC_LANDED && obj->subB->action == BRO_SYNC_LANDED)
    {
        settle = 2;
    }
    else if (obj->subA->slopeDir || obj->subB->slopeDir)
    {
        settle = 2;
    }
    else if (obj->phase <= ROOM_PLAY)
    {
        switch (obj->subB->action)
        {
        case BRO_SYNC_CHARGE:
            if (obj->timer26E <= 0x3B)
            {
                struct TimerEntry *entry;
                u32 i;

                obj->timer26E++;
                entry = gRomTimerTable;
                for (i = 0; i < 4; i++, entry++)
                {
                    if (entry->tick == obj->timer26E)
                    {
                        obj_load_record(obj->subB->u.bro.attached, entry->rec, 0, NULL, 0);
                        if (obj->timer26E == 0x3B)
                        {
                            sound_stop_song(0x87);
                            play_sound(0x156, -1);
                        }
                    }
                }
            }
            if (obj->fastMoves)
            {
                settle = 2;
                break;
            }

            if (obj->keys->held & obj->subB->u.bro.slot->button)
                break;
            if (obj->timer26E <= 0x3B)
            {
                sound_stop_song(0x87);
                settle = 2;
                break;
            }
            sound_stop_song(0x156);
            obj->subB->action = obj->subA->action = BRO_SYNC_THROW;
            OBJ_CALL(obj->subB, syncFacing, 1);
            obj->subB->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            play_sound(0xDA, -1);
            break;
        case BRO_SYNC_THROW:

            if (!obj->subB->sprite->flags.bits.animDone)
                break;
            obj->subB->state = 0;
            obj->subB->action = obj->subA->action = BRO_SYNC_FLAME;
            obj_load_record(obj->subB->u.bro.attached, 5, 0, NULL, 0);
            obj->subB->u.bro.attached->flags.bits.mode = ANIM_HOLD_LAST;
            break;
        case BRO_SYNC_FLAME:
        {
            struct FieldObj **slotB = &obj->subB;
            struct FieldObj **entry;
            s32 i;

            if ((*slotB)->u.bro.attached->anim != 5)
                break;
            if (!(*slotB)->u.bro.attached->flags.bits.animDone)
                break;
            (*slotB)->u.bro.busy = obj->subA->u.bro.busy = 0;
            obj->subA->action = (*slotB)->action = BRO_SYNC_STAND;
            pair_turn_and_sample(obj, 0);
            obj->subA->state = 1;
            (*slotB)->state = 2;
            obj_load_record((*slotB)->u.bro.attached, 6, 0, NULL, 0);
            bro_set_sprite(obj->subA, 0x1035);
            bro_set_sprite(*slotB, 0x104C);
            obj->timer26E = 0xF0;
            (*slotB)->u.bro.onTileCorners = obj_tile_corners_check(*slotB);
            (*slotB)->airborne = (*slotB)->u.bro.onTileCorners;
            entry = &obj->entries[2];
            for (i = 0; i < obj->entryCount - 2; i++, entry++)
            {
                if (objects_overlap(obj->subB, *entry))
                    break;
            }
            if (i == obj->entryCount - 2)
                obj->subB->u.bro.insideObj = 0;
            obj->flying = 0;
            break;
        }
        case BRO_SYNC_STAND:
        case BRO_SYNC_WALK:
        {
            struct FieldObj **slotB;

            if (obj->phase <= ROOM_ENTER)
                break;
            if (obj_test_mode(obj, 4) || obj_test_mode(obj, 0) || obj_test_mode(obj, 1) ||
                obj_test_mode(obj, 2) || obj_test_mode(obj, 3))
                reset_slot_50(obj);

            if (obj->subA->jumpFrame >= 0)
            {
                obj->subA->action = BRO_SYNC_FALL;
            }
            else if (obj->subB->jumpFrame >= 0)
            {
                pair_turn_and_sample(obj, 1);
                obj->subA->action = BRO_SYNC_FOLLOW;
                obj->catchUp = 1;
            }
            if (obj->subB->jumpFrame >= 0)
            {
                obj->subB->action = BRO_SYNC_FALL;
            }
            else if (obj->subA->jumpFrame >= 0)
            {
                if (obj_tile_corners_check(obj->subB))
                {
                    obj->subB->posX = obj->subA->posX;
                    obj->subB->posY = obj->subA->posY;
                    obj->subB->posZ = obj->subA->posZ;
                    obj->subB->zOffset = obj->subA->zOffset;
                }
                pair_turn_and_sample(obj, 0);
                obj->subB->action = BRO_SYNC_FOLLOW;
                obj->catchUp = 1;
            }

            slotB = &obj->subB;
            if ((*slotB)->zOffset == 0)
                (*slotB)->followsFloor = 1;
            if (FIELD_OBJ_BYTE(*slotB, 0x35A) & 2)
            {
                (*slotB)->u.bro.onTileCorners = obj_tile_corners_check(*slotB);
                (*slotB)->airborne = (*slotB)->u.bro.onTileCorners;
            }
            if ((*slotB)->u.bro.insideObj)
            {
                struct FieldObj **entry = &obj->entries[2];
                s32 i;

                for (i = 0; i < obj->entryCount - 2; i++, entry++)
                {
                    if (objects_overlap(obj->subB, *entry))
                        break;
                }
                if (i == obj->entryCount - 2)
                    obj->subB->u.bro.insideObj = 0;
            }

            if (obj->subA->action > BRO_SYNC_WALK || obj->subB->action > BRO_SYNC_WALK)
            {
                slotB = &obj->subB;
                bro_set_sprite(*slotB, 0x1002);
                bro_set_sprite(obj->subA, 0x1001);
                (*slotB)->state = 2;
                obj->subA->state = 2;
                unlink_d54((*slotB)->u.bro.attached);
                (*slotB)->followsFloor = 1;
                {
                    struct FieldObj *a = obj->subA;
                    struct FieldObj *b = *slotB;
                    b->speedY = 0;
                    b->speedX = 0;
                    a->speedY = 0;
                    a->speedX = 0;
                }
                sound_stop_song(0xDA);
                break;
            }
            if (!obj->unk26A_6)
                obj->timer26E--;
            if (!obj->fastMoves && obj->timer26E > 0)
                break;
            settle = 2;
            break;
        }
        case BRO_SYNC_BACK:
        {
            struct FieldObj **slotB = &obj->subB;

            if (!((overlaps_entry_lists(obj, *slotB) ||
                   ((*slotB)->zOffset != 0 && (*slotB)->standingOn == -1)) &&
                  obj_move_running(*slotB)))
            {
                if (obj_move_running(obj->subB) == 1)
                {
                    obj->subB->posX &= ~0xFF;
                    obj->subB->posY &= ~0xFF;
                }
                obj_end_move(obj->subB);
                settle = 2;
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
    }

    if (settle != 0)
    {
        struct FieldObj *b0 = obj->subB;
        struct FieldObj *a0 = obj->subA;

        b0->moveSpeed = a0->moveSpeed = obj->move100;
        b0->walkSpeed = a0->walkSpeed = obj->move100;
        obj->subB->heading = obj->subB->dir << 5;
        obj->subA->heading = obj->subA->dir << 5;
        obj->subB->state = 3;
        obj->subA->state = 3;
        bro_set_sprite(obj->subB, 0x1002);
        bro_set_sprite(obj->subA, 0x1001);
        unlink_d54(obj->subB->u.bro.attached);
        sound_stop_song(0x156);
        sound_stop_song(0xDA);
        if (settle == 1)
        {
            obj->subB->followsFloor = 0;
            obj->subA->speedX = obj->subB->speedX = 0;
            obj->subA->speedY = obj->subB->speedY = 0;
            obj_start_straight_move(obj->subB, 1, 0, obj->subA->posX / 0x100, obj->subA->posY / 0x100,
                                    (obj->subA->posZ + obj->subA->zOffset) / 0x100, obj->move100);
            obj->subB->action = obj->subA->action = BRO_SYNC_BACK;
        }
        else
        {
            u8 *fb = (u8 *)obj->subB->u.bro.slot;

            obj->subA->u.bro.slot->actionSet = ACTIONS_NORMAL;
            fb[0] = 0;
            obj->subB->action = obj->subA->action = ACTION_STAND;
            obj->subB->u.bro.busy = obj->subA->u.bro.busy = 0;
            obj->subB->u.bro.joined = obj->subA->u.bro.joined = 0;
            obj->subB->airborne = 0;
            obj->subB->followsFloor = 1;
            obj->subB->u.bro.insideObj = 0;
            obj->subB->u.bro.onTileCorners = 0;
            obj->pairMove = PAIR_MOVE_NONE;
            obj->inAction = 0;
            obj->maySwitch = 1;
            obj->flying = 0;
            pair_turn_and_sample(obj, 0);
        }
    }
}
