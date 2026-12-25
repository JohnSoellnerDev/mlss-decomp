/* The bros on the map: steering the one in front, the other following his trail, their buttons, joining and
 * parting, and leaving the room. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/bros/bro_class.h"
#include "field/bros/bro_contacts.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bro_tools.h"
#include "field/bros/bro_walls.h"
#include "field/bros/bros.h"
#include "field/bros/bros_barrel.h"
#include "field/bros/bros_burn.h"
#include "field/bros/bros_bury.h"
#include "field/bros/bros_dash.h"
#include "field/bros/bros_hand_no_effect.h"
#include "field/bros/bros_high_jump.h"
#include "field/bros/bros_mini.h"
#include "field/bros/bros_spin_jump.h"
#include "field/bros/bros_squash.h"
#include "field/bros/bros_state.h"
#include "field/bros/bros_sync.h"
#include "field/bros/bros_update.h"
#include "field/bros/bros_walk.h"
#include "field/bros/bros_water.h"
#include "field/field_map_load.h"
#include "field/obj.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/room_camera.h"
#include "field/room_change.h"
#include "field/room_state.h"
#include "field/room_update.h"
#include "field/shot.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "math/motion.h"
#include "script/script_vars.h"
#include "struct/bro_action.h"
#include "struct/bro_button.h"
#include "struct/bro_sprite.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/map_tile.h"
#include "struct/obj_list_head.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/stack_arg.h"
#include "struct/sys.h"
#include "struct/unpack_job.h"
#include "struct/vtable.h"
#include "system/dma_queue.h"
#include "system/gbplayer.h"
#include "system/ram_routines.h"
#include "system/sound.h"

struct FieldMap;

extern const u8 gDirSideMasks[];

/* Looks for what a bro touches this frame: the first enemy (or its body), else the first character or sign,
 * else the first block. Something he can talk to or look at gives his button that action while he faces
 * it. */
void bro_update_contacts(struct Room *room, struct FieldObj *bro, u8 skipEntities)
{
    struct FieldObj **slot;
    struct FieldObj *other;
    struct FieldObj *touched;
    u32 left;
    s32 first;
    s32 broX, broY, touchedX, touchedY, halfWidths;
    u32 type, sides, trigger;
    s32 against;

    if (bro != NULL && bro->u.bro.contactIndex == -1 && bro->active && !bro->disabled && bro->interacts)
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
            /* an enemy or its body */
            if (bro->u.bro.contactIndex == -1 && room->enemyStart != 0)
            {
                slot = &room->entries[room->enemyStart];
                for (left = room->enemyCount; left != 0; left--, slot++)
                {
                    other = *slot;
                    if (bro_touches_obj(bro, other))
                    {
                        bro->u.bro.contactChild = 0;
                        break;
                    }

                    if (other->u.enemy.body != NULL && other->u.enemy.body->active &&
                        bro_touches_obj(bro, other->u.enemy.body))
                    {
                        bro->u.bro.contactChild = 1;
                        break;
                    }
                }
            }

            if (skipEntities == 0 && bro->u.bro.contactIndex == -1)
            {
                /* the characters and the signs, or only the signs */
                if ((!room->together || bro->u.bro.leads || room->pairMove == PAIR_MOVE_UNDERGROUND ||
                     room->pairMove == PAIR_MOVE_SYNC) &&
                    room->charStart != 0)
                {
                    first = room->charStart;
                }
                else if (room->boardStart != 0)
                {
                    first = room->boardStart;
                }
                else
                {
                    first = 0;
                }

                if (first > 0)
                {
                    slot = &room->entries[first];
                    for (left = room->charCount + room->boardCount - first + 2; left != 0; left--, slot++)
                    {
                        if (bro_touches_obj(bro, *slot) && !bro->u.bro.joined)
                        {
                            touched = room->entries[bro->u.bro.contactIndex];
                            if ((touched->type == FIELD_OBJ_CHAR && bro->u.bro.meetsChars) ||
                                (touched->type == FIELD_OBJ_BOARD && bro->u.bro.meetsBoards))
                            {
                                if (touched->type == FIELD_OBJ_CHAR && touched->trigger > TRIGGER_TOUCHING &&
                                    bro->zOffset == 0)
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
                                        /* touched on the side he faces: does he overlap it along that
                                         * side? */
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
                                                {
                                                    against = 1;
                                                }
                                                break;

                                            case 2:
                                            case 8:
                                                if (broY > touchedY - touched->boxDepth &&
                                                    broY - bro->boxDepth < touchedY)
                                                {
                                                    against = 1;
                                                }
                                                break;
                                            }
                                        }
                                    }

                                    if (against)
                                        bro->u.bro.contactTrigger = touched->trigger;
                                }
                                break;
                            }
                        }
                    }
                }

                /* a block */
                if (bro->u.bro.contactIndex == -1 && room->blockStart != 0)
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
        trigger = bro->u.bro.contactTrigger;
        if (trigger == TRIGGER_TALK)
        {
            bro_set_action_set(bro, ACTIONS_TALK);
            bro_update_button(room, bro, bro->u.bro.leads ? 0 : room->together, 0);
        }
        else if (bro->u.bro.leads && trigger == TRIGGER_LOOK)
        {
            bro_set_action_set(bro, ACTIONS_LOOK);
            bro_update_button(room, bro, bro->u.bro.leads ? 0 : room->together, 0);
        }
        else
        {
            if (bro->u.bro.prevContactTrigger == bro->u.bro.contactTrigger)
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
u32 bros_limit_distance(struct Room *room)
{
    u32 result;
    s32 dx;
    s32 dy;
    u32 wasHeld;
    u32 ok;

    result = 0;

    if (room->together)
    {
        if (room->front->posX != room->front->prev.posX || room->front->posY != room->front->prev.posY)
        {
            dx = room->front->posX - room->back->posX;
            dy = room->front->posY - room->back->posY;
            wasHeld = room->atDistanceLimit != 0;
            room->atDistanceLimit = 0;

            if (dx > room->followDistance)
            {
                room->front->posX = room->back->posX + room->followDistance;
                room->atDistanceLimit = 1;
            }

            if (dx < -room->followDistance)
            {
                room->front->posX = room->back->posX - room->followDistance;
                room->atDistanceLimit = 1;
            }

            if (dy > room->followDistance)
            {
                room->front->posY = room->back->posY + room->followDistance;
                room->atDistanceLimit = 1;
            }

            if (dy < -room->followDistance)
            {
                room->front->posY = room->back->posY - room->followDistance;
                room->atDistanceLimit = 1;
            }

            if (room->atDistanceLimit)
            {
                bros_line_up(room, 0);
                if (room->front->posX == room->front->prev.posX &&
                    room->front->posY == room->front->prev.posY)
                {
                    if (room->front->posZ == room->front->prev.posZ && room->front->zOffset == 0 &&
                        room->back->zOffset == 0 && room->back->posZ + ONE_CELL >= room->front->posZ)
                    {
                        room->pushFrames++;
                        ok = 0;

                        if ((room->pairMove == PAIR_MOVE_MINI || room->pairMove == PAIR_MOVE_UNDERGROUND) &&
                            room->pushFrames == 10 &&
                            front_bro_at_passage(room, room->pairMove != PAIR_MOVE_MINI))
                        {
                            ok = 1;
                        }

                        if (ok)
                        {
                            bros_part(room, 0, 1, 1);

                            room->back->moveSpeed = room->back->walkSpeed = room->walkSpeed;
                            room->back->sprite->animSpeed = room->back->animSpeed = room->animSpeed;
                            room->back->speedX = room->back->speedY = 0;

                            room->front->touchable = room->front->stoppedByBros = room->back->touchable =
                                room->back->stoppedByBros = 1;
                        }
                    }
                    else
                    {
                        room->pushFrames = 0;
                    }
                }
                else
                {
                    room->pushFrames = 0;
                }
            }
            else
            {
                room->pushFrames = 0;

                if (wasHeld)
                {
                    room->back->posX = room->back->prev.posX;
                    room->back->posY = room->back->prev.posY;
                    bros_line_up(room, 0);
                }
            }
        }
        else
        {
            room->pushFrames = 0;
        }

        if (room->pushFrames == 0)
        {
            if (room->back->u.bro.button->savedPosB[1] != -1)
            {
                room->back->u.bro.button->listPos[1] = room->back->u.bro.button->savedPosB[1];
                room->back->u.bro.button->savedPosB[1] = -1;
            }
        }
    }

    return result;
}

/* Sends the bro in front off in direction dir (256 steps, 8 used) at his moveSpeed, halved for each step of
 * slowdown and rounded up to quarter pixels. */
void front_bro_set_heading(struct Room *room, u8 dir)
{
    s16 *vec;
    s32 dx;
    s32 dy;
    u32 slowShift;

    room->front->heading = dir;
    vec = &gDirVectors[((dir >> 5) & 7) << 1];
    dx = (room->front->moveSpeed * vec[0]) / 256;
    slowShift = room->front->u.bro.slowdown;
    dx >>= slowShift;
    dy = (room->front->moveSpeed * vec[1]) / 256;
    dy >>= slowShift;

    if (dx > 0)
    {
        dx = (dx + 63) & -64;
    }
    else if (dx < 0)
    {
        dx = -dx;
        dx = (dx + 63) & -64;
        dx = -dx;
    }

    if (dy > 0)
    {
        dy = (dy + 63) & -64;
    }
    else if (dy < 0)
    {
        dy = -dy;
        dy = (dy + 63) & -64;
        dy = -dy;
    }

    room->front->speedX = dx;
    room->front->speedY = dy;
}

/* Steers the bro in front with the d-pad. A swimming one goes on drifting for a while without it. */
void front_bro_steer(struct Room *room, struct KeyRecord *keys)
{
    u32 dpad;
    s32 dir;

    if (room->entering)
        return;
    if (room->front->moveMode != 0)
        return;

    if (room->phase == ROOM_PLAY && !room->front->u.bro.busy && keys != NULL)
    {
        dpad = (keys->held & DPAD_ANY) >> 4;
        dir = gDpadHeadingTable[dpad];
        if (dir != NO_HEADING)
        {
            front_bro_set_heading(room, dir);
            return;
        }

        if (room->front->action == BRO_SWIM)
        {
            room->front->speedX = room->front->u.bro.prevSpeedX;
            room->front->speedY = room->front->u.bro.prevSpeedY;

            if (room->front->speedX > 0)
            {
                room->front->speedX -= 8;
                if (room->front->speedX < 0)
                    room->front->speedX = 0;
            }
            else if (room->front->speedX < 0)
            {
                room->front->speedX += 8;
                if (room->front->speedX > 0)
                    room->front->speedX = 0;
            }

            if (room->front->speedY > 0)
            {
                room->front->speedY -= 8;
                if (room->front->speedY < 0)
                    room->front->speedY = 0;
            }
            else if (room->front->speedY < 0)
            {
                room->front->speedY += 8;
                if (room->front->speedY > 0)
                    room->front->speedY = 0;
            }

            room->front->moveSpeed -= 8;
            if (room->front->moveSpeed < 0)
                room->front->moveSpeed = 0;
            room->back->moveSpeed = room->front->moveSpeed;
        }
        else
        {
            room->front->speedX = 0;
            room->front->speedY = 0;
        }

        return;
    }

    room->front->speedX = 0;
    room->front->speedY = 0;
}

/* Takes the bro behind to the next spot of the trail (Room.queue) and turns him the way he goes. */
void back_bro_follow_trail(struct Room *room)
{
    struct FieldObj *moving;
    struct FieldObj *partner;
    u32 dir;
    u32 index;
    s32 dy;

    if (!room->backLeads)
    {
        moving = room->back;
        partner = room->front;
        dir = 0;
    }
    else
    {
        partner = room->back;
        moving = room->front;
        dir = 4; /* he walks backwards: half a turn */
    }

    if (moving->moveMode)
        return;

    if (!moving->u.bro.busy && room->together && (partner->u.bro.queueing || room->catchUp))
    {
        index = moving->u.bro.queuePos;
        moving->u.bro.queuePos = index + (moving->moveSpeed >> moving->u.bro.slowdown) / 64;
        moving->speedX = room->queue[moving->u.bro.queuePos].x - moving->posX;
        dy = room->queue[moving->u.bro.queuePos].y - moving->posY;

        moving->speedY = dy;
        if (moving->speedX != 0 || moving->speedY != 0)
        {
            dir += gAngleDirTable[arc_tan2(-dy, moving->speedX) >> 12];
            dir &= 7;
            moving->heading = DIR8_HEADING(dir);

            if (moving->state >= OBJ_STATE_TURN_WALK)
                moving->dir = dir;
        }
    }
    else
    {
        bros_stop(room, 0, 1);
    }
}

/* Slides the button icons off the screen while the bros' buttons and left and right do nothing, and back;
 * iconsForce can show or hide them anyway. */
void room_slide_buttons(struct Room *room)
{
    if (room->iconsForce == ICONS_STAY_AWAY ||
        (room->iconsForce == ICONS_WITH_KEYS &&
         (gSys.keyMask & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT)) == 0))
    {
        if (room->iconsY > ICONS_HIDDEN_Y)
            room->iconsY -= 8;
    }
    else if (room->iconsForce == ICONS_STAY ||
             (room->iconsForce == ICONS_WITH_KEYS &&
              (gSys.keyMask & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT)) != 0))
    {
        if (room->iconsY < 0)
            room->iconsY += 8;
    }
}

