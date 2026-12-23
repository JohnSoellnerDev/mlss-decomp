/* Luigi under the ground and in a barrel: getting in and out, and what Mario does meanwhile. */

#include "global.h"
#include "field/bros.h"
#include "struct/bean_spot.h"
#include "struct/room.h"
#include "struct/field_obj.h"
#include "struct/vtable.h"
#include "struct/sprite.h"
#include "field/map_loader.h"
#include "hero/hero_follow.h"
#include "scene/scene_sprites.h"
#include "text/text_window.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "system/agb_main.h"
#include "field/obj_motion.h"
#include "struct/stack_arg.h"
#include "field/pair_moves.h"
#include "field/pair_state_4d_64.h"
#include "field/pair_steps.h"
#include "gfx/sprite_parts.h"
#include "menu/item_use.h"
#include "struct/game_vars.h"
#include "scene/obj_blocks.h"
#include "field/obj_collision.h"
#include "field/obj_settle_on_tiles.h"
#include "scene/entity_update.h"
#include "scene/scene_obj_state.h"
#include "field/obj_move.h"
#include "globals.h"
#include "struct/bro_button.h"
#include "struct/map_tile.h"
#include "struct/bro_sprite.h"

/* drop_roll, called here as if it took and returned these types */
#define DROP_ROLL ((u16 (*)(u32 index, u32 blockKind, u32 bro))drop_roll)

/* The buried bro jumps out of the ground. A bean hidden right there is dug up: its spot is marked as emptied
 * in the save, and it is given to him. */
void bro_dig_out(struct Room *room, struct FieldObj *bro)
{
    u32 spotIndex;
    struct BeanSpot *spot;
    u32 drop;
    u16 item;
    u8 given;
    u32 count;
    u32 tableHigh;

    bros_stop(room, 1, 1);
    bro->u.bro.underground = 0;
    bro->passesHardFloor = 1;
    bro->passesLedges = 1;
    bro->action = BRO_DIG_OUT;
    bro->u.bro.busy = 1;
    if (room->together)
    {
        if (bro->u.bro.leads)
            bros_update_buttons(room, 2);
        bro->u.bro.partner->u.bro.busy = 1;
    }
    bro->u.bro.drawnBelowAll = 0;
    bro->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(bro, BRO_SPRITE_LUIGI_DIG_OUT);
    bro->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    bro->sprite->animSpeed = room->animSpeed << room->fastMoves;
    room->inAction = 1;
    play_sound(SOUND_DIG, -1);
    if (room->fastMoves)
        return;

    /* -1: none; bit 7 set: there is one near him but not right there */
    spotIndex = room_find_bean_spot(room, bro);
    if (spotIndex != -1 && !(spotIndex & 0x80))
    {
        spot = &room->beanSpots[spotIndex];
        spot->dug = 1;
        /* the item in bits 0-3, bit 4: he gets it, how many in bits 5-11 */
        tableHigh = spot->data[7] << 8;
        drop = DROP_ROLL(spot->data[6] | tableHigh, spot->data[0], bro->index);
        item = drop & 0xF;
        given = (drop >> 4) & 1;
        count = (drop >> 5) & 0x7F;
        room_show_popup(room, CELLS(spot->tileX) + PIXELS(8), CELLS(spot->tileY) - PIXELS(8),
                        spot->tileZ << 11, PIXELS(12), item, given, (u8)1);
        room_build_item_message(room, 1, item, count, bro->sprite->y <= 0x3F);
        if (given)
        {
            set_flag(gGameVars->roomFlags, NULL, FLAG_BLOCK_HIT(spot->flagId), 1);
            if (!spot->hidden)
            {
                struct MapTile *tile = field_map_tile_at(room->map, spot->tileX, spot->tileY);
                field_map_make_change_group(room->map, tile->layers);
            }
        }
    }
    /* what stands on him is thrown up */
    if (bro->u.bro.blockIndex != -1)
    {
        struct FieldObj *above = room->entries[bro->u.bro.blockIndex];
        if (above->type == FIELD_OBJ_ENEMY)
        {
            enemy_start_toss(above);
            bro_attach_hit_star(bro);
        }
        else
            obj_jump_to_height(above, 0x30, -1, room->walkSpeed);
    }
}

