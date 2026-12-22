/* Pair move starts for states 0x3B to 0x51, the pair jump step and the B-part climb states. */

#include "global.h"
#include "struct/hit_entry.h"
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

u16 drop_roll(u32 item, u32 kind, u32 group);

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

/* The buried bro jumps out of the ground. A bean hidden right there is dug up: its spot is marked as emptied
 * in the save, and it is given to him. */
void bro_dig_out(struct Room *obj, struct FieldObj *sub)
{
    u32 blockIndex;
    struct HitEntry *block;
    u32 drop;
    u16 dropItem;
    u8 dropGiven;
    u32 dropCount;
    u32 indexHi;

    bros_stop(obj, 1, 1);
    sub->u.bro.underground = 0;
    sub->passesHardFloor = 1;
    sub->passesLedges = 1;
    sub->action = BRO_DIG_OUT;
    sub->u.bro.busy = 1;
    if (obj->together)
    {
        if (sub->u.bro.leads)
            pair_shift_advance(obj, 2);
        sub->u.bro.partner->u.bro.busy = 1;
    }
    sub->u.bro.drawnBelowAll = 0;
    sub->state = 4;
    bro_set_sprite(sub, 0x1044);
    sub->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    sub->sprite->animSpeed = obj->animSpeed << obj->fastMoves;
    obj->inAction = 1;
    play_sound(0x38, -1);
    if (obj->fastMoves)
        return;

    /* -1: no block; bit 7 set: near a block but not right under it */
    blockIndex = obj_find_hit_entry(obj, sub);
    if (blockIndex != -1 && !(blockIndex & 0x80))
    {
        block = &obj->hits[blockIndex];
        block->hit = 1;
        indexHi = block->data[7] << 8;
        drop = drop_roll(block->data[6] | indexHi, block->data[0], sub->index);
        dropItem = drop & 0xF;
        dropGiven = (drop >> 4) & 1;
        dropCount = (drop >> 5) & 0x7F;
        obj_draw_desc_entries(obj, (block->tileX << 12) + 0x800, (block->tileY << 12) - 0x800,
                              block->tileZ << 11, 0xC00, dropItem, dropGiven, (u8)1);
        obj_build_message(obj, 1, dropItem, dropCount, sub->sprite->y <= 0x3F);
        if (dropGiven)
        {
            set_flag(gSaveData->roomFlags, NULL, block->half4 + 0x1360, 1);
            if (!block->solid)
            {
                struct MapTile *tile = tile_ptr_at(obj->map, block->tileX, block->tileY);
                layer3_entries_by_group(obj->map, tile->layers);
            }
        }
    }
    if (sub->u.bro.blockIndex != -1)
    {
        struct FieldObj *linked = obj->entries[sub->u.bro.blockIndex];
        if (linked->type == 3)
        {
            enemy_start_toss(linked);
            bro_attach_hit_star(sub);
        }
        else
            obj_jump_to_height(linked, 0x30, -1, obj->walkSpeed);
    }
}

enum MoveKind
{
    MOVE_BY_SPEED = 1,  /* a fixed step every frame */
    MOVE_BY_FRAMES = 2, /* arrive after a fixed number of frames */
};

/* the gravity of a pair jump, halved under water */
#define PAIR_JUMP_GRAVITY 0xEE

/* Mario jumps onto the buried Luigi, who comes out of the ground. */
void bros_start_buried_jump(struct Room *obj)
{
    bros_stop(obj, 1, 1);
    obj->returnX = obj->back->posX / 0x100;
    obj->returnY = obj->back->posY / 0x100;
    obj->back->action = obj->front->action = BRO_BURIED_JUMP_ON_UP;
    obj->back->u.bro.busy = obj->front->u.bro.busy = 1;
    obj->back->u.bro.joined = obj->front->u.bro.joined = 1;
    obj_jump_to_height(obj->back, (obj->front->posZ - obj->back->posZ) / 0x100 + 20,
                       PAIR_JUMP_GRAVITY >> obj->underwater, obj->walkSpeed);
    obj_start_straight_move(obj->back, MOVE_BY_FRAMES, 0, obj->front->posX / 0x100, obj->front->posY / 0x100,
                            0, obj->underwater ? 18 : 12);
    obj->inAction = 1;
    play_sound(0x2B, -1);
}

