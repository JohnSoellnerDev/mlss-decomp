/* Brother follow motion: room contacts, the follower step, facing and anchors, sub-object
 * states, pair ring movement and the test-level check. */

#include "global.h"
#include "struct/vec2.h"
#include "struct/script.h"
#include "struct/room.h"
#include "struct/obj_list_head.h"
#include "struct/sys.h"
#include "struct/bit6_bits.h"
#include "struct/bit1_bits.h"
#include "struct/bit4_bits.h"
#include "field/obj_flags.h"
#include "hero/hero_follow.h"
#include "field/obj_boxes.h"
#include "field/obj_child_forward.h"
#include "structs.h"
#include "field/obj_motion.h"
#include "field/pair_moves.h"
#include "gfx/sprite_parts.h"
#include "scene/entity_update.h"
#include "scene/obj_blocks.h"
#include "field/obj_collision.h"
#include "field/pair_sub_actions.h"
#include "scene/scene_obj_state.h"
#include "system/agb_main.h"
#include "system/ram_routines.h"
#include "field/map_loader.h"
#include "field/obj_move.h"
#include "field/pair_ab_step.h"
#include "field/pair_frame4_step.h"
#include "field/pair_state_4d_64.h"
#include "field/pair_state_6c_76.h"
#include "field/pair_state_77_7f.h"
#include "field/pair_state_80_8f.h"
#include "field/pair_state_90_9f.h"
#include "field/pair_steps.h"
#include "scene/pair_frame.h"
#include "scene/scene_modes.h"
#include "text/text_window.h"
#include "field/obj_tile_collide.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "struct/pair_anim_src.h"
#include "struct/ct_list_method.h"
#include "struct/sprite.h"
#include "struct/field_obj.h"
#include "struct/bro_slot.h"
#include "struct/map_tile.h"

struct FieldMap;
#include "struct/field_obj_class.h"

extern const u8 gDirMask[];

#define CT_NO_CONTACT -1

// CtObj.flags20C
#define CT_ACTIVE 0x01 // takes part in collisions
#define CT_BUMPS_PARTNER 0x40 // collides with the other brother (CtPair.entries[group ^ 1])

// CtObj.type20E & CT_TYPE_MASK: which brothers' moves an entity reacts to (CtObj.mode352 & 1, & 2)
#define CT_TYPE_MASK 0x38
#define CT_TYPE_A 0x08
#define CT_TYPE_B 0x10

// CtObj.flags216
#define CT_DISABLED 0x20

struct CtDir
{
    u8 lo5 : 5;
    u8 dir : 3;
} __attribute__((packed));

/* One brother's collisions in the room, each frame: sets his collision box, bumps him against
   the other brother, then looks for the first entity he touches in list C (or an entity's
   partner), in the entity list (where an entity of a CtKind > 1 he walks into head-on, or
   faces, becomes his state) and in list D. Then moves his state history on and advances his
   animation for the new state. */
void obj_update_contacts(struct Room *room, struct FieldObj *bro, u8 skipEntities)
{
    struct FieldObj **slot;
    struct FieldObj *entity;
    struct FieldObj *partner;
    struct FieldObj *touched;
    u32 left;
    s32 first;
    s32 broX, broY, touchedX, touchedY, halfWidths;
    u32 type, sides, state;
    s32 against;

    if (bro == NULL)
        goto update_state;
    if (bro->u.bro.contactIndex != CT_NO_CONTACT)
        goto update_state;
    if (!(FIELD_OBJ_BYTE(bro, 0x20C) & CT_ACTIVE))
        goto update_state;
    if (bro->disabled)
        goto update_state;
    if (!bro->interacts)
        goto update_state;

    bro->boxX = bro->posX - (bro->boxWidth >> 1);
    bro->boxY = bro->posY + bro->boxOfsY;
    bro->boxZ = (bro->zOffset > 0 || (bro->zOffset < 0 && bro->prev.zOffset < 0)) ? bro->posZ + bro->zOffset
                                                                                  : bro->posZ;

    if (!(room->together) && (FIELD_OBJ_BYTE(bro, 0x20C) & CT_BUMPS_PARTNER))
        obj_push_out(bro, room->entries[bro->index ^ 1]);

    if (!bro->stoppedByObjs)
        goto update_state;
    if (bro->u.bro.underground)
        goto update_state;

    // list C: an entity, or its partner
    if (bro->u.bro.contactIndex == CT_NO_CONTACT && room->enemyStart != 0)
    {
        slot = &room->entries[room->enemyStart];
        for (left = room->enemyCount; left != 0; left--, slot++)
        {
            entity = *slot;
            if (obj_push_out(bro, entity))
            {
                bro->u.bro.contactChild = 0;
                break;
            }
            partner = entity->u.enemy.body;
            if (partner != NULL && (FIELD_OBJ_BYTE(partner, 0x20C) & CT_ACTIVE) && obj_push_out(bro, partner))
            {
                bro->u.bro.contactChild = 1;
                break;
            }
        }
    }

    if (skipEntities != 0)
        goto update_state;
    if (bro->u.bro.contactIndex != CT_NO_CONTACT)
        goto update_state;

    // the entity list: from list P on, or only list A
    if ((!(room->together) || bro->u.bro.leads || room->pairMove == PAIR_MOVE_UNDERGROUND ||
         room->pairMove == PAIR_MOVE_6) &&
        room->charStart != 0)
        first = room->charStart;
    else if (room->boardStart != 0)
        first = room->boardStart;
    else
        first = 0;

    if (first > 0)
    {
        slot = &room->entries[first];
        for (left = room->charCount + room->boardCount - first + 2; left != 0; left--, slot++)
        {
            if (obj_push_out(bro, *slot) && !bro->u.bro.joined)
            {
                touched = room->entries[bro->u.bro.contactIndex];
                type = FIELD_OBJ_BYTE(touched, 0x20E) & CT_TYPE_MASK;
                if ((type == CT_TYPE_A && bro->u.bro.meetsChars) ||
                    (type == CT_TYPE_B && bro->u.bro.meetsBoards))
                {
                    if (touched->type == 1 && touched->contactKind > 1 && bro->zOffset == 0)
                    {
                        broX = bro->posX;
                        broY = bro->posY + bro->boxOfsY;
                        touchedX = touched->posX;
                        touchedY = touched->posY + touched->boxOfsY;
                        halfWidths = (bro->boxWidth + touched->boxWidth) >> 1;
                        against = 0;
                        if (broX - halfWidths < touchedX && broX + halfWidths > touchedX &&
                            broY - bro->boxDepth < touchedY && broY + touched->boxDepth > touchedY)
                        {
                            against = 1;
                        }
                        else
                        {
                            // touched on the side he faces: does he overlap it along that side?
                            if (gDirMask[((struct CtDir *)&bro->heading)->dir] & (sides = bro->u.bro.sides))
                            {
                                switch (sides)
                                {
                                case 1:
                                case 4:
                                    if (broX + (bro->boxWidth >> 1) > touchedX - (touched->boxWidth >> 1) &&
                                        broX - (bro->boxWidth >> 1) < touchedX + (touched->boxWidth >> 1))
                                        against = 1;
                                    break;
                                case 2:
                                case 8:
                                    if (broY > touchedY - touched->boxDepth &&
                                        broY - bro->boxDepth < touchedY)
                                        against = 1;
                                    break;
                                }
                            }
                        }
                        if (against)
                            bro->u.bro.contactKind = touched->contactKind;
                    }
                    break;
                }
            }
        }
    }

    // list D: the first entity touched
    if (bro->u.bro.contactIndex == CT_NO_CONTACT && room->blockStart != 0)
    {
        struct FieldObj **dSlot = &room->entries[room->blockStart];
        u32 dLeft;

        for (dLeft = room->blockCount; dLeft != 0; dLeft--, dSlot++)
        {
            if (obj_push_out(bro, *dSlot))
                break;
        }
    }

update_state:
    if (!(room->changingPlaces) && room->phase != ROOM_IDLE && room->phase <= ROOM_PLAY &&
        ((room->together) || bro->u.bro.leads))
    {
        state = bro->u.bro.contactKind;
        if (state == 2)
        {
            obj_set_slot_value(bro, 1);
            advance_anim_frame(room, bro, bro->u.bro.leads ? 0 : room->together, 0);
        }
        else if (bro->u.bro.leads && state == 3)
        {
            obj_set_slot_value(bro, 2);
            advance_anim_frame(room, bro, bro->u.bro.leads ? 0 : room->together, 0);
        }
        else
        {
            if (bro->u.bro.prevContactKind == bro->u.bro.contactKind)
                return;
            obj_shift_state_slots(bro);
            advance_anim_frame(room, bro, bro->u.bro.leads ? 0 : room->together, 0);
        }
        return;
    }
    obj_shift_state_slots(bro);
}

struct FollowSrc
{
    u8 filler0[8];
    u8 *tiles;
};

struct FollowAnim
{
    u8 filler0[0x10];
    struct FollowSrc *src10;
};

extern u8 gRomFacingTable[];

