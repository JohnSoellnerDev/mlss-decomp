/* Mario hammers Luigi into the ground, who walks on below it and jumps out again. */

#include "global.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bro_tools.h"
#include "field/bros/bros.h"
#include "field/bros/bros_bury.h"
#include "field/bros/bros_walk.h"
#include "field/enemies/enemy_class.h"
#include "field/field_map_anim.h"
#include "field/field_map_load.h"
#include "field/obj.h"
#include "field/obj_floor.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/room_build.h"
#include "gfx/sprite.h"
#include "menu/items.h"
#include "script/script_vars.h"
#include "struct/bean_spot.h"
#include "struct/bro_action.h"
#include "struct/bro_button.h"
#include "struct/bro_sprite.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "system/sound.h"

/* drop_roll, called here as if it took and returned these types */
#define DROP_ROLL ((u16 (*)(u32 index, u32 blockKind, u32 bro))drop_roll)

/* Mario hits Luigi into the ground with the hammer. */
void bros_start_bury(struct Room *room)
{
    bros_stop(room, 1, 1);
    bros_update_buttons(room, 1);
    BROS_SET_BUTTONS(room, ACTIONS_UNDERGROUND);
    BROS_SET_ACTION(room, BRO_BURY_SWING);
    BROS_ENGAGE(room);
    room->front->u.bro.underground = 1;
    room->front->airborne = 1;
    room->front->passesHardFloor = 0;
    room->front->passesLedges = 0;
    room->back->shadowOnGround = 1;
    room->back->airborne = 1;
    room->back->u.bro.onTileCorners = 1;
    room->maySwitch = 0;
    room->inAction = 1;
    room->back->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->back, BRO_SPRITE_MARIO_HAMMER);
    obj_jump_to_height(room->back, 16, BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
    room->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    FRONT_BRO_KEEP_BUTTON(room);
    room->pairMove = PAIR_MOVE_UNDERGROUND;
    play_sound(SOUND_HAMMER_SWING, -1);
    room->soundTimer = !room->underwater ? 10 : 20;
}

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

/* One frame with Luigi in the ground: the blow, the walk of the one above ground, and coming out again. */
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
        room->front->sprite->scaleY = SPRITE_FULL_SCALE;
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
                BROS_NEXT_ACTION(room->back, room->front);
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