extern u16 gTableKindHalf[];

/* One frame of BRO_BURY to BRO_BURIED_JUMP: the blow, the walk of the one above ground, and coming out
 * again. */
void bros_step_bury(struct Room *obj)
{
    switch (obj->front->action)
    {
    case BRO_BURY_SWING:
    {
        struct FieldObj **slot;

        slot = &obj->back;
        obj_step_jump(*slot);
        if (!obj->noCombos)
        {
            if ((*slot)->posZ + (*slot)->zOffset < obj->front->posZ + obj->front->zOffset)
                (*slot)->zOffset = obj->front->posZ + obj->front->zOffset - (*slot)->posZ;
        }
        if (obj->back->sprite->frameTime == obj->animSpeed)
        {
            if (obj->back->sprite->frame == 3)
            {
                obj->front->state = 4;
                bro_set_sprite(obj->front, 0x1042);
            }
            if (obj->back->sprite->frame == 6)
            {
                obj->front->state = 3;
                bro_set_sprite(obj->front, 0x1043);
                obj->front->u.bro.drawnBelowAll = 1;
            }
            obj->front->sprite->scaleY = gTableKindHalf[obj->back->sprite->frame];
        }
        slot = &obj->back;
        if (!(*slot)->sprite->flags.bits.animDone)
            break;
        obj->timer = 20;
        obj_load_record((*slot)->sprite, (*slot)->sprite->anim + 5, 0, NULL, 0);
        (*slot)->action = obj->front->action = BRO_BURY_PAUSE;
        break;
    }
    case BRO_BURY_PAUSE:
    {
        struct FieldObj *front;
        struct FieldObj *back;
        s32 move;

        if (--obj->timer != 0)
            break;
        obj->back->state = 3;
        bro_set_sprite(obj->back, 0x1001);
        back = obj->back;
        front = obj->front;
        move = obj->walkSpeed >> obj->underwater;
        back->moveSpeed = front->moveSpeed = move;
        back->walkSpeed = front->walkSpeed = move;
        obj->back->shadowOnGround = 0;
        obj->front->sprite->scaleY = 0x100;
        obj->back->followsFloor = 0;
        if (!obj->noCombos)
            obj_start_straight_move(obj->back, MOVE_BY_SPEED, 0, obj->front->posX / 0x100,
                                    obj->front->posY / 0x100, obj->front->posZ / 0x100, obj->walkSpeed);
        obj->back->action = obj->front->action = BRO_BURY_BACK;
        break;
    }
    case BRO_BURY_BACK:
    {
        struct FieldObj **slot;

        slot = &obj->back;
        if ((bro_is_stuck(obj, *slot) == 0 && (*slot)->zOffset == 0) || obj_move_running(*slot) == 0)
        {
            struct FieldObj **slotB;
            struct FieldObj *subA4;
            struct FieldObj *subB4;
            s32 move;

            slotB = &obj->back;
            if (obj_move_running(*slotB) == 1)
            {
                obj->back->posX &= ~0xFF;
                obj->back->posY &= ~0xFF;
            }
            obj_end_move(*slotB);
            (*slotB)->action = obj->front->action = ACTION_STAND;
            (*slotB)->u.bro.joined = obj->front->u.bro.joined = 0;
            (*slotB)->u.bro.busy = obj->front->u.bro.busy = 0;
            (*slotB)->airborne = 0;
            (*slotB)->followsFloor = 1;
            (*slotB)->u.bro.onTileCorners = 0;
            obj->flying = 0;
            obj->inAction = 0;
            subB4 = *slotB;
            subA4 = obj->front;
            move = 0x100 >> obj->underwater;
            subB4->moveSpeed = subA4->moveSpeed = move;
            subB4->walkSpeed = subA4->walkSpeed = move;
            bros_line_up(obj, 0);
            if (obj->fastMoves)
                bro_dig_out(obj, obj->front);
        }
        else
        {
            obj_step_move(*slot, obj->entries);
            obj_check_move_end(*slot);
            bro_settle_on_floor(*slot, obj->entries, 0, 0);
        }
        break;
    }
    case BRO_BURIED_JUMP_ON_UP:
    case BRO_BURIED_JUMP_ON_DOWN:
    case BRO_BURIED_JUMP_BLOCKED_UP:
    case BRO_BURIED_JUMP_BLOCKED_DOWN:
    case BRO_BURIED_JUMP_OFF_UP:
    case BRO_BURIED_JUMP_OFF_DOWN:
    {
        struct FieldObj *ledger;
        struct FieldObj **slot;

        ledger = obj->front;
        if (ledger->u.bro.underground)
        {
            bro_scan_objs_above(ledger, &obj->entries[2], obj->entryCount - 2);
            if (bro_in_low_passage(ledger) != 0)
            {
                if (ledger->u.bro.button->actionSet != ACTIONS_UNDERGROUND_TALK)
                    ledger->u.bro.button->blockReasons |= 1;
            }
        }
        slot = &obj->back;
        obj_step_jump(*slot);
        obj_step_move(*slot, obj->entries);
        if (obj->fastMoves)
        {
            obj_step_jump(*slot);
            obj_step_move(*slot, obj->entries);
        }
        bro_resolve_room_contacts(obj, *slot);
        obj_check_move_end(*slot);
        OBJ_CALL(*slot, stopAtTiles);
        bro_settle_on_floor(*slot, obj->entries, 0, 0);
        switch ((*slot)->action)
        {
        case BRO_BURIED_JUMP_ON_UP:
        {
            struct FieldObj **slotB;

            slotB = &obj->back;
            if ((*slotB)->speedZ < 0)
            {
                (*slotB)->action = obj->front->action = BRO_BURIED_JUMP_ON_DOWN;
            }
            if (HIT_ABOVE(*slotB))
            {
                (*slotB)->action = obj->front->action = BRO_BURIED_JUMP_BLOCKED_DOWN;
                obj_end_move(*slotB);
            }
            else if ((*slotB)->objSides || (*slotB)->tileSides)
            {
                (*slotB)->action = obj->front->action = BRO_BURIED_JUMP_BLOCKED_UP;
                obj_end_move(*slotB);
            }
            break;
        }
        case BRO_BURIED_JUMP_ON_DOWN:
        {
            struct FieldObj **slotB;

            slotB = &obj->back;
            if (obj_move_running(*slotB) != 0)
                break;
            obj_jump_to_height(*slotB, 0x14, PAIR_JUMP_GRAVITY >> obj->underwater, obj->walkSpeed);
            obj_start_straight_move(*slotB, MOVE_BY_FRAMES, 0, obj->returnX, obj->returnY, 0,
                                    obj->underwater ? 18 : 12);
            obj->front->spriteOfsY = 0;
            obj->back->shadowKind = 1;
            obj->back->state = 2;
            obj->back->action = obj->front->action = BRO_BURIED_JUMP_OFF_UP;
            break;
        }
        case BRO_BURIED_JUMP_BLOCKED_UP:
        case BRO_BURIED_JUMP_OFF_UP:

            if (obj->back->speedZ < 0)
            {
                obj->back->action++;
                obj->front->action++;
            }
        case BRO_BURIED_JUMP_BLOCKED_DOWN:
        case BRO_BURIED_JUMP_OFF_DOWN:
        {
            struct FieldObj **slotB;
            struct FieldObj *subA4;
            struct FieldObj *subB4;
            s32 move;

            slotB = &obj->back;
            if ((*slotB)->zOffset > 0 && (*slotB)->prev.standingOn == -1)
                break;
            (*slotB)->action = obj->front->action = ACTION_STAND;
            (*slotB)->u.bro.joined = obj->front->u.bro.joined = 0;
            (*slotB)->u.bro.busy = obj->front->u.bro.busy = 0;
            (*slotB)->state = 3;
            obj_end_move(*slotB);
            subB4 = *slotB;
            subA4 = obj->front;
            move = 0x100 >> obj->underwater;
            subB4->moveSpeed = subA4->moveSpeed = move;
            subB4->walkSpeed = subA4->walkSpeed = move;
            obj->inAction = 0;
            bros_line_up(obj, 0);
            if (obj->fastMoves)
                bro_dig_out(obj, obj->front);
            break;
        }
        }
        break;
    }
    }
    if (obj->front->action >= BRO_BURY_SWING && obj->front->action <= BRO_BURY_PAUSE)
    {
        if (--obj->soundTimer == 0)
            play_sound(0x38, -1);
    }
}