/* Mario jumps onto the buried Luigi, who comes out of the ground. */
void bros_start_buried_jump(struct Room *room)
{
    bros_stop(room, 1, 1);
    BACK_BRO_NOTE_RETURN(room);
    BROS_SET_ACTION(room, BRO_BURIED_JUMP_ON_UP);
    BROS_ENGAGE(room);
    BACK_BRO_JUMP_ONTO_FRONT(room, TO_PIXELS(room->front->posZ - room->back->posZ) + 20, 12);
    room->inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

extern u16 gBuryHammerHeights[];

/* One frame with Luigi in the ground: the blow, the walk of the one above ground, and coming out
 * again. */
void bros_step_bury(struct Room *room)
{
    switch (room->front->action)
    {
    case BRO_BURY_SWING:
        obj_step_jump(room->back);
        BACK_BRO_STAY_ABOVE_FRONT(room);
        /* he sinks in with the blows of the hammer */
        if (room->back->sprite->frameTime == room->animSpeed)
        {
            if (room->back->sprite->frame == 3)
            {
                room->front->state = OBJ_STATE_TURN_PLAY;
                bro_set_sprite(room->front, BRO_SPRITE_LUIGI_HAMMERED_IN);
            }
            if (room->back->sprite->frame == 6)
            {
                room->front->state = OBJ_STATE_TURN_WALK;
                bro_set_sprite(room->front, BRO_SPRITE_LUIGI_BURIED);
                room->front->u.bro.drawnBelowAll = 1;
            }
            room->front->sprite->scaleY = gBuryHammerHeights[room->back->sprite->frame];
        }
        if (!room->back->sprite->flags.bits.animDone)
            break;
        room->timer = 20;
        sprite_set_anim(room->back->sprite, room->back->sprite->anim + 5, 0, NULL, 0);
        BROS_SET_ACTION(room, BRO_BURY_PAUSE);
        break;
    case BRO_BURY_PAUSE:
        if (--room->timer != 0)
            break;
        room->back->state = OBJ_STATE_TURN_WALK;
        bro_set_sprite(room->back, BRO_SPRITE_MARIO);
        BROS_SET_WALK_SPEED(room, room->walkSpeed >> room->underwater);
        room->back->shadowOnGround = 0;
        room->front->sprite->scaleY = 0x100;
        room->back->followsFloor = 0;
        if (!room->noCombos)
            BACK_BRO_WALK_TO_FRONT(room, TO_PIXELS(room->front->posZ), room->walkSpeed);
        BROS_SET_ACTION(room, BRO_BURY_BACK);
        break;
    case BRO_BURY_BACK:
        if ((bro_is_stuck(room, room->back) == 0 && room->back->zOffset == 0) ||
            obj_move_running(room->back) == 0)
        {
            BRO_STOP_ON_PIXEL(room->back);
            BROS_SET_ACTION(room, ACTION_STAND);
            BROS_RELEASE(room);
            BRO_STAND_ON_FLOOR(room->back);
            room->flying = 0;
            room->inAction = 0;
            BROS_SET_WALK_SPEED(room, 0x100 >> room->underwater);
            bros_line_up(room, 0);
            if (room->fastMoves)
                bro_dig_out(room, room->front);
        }
        else
        {
            BRO_WALK_ON(room, room->back);
        }
        break;
    case BRO_BURIED_JUMP_ON_UP:
    case BRO_BURIED_JUMP_ON_DOWN:
    case BRO_BURIED_JUMP_BLOCKED_UP:
    case BRO_BURIED_JUMP_BLOCKED_DOWN:
    case BRO_BURIED_JUMP_OFF_UP:
    case BRO_BURIED_JUMP_OFF_DOWN:
    {
        struct FieldObj *buried = room->front;
        if (buried->u.bro.underground)
        {
            bro_scan_objs_above(buried, &room->entries[2], room->entryCount - 2);
            if (bro_in_low_passage(buried) != 0 &&
                buried->u.bro.button->actionSet != ACTIONS_UNDERGROUND_TALK)
                buried->u.bro.button->blockReasons |= BLOCK_JUMP;
        }
        obj_step_jump(room->back);
        obj_step_move(room->back, room->entries);
        if (room->fastMoves)
        {
            obj_step_jump(room->back);
            obj_step_move(room->back, room->entries);
        }
        BRO_SETTLE_IN_ROOM(room, room->back);
        switch (room->back->action)
        {
        case BRO_BURIED_JUMP_ON_UP:
            if (room->back->speedZ < 0)
            {
                BROS_SET_ACTION(room, BRO_BURIED_JUMP_ON_DOWN);
            }
            if (HIT_ABOVE(room->back))
            {
                BROS_SET_ACTION(room, BRO_BURIED_JUMP_BLOCKED_DOWN);
                obj_end_move(room->back);
            }
            else if (room->back->objSides || room->back->tileSides)
            {
                BROS_SET_ACTION(room, BRO_BURIED_JUMP_BLOCKED_UP);
                obj_end_move(room->back);
            }
            break;
        case BRO_BURIED_JUMP_ON_DOWN:
            if (obj_move_running(room->back) != 0)
                break;
            BACK_BRO_JUMP_BACK(room, 20, 12);
            room->front->spriteOfsY = 0;
            room->back->shadowKind = SHADOW_SMALL;
            room->back->state = OBJ_STATE_WALK;
            BROS_SET_ACTION(room, BRO_BURIED_JUMP_OFF_UP);
            break;
        case BRO_BURIED_JUMP_BLOCKED_UP:
        case BRO_BURIED_JUMP_OFF_UP:
            if (room->back->speedZ < 0)
            {
                room->back->action++;
                room->front->action++;
            }
        case BRO_BURIED_JUMP_BLOCKED_DOWN:
        case BRO_BURIED_JUMP_OFF_DOWN:
        {
            struct FieldObj *front;
            struct FieldObj *back;
            s32 speed;

            if (room->back->zOffset > 0 && room->back->prev.standingOn == -1)
                break;
            BROS_SET_ACTION(room, ACTION_STAND);
            BROS_RELEASE(room);
            room->back->state = OBJ_STATE_TURN_WALK;
            obj_end_move(room->back);
            back = room->back;
            front = room->front;
            speed = 0x100 >> room->underwater;
            back->moveSpeed = front->moveSpeed = speed;
            back->walkSpeed = front->walkSpeed = speed;
            room->inAction = 0;
            bros_line_up(room, 0);
            if (room->fastMoves)
                bro_dig_out(room, room->front);
            break;
        }
        }
        break;
    }
    }
    if (room->front->action >= BRO_BURY_SWING && room->front->action <= BRO_BURY_PAUSE &&
        --room->soundTimer == 0)
        play_sound(SOUND_DIG, -1);
}

/* The bro gets into the barrel he touches; it disappears and he shows it instead. */
void bro_enter_barrel(struct Room *room, struct FieldObj *bro)
{
    obj_set_active(room->entries[bro->u.bro.blockIndex], 0);
    obj_set_visible(room->entries[bro->u.bro.blockIndex], 0);
    room->barrelIndex = bro->u.bro.blockIndex;
    bros_stop(room, 1, 1);
    bro->u.bro.button->actionSet = ACTIONS_BARREL;
    bro->action = BRO_BARREL_ENTER;
    bro->u.bro.busy = 1;
    if (room->together)
    {
        bro->u.bro.partner->u.bro.button->actionSet = ACTIONS_BARREL;
        bro->u.bro.partner->u.bro.busy = 1;
    }
    bro->u.bro.underground = 0;
    bro->u.bro.inBarrel = 1;
    bro->airborne = 0;
    bro->passesHardFloor = 1;
    bro->passesLedges = 1;
    bro->u.bro.onlyMeetsBoards = 1;
    room->inAction = 1;
    bro->u.bro.drawnBelowAll = 0;
    bro->posX = room->entries[bro->u.bro.blockIndex]->posX;
    bro->posY = room->entries[bro->u.bro.blockIndex]->posY;
    bro->u.bro.counter = 4;
    bro_set_sprite(bro, BRO_SPRITE_BARREL);
    room->pairMove = PAIR_MOVE_BARREL;
    bros_line_up(room, 0);
    play_sound(SOUND_DIG, -1);
}

/* The bro jumps out of his barrel, which breaks. */
void bro_break_barrel(struct Room *room, struct FieldObj *bro)
{
    bros_stop(room, 1, 1);
    bro->action = BRO_BARREL_BREAK;
    bro->u.bro.busy = 1;
    if (room->together)
    {
        if (bro->u.bro.leads)
        {
            bros_update_buttons(room, 2);
        }
        bro->u.bro.partner->u.bro.busy = 1;
    }
    bro_set_sprite(bro, BRO_SPRITE_LUIGI);
    obj_jump_to_height(bro, 24, DEFAULT_GRAVITY, room->walkSpeed);
    bro_attach_barrel_debris(bro);
    bro->u.bro.attached->animSpeed = room->animSpeed << room->fastMoves;
    room->inAction = 1;
    play_sound(SOUND_BARREL_BREAK, -1);
}

/* The one behind breaks the barrel of the other with the hammer. */
void bros_start_barrel_hammer(struct Room *room)
{
    bros_stop(room, 1, 1);
    BROS_SET_ACTION(room, BRO_BARREL_SWING);
    BROS_ENGAGE(room);
    room->back->airborne = 1;
    room->back->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->back, BRO_SPRITE_MARIO_HAMMER);
    room->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    room->back->shadowOnGround = 1;
    room->back->sprite->animSpeed = room->animSpeed << room->fastMoves;
    room->inAction = 1;
    play_sound(SOUND_HAMMER_SWING, -1);
}