/* For the scripts: puts the button of bro `idx` on action `count` and loads its icon. Lists without the spin
 * and high jump are one shorter. */
void bro_select_button(struct Room *room, u32 idx, s32 count)
{
    struct FieldObj *bro = room->entries[idx];
    struct BroButtonState *button = bro->u.bro.button;
    const u8 *iconTiles;
    u32 icon;
    struct UnpackJob *icons;

    if (bro->u.bro.leads)
    {
        if (count > 0)
            count--;
    }
    else if (!room->together && count > 0)
    {
        count--;
    }
    else if (button->actionSet == ACTIONS_BARREL_RIDE)
    {
        count--;
    }

    button->listPos[!bro->u.bro.leads] = count;
    icons = room->gfx->tiles[4];
    iconTiles = gButtonIconTiles;
    icon = bro->u.bro.button->action;
    dma_copy_or_queue(icons->dst + iconTiles[icon] * TILE_SIZE_4BPP, BUTTON_ICON_TILES(bro),
                      gButtonIconSizes[icon] * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
}

/* Stops the one in front and the one behind; the latter turns to the other one. */
void bros_stop(struct Room *room, u8 stopLead, u8 stopFollower)
{
    struct FieldObj *follower = room->back;
    struct FieldObj *lead = room->front;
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

        if (room->together)
        {
            dx = lead->posX - follower->posX;
            dy = lead->posY - follower->posY;
            if (dx != 0 || dy != 0)
            {
                angle = arc_tan2(-dy, dx);

                /* the angle's top 4 bits (16 sectors) map to a direction 0-7 */
                dir = gAngleDirTable[(angle << 16) >> 28];
                follower->heading = DIR8_HEADING(dir & 7);
                if (follower->state >= OBJ_STATE_TURN_WALK)
                    follower->dir = dir;
            }
        }
    }
}