/* The bro gets into the barrel he touches; it disappears and he shows it instead. */
void bro_enter_barrel(struct Room *obj, struct FieldObj *sub)
{
    obj_set_active(obj->entries[sub->u.bro.blockIndex], 0);
    obj_set_visible(obj->entries[sub->u.bro.blockIndex], 0);
    obj->barrelIndex = sub->u.bro.blockIndex;
    bros_stop(obj, 1, 1);
    sub->u.bro.button->actionSet = ACTIONS_BARREL;
    sub->action = BRO_BARREL_ENTER;
    sub->u.bro.busy = 1;
    if (obj->together)
    {
        sub->u.bro.partner->u.bro.button->actionSet = ACTIONS_BARREL;
        sub->u.bro.partner->u.bro.busy = 1;
    }
    sub->u.bro.underground = 0;
    sub->u.bro.inBarrel = 1;
    sub->airborne = 0;
    sub->passesHardFloor = 1;
    sub->passesLedges = 1;
    sub->u.bro.onlyMeetsBoards = 1;
    obj->inAction = 1;
    sub->u.bro.drawnBelowAll = 0;
    sub->posX = obj->entries[sub->u.bro.blockIndex]->posX;
    sub->posY = obj->entries[sub->u.bro.blockIndex]->posY;
    sub->u.bro.counter = 4;
    bro_set_sprite(sub, 0x1045);
    obj->pairMove = PAIR_MOVE_BARREL;
    bros_line_up(obj, 0);
    play_sound(0x38, -1);
}