/* The one behind jumps onto the barrel of the other. */
void bros_start_barrel_mount(struct Room *room)
{
    bros_stop(room, 1, 1);
    bro_set_sprite(room->front, BRO_SPRITE_BARREL);
    room->orderSwitched = 0;
    BACK_BRO_NOTE_RETURN(room);
    room->mountX = room->returnX - TO_PIXELS(room->front->posX);
    room->mountY = room->returnY - TO_PIXELS(room->front->posY);
    BROS_SET_BUTTONS(room, ACTIONS_BARREL_RIDE);
    BROS_SET_ACTION(room, BRO_BARREL_MOUNT_UP);
    BROS_ENGAGE(room);
    BACK_BRO_JUMP_ONTO_FRONT(room, TO_PIXELS(room->front->posZ - room->back->posZ) + 26, 10);
    room->inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

/* One frame of breaking the barrel with the hammer. */
void bros_step_barrel(struct Room *room)
{
    switch (room->front->action)
    {
    case BRO_BARREL_SWING:
        obj_step_jump(room->back);
        if (room->fastMoves)
            obj_step_jump(room->back);
        BACK_BRO_STAY_ABOVE_FRONT(room);
        if (room->back->sprite->frame != 3)
            break;
        if (room->back->sprite->frameTime > (u32)room->animSpeed)
            break;
        room->timer = 20;
        sprite_set_anim(room->back->sprite, room->back->sprite->anim + 10, 0, NULL, 0);
        bro_set_sprite(room->front, BRO_SPRITE_LUIGI);
        bro_attach_barrel_debris(room->front);
        BROS_SET_ACTION(room, BRO_BARREL_PAUSE);
        break;
    case BRO_BARREL_PAUSE:
        room->timer--;
        if (room->fastMoves)
            room->timer--;
        if (room->timer > 0)
            break;
        room->back->state = OBJ_STATE_TURN_WALK;
        bro_set_sprite(room->back, BRO_SPRITE_MARIO);
        room->back->shadowOnGround = 0;
        room->front->state = OBJ_STATE_TURN_WALK;
        sprite_delist(room->front->u.bro.attached);
        room->front->u.bro.onlyMeetsBoards = 0;
        room->back->followsFloor = 0;
        BROS_SET_WALK_SPEED(room, room->walkSpeed);
        if (!room->noCombos)
            BACK_BRO_WALK_TO_FRONT(room, TO_PIXELS(room->front->posZ), room->walkSpeed);
        BROS_SET_ACTION(room, BRO_BARREL_BACK);
        break;
    case BRO_BARREL_BACK:
        if ((bro_is_stuck(room, room->back) == 0 && room->back->zOffset == 0) ||
            obj_move_running(room->back) == 0)
        {
            BRO_STOP_ON_PIXEL(room->back);
            room->maySwitch = 1;
            room->pairMove = PAIR_MOVE_NONE;
            BRO_STAND_ON_FLOOR(room->back);
            room->inAction = 0;
            bros_line_up(room, 0);
            BROS_SET_BUTTONS(room, ACTIONS_NORMAL);
            BROS_SET_ACTION(room, ACTION_STAND);
            BROS_RELEASE(room);
            room->front->u.bro.inBarrel = 0;
            FRONT_BRO_RESTORE_BUTTON(room);
            bro_update_button(room, room->front, 0, 0);
        }
        else
        {
            BRO_WALK_ON(room, room->back);
        }
        break;
    case BRO_BARREL_HAND_CHARGE:
    case BRO_BARREL_HAND_THROW:
    case BRO_BARREL_HAND_FLAME:
    case BRO_BARREL_HAND_BACK:
        bros_step_hand_no_effect(room);
        break;
    }
}

/* The one on the barrel jumps back to where he stood before. */
void bros_start_barrel_dismount(struct Room *room)
{
    obj_jump_to_height(room->back, 4, BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
    obj_start_straight_move(room->back, MOVE_BY_FRAMES, 1, room->mountX, room->mountY, 0,
                            JUMP_FRAMES(room, 10));
    room->front->spriteOfsY = 0;
    room->back->hasShadow = 1;
    BROS_SET_ACTION(room, BRO_BARREL_DISMOUNT_UP);
    room->drawnInFront = 0;
    room->inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

extern const struct GlowStep gBarrelHandChargeSteps[];

/* One frame of getting onto the barrel, rolling it and getting off. */
void bros_step_barrel_ride(struct Room *room)
{
    switch (room->back->action)
    {
    case BRO_BARREL_MOUNT_UP:
    case BRO_BARREL_MOUNT_DOWN:
    case BRO_BARREL_BLOCKED_UP:
    case BRO_BARREL_BLOCKED_DOWN:
    case BRO_BARREL_DISMOUNT_UP:
    case BRO_BARREL_DISMOUNT_DOWN:
        obj_step_jump(room->back);
        obj_step_move(room->back, room->entries);
        break;
    case BRO_BARREL_RIDE:
    {
        u32 pad = (room->keys->held & DPAD_ANY) >> 4;
        u8 heading = gDpadHeadingTable[pad];
        if (heading != 0xFF)
            room->back->heading = heading;
        break;
    }
    }

    BRO_SETTLE_IN_ROOM(room, room->front);

    switch (room->back->action)
    {
    case BRO_HAMMER_SWING:
    {
        u32 anim;
        u32 frame;
        u32 stopAnim;
        if (bro_tool_hits_obj(room->back, TOOL_HAMMER, room->entries, room->entryCount) == 0)
        {
            if (bro_tool_hits_tile(room->back, TOOL_HAMMER) != 0)
                room->back->action =
                    (room->back->sprite->frame == 3) ? BRO_HAMMER_STOP_HIGH : BRO_HAMMER_STOP_LOW;
        }
        else
        {
            room->back->action = (room->back->sprite->frame == 3) ? BRO_HAMMER_HIT_HIGH : BRO_HAMMER_HIT_LOW;
        }
        if (room->back->sprite->flags.bits.animDone)
            room->back->action = BRO_HAMMER_STOP_LOW;
        if (room->back->action == BRO_HAMMER_SWING)
            break;
        /* the hammer comes back from where it is: high up in frame 3, else on the ground */
        anim = room->back->sprite->anim;
        frame = room->back->sprite->frame;
        stopAnim = anim + 5;
        if (frame == 3)
            stopAnim += 5;
        sprite_set_anim(room->back->sprite, stopAnim, 0, NULL, 0);
        room->back->u.bro.counter = 20;
        break;
    }
    case BRO_HAMMER_STOP_HIGH:
    case BRO_HAMMER_STOP_LOW:
    case BRO_HAMMER_HIT_HIGH:
    case BRO_HAMMER_HIT_LOW: /* what has been hit counts for one frame */
        if (room->back->action > BRO_HAMMER_STOP_LOW)
            room->back->action -= 2;
        if (room->back->u.bro.counter == 0)
            break;
        if (--room->back->u.bro.counter != 0)
            break;
        bro_end_hammer(room->back);
        room->back->action = BRO_BARREL_RIDE;
        room->front->u.bro.busy = 0;
        break;
    case BRO_HAND_CHARGE:
    {
        if (room->back->u.bro.counter < HAND_CHARGE_FRAMES)
        {
            const struct GlowStep *step;
            u32 i;

            room->back->u.bro.counter++;
            step = gBarrelHandChargeSteps;
            for (i = 0; i < 4; i++, step++)
            {
                if (step->frame == room->back->u.bro.counter)
                {
                    sprite_set_anim(room->back->u.bro.attached, step->anim, 0, NULL, 0);
                    if (room->back->u.bro.counter == HAND_CHARGE_FRAMES - 1)
                    {
                        sound_stop_song(HAND_SOUND_CHARGE(room->back));
                        play_sound(HAND_SOUND_READY(room->back), -1);
                    }
                }
            }
        }
        if (room->keys->held & room->back->u.bro.button->key)
            break;
        if (room->back->u.bro.counter < HAND_CHARGE_FRAMES)
        {
            bro_end_hand(room->back);
            room->back->action = BRO_BARREL_RIDE;
            room->front->u.bro.busy = 0;
            break;
        }
        sound_stop_song(HAND_SOUND_READY(room->back));
        room->back->action = BRO_HAND_THROW;
        OBJ_CALL(room->back, syncFacing, 1);
        room->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        play_sound(HAND_SOUND_THROW(room->back), -1);
        break;
    }
    case BRO_HAND_THROW:
        if (!room->back->sprite->flags.bits.animDone)
            break;
        if (bro_tool_hits_obj(room->back, TOOL_HAND, room->entries, room->entryCount) != 0 ||
            bro_tool_hits_tile(room->back, TOOL_HAND) != 0)
            room->back->u.bro.counter = 5;
        else
            room->back->u.bro.counter = 40;
        room->back->state = OBJ_STATE_STILL;
        room->back->action = BRO_HAND_FLAME;
        BRO_THROW_GLOW(room->back);
        break;
    case BRO_HAND_FLAME:
        if (room->back->u.bro.attached->anim == GLOW_THROWN &&
            room->back->u.bro.attached->flags.bits.animDone)
            sprite_set_anim(room->back->u.bro.attached, GLOW_OUT, 0, NULL, 0);
        if (room->back->u.bro.counter == 0)
            break;
        if (--room->back->u.bro.counter != 0)
            break;
        bro_end_hand(room->back);
        room->back->action = BRO_BARREL_RIDE;
        room->front->u.bro.busy = 0;
        break;
    }

    BRO_SETTLE_IN_ROOM(room, room->back);

    switch (room->back->action)
    {
    case BRO_BARREL_MOUNT_UP:
        if (room->back->speedZ < 0)
        {
            BROS_SET_ACTION(room, BRO_BARREL_MOUNT_DOWN);
        }
        if (HIT_ABOVE(room->back))
        {
            BROS_SET_ACTION(room, BRO_BARREL_BLOCKED_DOWN);
            obj_end_move(room->back);
        }
        else if (room->back->objSides || room->back->tileSides)
        {
            BROS_SET_ACTION(room, BRO_BARREL_BLOCKED_UP);
            obj_end_move(room->back);
        }
        break;
    case BRO_BARREL_MOUNT_DOWN:
        if (OBJ_Z(room->back) <= OBJ_Z(room->front) + PIXELS(22))
            room->back->zOffset = OBJ_Z(room->front) + PIXELS(22) - room->back->posZ;
        if (obj_move_running(room->back) != 0)
            break;
        obj_reset_jump(room->back);
        room->back->zOffset = room->front->zOffset + PIXELS(23);
        room->inAction = 0;
        room->back->hasShadow = 0;
        room->drawnInFront = 2;
        BROS_SET_ACTION(room, BRO_BARREL_RIDE);
        break;
    case BRO_BARREL_RIDE:
        room->back->posX += room->front->posX - room->front->prev.posX;
        room->back->posY += room->front->posY - room->front->prev.posY;
        room->back->posZ += room->front->posZ - room->front->prev.posZ;
        room->back->zOffset += room->front->zOffset - room->front->prev.zOffset;
        if (room->phase != ROOM_PLAY)
            break;
        if (room_test_keys(room, KEYS_FRONT_BUTTON))
            play_buzzer(room);
        if (!room_test_keys(room, KEYS_BACK_BUTTON))
            break;
        switch (room->back->u.bro.button->action)
        {
        case BUTTON_HAMMER:
            bro_swing_hammer(room->back, ROOM_UNDERWATER(room));
            room->front->u.bro.busy = 1;
            break;
        case BUTTON_HAND:
            bro_charge_hand(room->back);
            room->front->u.bro.busy = 1;
            break;
        case BUTTON_DISMOUNT_BARREL:
            bros_start_barrel_dismount(room);
            break;
        }
        break;
    case BRO_BARREL_BLOCKED_UP:
    case BRO_BARREL_DISMOUNT_UP:
        if (room->back->speedZ < 0)
        {
            room->back->action++;
            room->front->action++;
        }
    case BRO_BARREL_BLOCKED_DOWN:
    case BRO_BARREL_DISMOUNT_DOWN:
        if (!room->orderSwitched && obj_compare_depth(room->back, room->front) != 0)
        {
            BACK_BRO_UNDO_STEP(room);
            obj_end_move(room->back);
            room->orderSwitched = 1;
        }
        if (room->back->zOffset > 0 && room->back->prev.standingOn == -1)
            break;
        obj_end_move(room->back);
        obj_reset_jump(room->back);
        BROS_SET_BUTTONS(room, ACTIONS_BARREL);
        BROS_SET_ACTION(room, ACTION_STAND);
        BROS_RELEASE(room);
        room->back->state = OBJ_STATE_TURN_WALK;
        bro_set_sprite(room->front, BRO_SPRITE_LUIGI_BARREL);
        room->inAction = 0;
        bros_line_up(room, 0);
        if (room->fastMoves)
            bro_break_barrel(room, room->front);
        else
            bro_update_button(room, room->back, 1, 0);
        break;
    }
}
