/* Brother follow motion: room contacts, the follower step, facing and anchors, sub-object
 * states, pair ring movement and the test-level check. */

#include "global.h"
#include "struct/vec.h"
#include "struct/script.h"
#include "struct/room.h"
#include "struct/obj_list_head.h"
#include "struct/sys.h"
#include "field/obj_flags.h"
#include "hero/hero_follow.h"
#include "field/obj_boxes.h"
#include "field/obj_child_forward.h"
#include "struct/stack_arg.h"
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
#include "struct/sprite.h"
#include "struct/field_obj.h"
#include "struct/bro_button.h"
#include "struct/map_tile.h"

struct FieldMap;
#include "struct/field_obj_class.h"

extern const u8 gDirSideMasks[];

#define CT_NO_CONTACT -1

/* Looks for what a bro touches this frame: the first enemy (or its body), else the first character or sign,
 * else the first block. Something he can talk to or look at gives his button that action while he faces it. */
void bro_update_contacts(struct Room *room, struct FieldObj *bro, u8 skipEntities)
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

    if (bro != NULL && bro->u.bro.contactIndex == CT_NO_CONTACT && bro->active && !bro->disabled &&
        bro->interacts)
    {
        bro->boxX = bro->posX - (bro->boxWidth >> 1);
        bro->boxY = bro->posY + bro->boxOfsY;
        bro->boxZ = (bro->zOffset > 0 || (bro->zOffset < 0 && bro->prev.zOffset < 0))
                        ? bro->posZ + bro->zOffset
                        : bro->posZ;

        if (!room->together && bro->stoppedByBros)
            bro_touches_obj(bro, room->entries[bro->index ^ 1]);

        if (bro->stoppedByObjs && !bro->u.bro.underground)
        {
            // list C: an entity, or its partner
            if (bro->u.bro.contactIndex == CT_NO_CONTACT && room->enemyStart != 0)
            {
                slot = &room->entries[room->enemyStart];
                for (left = room->enemyCount; left != 0; left--, slot++)
                {
                    entity = *slot;
                    if (bro_touches_obj(bro, entity))
                    {
                        bro->u.bro.contactChild = 0;
                        break;
                    }
                    partner = entity->u.enemy.body;
                    if (partner != NULL && partner->active && bro_touches_obj(bro, partner))
                    {
                        bro->u.bro.contactChild = 1;
                        break;
                    }
                }
            }

            if (skipEntities == 0 && bro->u.bro.contactIndex == CT_NO_CONTACT)
            {
                // the entity list: from list P on, or only list A
                if ((!room->together || bro->u.bro.leads || room->pairMove == PAIR_MOVE_UNDERGROUND ||
                     room->pairMove == PAIR_MOVE_SYNC) &&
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
                        if (bro_touches_obj(bro, *slot) && !bro->u.bro.joined)
                        {
                            touched = room->entries[bro->u.bro.contactIndex];
                            if ((touched->type == 1 && bro->u.bro.meetsChars) ||
                                (touched->type == 2 && bro->u.bro.meetsBoards))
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
                                        broY - bro->boxDepth < touchedY &&
                                        broY + touched->boxDepth > touchedY)
                                    {
                                        against = 1;
                                    }
                                    else
                                    {
                                        // touched on the side he faces: does he overlap it along that side?
                                        if (gDirSideMasks[bro->heading >> 5] & (sides = bro->u.bro.sides))
                                        {
                                            switch (sides)
                                            {
                                            case 1:
                                            case 4:
                                                if (broX + (bro->boxWidth >> 1) >
                                                        touchedX - (touched->boxWidth >> 1) &&
                                                    broX - (bro->boxWidth >> 1) <
                                                        touchedX + (touched->boxWidth >> 1))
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
                        if (bro_touches_obj(bro, *dSlot))
                            break;
                    }
                }
            }
        }
    }
    if (!room->changingPlaces && room->phase != ROOM_IDLE && room->phase <= ROOM_PLAY &&
        (room->together || bro->u.bro.leads))
    {
        state = bro->u.bro.contactKind;
        if (state == 2)
        {
            bro_set_action_set(bro, 1);
            bro_update_button(room, bro, bro->u.bro.leads ? 0 : room->together, 0);
        }
        else if (bro->u.bro.leads && state == 3)
        {
            bro_set_action_set(bro, 2);
            bro_update_button(room, bro, bro->u.bro.leads ? 0 : room->together, 0);
        }
        else
        {
            if (bro->u.bro.prevContactKind == bro->u.bro.contactKind)
                return;
            bro_restore_action_set(bro);
            bro_update_button(room, bro, bro->u.bro.leads ? 0 : room->together, 0);
        }
        return;
    }
    bro_restore_action_set(bro);
}

extern u8 gAngleDirTable[];

/* The one in front cannot walk further away than followDistance; he pulls the other along only by the trail.
 * Mini Mario and the buried Luigi part from the other when they push for 10 frames at a passage only they
 * fit through. Always returns 0. */
u32 bros_limit_distance(struct Room *obj)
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
    struct BroButtonState *frame;
    s32 count;
    u32 ok;
    u32 cleared;
    result = 0;
    if (obj->together)
    {
        if ((obj->front->posX != obj->front->prev.posX) || (obj->front->posY != obj->front->prev.posY))
        {
            dx = obj->front->posX - obj->back->posX;
            dy = obj->front->posY - obj->back->posY;
            flags = ((u8 *)obj) + 0x20A;
            held = *flags;
            wasHeld = (held >> 2) & 1;
            cleared = ~4;

            cleared &= held;
            *flags = cleared;
            do
            {
                limit = &obj->followDistance;
            } while (0);
            if (dx > (*limit))
            {
                obj->front->posX = obj->back->posX + (*limit);
                *flags |= 4;
            }
            if (dx < (-(*limit)))
            {
                obj->front->posX = obj->back->posX - (*limit);
                *flags |= 4;
            }
            if (dy > (*limit))
            {
                obj->front->posY = obj->back->posY + (*limit);
                *flags |= 4;
            }
            if (dy < (-(*limit)))
            {
                obj->front->posY = obj->back->posY - (*limit);
                *flags |= 4;
            }
            if ((*flags) & 4)
            {
                bros_line_up(obj, 0);
                if ((obj->front->posX == obj->front->prev.posX) &&
                    (obj->front->posY == obj->front->prev.posY))
                {
                    if ((((obj->front->posZ == obj->front->prev.posZ) && (obj->front->zOffset == 0)) &&
                         (obj->back->zOffset == 0)) &&
                        ((obj->back->posZ + 0x1000) >= obj->front->posZ))
                    {
                        count = obj->pushFrames + 1;
                        obj->pushFrames = count;
                        ok = 0;
                        if ((((obj->pairMove == PAIR_MOVE_MINI) ||
                              (obj->pairMove == PAIR_MOVE_UNDERGROUND)) &&
                             (((s8)count) == 10)) &&
                            front_bro_at_passage(obj, obj->pairMove != PAIR_MOVE_MINI))
                        {
                            ok = 1;
                        }
                        if (ok)
                        {
                            struct FieldObj *sub;

                            bros_part(obj, 0, 1, 1);
                            sub = obj->back;
                            sub->walkSpeed = obj->walkSpeed;
                            sub->moveSpeed = obj->walkSpeed;
                            obj->back->sprite->animSpeed = obj->back->animSpeed = obj->animSpeed;
                            obj->back->speedX = obj->back->speedY = 0;
                            lead = obj->front;
                            partner = obj->back;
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
                    obj->back->posX = obj->back->prev.posX;
                    obj->back->posY = obj->back->prev.posY;
                    bros_line_up(obj, 0);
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
            frame = obj->back->u.bro.button;
            if (frame->savedPosB[1] != -1)
            {
                frame->listPos[1] = frame->savedPosB[1];
                obj->back->u.bro.button->savedPosB[1] = -1;
            }
        }
    }
    return result;
}

/* Sends the bro in front off in direction dir (256 steps, 8 used) at his moveSpeed, halved for each step of
 * slowdown and rounded up to quarter pixels. */
void front_bro_set_heading(struct Room *obj, u8 dir)
{
    s16 *vec;
    s32 dx;
    s32 dy;
    u32 slowShift;

    obj->front->heading = dir;
    vec = &gDirVectors[((dir >> 5) & 7) << 1];
    dx = (obj->front->moveSpeed * vec[0]) / 0x100;
    slowShift = obj->front->u.bro.slowdown;
    dx >>= slowShift;
    dy = (obj->front->moveSpeed * vec[1]) / 0x100;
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
    obj->front->speedX = dx;
    obj->front->speedY = dy;
}

/* Steers the bro in front with the d-pad. A swimming one goes on drifting for a while without it. */
void front_bro_steer(struct Room *obj, struct KeyRecord *keys)
{
    struct FieldObj *lead;
    u32 zero;
    u32 dpad;
    s32 dir;
    u16 old;
    s32 offX;

    if (obj->entering)
        return;
    lead = obj->front;
    if (lead->moveMode != 0)
        return;
    /* zero: busy, which is clear inside this block */
    if (obj->phase == ROOM_PLAY && (zero = FIELD_OBJ_BYTE(lead, 0x351) & 0x40) == 0 && keys != NULL)
    {
        dpad = (keys->held & DPAD_ANY) >> 4;
        dir = gDpadHeadingTable[dpad];
        if (dir != 0xFF)
        {
            front_bro_set_heading(obj, dir);
            return;
        }
        if (lead->action == BRO_SWIM)
        {
            lead->speedX = lead->u.bro.prevSpeedX;
            obj->front->speedY = obj->front->u.bro.prevSpeedY;
            old = obj->front->speedX;
            offX = obj->front->speedX;
            if (offX > 0)
            {
                obj->front->speedX = old - 8;
                if (obj->front->speedX < 0)
                    obj->front->speedX = zero;
            }
            else if (offX < 0)
            {
                obj->front->speedX = old + 8;
                if (obj->front->speedX > 0)
                    obj->front->speedX = zero;
            }
            old = obj->front->speedY;
            dir = obj->front->speedY;
            if (dir > 0)
            {
                obj->front->speedY = old - 8;
                if (obj->front->speedY < 0)
                    obj->front->speedY = 0;
            }
            else if (dir < 0)
            {
                obj->front->speedY = old + 8;
                if (obj->front->speedY > 0)
                    obj->front->speedY = 0;
            }
            obj->front->moveSpeed -= 8;
            if (obj->front->moveSpeed < 0)
                obj->front->moveSpeed = 0;
            obj->back->moveSpeed = obj->front->moveSpeed;
        }
        else
        {
            lead->speedX = zero;
            obj->front->speedY = zero;
        }
        return;
    }
    obj->front->speedX = 0;
    obj->front->speedY = 0;
}

/* Takes the bro behind to the next spot of the trail (Room.queue) and turns him the way he goes. */
void back_bro_follow_trail(struct Room *obj)
{
    struct FieldObj *moving;
    struct FieldObj *partner;
    u32 dir;
    u32 index;
    s32 dy;

    if (!obj->backLeads)
    {
        moving = obj->back;
        partner = obj->front;
        dir = 0;
    }
    else
    {
        partner = obj->back;
        moving = obj->front;
        dir = 4;
    }
    if (moving->moveMode)
        return;
    if (!moving->u.bro.busy && obj->together && (partner->u.bro.queueing || obj->catchUp))
    {
        index = moving->u.bro.queuePos;
        moving->u.bro.queuePos = index + (moving->moveSpeed >> moving->u.bro.slowdown) / 0x40;
        moving->speedX = obj->queue[moving->u.bro.queuePos].x - moving->posX;
        dy = obj->queue[moving->u.bro.queuePos].y - moving->posY;
        moving->speedY = dy;
        if (moving->speedX != 0 || moving->speedY != 0)
        {
            dir += gAngleDirTable[arc_tan2(-dy, moving->speedX) >> 12];
            dir &= 7;
            moving->heading = dir << 5;
            if (moving->state > 2)
                moving->dir = dir;
        }
    }
    else
    {
        bros_stop(obj, 0, 1);
    }
}

/* Slides the button icons off the screen while the bros' buttons and left and right do nothing, and back;
 * iconsForce 1 and 2 show or hide them anyway. */
void room_slide_buttons(struct Room *obj)
{
    if (obj->iconsForce == 2 ||
        (obj->iconsForce == 0 && (gSys.keyMask & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT)) == 0))
    {
        if (obj->iconsY > -0x38)
            obj->iconsY -= 8;
    }
    else if (obj->iconsForce == 1 ||
             (obj->iconsForce == 0 && (gSys.keyMask & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT)) != 0))
    {
        if (obj->iconsY < 0)
            obj->iconsY += 8;
    }
}

/* For the scripts: puts the button of bro `idx` on action `count` and loads its icon. Lists without the spin
 * and high jump are one shorter. */
void bro_select_button(struct Room *obj, u32 idx, s32 count)
{
    struct FieldObj *part = obj->entries[idx];
    struct BroButtonState *frame = part->u.bro.button;
    const u8 *tileStart;
    u32 kind;
    struct UnpackJob *tiles;

    if (part->u.bro.leads)
    {
        if (count > 0)
            count--;
    }
    else if (!obj->together && count > 0)
        count--;
    else if (frame->actionSet == ACTIONS_BARREL_RIDE)
        count--;
    frame->listPos[!part->u.bro.leads] = count;
    tiles = obj->gfx->tiles[4];
    tileStart = gButtonIconTiles;
    kind = part->u.bro.button->action;
    /* 0x20 bytes per 4bpp tile */
    dma_copy_or_queue(tiles->dst + (tileStart[kind] << 5), (void *)(0x06010DC0 + (part->index << 10)),
                      gButtonIconSizes[kind] << 5, 0x20, 0);
}

/* Stops the one in front and the one behind; the latter turns to the other one. */
void bros_stop(struct Room *obj, u8 stopLead, u8 stopFollower)
{
    struct FieldObj *follower = obj->back;
    struct FieldObj *lead = obj->front;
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
                angle = arc_tan2(-dy, dx);
                /* the angle's top 4 bits (16 sectors) map to a direction 0-7 */
                dir = gAngleDirTable[(angle << 16) >> 28];
                follower->heading = (dir & 7) << 5;
                if (follower->state > 2)
                    follower->dir = dir;
            }
        }
    }
}

