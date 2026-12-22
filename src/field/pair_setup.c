/* Reset, frame shift and target probe for the pair's sub-parts, and the A1/B2 state step. */

#include "global.h"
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

struct Lo3BitsU
{
    u32 lo3 : 3;
    u32 rest : 5;
} __attribute__((packed));

static inline void set_bit1_26A(struct Room *obj, u32 v)
{
    obj->unk26A_1 = v;
}

/* Steps the state slots and the animation of A (bit 0) and/or B (bit 1). */
static inline void pair_shift_advance(struct Room *obj, u32 which)
{
    if ((which & 1) != 0)
    {
        obj_shift_state_slots(obj->subA);
        advance_anim_frame(obj, obj->subA, 0, 0);
    }
    if ((which & 2) != 0)
    {
        obj_shift_state_slots(obj->subB);
        advance_anim_frame(obj, obj->subB, obj->together, 0);
    }
}

/* Resets the pair object's two sub-objects (subA and subB) to their starting animations, ids, flags and
 * positions, and clears the pair's own state. */
void reset_sub_pair(struct Room *obj)
{
    struct BroSlot *slotB;
    update_pair_facing(obj, 1, 1);
    slotB = obj->subB->u.bro.slot;
    obj->subA->u.bro.slot->actionSet = 0x13;
    slotB->actionSet = 0x13;
    {
        struct FieldObj *sub1 = obj->subB;
        obj->subA->action = 0xA1;
        sub1->action = 0xA1;
    }
    {
        struct FieldObj *sub1 = obj->subB;
        obj->subA->u.bro.joined = 1;
        sub1->u.bro.joined = 1;
    }
    {
        struct FieldObj *sub1 = obj->subB;
        obj->subA->state = 1;
        sub1->state = 1;
    }
    obj_set_id(obj->subB, 0x1037);
    obj_set_id(obj->subA, 0x104F);
    obj_refresh_anim_state(obj->subB, 1, 1, -1);
    obj_refresh_anim_state(obj->subA, 1, 2, -1);
    {
        struct FieldObj *sub1 = obj->subB;
        obj->subA->stoppedByTiles = 0;
        sub1->stoppedByTiles = 0;
    }
    obj->subA->speedX = 0x99;
    obj->subA->speedY = 0;
    obj->subA->cellX = obj->subA->cellY = obj->subB->cellX = obj->subB->cellY = -1;
    obj->subB->depthLayer = 0xe;
    obj->timer26E = 0;
    obj->turned = 0;
    obj->turnSpeed = 0;
    obj->turnAngle = 0;
    obj->braking = 0;
    obj->frontBro = 2;
    obj->pairMove = PAIR_MOVE_7;
    set_slot_value(0x59, -1);
}

/* Sets the pair into its shifted-frame pose: updates facing and advances the pair, sets frame 0x12 and state
 * 0xA0 on both sub-parts, sets flag bit 3 on each, moves their frames 0x10/0x11 up to 0x12/0x15 and clears
 * the old slots, then sets the pair's mode bits. */
void shift_sub_pair_frames(struct Room *obj)
{
    u8 *framesA;
    u8 *framesB;

    obj->together = 1;
    update_pair_facing(obj, 1, 1);
    pair_shift_advance(obj, 3);
    framesB = (u8 *)(obj->subB)->u.bro.slot;
    framesA = (u8 *)(obj->subA)->u.bro.slot;
    framesA[0] = 0x12;
    framesB[0] = 0x12;
    {
        struct FieldObj *part = obj->subB;
        obj->subA->action = 0xA0;
        part->action = 0xA0;
    }
    {
        struct FieldObj *part = obj->subB;
        obj->subA->u.bro.joined = 1;
        part->u.bro.joined = 1;
    }
    obj->subA->u.bro.slot->savedPos[0] = obj->subA->u.bro.slot->listPos[0];
    obj->subA->u.bro.slot->listPos[0] = 0;
    obj->subB->u.bro.slot->savedPosB[1] = obj->subB->u.bro.slot->listPos[1];
    obj->subB->u.bro.slot->listPos[1] = 0;

    obj->maySwitch = 0;
    obj->frontBro = 2;
    obj->pairMove = PAIR_MOVE_7;
}

/* Sends the pair's first sub toward the target entry its entryIdx picks: both subs get action 0xA8, the first
 * sub moves to that entry's position (whole pixels, speed 0x200), set_bit1_26A takes flag, and inAction is
 * set. */
