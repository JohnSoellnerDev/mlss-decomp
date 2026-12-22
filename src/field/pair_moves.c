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
#include "struct/bro_slot.h"
#include "struct/map_tile.h"

u16 drop_roll(u32 item, u32 kind, u32 group);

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

/* The sub object jumps into state 0x3E. If it is right under an unhit block, the block is marked hit, its
 * drop is rolled for this brother and shown, and its save flag is set. */
void pair_sub_jump_state_3e(struct Room *obj, struct FieldObj *sub)
{
    u32 blockIndex;
    struct HitEntry *block;
    u32 drop;
    u16 dropItem;
    u8 dropGiven;
    u32 dropCount;
    u32 indexHi;

    update_pair_facing(obj, 1, 1);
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
            obj_reset_movement(linked);
            bro_attach_hit_star(sub);
        }
        else
            motion_obj_set_move_target(linked, 0x30, -1, obj->move100);
    }
}

enum MoveKind
{
    MOVE_BY_SPEED = 1,  /* a fixed step every frame */
    MOVE_BY_FRAMES = 2, /* arrive after a fixed number of frames */
};

/* the gravity of a pair jump, halved under water */
#define PAIR_JUMP_GRAVITY 0xEE

/*
 * A and B start state 0x40 (B jumps onto A): the pair keeps B's pixel spot, and B jumps
 * 20 pixels plus the height A stands above it, landing on A's spot in MOVE_BY_FRAMES
 * (12 frames, 18 when slow).
 */
void pair_b_jump_onto_a_40(struct Room *obj)
{
    update_pair_facing(obj, 1, 1);
    obj->pixX = obj->subB->posX / 0x100;
    obj->pixY = obj->subB->posY / 0x100;
    obj->subB->action = obj->subA->action = BRO_BURIED_JUMP_ON_UP;
    obj->subB->u.bro.busy = obj->subA->u.bro.busy = 1;
    obj->subB->u.bro.joined = obj->subA->u.bro.joined = 1;
    motion_obj_set_move_target(obj->subB, (obj->subA->posZ - obj->subB->posZ) / 0x100 + 20,
                               PAIR_JUMP_GRAVITY >> obj->underwater, obj->move100);
    obj_start_straight_move(obj->subB, MOVE_BY_FRAMES, 0, obj->subA->posX / 0x100, obj->subA->posY / 0x100, 0,
                            obj->underwater ? 18 : 12);
    obj->inAction = 1;
    play_sound(0x2B, -1);
}

extern u16 gTableKindHalf[];

/* Pair jump: the two parts of a pair (subA and subB) share their action and step through one jump together.
 * 0x3B waits for the sprite to reach its mark and loads the jump record; 0x3C starts the move; 0x3D waits for
 * the landing and clears the flags of both parts; 0x40 to 0x45 run the jump with the player's input (the 0x41
 * case starts the move, 0x42 to 0x45 finish it and reset the state). The pair's timer ends the jump when it
 * runs out. */