/* Does what the bro's button shows, for a bro on his own. */
void bro_press_button(struct Room *obj, struct FieldObj *sub)
{
    u32 sfxId;

    switch (sub->u.bro.button->action)
    {
    case BUTTON_JUMP:
        if ((obj->pairMove == PAIR_MOVE_NONE || obj->pairMove == PAIR_MOVE_MINI) && obj->underwater)
        {
            sub->animSpeed = sub->sprite->animSpeed = obj->animSpeed;
            bro_swim_up(sub);
        }
        else
        {
            sub->animSpeed = sub->sprite->animSpeed = obj->animSpeed;
            obj_jump_at_speed(sub, sub->defaultJumpSpeed, sub->defaultGravity, -1);
            sub->action = ACTION_RISE;
            if (sub->index == 0)
                sfxId = sub->u.bro.mini ? 0x2F : 0x2B;
            else
                sfxId = 0x2B;
            play_sound(sfxId, -1);
        }
        break;
    case BUTTON_HAMMER:
        sub->animSpeed = sub->sprite->animSpeed = obj->animSpeed;
        bro_swing_hammer(sub, obj->underwater != 0);
        break;
    case BUTTON_HAND:
        sub->animSpeed = sub->sprite->animSpeed = obj->animSpeed;
        bro_charge_hand(sub);
        break;
    case BUTTON_DIG_OUT:
        sub->animSpeed = sub->sprite->animSpeed = obj->animSpeed;
        if (sub->u.bro.blockIndex != -1 && obj->entries[sub->u.bro.blockIndex]->type == FIELD_OBJ_BARREL)
            bro_enter_barrel(obj, sub);
        else
            bro_dig_out(obj, sub);
        break;
    case BUTTON_BREAK_BARREL:
        sub->animSpeed = sub->sprite->animSpeed = obj->animSpeed;
        bro_break_barrel(obj, sub);
        break;
    case BUTTON_NONE:
        play_buzzer(obj);
        break;
    }
}