void probe_sub_pair_target(struct Room *obj, u8 flag)
{
    struct FieldObj *sub0;
    struct FieldObj *sub1;
    struct FieldObj *entry;
    s32 targetX;
    s32 targetY;

    sub1 = obj->subB;
    obj->subA->action = 0xA8;
    sub1->action = 0xA8;
    sub0 = obj->subA;
    entry = obj->entries[sub0->u.bro.contactIndex];
    targetX = entry->posX / 0x100;
    targetY = entry->posY / 0x100;
    contacts_obj_start_move(sub0, 1, 0, targetX, targetY, 0, 0x200);
    set_bit1_26A(obj, flag);

    obj->inAction = 1;
}

/* Resets a pair of sub-parts (subA and subB) for a new start: clears their frame and state
   flags, sets their speed and parked positions, and gives them their object ids before the pair
   is anchored to obj again (follow_anchor). */
void clear_sub_pair(struct Room *obj)
{
    struct FieldObj *partA;
    u8 *frameA;
    u8 *frameB;
    u16 zero;

    obj->together = 0;
    frameB = (u8 *)(obj->subB)->u.bro.slot;
    frameA = (u8 *)(obj->subA)->u.bro.slot;
    zero = 0;
    frameA[0] = zero;
    frameB[0] = zero;
    {
        struct FieldObj *partB = obj->subB;
        obj->subA->action = zero;
        partB->action = zero;
    }
    {
        struct FieldObj *partB = obj->subB;
        obj->subA->u.bro.busy = 0;
        partB->u.bro.busy = 0;
    }
    {
        struct FieldObj *partB = obj->subB;
        obj->subA->u.bro.joined = 0;
        partB->u.bro.joined = 0;
    }
    {
        struct FieldObj *partB = obj->subB;
        obj->subA->blockedByOpenTop = 1;
        partB->blockedByOpenTop = 1;
    }
    {
        struct FieldObj *partB = obj->subB;
        obj->subA->airborne = 0;
        partB->airborne = 0;
    }
    partA = obj->subA;
    partA->moveSpeed = obj->move100;
    partA->walkSpeed = obj->move100;
    obj->maySwitch = 1;
    obj->subB->state = 3;
    obj->subA->state = 3;
    obj->frontBro = 0;
    obj->pairMove = PAIR_MOVE_NONE;

    obj->subA->u.bro.slot->listPos[0] = obj->subA->u.bro.slot->savedPos[0];
    obj->subA->u.bro.slot->savedPos[0] = 0xFF;
    obj->subB->u.bro.slot->listPos[1] = obj->subB->u.bro.slot->savedPosB[1];
    obj->subB->u.bro.slot->savedPosB[1] = zero - 1;
    obj_set_id(obj->subB, 0x1001);
    obj_set_id(obj->subA, 0x1002);
    follow_anchor(obj, 1);
}

extern s8 gCellStepTable[];
extern u16 gCellPatternKeyTable[];
extern u16 gCellSpeedKeyTable[];
extern u16 gCellPatternByKey[];
u8 try_engage_pair(void *obj, void *sub, u8 engage, u8 zoneFlag, ByteArg flag2);

