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

u16 drop_roll(u32 item, u32 kind, u32 group);

/* The buried bro jumps out of the ground. A bean hidden right there is dug up: its spot is marked as emptied
 * in the save, and it is given to him. */
void bro_dig_out(struct Room *room, struct FieldObj *bro)
{
    u32 blockIndex;
    struct BeanSpot *block;
    u32 drop;
    u16 dropItem;
    u8 dropGiven;
    u32 dropCount;
    u32 indexHi;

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

    /* -1: no block; bit 7 set: near a block but not right under it */
    blockIndex = room_find_bean_spot(room, bro);
    if (blockIndex != -1 && !(blockIndex & 0x80))
    {
        block = &room->beanSpots[blockIndex];
        block->dug = 1;
        indexHi = block->data[7] << 8;
        drop = drop_roll(block->data[6] | indexHi, block->data[0], bro->index);
        dropItem = drop & 0xF;
        dropGiven = (drop >> 4) & 1;
        dropCount = (drop >> 5) & 0x7F;
        room_show_popup(room, CELLS(block->tileX) + 0x800, CELLS(block->tileY) - 0x800, block->tileZ << 11,
                        0xC00, dropItem, dropGiven, (u8)1);
        room_build_item_message(room, 1, dropItem, dropCount, bro->sprite->y <= 0x3F);
        if (dropGiven)
        {
            set_flag(gGameVars->roomFlags, NULL, block->flagId + 0x1360, 1);
            if (!block->hidden)
            {
                struct MapTile *tile = field_map_tile_at(room->map, block->tileX, block->tileY);
                field_map_make_change_group(room->map, tile->layers);
            }
        }
    }
    if (bro->u.bro.blockIndex != -1)
    {
        struct FieldObj *linked = room->entries[bro->u.bro.blockIndex];
        if (linked->type == FIELD_OBJ_ENEMY)
        {
            enemy_start_toss(linked);
            bro_attach_hit_star(bro);
        }
        else
            obj_jump_to_height(linked, 0x30, -1, room->walkSpeed);
    }
}