/* The bro jumps out of his barrel, which breaks. */
void bro_break_barrel(struct Room *pair, struct FieldObj *part)
{
    bros_stop(pair, 1, 1);
    part->action = BRO_BARREL_BREAK;
    part->u.bro.busy = 1;
    if (pair->together)
    {
        if (part->u.bro.leads)
        {
            pair_shift_advance(pair, 2);
        }
        part->u.bro.partner->u.bro.busy = 1;
    }
    bro_set_sprite(part, 0x1002);
    obj_jump_to_height(part, 0x18, 0x75, pair->walkSpeed);
    bro_attach_barrel_debris(part);
    part->u.bro.attached->animSpeed = pair->animSpeed << pair->fastMoves;
    pair->inAction = 1;
    play_sound(0x46, -1);
}

/* The one behind breaks the barrel of the other with the hammer. */
void bros_start_barrel_hammer(struct Room *obj)
{
    bros_stop(obj, 1, 1);
    obj->back->action = obj->front->action = BRO_BARREL_SWING;
    obj->back->u.bro.busy = obj->front->u.bro.busy = 1;
    obj->back->u.bro.joined = obj->front->u.bro.joined = 1;
    obj->back->airborne = 1;
    obj->back->state = 4;
    bro_set_sprite(obj->back, 0x1025);
    obj->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    obj->back->shadowOnGround = 1;
    obj->back->sprite->animSpeed = obj->animSpeed << obj->fastMoves;
    obj->inAction = 1;
    play_sound(0x3C, -1);
}