void pair_state_a1_b2_step(struct Room *obj)
{
    s32 i;
    s32 saved18;
    s32 oldTurn;
    u8 f;
    u8 one;
    u16 *p;
    struct FieldObj *subB;

    if (obj->subB->u.bro.slot->actionSet == 0x12)
    {
        if (obj->subB->jumpFrame >= 0)
            OBJ_CALL(obj->subB, syncFacing, 1);
    }
    else
    {
        if (obj->phase != ROOM_IDLE && obj->entering)
        {
            obj->subA->stoppedByTiles = 0;
            advance_obj_motion(obj->subA, obj->entries);
            obj_advance_motion(obj->subA);
            obj->entering = obj_flags_2b5_07_set(obj->subA);
            if (obj->entering == 0)
            {
                obj->subA->stoppedByTiles = 1;
                obj->subA->followsFloor = 1;
                obj->subA->airborne = 0;
                obj->subB->hasShadow = obj->subA->hasShadow = 1;
            }
        }

        if (obj->phase >= ROOM_PLAY)
        {
            switch ((s16)(obj->subB->action - 0xA1))
            {
            case 0:
                child_forward_obj_step_motion(obj->subA, obj->entries);
                obj->timer26E += obj->subA->speedX;
                if (obj->timer26E <= 0x1FFF)
                    break;
                obj->subB->stoppedByTiles = obj->subA->stoppedByTiles = 1;
                obj->subB->airborne = obj->subA->airborne = 1;
                obj->subB->blockedByOpenTop = obj->subA->blockedByOpenTop = 0;
                obj->subA->moveSpeed = obj->subA->walkSpeed = 0;
                obj->subB->action = obj->subA->action = 0xA2;
                OBJ_CALL(obj->subB, syncFacing, 1);
                obj->subB->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                obj->timer26E = 0;
                break;

            case 1:
                if (!obj->subA->sprite->flags.bits.animDone)
                    break;
                obj->subB->action = obj->subA->action = 0xA3;
                OBJ_CALL(obj->subB, syncFacing, 1);
                obj->subB->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                set_slot_value(0x58, -1);
                break;

            case 2:
                if (!obj->subA->sprite->flags.bits.animDone)
                    break;
                obj_set_id(obj->subB, 0x1038);
                obj_set_id(obj->subA, 0x1050);
                obj->subB->airborne = obj->subA->airborne = 0;
                obj->subB->action = obj->subA->action = 0xA4;
                /* fall through */
            case 3:
                if (obj->phase == ROOM_PLAY)
                {
                    if (obj->subA->zOffset == 0 && obj_test_mode(obj, 0))
                    {
                        if (obj->braking)
                        {
                            obj_init_motion(obj->subA, 0x200, 0x3F, obj->subA->moveSpeed);
                            obj->lowJump = 1;
                        }
                        else
                        {
                            obj_init_motion(obj->subA, 0x3F8, 0x3F, obj->subA->moveSpeed);
                            obj->lowJump = 0;
                        }
                        set_slot_value(0x2B, -1);
                    }
                    if (obj_test_mode(obj, 4) || obj_test_mode(obj, 1))
                        reset_slot_50(obj);
                }
                if (obj->subA->jumpFrame != -1)
                    obj->subB->action = obj->subA->action = 0xA5;
                /* fall through */
            case 4:
            case 5:
            case 6:
                if ((s16)obj->subB->action == 0xA7)
                {
                    s32 spd = obj->subA->moveSpeed;
                    s32 slowed;

                    if (obj_dir(obj->subA) == (obj->subA->heading >> 5))
                        slowed = spd - 0xC;
                    else
                        slowed = spd - 0x80;
                    obj->subA->moveSpeed = slowed;
                    if (obj->subA->moveSpeed < 0)
                        obj->subA->moveSpeed = 0;
                }
                if (obj->timer26E > 0)
                    obj->timer26E--;
                if (obj->phase == ROOM_PLAY && !obj->subA->moveMode && !obj->subA->moveHeld)
                {
                    if (obj->timer26E == 0 && obj->subA->moveSpeed > 0x18)
                    {
                        if ((s16)obj->subA->action == 0xA4)
                        {
                            u16 *row = &gCellPatternKeyTable[obj->subA->dir * 4];
                            s32 j;

                            for (j = 0; j < 4; j++, row++)
                            {
                                if ((obj->keys->held & DPAD_ANY) == *row)
                                {
                                    ((struct Lo3BitsU *)&FIELD_OBJ_BYTE(obj->subA, 0x24))->lo3 +=
                                        gCellStepTable[j] / 32;
                                    break;
                                }
                            }
                        }
                        else if ((u16)(obj->subA->action - 0xA5) <= 1)
                        {
                            u8 dirv = *(gNibbleDirTable + ((obj->keys->held & DPAD_ANY) >> 4));

                            if (dirv != 0xFF)
                                obj->subA->dir = dirv >> 5;
                        }
                    }
                    if ((s16)obj->subA->action == 0xA4 && obj->turnAngle == 0)
                        obj->subA->heading = obj->subA->dir << 5;
                    obj->braking = 0;
                    if (obj->subA->moveSpeed > 0xFF && obj->turnAngle == 0)
                    {
                        u16 *row = &gCellSpeedKeyTable[obj->subA->dir * 3];
                        s32 j;

                        for (j = 0; j < 3; j++, row++)
                        {
                            if ((obj->keys->held & DPAD_ANY) == *row)
                            {
                                obj->braking = 1;
                                obj->subA->moveSpeed -= 12;
                                if (obj->subA->moveSpeed <= 0xFF)
                                    obj->subA->moveSpeed = 0x100;
                                break;
                            }
                        }
                    }
                    if ((s16)obj->subA->action == 0xA4 && !obj->braking)
                    {
                        obj->subA->moveSpeed += 0x19;
                        if (obj->subA->moveSpeed > 0x300)
                            obj->subA->moveSpeed = 0x300;
                    }
                }
                if (obj->turnAngle != 0)
                {
                    obj->turnSpeed = arc_tan2(obj->subA->moveSpeed, 0x1D);
                    if (obj->turnAngle < 0)
                        obj->turnSpeed = -obj->turnSpeed;
                    oldTurn = obj->turned;
                    obj->turned = oldTurn + obj->turnSpeed;
                    obj->subA->heading = obj->turnFrom + obj->turned / 256;
                    if (obj->turnAngle > 0)
                    {
                        if (oldTurn <= 0x1554)
                        {
                            if (obj->turned > 0x1554)
                                obj->subA->dir = obj->turnFrom / 32 + 1;
                        }
                        else if (oldTurn <= 0x3554 && obj->turned > 0x3554)
                            obj->subA->dir = obj->turnFrom / 32 + 2;
                    }
                    else if (oldTurn > -0x1555)
                    {
                        if (obj->turned <= -0x1555)
                            obj->subA->dir = obj->turnFrom / 32 - 1;
                    }
                    else if (oldTurn > -0x3555 && obj->turned <= -0x3555)
                        obj->subA->dir = obj->turnFrom / 32 - 2;
                    if ((obj->turnAngle > 0 && (obj->turnAngle << 8) <= obj->turned) ||
                        (obj->turnAngle < 0 && (obj->turnAngle << 8) >= obj->turned))
                    {
                        obj->subA->heading = obj->turnFrom + obj->turnAngle;
                        obj->subA->dir = obj->subA->heading >> 5;
                        obj->turnAngle = 0;
                        obj->turnSpeed = 0;
                        obj->turned = 0;
                    }
                }
                obj->subA->speedX = obj->subA->moveSpeed * gSineTable[obj->subA->heading] / 0x4000;
                obj->subA->speedY = -obj->subA->moveSpeed * gCosineTable[obj->subA->heading] / 0x4000;
                child_forward_obj_step_motion(obj->subA, obj->entries);
                switch ((s16)obj->subB->action)
                {
                case 0xA5:
                    if (obj->subA->speedZ < 0)
                        obj->subB->action = obj->subA->action = 0xA6;
                    break;
                case 0xA6:
                    if (obj->subA->jumpFrame == -1)
                    {
                        obj->subB->action = obj->subA->action = 0xA7;
                        set_slot_value(0x57, -1);
                    }
                    else if (obj->subA->speedZ > 0)
                        obj->subB->action = obj->subA->action = 0xA5;
                    break;
                case 0xA7:
                    if (obj->subA->sprite->flags.bits.animDone)
                        obj->subB->action = obj->subA->action = 0xA4;
                    else if (obj->subA->speedZ > 0)
                        obj->subB->action = obj->subA->action = 0xA5;
                    break;
                }
                if ((s16)obj->subA->action == obj->subA->prev.action && obj->subA->dir == obj->subA->prev.dir)
                    break;
                OBJ_CALL(obj->subA, syncFacing, 1);
                OBJ_CALL(obj->subB, syncFacing, 1);
                if ((s16)obj->subA->action != 0xA7)
                    break;
                obj->subA->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                obj->subB->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                break;

            case 7:
                advance_obj_motion(obj->subA, obj->entries);
                if (obj_flags_2b5_07_set(obj->subA))
                    break;
                obj->timer26E = 0x3C;
                obj->subB->action = obj->subA->action = 0xA9;
                break;

            case 8:
                if ((obj->timer26E % 2) == 0)
                    obj->subA->dir += 1;
                if (obj->timer26E > 0)
                    obj->timer26E--;
                if (obj->timer26E != 0)
                    break;
                obj->subB->action = obj->subA->action = 0xAA;
                obj_set_id(obj->subB, 0x1039);
                obj_set_id(obj->subA, 0x1051);
                obj_refresh_anim_state(obj->subB, 1, -1, -1);
                obj_refresh_anim_state(obj->subA, 1, -1, -1);
                obj->subB->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                obj->subA->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                break;

            case 9:
                if (obj->subA->sprite->flags.bits.animDone)
                {
                    obj_set_sprite_link(obj->subA, 0);
                    obj_set_active(obj->subA, 0);
                }
                if (obj->subB->sprite->flags.bits.animDone)
                {
                    obj_set_sprite_link(obj->subB, 0);
                    obj_set_active(obj->subB, 0);
                }
                if (obj->subA->visible || obj->subB->visible || !obj->unk26A_1)
                    break;
                p = gCellPatternByKey;

                while (*p != obj->room)
                    p += 8;
                *(u8 **)((u8 *)obj + 0xE4) = (u8 *)p + 4;
                clear_sub_pair(obj);
                set_object_mode(obj, 2, 0x10, 0, 0xFFFF, 0xFFFF);
                obj->subA->u.bro.busy = 1;
                obj->subB->u.bro.busy = 1;
                obj->inAction = 0;
                obj->phase = ROOM_CHANGE_ROOM_8;
                break;

            case 10:
                if (obj->timer26E > 0xFFF)
                {
                    obj->subA->moveSpeed -= 8;
                    if (obj->subA->moveSpeed <= 7)
                        obj->subA->moveSpeed = 8;
                    obj->subA->speedX = obj->subA->moveSpeed * gSineTable[obj->subA->heading] / 0x4000;
                    obj->subA->speedY = -obj->subA->moveSpeed * gCosineTable[obj->subA->heading] / 0x4000;
                }
                obj->timer26E += obj->subA->moveSpeed;
                child_forward_obj_step_motion(obj->subA, obj->entries);
                if (obj->timer26E > 0x4FFF)
                {
                    obj->subB->blockedByOpenTop = obj->subA->blockedByOpenTop = 1;
                    obj->subB->airborne = obj->subA->airborne = 0;
                    obj->subA->state = 3;
                    obj_set_id(obj->subB, 0x1001);
                    contacts_obj_start_move(obj->subB, 2, 1, -(gSineTable[obj->subA->heading] * 24) / 0x4000,
                                            gCosineTable[obj->subA->heading] * 24 / 0x4000, 0, 0x19);
                    obj_set_move(obj->subB, 1, 0x20);
                    obj->subB->action = obj->subA->action = 0xAC;
                    OBJ_CALL(obj->subB, syncFacing, 1);
                    set_slot_value(0x2B, -1);
                }
                break;

            case 11:
                if (obj->subB->speedZ < 0)
                {
                    obj->subB->action = obj->subA->action = 0xAD;
                    OBJ_CALL(obj->subB, syncFacing, 1);
                }
                /* fall through */
            case 12:
                advance_obj_motion(obj->subB, obj->entries);
                obj_advance_motion(obj->subB);
                update_linked_pos(obj->subB, obj->entries, 0, 0);
                if (obj->subB->jumpFrame != -1)
                    break;
                obj_finish_move_step(obj->subB);
                obj->subB->heading = obj->subB->dir << 5;
                obj->subB->state = 3;
                obj->subA->state = 1;
                obj->subB->action = obj->subA->action = 0xAE;
                OBJ_CALL(obj->subA, syncFacing, 1);
                obj->subA->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                break;

            case 13:
                if (!obj->subA->sprite->flags.bits.animDone)
                    break;
                obj->subB->state = 1;
                obj->subA->state = 0;
                obj->subB->action = obj->subA->action = 0xAF;
                obj_set_id(obj->subB, 0x1038);
                OBJ_CALL(obj->subB, syncFacing, 1);
                obj->subB->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                break;

            case 14:
                if (!obj->subB->sprite->flags.bits.animDone)
                    break;
                obj->subB->state = 1;
                obj->subA->state = 1;
                obj->subB->action = obj->subA->action = 0xB0;
                OBJ_CALL(obj->subB, syncFacing, 1);
                OBJ_CALL(obj->subA, syncFacing, 1);
                obj->subA->sprite->flags.bits.mode = ANIM_HOLD_LAST;
                set_slot_value(0xD7, -1);
                break;

            case 15:
                if (!obj->subA->sprite->flags.bits.animDone)
                    break;
                obj->subB->state = 3;
                obj->subA->state = 3;
                obj->subA->dir += 4;
                obj->subA->heading = obj->subA->dir << 5;
                obj_set_id(obj->subB, 0x1001);
                obj_set_id(obj->subA, 0x1002);
                sound_stop_song(0xD7);
                {
                    s32 px = obj->subA->posX;
                    s32 py = obj->subA->posY;
                    u8 dir = (obj->subA->dir ^ 4) << 5;
                    s32 spd = obj->speed240;

                    px += gSineTable[dir] * spd / 0x4000;
                    py -= gCosineTable[dir] * spd / 0x4000;
                    contacts_obj_start_move(obj->subB, 1, 0, px / 256, py / 256, 0, obj->subB->moveSpeed);
                }
                subB = obj->subB;

                subB->moveStopsAtTiles = 1;
                subB->moveStopsAtObjs = 1;
                obj->subA->u.bro.busy = 1;
                obj->subA->speedX = obj->subA->speedY = 0;
                obj->subB->action = obj->subA->action = 0xB1;
                break;

            case 16:
                advance_obj_motion(obj->subB, obj->entries);
                obj_advance_motion(obj->subB);
                if (obj_flags_2b5_07_set(obj->subB))
                    break;
                obj_finish_move_step(obj->subB);
                clear_sub_pair(obj);
                return;

            case 17:
            default:
                break;
            }
        }
        if ((obj->phase <= ROOM_PLAY || obj->phase == ROOM_CHANGE_ROOM || obj->phase == ROOM_MENU) &&
            !obj->entering && (s16)obj->subB->action > 0xA3 && (s16)obj->subB->action <= 0xA7)
        {
            saved18 = obj->subA->zOffset;
            obj->subA->zOffset = 0;
            f = OBJ_CALL(obj->subA, stepTowardGoal);
            obj->subA->zOffset = saved18;
            if ((s16)obj->subB->action == 0xA4 && f != 0)
            {
                if (((obj->subA->dir ^ 1) & 1) != 0)
                {
                    if (((f >> (obj->subA->dir >> 1)) & 1) != 0)
                    {
                        s32 ok;

                        if (obj->subA->dir == 0 || obj->subA->dir == 6 || obj->subA->dir == 2)
                        {
                            s32 nx, ny;
                            s32 px = obj->subA->posX;

                            nx = px +
                                 (obj->subA->dir == 2 ? obj->subA->tileBoxWidth : -obj->subA->tileBoxWidth) /
                                     2;
                            ny = obj->subA->posY + obj->subA->boxOfsY - obj->subA->tileBoxDepth;
                            switch ((u32)obj->subA->dir)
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
                                struct MapTile *tile = tile_ptr_at(obj->map, nx / 0x1000, ny / 0x1000);

                                if (tile->kind != 2 || (obj->subA->dir == 0 && tile->floorSlope != 6) ||
                                    (obj->subA->dir == 6 && tile->floorSlope != 5) ||
                                    (obj->subA->dir == 2 && tile->floorSlope != 4))
                                {
                                    ok = FALSE;
                                    break;
                                }
                                if (obj->subA->dir == 0)
                                    nx += obj->subA->tileBoxWidth;
                                else
                                    ny += obj->subA->tileBoxDepth;
                            }
                        }
                        else
                            ok = FALSE;
                        if (ok)
                        {
                            obj->timer26E = 0;
                            obj->subA->heading = obj->subA->dir << 5;
                            obj->subA->speedX = gSineTable[obj->subA->heading] * 0x200 / 0x4000;
                            obj->subA->speedY = -(gCosineTable[obj->subA->heading] * 0x200) / 0x4000;
                            obj->subA->walkSpeed = obj->subA->moveSpeed = 0x200;
                            obj->subB->action = obj->subA->action = 0xAB;
                            OBJ_CALL(obj->subB, syncFacing, 1);
                            OBJ_CALL(obj->subA, syncFacing, 1);
                            set_slot_value(0x8A, -1);
                        }
                        else
                            obj->subA->moveSpeed = 0x19;
                    }
                    else
                        obj->subA->moveSpeed = 0x19;
                }
                else
                    obj->subA->moveSpeed = 0x19;
            }
            one = 1;
            if (obj->subA->zOffset < 0)
                obj->subA->zOffset = 0;
            if ((s16)obj->subA->action == 0xA4)
                try_engage_pair(obj, obj->subA, 1, 1, one);
        }
        if ((s16)obj->subB->action <= 0xAB)
        {
            obj->subB->posX = obj->subA->posX;
            obj->subB->posY = obj->subA->posY;
            obj->subB->posZ = obj->subA->posZ;
            obj->subB->zOffset = obj->subA->zOffset;
            obj->subB->dir = obj->subA->dir;
            obj->subB->heading = obj->subA->heading;
        }
    }
    obj_advance_motion(obj->subA);
    obj_advance_motion(obj->subB);
}