/* Does what the bro's button shows, for a bro on his own. */
void bro_press_button(struct Room *room, struct FieldObj *sub)
{
    u32 sfxId;

    switch (sub->u.bro.button->action)
    {
    case BUTTON_JUMP:
        if ((room->pairMove == PAIR_MOVE_NONE || room->pairMove == PAIR_MOVE_MINI) && room->underwater)
        {
            sub->animSpeed = sub->sprite->animSpeed = room->animSpeed;
            bro_swim_up(sub);
        }
        else
        {
            sub->animSpeed = sub->sprite->animSpeed = room->animSpeed;
            obj_jump_at_speed(sub, sub->defaultJumpSpeed, sub->defaultGravity, -1);
            sub->action = ACTION_RISE;

            if (sub->index == 0)
                sfxId = sub->u.bro.mini ? SOUND_MINI_JUMP : SOUND_BRO_JUMP;
            else
                sfxId = SOUND_BRO_JUMP;

            play_sound(sfxId, -1);
        }
        break;

    case BUTTON_HAMMER:
        sub->animSpeed = sub->sprite->animSpeed = room->animSpeed;
        bro_swing_hammer(sub, room->underwater != 0);
        break;

    case BUTTON_HAND:
        sub->animSpeed = sub->sprite->animSpeed = room->animSpeed;
        bro_charge_hand(sub);
        break;

    case BUTTON_DIG_OUT:
        sub->animSpeed = sub->sprite->animSpeed = room->animSpeed;
        if (sub->u.bro.blockIndex != -1 && room->entries[sub->u.bro.blockIndex]->type == FIELD_OBJ_BARREL)
            bro_enter_barrel(room, sub);
        else
            bro_dig_out(room, sub);
        break;

    case BUTTON_BREAK_BARREL:
        sub->animSpeed = sub->sprite->animSpeed = room->animSpeed;
        bro_break_barrel(room, sub);
        break;

    case BUTTON_NONE:
        play_buzzer(room);
        break;
    }
}

extern const struct GlowStep gHandChargeSteps[];

/* The hammer meets the object the bro touches: a barrel breaks, a rock only if the hammer is good enough
 * for it. */
#define BRO_HAMMER_HIT_OBJ(room, unit)                                                                \
    {                                                                                                 \
        struct FieldObj *entry = (room)->entries[(unit)->u.bro.contactIndex];                         \
                                                                                                      \
        if (entry->type == FIELD_OBJ_BARREL ||                                                        \
            (entry->type == FIELD_OBJ_ROCK && hammer_level(room) > (entry->defWord1.word & 3)))       \
        {                                                                                             \
            (unit)->u.bro.hasStruck = 1;                                                              \
            if (entry->type == FIELD_OBJ_ROCK)                                                        \
            {                                                                                         \
                rumble_start(0, 15, 0);                                                               \
                play_sound(SOUND_BARREL_BREAK, -1);                                                   \
            }                                                                                         \
        }                                                                                             \
        else                                                                                          \
        {                                                                                             \
            (unit)->action = ((unit)->sprite->frame == 3) ? BRO_HAMMER_HIT_HIGH : BRO_HAMMER_HIT_LOW; \
        }                                                                                             \
    }

/* One frame of what a bro does on his own (BRO_HAMMER_SWING and on). */
void bro_step_action(struct Room *room, struct FieldObj *sub)
{
    switch (sub->action)
    {
    case BRO_SPIT_ALL:
        if (--sub->u.bro.counter != 0)
            break;

        sub->u.bro.button->actionSet = sub->u.bro.partner->u.bro.button->actionSet = ACTIONS_NORMAL;
        sub->action = sub->u.bro.partner->action = ACTION_STAND;
        sub->walkSpeed = sub->u.bro.partner->walkSpeed = sub->moveSpeed = sub->u.bro.partner->moveSpeed =
            room->walkSpeed;
        sub->u.bro.partner->u.bro.joined = 0;
        sub->u.bro.joined = 0;
        sub->u.bro.partner->u.bro.busy = 0;
        sub->u.bro.busy = 0;

        room->pairMove = PAIR_MOVE_NONE;
        room->inAction = 0;
        room->maySwitch = 1;

        sub->state = OBJ_STATE_TURN_WALK;
        bro_set_sprite(sub, BRO_SPRITE_MARIO);
        shot_end(room->shots[0]);
        bros_line_up(room, 0);
        break;

    case BRO_HAMMER_SWING:
    {
        u8 contact;
        u32 record;

        contact = 0;
        if (!sub->u.bro.hasStruck)
            contact = bro_tool_hits_obj(sub, 0, room->entries, room->entryCount);
        if (sub->u.bro.hasStruck || contact != 0 || bro_tool_hits_tile(sub, 0))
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
                    BRO_HAMMER_HIT_OBJ(room, sub)
                }
                else
                {
                    sub->action = (sub->sprite->frame == 3) ? BRO_HAMMER_STOP_HIGH : BRO_HAMMER_STOP_LOW;
                }
            }
            else if (sub->u.bro.hasStruck)
            {
                if (sub->sprite->frame == 4)
                    sub->action = BRO_HAMMER_HIT_LOW;
            }
            else if (contact != 0)
            {
                BRO_HAMMER_HIT_OBJ(room, sub)
            }
            else
            {
                sub->action = (sub->sprite->frame == 3) ? BRO_HAMMER_STOP_HIGH : BRO_HAMMER_STOP_LOW;
            }
        }

        if (sub->sprite->flags.animDone)
            sub->action = BRO_HAMMER_STOP_LOW;
        if (sub->action == BRO_HAMMER_SWING)
            break;

        record = sub->sprite->anim;

        if (sub->u.bro.mini)
            record += (sub->sprite->frame == 3) ? 10 : 5;
        else
            record += (sub->sprite->frame == 3) ? 10 : 5;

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
        if (sub->u.bro.counter < HAND_CHARGE_FRAMES)
        {
            const struct GlowStep *rec;
            u32 i;

            sub->u.bro.counter++;

            for (rec = gHandChargeSteps, i = 0; i < 4; i++, rec++)
            {
                if (rec->frame == sub->u.bro.counter)
                {
                    sprite_set_anim(sub->u.bro.attached, rec->anim, 0, NULL, 0);
                    if (sub->u.bro.counter == HAND_CHARGE_FRAMES - 1)
                    {
                        sound_stop_song(HAND_SOUND_CHARGE(sub));
                        play_sound(HAND_SOUND_READY(sub), -1);
                    }
                }
            }
        }

        obj_step_jump(sub);
        bro_settle_on_floor(sub, room->entries, 0, 0);
        if ((room->keys->held & sub->u.bro.button->key) && sub->jumpFrame == -1)
            break;
        if (sub->jumpFrame != -1 || sub->u.bro.counter < HAND_CHARGE_FRAMES)
        {
            bro_end_hand(sub);
            sub->u.bro.partner->u.bro.busy = 0;
            break;
        }

        sound_stop_song(HAND_SOUND_READY(sub));
        sub->action = BRO_HAND_THROW;
        OBJ_CALL(sub, syncFacing, 1);
        sub->sprite->flags.mode = ANIM_HOLD_LAST;
        play_sound(HAND_SOUND_THROW(sub), -1);
        break;

    case BRO_HAND_THROW:
        if (!sub->sprite->flags.animDone)
            break;

        if (bro_tool_hits_obj(sub, 1, room->entries, room->entryCount) || bro_tool_hits_tile(sub, 1))
            sub->u.bro.counter = 5;
        else
            sub->u.bro.counter = 40;

        sub->state = OBJ_STATE_STILL;
        sub->action = BRO_HAND_FLAME;
        sprite_set_anim(sub->u.bro.attached, GLOW_THROWN, 0, NULL, 0);
        sub->u.bro.attached->flags.mode = ANIM_HOLD_LAST;
        break;

    case BRO_HAND_FLAME:
        if (sub->u.bro.attached->anim == GLOW_THROWN && sub->u.bro.attached->flags.animDone)
            sprite_set_anim(sub->u.bro.attached, GLOW_OUT, 0, NULL, 0);
        if (sub->u.bro.counter != 0 && --sub->u.bro.counter == 0)
        {
            bro_end_hand(sub);
            sub->u.bro.partner->u.bro.busy = 0;
        }
        break;

    case BRO_DIG_OUT:
        if (!sub->sprite->flags.animDone)
            break;

        sub->state = OBJ_STATE_WALK;
        sub->dir = DIR8_DOWN_LEFT;
        obj_jump_to_height(sub, 12, 117 >> room->underwater, -1);
        bro_set_sprite(sub, BRO_SPRITE_LUIGI);
        sub->airborne = 0;
        sub->u.bro.counter = 0;
        sub->action = BRO_DIG_OUT_JUMP;
        break;

    case BRO_DIG_OUT_JUMP:

        sub->u.bro.counter++;
        if (sub->u.bro.counter & ((2 << room->underwater) >> room->fastMoves))
            sub->dir++;

        obj_step_jump(sub);
        if (room->fastMoves)
            obj_step_jump(sub);

        bro_settle_on_floor(sub, room->entries, 0, 0);
        if (sub->jumpFrame != -1)
            break;

        bros_stop(room, 1, 1);
        sub->state = OBJ_STATE_TURN_WALK;
        room->inAction = 0;
        room->maySwitch = 1;
        room->pairMove = PAIR_MOVE_NONE;
        sub->u.bro.button->actionSet = ACTIONS_NORMAL;
        sub->action = ACTION_STAND;
        sub->u.bro.busy = 0;
        sub->walkSpeed = sub->moveSpeed = room->walkSpeed;

        if (sub->u.bro.partner->u.bro.button->actionSet == ACTIONS_TALK ||
            sub->u.bro.partner->u.bro.button->actionSet == ACTIONS_LOOK)
        {
            sub->u.bro.partner->u.bro.button->nextActionSet = ACTIONS_NORMAL;
        }
        else
        {
            sub->u.bro.partner->u.bro.button->actionSet = ACTIONS_NORMAL;
        }

        sub->u.bro.partner->u.bro.busy = 0;
        if (room->together)
            sub->u.bro.partner->action = ACTION_STAND;

        sub->u.bro.partner->walkSpeed = sub->u.bro.partner->moveSpeed = room->walkSpeed;
        if (sub->u.bro.partner->jumpFrame != -1)
            sub->u.bro.partner->savedMoveSpeed = room->walkSpeed;
        if (room->together)
            bros_line_up(room, 0);

        sub->dir = sub->heading >> 5;
        room->resumesPairMove = 0;
        sub->u.bro.button->listPos[0] = sub->u.bro.button->savedPos[0];
        sub->u.bro.button->savedPos[0] = -1;

        bro_update_button(room, sub, 0, 0);
        if (!room->together && !sub->u.bro.leads)
        {
            sub->u.bro.button->savedPosB[0] = sub->u.bro.button->listPos[0];
            sub->u.bro.button->listPos[0] = 0;
            bro_update_button(room, sub, 0, 0);
        }
        break;

    case BRO_BARREL_ENTER:
        if (--sub->u.bro.counter != 0)
            break;

        bro_set_sprite(sub, BRO_SPRITE_LUIGI_BARREL);
        obj_jump_to_height(sub, 16, 100, room->walkSpeed);
        sub->action = BRO_BARREL_ENTER_JUMP;
        break;

    case BRO_BARREL_ENTER_JUMP:
        obj_step_jump(sub);
        bro_settle_on_floor(sub, room->entries, 0, 0);
        if (sub->jumpFrame != -1)
            break;

        sub->action = ACTION_STAND;
        sub->u.bro.busy = 0;
        sub->walkSpeed = sub->moveSpeed = FIXED(1) >> room->underwater;
        sub->u.bro.partner->action = ACTION_STAND;
        sub->u.bro.partner->u.bro.busy = 0;
        room->inAction = 0;

        if (!room->together)
            break;

        sub->u.bro.partner->walkSpeed = sub->u.bro.partner->moveSpeed = FIXED(1) >> room->underwater;
        bros_line_up(room, 0);
        break;

    case BRO_BARREL_BREAK:
        obj_step_jump(sub);
        if (room->fastMoves)
            obj_step_jump(sub);

        bro_settle_on_floor(sub, room->entries, 0, 0);
        if (room->together && sub->u.bro.leads)
        {
            s32 dx = sub->posX - sub->u.bro.partner->posX;
            s32 dy = sub->posY - sub->u.bro.partner->posY;

            if (SQRT(dx * dx + dy * dy) > PIXELS(16))
                room->forceQueue = 1;
        }

        if (sub->jumpFrame == -1)
        {
            OBJ_CALL(sub, syncFacing, 1);
            if (sub->u.bro.partner->jumpFrame == -1)
            {
                bro_end_barrel(room, sub);
                room->resumesPairMove = 0;
            }
        }
        break;
    }
}