extern const struct CountRecord gHandChargeSteps[];

/* One frame of what a bro does on his own (BRO_HAMMER_SWING and on). */
void bro_step_action(struct Room *obj, struct FieldObj *sub)
{
    switch (sub->action)
    {
    case BRO_SPIT_ALL:
    {
        struct FieldObj *partner;

        if (--sub->u.bro.counter != 0)
            break;
        sub->u.bro.button->actionSet = sub->u.bro.partner->u.bro.button->actionSet = ACTIONS_NORMAL;
        sub->action = sub->u.bro.partner->action = ACTION_STAND;
        partner = sub->u.bro.partner;
        partner->moveSpeed = obj->walkSpeed;
        partner->walkSpeed = sub->moveSpeed = obj->walkSpeed;
        sub->walkSpeed = obj->walkSpeed;
        sub->u.bro.partner->u.bro.joined = 0;
        sub->u.bro.joined = 0;
        sub->u.bro.partner->u.bro.busy = 0;
        sub->u.bro.busy = 0;
        obj->pairMove = PAIR_MOVE_NONE;
        obj->inAction = 0;
        obj->maySwitch = 1;
        sub->state = 3;
        bro_set_sprite(sub, 0x1001);
        shot_end(obj->shots[0]);
        bros_line_up(obj, 0);
        break;
    }
    case BRO_HAMMER_SWING:
    {
        u8 contact;
        struct FieldObj *entry;
        u32 record;
        struct Sprite *sprite;

        contact = 0;
        if (!sub->u.bro.hasStruck)
            contact = bro_tool_hits_obj(sub, 0, obj->entries, obj->entryCount);
        if (sub->u.bro.hasStruck || contact != 0 || bro_tool_hits_tile(sub, 0) != 0)
        {
            if (sub->u.bro.mini)
            {
                if (sub->u.bro.hasStruck)
                {
                    if (sub->sprite->frame == 4)
                        sub->action = BRO_HAMMER_HIT_LOW;
                }
                else if (contact != 0)
                {
                    entry = obj->entries[sub->u.bro.contactIndex];
                    if (entry->type == 4 ||
                        (entry->type == 5 && hammer_level(obj) > (entry->defWord1.word & 3)))
                    {
                        sub->u.bro.hasStruck = 1;
                        if (entry->type == 5)
                        {
                            serial_schedule(0, 0xF, 0);
                            play_sound(0x46, -1);
                        }
                    }
                    else
                        sub->action = (sub->sprite->frame == 3) ? BRO_HAMMER_HIT_HIGH : BRO_HAMMER_HIT_LOW;
                }
                else
                    sub->action = (sub->sprite->frame == 3) ? BRO_HAMMER_STOP_HIGH : BRO_HAMMER_STOP_LOW;
            }
            else if (sub->u.bro.hasStruck)
            {
                if (sub->sprite->frame == 4)
                    sub->action = BRO_HAMMER_HIT_LOW;
            }
            else if (contact != 0)
            {
                entry = obj->entries[sub->u.bro.contactIndex];
                if (entry->type == 4 || (entry->type == 5 && hammer_level(obj) > (entry->defWord1.word & 3)))
                {
                    sub->u.bro.hasStruck = 1;
                    if (entry->type == 5)
                    {
                        serial_schedule(0, 0xF, 0);
                        play_sound(0x46, -1);
                    }
                }
                else
                    sub->action = (sub->sprite->frame == 3) ? BRO_HAMMER_HIT_HIGH : BRO_HAMMER_HIT_LOW;
            }
            else
                sub->action = (sub->sprite->frame == 3) ? BRO_HAMMER_STOP_HIGH : BRO_HAMMER_STOP_LOW;
        }
        if (sub->sprite->flags.bits.animDone)
            sub->action = BRO_HAMMER_STOP_LOW;
        if (sub->action == BRO_HAMMER_SWING)
            break;
        sprite = sub->sprite;
        record = sprite->anim;
        if (sub->u.bro.mini)
        {
            if (sprite->frame == 3)
                record += 10;
            else
                record += 5;
        }
        else if (sprite->frame == 3)
            record += 10;
        else
            record += 5;
        sprite_set_anim(sub->sprite, record, 0, NULL, 0);
        sub->u.bro.counter = 20;
        break;
    }
    case BRO_HAMMER_STOP_HIGH:
    case BRO_HAMMER_STOP_LOW:
    case BRO_HAMMER_HIT_HIGH:
    case BRO_HAMMER_HIT_LOW:
        if (sub->action > BRO_HAMMER_STOP_LOW)
            sub->action -= 2;
        if (sub->u.bro.counter != 0 && --sub->u.bro.counter == 0)
        {
            bro_end_hammer(sub);
            sub->u.bro.partner->u.bro.busy = 0;
        }
        break;
    case BRO_HAND_CHARGE:
        if (sub->u.bro.counter <= 0x3B)
        {
            const struct CountRecord *rec;
            u32 i;

            sub->u.bro.counter++;
            for (rec = gHandChargeSteps, i = 0; i < 4; i++, rec++)
            {
                if (rec->count == sub->u.bro.counter)
                {
                    sprite_set_anim(sub->u.bro.attached, rec->record, 0, NULL, 0);
                    if (sub->u.bro.counter == 0x3B)
                    {
                        sound_stop_song(sub->index == 0 ? 0x157 : 0x87);
                        play_sound(sub->index == 0 ? 0x158 : 0x156, -1);
                    }
                }
            }
        }
        obj_step_jump(sub);
        bro_settle_on_floor(sub, obj->entries, 0, 0);
        if ((obj->keys->held & sub->u.bro.button->key) && sub->jumpFrame == -1)
            break;
        if (sub->jumpFrame != -1 || sub->u.bro.counter <= 0x3B)
        {
            bro_end_hand(sub);
            sub->u.bro.partner->u.bro.busy = 0;
            break;
        }
        sound_stop_song(sub->index == 0 ? 0x158 : 0x156);
        sub->action = BRO_HAND_THROW;
        OBJ_CALL(sub, syncFacing, 1);
        sub->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        play_sound(sub->index == 0 ? 0x9C : 0x9A, -1);
        break;
    case BRO_HAND_THROW:
        if (!sub->sprite->flags.bits.animDone)
            break;
        if (bro_tool_hits_obj(sub, 1, obj->entries, obj->entryCount) || bro_tool_hits_tile(sub, 1))
            sub->u.bro.counter = 5;
        else
            sub->u.bro.counter = 0x28;
        sub->state = 0;
        sub->action = BRO_HAND_FLAME;
        sprite_set_anim(sub->u.bro.attached, 5, 0, NULL, 0);
        sub->u.bro.attached->flags.bits.mode = ANIM_HOLD_LAST;
        break;
    case BRO_HAND_FLAME:
        if (sub->u.bro.attached->anim == 5 && sub->u.bro.attached->flags.bits.animDone)
            sprite_set_anim(sub->u.bro.attached, 6, 0, NULL, 0);
        if (sub->u.bro.counter != 0 && --sub->u.bro.counter == 0)
        {
            bro_end_hand(sub);
            sub->u.bro.partner->u.bro.busy = 0;
        }
        break;
    case BRO_DIG_OUT:
        if (!sub->sprite->flags.bits.animDone)
            break;
        sub->state = 2;
        sub->dir = 5;
        obj_jump_to_height(sub, 0xC, 0x75 >> obj->underwater, -1);
        bro_set_sprite(sub, 0x1002);
        sub->airborne = 0;
        sub->u.bro.counter = 0;
        sub->action = BRO_DIG_OUT_JUMP;
        break;
    case BRO_DIG_OUT_JUMP:
    {
        struct FieldObj *partner;

        sub->u.bro.counter++;
        if (sub->u.bro.counter & ((2 << obj->underwater) >> obj->fastMoves))
            sub->dir++;
        obj_step_jump(sub);
        if (obj->fastMoves)
            obj_step_jump(sub);
        bro_settle_on_floor(sub, obj->entries, 0, 0);
        if (sub->jumpFrame != -1)
            break;
        bros_stop(obj, 1, 1);
        sub->state = 3;
        obj->inAction = 0;
        obj->maySwitch = 1;
        obj->pairMove = PAIR_MOVE_NONE;
        sub->u.bro.button->actionSet = ACTIONS_NORMAL;
        sub->action = ACTION_STAND;
        sub->u.bro.busy = 0;
        sub->walkSpeed = sub->moveSpeed = obj->walkSpeed;
        if ((u8)(sub->u.bro.partner->u.bro.button->actionSet - 1) <= 1)
            sub->u.bro.partner->u.bro.button->nextActionSet = ACTIONS_NORMAL;
        else
            sub->u.bro.partner->u.bro.button->actionSet = ACTIONS_NORMAL;
        sub->u.bro.partner->u.bro.busy = 0;
        if (obj->together)
            sub->u.bro.partner->action = ACTION_STAND;
        partner = sub->u.bro.partner;
        partner->moveSpeed = obj->walkSpeed;
        partner->walkSpeed = obj->walkSpeed;
        if (sub->u.bro.partner->jumpFrame != -1)
            sub->u.bro.partner->savedMoveSpeed = obj->walkSpeed;
        if (obj->together)
            bros_line_up(obj, 0);
        sub->dir = sub->heading >> 5;
        obj->resumesPairMove = 0;
        sub->u.bro.button->listPos[0] = sub->u.bro.button->savedPos[0];
        sub->u.bro.button->savedPos[0] = -1;
        bro_update_button(obj, sub, 0, 0);
        if (!obj->together && !sub->u.bro.leads)
        {
            sub->u.bro.button->savedPosB[0] = sub->u.bro.button->listPos[0];
            sub->u.bro.button->listPos[0] = 0;
            bro_update_button(obj, sub, 0, 0);
        }
        break;
    }
    case BRO_BARREL_ENTER:
        if (--sub->u.bro.counter != 0)
            break;
        bro_set_sprite(sub, 0x1046);
        obj_jump_to_height(sub, 0x10, 0x64, obj->walkSpeed);
        sub->action = BRO_BARREL_ENTER_JUMP;
        break;
    case BRO_BARREL_ENTER_JUMP:
        obj_step_jump(sub);
        bro_settle_on_floor(sub, obj->entries, 0, 0);
        if (sub->jumpFrame != -1)
            break;
        sub->action = ACTION_STAND;
        sub->u.bro.busy = 0;
        sub->walkSpeed = sub->moveSpeed = 0x100 >> obj->underwater;
        sub->u.bro.partner->action = ACTION_STAND;
        sub->u.bro.partner->u.bro.busy = 0;
        obj->inAction = 0;
        if (!obj->together)
            break;
        sub->u.bro.partner->walkSpeed = sub->u.bro.partner->moveSpeed = 0x100 >> obj->underwater;
        bros_line_up(obj, 0);
        break;
    case BRO_BARREL_BREAK:
        obj_step_jump(sub);
        if (obj->fastMoves)
            obj_step_jump(sub);
        bro_settle_on_floor(sub, obj->entries, 0, 0);
        if (obj->together && sub->u.bro.leads)
        {
            s32 dx = sub->posX - sub->u.bro.partner->posX;
            s32 dy = sub->posY - sub->u.bro.partner->posY;

            if (SQRT(dx * dx + dy * dy) > 0x1000)
                obj->forceQueue = 1;
        }
        if (sub->jumpFrame == -1)
        {
            OBJ_CALL(sub, syncFacing, 1);
            if (sub->u.bro.partner->jumpFrame == -1)
            {
                bro_end_barrel(obj, sub);
                obj->resumesPairMove = 0;
            }
        }
        break;
    }
}