/* Mario jumps onto the buried Luigi, who comes out of the ground. */
void bros_start_buried_jump(struct Room *room)
{
    bros_stop(room, 1, 1);
    room->returnX = TO_PIXELS(room->back->posX);
    room->returnY = TO_PIXELS(room->back->posY);
    room->back->action = room->front->action = BRO_BURIED_JUMP_ON_UP;
    BROS_ENGAGE(room);
    obj_jump_to_height(room->back, TO_PIXELS(room->front->posZ - room->back->posZ) + 20,
                       BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
    obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, TO_PIXELS(room->front->posX),
                            TO_PIXELS(room->front->posY), 0, room->underwater ? 18 : 12);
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
        if (!room->noCombos &&
            room->back->posZ + room->back->zOffset < room->front->posZ + room->front->zOffset)
            room->back->zOffset = room->front->posZ + room->front->zOffset - room->back->posZ;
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
        room->back->action = room->front->action = BRO_BURY_PAUSE;
        break;
    case BRO_BURY_PAUSE:
        if (--room->timer != 0)
            break;
        room->back->state = OBJ_STATE_TURN_WALK;
        bro_set_sprite(room->back, BRO_SPRITE_MARIO);
        room->back->walkSpeed = room->front->walkSpeed = room->back->moveSpeed = room->front->moveSpeed =
            room->walkSpeed >> room->underwater;
        room->back->shadowOnGround = 0;
        room->front->sprite->scaleY = 0x100;
        room->back->followsFloor = 0;
        if (!room->noCombos)
            obj_start_straight_move(room->back, MOVE_BY_SPEED, 0, TO_PIXELS(room->front->posX),
                                    TO_PIXELS(room->front->posY), TO_PIXELS(room->front->posZ),
                                    room->walkSpeed);
        room->back->action = room->front->action = BRO_BURY_BACK;
        break;
    case BRO_BURY_BACK:
        if ((bro_is_stuck(room, room->back) == 0 && room->back->zOffset == 0) ||
            obj_move_running(room->back) == 0)
        {
            if (obj_move_running(room->back) == 1)
            {
                BRO_SNAP_TO_PIXEL(room->back);
            }
            obj_end_move(room->back);
            room->back->action = room->front->action = ACTION_STAND;
            room->back->u.bro.joined = room->front->u.bro.joined = 0;
            room->back->u.bro.busy = room->front->u.bro.busy = 0;
            room->back->airborne = 0;
            room->back->followsFloor = 1;
            room->back->u.bro.onTileCorners = 0;
            room->flying = 0;
            room->inAction = 0;
            room->back->walkSpeed = room->front->walkSpeed = room->back->moveSpeed = room->front->moveSpeed =
                0x100 >> room->underwater;
            bros_line_up(room, 0);
            if (room->fastMoves)
                bro_dig_out(room, room->front);
        }
        else
        {
            obj_step_move(room->back, room->entries);
            obj_check_move_end(room->back);
            bro_settle_on_floor(room->back, room->entries, 0, 0);
        }
        break;
    case BRO_BURIED_JUMP_ON_UP:
    case BRO_BURIED_JUMP_ON_DOWN:
    case BRO_BURIED_JUMP_BLOCKED_UP:
    case BRO_BURIED_JUMP_BLOCKED_DOWN:
    case BRO_BURIED_JUMP_OFF_UP:
    case BRO_BURIED_JUMP_OFF_DOWN:
    {
        struct FieldObj *ledger;
        ledger = room->front;
        if (ledger->u.bro.underground)
        {
            bro_scan_objs_above(ledger, &room->entries[2], room->entryCount - 2);
            if (bro_in_low_passage(ledger) != 0 &&
                ledger->u.bro.button->actionSet != ACTIONS_UNDERGROUND_TALK)
                ledger->u.bro.button->blockReasons |= BLOCK_JUMP;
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
                room->back->action = room->front->action = BRO_BURIED_JUMP_ON_DOWN;
            }
            if (HIT_ABOVE(room->back))
            {
                room->back->action = room->front->action = BRO_BURIED_JUMP_BLOCKED_DOWN;
                obj_end_move(room->back);
            }
            else if (room->back->objSides || room->back->tileSides)
            {
                room->back->action = room->front->action = BRO_BURIED_JUMP_BLOCKED_UP;
                obj_end_move(room->back);
            }
            break;
        case BRO_BURIED_JUMP_ON_DOWN:
            if (obj_move_running(room->back) != 0)
                break;
            obj_jump_to_height(room->back, 0x14, BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
            obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, room->returnX, room->returnY, 0,
                                    room->underwater ? 18 : 12);
            room->front->spriteOfsY = 0;
            room->back->shadowKind = 1;
            room->back->state = OBJ_STATE_WALK;
            room->back->action = room->front->action = BRO_BURIED_JUMP_OFF_UP;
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
            struct FieldObj *subA4;
            struct FieldObj *subB4;
            s32 move;

            if (room->back->zOffset > 0 && room->back->prev.standingOn == -1)
                break;
            room->back->action = room->front->action = ACTION_STAND;
            room->back->u.bro.joined = room->front->u.bro.joined = 0;
            room->back->u.bro.busy = room->front->u.bro.busy = 0;
            room->back->state = OBJ_STATE_TURN_WALK;
            obj_end_move(room->back);
            subB4 = room->back;
            subA4 = room->front;
            move = 0x100 >> room->underwater;
            subB4->moveSpeed = subA4->moveSpeed = move;
            subB4->walkSpeed = subA4->walkSpeed = move;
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
    obj_jump_to_height(bro, 0x18, 0x75, room->walkSpeed);
    bro_attach_barrel_debris(bro);
    bro->u.bro.attached->animSpeed = room->animSpeed << room->fastMoves;
    room->inAction = 1;
    play_sound(SOUND_BARREL_BREAK, -1);
}

/* The one behind breaks the barrel of the other with the hammer. */
void bros_start_barrel_hammer(struct Room *room)
{
    bros_stop(room, 1, 1);
    room->back->action = room->front->action = BRO_BARREL_SWING;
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
    room->returnX = TO_PIXELS(room->back->posX);
    room->returnY = TO_PIXELS(room->back->posY);
    room->mountX = room->returnX - TO_PIXELS(room->front->posX);
    room->mountY = room->returnY - TO_PIXELS(room->front->posY);
    room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_BARREL_RIDE;
    room->back->action = room->front->action = BRO_BARREL_MOUNT_UP;
    BROS_ENGAGE(room);
    obj_jump_to_height(room->back, TO_PIXELS(room->front->posZ - room->back->posZ) + 26,
                       BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
    obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, TO_PIXELS(room->front->posX),
                            TO_PIXELS(room->front->posY), 0, room->underwater ? 16 : 10);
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
        if (!room->noCombos &&
            room->back->posZ + room->back->zOffset < room->front->posZ + room->front->zOffset)
            room->back->zOffset = room->front->posZ + room->front->zOffset - room->back->posZ;
        if (room->back->sprite->frame != 3)
            break;
        if (room->back->sprite->frameTime > (u32)room->animSpeed)
            break;
        room->timer = 20;
        sprite_set_anim(room->back->sprite, room->back->sprite->anim + 10, 0, NULL, 0);
        bro_set_sprite(room->front, BRO_SPRITE_LUIGI);
        bro_attach_barrel_debris(room->front);
        room->back->action = room->front->action = BRO_BARREL_PAUSE;
        break;
    case BRO_BARREL_PAUSE:
    {
        u16 timer = room->timer;

        room->timer = timer - 1;
        if (room->fastMoves)
            room->timer = timer - 2;
        if (room->timer > 0)
            break;
        room->back->state = OBJ_STATE_TURN_WALK;
        bro_set_sprite(room->back, BRO_SPRITE_MARIO);
        room->back->shadowOnGround = 0;
        room->front->state = OBJ_STATE_TURN_WALK;
        sprite_delist(room->front->u.bro.attached);
        room->front->u.bro.onlyMeetsBoards = 0;
        room->back->followsFloor = 0;
        room->back->walkSpeed = room->front->walkSpeed = room->back->moveSpeed = room->front->moveSpeed =
            room->walkSpeed;
        if (!room->noCombos)
            obj_start_straight_move(room->back, MOVE_BY_SPEED, 0, TO_PIXELS(room->front->posX),
                                    TO_PIXELS(room->front->posY), TO_PIXELS(room->front->posZ),
                                    room->walkSpeed);
        room->back->action = room->front->action = BRO_BARREL_BACK;
        break;
    }
    case BRO_BARREL_BACK:
        if ((bro_is_stuck(room, room->back) == 0 && room->back->zOffset == 0) ||
            obj_move_running(room->back) == 0)
        {
            if (obj_move_running(room->back) == 1)
            {
                BRO_SNAP_TO_PIXEL(room->back);
            }
            obj_end_move(room->back);
            room->maySwitch = 1;
            room->pairMove = PAIR_MOVE_NONE;
            room->back->airborne = 0;
            room->back->followsFloor = 1;
            room->back->u.bro.onTileCorners = 0;
            room->inAction = 0;
            bros_line_up(room, 0);
            room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_NORMAL;
            room->back->action = room->front->action = ACTION_STAND;
            room->back->u.bro.joined = room->front->u.bro.joined = 0;
            room->back->u.bro.busy = room->front->u.bro.busy = 0;
            room->front->u.bro.inBarrel = 0;
            room->front->u.bro.button->listPos[0] = room->front->u.bro.button->savedPos[0];
            room->front->u.bro.button->savedPos[0] = 0xFF;
            bro_update_button(room, room->front, 0, 0);
        }
        else
        {
            obj_step_move(room->back, room->entries);
            obj_check_move_end(room->back);
            bro_settle_on_floor(room->back, room->entries, 0, 0);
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
                            room->underwater ? 16 : 10);
    room->front->spriteOfsY = 0;
    room->back->hasShadow = 1;
    room->back->action = room->front->action = BRO_BARREL_DISMOUNT_UP;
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
        u32 idx = (room->keys->held & DPAD_ANY) >> 4;
        u8 dir = gDpadHeadingTable[idx];

        if (dir != 0xFF)
            room->back->heading = dir;
        break;
    }
    }

    BRO_SETTLE_IN_ROOM(room, room->front);

    switch (room->back->action)
    {
    case BRO_HAMMER_SWING:
    {
        u32 group;
        u32 kind;
        u32 record;

        if (bro_tool_hits_obj(room->back, 0, room->entries, room->entryCount) == 0)
        {
            if (bro_tool_hits_tile(room->back, 0) != 0)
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
        group = room->back->sprite->anim;
        kind = room->back->sprite->frame;
        record = group + 5;
        if (kind == 3)
            record += 5;
        sprite_set_anim(room->back->sprite, record, 0, NULL, 0);
        room->back->u.bro.counter = 20;
        break;
    }
    case BRO_HAMMER_STOP_HIGH:
    case BRO_HAMMER_STOP_LOW:
    case BRO_HAMMER_HIT_HIGH:
    case BRO_HAMMER_HIT_LOW:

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
            const struct GlowStep *rec;
            u32 i;

            room->back->u.bro.counter++;
            rec = gBarrelHandChargeSteps;
            for (i = 0; i < 4; i++, rec++)
            {
                if (rec->frame == room->back->u.bro.counter)
                {
                    sprite_set_anim(room->back->u.bro.attached, rec->anim, 0, NULL, 0);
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
        if (bro_tool_hits_obj(room->back, 1, room->entries, room->entryCount) != 0 ||
            bro_tool_hits_tile(room->back, 1) != 0)
            room->back->u.bro.counter = 5;
        else
            room->back->u.bro.counter = 0x28;
        room->back->state = OBJ_STATE_STILL;
        room->back->action = BRO_HAND_FLAME;
        sprite_set_anim(room->back->u.bro.attached, GLOW_THROWN, 0, NULL, 0);
        room->back->u.bro.attached->flags.bits.mode = ANIM_HOLD_LAST;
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

    switch ((room->back)->action)
    {
    case BRO_BARREL_MOUNT_UP:
        if (room->back->speedZ < 0)
        {
            room->back->action = room->front->action = BRO_BARREL_MOUNT_DOWN;
        }
        if (HIT_ABOVE(room->back))
        {
            room->back->action = room->front->action = BRO_BARREL_BLOCKED_DOWN;
            obj_end_move(room->back);
        }
        else if (room->back->objSides || room->back->tileSides)
        {
            room->back->action = room->front->action = BRO_BARREL_BLOCKED_UP;
            obj_end_move(room->back);
        }
        break;
    case BRO_BARREL_MOUNT_DOWN:
        if (room->back->posZ + room->back->zOffset <= room->front->posZ + room->front->zOffset + 0x1600)
            room->back->zOffset = room->front->posZ + room->front->zOffset + 0x1600 - room->back->posZ;
        if (obj_move_running(room->back) != 0)
            break;
        obj_reset_jump(room->back);
        room->back->zOffset = room->front->zOffset + 0x1700;
        room->inAction = 0;
        room->back->hasShadow = 0;
        room->drawnInFront = 2;
        room->back->action = room->front->action = BRO_BARREL_RIDE;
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
        room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_BARREL;
        room->back->action = room->front->action = ACTION_STAND;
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