/* The bro is out of his barrel: both walk normally again. */
void bro_end_barrel(struct Room *room, struct FieldObj *sub)
{
    sprite_delist(sub->u.bro.attached);
    room->inAction = 0;
    room->maySwitch = 1;
    room->pairMove = PAIR_MOVE_NONE;
    sub->u.bro.onlyMeetsBoards = 0;
    sub->u.bro.button->actionSet = ACTIONS_NORMAL;
    sub->action = ACTION_STAND;
    sub->u.bro.busy = 0;

    if (sub->u.bro.partner->u.bro.button->actionSet == ACTIONS_TALK ||
        sub->u.bro.partner->u.bro.button->actionSet == ACTIONS_LOOK)
    {
        sub->u.bro.partner->u.bro.button->nextActionSet = ACTIONS_NORMAL;
    }
    else
    {
        sub->u.bro.partner->u.bro.button->actionSet = ACTIONS_NORMAL;
    }

    sub->u.bro.inBarrel = 0;
    sub->walkSpeed = sub->moveSpeed = room->walkSpeed;
    sub->u.bro.button->listPos[0] = sub->u.bro.button->savedPos[0];
    sub->u.bro.button->savedPos[0] = -1;

    bro_update_button(room, sub, 0, 0);
    if (!room->together && !sub->u.bro.leads)
    {
        sub->u.bro.button->savedPosB[0] = sub->u.bro.button->listPos[0];
        sub->u.bro.button->listPos[0] = 0;
        bro_update_button(room, sub, 0, 0);
    }

    sub->u.bro.partner->u.bro.busy = 0;

    if (room->together)
    {
        sub->u.bro.partner->action = ACTION_STAND;
        bro_update_button(room, sub->u.bro.partner, sub->u.bro.leads, 0);
        sub->u.bro.partner->walkSpeed = sub->u.bro.partner->moveSpeed = room->walkSpeed;
        bros_line_up(room, 0);
    }
}

/* Reads the button of the bro in front; he has to stand, walk or swim for it. */
void front_bro_check_button(struct Room *room, u32 animFlag)
{
    struct FieldObj *lead;

    if (!room->entering && !room->inTransition)
    {
        lead = room->front;
        if (!lead->jumpRuns && animFlag != 0 && room->back->action <= BRO_SWIM)
        {
            if ((room->underwater && lead->u.bro.button->action == BUTTON_JUMP && lead->action <= BRO_SWIM) ||
                room->front->action <= ACTION_WALK)
            {
                if (room_test_keys(room, KEYS_FRONT_BUTTON))
                {
                    lead = room->front;
                    if (!lead->u.bro.button->blocked)
                        bro_press_button(room, lead);
                    else
                        play_buzzer(room);
                }
            }
        }
    }

    bro_update_button(room, room->front, 0, animFlag);
}

/* The same for the bro behind. While they walk together his jump, hammer and hand start a technique if one
 * is chosen. */