u32 obj_follow_step(struct Room *obj)
{
    u32 result;
    s32 dx;
    s32 dy;
    u32 wasHeld;
    u32 held;
    u8 *flags;
    s16 *limit;
    struct FieldObj *lead;
    struct FieldObj *partner;
    struct BroSlot *frame;
    s32 count;
    u32 ok;
    result = 0;
    if (obj->together)
    {
        if ((obj->subA->posX != obj->subA->prev.posX) || (obj->subA->posY != obj->subA->prev.posY))
        {
            dx = obj->subA->posX - obj->subB->posX;
            dy = obj->subA->posY - obj->subB->posY;
            flags = ((u8 *)obj) + 0x20A;
            held = *flags;
            wasHeld = (held >> 2) & 1;
            {
                u32 cleared = ~4;

                cleared &= held;
                *flags = cleared;
            }
            do
            {
                limit = &obj->speed240;
            } while (0);
            if (dx > (*limit))
            {
                obj->subA->posX = obj->subB->posX + (*limit);
                *flags |= 4;
            }
            if (dx < (-(*limit)))
            {
                obj->subA->posX = obj->subB->posX - (*limit);
                *flags |= 4;
            }
            if (dy > (*limit))
            {
                obj->subA->posY = obj->subB->posY + (*limit);
                *flags |= 4;
            }
            if (dy < (-(*limit)))
            {
                obj->subA->posY = obj->subB->posY - (*limit);
                *flags |= 4;
            }
            if ((*flags) & 4)
            {
                pair_turn_and_sample(obj, 0);
                if ((obj->subA->posX == obj->subA->prev.posX) && (obj->subA->posY == obj->subA->prev.posY))
                {
                    if ((((obj->subA->posZ == obj->subA->prev.posZ) && (obj->subA->zOffset == 0)) &&
                         (obj->subB->zOffset == 0)) &&
                        ((obj->subB->posZ + 0x1000) >= obj->subA->posZ))
                    {
                        count = obj->pushFrames + 1;
                        obj->pushFrames = count;
                        ok = 0;
                        if ((((obj->pairMove == PAIR_MOVE_MINI) ||
                              (obj->pairMove == PAIR_MOVE_UNDERGROUND)) &&
                             (((s8)count) == 10)) &&
                            anchor_tile_matches(obj, obj->pairMove != PAIR_MOVE_MINI))
                        {
                            ok = 1;
                        }
                        if (ok)
                        {
                            struct FieldObj *sub;

                            set_sub_pair_mode(obj, 0, 1, 1);
                            sub = obj->subB;
                            sub->walkSpeed = ((u16)obj->move100);
                            sub->moveSpeed = ((u16)obj->move100);
                            obj->subB->sprite->animSpeed = obj->subB->animSpeed = obj->animSpeed;
                            obj->subB->speedX = obj->subB->speedY = 0;
                            lead = obj->subA;
                            partner = obj->subB;
                            partner->stoppedByBros = 1;
                            partner->touchable = 1;
                            lead->stoppedByBros = 1;
                            lead->touchable = 1;
                        }
                    }
                    else
                    {
                        obj->pushFrames = 0;
                    }
                }
                else
                {
                    obj->pushFrames = 0;
                }
            }
            else
            {
                obj->pushFrames = result;
                if (wasHeld)
                {
                    obj->subB->posX = obj->subB->prev.posX;
                    obj->subB->posY = obj->subB->prev.posY;
                    pair_turn_and_sample(obj, 0);
                }
            }
        }
        else
        {
            obj->pushFrames = count;
            obj->pushFrames = result;
        }
        if (((s8)obj->pushFrames) == 0)
        {
            frame = obj->subB->u.bro.slot;
            if (frame->savedPosB[1] != -1)
            {
                frame->listPos[1] = frame->savedPosB[1];
                obj->subB->u.bro.slot->savedPosB[1] = -1;
            }
        }
    }
    return result;
}

/*
 * Points obj's lead part (partA) in direction dir (0-255, 8 sectors) and sets its move
 * offsets: the sector's unit vector from gDirVectors times its speed (8.8 fixed point),
 * halved per step of the slow-down level in bits 2-3 of flags353, rounded away from 0
 * to a whole multiple of 0x40.
 */
void set_dir_and_offsets(struct Room *obj, u8 dir)
{
    s16 *vec;
    s32 dx;
    s32 dy;
    u32 slowShift;

    obj->subA->heading = dir;
    vec = &gDirVectors[((dir >> 5) & 7) << 1];
    dx = (obj->subA->moveSpeed * vec[0]) / 0x100;
    slowShift = ((u32)FIELD_OBJ_BYTE(obj->subA, 0x353) << 26) >> 30;
    dx >>= slowShift;
    dy = (obj->subA->moveSpeed * vec[1]) / 0x100;
    dy >>= slowShift;
    if (dx > 0)
        dx = (dx + 0x3F) & -0x40;
    else if (dx < 0)
    {
        dx = -dx;
        dx = (dx + 0x3F) & -0x40;
        dx = -dx;
    }
    if (dy > 0)
        dy = (dy + 0x3F) & -0x40;
    else if (dy < 0)
    {
        dy = -dy;
        dy = (dy + 0x3F) & -0x40;
        dy = -dy;
    }
    obj->subA->speedX = dx;
    obj->subA->speedY = dy;
}

/* Steers obj's lead part (partA) from the held keys: a d-pad direction sets its move offsets.
 * With no direction held, a lead in rate 4 slides on with its saved offsets (unk362/unk364),
 * which shrink by 8 towards 0 each frame along with its speed (copied to partB); otherwise
 * it stops. */
void follow_obj_move_step(struct Room *obj, struct FieldObj *keys)
{
    struct FieldObj *lead;
    u32 zero;
    u32 dpad;
    s32 dir;
    u16 old;

    if (obj->entering)
        return;
    lead = obj->subA;
    if ((FIELD_OBJ_BYTE(lead, 0x2B5) & 7) != 0)
        return;
    /* zero: busy, which is clear inside this block */
    if (obj->phase == ROOM_PLAY && (zero = FIELD_OBJ_BYTE(lead, 0x351) & 0x40) == 0 && keys != NULL)
    {
        dpad = (*((u16 *)keys) & 0xF0) >> 4;
        dir = gNibbleDirTable[dpad];
        if (dir != 0xFF)
        {
            set_dir_and_offsets(obj, dir);
            return;
        }
        if (((s16)lead->action) == 4)
        {
            lead->speedX = ((u16)lead->u.bro.prevSpeedX);
            obj->subA->speedY = ((u16)obj->subA->u.bro.prevSpeedY);
            {
                s32 offX;

                old = obj->subA->speedX;
                offX = obj->subA->speedX;
                if (offX > 0)
                {
                    obj->subA->speedX = old - 8;
                    if (obj->subA->speedX < 0)
                        obj->subA->speedX = zero;
                }
                else if (offX < 0)
                {
                    obj->subA->speedX = old + 8;
                    if (obj->subA->speedX > 0)
                        obj->subA->speedX = zero;
                }
            }
            old = obj->subA->speedY;
            dir = obj->subA->speedY;
            if (dir > 0)
            {
                obj->subA->speedY = old - 8;
                if (obj->subA->speedY < 0)
                    obj->subA->speedY = 0;
            }
            else if (dir < 0)
            {
                obj->subA->speedY = old + 8;
                if (obj->subA->speedY > 0)
                    obj->subA->speedY = 0;
            }
            obj->subA->moveSpeed -= 8;
            if (obj->subA->moveSpeed < 0)
                obj->subA->moveSpeed = 0;
            obj->subB->moveSpeed = obj->subA->moveSpeed;
        }
        else
        {
            lead->speedX = zero;
            obj->subA->speedY = zero;
        }
        return;
    }
    obj->subA->speedX = 0;
    obj->subA->speedY = 0;
}

/* Turns the pair's moving part to face its anchor point: if the part can move (flags2B5 low bits
   clear) and the pair's flags allow it, its anchor index is advanced by its speed, and its offset
   and facing (8 directions, dir2) are set from the anchor's position on the path. Otherwise the
   pair's facing is updated instead. */
void anchor_frame_update(struct Room *obj)
{
    struct FieldObj *moving;
    struct FieldObj *partner;
    u32 dir;
    u32 index;
    s32 dy;

    if (!(obj->subBAhead))
    {
        moving = obj->subB;
        partner = obj->subA;
        dir = 0;
    }
    else
    {
        partner = obj->subB;
        moving = obj->subA;
        dir = 4;
    }
    if (moving->moveMode)
        return;
    if (!moving->u.bro.busy && (obj->together) && (partner->u.bro.queueing || (obj->catchUp)))
    {
        index = moving->u.bro.queuePos;
        moving->u.bro.queuePos = index + (moving->moveSpeed >> moving->u.bro.slowdown) / 0x40;
        moving->speedX = obj->queue[moving->u.bro.queuePos].x - moving->posX;
        dy = obj->queue[moving->u.bro.queuePos].y - moving->posY;
        moving->speedY = dy;
        if (moving->speedX != 0 || moving->speedY != 0)
        {
            dir += gRomFacingTable[(arc_tan2((s16)-dy, moving->speedX) << 16) >> 28];
            dir &= 7;
            moving->heading = dir << 5;
            if (moving->state > 2)
                moving->dir = dir;
        }
    }
    else
    {
        update_pair_facing(obj, 0, 1);
    }
}

/* Slides obj's Y offset by 8 per frame: towards -0x38 while A, B, Left and Right are all disabled
 * in gSys (or unk20A bits 7-8 force it with 0x100), back towards 0 while any of them is enabled
 * (or forced with 0x80). */
void step_offset_244(struct Room *obj)
{
    if (obj->iconsForce == 2 ||
        (obj->iconsForce == 0 && (gSys.keyMask & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT)) == 0))
    {
        if (obj->iconsY > -0x38)
            obj->iconsY = obj->iconsY - 8;
    }
    else
    {
        if (obj->iconsForce == 1 ||
            (obj->iconsForce == 0 && (gSys.keyMask & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT)) != 0))
        {
            if (obj->iconsY < 0)
                obj->iconsY = obj->iconsY + 8;
        }
    }
}

/* Stores a frame count for part `idx` of obj (obj->subs[idx]) in its frame's slot10 (the slot of
 * the other bro: index !(leads)), one less than `count` if it is above 0 and that part is
 * bro 1 or the pair doesn't move together (together), and one less anyway in action 0x0A.
 * Then queues a DMA of that frame kind's tiles (gRomTileOfsB[kind] tiles from tile
 * gRomTileOfsA[kind] of obj's animation) to OBJ VRAM 0x06010DC0 + the part's bank54 * 0x400. */
void obj_anim_tick_queue_tiles(struct Room *obj, u32 idx, s32 count)
{
    struct FieldObj *part = obj->entries[idx];
    struct BroSlot *frame = part->u.bro.slot;
    const u8 *tileStart;
    u32 kind;
    struct FollowSrc *src;

    if ((FIELD_OBJ_BYTE(part, 0x352) & 0x80) != 0)
    {
        if (count > 0)
            count--;
    }
    else
    {
        if (!obj->together && count > 0)
            count--;
        else if (frame->actionSet == 0x0A)
            count--;
    }
    frame->listPos[((FIELD_OBJ_BYTE(part, 0x352) >> 7) ^ 1)] = count;
    src = ((struct FollowAnim *)obj->table)->src10;
    tileStart = gRomTileOfsA;
    kind = part->u.bro.slot->action;
    /* 0x20 bytes per 4bpp tile */
    dma_copy_or_queue(src->tiles + (tileStart[kind] << 5), (void *)(0x06010DC0 + (part->index << 10)),
                      gRomTileOfsB[kind] << 5, 0x20, 0);
}

/* Stops the bros pair: clears the lead's (partA) move offsets when stopLead is set, and the
 * follower's (partB) when stopFollower is set. When the pair moves together (together)
 * the follower is then turned to face the lead (one of 8 directions, via gRomFacingTable);
 * a follower in a mode above 2 (unk214 bits 0-2) gets that direction in unk24 too. */