/* The bro is out of his barrel: both walk normally again. */
void bro_end_barrel(struct Room *obj, struct FieldObj *sub)
{
    u16 baseSpeed;

    unlink_d54(sub->u.bro.attached);
    obj->inAction = 0; /* inAction */
    obj->maySwitch = 1;
    obj->pairMove = PAIR_MOVE_NONE;
    sub->u.bro.onlyMeetsBoards = 0;
    sub->u.bro.button->actionSet = ACTIONS_NORMAL;
    sub->action = ACTION_STAND;
    sub->u.bro.busy = 0;
    /* partner in action 1 or 2: clear its sub-step, else its action */
    if ((u8)(sub->u.bro.partner->u.bro.button->actionSet - 1) <= 1)
        sub->u.bro.partner->u.bro.button->nextActionSet = ACTIONS_NORMAL;
    else
        sub->u.bro.partner->u.bro.button->actionSet = ACTIONS_NORMAL;
    sub->u.bro.inBarrel = 0;
    baseSpeed = obj->walkSpeed;
    sub->moveSpeed = baseSpeed;
    sub->walkSpeed = baseSpeed;
    sub->u.bro.button->listPos[0] = sub->u.bro.button->savedPos[0];
    sub->u.bro.button->savedPos[0] = -1;
    bro_update_button(obj, sub, 0, 0);
    if (!obj->together && !sub->u.bro.leads)
    {
        sub->u.bro.button->savedPosB[0] = sub->u.bro.button->listPos[0];
        sub->u.bro.button->listPos[0] = 0;
        bro_update_button(obj, sub, 0, 0);
    }
    sub->u.bro.partner->u.bro.busy = 0;
    if (obj->together)
    {
        struct FieldObj *partner;

        sub->u.bro.partner->action = ACTION_STAND;
        bro_update_button(obj, sub->u.bro.partner, sub->u.bro.leads, 0);
        partner = sub->u.bro.partner;
        partner->moveSpeed = obj->walkSpeed;
        partner->walkSpeed = obj->walkSpeed;
        bros_line_up(obj, 0);
    }
}

/* Reads the button of the bro in front; he has to stand, walk or swim for it. */
void front_bro_check_button(struct Room *obj, u32 animFlag)
{
    struct FieldObj *lead;

    if (!obj->entering && !obj->inTransition)
    {
        lead = obj->front;
        if (!lead->moveHeld && animFlag != 0 && obj->back->action <= BRO_SWIM)
        {
            if ((obj->underwater && lead->u.bro.button->action == BUTTON_JUMP && lead->action <= BRO_SWIM) ||
                obj->front->action <= ACTION_WALK)
            {
                if ((room_test_keys(obj, 0) << 24) != 0)
                {
                    lead = obj->front;
                    if (!lead->u.bro.button->blocked)
                    {
                        bro_press_button(obj, lead);
                    }
                    else
                    {
                        play_buzzer(obj);
                    }
                }
            }
        }
    }
    bro_update_button(obj, obj->front, 0, animFlag);
}

/* FieldObj.action of a bro in the pair */
#define SUB_MODE_FOLLOW 0xD /* moves along with the pair's entries (bros_start_tool_technique) */