void back_bro_check_button(struct Room *room, u32 active)
{
    u32 spriteId;

    if (!room->entering && !room->inTransition && !room->back->jumpRuns && active != 0 &&
        ((room->underwater && room->back->u.bro.button->action == BUTTON_JUMP &&
          room->back->action <= BRO_SWIM) ||
         room->back->action <= ACTION_WALK) &&
        room_test_keys(room, KEYS_BACK_BUTTON))
    {
        if (!room->together)
        {
            if ((gSys.keyMask & START_BUTTON) && room->back->active && !room->back->u.bro.button->blocked)
                bro_press_button(room, room->back);
            else
                play_buzzer(room);
        }
        else
        {
            if (room->back->u.bro.button->blocked || room->back->u.bro.button->action == BUTTON_JUMP)
            {
                if ((room->pairMove == PAIR_MOVE_NONE || room->pairMove == PAIR_MOVE_MINI ||
                     room->pairMove == PAIR_MOVE_UNDERGROUND || room->pairMove == PAIR_MOVE_BARREL) &&
                    room->underwater)
                {
                    room->back->animSpeed = room->back->sprite->animSpeed = room->animSpeed;
                    bro_swim_up(room->back);
                }
                else
                {
                    room->back->animSpeed = room->back->sprite->animSpeed = room->animSpeed;
                    obj_jump_at_speed(room->back, room->back->defaultJumpSpeed, room->back->defaultGravity,
                                      room->back->moveSpeed);
                    room->back->action = ACTION_RISE;

                    if (room->back->index == 0)
                        spriteId = room->back->u.bro.mini ? SOUND_MINI_JUMP : SOUND_BRO_JUMP;
                    else
                        spriteId = SOUND_BRO_JUMP;

                    play_sound(spriteId, -1);
                }
            }
            else if (room->front->action == ACTION_STAND || room->front->action == ACTION_WALK)
            {
                switch (room->back->u.bro.button->action)
                {
                case BUTTON_JUMP:
                    break;

                case BUTTON_HAMMER:
                    room->back->animSpeed = room->back->sprite->animSpeed = room->animSpeed;

                    if (room->pairMove == PAIR_MOVE_UNDERGROUND)
                    {
                        bro_swing_hammer(room->back, room->underwater != 0);
                        room->front->u.bro.busy = 1;
                    }
                    else
                    {
                        bros_approach(room);
                    }
                    break;

                case BUTTON_HAND:
                    room->back->animSpeed = room->back->sprite->animSpeed = room->animSpeed;

                    if (room->pairMove == PAIR_MOVE_UNDERGROUND)
                    {
                        bro_charge_hand(room->back);
                        room->front->u.bro.busy = 1;
                    }
                    else
                    {
                        bros_approach(room);
                    }
                    break;

                case BUTTON_HIGH_JUMP:
                    room->back->animSpeed = room->back->sprite->animSpeed = room->animSpeed;

                    if (room->pairMove == PAIR_MOVE_WATER)
                        bros_start_spray(room);
                    else if (room->pairMove == PAIR_MOVE_MINI)
                        bros_start_mini_jump(room);
                    else
                        bros_start_high_jump(room);
                    break;

                case BUTTON_SPIN_JUMP:
                    room->back->animSpeed = room->back->sprite->animSpeed = room->animSpeed;
                    if (room->pairMove == PAIR_MOVE_UNDERGROUND)
                        bros_start_buried_jump(room);
                    else
                        bros_start_spin_jump(room);
                    break;

                case BUTTON_MOUNT_BARREL:
                    room->back->animSpeed = room->back->sprite->animSpeed = room->animSpeed;
                    bros_start_barrel_mount(room);
                    break;
                }
            }
        }
    }

    bro_update_button(room, room->back, room->together, room->together ? active : 0);
    if (!room->together && room_test_keys(room, KEYS_BACK_SWITCH))
        play_buzzer(room);
}

/* The one behind walks up to the other for a technique with hammer or hand. (The speeds are worked out and
 * not used.) */
void bros_approach(struct Room *room)
{
    u8 angle;
    s32 speed;
    s32 vx;
    s32 vy;

    if (!room->noCombos && room->back->u.bro.button->action == BUTTON_HAMMER)
    {
        /* the direction behind the one in front */
        angle = DIR8_HEADING(room->front->dir ^ 4);
        room->returnX = TO_PIXELS(room->back->posX);
        room->returnY = TO_PIXELS(room->back->posY);
        speed = room->followDistance;
        vx = gSineTable[angle] * speed;
        if (vx < 0)
            vx = -vx;

        vy = gCosineTable[angle] * speed;
        if (vy < 0)
            vy = -vy;
    }

    room->inAction = 1;
    room->backApproaches = 1;
    room->back->u.bro.joined = room->front->u.bro.joined = 1;
    room->back->action = room->front->action = BRO_APPROACH;
}

/* Once the one behind is there, starts the technique for his hammer or hand: which one depends on who he is,
 * on what they are doing and on the techniques they have learnt. */
void bros_start_tool_technique(struct Room *room)
{
    if (room->back->action == BRO_APPROACH)
    {
        obj_step_move(room->back, room->entries);
        if (!obj_move_running(room->back))
            room->backApproaches = 0;

        obj_check_move_end(room->back);
        bro_settle_on_floor(room->back, room->entries, 0, 0);
        if (room->back->posZ + room->back->zOffset != room->front->posZ + room->front->zOffset)
            room->back->zOffset = room->front->posZ + room->front->zOffset - room->back->posZ;
    }

    if (room->backApproaches)
        return;

    switch (room->back->u.bro.button->action)
    {
    case BUTTON_HAMMER:
        if (room->pairMove == PAIR_MOVE_NONE || room->pairMove == PAIR_MOVE_MINI)
        {
            if (room->back->index == 0)
            {
                if (GAME_FLAG(FLAG_BURY))
                {
                    bros_start_bury(room);
                    break;
                }
            }
            else if (GAME_FLAG(FLAG_RESIZE))
            {
                bros_start_resize(room);
                break;
            }

            bros_start_squash(room);
        }
        else if (room->pairMove == PAIR_MOVE_WATER)
        {
            bros_start_spit(room);
        }
        else if (room->pairMove == PAIR_MOVE_BARREL)
        {
            bros_start_barrel_hammer(room);
        }
        else
        {
            bro_swing_hammer(room->back, room_is_underwater(room));
        }
        break;

    case BUTTON_HAND:
        if (room->pairMove == PAIR_MOVE_NONE)
        {
            if (room->back->index == 0)
            {
                if (GAME_FLAG(FLAG_DASH))
                    bros_start_dash(room);
                else
                    bros_start_burn(room);
            }
            else if (GAME_FLAG(FLAG_SYNC))
            {
                bros_start_sync(room);
            }
            else
            {
                bros_start_zap(room);
            }
        }
        else if (room->pairMove == PAIR_MOVE_MINI)
        {
            bros_start_hand_no_effect(room);
        }
        else if (room->pairMove == PAIR_MOVE_WATER)
        {
            bros_start_spit_out(room);
        }
        else if (room->pairMove == PAIR_MOVE_BARREL)
        {
            bros_start_hand_no_effect(room);
        }
        else
        {
            bro_charge_hand(room->back);
        }
        break;

    default:
        return;
    }

    room->front->u.bro.busy = 1;
}

/* Is there no room for the bro where he stands? */
bool bro_is_stuck(struct Room *room, struct FieldObj *sub)
{
    struct FieldObj **entry;
    s32 countA;
    s32 countB;
    s32 startB;

    if (bro_hits_tile(sub))
        return true;

    if (room->boardStart != 0)
    {
        entry = &room->entries[room->boardStart];
        for (countA = room->boardCount; countA != 0; countA--, entry++)
        {
            if (bro_overlaps_obj(sub, *entry))
                return true;
        }
    }

    if (room->barrelStart != 0)
        startB = room->barrelStart;
    else if (room->rockStart != 0)
        startB = room->rockStart;
    else
        startB = 0;

    if (startB > 0)
    {
        entry = &room->entries[startB];
        for (countB = room->barrelCount + room->rockCount; countB != 0; countB--, entry++)
        {
            if (bro_overlaps_obj(sub, *entry))
                return true;
        }
    }

    return false;
}

extern const u16 gButtonSwitchFlags[];
extern const u16 gButtonActionFlags[];
extern const u8 gButtonActionSounds[];

/* The place of an action in these two tables: for each bro, and each of his two lists */
#define BUTTON_ACTION(bro, list, action) ((bro)->index * 28 + (list) * 14 + (action))

/* Shows the action of the bro's button. With `switchable` his switch button takes the next action he has
 * learnt; the buzzer sounds if there is no other. */