void update_pair_facing(struct Room *obj, u8 stopLead, u8 stopFollower)
{
    struct FieldObj *follower = obj->subB;
    struct FieldObj *lead = obj->subA;
    s32 dx = 0; /* also the 0 the offsets are cleared with */
    s32 dy;
    u32 angle;
    u8 dir;

    if (stopLead != 0)
    {
        lead->speedX = dx;
        lead->speedY = dx;
    }
    if (follower != NULL && stopFollower != 0)
    {
        follower->speedX = dx;
        follower->speedY = dx;
        if (obj->together)
        {
            dx = lead->posX - follower->posX;
            dy = lead->posY - follower->posY;
            if (dx != 0 || dy != 0)
            {
                angle = arc_tan2((s16)-dy, (s16)dx);
                /* the angle's top 4 bits (16 sectors) map to a direction 0-7 */
                dir = gRomFacingTable[(angle << 16) >> 28];
                follower->heading = (dir & 7) << 5;
                if (((u32)(FIELD_OBJ_BYTE(follower, 0x214) << 29) >> 29) > 2)
                    ((struct Low3Bits *)&FIELD_OBJ_BYTE(follower, 0x24))->low3 = dir;
            }
        }
    }
}

/* Per-frame state update for a follower: the sub-object's frame kind picks which entry routine runs (start
 * the motion, the slot or aux stage, or the sub-object's own tick). Kind 0 plays the start sound unless
 * the follower is already in its idle mode. */
void obj_state_tick(struct Room *obj, struct FieldObj *sub)
{
    u32 sfxId;

    switch (sub->u.bro.slot->action)
    {
    case 0:
        if ((obj->pairMove == PAIR_MOVE_NONE || obj->pairMove == PAIR_MOVE_MINI) && (obj->underwater))
        {
            sub->animSpeed = sub->sprite->animSpeed = obj->animSpeed;
            obj_enter_stage4(sub);
        }
        else
        {
            sub->animSpeed = sub->sprite->animSpeed = obj->animSpeed;
            obj_init_motion(sub, sub->defaultJumpSpeed, sub->defaultGravity, -1);
            sub->action = 2;
            if (sub->index == 0)
                sfxId = (FIELD_OBJ_BYTE(sub, 0x35B) & 8) ? 0x2F : 0x2B;
            else
                sfxId = 0x2B;
            set_slot_value(sfxId, -1);
        }
        break;
    case 1:
        sub->animSpeed = sub->sprite->animSpeed = obj->animSpeed;
        obj_enter_stage4_slot(sub, obj->underwater != 0);
        break;
    case 2:
        sub->animSpeed = sub->sprite->animSpeed = obj->animSpeed;
        obj_enter_stage4_aux(sub);
        break;
    case 8:
        sub->animSpeed = sub->sprite->animSpeed = obj->animSpeed;
        if (sub->u.bro.blockIndex != -1 && obj->entries[sub->u.bro.blockIndex]->type == FIELD_OBJ_BARREL)
            pair_switch_active_part(obj, sub);
        else
            pair_sub_jump_state_3e(obj, sub);
        break;
    case 10:
        sub->animSpeed = sub->sprite->animSpeed = obj->animSpeed;
        pair_part_start_move(obj, sub);
        break;
    case 13:
        reset_slot_50(obj);
        break;
    }
}

extern const struct CountRecord gSeqTable[];

void update_sub_state(struct Room *obj, struct FieldObj *sub)
{
    switch (((s16)sub->action))
    {
    case 0x3A:
    {
        struct FieldObj *partner;

        if (--sub->u.bro.counter != 0)
            break;
        sub->u.bro.slot->actionSet = sub->u.bro.partner->u.bro.slot->actionSet = 0;
        sub->action = sub->u.bro.partner->action = 0;
        partner = sub->u.bro.partner;
        partner->moveSpeed = ((u16)obj->move100);
        partner->walkSpeed = sub->moveSpeed = ((u16)obj->move100);
        sub->walkSpeed = ((u16)obj->move100);
        sub->u.bro.partner->u.bro.joined = 0;
        sub->u.bro.joined = 0;
        sub->u.bro.partner->u.bro.busy = 0;
        sub->u.bro.busy = 0;
        obj->pairMove = PAIR_MOVE_NONE;
        obj->inAction = 0;
        obj->maySwitch = 1;
        sub->state = 3;
        obj_set_id(sub, 0x1001);
        obj_release_oam(obj->heapBufs[0]);
        pair_turn_and_sample(obj, 0);
        break;
    }
    case 5:
    {
        u8 contact;
        struct FieldObj *entry;
        u32 kind;
        u32 record;
        struct Sprite *sprite;

        contact = 0;
        if (!(FIELD_OBJ_BYTE(sub, 0x353) & 4))
            contact =
                find_obj_contact((struct TileObj *)sub, 0, (struct TileObj **)obj->entries, obj->entryCount);
        if ((FIELD_OBJ_BYTE(sub, 0x353) & 4) || contact != 0 ||
            probe_obj_cells((struct TileObj *)sub, 0) != 0)
        {
            if (FIELD_OBJ_BYTE(sub, 0x35B) & 8)
            {
                if (FIELD_OBJ_BYTE(sub, 0x353) & 4)
                {
                    if (sub->sprite->frame == 4)
                        sub->action = 9;
                }
                else if (contact != 0)
                {
                    entry = obj->entries[sub->u.bro.contactIndex];
                    kind = FIELD_OBJ_BYTE(entry, 0x20E) & 0x38;
                    if (kind == 0x20 || (kind == 0x28 && test_flag_stage(obj) > (entry->defWord1.word & 3)))
                    {
                        FIELD_OBJ_BYTE(sub, 0x353) |= 4;
                        if ((FIELD_OBJ_BYTE(entry, 0x20E) & 0x38) == 0x28)
                        {
                            serial_schedule(0, 0xF, 0);
                            set_slot_value(0x46, -1);
                        }
                    }
                    else
                        sub->action = (sub->sprite->frame == 3) ? 8 : 9;
                }
                else
                    sub->action = (sub->sprite->frame == 3) ? 6 : 7;
            }
            else
            {
                if (FIELD_OBJ_BYTE(sub, 0x353) & 4)
                {
                    if (sub->sprite->frame == 4)
                        sub->action = 9;
                }
                else if (contact != 0)
                {
                    entry = obj->entries[sub->u.bro.contactIndex];
                    kind = FIELD_OBJ_BYTE(entry, 0x20E) & 0x38;
                    if (kind == 0x20 || (kind == 0x28 && test_flag_stage(obj) > (entry->defWord1.word & 3)))
                    {
                        FIELD_OBJ_BYTE(sub, 0x353) |= 4;
                        if ((FIELD_OBJ_BYTE(entry, 0x20E) & 0x38) == 0x28)
                        {
                            serial_schedule(0, 0xF, 0);
                            set_slot_value(0x46, -1);
                        }
                    }
                    else
                        sub->action = (sub->sprite->frame == 3) ? 8 : 9;
                }
                else
                    sub->action = (sub->sprite->frame == 3) ? 6 : 7;
            }
        }
        if (sub->sprite->flags.bits.animDone)
            sub->action = 7;
        if (((s16)sub->action) == 5)
            break;
        sprite = sub->sprite;
        record = sprite->anim;
        if (FIELD_OBJ_BYTE(sub, 0x35B) & 8)
        {
            if (sprite->frame == 3)
                record += 10;
            else
                record += 5;
        }
        else
        {
            if (sprite->frame == 3)
                record += 10;
            else
                record += 5;
        }
        obj_load_record(sub->sprite, record, 0, NULL, 0);
        sub->u.bro.counter = 20;
        break;
    }
    case 6:
    case 7:
    case 8:
    case 9:
        if (((s16)sub->action) > 7)
            sub->action -= 2;
        if (sub->u.bro.counter != 0 && --sub->u.bro.counter == 0)
        {
            obj_start_state(sub);
            sub->u.bro.partner->u.bro.busy = 0;
        }
        break;
    case 10:
        if (sub->u.bro.counter <= 0x3B)
        {
            const struct CountRecord *rec;
            u32 i;

            sub->u.bro.counter++;
            for (rec = gSeqTable, i = 0; i < 4; i++, rec++)
            {
                if (rec->count == sub->u.bro.counter)
                {
                    obj_load_record(sub->u.bro.attached, rec->record, 0, NULL, 0);
                    if (sub->u.bro.counter == 0x3B)
                    {
                        sound_stop_song(sub->index == 0 ? 0x157 : 0x87);
                        set_slot_value(sub->index == 0 ? 0x158 : 0x156, -1);
                    }
                }
            }
        }
        motion_obj_step_motion(sub);
        update_linked_pos(sub, obj->entries, 0, 0);
        if ((*obj->keys & sub->u.bro.slot->button) && sub->jumpFrame == -1)
            break;
        if (sub->jumpFrame != -1 || sub->u.bro.counter <= 0x3B)
        {
            obj_enter_stage3_unlink(sub);
            sub->u.bro.partner->u.bro.busy = 0;
            break;
        }
        sound_stop_song(sub->index == 0 ? 0x158 : 0x156);
        sub->action = 0xB;
        OBJ_CALL(sub, syncFacing, 1);
        sub->sprite->flags.bits.mode = 1;
        set_slot_value(sub->index == 0 ? 0x9C : 0x9A, -1);
        break;
    case 11:
        if (!sub->sprite->flags.bits.animDone)
            break;
        if (find_obj_contact((struct TileObj *)sub, 1, (struct TileObj **)obj->entries, obj->entryCount) ||
            probe_obj_cells((struct TileObj *)sub, 1))
            sub->u.bro.counter = 5;
        else
            sub->u.bro.counter = 0x28;
        sub->state = 0;
        sub->action = 0xC;
        obj_load_record(sub->u.bro.attached, 5, 0, NULL, 0);
        sub->u.bro.attached->flags.bits.mode = 1;
        break;
    case 12:
        if (sub->u.bro.attached->anim == 5 && sub->u.bro.attached->flags.bits.animDone)
            obj_load_record(sub->u.bro.attached, 6, 0, NULL, 0);
        if (sub->u.bro.counter != 0 && --sub->u.bro.counter == 0)
        {
            obj_enter_stage3_unlink(sub);
            sub->u.bro.partner->u.bro.busy = 0;
        }
        break;
    case 0x3E:
        if (!sub->sprite->flags.bits.animDone)
            break;
        sub->state = 2;
        sub->dir = 5;
        motion_obj_set_move_target(sub, 0xC, 0x75 >> obj->underwater, -1);
        obj_set_id(sub, 0x1002);
        sub->airborne = 0;
        sub->u.bro.counter = 0;
        sub->action = 0x3F;
        break;
    case 0x3F:
    {
        struct FieldObj *partner;

        sub->u.bro.counter++;
        if (sub->u.bro.counter & ((2 << obj->underwater) >> obj->fastMoves))
            sub->dir++;
        motion_obj_step_motion(sub);
        if (obj->fastMoves)
            motion_obj_step_motion(sub);
        update_linked_pos(sub, obj->entries, 0, 0);
        if (sub->jumpFrame != -1)
            break;
        update_pair_facing(obj, 1, 1);
        sub->state = 3;
        obj->inAction = 0;
        obj->maySwitch = 1;
        obj->pairMove = PAIR_MOVE_NONE;
        sub->u.bro.slot->actionSet = 0;
        sub->action = 0;
        sub->u.bro.busy = 0;
        sub->walkSpeed = sub->moveSpeed = ((u16)obj->move100);
        if ((u8)(sub->u.bro.partner->u.bro.slot->actionSet - 1) <= 1)
            sub->u.bro.partner->u.bro.slot->nextActionSet = 0;
        else
            sub->u.bro.partner->u.bro.slot->actionSet = 0;
        sub->u.bro.partner->u.bro.busy = 0;
        if (obj->together)
            sub->u.bro.partner->action = 0;
        partner = sub->u.bro.partner;
        partner->moveSpeed = ((u16)obj->move100);
        partner->walkSpeed = ((u16)obj->move100);
        if (sub->u.bro.partner->jumpFrame != -1)
            sub->u.bro.partner->savedMoveSpeed = ((u16)obj->move100);
        if (obj->together)
            pair_turn_and_sample(obj, 0);
        sub->dir = sub->heading >> 5;
        obj->unk20B_4 = 0;
        sub->u.bro.slot->listPos[0] = sub->u.bro.slot->savedPos[0];
        sub->u.bro.slot->savedPos[0] = -1;
        advance_anim_frame(obj, sub, 0, 0);
        if (!(obj->together) && !(FIELD_OBJ_BYTE(sub, 0x352) & 0x80))
        {
            sub->u.bro.slot->savedPosB[0] = sub->u.bro.slot->listPos[0];
            sub->u.bro.slot->listPos[0] = 0;
            advance_anim_frame(obj, sub, 0, 0);
        }
        break;
    }
    case 0x46:
        if (--sub->u.bro.counter != 0)
            break;
        obj_set_id(sub, 0x1046);
        motion_obj_set_move_target(sub, 0x10, 0x64, (s16)((u16)obj->move100));
        sub->action = 0x47;
        break;
    case 0x47:
        motion_obj_step_motion(sub);
        update_linked_pos(sub, obj->entries, 0, 0);
        if (sub->jumpFrame != -1)
            break;
        sub->action = 0;
        sub->u.bro.busy = 0;
        sub->walkSpeed = sub->moveSpeed = 0x100 >> obj->underwater;
        sub->u.bro.partner->action = 0;
        sub->u.bro.partner->u.bro.busy = 0;
        obj->inAction = 0;
        if (!(obj->together))
            break;
        sub->u.bro.partner->walkSpeed = sub->u.bro.partner->moveSpeed = 0x100 >> obj->underwater;
        pair_turn_and_sample(obj, 0);
        break;
    case 0x48:
        motion_obj_step_motion(sub);
        if (obj->fastMoves)
            motion_obj_step_motion(sub);
        update_linked_pos(sub, obj->entries, 0, 0);
        if ((obj->together) && (FIELD_OBJ_BYTE(sub, 0x352) & 0x80))
        {
            s32 dx = sub->posX - sub->u.bro.partner->posX;
            s32 dy = sub->posY - sub->u.bro.partner->posY;

            if (((s32 (*)(s32))gMathRoutines)(dx * dx + dy * dy) > 0x1000)
                obj->forceQueue = 1;
        }
        if (sub->jumpFrame == -1)
        {
            OBJ_CALL(sub, syncFacing, 1);
            if (sub->u.bro.partner->jumpFrame == -1)
            {
                reset_sub_object(obj, sub);
                obj->unk20B_4 = 0;
            }
        }
        break;
    }
}