/* Room.underwater read as a bit of a word */
struct RoomUnderwater
{
    u8 filler0[0xFB];
    u32 unkFB_0 : 2;
    u32 underwater : 1;
};

/* Steps the state slots and the animation of A (bit 0) and/or B (bit 1). */
static inline void pair_shift_advance(struct Room *obj, u32 which)
{
    if ((which & 1) != 0)
    {
        bro_restore_action_set(obj->front);
        bro_update_button(obj, obj->front, 0, 0);
    }
    if ((which & 2) != 0)
    {
        bro_restore_action_set(obj->back);
        bro_update_button(obj, obj->back, obj->together, 0);
    }
}

/* The same for the bro behind. While they walk together his jump, hammer and hand start a technique if one
 * is chosen. */
void back_bro_check_button(struct Room *obj, u32 active)
{
    struct BroButtonState *frames;
    u32 spriteId;

    if (!obj->entering && !obj->inTransition && !obj->back->moveHeld && active != 0 &&
        ((obj->underwater && obj->back->u.bro.button->action == BUTTON_JUMP &&
          obj->back->action <= BRO_SWIM) ||
         obj->back->action <= ACTION_WALK) &&
        room_test_keys(obj, 1))
    {
        if (!obj->together)
        {
            if ((gSys.keyMask & 8) && obj->back->active && !obj->back->u.bro.button->blocked)
                bro_press_button(obj, obj->back);
            else
                play_buzzer(obj);
        }
        else
        {
            frames = obj->back->u.bro.button;
            if (frames->blocked || frames->action == BUTTON_JUMP)
            {
                if ((obj->pairMove == PAIR_MOVE_NONE || obj->pairMove == PAIR_MOVE_MINI ||
                     obj->pairMove == PAIR_MOVE_UNDERGROUND || obj->pairMove == PAIR_MOVE_BARREL) &&
                    obj->underwater)
                {
                    obj->back->animSpeed = obj->back->sprite->animSpeed = obj->animSpeed;
                    bro_swim_up(obj->back);
                }
                else
                {
                    obj->back->animSpeed = obj->back->sprite->animSpeed = obj->animSpeed;
                    obj_jump_at_speed(obj->back, obj->back->defaultJumpSpeed, obj->back->defaultGravity,
                                      obj->back->moveSpeed);
                    obj->back->action = ACTION_RISE;
                    if (obj->back->index == 0)
                        spriteId = obj->back->u.bro.mini ? 0x2F : 0x2B;
                    else
                        spriteId = 0x2B;
                    play_sound(spriteId, -1);
                }
            }
            else if (obj->front->action == ACTION_STAND || obj->front->action == ACTION_WALK)
            {
                switch (frames->action)
                {
                case BUTTON_JUMP:
                    break;
                case BUTTON_HAMMER:
                    obj->back->animSpeed = obj->back->sprite->animSpeed = obj->animSpeed;
                    if (obj->pairMove == PAIR_MOVE_UNDERGROUND)
                    {
                        bro_swing_hammer(obj->back, obj->underwater != 0);
                        obj->front->u.bro.busy = 1;
                    }
                    else
                        bros_approach(obj);
                    break;
                case BUTTON_HAND:
                    obj->back->animSpeed = obj->back->sprite->animSpeed = obj->animSpeed;
                    if (obj->pairMove == PAIR_MOVE_UNDERGROUND)
                    {
                        bro_charge_hand(obj->back);
                        obj->front->u.bro.busy = 1;
                    }
                    else
                        bros_approach(obj);
                    break;
                case BUTTON_HIGH_JUMP:
                    obj->back->animSpeed = obj->back->sprite->animSpeed = obj->animSpeed;
                    if (obj->pairMove == PAIR_MOVE_WATER)
                        bros_start_spray(obj);
                    else if (obj->pairMove == PAIR_MOVE_MINI)
                        bros_start_mini_jump(obj);
                    else
                        bros_start_high_jump(obj);
                    break;
                case BUTTON_SPIN_JUMP:
                    obj->back->animSpeed = obj->back->sprite->animSpeed = obj->animSpeed;
                    if (obj->pairMove == PAIR_MOVE_UNDERGROUND)
                        bros_start_buried_jump(obj);
                    else
                        bros_start_spin_jump(obj);
                    break;
                case BUTTON_MOUNT_BARREL:
                    obj->back->animSpeed = obj->back->sprite->animSpeed = obj->animSpeed;
                    bros_start_barrel_mount(obj);
                    break;
                }
            }
        }
    }
    bro_update_button(obj, obj->back, obj->together, obj->together ? active : 0);
    if (!obj->together && room_test_keys(obj, 3))
        play_buzzer(obj);
}

/* The one behind walks up to the other for a technique with hammer or hand. (The speeds are worked out and
 * not used.) */
void bros_approach(struct Room *obj)
{
    u8 angle;
    s32 speed;
    s32 vx;
    s32 vy;

    if (!obj->noCombos && obj->back->u.bro.button->action == BUTTON_HAMMER)
    {
        /* A's eight-way direction, turned around, as a 256-step angle */
        angle = (obj->front->dir ^ 4) << 5;
        obj->returnX = obj->back->posX / 256;
        obj->returnY = obj->back->posY / 256;
        speed = obj->followDistance;
        vx = gSineTable[angle] * speed;
        if (vx < 0)
            vx = -vx;
        vy = gCosineTable[angle] * speed;
        if (vy < 0)
            vy = -vy;
    }
    obj->inAction = 1;
    obj->backApproaches = 1;
    obj->back->u.bro.joined = obj->front->u.bro.joined = 1;
    obj->back->action = obj->front->action = SUB_MODE_FOLLOW;
}

/* Once the one behind is there, starts the technique for his hammer or hand: which one depends on who he is,
 * on what they are doing and on the techniques they have learnt. */
void bros_start_tool_technique(struct Room *obj)
{
    struct FieldObj *follower;

    if (obj->back->action == SUB_MODE_FOLLOW)
    {
        obj_step_move(obj->back, obj->entries);
        if (!obj_move_running(obj->back))
            obj->backApproaches = 0;
        obj_check_move_end(obj->back);
        bro_settle_on_floor(obj->back, obj->entries, 0, 0);
        follower = obj->back;
        if (follower->posZ + follower->zOffset != obj->front->posZ + obj->front->zOffset)
            follower->zOffset = obj->front->posZ + obj->front->zOffset - follower->posZ;
    }
    if (obj->backApproaches)
        return;
    switch (obj->back->u.bro.button->action)
    {
    case BUTTON_HAMMER:
        if (obj->pairMove == PAIR_MOVE_NONE || obj->pairMove == PAIR_MOVE_MINI)
        {
            if (obj->back->index == 0)
            {
                if (test_flag(gSaveData->roomFlags, NULL, 0x206))
                {
                    bros_start_bury(obj);
                    break;
                }
            }
            else if (test_flag(gSaveData->roomFlags, NULL, 0x207))
            {
                bros_start_resize(obj);
                break;
            }
            bros_start_squash(obj);
        }
        else if (obj->pairMove == PAIR_MOVE_WATER)
            bros_start_spit(obj);
        else if (obj->pairMove == PAIR_MOVE_BARREL)
            bros_start_barrel_hammer(obj);
        else
            bro_swing_hammer(obj->back, ROOM_UNDERWATER(obj));
        break;
    case BUTTON_HAND:
        if (obj->pairMove == PAIR_MOVE_NONE)
        {
            if (obj->back->index == 0)
            {
                if (test_flag(gSaveData->roomFlags, NULL, 0x20A))
                    bros_start_dash(obj);
                else
                    bros_start_burn(obj);
            }
            else if (test_flag(gSaveData->roomFlags, NULL, 0x20B))
                bros_start_sync(obj);
            else
                bros_start_zap(obj);
        }
        else if (obj->pairMove == PAIR_MOVE_MINI)
            bros_start_hand_no_effect(obj);
        else if (obj->pairMove == PAIR_MOVE_WATER)
            bros_start_spit_out(obj);
        else if (obj->pairMove == PAIR_MOVE_BARREL)
            bros_start_hand_no_effect(obj);
        else
            bro_charge_hand(obj->back);
        break;
    default:
        return;
    }
    obj->front->u.bro.busy = 1;
}