/* The one behind jumps onto the barrel of the other. */
void bros_start_barrel_mount(struct Room *obj)
{
    bros_stop(obj, 1, 1);
    bro_set_sprite(obj->front, 0x1045);
    obj->orderSwitched = 0;
    obj->returnX = obj->back->posX / 0x100;
    obj->returnY = obj->back->posY / 0x100;
    obj->mountX = obj->returnX - obj->front->posX / 0x100;
    obj->mountY = obj->returnY - obj->front->posY / 0x100;
    obj->back->u.bro.button->actionSet = obj->front->u.bro.button->actionSet = ACTIONS_BARREL_RIDE;
    obj->back->action = obj->front->action = BRO_BARREL_MOUNT_UP;
    obj->back->u.bro.busy = obj->front->u.bro.busy = 1;
    obj->back->u.bro.joined = obj->front->u.bro.joined = 1;
    obj_jump_to_height(obj->back, (obj->front->posZ - obj->back->posZ) / 0x100 + 26,
                       PAIR_JUMP_GRAVITY >> obj->underwater, obj->walkSpeed);
    obj_start_straight_move(obj->back, MOVE_BY_FRAMES, 0, obj->front->posX / 0x100, obj->front->posY / 0x100,
                            0, obj->underwater ? 16 : 10);
    obj->inAction = 1;
    play_sound(0x2B, -1);
}

/* One frame of breaking the barrel with the hammer (BRO_BARREL_HAMMER and on). */
void bros_step_barrel(struct Room *obj)
{
    switch (obj->front->action)
    {
    case BRO_BARREL_SWING:
    {
        struct FieldObj **slotA;

        obj_step_jump(obj->back);
        if (obj->fastMoves)
            obj_step_jump(obj->back);
        if (!obj->noCombos)
        {
            if (obj->back->posZ + obj->back->zOffset < obj->front->posZ + obj->front->zOffset)
                obj->back->zOffset = obj->front->posZ + obj->front->zOffset - obj->back->posZ;
        }
        if (obj->back->sprite->frame != 3)
            break;
        if (obj->back->sprite->frameTime > (u32)obj->animSpeed)
            break;
        obj->timer = 20;
        obj_load_record(obj->back->sprite, obj->back->sprite->anim + 10, 0, NULL, 0);
        slotA = &obj->front;
        bro_set_sprite(*slotA, 0x1002);
        bro_attach_barrel_debris(*slotA);
        obj->back->action = (*slotA)->action = BRO_BARREL_PAUSE;
        break;
    }
    case BRO_BARREL_PAUSE:
    {
        struct FieldObj *front;
        struct FieldObj *back;
        u16 timer;

        timer = obj->timer;
        obj->timer = timer - 1;
        if (obj->fastMoves)
            obj->timer = timer - 2;
        if (obj->timer > 0)
            break;
        obj->back->state = 3;
        bro_set_sprite(obj->back, 0x1001);
        obj->back->shadowOnGround = 0;
        obj->front->state = 3;
        unlink_d54(obj->front->u.bro.attached);
        obj->front->u.bro.onlyMeetsBoards = 0;
        obj->back->followsFloor = 0;
        back = obj->back;
        front = obj->front;
        back->moveSpeed = front->moveSpeed = obj->walkSpeed;
        back->walkSpeed = front->walkSpeed = obj->walkSpeed;
        if (!obj->noCombos)
            obj_start_straight_move(obj->back, MOVE_BY_SPEED, 0, obj->front->posX / 0x100,
                                    obj->front->posY / 0x100, obj->front->posZ / 0x100, obj->walkSpeed);
        obj->back->action = obj->front->action = BRO_BARREL_BACK;
        break;
    }
    case BRO_BARREL_BACK:
        if ((bro_is_stuck(obj, obj->back) == 0 && obj->back->zOffset == 0) ||
            obj_move_running(obj->back) == 0)
        {
            struct FieldObj **slotB;

            slotB = &obj->back;
            if (obj_move_running(*slotB) == 1)
            {
                obj->back->posX &= ~0xFF;
                obj->back->posY &= ~0xFF;
            }
            obj_end_move(*slotB);
            obj->maySwitch = 1;
            obj->pairMove = PAIR_MOVE_NONE;
            (*slotB)->airborne = 0;
            (*slotB)->followsFloor = 1;
            (*slotB)->u.bro.onTileCorners = 0;
            obj->inAction = 0;
            bros_line_up(obj, 0);
            (*slotB)->u.bro.button->actionSet = obj->front->u.bro.button->actionSet = ACTIONS_NORMAL;
            (*slotB)->action = obj->front->action = ACTION_STAND;
            (*slotB)->u.bro.joined = obj->front->u.bro.joined = 0;
            (*slotB)->u.bro.busy = obj->front->u.bro.busy = 0;
            obj->front->u.bro.inBarrel = 0;
            obj->front->u.bro.button->listPos[0] = obj->front->u.bro.button->savedPos[0];
            obj->front->u.bro.button->savedPos[0] = 0xFF;
            bro_update_button(obj, obj->front, 0, 0);
        }
        else
        {
            obj_step_move(obj->back, obj->entries);
            obj_check_move_end(obj->back);
            bro_settle_on_floor(obj->back, obj->entries, 0, 0);
        }
        break;
    case BRO_BARREL_HAND_CHARGE:
    case BRO_BARREL_HAND_THROW:
    case BRO_BARREL_HAND_FLAME:
    case BRO_BARREL_HAND_BACK:
        bros_step_hand_no_effect(obj);
        break;
    }
}