/* Puts one part of the pair (sub) back to its idle state: unlinks its aux control (aux36C), clears
 * its animation state and flags, ends its partner's (ptr388) action, restores its speed from the
 * owner's base speed (obj->unk100) and restarts its animation. When the pair moves together
 * (obj->together) the partner is reset the same way and pair_turn_and_sample runs. */
void reset_sub_object(struct Room *obj, struct FieldObj *sub)
{
    u16 baseSpeed;

    unlink_d54(sub->u.bro.attached);
    obj->inAction = 0; /* inAction */
    obj->maySwitch = 1;
    obj->pairMove = PAIR_MOVE_NONE;
    sub->u.bro.onlyMeetsBoards = 0;
    sub->u.bro.slot->actionSet = 0;
    sub->action = 0;
    sub->u.bro.busy = 0;
    /* partner in action 1 or 2: clear its sub-step, else its action */
    if ((u8)(sub->u.bro.partner->u.bro.slot->actionSet - 1) <= 1)
        sub->u.bro.partner->u.bro.slot->nextActionSet = 0;
    else
        sub->u.bro.partner->u.bro.slot->actionSet = 0;
    sub->u.bro.inBarrel = 0;
    baseSpeed = ((u16)obj->move100);
    sub->moveSpeed = baseSpeed;
    sub->walkSpeed = baseSpeed;
    sub->u.bro.slot->listPos[0] = sub->u.bro.slot->savedPos[0];
    sub->u.bro.slot->savedPos[0] = -1;
    advance_anim_frame(obj, sub, 0, 0);
    if (!obj->together && (FIELD_OBJ_BYTE(sub, 0x352) & 0x80) == 0)
    {
        sub->u.bro.slot->savedPosB[0] = sub->u.bro.slot->listPos[0];
        sub->u.bro.slot->listPos[0] = 0;
        advance_anim_frame(obj, sub, 0, 0);
    }
    sub->u.bro.partner->u.bro.busy = 0;
    if (obj->together)
    {
        struct FieldObj *partner;

        sub->u.bro.partner->action = 0;
        advance_anim_frame(obj, (struct FieldObj *)sub->u.bro.partner, FIELD_OBJ_BYTE(sub, 0x352) >> 7, 0);
        partner = sub->u.bro.partner;
        partner->moveSpeed = ((u16)obj->move100);
        partner->walkSpeed = ((u16)obj->move100);
        pair_turn_and_sample(obj, 0);
    }
}

/* Per-frame step of the bros pair: unless obj or its lead bro (partA) is blocked or animFlag is 0,
 * when the partner (partB) is nearly still and the lead too (rate4 <= 1, or <= 4 when underwater
 * is set and its frame is of kind 0) and the lead's action button was pressed (obj_test_mode 0),
 * runs the lead's action (obj_state_tick), or clears slot 0x50 when its frame's state16 bit 7 is
 * set. Always ends by advancing the lead's animation frame. */
void obj_step_if_ready(struct Room *obj, u32 animFlag)
{
    struct FieldObj *lead;

    if (obj->entering)
        goto advance;
    if (obj->unk291_0)
        goto advance;
    lead = obj->subA;
    if ((FIELD_OBJ_BYTE(lead, 0x2B5) & 8) != 0)
        goto advance;
    if (animFlag == 0)
        goto advance;
    if (((s16)obj->subB->action) > 4)
        goto advance;
    if (!obj->underwater || lead->u.bro.slot->action != 0 || ((s16)lead->action) > 4)
    {
        if (((s16)obj->subA->action) > 1)
            goto advance;
    }
    if ((obj_test_mode(obj, 0) << 24) == 0)
        goto advance;
    lead = obj->subA;
    if (!lead->u.bro.slot->blocked)
    {
        obj_state_tick(obj, lead);
        goto advance;
    }
    reset_slot_50(obj);
advance:
    advance_anim_frame(obj, (struct FieldObj *)obj->subA, 0, animFlag);
}

/* PairSub.state4: the part's mode. */
#define SUB_MODE_FOLLOW 0xD /* moves along with the pair's entries (dispatch_sub_state) */

/* Bits 3-6 of a map tile's first byte (tile_ptr_at): the tile's kind. */
#define TILE_KIND_MASK 0x78

/* The same eight bits of a flag byte, declared as u16 bit fields: the stores still use ldrb/strb,
 * but the masks are built as words, so a store of 1 shares its register with the other masks. */
struct Bits8H
{
    u16 b0 : 1;
    u16 b1 : 1;
    u16 b2 : 1;
    u16 b3 : 1;
    u16 b4 : 1;
    u16 b5 : 1;
    u16 b6 : 1;
    u16 b7 : 1;
};

struct PairFlagBits32
{
    u8 filler0[0xF8];
    u32 f8lo6 : 6;
    u32 f8bit6 : 1;
    u32 f8bit7 : 1;
    u8 fillerF9;
    u32 faLo5 : 5;
    u32 faMid5 : 5;
    u32 faBit10 : 1;
    u32 faHi5 : 5;
    u8 fillerFC[0x208 - 0xFC];
    u32 b0 : 1;
    u32 b1 : 1;
    u32 lead : 1;
    u32 b3 : 5;
};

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

/* Per-frame stage update for a pair object: while the pair is active and subB's frame table allows
 * it, starts the stage routine for subB's current frame (the mode in flags246 picks the entry), then
 * advances the animation frame and clears the slot when the pair's mode is 3. */