/* Is there no room for the bro where he stands? */
u8 bro_is_stuck(struct Room *obj, struct FieldObj *sub)
{
    struct FieldObj **entry;
    s32 countA;
    s32 countB;
    s32 startB;

    if (bro_hits_tile(sub))
        return 1;
    if (obj->boardStart != 0)
    {
        entry = &obj->entries[obj->boardStart];
        for (countA = obj->boardCount; countA != 0; countA--, entry++)
        {
            if (bro_overlaps_obj(sub, *entry))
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
            if (bro_overlaps_obj(sub, *entry))
                return 1;
        }
    }
    return 0;
}

extern const u16 gButtonSwitchFlags[];
extern const u16 gButtonActionFlags[];
extern const u8 gButtonActionSounds[];

/* Shows the action of the bro's button. With `switchable` his switch button takes the next action he has
 * learnt; the buzzer sounds if there is no other. */
void bro_update_button(struct Room *obj, struct FieldObj *sub, u32 part, u32 animate)
{
    struct BroButtonState *frames;
    s8 *seq;
    s8 prevFrame;
    u8 advanced;
    s8 frameId;
    u16 slotFlag;
    u8 *gfx;
    const u8 *tileOfs;
    u32 frame;
    u8 sound;

    frames = sub->u.bro.button;
    seq = frames->actionLists[part][frames->actionSet];
    if (seq[0] == -1)
        return;
    prevFrame = frames->action;
    advanced = FALSE;
    if ((!sub->moveMode && !sub->moveHeld) && animate != 0 && room_test_keys(obj, (bro_leads(sub) ^ 1) + 2) &&
        test_flag(gSaveData->roomFlags, NULL, gButtonSwitchFlags[sub->index * 2 + part]))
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
            slotFlag = gButtonActionFlags[sub->index * 28 + part * 14 + frameId];
        } while (slotFlag != 0 && !test_flag(gSaveData->roomFlags, NULL, slotFlag));
        advanced = TRUE;
    }
    frames->action = seq[frames->listPos[part]];
    if (frames->action != prevFrame)
    {
        gfx = *(u8 **)(*(u8 **)((u8 *)obj + 0x1C) + 0x10);
        tileOfs = gButtonIconTiles;
        frame = sub->u.bro.button->action;
        dma_copy_or_queue(*(u8 **)(gfx + 8) + (tileOfs[frame] << 5),
                          (void *)(0x06010DC0 + (sub->index << 10)), gButtonIconSizes[frame] << 5, 0x20, 0);
        if (advanced)
        {
            sound = gButtonActionSounds[sub->index * 28 + part * 14 + frames->action];
            if (sound != 0)
                play_sound(sound, -1);
        }
    }
    else if (advanced)
    {
        play_buzzer(obj);
    }
}

/* Starts a new trail: the straight line between the bros. subBAhead 1 means that the one in front has to
 * follow the other. */
void bros_line_up(struct Room *pair, u32 leadB)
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

    if (!pair->together)
        return;
    pair->followDistance = pair->pairMove == PAIR_MOVE_BARREL ? 0x1400 : 0x1000;
    pair->backLeads = leadB;
    if (leadB == 0)
    {
        follower = pair->back;
        leader = pair->front;
    }
    else
    {
        leader = pair->back;
        follower = pair->front;
    }
    dx = leader->posX - follower->posX;
    dy = leader->posY - follower->posY;
    if (dx != 0 || dy != 0)
    {
        facing = gAngleDirTable[arc_tan2(-dy, dx) >> 12];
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
    count = DIV(pair->followDistance, 0x40);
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

/* Adds the way the leading bro has walked this frame to the trail, in quarter pixels. */
void bros_extend_trail(struct Room *obj)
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

    if (!obj->together)
        return;
    if (!obj->backLeads)
    {
        other = obj->back;
        mover = obj->front;
    }
    else
    {
        mover = obj->back;
        other = obj->front;
    }
    if (other->moveMode)
        return;
    if (obj->forceQueue || mover->posX != mover->prev.posX || mover->posY != mover->prev.posY ||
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

/* The bros walk together again. If the one behind is not at his place, he first walks there, or stands there
 * at once with atOnce. */
void bros_join(struct Room *obj, u32 allowMove)
{
    struct FieldObj *follower;
    struct FieldObj *anchor;
    s32 spotX;
    s32 spotY;
    u8 spotAngle;
    s32 spacing;

    if (obj->together)
        return;
    follower = obj->back;
    anchor = obj->front;

    anchor->solidToBros = 0;
    anchor->touchable = 0;
    anchor->stoppedByBros = 0;

    follower->solidToBros = 0;
    follower->touchable = 0;
    follower->stoppedByBros = 0;
    spotX = anchor->posX;
    spotY = anchor->posY;
    spotAngle = (anchor->dir ^ 4) << 5;
    spacing = obj->followDistance;
    spotX += gSineTable[spotAngle] * spacing / 0x4000;
    spotY -= gCosineTable[spotAngle] * spacing / 0x4000;
    if (obj->pairMove == PAIR_MOVE_NONE)
        obj->maySwitch = 1;
    else
        obj->maySwitch = 0;
    if (allowMove == 0 && (spotX >= follower->posX + 0x100 || spotX <= follower->posX - 0x100 ||
                           spotY >= follower->posY + 0x100 || spotY <= follower->posY - 0x100))
    {
        obj_start_straight_move(follower, 1, 0, spotX / 256, spotY / 256, 0, follower->moveSpeed);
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
        bros_line_up(obj, 0);
    }
}

/* Does the one in front face a passage for mini Mario (underground 0) or for the buried Luigi (1)? */
u8 front_bro_at_passage(struct Room *obj, u32 mode)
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

    anchor = obj->front;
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
    tile = tile_ptr_at(map, tileX, (roundY << 4) >> 16);
    if (mode == 0)
    {
        if (tile->kind == 3)
        {
            return 1;
        }
    }
    else if (tile->kind == 5 || tile->kind == 7)
    {
        return 1;
    }
    return 0;
}

/* The bros walk on their own from now on. */
void bros_part(struct Room *obj, u8 a, u8 b, u8 c)
{
    if (obj->together)
    {
        if (obj->pairMove == PAIR_MOVE_DASH || obj->pairMove == PAIR_MOVE_SYNC ||
            obj->pairMove == PAIR_MOVE_SURF)
            bros_set_pair_move(obj, PAIR_MOVE_NONE, 0);
        obj->together = 0;
        obj->switching = a;
        obj->joinsOnLeave = c;
        obj->maySwitch = 1;
        obj->shrinksOtherButton = b;
        {
            struct FieldObj *sub = obj->front;

            sub->solidToBros = 0;
            sub->touchable = 0;
            sub->stoppedByBros = 0;
        }
        {
            struct FieldObj *sub = obj->back;

            sub->solidToBros = 0;
            sub->touchable = 0;
            sub->stoppedByBros = 0;
        }
        obj->back->sprite->animSpeed = 0x10;
        obj->back->u.bro.button->savedPosB[0] = obj->back->u.bro.button->listPos[0];
        obj->back->u.bro.button->listPos[0] = 0;
        bro_update_button(obj, obj->back, 0, 0);
    }
}

/* The bros change places: they walk past each other, or are put there at once. */
void bros_change_places(struct Room *obj, s32 mode)
{
    u32 copyPos = 1;
    struct FieldObj *a;

    pair_shift_advance(obj, 1);
    obj->front->u.bro.busy = 1;
    obj->back->u.bro.busy = 1;
    a = obj->front;

    obj->back->followsFloor = 1;
    a->followsFloor = 1;
    if (mode == 0)
    {
        obj->front->state = 2;
        obj->back->state = 2;
        obj_start_straight_move(obj->front, 1, 0, obj->back->posX / 256, obj->back->posY / 256, 0,
                                0x200 >> ROOM_UNDERWATER_U32(obj));
        obj->front->moveStopsAtObjs = 1;
        obj->front->moveStopsAtTiles = 1;
        obj_start_straight_move(obj->back, 1, 0, obj->front->posX / 256, obj->front->posY / 256, 0,
                                0x200 >> obj->underwater);
        obj->back->moveStopsAtObjs = 1;
        obj->back->moveStopsAtTiles = 1;
        obj->iconSwap = 1;
    }
    else
    {
        s32 x = obj->front->posX;
        s32 y = obj->front->posY;
        s32 z = obj->front->posZ;

        obj_place(obj->front, obj->back->posX, obj->back->posY, obj->back->posZ, copyPos, 0);
        obj_place(obj->back, x, y, z, copyPos, 0);
    }
    obj->savedCameraFollows = obj->cameraFollows;
    if (obj->cameraFollows && obj->cameraTarget == obj->leader)
    {
        obj->cameraFollows = 0;
        obj->cameraTarget ^= 1;
    }
    obj->together = 0;
    obj->switching = 1;
    obj->changingPlaces = 1;
}

/* Makes the bro who was behind the leader. */
void bros_switch_leader(struct Room *obj)
{
    u32 savedMid8;
    struct FieldObj *first;
    struct FieldObj *second;

    obj->leader ^= 1;
    obj->changingPlaces = 0;
    obj->together = 1;
    obj->switching = 0;
    obj->cameraFollows = room_saved_camera_follows(obj);
    gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)] = obj->leader;
    gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_CAMERA_TARGET)] = obj->cameraTarget;
    obj->front = obj->entries[obj->leader];
    obj->back = obj->entries[obj->leader ^ 1];
    obj->front->u.bro.button->key = 1;
    obj->front->u.bro.button->switchKey = 0x100;
    obj->back->u.bro.button->key = 2;
    obj->back->u.bro.button->switchKey = 0x200;
    savedMid8 = obj->front->u.bro.queuePos;
    obj->front->u.bro.queuePos = obj->back->u.bro.queuePos;
    obj->back->u.bro.queuePos = savedMid8;
    obj->front->u.bro.leads = 1;
    obj->back->u.bro.leads = 0;
    first = obj->front;
    second = obj->back;

    second->moveStopsAtTiles = 0;
    second->moveStopsAtObjs = 0;
    first->moveStopsAtTiles = 0;
    first->moveStopsAtObjs = 0;
    obj->front->state = 3;
    obj->back->state = 3;
    obj->front->prev.posX = obj->front->posX;
    obj->front->prev.posY = obj->front->posY;
    obj->back->prev.posX = obj->back->posX;
    obj->back->prev.posY = obj->back->posY;
    obj->front->u.bro.busy = 0;
    obj->back->u.bro.busy = 0;
    bro_update_button(obj, obj->front, 0, 0);
    bro_update_button(obj, obj->back, 1, 0);
    obj->zones[0] = obj->zones[1] = NULL;
}