void bro_update_button(struct Room *room, struct FieldObj *bro, u32 list, u32 switchable)
{
    struct BroButtonState *button;
    s8 *actions;
    s8 prevAction;
    u8 advanced;
    s8 action;
    u16 learntFlag;
    struct UnpackJob *icons;
    const u8 *iconTiles;
    u32 icon;
    u8 sound;

    button = bro->u.bro.button;
    actions = button->actionLists[list][button->actionSet];
    if (actions[0] == -1)
        return;

    prevAction = button->action;
    advanced = false;

    if (!bro->moveMode && !bro->jumpRuns && switchable &&
        room_test_keys(room, KEYS_FRONT_SWITCH + bro_is_behind(bro)) &&
        GAME_FLAG(gButtonSwitchFlags[bro->index * 2 + list]))
    {
        do
        {
            button->listPos[list]++;
            action = actions[button->listPos[list]];
            if (action == -1)
            {
                button->listPos[list] = 0;
                action = actions[0];
            }

            learntFlag = gButtonActionFlags[BUTTON_ACTION(bro, list, action)];
        } while (learntFlag != 0 && !GAME_FLAG(learntFlag));

        advanced = true;
    }

    button->action = actions[button->listPos[list]];
    if (button->action != prevAction)
    {
        icons = room->gfx->tiles[4];
        iconTiles = gButtonIconTiles;
        icon = bro->u.bro.button->action;
        dma_copy_or_queue((u8 *)icons->dst + iconTiles[icon] * TILE_SIZE_4BPP, BUTTON_ICON_TILES(bro),
                          gButtonIconSizes[icon] * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);

        if (advanced)
        {
            sound = gButtonActionSounds[BUTTON_ACTION(bro, list, button->action)];
            if (sound != 0)
                play_sound(sound, -1);
        }
    }
    else if (advanced)
    {
        play_buzzer(room);
    }
}

/* Starts a new trail: the straight line between the bros. With backLeads the one in front has to follow
 * the other. */
void bros_line_up(struct Room *room, u32 backLeads)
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

    if (!room->together)
        return;

    room->followDistance = room->pairMove == PAIR_MOVE_BARREL ? PIXELS(20) : ONE_CELL;
    room->backLeads = backLeads;
    if (backLeads == 0)
    {
        follower = room->back;
        leader = room->front;
    }
    else
    {
        leader = room->back;
        follower = room->front;
    }

    dx = leader->posX - follower->posX;
    dy = leader->posY - follower->posY;
    if (dx != 0 || dy != 0)
    {
        facing = gAngleDirTable[arc_tan2(-dy, dx) >> 12];
        follower->heading = DIR8_HEADING(facing);
        if (follower->state >= OBJ_STATE_TURN_WALK)
            follower->dir = facing;
    }

    follower->u.bro.queuePos = 255;
    follower->u.bro.queueing = 0;
    leader->u.bro.queuePos = 0;
    leader->u.bro.queueing = 0;

    x = leader->posX;
    y = leader->posY;
    stepX = gDirVectors[(follower->heading >> 5) * 2] / 4;
    stepY = gDirVectors[(follower->heading >> 5) * 2 + 1] / 4;
    dist = SQRT(dx * dx + dy * dy);

    covered = 0;
    count = DIV(room->followDistance, 64);
    shift = 0;

    if (leader->slopeDir == SLOPE_RISES_BACK && follower->slopeDir == SLOPE_RISES_BACK)
        shift = leader->u.bro.slowdown != 0;
    leader->u.bro.queuePos = count >> shift;
    for (i = leader->u.bro.queuePos - 1; i >= 0; i--)
    {
        room->queue[i].x = x;
        room->queue[i].y = y;

        if (stepX != 0 || stepY != 0)
        {
            covered += 64;
            if (covered > dist)
                stepX = stepY = 0;
            x -= stepX;
            y -= stepY;
        }
    }
}

/* Writes the end of the trail; the bro's queuePos is advanced separately. Only the second line is in the
 * do while: with both or none the registers come out differently. */
#define ADD_TO_TRAIL(room, leader, pointX, pointY)          \
    (room)->queue[(leader)->u.bro.queuePos].x = pointX;     \
    do                                                      \
    {                                                       \
        (room)->queue[(leader)->u.bro.queuePos].y = pointY; \
    } while (0)

/* Adds the way the leading bro has walked this frame to the trail, in quarter pixels. */
void bros_extend_trail(struct Room *room)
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

    if (!room->together)
        return;

    if (!room->backLeads)
    {
        other = room->back;
        mover = room->front;
    }
    else
    {
        mover = room->back;
        other = room->front;
    }

    if (other->moveMode)
        return;

    if (room->forceQueue || mover->posX != mover->prev.posX || mover->posY != mover->prev.posY ||
        obj_compare_depth(mover, other) < 0)
    {
        dx = mover->posX - mover->prev.posX;
        dy = mover->posY - mover->prev.posY;

        if (dx <= 0)
        {
            stepX = 0;
            if (dx < 0)
                stepX = -FIXED(0.25);
        }
        else
        {
            stepX = FIXED(0.25);
        }

        if (dy <= 0)
        {
            stepY = 0;
            if (dy < 0)
                stepY = -FIXED(0.25);
        }
        else
        {
            stepY = FIXED(0.25);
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

            ADD_TO_TRAIL(room, mover, x, y);
            mover->u.bro.queuePos++;
        }

        mover->u.bro.queueing = 1;
        room->forceQueue = 0;
    }
    else
    {
        mover->u.bro.queueing = 0;
    }
}

/* The bros walk together again. If the one behind is not at his place, he first walks there, or stands there
 * at once with atOnce. */
void bros_join(struct Room *room, u32 atOnce)
{
    struct FieldObj *follower;
    struct FieldObj *anchor;
    s32 spotX;
    s32 spotY;
    u8 spotAngle;
    s32 spacing;

    if (room->together)
        return;

    follower = room->back;
    anchor = room->front;

    anchor->solidToBros = 0;
    anchor->touchable = 0;
    anchor->stoppedByBros = 0;

    follower->solidToBros = 0;
    follower->touchable = 0;
    follower->stoppedByBros = 0;
    spotX = anchor->posX;
    spotY = anchor->posY;
    spotAngle = DIR8_HEADING(anchor->dir ^ 4);
    spacing = room->followDistance;
    spotX += gSineTable[spotAngle] * spacing / SINE_ONE;
    spotY -= gCosineTable[spotAngle] * spacing / SINE_ONE;

    if (room->pairMove == PAIR_MOVE_NONE)
        room->maySwitch = 1;
    else
        room->maySwitch = 0;

    if (atOnce == 0 && (spotX >= follower->posX + ONE_PIXEL || spotX <= follower->posX - ONE_PIXEL ||
                        spotY >= follower->posY + ONE_PIXEL || spotY <= follower->posY - ONE_PIXEL))
    {
        obj_start_straight_move(follower, MOVE_BY_SPEED, 0, spotX / 256, spotY / 256, 0, follower->moveSpeed);
        follower->moveStopsAtTiles = 1;
        follower->moveStopsAtObjs = 1;
        anchor->u.bro.busy = 1;

        room->phase = ROOM_BROS_JOIN;
    }
    else
    {
        follower->posX = follower->prev.posX = spotX;
        follower->posY = follower->prev.posY = spotY;
        follower->posZ = follower->prev.posZ = anchor->posZ;
        follower->zOffset = follower->prev.zOffset = anchor->zOffset;

        anchor->speedX = 0;
        anchor->speedY = 0;
        room->together = 1;
        bros_line_up(room, 0);
    }
}

/* Is the tile behind the one in front a passage that only mini Mario (underground 0) or the buried Luigi (1)
 * fits through? */
bool front_bro_at_passage(struct Room *room, u32 underground)
{
    struct FieldObj *front;
    s32 facing;
    s32 x;
    s32 y;
    struct MapTile *tile;

    front = room->front;
    facing = front->heading >> 5;
    if (!is_even(facing))
        return false;

    x = front->prev.posX;
    y = front->prev.posY;

    switch (facing)
    {
    case DIR8_UP:
        y += PIXELS(1);
        break;
    case DIR8_RIGHT:
        x -= front->tileBoxWidth >> 1;
        break;
    case DIR8_DOWN:
        y -= front->tileBoxDepth;
        break;
    case DIR8_LEFT:
        x += (front->tileBoxWidth >> 1) - PIXELS(1);
        break;
    }

    tile = field_map_tile_at(room->map, TO_CELL(x), TO_CELL(y));

    if (underground == 0)
    {
        if (tile->kind == TILE_KIND_MINI_PASSAGE)
            return true;
    }
    else if (tile->kind == TILE_KIND_LEDGE || tile->kind == TILE_KIND_LEDGE_SHOTS_PASS)
    {
        return true;
    }

    return false;
}