void entity_update_obj_update_stage(struct Room *obj, u32 active)
{
    struct BroSlot *frames;
    u32 spriteId;

    if (!(obj->entering) && !(obj->unk291_0) && !obj->subB->moveHeld && active != 0 &&
        (((obj->underwater) && obj->subB->u.bro.slot->action == 0 && (s16)obj->subB->action <= 4) ||
         (s16)obj->subB->action <= 1) &&
        obj_test_mode(obj, 1))
    {
        if (!(obj->together))
        {
            if ((gSys.keyMask & 8) && obj->subB->active && !obj->subB->u.bro.slot->blocked)
                obj_state_tick(obj, (struct FieldObj *)obj->subB);
            else
                reset_slot_50(obj);
        }
        else
        {
            frames = obj->subB->u.bro.slot;
            if (frames->blocked || frames->action == 0)
            {
                if ((obj->pairMove == PAIR_MOVE_NONE || obj->pairMove == PAIR_MOVE_MINI ||
                     obj->pairMove == PAIR_MOVE_UNDERGROUND || obj->pairMove == PAIR_MOVE_BARREL) &&
                    (obj->underwater))
                {
                    obj->subB->animSpeed = obj->subB->sprite->animSpeed = obj->animSpeed;
                    obj_enter_stage4(obj->subB);
                }
                else
                {
                    obj->subB->animSpeed = obj->subB->sprite->animSpeed = obj->animSpeed;
                    obj_init_motion(obj->subB, obj->subB->defaultJumpSpeed, obj->subB->defaultGravity,
                                    obj->subB->moveSpeed);
                    obj->subB->action = 2;
                    if (obj->subB->index == 0)
                        spriteId = obj->subB->u.bro.mini ? 0x2F : 0x2B;
                    else
                        spriteId = 0x2B;
                    set_slot_value(spriteId, -1);
                }
            }
            else if (obj->subA->action <= 1)
            {
                switch (frames->action)
                {
                case 0:
                    break;
                case 1:
                    obj->subB->animSpeed = obj->subB->sprite->animSpeed = obj->animSpeed;
                    if (obj->pairMove == PAIR_MOVE_UNDERGROUND)
                    {
                        obj_enter_stage4_slot(obj->subB, obj->underwater != 0);
                        obj->subA->u.bro.busy = 1;
                    }
                    else
                        setup_obj_rates(obj);
                    break;
                case 2:
                    obj->subB->animSpeed = obj->subB->sprite->animSpeed = obj->animSpeed;
                    if (obj->pairMove == PAIR_MOVE_UNDERGROUND)
                    {
                        obj_enter_stage4_aux(obj->subB);
                        obj->subA->u.bro.busy = 1;
                    }
                    else
                        setup_obj_rates(obj);
                    break;
                case 4:
                    obj->subB->animSpeed = obj->subB->sprite->animSpeed = obj->animSpeed;
                    if (obj->pairMove == PAIR_MOVE_WATER)
                        pair_start_state_2e(obj);
                    else if (obj->pairMove == PAIR_MOVE_MINI)
                        pair_b_jump_to_a_65(obj);
                    else
                        pair_start_state_10(obj);
                    break;
                case 3:
                    obj->subB->animSpeed = obj->subB->sprite->animSpeed = obj->animSpeed;
                    if (obj->pairMove == PAIR_MOVE_UNDERGROUND)
                        pair_b_jump_onto_a_40(obj);
                    else
                        pair_start_state_1d(obj);
                    break;
                case 7:
                    obj->subB->animSpeed = obj->subB->sprite->animSpeed = obj->animSpeed;
                    pair_b_jump_onto_a_51(obj);
                    break;
                }
            }
        }
    }
    advance_anim_frame(obj, obj->subB, obj->together, obj->together ? active : 0);
    if (!obj->together && obj_test_mode(obj, 3))
        reset_slot_50(obj);
}

/* Puts the pair into follow mode: unless noCombos is set, with B on frame entry 1 the pair's
 * offset becomes B's target in pixels (the speed along A's direction is worked out but unused).
 * Then sets inAction, unk209_5, both parts' joined and both parts' mode
 * to SUB_MODE_FOLLOW. */
void setup_obj_rates(struct Room *obj)
{
    u8 angle;
    s32 speed;
    s32 vx;
    s32 vy;

    if (!(obj->noCombos) && obj->subB->u.bro.slot->action == 1)
    {
        /* A's eight-way direction, turned around, as a 256-step angle */
        angle = (obj->subA->dir ^ 4) << 5;
        obj->pixX = obj->subB->posX / 256;
        obj->pixY = obj->subB->posY / 256;
        speed = obj->speed240;
        vx = gSineTable[angle] * speed;
        if (vx < 0)
            vx = -vx;
        vy = gCosineTable[angle] * speed;
        if (vy < 0)
            vy = -vy;
    }
    obj->inAction = 1;
    obj->unk209_5 = 1;
    obj->subB->u.bro.joined = obj->subA->u.bro.joined = 1;
    obj->subB->action = obj->subA->action = SUB_MODE_FOLLOW;
}

/* Picks the pair's next state. While B is in mode 0xD it moves along with the pair's entries and
   keeps its unk14 + unk18 level equal to A's. Once unk209_5 is clear, B's current frame
   entry (1 or 2) and the pair's mode (flags246 bits 2-4) choose the next state; in modes 0 and 8
   it also depends on which hero leads (B's unk54) and on that hero's story flag (0x206/0x207 for
   entry 1, 0x20A/0x20B for entry 2). Any state picked sets A's busy. */
void dispatch_sub_state(struct Room *obj)
{
    struct FieldObj *follower;

    if ((s16)obj->subB->action == SUB_MODE_FOLLOW)
    {
        advance_obj_motion(obj->subB, obj->entries);
        if (!obj_flags_2b5_07_set(obj->subB))
            obj->unk209_5 = 0;
        obj_advance_motion(obj->subB);
        update_linked_pos(obj->subB, obj->entries, 0, 0);
        follower = obj->subB;
        if (follower->posZ + follower->zOffset != obj->subA->posZ + obj->subA->zOffset)
            follower->zOffset = obj->subA->posZ + obj->subA->zOffset - follower->posZ;
    }
    if (obj->unk209_5)
        return;
    switch (obj->subB->u.bro.slot->action)
    {
    case 1:
        if (obj->pairMove == PAIR_MOVE_NONE || obj->pairMove == PAIR_MOVE_MINI)
        {
            if (obj->subB->index == 0)
            {
                if (test_flag(gSaveData->roomFlags, NULL, 0x206))
                {
                    pair_start_state_3b(obj);
                    break;
                }
            }
            else
            {
                if (test_flag(gSaveData->roomFlags, NULL, 0x207))
                {
                    pair_ab_jump_start(obj);
                    break;
                }
            }
            pair_state_80_start(obj);
        }
        else if (obj->pairMove == PAIR_MOVE_WATER)
            pair_start_state_37(obj);
        else if (obj->pairMove == PAIR_MOVE_BARREL)
            set_sub_pair_state_49(obj);
        else
            obj_enter_stage4_slot(obj->subB, (ROOM_BYTE(obj, 0xFB) >> 2) & 1);
        break;
    case 2:
        if (obj->pairMove == PAIR_MOVE_NONE)
        {
            if (obj->subB->index == 0)
            {
                if (test_flag(gSaveData->roomFlags, NULL, 0x20A))
                    pair_begin_state_6c(obj);
                else
                    pair_state_90_start(obj);
            }
            else
            {
                if (test_flag(gSaveData->roomFlags, NULL, 0x20B))
                    pair_state_77_start(obj);
                else
                    pair_start_linked_parts(obj);
            }
        }
        else if (obj->pairMove == PAIR_MOVE_MINI)
            init_sub_pair(obj);
        else if (obj->pairMove == PAIR_MOVE_WATER)
            pair_start_state_3a(obj);
        else if (obj->pairMove == PAIR_MOVE_BARREL)
            init_sub_pair(obj);
        else
            obj_enter_stage4_aux(obj->subB);
        break;
    default:
        return;
    }
    obj->subA->u.bro.busy = 1;
}

// Returns 1 if sub is blocked: by the map tiles at its corners, or by overlapping any entity in
// list A or in lists B1/B2 (which lie back to back in entries[]); 0 if it is free.
u8 overlaps_entry_lists(struct Room *obj, struct FieldObj *sub)
{
    struct FieldObj **entry;
    s32 countA;
    s32 countB;
    s32 startB;

    if (obj_tile_corners_check((struct TileObj *)sub))
        return 1;
    if (obj->boardStart != 0)
    {
        entry = &obj->entries[obj->boardStart];
        for (countA = obj->boardCount; countA != 0; countA--, entry++)
        {
            if (objects_overlap(sub, *entry))
                return 1;
        }
    }
    if (obj->barrelStart != 0)
        startB = obj->barrelStart;
    else if (obj->rockStart != 0)
        startB = obj->rockStart;
    else
        startB = 0;
    if (startB > 0)
    {
        entry = &obj->entries[startB];
        for (countB = obj->barrelCount + obj->rockCount; countB != 0; countB--, entry++)
        {
            if (objects_overlap(sub, *entry))
                return 1;
        }
    }
    return 0;
}

extern const u16 gRomTestTable[];
extern const u16 gRomSlotTable[];
extern const u8 gRomSlotValue[];

// Advances part `part`'s animation one frame. When `animate` is set and the part has no busy flag, it
// steps past frames whose ROM slot test fails (the flag test in the sequence's table). A new frame
// copies its tiles into the part's OBJ VRAM bank and plays its sound; an unchanged frame that was
// stepped resets the slot.
void advance_anim_frame(struct Room *obj, struct FieldObj *sub, u32 part, u32 animate)
{
    struct BroSlot *frames;
    s8 *seq;
    s8 prevFrame;
    u8 advanced;
    u8 frameId;
    u16 slotFlag;
    u8 *gfx;
    const u8 *tileOfs;
    u32 frame;
    u8 sound;

    frames = sub->u.bro.slot;
    seq = frames->actionLists[part][frames->actionSet];
    if (seq[0] == -1)
        return;
    prevFrame = frames->action;
    advanced = FALSE;
    if ((!sub->moveMode && !sub->moveHeld) && animate != 0 &&
        obj_test_mode(obj, ((FIELD_OBJ_BYTE(sub, 0x352) >> 7) ^ 1) + 2) &&
        test_flag(gSaveData->roomFlags, NULL, gRomTestTable[sub->index * 2 + part]))
    {
        do
        {
            frames->listPos[part]++;
            frameId = seq[frames->listPos[part]];
            if (seq[frames->listPos[part]] == -1)
            {
                frames->listPos[part] = 0;
                frameId = seq[0];
            }
            slotFlag = gRomSlotTable[sub->index * 28 + part * 14 + (s8)frameId];
        } while (slotFlag != 0 && !test_flag(gSaveData->roomFlags, NULL, slotFlag));
        advanced = TRUE;
    }
    frames->action = seq[frames->listPos[part]];
    if (frames->action != prevFrame)
    {
        gfx = *(u8 **)(*(u8 **)((u8 *)obj + 0x1C) + 0x10);
        tileOfs = gRomTileOfsA;
        frame = sub->u.bro.slot->action;
        dma_copy_or_queue(*(u8 **)(gfx + 8) + (tileOfs[frame] << 5),
                          (void *)(0x06010DC0 + (sub->index << 10)), gRomTileOfsB[frame] << 5, 0x20, 0);
        if (advanced)
        {
            sound = gRomSlotValue[sub->index * 28 + part * 14 + frames->action];
            if (sound != 0)
                set_slot_value(sound, -1);
        }
    }
    else if (advanced)
    {
        reset_slot_50(obj);
    }
}