/* While the bros are apart: the player takes over the other bro. If he is in this room the camera pans to
 * him, otherwise his room is loaded. */
void room_switch_bro(struct Room *obj, s32 mode)
{
    s32 camX;
    s32 camY;

    pair_shift_advance(obj, 1);
    obj->front->u.bro.busy = 1;
    obj->back->u.bro.busy = 1;
    if (obj->leftBro == 31)
    {
        if (mode == 0)
        {
            s32 floor;
            u8 *margin;

            if (obj->back->linkIndex != -1)
            {
                struct FieldObj *standOn = obj->entries[obj->back->linkIndex];

                floor = standOn->posZ + standOn->zOffset;
            }
            else
            {
                floor = obj->back->posZ;
            }
            camX = obj->back->posX / 256 - SCREEN_WIDTH / 2;
            camY = (obj->back->posY - floor) / 256;
            if (obj->back->jumpFrame != -1)
                margin = &obj->followBottom;
            else
                margin = &obj->jumpFollowBottom;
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
        obj->front->stoppedByTiles = 0;
        obj->front->followsFloor = 0;
        obj->noContacts = 1;
        obj->phase = ROOM_SWITCH_ROOM;
    }
}

extern const u16 gHammerColors[];

extern const s8 gEnterRoomSpeeds[];

/* Ring pair: the sprite a landing member switches to (another one while it is mini). */
static inline void pair_sub_set_land_id(struct FieldObj *sub)
{
    u16 id;

    if (sub->index == 0)
    {
        if (sub->u.bro.mini)
            id = 0x103C;
        else
            id = 0x103B;
    }
    else
    {
        id = 0x1052;
    }
    bro_set_sprite(sub, id);
}

/* Leaves the room when the bro steps into an exit (and has not just come out of it). Returns 1 if so. */
u32 bro_check_exit(struct Room *obj, struct FieldObj *other, u8 engage, u8 zoneFlag, ByteArg zoneFlag2Arg)
{
    struct RoomExit *exit;
    u8 zoneFlag2;
    zoneFlag2 = zoneFlag2Arg.value;

    if ((u8)(obj->phase - ROOM_ENTER) <= ROOM_PLAY - ROOM_ENTER && (!obj->suspended && !obj->noContacts) &&
        other->moveMode == 0)
    {
        exit = bro_find_exit(other, obj->exits, &obj->exitOffsetX, &obj->exitOffsetY, zoneFlag, zoneFlag2);
        obj->exit = exit;
        if (exit != NULL)
        {
            other->u.bro.inZone = 1;
            if (!other->u.bro.wasInZone && engage != 0 && obj->phase == ROOM_PLAY)
            {
                bro_restore_action_set(obj->front);
                bro_restore_action_set(obj->back);
                if (obj->together && obj_compare_depth(other, other->u.bro.partner) != 0)
                {
                    obj->backWaits = 1;
                    obj->timer = 60;
                }

                set_object_mode(obj, 2, 0x10, 0, 0xFFFF, 0xFFFF);
                obj->front->u.bro.busy = 1;
                obj->back->u.bro.busy = 1;
                obj->phase = ROOM_CHANGE_ROOM;
                return 1;
            }
        }
    }
    return 0;
}

/* Puts the bros one step outside the exit they came through and lets them walk in, at the speed of what they
 * are doing. The dash slows down by itself. */
void bros_enter_room(struct Room *obj)
{
    s32 speed;
    s32 moveX;
    s32 moveY;
    s32 moveZ;
    if ((obj->pairMove == PAIR_MOVE_SURF) && room_turned(obj))
    {
        return;
    }
    moveZ = 0;
    {
        struct FieldObj *back = room_back(obj);
        obj->front->hasShadow = 0;
        back->hasShadow = 0;
    }
    if (obj->pairMove == PAIR_MOVE_DASH)
    {
        s32 step = 0x400 >> obj->underwater;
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
                    step -= 0x100 >> obj->underwater;
                }
                count = 0;
            }
        }

        speed /= 0x100;
        obj->dashesIn = 1;
        {
            struct FieldObj *back = obj->back;
            struct FieldObj *front = obj->front;
            s32 frames = 0x400 >> obj->underwater;
            front->moveSpeed = frames;
            back->moveSpeed = frames;
            front->walkSpeed = frames;
            back->walkSpeed = frames;
        }
    }
    else
    {
        if (obj->front->u.bro.mini)
        {
            speed = 0x20;
        }
        else if (obj->front->u.bro.waterFilled)
        {
            speed = 0x10;
        }
        else if (obj->front->u.bro.underground)
        {
            speed = 0x10;
        }
        else if (obj->front->u.bro.inBarrel)
        {
            speed = 0x10;
        }
        else
        {
            speed = gEnterRoomSpeeds[obj->pairMove];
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
        if (obj->front->slopeDir == 3)
        {
            moveZ = moveY;
        }
        break;

    case 4:
        moveX = 0;
        moveY = speed;
        if (obj->front->slopeDir == 3)
        {
            moveZ = moveY;
        }
        break;

    case 2:
        moveX = speed;
        moveY = 0;
        if (obj->front->slopeDir == 1)
        {
            moveZ = moveX;
        }
        else if (obj->front->slopeDir == 2)
        {
            moveZ = -moveX;
        }
        break;

    case 6:
        moveX = -speed;
        moveY = 0;
        if (obj->front->slopeDir == 1)
        {
            moveZ = moveX;
        }
        else if (obj->front->slopeDir == 2)
        {
            moveZ = -moveX;
        }
        break;
    }

    obj->front->posX -= moveX * 0x100;
    obj->front->posY -= moveY * 0x100;
    obj->front->posZ -= moveZ * 0x100;
    if (obj->pairMove != PAIR_MOVE_SURF)
    {
        bro_settle_on_tiles(obj->front, 1, 0);
    }
    obj->front->prev.posX = obj->front->posX;
    obj->front->prev.posY = obj->front->posY;
    obj->front->prev.posZ = obj->front->posZ;
    obj->front->prev.zOffset = obj->front->zOffset;
    {
        struct FieldObj *sub = obj->front;
        sub->prev.layers = 0;
        sub->prev.slopeDir = 0;
        sub->layers = 0;
        sub->slopeDir = 0;
    }
    if (ROOM_BYTE(obj, 0x2B8))
    {
    }
    if (obj->pairMove == PAIR_MOVE_DASH)
    {
        obj->timer = 4;
        {
            struct FieldObj *back = obj->back;
            obj->front->action = BRO_DASH_SLOW_DOWN;
            back->action = BRO_DASH_SLOW_DOWN;
        }
    }
    else
    {
        obj->front->followsFloor = 0;
        obj_start_straight_move(obj->front, 2, 1, moveX, moveY, moveZ, 0x10);
    }
    if (obj->pairMove != PAIR_MOVE_SURF)
    {
        if (obj->together)
        {
            obj->back->posX -= moveX * 0x100;
            obj->back->posY -= moveY * 0x100;
            obj->back->posZ -= moveZ * 0x100;
            bro_settle_on_tiles(obj->back, 1, 0);
            obj->back->prev.posX = obj->back->posX;
            obj->back->prev.posY = obj->back->posY;
            obj->back->prev.posZ = obj->back->posZ;
            obj->back->prev.zOffset = obj->back->zOffset;
            {
                struct FieldObj *sub = obj->back;
                sub->prev.layers = 0;
                sub->prev.slopeDir = 0;
                sub->layers = 0;
                sub->slopeDir = 0;
            }
            if (obj->pairMove <= PAIR_MOVE_BARREL)
            {
                obj->back->followsFloor = 0;
                obj_start_straight_move(obj->back, 2, 1, moveX, moveY, moveZ, 0x10);
            }
        }
        bros_line_up(obj, 0);
    }
    if ((obj->pairMove == PAIR_MOVE_NONE) && obj->underwater && obj->front->zOffset > 0)
    {
        if (obj->front->zOffset < 0x100)
        {
            if (obj->front->active)
            {
                obj->front->zOffset = 0;
            }
            if (obj->together && obj->back->active)
            {
                obj->back->zOffset = 0;
            }
        }
        else
        {
            if (obj->front->active)
            {
                pair_sub_set_land_id(obj->front);
                obj->front->state = 5;
            }
            if (obj->together && obj->back->active)
            {
                pair_sub_set_land_id(obj->back);
                obj->back->state = 5;
            }
        }
    }
    if (obj->backWaits)
    {
        obj->iconsForce = 2;
    }
}