/* The bros walk on their own from now on. */
void bros_part(struct Room *room, u8 switching, u8 shrinksOtherButton, u8 joinsOnLeave)
{
    if (room->together)
    {
        if (room->pairMove == PAIR_MOVE_DASH || room->pairMove == PAIR_MOVE_SYNC ||
            room->pairMove == PAIR_MOVE_SURF)
        {
            bros_set_pair_move(room, PAIR_MOVE_NONE, 0);
        }

        room->together = 0;
        room->switching = switching;
        room->joinsOnLeave = joinsOnLeave;
        room->maySwitch = 1;
        room->shrinksOtherButton = shrinksOtherButton;

        room->front->stoppedByBros = room->front->touchable = room->front->solidToBros = 0;
        room->back->stoppedByBros = room->back->touchable = room->back->solidToBros = 0;

        room->back->sprite->animSpeed = ANIM_SPEED(1);
        room->back->u.bro.button->savedPosB[0] = room->back->u.bro.button->listPos[0];
        room->back->u.bro.button->listPos[0] = 0;
        bro_update_button(room, room->back, 0, 0);
    }
}

/* The bros change places: they walk past each other, or are put there at once. */
void bros_change_places(struct Room *room, s32 mode)
{
    u32 copyPos = 1;

    bros_update_buttons(room, 1);
    room->front->u.bro.busy = 1;
    room->back->u.bro.busy = 1;
    room->front->followsFloor = room->back->followsFloor = 1;

    if (mode == 0)
    {
        room->front->state = OBJ_STATE_WALK;
        room->back->state = OBJ_STATE_WALK;

        obj_start_straight_move(room->front, MOVE_BY_SPEED, 0, TO_PIXELS(room->back->posX),
                                TO_PIXELS(room->back->posY), 0, FIXED(2) >> ROOM_UNDERWATER_U32(room));
        room->front->moveStopsAtObjs = 1;
        room->front->moveStopsAtTiles = 1;

        obj_start_straight_move(room->back, MOVE_BY_SPEED, 0, TO_PIXELS(room->front->posX),
                                TO_PIXELS(room->front->posY), 0, FIXED(2) >> room->underwater);
        room->back->moveStopsAtObjs = 1;
        room->back->moveStopsAtTiles = 1;
        room->iconSwap = 1;
    }
    else
    {
        s32 x = room->front->posX;
        s32 y = room->front->posY;
        s32 z = room->front->posZ;

        obj_place(room->front, room->back->posX, room->back->posY, room->back->posZ, copyPos, 0);
        obj_place(room->back, x, y, z, copyPos, 0);
    }

    room->savedCameraFollows = room->cameraFollows;

    if (room->cameraFollows && room->cameraTarget == room->leader)
    {
        room->cameraFollows = 0;
        room->cameraTarget ^= 1;
    }

    room->together = 0;
    room->switching = 1;
    room->changingPlaces = 1;
}

/* Makes the bro who was behind the leader. */
void bros_switch_leader(struct Room *room)
{
    u32 savedMid8;

    room->leader ^= 1;
    room->changingPlaces = 0;
    room->together = 1;
    room->switching = 0;
    room->cameraFollows = room_saved_camera_follows(room);
    gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)] = room->leader;
    gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_CAMERA_TARGET)] = room->cameraTarget;

    room->front = room->entries[room->leader];
    room->back = room->entries[room->leader ^ 1];

    room->front->u.bro.button->key = A_BUTTON;
    room->front->u.bro.button->switchKey = R_BUTTON;
    room->back->u.bro.button->key = B_BUTTON;
    room->back->u.bro.button->switchKey = L_BUTTON;

    savedMid8 = room->front->u.bro.queuePos;
    room->front->u.bro.queuePos = room->back->u.bro.queuePos;
    room->back->u.bro.queuePos = savedMid8;
    room->front->u.bro.leads = 1;
    room->back->u.bro.leads = 0;

    room->front->moveStopsAtObjs = room->front->moveStopsAtTiles = room->back->moveStopsAtObjs =
        room->back->moveStopsAtTiles = 0;
    room->front->state = OBJ_STATE_TURN_WALK;
    room->back->state = OBJ_STATE_TURN_WALK;

    room->front->prev.posX = room->front->posX;
    room->front->prev.posY = room->front->posY;
    room->back->prev.posX = room->back->posX;
    room->back->prev.posY = room->back->posY;
    room->front->u.bro.busy = 0;
    room->back->u.bro.busy = 0;

    bro_update_button(room, room->front, 0, 0);
    bro_update_button(room, room->back, 1, 0);
    room->zones[0] = room->zones[1] = NULL;
}

/* While the bros are apart: the player takes over the other bro. If he is in this room the camera pans to
 * him, otherwise his room is loaded. */
void room_switch_bro(struct Room *room, s32 mode)
{
    s32 camX;
    s32 camY;

    bros_update_buttons(room, 1);
    room->front->u.bro.busy = 1;
    room->back->u.bro.busy = 1;

    if (room->leftBro == NO_BRO_LEFT)
    {
        if (mode == 0)
        {
            s32 floor;
            u8 *margin;

            if (room->back->linkIndex != -1)
            {
                struct FieldObj *standOn = room->entries[room->back->linkIndex];

                floor = standOn->posZ + standOn->zOffset;
            }
            else
            {
                floor = room->back->posZ;
            }

            camX = TO_PIXELS(room->back->posX) - SCREEN_WIDTH / 2;
            camY = (room->back->posY - floor) / 256;

            if (room->back->jumpFrame != -1)
                margin = &room->followBottom;
            else
                margin = &room->jumpFollowBottom;

            room_start_scroll(room, 1, 0, camX, camY - *margin, FIXED(12));
        }
        else
        {
            camera_jump_to_entry(room, room->cameraTarget ^ 1, 0);
        }

        room->phase = ROOM_SWITCH_LEADER;
    }
    else
    {
        u32 step = 1;

        if (mode == 0)
            step = 16;
        room_start_fade(room, FADE_OUT, step, RGB_BLACK, ALL_PALETTES, ALL_PALETTES);
        room->front->stoppedByTiles = 0;
        room->front->followsFloor = 0;
        room->noContacts = 1;

        room->phase = ROOM_SWITCH_ROOM;
    }
}

extern const u16 gHammerColors[];

extern const s8 gEnterRoomSpeeds[];

static inline void bro_set_swim_sprite(struct FieldObj *sub)
{
    u16 id;

    if (sub->index == 0)
    {
        if (sub->u.bro.mini)
            id = BRO_SPRITE_MINI_MARIO_SWIM;
        else
            id = BRO_SPRITE_MARIO_SWIM;
    }
    else
    {
        id = BRO_SPRITE_LUIGI_SWIM;
    }

    bro_set_sprite(sub, id);
}

/* Leaves the room when the bro steps into an exit (and has not just come out of it). Returns true if so. */
bool bro_check_exit(struct Room *room, struct FieldObj *bro, u8 engage, u8 grounded, BoolArg useDirArg)
{
    struct RoomExit *exit;
    bool useDir = useDirArg.value;

    if (room->phase >= ROOM_ENTER && room->phase <= ROOM_PLAY && (!room->suspended && !room->noContacts) &&
        bro->moveMode == 0)
    {
        exit =
            bro_find_exit(bro, room->exits, &room->exitOffsetX, &room->exitOffsetY, (bool)grounded, useDir);
        room->exit = exit;
        if (exit != NULL)
        {
            bro->u.bro.inZone = 1;

            if (!bro->u.bro.wasInZone && engage && room->phase == ROOM_PLAY)
            {
                bro_restore_action_set(room->front);
                bro_restore_action_set(room->back);
                if (room->together && obj_compare_depth(bro, bro->u.bro.partner) != 0)
                {
                    room->backWaits = 1;
                    room->timer = 60;
                }

                room_start_fade(room, FADE_OUT, 16, RGB_BLACK, ALL_PALETTES, ALL_PALETTES);
                room->front->u.bro.busy = 1;
                room->back->u.bro.busy = 1;
                room->phase = ROOM_CHANGE_ROOM;
                return true;
            }
        }
    }

    return false;
}

/* Puts the bros one step outside the exit they came through and lets them walk in, at the speed of what they
 * are doing. The dash slows down by itself. */