/* Turns the follower part of a scene pair to face its leader, then fills the pair's motion queue with
   the leader's recent path: samples step back from the leader's target toward the follower, one per
   speed step (leadB picks which part leads). Does nothing unless together is set. */
void pair_turn_and_sample(struct Room *pair, u32 leadB)
{
    struct FieldObj *follower;
    struct FieldObj *leader;
    s32 dx;
    s32 dy;
    s32 facing;
    s32 x;
    s32 y;
    s32 stepX;
    s32 stepY;
    s32 dist;
    s32 covered;
    s32 count;
    s32 shift;
    s32 i;

    if (!(pair->together))
        return;
    pair->speed240 = pair->pairMove == PAIR_MOVE_BARREL ? 0x1400 : 0x1000;
    pair->subBAhead = leadB;
    if (leadB == 0)
    {
        follower = pair->subB;
        leader = pair->subA;
    }
    else
    {
        leader = pair->subB;
        follower = pair->subA;
    }
    dx = leader->posX - follower->posX;
    dy = leader->posY - follower->posY;
    if (dx != 0 || dy != 0)
    {
        facing = gRomFacingTable[(arc_tan2((s16)-dy, (s16)dx) << 16) >> 28];
        follower->heading = facing << 5;
        if (follower->state > 2)
            follower->dir = facing;
    }
    follower->u.bro.queuePos = 0xFF;
    follower->u.bro.queueing = 0;
    leader->u.bro.queuePos = 0;
    leader->u.bro.queueing = 0;
    x = leader->posX;
    y = leader->posY;
    stepX = gDirVectors[(follower->heading >> 5) * 2] / 4;
    stepY = gDirVectors[(follower->heading >> 5) * 2 + 1] / 4;
    dist = SQRT(dx * dx + dy * dy);
    covered = 0;
    count = DIV(pair->speed240, 0x40);
    shift = 0;
    if (leader->slopeDir == 3 && follower->slopeDir == 3)
        shift = leader->u.bro.slowdown != 0;
    leader->u.bro.queuePos = count >> shift;
    for (i = leader->u.bro.queuePos - 1; i >= 0; i--)
    {
        pair->queue[i].x = x;
        pair->queue[i].y = y;
        if (stepX != 0 || stepY != 0)
        {
            covered += 0x40;
            if (covered > dist)
                stepX = stepY = 0;
            x -= stepX;
            y -= stepY;
        }
    }
}

void queue_sub_motion(struct Room *obj)
{
    struct FieldObj *mover;
    struct FieldObj *other;
    s32 dx;
    s32 dy;
    s32 stepX;
    s32 stepY;
    s32 x;
    s32 y;
    s32 count;

    if (!(obj->together))
        return;
    if (!(obj->subBAhead))
    {
        other = obj->subB;
        mover = obj->subA;
    }
    else
    {
        mover = obj->subB;
        other = obj->subA;
    }
    if (other->moveMode)
        return;
    if ((obj->forceQueue) || mover->posX != mover->prev.posX || mover->posY != mover->prev.posY ||
        obj_compare_depth(mover, other) < 0)
    {
        dx = mover->posX - mover->prev.posX;
        dy = mover->posY - mover->prev.posY;
        if (dx <= 0)
        {
            stepX = 0;
            if (dx < 0)
                stepX = -0x40;
        }
        else
        {
            stepX = 0x40;
        }
        if (dy <= 0)
        {
            stepY = 0;
            if (dy < 0)
                stepY = -0x40;
        }
        else
        {
            stepY = 0x40;
        }
        x = mover->prev.posX;
        y = mover->prev.posY;
        for (count = (mover->moveSpeed >> mover->u.bro.slowdown) / 64; count != 0; count--)
        {
            x += stepX;
            y += stepY;
            if (stepX > 0)
            {
                if (x >= mover->posX)
                    stepX = 0;
            }
            else if (stepX < 0)
            {
                if (x <= mover->posX)
                    stepX = 0;
            }
            if (stepY > 0)
            {
                if (y >= mover->posY)
                    stepY = 0;
            }
            else if (stepY < 0)
            {
                if (y <= mover->posY)
                    stepY = 0;
            }
            obj->queue[mover->u.bro.queuePos].x = x;
            do
            {
                obj->queue[mover->u.bro.queuePos].y = y;
            } while (0);
            mover->u.bro.queuePos++;
        }
        mover->u.bro.queueing = 1;
        obj->forceQueue = 0;
    }
    else
    {
        mover->u.bro.queueing = 0;
    }
}

/* Keeps the follower (subB) at the spot one spacing behind the anchor (subA), in the direction the anchor
 * faces. With allowMove, a follower more than a pixel off that spot starts a move to it instead of
 * snapping there. */
void follow_anchor(struct Room *obj, u32 allowMove)
{
    struct FieldObj *follower;
    struct FieldObj *anchor;
    s32 spotX;
    s32 spotY;
    u8 spotAngle;
    s32 spacing;

    if (obj->together)
        return;
    follower = obj->subB;
    anchor = obj->subA;
    {
        struct Bits8 *bits = (struct Bits8 *)&FIELD_OBJ_BYTE(anchor, 0x20C);

        bits->b5 = 0;
        bits->b7 = 0;
        bits->b6 = 0;
    }
    {
        struct Bits8 *bits = (struct Bits8 *)&FIELD_OBJ_BYTE(follower, 0x20C);

        bits->b5 = 0;
        bits->b7 = 0;
        bits->b6 = 0;
    }
    spotX = anchor->posX;
    spotY = anchor->posY;
    spotAngle = (anchor->dir ^ 4) << 5;
    spacing = obj->speed240;
    spotX += gSineTable[spotAngle] * spacing / 0x4000;
    spotY -= gCosineTable[spotAngle] * spacing / 0x4000;
    if (obj->pairMove == PAIR_MOVE_NONE)
        obj->maySwitch = 1;
    else
        obj->maySwitch = 0;
    if (allowMove == 0 && (spotX >= follower->posX + 0x100 || spotX <= follower->posX - 0x100 ||
                           spotY >= follower->posY + 0x100 || spotY <= follower->posY - 0x100))
    {
        contacts_obj_start_move(follower, 1, 0, spotX / 256, spotY / 256, 0, follower->moveSpeed);
        follower->moveStopsAtTiles = 1;
        follower->moveStopsAtObjs = 1;
        anchor->u.bro.busy = 1;
        obj->phase = ROOM_BROS_JOIN;
    }
    else
    {
        follower->posX = follower->prev.posX = spotX;
        follower->posY = follower->prev.posY = spotY;
        follower->posZ = follower->prev.posZ = anchor->posZ;
        follower->zOffset = follower->prev.zOffset = anchor->zOffset;
        anchor->speedX = 0;
        anchor->speedY = 0;
        obj->together = 1;
        pair_turn_and_sample(obj, 0);
    }
}

/* Looks at the map tile at the edge of part A in the direction it faces (the top 3 bits of
 * PairSub.dir2, 8 ways; diagonals never match): with mode 0 says whether that tile's kind is 0x18,
 * otherwise whether it is 0x28 or 0x38. Positions are 24.8 fixed point, tiles 16 px (0x1000). */
u8 anchor_tile_matches(struct Room *obj, u32 mode)
{
    struct FieldObj *anchor;
    s32 facing;
    s32 x;
    s32 y;
    s32 roundX;
    s32 roundY;
    struct FieldMap *map;
    struct MapTile *tile;
    s32 tileX;

    anchor = obj->subA;
    facing = anchor->heading >> 5;
    if (((u8)(facing ^ 1) & 1) == 0)
    {
        return 0;
    }
    x = anchor->prev.posX;
    y = anchor->prev.posY;
    switch (facing)
    {
    case 0:
        y += 0x100;
        break;
    case 2:
        x -= anchor->tileBoxWidth >> 1;
        break;
    case 4:
        y -= anchor->tileBoxDepth;
        break;
    case 6:
        x += -0x100;
        x += anchor->tileBoxWidth >> 1;
        break;
    }
    map = obj->map;
    roundX = x;
    if (roundX < 0)
    {
        roundX += 0xFFF;
    }
    tileX = (roundX << 4) >> 16;
    roundY = y;
    if (roundY < 0)
    {
        roundY += 0xFFF;
    }
    tile = tile_ptr_at(map, tileX, ((roundY << 4) >> 16));
    if (mode == 0)
    {
        if (tile->kind == 3)
        {
            return 1;
        }
    }
    else
    {
        if (tile->kind == 5 || tile->kind == 7)
        {
            return 1;
        }
    }
    return 0;
}

/* Only while together is set: leaves pair modes 0x14-0x1C first, stores the new mode flags, clears
   bits 5-7 of both parts' flags20C and restarts part B's animation. */
void set_sub_pair_mode(struct Room *obj, u8 a, u8 b, u8 c)
{
    if (obj->together)
    {
        if (obj->pairMove == PAIR_MOVE_5 || obj->pairMove == PAIR_MOVE_6 || obj->pairMove == PAIR_MOVE_7)
            pair_set_mode(obj, PAIR_MOVE_NONE, 0);
        /* Clear bit 4, put a in bit 6 and c in bit 7, set bit 0; b goes to unk20B_1. */
        {
            struct Bits8H *f = (struct Bits8H *)&ROOM_BYTE(obj, 0x208);

            f->b4 = 0;
            f->b6 = a;
            f->b7 = c;
            f->b0 = 1;
        }
        ((struct Bits8H *)&ROOM_BYTE(obj, 0x20B))->b1 = b;
        {
            struct Bits8 *bits = (struct Bits8 *)&FIELD_OBJ_BYTE(obj->subA, 0x20C);

            bits->b5 = 0;
            bits->b7 = 0;
            bits->b6 = 0;
        }
        {
            struct Bits8 *bits = (struct Bits8 *)&FIELD_OBJ_BYTE(obj->subB, 0x20C);

            bits->b5 = 0;
            bits->b7 = 0;
            bits->b6 = 0;
        }
        obj->subB->sprite->animSpeed = 0x10;
        obj->subB->u.bro.slot->savedPosB[0] = obj->subB->u.bro.slot->listPos[0];
        obj->subB->u.bro.slot->listPos[0] = 0;
        advance_anim_frame(obj, obj->subB, 0, 0);
    }
}

/*
 * Swaps the pair's two parts. With mode 0 each part starts gliding to the other's target, at a speed
 * of 0x200 shifted by the pair's faBit10 bit; otherwise each part is set straight onto the other's
 * position. Then the pair's lead is updated, as the flags say.
 */