void pair_state_step(struct Room *obj)
{
    switch (obj->subA->action)
    {
    case BRO_BURY_SWING:
    {
        struct FieldObj **slot;

        slot = &obj->subB;
        motion_obj_step_motion(*slot);
        if (!obj->noCombos)
        {
            if ((*slot)->posZ + (*slot)->zOffset < obj->subA->posZ + obj->subA->zOffset)
                (*slot)->zOffset = obj->subA->posZ + obj->subA->zOffset - (*slot)->posZ;
        }
        if (obj->subB->sprite->frameTime == obj->animSpeed)
        {
            if (obj->subB->sprite->frame == 3)
            {
                obj->subA->state = 4;
                bro_set_sprite(obj->subA, 0x1042);
            }
            if (obj->subB->sprite->frame == 6)
            {
                obj->subA->state = 3;
                bro_set_sprite(obj->subA, 0x1043);
                obj->subA->u.bro.drawnBelowAll = 1;
            }
            obj->subA->sprite->scaleY = gTableKindHalf[obj->subB->sprite->frame];
        }
        slot = &obj->subB;
        if (!(*slot)->sprite->flags.bits.animDone)
            break;
        obj->timer26E = 20;
        obj_load_record((*slot)->sprite, (*slot)->sprite->anim + 5, 0, NULL, 0);
        (*slot)->action = obj->subA->action = BRO_BURY_PAUSE;
        break;
    }
    case BRO_BURY_PAUSE:
    {
        struct FieldObj *subA;
        struct FieldObj *subB;
        s32 move;

        if (--obj->timer26E != 0)
            break;
        obj->subB->state = 3;
        bro_set_sprite(obj->subB, 0x1001);
        subB = obj->subB;
        subA = obj->subA;
        move = obj->move100 >> obj->underwater;
        subB->moveSpeed = subA->moveSpeed = move;
        subB->walkSpeed = subA->walkSpeed = move;
        obj->subB->shadowOnGround = 0;
        obj->subA->sprite->scaleY = 0x100;
        obj->subB->followsFloor = 0;
        if (!obj->noCombos)
            obj_start_straight_move(obj->subB, MOVE_BY_SPEED, 0, obj->subA->posX / 0x100,
                                    obj->subA->posY / 0x100, obj->subA->posZ / 0x100, obj->move100);
        obj->subB->action = obj->subA->action = BRO_BURY_BACK;
        break;
    }
    case BRO_BURY_BACK:
    {
        struct FieldObj **slot;

        slot = &obj->subB;
        if ((overlaps_entry_lists(obj, *slot) == 0 && (*slot)->zOffset == 0) || obj_move_running(*slot) == 0)
        {
            struct FieldObj **slotB;
            struct FieldObj *subA4;
            struct FieldObj *subB4;
            s32 move;

            slotB = &obj->subB;
            if (obj_move_running(*slotB) == 1)
            {
                obj->subB->posX &= ~0xFF;
                obj->subB->posY &= ~0xFF;
            }
            obj_end_move(*slotB);
            (*slotB)->action = obj->subA->action = ACTION_STAND;
            (*slotB)->u.bro.joined = obj->subA->u.bro.joined = 0;
            (*slotB)->u.bro.busy = obj->subA->u.bro.busy = 0;
            (*slotB)->airborne = 0;
            (*slotB)->followsFloor = 1;
            (*slotB)->u.bro.onTileCorners = 0;
            obj->flying = 0;
            obj->inAction = 0;
            subB4 = *slotB;
            subA4 = obj->subA;
            move = 0x100 >> obj->underwater;
            subB4->moveSpeed = subA4->moveSpeed = move;
            subB4->walkSpeed = subA4->walkSpeed = move;
            pair_turn_and_sample(obj, 0);
            if (obj->fastMoves)
                pair_sub_jump_state_3e(obj, obj->subA);
        }
        else
        {
            obj_step_move(*slot, obj->entries);
            obj_check_move_end(*slot);
            update_linked_pos(*slot, obj->entries, 0, 0);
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

        ledger = obj->subA;
        if (ledger->u.bro.underground)
        {
            obj_scan_contacts(ledger, &obj->entries[2], obj->entryCount - 2);
            if (obj_probe_ledge(ledger) != 0)
            {
                if (ledger->u.bro.slot->actionSet != ACTIONS_UNDERGROUND_TALK)
                    ledger->u.bro.slot->blockReasons |= 1;
            }
        }
        slot = &obj->subB;
        motion_obj_step_motion(*slot);
        obj_step_move(*slot, obj->entries);
        if (obj->fastMoves)
        {
            motion_obj_step_motion(*slot);
            obj_step_move(*slot, obj->entries);
        }
        pair_call_entry_routine(obj, *slot);
        obj_check_move_end(*slot);
        OBJ_CALL(*slot, stepTowardGoal);
        update_linked_pos(*slot, obj->entries, 0, 0);
        switch ((*slot)->action)
        {
        case BRO_BURIED_JUMP_ON_UP:
        {
            struct FieldObj **slotB;

            slotB = &obj->subB;
            if ((*slotB)->speedZ < 0)
            {
                (*slotB)->action = obj->subA->action = BRO_BURIED_JUMP_ON_DOWN;
            }
            if (HIT_ABOVE(*slotB))
            {
                (*slotB)->action = obj->subA->action = BRO_BURIED_JUMP_BLOCKED_DOWN;
                obj_end_move(*slotB);
            }
            else if ((*slotB)->objSides || (*slotB)->tileSides)
            {
                (*slotB)->action = obj->subA->action = BRO_BURIED_JUMP_BLOCKED_UP;
                obj_end_move(*slotB);
            }
            break;
        }
        case BRO_BURIED_JUMP_ON_DOWN:
        {
            struct FieldObj **slotB;

            slotB = &obj->subB;
            if (obj_move_running(*slotB) != 0)
                break;
            motion_obj_set_move_target(*slotB, 0x14, PAIR_JUMP_GRAVITY >> obj->underwater, obj->move100);
            obj_start_straight_move(*slotB, MOVE_BY_FRAMES, 0, obj->pixX, obj->pixY, 0,
                                    obj->underwater ? 18 : 12);
            obj->subA->spriteOfsY = 0;
            obj->subB->shadowKind = 1;
            obj->subB->state = 2;
            obj->subB->action = obj->subA->action = BRO_BURIED_JUMP_OFF_UP;
            break;
        }
        case BRO_BURIED_JUMP_BLOCKED_UP:
        case BRO_BURIED_JUMP_OFF_UP:

            if (obj->subB->speedZ < 0)
            {
                obj->subB->action++;
                obj->subA->action++;
            }
        case BRO_BURIED_JUMP_BLOCKED_DOWN:
        case BRO_BURIED_JUMP_OFF_DOWN:
        {
            struct FieldObj **slotB;
            struct FieldObj *subA4;
            struct FieldObj *subB4;
            s32 move;

            slotB = &obj->subB;
            if ((*slotB)->zOffset > 0 && (*slotB)->prev.standingOn == -1)
                break;
            (*slotB)->action = obj->subA->action = ACTION_STAND;
            (*slotB)->u.bro.joined = obj->subA->u.bro.joined = 0;
            (*slotB)->u.bro.busy = obj->subA->u.bro.busy = 0;
            (*slotB)->state = 3;
            obj_end_move(*slotB);
            subB4 = *slotB;
            subA4 = obj->subA;
            move = 0x100 >> obj->underwater;
            subB4->moveSpeed = subA4->moveSpeed = move;
            subB4->walkSpeed = subA4->walkSpeed = move;
            obj->inAction = 0;
            pair_turn_and_sample(obj, 0);
            if (obj->fastMoves)
                pair_sub_jump_state_3e(obj, obj->subA);
            break;
        }
        }
        break;
    }
    }
    if (obj->subA->action >= BRO_BURY_SWING && obj->subA->action <= BRO_BURY_PAUSE)
    {
        if (--obj->timer272 == 0)
            play_sound(0x38, -1);
    }
}

/*
 * Switches a pair's active part (entries[sub->blockIndex]) to its next state: the entry is taken off the
 * sprite link and made inactive, the pair faces the other way, and the part is set to animation frame 9 and
 * state 0x46 (its partner too, when the pair flag 0x10 is set). The part is then moved onto the entry's
 * position and given object id 0x1045, the pair's mid state becomes 4, and it turns and samples its facing.
 * The slot value 0x38 is cleared at the end.
 */
void pair_switch_active_part(struct Room *obj, struct FieldObj *sub)
{
    obj_set_active(obj->entries[sub->u.bro.blockIndex], 0);
    obj_set_visible(obj->entries[sub->u.bro.blockIndex], 0);
    obj->barrelIndex = sub->u.bro.blockIndex;
    update_pair_facing(obj, 1, 1);
    sub->u.bro.slot->actionSet = ACTIONS_BARREL;
    sub->action = BRO_BARREL_ENTER;
    sub->u.bro.busy = 1;
    if (obj->together)
    {
        sub->u.bro.partner->u.bro.slot->actionSet = ACTIONS_BARREL;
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
    pair_turn_and_sample(obj, 0);
    play_sound(0x38, -1);
}

/* Sets up sub-part `part` of pair `pair` for its state 0x48: faces the pair, marks the part, and when
   the pair's flag 0x10 is set also marks the part's partner. Then it sets the part's object id and move
   target, and sets its attached values; the pair's flag 0x80 and slot 0x46 are set last. */
void pair_part_start_move(struct Room *pair, struct FieldObj *part)
{
    update_pair_facing(pair, 1, 1);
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
    motion_obj_set_move_target(part, 0x18, 0x75, pair->move100);
    bro_attach_barrel_debris(part);
    part->u.bro.attached->animSpeed = pair->animSpeed << pair->fastMoves;
    pair->inAction = 1;
    play_sound(0x46, -1);
}

/*
 * A and B start state 0x49: both get busy and joined; B takes object id 0x1025 (state 4, sprite mode 1) and
 * its sprite gets the pair's animSpeed, doubled with fastMoves. Plays sound 0x3C.
 */
void set_sub_pair_state_49(struct Room *obj)
{
    update_pair_facing(obj, 1, 1);
    obj->subB->action = obj->subA->action = BRO_BARREL_SWING;
    obj->subB->u.bro.busy = obj->subA->u.bro.busy = 1;
    obj->subB->u.bro.joined = obj->subA->u.bro.joined = 1;
    obj->subB->airborne = 1;
    obj->subB->state = 4;
    bro_set_sprite(obj->subB, 0x1025);
    obj->subB->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    obj->subB->shadowOnGround = 1;
    obj->subB->sprite->animSpeed = obj->animSpeed << obj->fastMoves;
    obj->inAction = 1;
    play_sound(0x3C, -1);
}

/*
 * A and B start state 0x51 (B jumps onto A): A takes object id 0x1045, the pair keeps B's pixel
 * spot and B's offset from A, and B jumps 26 pixels plus the height A stands above it, landing on
 * A's spot in MOVE_BY_FRAMES (10 frames, 16 when slow).
 */
void pair_b_jump_onto_a_51(struct Room *obj)
{
    update_pair_facing(obj, 1, 1);
    bro_set_sprite(obj->subA, 0x1045);
    obj->orderSwitched = 0;
    obj->pixX = obj->subB->posX / 0x100;
    obj->pixY = obj->subB->posY / 0x100;
    obj->relX = obj->pixX - obj->subA->posX / 0x100;
    obj->relY = obj->pixY - obj->subA->posY / 0x100;
    obj->subB->u.bro.slot->actionSet = obj->subA->u.bro.slot->actionSet = ACTIONS_BARREL_RIDE;
    obj->subB->action = obj->subA->action = BRO_BARREL_MOUNT_UP;
    obj->subB->u.bro.busy = obj->subA->u.bro.busy = 1;
    obj->subB->u.bro.joined = obj->subA->u.bro.joined = 1;
    motion_obj_set_move_target(obj->subB, (obj->subA->posZ - obj->subB->posZ) / 0x100 + 26,
                               PAIR_JUMP_GRAVITY >> obj->underwater, obj->move100);
    obj_start_straight_move(obj->subB, MOVE_BY_FRAMES, 0, obj->subA->posX / 0x100, obj->subA->posY / 0x100, 0,
                            obj->underwater ? 16 : 10);
    obj->inAction = 1;
    play_sound(0x2B, -1);
}

/*
 * Pair states 0x49-0x4B, where B climbs onto A: 0x49 waits until B's sprite reaches frame 3
 * and then starts 0x4A; 0x4A counts the timer down and moves B to A's spot; 0x4B waits for
 * that move to land and returns both parts to state 0. 0x4D-0x50 go to pair_b_state_4d_64_step.
 */
void pair_state_a_49_4c(struct Room *obj)
{
    switch (obj->subA->action)
    {
    case BRO_BARREL_SWING:
    {
        struct FieldObj **slotA;

        motion_obj_step_motion(obj->subB);
        if (obj->fastMoves)
            motion_obj_step_motion(obj->subB);
        if (!obj->noCombos)
        {
            if (obj->subB->posZ + obj->subB->zOffset < obj->subA->posZ + obj->subA->zOffset)
                obj->subB->zOffset = obj->subA->posZ + obj->subA->zOffset - obj->subB->posZ;
        }
        if (obj->subB->sprite->frame != 3)
            break;
        if (obj->subB->sprite->frameTime > (u32)obj->animSpeed)
            break;
        obj->timer26E = 20;
        obj_load_record(obj->subB->sprite, obj->subB->sprite->anim + 10, 0, NULL, 0);
        slotA = &obj->subA;
        bro_set_sprite(*slotA, 0x1002);
        bro_attach_barrel_debris(*slotA);
        obj->subB->action = (*slotA)->action = BRO_BARREL_PAUSE;
        break;
    }
    case BRO_BARREL_PAUSE:
    {
        struct FieldObj *subA;
        struct FieldObj *subB;
        u16 timer;

        timer = obj->timer26E;
        obj->timer26E = timer - 1;
        if (obj->fastMoves)
            obj->timer26E = timer - 2;
        if (obj->timer26E > 0)
            break;
        obj->subB->state = 3;
        bro_set_sprite(obj->subB, 0x1001);
        obj->subB->shadowOnGround = 0;
        obj->subA->state = 3;
        unlink_d54(obj->subA->u.bro.attached);
        obj->subA->u.bro.onlyMeetsBoards = 0;
        obj->subB->followsFloor = 0;
        subB = obj->subB;
        subA = obj->subA;
        subB->moveSpeed = subA->moveSpeed = obj->move100;
        subB->walkSpeed = subA->walkSpeed = obj->move100;
        if (!obj->noCombos)
            obj_start_straight_move(obj->subB, MOVE_BY_SPEED, 0, obj->subA->posX / 0x100,
                                    obj->subA->posY / 0x100, obj->subA->posZ / 0x100, obj->move100);
        obj->subB->action = obj->subA->action = BRO_BARREL_BACK;
        break;
    }
    case BRO_BARREL_BACK:
        if ((overlaps_entry_lists(obj, obj->subB) == 0 && obj->subB->zOffset == 0) ||
            obj_move_running(obj->subB) == 0)
        {
            struct FieldObj **slotB;

            slotB = &obj->subB;
            if (obj_move_running(*slotB) == 1)
            {
                obj->subB->posX &= ~0xFF;
                obj->subB->posY &= ~0xFF;
            }
            obj_end_move(*slotB);
            obj->maySwitch = 1;
            obj->pairMove = PAIR_MOVE_NONE;
            (*slotB)->airborne = 0;
            (*slotB)->followsFloor = 1;
            (*slotB)->u.bro.onTileCorners = 0;
            obj->inAction = 0;
            pair_turn_and_sample(obj, 0);
            (*slotB)->u.bro.slot->actionSet = obj->subA->u.bro.slot->actionSet = ACTIONS_NORMAL;
            (*slotB)->action = obj->subA->action = ACTION_STAND;
            (*slotB)->u.bro.joined = obj->subA->u.bro.joined = 0;
            (*slotB)->u.bro.busy = obj->subA->u.bro.busy = 0;
            obj->subA->u.bro.inBarrel = 0;
            obj->subA->u.bro.slot->listPos[0] = obj->subA->u.bro.slot->savedPos[0];
            obj->subA->u.bro.slot->savedPos[0] = 0xFF;
            advance_anim_frame(obj, obj->subA, 0, 0);
        }
        else
        {
            obj_step_move(obj->subB, obj->entries);
            obj_check_move_end(obj->subB);
            update_linked_pos(obj->subB, obj->entries, 0, 0);
        }
        break;
    case BRO_BARREL_HAND_CHARGE:
    case BRO_BARREL_HAND_THROW:
    case BRO_BARREL_HAND_FLAME:
    case BRO_BARREL_HAND_BACK:
        pair_b_state_4d_64_step(obj);
        break;
    }
}

/*
 * A and B start state 0x56 (B hops back off A, undoing pair_b_jump_onto_a_51): B jumps 4 pixels and moves by
 * the offset the pair saved (relX, relY) in MOVE_BY_FRAMES (10 frames, 16 when slow). A's spriteOfsY is
 * cleared, B gets hasShadow, the pair clears frontBro. Plays sound 0x2B.
 */
void pair_b_hop_off_a_56(struct Room *obj)
{
    motion_obj_set_move_target(obj->subB, 4, PAIR_JUMP_GRAVITY >> obj->underwater, obj->move100);
    obj_start_straight_move(obj->subB, MOVE_BY_FRAMES, 1, obj->relX, obj->relY, 0, obj->underwater ? 16 : 10);
    obj->subA->spriteOfsY = 0;
    obj->subB->hasShadow = 1;
    obj->subB->action = obj->subA->action = BRO_BARREL_DISMOUNT_UP;
    obj->frontBro = 0;
    obj->inAction = 1;
    play_sound(0x2B, -1);
}

extern const struct CountRecord gCountRecordTable[];

/* Pair jump, the second half: the pair's B part (subB) runs its own states (0x51 to 0x57, and the
   counts of 5 to 12 for the landing and the timed actions) while subA follows it. 0x55 carries
   subB along with subA's movement and runs the stage that matches its frame; 0x54 and 0x57
   end the jump and reset both parts. */
void pair_b_state_step(struct Room *obj)
{
    struct FieldObj **slotB;

    switch (obj->subB->action)
    {
    case BRO_BARREL_MOUNT_UP:
    case BRO_BARREL_MOUNT_DOWN:
    case BRO_BARREL_BLOCKED_UP:
    case BRO_BARREL_BLOCKED_DOWN:
    case BRO_BARREL_DISMOUNT_UP:
    case BRO_BARREL_DISMOUNT_DOWN:
    {
        struct FieldObj **slot = &obj->subB;

        motion_obj_step_motion(*slot);
        obj_step_move(*slot, obj->entries);
        break;
    }
    case BRO_BARREL_RIDE:
    {
        u32 idx = (obj->keys->held & DPAD_ANY) >> 4;
        u8 dir = gNibbleDirTable[idx];

        if (dir != 0xFF)
            obj->subB->heading = dir;
        break;
    }
    }

    pair_call_entry_routine(obj, obj->subA);
    obj_check_move_end(obj->subA);
    OBJ_CALL(obj->subA, stepTowardGoal);
    update_linked_pos(obj->subA, obj->entries, 0, 0);

    switch (obj->subB->action)
    {
    case BRO_HAMMER_SWING:
    {
        u32 group;
        u32 kind;
        u32 record;

        if (find_obj_contact(obj->subB, 0, obj->entries, obj->entryCount) == 0)
        {
            if (probe_obj_cells(obj->subB, 0) != 0)
                obj->subB->action =
                    (obj->subB->sprite->frame == 3) ? BRO_HAMMER_STOP_HIGH : BRO_HAMMER_STOP_LOW;
        }
        else
        {
            obj->subB->action = (obj->subB->sprite->frame == 3) ? BRO_HAMMER_HIT_HIGH : BRO_HAMMER_HIT_LOW;
        }
        slotB = &obj->subB;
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

        slotB = &obj->subB;
        if ((*slotB)->action > BRO_HAMMER_STOP_LOW)
            (*slotB)->action -= 2;
        if ((*slotB)->u.bro.counter == 0)
            break;
        if (--(*slotB)->u.bro.counter != 0)
            break;
        obj_start_state(*slotB);
        (*slotB)->action = BRO_BARREL_RIDE;
        obj->subA->u.bro.busy = 0;
        break;
    case BRO_HAND_CHARGE:
    {
        struct KeyRecord *keys;

        if (obj->subB->u.bro.counter <= 0x3B)
        {
            const struct CountRecord *rec;
            u32 i;

            obj->subB->u.bro.counter++;
            rec = gCountRecordTable;
            for (i = 0; i < 4; i++, rec++)
            {
                if (rec->count == obj->subB->u.bro.counter)
                {
                    obj_load_record(obj->subB->u.bro.attached, rec->record, 0, NULL, 0);
                    if (obj->subB->u.bro.counter == 0x3B)
                    {
                        sound_stop_song(obj->subB->index == 0 ? 0x157 : 0x87);
                        play_sound(obj->subB->index == 0 ? 0x158 : 0x156, -1);
                    }
                }
            }
        }
        keys = obj->keys;
        slotB = &obj->subB;
        if (keys->held & (*slotB)->u.bro.slot->button)
            break;
        if ((*slotB)->u.bro.counter <= 0x3B)
        {
            bro_end_hand(*slotB);
            (*slotB)->action = BRO_BARREL_RIDE;
            obj->subA->u.bro.busy = 0;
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

        slotB = &obj->subB;
        if (!(*slotB)->sprite->flags.bits.animDone)
            break;
        if (find_obj_contact(*slotB, 1, obj->entries, obj->entryCount) != 0 ||
            probe_obj_cells(*slotB, 1) != 0)
            (*slotB)->u.bro.counter = 5;
        else
            (*slotB)->u.bro.counter = 0x28;
        obj->subB->state = 0;
        obj->subB->action = BRO_HAND_FLAME;
        obj_load_record(obj->subB->u.bro.attached, 5, 0, NULL, 0);
        obj->subB->u.bro.attached->flags.bits.mode = ANIM_HOLD_LAST;
        break;
    case BRO_HAND_FLAME:

        if (obj->subB->u.bro.attached->anim == 5 && obj->subB->u.bro.attached->flags.bits.animDone)
            obj_load_record(obj->subB->u.bro.attached, 6, 0, NULL, 0);
        slotB = &obj->subB;
        if ((*slotB)->u.bro.counter == 0)
            break;
        if (--(*slotB)->u.bro.counter != 0)
            break;
        bro_end_hand(*slotB);
        (*slotB)->action = BRO_BARREL_RIDE;
        obj->subA->u.bro.busy = 0;
        break;
    }

    pair_call_entry_routine(obj, obj->subB);
    obj_check_move_end(obj->subB);
    OBJ_CALL(obj->subB, stepTowardGoal);
    update_linked_pos(obj->subB, obj->entries, 0, 0);

    switch ((obj->subB)->action)
    {
    case BRO_BARREL_MOUNT_UP:
    {
        struct FieldObj **slot;

        slot = &obj->subB;
        if ((*slot)->speedZ < 0)
        {
            (*slot)->action = obj->subA->action = BRO_BARREL_MOUNT_DOWN;
        }
        if (HIT_ABOVE(*slot))
        {
            (*slot)->action = obj->subA->action = BRO_BARREL_BLOCKED_DOWN;
            obj_end_move(*slot);
        }
        else if ((*slot)->objSides || (*slot)->tileSides)
        {
            (*slot)->action = obj->subA->action = BRO_BARREL_BLOCKED_UP;
            obj_end_move(*slot);
        }
        break;
    }
    case BRO_BARREL_MOUNT_DOWN:
    {
        struct FieldObj **slotB2;

        slotB2 = &obj->subB;
        if ((*slotB2)->posZ + (*slotB2)->zOffset <= obj->subA->posZ + obj->subA->zOffset + 0x1600)
            (*slotB2)->zOffset = obj->subA->posZ + obj->subA->zOffset + 0x1600 - (*slotB2)->posZ;
        if (obj_move_running(*slotB2) != 0)
            break;
        obj_reset_jump(*slotB2);
        (*slotB2)->zOffset = obj->subA->zOffset + 0x1700;
        obj->inAction = 0;
        (*slotB2)->hasShadow = 0;
        obj->frontBro = 2;
        (*slotB2)->action = obj->subA->action = BRO_BARREL_RIDE;
        break;
    }
    case BRO_BARREL_RIDE:

        obj->subB->posX += obj->subA->posX - obj->subA->prev.posX;
        obj->subB->posY += obj->subA->posY - obj->subA->prev.posY;
        obj->subB->posZ += obj->subA->posZ - obj->subA->prev.posZ;
        obj->subB->zOffset += obj->subA->zOffset - obj->subA->prev.zOffset;
        if (obj->phase != ROOM_PLAY)
            break;
        if (obj_test_mode(obj, 0))
            reset_slot_50(obj);
        if (!obj_test_mode(obj, 1))
            break;
        switch (obj->subB->u.bro.slot->action)
        {
        case BUTTON_HAMMER:
            bro_swing_hammer(obj->subB, (ROOM_BYTE(obj, 0xFB) >> 2) & 1);
            obj->subA->u.bro.busy = 1;
            break;
        case BUTTON_HAND:
            bro_charge_hand(obj->subB);
            obj->subA->u.bro.busy = 1;
            break;
        case BUTTON_DISMOUNT_BARREL:
            pair_b_hop_off_a_56(obj);
            break;
        }
        break;
    case BRO_BARREL_BLOCKED_UP:
    case BRO_BARREL_DISMOUNT_UP:

        if (obj->subB->speedZ < 0)
        {
            obj->subB->action++;
            obj->subA->action++;
        }
    case BRO_BARREL_BLOCKED_DOWN:
    case BRO_BARREL_DISMOUNT_DOWN:

        if (!obj->orderSwitched && obj_compare_depth(obj->subB, obj->subA) != 0)
        {
            obj->subB->posX = obj->subB->prev.posX;
            obj->subB->posY = obj->subB->prev.posY;
            obj->subB->posZ = obj->subB->prev.posZ;
            obj->subB->zOffset = obj->subB->prev.zOffset;
            obj_end_move(obj->subB);
            obj->orderSwitched = 1;
        }
        if (obj->subB->zOffset > 0 && obj->subB->prev.standingOn == -1)
            break;
        obj_end_move(obj->subB);
        obj_reset_jump(obj->subB);
        obj->subB->u.bro.slot->actionSet = obj->subA->u.bro.slot->actionSet = ACTIONS_BARREL;
        obj->subB->action = obj->subA->action = ACTION_STAND;
        obj->subB->u.bro.joined = obj->subA->u.bro.joined = 0;
        obj->subB->u.bro.busy = obj->subA->u.bro.busy = 0;
        obj->subB->state = 3;
        bro_set_sprite(obj->subA, 0x1046);
        obj->inAction = 0;
        pair_turn_and_sample(obj, 0);
        if (obj->fastMoves)
            pair_part_start_move(obj, obj->subA);
        else
            advance_anim_frame(obj, obj->subB, 1, 0);
        break;
    }
}