void bros_enter_room(struct Room *room)
{
    s32 speed;
    s32 moveX;
    s32 moveY;
    s32 moveZ;

    if (room->pairMove == PAIR_MOVE_SURF && room_turned(room))
        return;

    moveZ = 0;
    room_back(room)->hasShadow = room->front->hasShadow = 0;

    if (room->pairMove == PAIR_MOVE_DASH)
    {
        s32 step = FIXED(4) >> room->underwater;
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
                    step -= FIXED(1) >> room->underwater;
                count = 0;
            }
        }

        speed /= 256;
        room->dashesIn = 1;
        room->back->walkSpeed = room->front->walkSpeed = room->back->moveSpeed = room->front->moveSpeed =
            FIXED(4) >> room->underwater;
    }
    else
    {
        if (room->front->u.bro.mini)
            speed = FIXED(0.125);
        else if (room->front->u.bro.waterFilled)
            speed = FIXED(0.0625);
        else if (room->front->u.bro.underground)
            speed = FIXED(0.0625);
        else if (room->front->u.bro.inBarrel)
            speed = FIXED(0.0625);
        else
            speed = gEnterRoomSpeeds[room->pairMove];

        if (room->underwater)
            speed /= 2;
        if (speed > FIXED(0.125))
            speed = FIXED(0.125);
    }

    switch (room->enterDir)
    {
    case DIR8_UP:
        moveX = 0;
        moveY = -speed;
        if (room->front->slopeDir == SLOPE_RISES_BACK)
            moveZ = moveY;
        break;

    case DIR8_DOWN:
        moveX = 0;
        moveY = speed;
        if (room->front->slopeDir == SLOPE_RISES_BACK)
            moveZ = moveY;
        break;

    case DIR8_RIGHT:
        moveX = speed;
        moveY = 0;

        if (room->front->slopeDir == SLOPE_RISES_RIGHT)
            moveZ = moveX;
        else if (room->front->slopeDir == SLOPE_RISES_LEFT)
            moveZ = -moveX;
        break;

    case DIR8_LEFT:
        moveX = -speed;
        moveY = 0;

        if (room->front->slopeDir == SLOPE_RISES_RIGHT)
            moveZ = moveX;
        else if (room->front->slopeDir == SLOPE_RISES_LEFT)
            moveZ = -moveX;
        break;
    }

    room->front->posX -= moveX * 256;
    room->front->posY -= moveY * 256;
    room->front->posZ -= moveZ * 256;

    if (room->pairMove != PAIR_MOVE_SURF)
        bro_settle_on_tiles(room->front, 1, 0);

    room->front->prev.posX = room->front->posX;
    room->front->prev.posY = room->front->posY;
    room->front->prev.posZ = room->front->posZ;
    room->front->prev.zOffset = room->front->zOffset;
    room->front->slopeDir = room->front->layers = room->front->prev.slopeDir = room->front->prev.layers = 0;

    if (room->pairMove == PAIR_MOVE_DASH)
    {
        room->timer = 4;
        room->back->action = room->front->action = BRO_DASH_SLOW_DOWN;
    }
    else
    {
        room->front->followsFloor = 0;
        obj_start_straight_move(room->front, MOVE_BY_FRAMES, 1, moveX, moveY, moveZ, 16);
    }

    if (room->pairMove != PAIR_MOVE_SURF)
    {
        if (room->together)
        {
            room->back->posX -= moveX * 256;
            room->back->posY -= moveY * 256;
            room->back->posZ -= moveZ * 256;

            bro_settle_on_tiles(room->back, 1, 0);
            room->back->prev.posX = room->back->posX;
            room->back->prev.posY = room->back->posY;
            room->back->prev.posZ = room->back->posZ;
            room->back->prev.zOffset = room->back->zOffset;
            room->back->slopeDir = room->back->layers = room->back->prev.slopeDir = room->back->prev.layers =
                0;

            if (room->pairMove <= PAIR_MOVE_BARREL)
            {
                room->back->followsFloor = 0;
                obj_start_straight_move(room->back, MOVE_BY_FRAMES, 1, moveX, moveY, moveZ, 16);
            }
        }

        bros_line_up(room, 0);
    }

    if (room->pairMove == PAIR_MOVE_NONE && room->underwater && room->front->zOffset > 0)
    {
        if (room->front->zOffset < ONE_PIXEL)
        {
            if (room->front->active)
                room->front->zOffset = 0;

            if (room->together && room->back->active)
                room->back->zOffset = 0;
        }
        else
        {
            if (room->front->active)
            {
                bro_set_swim_sprite(room->front);
                room->front->state = OBJ_STATE_TURN_STILL;
            }

            if (room->together && room->back->active)
            {
                bro_set_swim_sprite(room->back);
                room->back->state = OBJ_STATE_TURN_STILL;
            }
        }
    }

    if (room->backWaits)
        room->iconsForce = ICONS_STAY_AWAY;
}

/* One frame of the walk into the room. The one behind can start later (Room.backWaits). */
void bros_step_entering(struct Room *room)
{
    if (!room->entering)
        return;

    room->front->stoppedByTiles = 0;
    obj_step_move(room->front, room->entries);
    obj_check_move_end(room->front);

    if (!room->backWaits && room->together)
    {
        room->back->stoppedByTiles = 0;
        obj_step_move(room->back, room->entries);
        obj_check_move_end(room->back);
    }

    if (room->together)
    {
        room->entering = obj_move_running(room->back);

        if (room->backWaits)
        {
            room->timer--;
            if (room->timer == 0)
                room->backWaits = 0;
        }
    }
    else
    {
        room->entering = obj_move_running(room->front);
    }

    if (!room->entering)
    {
        if (!room->underwater)
        {
            room->front->posZ += room->front->zOffset;
            room->front->zOffset = 0;
            room->front->prev.posZ += room->front->prev.zOffset;
            room->front->prev.zOffset = 0;
        }

        room->front->u.bro.offMap = 0;
        room->front->stoppedByTiles = 1;
        room->front->followsFloor = 1;

        if (room->together)
        {
            if (!room->underwater)
            {
                room->back->posZ += room->back->zOffset;
                room->back->zOffset = 0;
                room->back->prev.posZ += room->back->prev.zOffset;
                room->back->prev.zOffset = 0;
            }

            room->back->u.bro.offMap = 0;
            room->back->stoppedByTiles = 1;
            room->back->followsFloor = 1;
            bros_line_up(room, 0);
        }

        room->back->hasShadow = room->front->hasShadow = 1;
        room->iconsForce = ICONS_WITH_KEYS;
    }
    else
    {
        bros_check_on_map(room);
    }
}

/* Are the bros still outside the map? There is no floor there. */
void bros_check_on_map(struct Room *room)
{
    struct FieldObj *bro;
    s32 pixelX;
    s32 pixelY;

    bro = room->front;
    pixelX = TO_PIXELS(bro->posX);
    pixelY = TO_PIXELS(bro->posY - bro->posZ - bro->zOffset);
    if (pixelX < 0 || pixelY < 0 || pixelX >= room->mapWidth || pixelY >= room->mapHeight)
    {
        room->front->u.bro.offMap = 1;
    }
    else
    {
        bro->followsFloor = (room_underwater(room) ^ 1);
        room->front->u.bro.offMap = 0;
    }

    if (room->together)
    {
        bro = room->back;
        pixelX = TO_PIXELS(bro->posX);

        /* BUG: the zOffset of the other bro */
        pixelY = TO_PIXELS(bro->posY - bro->posZ - room->front->zOffset);
        if (pixelX < 0 || pixelY < 0 || pixelX >= room->mapWidth || pixelY >= room->mapHeight)
        {
            room->back->u.bro.offMap = 1;
        }
        else
        {
            bro->followsFloor = (room_underwater(room) ^ 1);
            room->back->u.bro.offMap = 0;
        }
    }
}

static inline u32 best_hammers(void)
{
    u32 level;

    GET_BEST_HAMMERS(level)
    return level;
}

/* Colours the hammers of both bros after the best one they have. */
void room_set_hammer_color(struct Room *room)
{
    s32 index;
    u16 entry;
    struct ObjListHead *ctx;

    index = best_hammers();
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