void swap_sub_pair(struct Room *obj, s32 mode)
{
    u32 copyPos = 1;

    pair_shift_advance(obj, 1);
    obj->subA->u.bro.busy = 1;
    obj->subB->u.bro.busy = 1;
    {
        struct FieldObj *a = obj->subA;

        obj->subB->followsFloor = 1;
        a->followsFloor = 1;
    }
    if (mode == 0)
    {
        obj->subA->state = 2;
        obj->subB->state = 2;
        contacts_obj_start_move(obj->subA, 1, 0, obj->subB->posX / 256, obj->subB->posY / 256, 0,
                                0x200 >> ((struct PairFlagBits32 *)obj)->faBit10);
        obj->subA->moveStopsAtObjs = 1;
        obj->subA->moveStopsAtTiles = 1;
        contacts_obj_start_move(obj->subB, 1, 0, obj->subA->posX / 256, obj->subA->posY / 256, 0,
                                0x200 >> obj->underwater);
        obj->subB->moveStopsAtObjs = 1;
        obj->subB->moveStopsAtTiles = 1;
        obj->iconSwap = 1;
    }
    else
    {
        s32 x = obj->subA->posX;
        s32 y = obj->subA->posY;
        s32 z = obj->subA->posZ;

        obj_set_or_add_pos(obj->subA, obj->subB->posX, obj->subB->posY, obj->subB->posZ, copyPos, 0);
        obj_set_or_add_pos(obj->subB, x, y, z, copyPos, 0);
    }
    obj->savedCameraFollows = obj->cameraFollows;
    if ((obj->cameraFollows) && obj->cameraTarget == obj->leader)
    {
        obj->cameraFollows = 0;
        obj->cameraTarget ^= 1;
    }
    obj->together = 0;
    obj->switching = 1;
    obj->changingPlaces = 1;
}

/* Hands the lead of a pair of sub-parts over to the other one: flips the lead bit, points subA at
   the new leader and subB at the follower, swaps their mid8 fields, gives them their animation
   frames (1 for the leader, 2 for the follower) and snaps both to their targets. The lead is also
   published to the effect state. */
void select_sub_pair(struct Room *obj)
{
    u32 savedMid8;

    ((struct PairFlagBits32 *)obj)->lead ^= 1;
    obj->changingPlaces = 0;
    obj->together = 1;
    obj->switching = 0;
    obj->cameraFollows = ((struct PairFlagBits32 *)obj)->f8bit7;
    gEffectState->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)] = obj->leader;
    gEffectState->vars[SCRIPT_VAR(FIELD_VAR_CAMERA_TARGET)] = obj->cameraTarget;
    obj->subA = obj->entries[obj->leader];
    obj->subB = obj->entries[((struct PairFlagBits32 *)obj)->lead ^ 1];
    obj->subA->u.bro.slot->button = 1;
    obj->subA->u.bro.slot->switchButton = 0x100;
    obj->subB->u.bro.slot->button = 2;
    obj->subB->u.bro.slot->switchButton = 0x200;
    savedMid8 = obj->subA->u.bro.queuePos;
    obj->subA->u.bro.queuePos = obj->subB->u.bro.queuePos;
    obj->subB->u.bro.queuePos = savedMid8;
    obj->subA->u.bro.leads = 1;
    obj->subB->u.bro.leads = 0;
    {
        struct FieldObj *first = obj->subA;
        struct FieldObj *second = obj->subB;

        second->moveStopsAtTiles = 0;
        second->moveStopsAtObjs = 0;
        first->moveStopsAtTiles = 0;
        first->moveStopsAtObjs = 0;
    }
    obj->subA->state = 3;
    obj->subB->state = 3;
    obj->subA->prev.posX = obj->subA->posX;
    obj->subA->prev.posY = obj->subA->posY;
    obj->subB->prev.posX = obj->subB->posX;
    obj->subB->prev.posY = obj->subB->posY;
    obj->subA->u.bro.busy = 0;
    obj->subB->u.bro.busy = 0;
    advance_anim_frame(obj, obj->subA, 0, 0);
    advance_anim_frame(obj, obj->subB, 1, 0);
    obj->unkE8 = obj->unkEC = 0;
}

// Steps A's state slots and animation and marks both members (busy). Once all of
// state2D8's low five bits are set it brings the camera onto the pair and goes to action 4:
// with mode 0 it pans the camera to centre on B, above the floor B stands on (entry
// B->field238, or B's own unk14) less the sel28D/sel28F margin; otherwise the camera follows the
// other member (unkFA bits 5-9, ^ 1). Until then it sets object mode 2 (step 0x10 with mode 0,
// else 1), clears A's flags20D bits 3 and 6, sets unkF9_5 and goes to action 0x11.
void start_sub_pair_step(struct Room *obj, s32 mode)
{
    s32 camX;
    s32 camY;

    pair_shift_advance(obj, 1);
    obj->subA->u.bro.busy = 1;
    obj->subB->u.bro.busy = 1;
    if (obj->leftBro == 31)
    {
        if (mode == 0)
        {
            s32 floor;
            u8 *margin;

            if (obj->subB->linkIndex != -1)
            {
                struct FieldObj *standOn = obj->entries[obj->subB->linkIndex];

                floor = standOn->posZ + standOn->zOffset;
            }
            else
            {
                floor = obj->subB->posZ;
            }
            camX = obj->subB->posX / 256 - SCREEN_WIDTH / 2;
            camY = (obj->subB->posY - floor) / 256;
            if (obj->subB->jumpFrame != -1)
                margin = &obj->byte28D;
            else
                margin = &obj->byte28F;
            sprites_obj_set_move_target(obj, 1, 0, camX, camY - *margin, 0xC00);
        }
        else
        {
            camera_track_entity(obj, obj->cameraTarget ^ 1, 0);
        }
        obj->phase = ROOM_SWITCH_LEADER;
    }
    else
    {
        u32 step = 1;

        if (mode == 0)
            step = 0x10;
        set_object_mode(obj, 2, step, 0, 0xFFFF, 0xFFFF);
        obj->subA->stoppedByTiles = 0;
        obj->subA->followsFloor = 0;
        obj->unkF9_5 = 1;
        obj->phase = ROOM_SWITCH_ROOM;
    }
}

extern u16 gObjPalette0Color1Shadow; /* OBJ palette 0, colour 1 (palette shadow) */
extern u16 gObjPalette1Color1Shadow; /* OBJ palette 1, colour 1 (palette shadow) */
extern const u16 gRomLevelTable[];

extern const s8 gRomAmountTable[];

/* Ring pair: the sprite a landing member switches to (0x1052 while byte54 is set). */
static inline void pair_sub_set_land_id(struct FieldObj *sub)
{
    u16 id;

    if (sub->index == 0)
    {
        if (FIELD_OBJ_BYTE(sub, 0x35B) & 8)
            id = 0x103C;
        else
            id = 0x103B;
    }
    else
    {
        id = 0x1052;
    }
    obj_set_id(sub, id);
}

/*
 * While the pair is in mode 1 or 2 (byte12A), not busy (flagF9 bits 4-5) and `other` isn't moving
 * (flags2B5 bits 0-2), looks up other's zone (kept in e4) and marks other as touched (unk353_6).
 * If other isn't locked (unk353_7), `engage` is set and the pair is in mode 2, the pair
 * engages: both subs shift their state slots, B is held back 60 frames (unk2B8_5) when it is
 * along and other lies in front, the object enters mode 2 (step 0x10), both subs' busy
 * are set and the pair goes to mode 7. Returns 1 when it engaged, else 0.
 */
u32 try_engage_pair(struct Room *obj, struct FieldObj *other, u8 engage, u8 zoneFlag, ByteArg zoneFlag2Arg)
{
    struct ZoneEntry *zone;
    u8 otherFlags;
    u8 zoneFlag2;
    zoneFlag2 = zoneFlag2Arg.value;

    if ((u8)(obj->phase - ROOM_ENTER) <= ROOM_PLAY - ROOM_ENTER && (!obj->unkF9_4 && !obj->unkF9_5) &&
        other->moveMode == 0)
    {
        zone = find_zone_offset(other, obj->e0, &obj->zoneOffX, &obj->zoneOffY, zoneFlag, zoneFlag2);
        obj->e4 = zone;
        if (zone != NULL)
        {
            otherFlags = FIELD_OBJ_BYTE(other, 0x353);
            otherFlags |= 0x40;
            FIELD_OBJ_BYTE(other, 0x353) = otherFlags;
            if ((otherFlags & 0x80) == 0 && engage != 0 && obj->phase == ROOM_PLAY)
            {
                obj_shift_state_slots(obj->subA);
                obj_shift_state_slots(obj->subB);
                if (obj->together)
                {
                    if (obj_compare_depth(other, other->u.bro.partner) != 0)
                    {
                        obj->unk2B8_5 = 1;
                        obj->timer26E = 60;
                    }
                }

                set_object_mode(obj, 2, 0x10, 0, 0xFFFF, 0xFFFF);
                obj->subA->u.bro.busy = 1;
                *(&FIELD_OBJ_BYTE(obj->subB, 0x351)) |= 0x40;
                obj->phase = ROOM_CHANGE_ROOM;
                return 1;
            }
        }
    }
    return 0;
}

/* One frame of a paired object's movement: mode 7 is frozen while obj->field264 is set. Mode 5 ramps the
 * speed up over 16 steps and sets both halves' timers; any other mode takes the speed from the terrain
 * under the lead half or from the mode's table. The move is applied to the lead half (and to the partner
 * too when it is linked), then the landing and slope checks run. */