/* One frame of the walk into the room. The one behind can start later (subBHeldBack). */
void bros_step_entering(struct Room *obj)
{
    struct FieldObj *back;
    if (!obj->entering)
        return;
    obj->front->stoppedByTiles = 0;
    obj_step_move(obj->front, obj->entries);
    obj_check_move_end(obj->front);

    if (!obj->backWaits && obj->together)
    {
        obj->back->stoppedByTiles = 0;
        obj_step_move(obj->back, obj->entries);
        obj_check_move_end(obj->back);
    }
    /* still moving while the leading sub is busy */
    if (obj->together)
    {
        obj->entering = obj_move_running(obj->back);
        if (obj->backWaits)
        {
            obj->timer--;
            if (obj->timer == 0)
                obj->backWaits = 0;
        }
    }
    else
    {
        obj->entering = obj_move_running(obj->front);
    }

    if (!obj->entering)
    {
        /* motion done: settle sub A */
        if (!obj->underwater)
        {
            obj->front->posZ += obj->front->zOffset;
            obj->front->zOffset = 0;
            obj->front->prev.posZ += obj->front->prev.zOffset;
            obj->front->prev.zOffset = 0;
        }
        obj->front->u.bro.offMap = 0;
        obj->front->stoppedByTiles = 1;
        obj->front->followsFloor = 1;
        if (obj->together)
        {
            /* and sub B */
            if (!obj->underwater)
            {
                obj->back->posZ += obj->back->zOffset;
                obj->back->zOffset = 0;
                obj->back->prev.posZ += obj->back->prev.zOffset;
                obj->back->prev.zOffset = 0;
            }
            obj->back->u.bro.offMap = 0;
            obj->back->stoppedByTiles = 1;
            obj->back->followsFloor = 1;
            bros_line_up(obj, 0);
        }
        back = obj->back;
        obj->front->hasShadow = 1;
        back->hasShadow = 1;
        obj->iconsForce = 0;
    }
    else
    {
        bros_check_on_map(obj);
    }
}

/* Are the bros still outside the map? There is no floor there. */
void bros_check_on_map(struct Room *obj)
{
    struct FieldObj *sub;
    s32 pixelX;
    s32 pixelY;

    sub = obj->front;
    pixelX = sub->posX / 0x100;
    pixelY = (sub->posY - sub->posZ - sub->zOffset) / 0x100;
    if (pixelX < 0 || pixelY < 0 || pixelX >= obj->mapWidth || pixelY >= obj->mapHeight)
    {
        obj->front->u.bro.offMap = 1;
    }
    else
    {
        sub->followsFloor = (room_underwater(obj) ^ 1);
        obj->front->u.bro.offMap = 0;
    }
    if (obj->together)
    {
        sub = obj->back;
        pixelX = sub->posX / 0x100;
        pixelY = (sub->posY - sub->posZ - obj->front->zOffset) / 0x100;
        if (pixelX < 0 || pixelY < 0 || pixelX >= obj->mapWidth || pixelY >= obj->mapHeight)
        {
            obj->back->u.bro.offMap = 1;
        }
        else
        {
            sub->followsFloor = (room_underwater(obj) ^ 1);
            obj->back->u.bro.offMap = 0;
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

/* Colours the hammers of both bros after the best one they have. */
void room_set_hammer_color(struct Room *obj)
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
            OBJ_PALETTE(0)[1] = gHammerColors[(gSys.gbPlayer * 3) + index];
            gSys.objPalDirty = 1 | gSys.objPalDirty;
        }
        entry = ctx->palSlots[1];
        if ((entry & 0x1FF) == 2 && ((entry >> 9) & 0xF) == 0)
        {
            OBJ_PALETTE(1)[1] = gHammerColors[(gSys.gbPlayer * 3) + index];
            gSys.objPalDirty = 2 | gSys.objPalDirty;
        }
    }
}