/* The one on the barrel jumps back to where he stood before. */
void bros_start_barrel_dismount(struct Room *obj)
{
    obj_jump_to_height(obj->back, 4, PAIR_JUMP_GRAVITY >> obj->underwater, obj->walkSpeed);
    obj_start_straight_move(obj->back, MOVE_BY_FRAMES, 1, obj->mountX, obj->mountY, 0,
                            obj->underwater ? 16 : 10);
    obj->front->spriteOfsY = 0;
    obj->back->hasShadow = 1;
    obj->back->action = obj->front->action = BRO_BARREL_DISMOUNT_UP;
    obj->drawnInFront = 0;
    obj->inAction = 1;
    play_sound(0x2B, -1);
}

extern const struct CountRecord gCountRecordTable[];

/* One frame of getting onto the barrel, rolling it and getting off (BRO_BARREL_MOUNT and on). */
void bros_step_barrel_ride(struct Room *obj)
{
    struct FieldObj **slotB;

    switch (obj->back->action)
    {
    case BRO_BARREL_MOUNT_UP:
    case BRO_BARREL_MOUNT_DOWN:
    case BRO_BARREL_BLOCKED_UP:
    case BRO_BARREL_BLOCKED_DOWN:
    case BRO_BARREL_DISMOUNT_UP:
    case BRO_BARREL_DISMOUNT_DOWN:
    {
        struct FieldObj **slot = &obj->back;

        obj_step_jump(*slot);
        obj_step_move(*slot, obj->entries);
        break;
    }
    case BRO_BARREL_RIDE:
    {
        u32 idx = (obj->keys->held & DPAD_ANY) >> 4;
        u8 dir = gDpadHeadingTable[idx];

        if (dir != 0xFF)
            obj->back->heading = dir;
        break;
    }
    }

    bro_resolve_room_contacts(obj, obj->front);
    obj_check_move_end(obj->front);
    OBJ_CALL(obj->front, stopAtTiles);
    bro_settle_on_floor(obj->front, obj->entries, 0, 0);

    switch (obj->back->action)
    {
    case BRO_HAMMER_SWING:
    {
        u32 group;
        u32 kind;
        u32 record;

        if (bro_tool_hits_obj(obj->back, 0, obj->entries, obj->entryCount) == 0)
        {
            if (bro_tool_hits_tile(obj->back, 0) != 0)
                obj->back->action =
                    (obj->back->sprite->frame == 3) ? BRO_HAMMER_STOP_HIGH : BRO_HAMMER_STOP_LOW;
        }
        else
        {
            obj->back->action = (obj->back->sprite->frame == 3) ? BRO_HAMMER_HIT_HIGH : BRO_HAMMER_HIT_LOW;
        }
        slotB = &obj->back;
        if ((*slotB)->sprite->flags.bits.animDone)
            (*slotB)->action = BRO_HAMMER_STOP_LOW;
        if ((*slotB)->action == BRO_HAMMER_SWING)
            break;
        group = (*slotB)->sprite->anim;
        kind = (*slotB)->sprite->frame;
        record = group + 5;
        if (kind == 3)
            record += 5;
        obj_load_record((*slotB)->sprite, record, 0, NULL, 0);
        (*slotB)->u.bro.counter = 20;
        break;
    }
    case BRO_HAMMER_STOP_HIGH:
    case BRO_HAMMER_STOP_LOW:
    case BRO_HAMMER_HIT_HIGH:
    case BRO_HAMMER_HIT_LOW:

        slotB = &obj->back;
        if ((*slotB)->action > BRO_HAMMER_STOP_LOW)
            (*slotB)->action -= 2;
        if ((*slotB)->u.bro.counter == 0)
            break;
        if (--(*slotB)->u.bro.counter != 0)
            break;
        bro_end_hammer(*slotB);
        (*slotB)->action = BRO_BARREL_RIDE;
        obj->front->u.bro.busy = 0;
        break;
    case BRO_HAND_CHARGE:
    {
        struct KeyRecord *keys;

        if (obj->back->u.bro.counter <= 0x3B)
        {
            const struct CountRecord *rec;
            u32 i;

            obj->back->u.bro.counter++;
            rec = gCountRecordTable;
            for (i = 0; i < 4; i++, rec++)
            {
                if (rec->count == obj->back->u.bro.counter)
                {
                    obj_load_record(obj->back->u.bro.attached, rec->record, 0, NULL, 0);
                    if (obj->back->u.bro.counter == 0x3B)
                    {
                        sound_stop_song(obj->back->index == 0 ? 0x157 : 0x87);
                        play_sound(obj->back->index == 0 ? 0x158 : 0x156, -1);
                    }
                }
            }
        }
        keys = obj->keys;
        slotB = &obj->back;
        if (keys->held & (*slotB)->u.bro.button->key)
            break;
        if ((*slotB)->u.bro.counter <= 0x3B)
        {
            bro_end_hand(*slotB);
            (*slotB)->action = BRO_BARREL_RIDE;
            obj->front->u.bro.busy = 0;
            break;
        }
        sound_stop_song((*slotB)->index == 0 ? 0x158 : 0x156);
        (*slotB)->action = BRO_HAND_THROW;
        OBJ_CALL(*slotB, syncFacing, 1);
        (*slotB)->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        play_sound((*slotB)->index == 0 ? 0x9C : 0x9A, -1);
        break;
    }
    case BRO_HAND_THROW:

        slotB = &obj->back;
        if (!(*slotB)->sprite->flags.bits.animDone)
            break;
        if (bro_tool_hits_obj(*slotB, 1, obj->entries, obj->entryCount) != 0 ||
            bro_tool_hits_tile(*slotB, 1) != 0)
            (*slotB)->u.bro.counter = 5;
        else
            (*slotB)->u.bro.counter = 0x28;
        obj->back->state = 0;
        obj->back->action = BRO_HAND_FLAME;
        obj_load_record(obj->back->u.bro.attached, 5, 0, NULL, 0);
        obj->back->u.bro.attached->flags.bits.mode = ANIM_HOLD_LAST;
        break;
    case BRO_HAND_FLAME:

        if (obj->back->u.bro.attached->anim == 5 && obj->back->u.bro.attached->flags.bits.animDone)
            obj_load_record(obj->back->u.bro.attached, 6, 0, NULL, 0);
        slotB = &obj->back;
        if ((*slotB)->u.bro.counter == 0)
            break;
        if (--(*slotB)->u.bro.counter != 0)
            break;
        bro_end_hand(*slotB);
        (*slotB)->action = BRO_BARREL_RIDE;
        obj->front->u.bro.busy = 0;
        break;
    }

    bro_resolve_room_contacts(obj, obj->back);
    obj_check_move_end(obj->back);
    OBJ_CALL(obj->back, stopAtTiles);
    bro_settle_on_floor(obj->back, obj->entries, 0, 0);

    switch ((obj->back)->action)
    {
    case BRO_BARREL_MOUNT_UP:
    {
        struct FieldObj **slot;

        slot = &obj->back;
        if ((*slot)->speedZ < 0)
        {
            (*slot)->action = obj->front->action = BRO_BARREL_MOUNT_DOWN;
        }
        if (HIT_ABOVE(*slot))
        {
            (*slot)->action = obj->front->action = BRO_BARREL_BLOCKED_DOWN;
            obj_end_move(*slot);
        }
        else if ((*slot)->objSides || (*slot)->tileSides)
        {
            (*slot)->action = obj->front->action = BRO_BARREL_BLOCKED_UP;
            obj_end_move(*slot);
        }
        break;
    }
    case BRO_BARREL_MOUNT_DOWN:
    {
        struct FieldObj **slotB2;

        slotB2 = &obj->back;
        if ((*slotB2)->posZ + (*slotB2)->zOffset <= obj->front->posZ + obj->front->zOffset + 0x1600)
            (*slotB2)->zOffset = obj->front->posZ + obj->front->zOffset + 0x1600 - (*slotB2)->posZ;
        if (obj_move_running(*slotB2) != 0)
            break;
        obj_reset_jump(*slotB2);
        (*slotB2)->zOffset = obj->front->zOffset + 0x1700;
        obj->inAction = 0;
        (*slotB2)->hasShadow = 0;
        obj->drawnInFront = 2;
        (*slotB2)->action = obj->front->action = BRO_BARREL_RIDE;
        break;
    }
    case BRO_BARREL_RIDE:

        obj->back->posX += obj->front->posX - obj->front->prev.posX;
        obj->back->posY += obj->front->posY - obj->front->prev.posY;
        obj->back->posZ += obj->front->posZ - obj->front->prev.posZ;
        obj->back->zOffset += obj->front->zOffset - obj->front->prev.zOffset;
        if (obj->phase != ROOM_PLAY)
            break;
        if (room_test_keys(obj, 0))
            play_buzzer(obj);
        if (!room_test_keys(obj, 1))
            break;
        switch (obj->back->u.bro.button->action)
        {
        case BUTTON_HAMMER:
            bro_swing_hammer(obj->back, ROOM_UNDERWATER(obj));
            obj->front->u.bro.busy = 1;
            break;
        case BUTTON_HAND:
            bro_charge_hand(obj->back);
            obj->front->u.bro.busy = 1;
            break;
        case BUTTON_DISMOUNT_BARREL:
            bros_start_barrel_dismount(obj);
            break;
        }
        break;
    case BRO_BARREL_BLOCKED_UP:
    case BRO_BARREL_DISMOUNT_UP:

        if (obj->back->speedZ < 0)
        {
            obj->back->action++;
            obj->front->action++;
        }
    case BRO_BARREL_BLOCKED_DOWN:
    case BRO_BARREL_DISMOUNT_DOWN:

        if (!obj->orderSwitched && obj_compare_depth(obj->back, obj->front) != 0)
        {
            obj->back->posX = obj->back->prev.posX;
            obj->back->posY = obj->back->prev.posY;
            obj->back->posZ = obj->back->prev.posZ;
            obj->back->zOffset = obj->back->prev.zOffset;
            obj_end_move(obj->back);
            obj->orderSwitched = 1;
        }
        if (obj->back->zOffset > 0 && obj->back->prev.standingOn == -1)
            break;
        obj_end_move(obj->back);
        obj_reset_jump(obj->back);
        obj->back->u.bro.button->actionSet = obj->front->u.bro.button->actionSet = ACTIONS_BARREL;
        obj->back->action = obj->front->action = ACTION_STAND;
        obj->back->u.bro.joined = obj->front->u.bro.joined = 0;
        obj->back->u.bro.busy = obj->front->u.bro.busy = 0;
        obj->back->state = 3;
        bro_set_sprite(obj->front, 0x1046);
        obj->inAction = 0;
        bros_line_up(obj, 0);
        if (obj->fastMoves)
            bro_break_barrel(obj, obj->front);
        else
            bro_update_button(obj, obj->back, 1, 0);
        break;
    }
}