void pair_ring_pair_step(struct Room *obj)
{
    s32 speed;
    s32 moveX;
    s32 moveY;
    s32 moveZ;
    if ((obj->pairMove == PAIR_MOVE_7) && (obj->field264 != 0))
    {
        return;
    }
    moveZ = 0;
    {
        struct FieldObj *subB = obj->subB;
        obj->subA->hasShadow = 0;
        subB->hasShadow = 0;
    }
    if (obj->pairMove == PAIR_MOVE_5)
    {
        s32 step = 0x400 >> (obj->underwater);
        s32 count;
        s32 i;
        speed = 0;
        count = 0;
        for (i = 0; i < 16; i++)
        {
            speed += step;
            if ((++count) == 4)
            {
                if (step > 0)
                {
                    step -= 0x100 >> ((((u32)ROOM_BYTE(obj, 0xFB)) << 29) >> 31);
                }
                count = 0;
            }
        }

        speed /= 0x100;
        obj->unk20B_6 = 1;
        {
            struct FieldObj *subB = obj->subB;
            struct FieldObj *subA = obj->subA;
            s32 frames = 0x400 >> obj->underwater;
            subA->moveSpeed = frames;
            subB->moveSpeed = frames;
            subA->walkSpeed = frames;
            subB->walkSpeed = frames;
        }
    }
    else
    {
        if (obj->subA->u.bro.mini)
        {
            speed = 0x20;
        }
        else if (obj->subA->u.bro.waterFilled)
        {
            speed = 0x10;
        }
        else if (obj->subA->u.bro.underground)
        {
            speed = 0x10;
        }
        else if (obj->subA->u.bro.inBarrel)
        {
            speed = 0x10;
        }
        else
        {
            speed = gRomAmountTable[obj->pairMove];
        }
        if (obj->underwater)
        {
            speed /= 2;
        }
        if (speed > 0x20)
        {
            speed = 0x20;
        }
    }
    switch (obj->enterDir)
    {
    case 0:
        moveX = 0;
        moveY = -speed;
        if (obj->subA->slopeDir == 3)
        {
            moveZ = moveY;
        }
        break;

    case 4:
        moveX = 0;
        moveY = speed;
        if (obj->subA->slopeDir == 3)
        {
            moveZ = moveY;
        }
        break;

    case 2:
        moveX = speed;
        moveY = 0;
        if (obj->subA->slopeDir == 1)
        {
            moveZ = moveX;
        }
        else if (obj->subA->slopeDir == 2)
        {
            moveZ = -moveX;
        }
        break;

    case 6:
        moveX = -speed;
        moveY = 0;
        if (obj->subA->slopeDir == 1)
        {
            moveZ = moveX;
        }
        else if (obj->subA->slopeDir == 2)
        {
            moveZ = -moveX;
        }
        break;
    }

    obj->subA->posX -= moveX * 0x100;
    obj->subA->posY -= moveY * 0x100;
    obj->subA->posZ -= moveZ * 0x100;
    if (obj->pairMove != PAIR_MOVE_7)
    {
        obj_step_tile_collide(obj->subA, 1, 0);
    }
    obj->subA->prev.posX = obj->subA->posX;
    obj->subA->prev.posY = obj->subA->posY;
    obj->subA->prev.posZ = obj->subA->posZ;
    obj->subA->prev.zOffset = obj->subA->zOffset;
    {
        struct FieldObj *sub = obj->subA;
        sub->prev.layers = 0;
        sub->prev.slopeDir = 0;
        sub->layers = 0;
        sub->slopeDir = 0;
    }
    if (ROOM_BYTE(obj, 0x2B8))
    {
    }
    if (obj->pairMove == PAIR_MOVE_5)
    {
        obj->timer26E = 4;
        {
            struct FieldObj *subB = obj->subB;
            obj->subA->action = 0x71;
            subB->action = 0x71;
        }
    }
    else
    {
        obj->subA->followsFloor = 0;
        contacts_obj_start_move(obj->subA, 2, 1, moveX, moveY, moveZ, 0x10);
    }
    if (obj->pairMove != PAIR_MOVE_7)
    {
        if (obj->together)
        {
            obj->subB->posX -= moveX * 0x100;
            obj->subB->posY -= moveY * 0x100;
            obj->subB->posZ -= moveZ * 0x100;
            obj_step_tile_collide(obj->subB, 1, 0);
            obj->subB->prev.posX = obj->subB->posX;
            obj->subB->prev.posY = obj->subB->posY;
            obj->subB->prev.posZ = obj->subB->posZ;
            obj->subB->prev.zOffset = obj->subB->zOffset;
            {
                struct FieldObj *sub = obj->subB;
                sub->prev.layers = 0;
                sub->prev.slopeDir = 0;
                sub->layers = 0;
                sub->slopeDir = 0;
            }
            if (obj->pairMove <= PAIR_MOVE_BARREL)
            {
                obj->subB->followsFloor = 0;
                contacts_obj_start_move(obj->subB, 2, 1, moveX, moveY, moveZ, 0x10);
            }
        }
        pair_turn_and_sample(obj, 0);
    }
    if ((obj->pairMove == PAIR_MOVE_NONE) && (obj->underwater))
    {
        if (obj->subA->zOffset > 0)
        {
            if (obj->subA->zOffset < 0x100)
            {
                if (obj->subA->active)
                {
                    obj->subA->zOffset = 0;
                }
                if ((obj->together) && obj->subB->active)
                {
                    obj->subB->zOffset = 0;
                }
            }
            else
            {
                if (obj->subA->active)
                {
                    pair_sub_set_land_id(obj->subA);
                    obj->subA->state = 5;
                }
                if ((obj->together) && obj->subB->active)
                {
                    pair_sub_set_land_id(obj->subB);
                    obj->subB->state = 5;
                }
            }
        }
    }
    if (obj->unk2B8_5)
    {
        obj->iconsForce = 2;
    }
}

/* Per-frame motion of a moving pair (entering): advances sub A along the pair's entries,
   and sub B too while it has one (together) and B isn't held back (unk2B8_5, which
   half26E counts down). Bit 4 stays set while the leading sub is still busy. When the motion
   ends, each sub's pending offsets (unk18, unk40) are folded into unk14/unk3C unless flagFB
   bit 2 keeps them, its flags are reset, and the pair turns to face (pair_turn_and_sample);
   otherwise the subs' screen bounds are checked. */
void update_sub_pair(struct Room *obj)
{
    if (!obj->entering)
        return;
    obj->subA->stoppedByTiles = 0;
    advance_obj_motion(obj->subA, obj->entries);
    obj_advance_motion(obj->subA);

    if (!(obj->unk2B8_5) && (obj->together))
    {
        obj->subB->stoppedByTiles = 0;
        advance_obj_motion(obj->subB, obj->entries);
        obj_advance_motion(obj->subB);
    }

    /* still moving while the leading sub is busy */
    if (obj->together)
    {
        obj->entering = obj_flags_2b5_07_set(obj->subB);
        if (obj->unk2B8_5)
        {
            obj->timer26E--;
            if (obj->timer26E == 0)
                obj->unk2B8_5 = 0;
        }
    }
    else
    {
        obj->entering = obj_flags_2b5_07_set(obj->subA);
    }

    if (!obj->entering)
    {
        /* motion done: settle sub A */
        if (!obj->underwater)
        {
            obj->subA->posZ += obj->subA->zOffset;
            obj->subA->zOffset = 0;
            obj->subA->prev.posZ += obj->subA->prev.zOffset;
            obj->subA->prev.zOffset = 0;
        }
        obj->subA->u.bro.offMap = 0;
        obj->subA->stoppedByTiles = 1;
        obj->subA->followsFloor = 1;
        if (obj->together)
        {
            /* and sub B */
            if (!obj->underwater)
            {
                obj->subB->posZ += obj->subB->zOffset;
                obj->subB->zOffset = 0;
                obj->subB->prev.posZ += obj->subB->prev.zOffset;
                obj->subB->prev.zOffset = 0;
            }
            obj->subB->u.bro.offMap = 0;
            obj->subB->stoppedByTiles = 1;
            obj->subB->followsFloor = 1;
            pair_turn_and_sample(obj, 0);
        }
        {
            struct FieldObj *subB = obj->subB;
            obj->subA->hasShadow = 1;
            subB->hasShadow = 1;
        }
        obj->iconsForce = 0;
    }
    else
    {
        update_sub_bounds(obj);
    }
}

/* Checks whether each bro's ground point (A always, B while together is set) lies inside the
   map, in pixels (8.8 position minus height). Off the map sets the sub's offMap; on the map
   clears it and sets followsFloor unless the pair's flagFB bit 2 is set. B's height uses A's
   pending offset (unk18). */
void update_sub_bounds(struct Room *obj)
{
    struct FieldObj *sub;
    s32 pixelX;
    s32 pixelY;

    sub = obj->subA;
    pixelX = sub->posX / 0x100;
    pixelY = (sub->posY - sub->posZ - sub->zOffset) / 0x100;
    if (pixelX < 0 || pixelY < 0 || pixelX >= obj->mapWidth || pixelY >= obj->mapHeight)
    {
        obj->subA->u.bro.offMap = 1;
    }
    else
    {
        sub->followsFloor = (((u32)ROOM_BYTE(obj, 0xFB) << 29) >> 31) ^ 1;
        obj->subA->u.bro.offMap = 0;
    }
    if (obj->together)
    {
        sub = obj->subB;
        pixelX = sub->posX / 0x100;
        pixelY = (sub->posY - sub->posZ - obj->subA->zOffset) / 0x100;
        if (pixelX < 0 || pixelY < 0 || pixelX >= obj->mapWidth || pixelY >= obj->mapHeight)
        {
            obj->subB->u.bro.offMap = 1;
        }
        else
        {
            sub->followsFloor = (((u32)ROOM_BYTE(obj, 0xFB) << 29) >> 31) ^ 1;
            obj->subB->u.bro.offMap = 0;
        }
    }
}

static inline u32 test_flag_level(void)
{
    u32 level;
    if (test_flag(gSaveData->roomFlags, 0, 0x205) == 0)
    {
        if (test_flag(gSaveData->roomFlags, 0, 0x204) == 0)
        {
            level = test_flag(gSaveData->roomFlags, 0, 0x203) != 0;
        }
        else
        {
            level = 2;
        }
    }
    else
    {
        level = 3;
    }
    return level;
}

/* Reads the level set by story flags 0x203-0x205 (1-3, 0 if none). For a level, when the entry at
 * gModelCtx->palSlots[0] is kind 1 (and palSlots[1] kind 2) with sub-value 0, sets colour 1 of OBJ palette 0
 * (palette 1) in the palette shadow from gRomLevelTable[link mode * 3 + level - 1] and marks that
 * OBJ palette for upload (bit 0 / bit 1 of the first halfword of gSys). The link mode is bits 1-2
 * of gSys + 0x888. */
void apply_test_level(struct Room *obj)
{
    s32 index;
    u16 entry;
    struct ObjListHead *ctx;

    index = test_flag_level();
    if (index > 0)
    {
        index--;
        ctx = gModelCtx;
        entry = ctx->palSlots[0];
        if ((entry & 0x1FF) == 1 && ((entry >> 9) & 0xF) == 0)
        {
            gObjPalette0Color1Shadow = gRomLevelTable[(gSys.gbPlayer * 3) + index];
            gSys.objPalDirty = 1 | gSys.objPalDirty;
        }
        entry = ctx->palSlots[1];
        if ((entry & 0x1FF) == 2 && ((entry >> 9) & 0xF) == 0)
        {
            gObjPalette1Color1Shadow = gRomLevelTable[(gSys.gbPlayer * 3) + index];
            gSys.objPalDirty = 2 | gSys.objPalDirty;
        }
    }
}
