/* The update of the bros while they do something together, with the high jump, the water that Mario drinks
 * and spits, and the start of the spin jump. */

#include "global.h"
#include "field/bros.h"
#include "struct/room.h"
#include "field/obj_child_forward.h"
#include "field/obj_motion.h"
#include "field/pair_ab_step.h"
#include "field/pair_frame4_step.h"
#include "field/pair_moves.h"
#include "field/pair_setup.h"
#include "field/pair_state_6c_76.h"
#include "field/pair_state_77_7f.h"
#include "field/pair_state_80_8f.h"
#include "field/pair_state_90_9f.h"
#include "field/pair_steps.h"
#include "hero/hero_follow.h"
#include "scene/entity_update.h"
#include "field/obj_tile_collide.h"
#include "system/agb_main.h"
#include "field/obj_move.h"
#include "struct/stack_arg.h"
#include "field/obj_collision.h"
#include "gfx/sprite_parts.h"
#include "field/obj_flags.h"
#include "field/obj_entry_update.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "struct/map_tile.h"
#include "struct/water_shot.h"
#include "struct/bro_sprite.h"

/* One frame of the bros while they do something together: the step of what they do, then what they touch,
 * stand on and look like. */
void bros_update(struct Room *room)
{
    s32 i;

    if (room->phase != ROOM_IDLE)
    {
        for (i = 2; i < room->entryCount; i++)
            obj_ride_platform(room->entries[i], room->entries);
        room_step_contacts(room);
        room_step_entries(room);
        for (i = 0; i < 2; i++)
            obj_ride_platform(room->entries[i], room->entries);
        if (room->backApproaches)
            bros_start_tool_technique(room);
        else
        {
            switch (room->front->u.bro.button->actionSet)
            {
            case ACTIONS_HIGH_JUMP:
                bros_step_high_jump(room);
                break;
            case ACTIONS_SPIN_JUMP:
                bros_step_spin_jump(room);
                break;
            case ACTIONS_WATER:
                bros_step_water(room);
                break;
            case ACTIONS_UNDERGROUND:
            case ACTIONS_UNDERGROUND_TALK:
                bros_step_bury(room);
                break;
            case ACTIONS_BARREL:
                bros_step_barrel(room);
                break;
            case ACTIONS_BARREL_RIDE:
                bros_step_barrel_ride(room);
                break;
            case ACTIONS_MINI:
                bros_step_mini(room);
                break;
            case ACTIONS_DASH:
                bros_step_dash(room);
                break;
            case ACTIONS_SYNC:
                bros_step_sync(room);
                break;
            case ACTIONS_SQUASH_LUIGI:
            case ACTIONS_SQUASH_MARIO:
                bros_step_squash(room);
                break;
            case ACTIONS_BURN_LUIGI:
            case ACTIONS_ZAP_MARIO:
                bros_step_burn(room);
                break;
            case ACTIONS_SURF_READY:
            case ACTIONS_SURF:
                bros_step_surf(room);
                break;
            }
        }
        if (room->phase <= ROOM_PLAY && (!room->suspended && !room->noContacts))
        {
            bro_update_contacts(room, room->front, 0);
            bro_update_contacts(room, room->back, 0);
        }
        else
        {
            bro_restore_action_set(room->front);
            bro_restore_action_set(room->back);
        }
    }
}

/* With `unstick` the one behind is put onto the other's spot if he is stuck in something. */
#define BACK_BRO_UNSTICK(room)                                    \
    if (unstick && bro_is_stuck(room, (room)->back))              \
    {                                                             \
        BACK_BRO_PUT_ONTO_FRONT(room);                            \
        (room)->back->prev.posX = (room)->front->prev.posX;       \
        (room)->back->prev.posY = (room)->front->prev.posY;       \
        (room)->back->prev.posZ = (room)->front->prev.posZ;       \
        (room)->back->prev.zOffset = (room)->front->prev.zOffset; \
    }

/* Ends what the bros do together and has them stand up normally: mini Mario grows again with `miniOnly` 1, every
 * other technique ends with 0. */
void bros_end_pair_move(struct Room *room, u32 miniOnly, u32 unstick)
{
    if (miniOnly == 1)
    {
        if (room->pairMove != PAIR_MOVE_MINI)
            return;
        room->fastMoves = 1;
        room->front->u.bro.busy = 1;
        room->back->u.bro.busy = 1;
        if (room->back->action > BRO_MINI_HAND_BACK)
            return;
        BACK_BRO_UNSTICK(room);
        bros_start_resize(room);
        return;
    }
    if (room->pairMove == PAIR_MOVE_MINI)
        return;
    if (room->front->u.bro.button->actionSet <= ACTIONS_LOOK)
        return;
    room->fastMoves = 1;
    room->front->u.bro.busy = 1;
    room->back->u.bro.busy = 1;
    switch (room->pairMove)
    {
    case PAIR_MOVE_NONE:
    case PAIR_MOVE_MINI:
        break;
    case PAIR_MOVE_WATER:
        if (!room->front->u.bro.joined)
            bro_start_spit_out(room, room->front);
        break;
    case PAIR_MOVE_UNDERGROUND:
        BACK_BRO_UNSTICK(room);
        if (!((room->entries[1]->action >= BRO_BURIED_JUMP_ON_UP &&
               room->entries[1]->action <= BRO_BURIED_JUMP_OFF_DOWN) ||
              (room->entries[1]->action >= BRO_BURY_SWING && room->entries[1]->action <= BRO_BURY_BACK)))
            bro_dig_out(room, room->entries[1]);
        if (room->entries[0]->active)
        {
            BRO_END_TOOL(room->entries[0]);
        }
        break;
    case PAIR_MOVE_BARREL:
        if (room->front->action < BRO_BARREL_SWING || room->front->action > BRO_BARREL_BACK)
        {
            if (room->front->u.bro.button->actionSet == ACTIONS_BARREL_RIDE)
                bros_start_barrel_dismount(room);
            else
                bro_break_barrel(room, room->entries[1]);
        }
        break;
    case PAIR_MOVE_DASH:
    case PAIR_MOVE_SYNC:
        STOP_HAND_SOUNDS();
        break;
    }
}

extern const s16 gFrontBroCorners[];
extern const u8 gButtonBlockMasks[];

/* What the one behind cannot do to the one in front */
#define BLOCK_COMBOS(room, what) ((room)->back->u.bro.button->blockReasons |= (what))

/* The button of a bro is blocked if one of the reasons counts for its action; it then gets the cross. */
#define CHECK_BUTTON(room, who, masks)                                                                     \
    {                                                                                                      \
        blockedBy = masks;                                                                                 \
        (who)->u.bro.button->blocked = 0;                                                                  \
        if (blockedBy & (who)->u.bro.button->blockReasons)                                                 \
        {                                                                                                  \
            if (!(who)->u.bro.button->prevBlocked)                                                         \
                dma_copy_or_queue((room)->gfx->tiles[4]->dst + 0x1100,                                     \
                                  (void *)(OBJ_VRAM + 0x7E * 0x20 + ((who)->index << 10)), 0x80, 0x20, 0); \
            (who)->u.bro.button->blocked = 1;                                                              \
        }                                                                                                  \
    }

/* Works out what the bros cannot do now, from where the one behind stands and from the tiles there, and
 * blocks the buttons for it. A button that has just been blocked or freed gets its icon redrawn. */
void bros_check_buttons(struct Room *room)
{
    s32 floor;
    s32 blockBottom;
    s32 blockTop;
    struct MapTile *tile;
    u32 corner;

    if (room->front->u.bro.joined)
        return;
    if (obj_compare_depth(room->front, room->back) != 0 || room->front->slopeDir || room->back->slopeDir)
        BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
    if (obj_compare_depth(room->front, room->back) != 0 && OBJ_Z(room->front) != OBJ_Z(room->back))
        BLOCK_COMBOS(room, BLOCK_JUMP_COMBO);
    if (room->front->index == 1 && room->front->standingOn != -1)
        BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO);
    if (bro_in_mini_passage(room->front))
        BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO);
    if (!room->front->u.bro.underground)
    {
        if (room->front->dir != room->back->dir)
        {
            BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
        }
        else
        {
            /* the hammer and the hand only reach him right in front */
            switch (room->front->dir)
            {
            case DIR8_UP:
                if (WHOLE_PIXELS(room->front->posX) != WHOLE_PIXELS(room->back->posX) ||
                    WHOLE_PIXELS(room->front->posY) + ONE_CELL > WHOLE_PIXELS(room->back->posY))
                    BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
                break;
            case DIR8_UP_RIGHT:
                if (WHOLE_PIXELS(room->front->posX) - PIXELS(12) < WHOLE_PIXELS(room->back->posX) ||
                    WHOLE_PIXELS(room->front->posY) + PIXELS(12) > WHOLE_PIXELS(room->back->posY))
                    BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
                break;
            case DIR8_RIGHT:
                if (WHOLE_PIXELS(room->front->posY) != WHOLE_PIXELS(room->back->posY) ||
                    WHOLE_PIXELS(room->front->posX) - ONE_CELL < WHOLE_PIXELS(room->back->posX))
                    BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
                break;
            case DIR8_DOWN_RIGHT:
                if (WHOLE_PIXELS(room->front->posX) - PIXELS(12) < WHOLE_PIXELS(room->back->posX) ||
                    WHOLE_PIXELS(room->front->posY) - PIXELS(12) < WHOLE_PIXELS(room->back->posY))
                    BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
                break;
            case DIR8_DOWN:
                if (WHOLE_PIXELS(room->front->posX) != WHOLE_PIXELS(room->back->posX) ||
                    WHOLE_PIXELS(room->front->posY) - ONE_CELL < WHOLE_PIXELS(room->back->posY))
                    BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
                break;
            case DIR8_DOWN_LEFT:
                if (WHOLE_PIXELS(room->front->posX) + PIXELS(12) > WHOLE_PIXELS(room->back->posX) ||
                    WHOLE_PIXELS(room->front->posY) - PIXELS(12) < WHOLE_PIXELS(room->back->posY))
                    BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
                break;
            case DIR8_LEFT:
                if (WHOLE_PIXELS(room->front->posY) != WHOLE_PIXELS(room->back->posY) ||
                    WHOLE_PIXELS(room->front->posX) + ONE_CELL > WHOLE_PIXELS(room->back->posX))
                    BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
                break;
            case DIR8_UP_LEFT:
                if (WHOLE_PIXELS(room->front->posX) + PIXELS(12) > WHOLE_PIXELS(room->back->posX) ||
                    WHOLE_PIXELS(room->front->posY) + PIXELS(12) > WHOLE_PIXELS(room->back->posY))
                    BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
                break;
            }
        }
    }

    /* not on slopes; and Mario cannot be driven into anything but plain ground */
    for (corner = 0; corner < 4; corner++)
    {
        tile = map_tile_heights(room->map, room->front->posX + gFrontBroCorners[corner * 2],
                                room->front->posY + gFrontBroCorners[corner * 2 + 1], &floor, &blockBottom,
                                &blockTop, (u8)0, (u8)(room->front->stoppedByTiles != 0));
        if (room->front->posZ == floor)
        {
            if (MAP_TILE_FLOOR_SLOPE(tile) >= TILE_RISES_RIGHT)
                BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
            if (room->pairMove == PAIR_MOVE_NONE && room->front->index == 1 &&
                tile->floorSlope == TILE_HARD && tile->kind == TILE_KIND_HARD)
                BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO);
        }
        else if (room->front->posZ == blockTop)
        {
            if (MAP_TILE_BLOCK_SHAPE(tile) >= TILE_RISES_RIGHT &&
                MAP_TILE_BLOCK_SHAPE(tile) <= TILE_RISES_BACK)
                BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO | BLOCK_HAND_COMBO);
            if (room->pairMove == PAIR_MOVE_NONE && room->front->index == 1 && tile->kind == TILE_KIND_HARD &&
                tile->blockShape == TILE_HARD)
                BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO);
        }
        else if (room->pairMove == PAIR_MOVE_NONE && room->front->index == 1)
            BLOCK_COMBOS(room, BLOCK_HAMMER_COMBO);
    }

    if (room->entering)
    {
        room->front->u.bro.button->blocked = 0;
        room->back->u.bro.button->blocked = 0;
    }
    else
    {
        u8 blockedBy;

        CHECK_BUTTON(room, room->front, gButtonBlockMasks[room->front->u.bro.button->action * 2]);
        CHECK_BUTTON(room, room->back,
                     gButtonBlockMasks[room->back->u.bro.button->action * 2 + room->together]);
    }
}

/* Lets a bro run into the characters and blocks of the room: the entries from charStart (only the leading
 * one) and those from boardStart on. */
void bro_resolve_room_contacts(struct Room *room, struct FieldObj *bro)
{
    s32 start;

    if (room->charStart != 0 && bro->u.bro.leads)
        start = room->charStart;
    else if (room->boardStart != 0)
        start = room->boardStart;
    else
        start = 0;
    if (start > 0)
        OBJ_CALL(bro, resolveContacts, &room->entries[start], room->entryCount - start, 0);

    if (room->barrelStart != 0)
        start = room->barrelStart;
    else if (room->rockStart != 0)
        start = room->rockStart;
    else if (room->blockStart != 0)
        start = room->blockStart;
    else
        start = 0;
    if (start > 0)
        OBJ_CALL(bro, resolveContacts, &room->entries[start], room->entryCount - start, 0);
}

/* High jump: Mario jumps onto Luigi, who throws him up. */
void bros_start_high_jump(struct Room *room)
{
    s32 maxHeight;
    s32 jumpHeight;

    bros_halt(room);
    room->orderSwitched = 0;
    BACK_BRO_NOTE_RETURN(room);
    BACK_BRO_STAND_FOR_JUMP(room);
    BROS_SET_BUTTONS(room, ACTIONS_HIGH_JUMP);
    BROS_SET_ACTION(room, BRO_HIGH_JUMP_ON_UP);
    BROS_ENGAGE(room);
    /* 32 pixels higher than the other stands */
    maxHeight = 32;
    if (room->front->posZ > room->back->posZ && room->front->layers & room->back->layers)
        maxHeight = room->front->posZ - room->back->posZ + 32;
    jumpHeight = TO_PIXELS((OBJ_Z(room->front)) - (OBJ_Z(room->back))) + 32;
    if (jumpHeight > maxHeight)
        jumpHeight = maxHeight;
    BACK_BRO_JUMP_ONTO_FRONT(room, jumpHeight, 8);
    room->inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

extern const s8 gHopCurveHeights[]; /* of the one below, HOP_STEPS frames */

#define HOP_STEPS 25

/* One frame of the high jump. */
void bros_step_high_jump(struct Room *room)
{
    s32 x;
    s32 y;
    s32 dy;
    u32 dir;
    u32 cameDown;

    switch (room->back->action)
    {
    case BRO_HIGH_JUMP_ON_UP:
    case BRO_HIGH_JUMP_ON_DOWN:
    case BRO_HIGH_JUMP_BLOCKED_UP:
    case BRO_HIGH_JUMP_BLOCKED_DOWN:
    case BRO_HIGH_JUMP_HOP_UP:
    case BRO_HIGH_JUMP_HOP_DOWN:
    case BRO_HIGH_JUMP_OFF_UP:
    case BRO_HIGH_JUMP_OFF_DOWN:
        back_bro_step_jump(room);
        break;
    case BRO_HIGH_JUMP_SPRING:
    case BRO_HIGH_JUMP_MISSED:
    case BRO_HIGH_JUMP_LEAVE:
    { /* the one below goes down and up like a spring */
        s32 height = PIXELS(gHopCurveHeights[room->curveStep]);
        room->back->posZ = room->front->posZ;
        room->back->zOffset = room->front->zOffset + height - PIXELS(4);
        room->front->sprite->scaleY = height / 32;
        break;
    }
    case BRO_HIGH_JUMP_FLY_UP:
    case BRO_HIGH_JUMP_FLY_DOWN:
        front_bro_steer(room, room->keys);
        bro_step_motion(room->front, room->entries);
        break;
    }
    BRO_SETTLE_IN_ROOM(room, room->front);
    if (room->back->action >= BRO_HIGH_JUMP_FLY_UP && room->back->action <= BRO_HIGH_JUMP_FLY_DOWN)
    {
        room->back->onUpperFloor = room->front->onUpperFloor;
        room->back->heading = room->front->heading;
        BACK_BRO_RIDE(room, CARRY_HEIGHT);
    }
    else
    {
        BRO_SETTLE_IN_ROOM(room, room->back);
    }
    switch (room->back->action)
    {
    case BRO_HIGH_JUMP_ON_UP:
        BACK_BRO_CHECK_JUMP_ONTO(room, BRO_HIGH_JUMP_ON_DOWN, BRO_HIGH_JUMP_BLOCKED_UP,
                                 BRO_HIGH_JUMP_BLOCKED_DOWN);
        break;
    case BRO_HIGH_JUMP_ON_DOWN:
        if (obj_move_running(room->back))
            break;
        if (!bro_hits_tile(room->back))
        {
            BROS_SET_ACTION(room, BRO_HIGH_JUMP_SPRING);
        }
        else
        {
            BROS_SET_ACTION(room, BRO_HIGH_JUMP_LEAVE);
        }
        room->front->spriteOfsY = 0xFF;
        room->back->shadowKind = SHADOW_NONE;
        room->curveStep = 0;
        room->back->heading = room->front->heading;
        room->back->dir = room->front->dir;
        room->back->onUpperFloor = room->front->onUpperFloor;
        room->back->posX = room->front->posX;
        room->back->posY = room->front->posY;
        break;
    case BRO_HIGH_JUMP_SPRING:
        if (room->fastMoves || room_test_keys(room, KEYS_FRONT_BUTTON) || HIT_ABOVE(room->back))
        {
            BROS_SET_ACTION(room, BRO_HIGH_JUMP_LEAVE);
        }
        else if (room_test_keys(room, KEYS_BACK_BUTTON))
        {
            if ((u8)(room->curveStep - 4) <= HOP_STEPS - 8) /* not in the first and last 4 steps */
            {
                room->back->zOffset = room->front->zOffset + CARRY_HEIGHT;
                room->front->sprite->scaleY = SPRITE_FULL_SCALE;
                room->front->spriteOfsY = 0;
                room->back->u.bro.busy = room->front->u.bro.busy = 0;
                BRO_SNAP_TO_PIXEL(room->front);
                room->front->prev.posX = room->front->posX;
                room->front->prev.posY = room->front->posY;
                if (room->underwater)
                {
                    obj_jump_at_speed(room->front, 0x3E8, 0x20, -1);
                    room->front->moveSpeed = 0x80;
                }
                else
                {
                    obj_jump_at_speed(room->front, 0x75E, DEFAULT_GRAVITY, -1);
                    room->front->moveSpeed = 0x100;
                }
                BROS_JOIN_BOXES(room);
                room->front->sprite->scaleX = SPRITE_FULL_SCALE;
                BROS_SET_ACTION(room, BRO_HIGH_JUMP_FLY_UP);
                play_sound(SOUND_HIGH_JUMP, -1);
            }
            else
            {
                BROS_SET_ACTION(room, BRO_HIGH_JUMP_MISSED);
            }
        }

    /* fall through */
    case BRO_HIGH_JUMP_MISSED:
    case BRO_HIGH_JUMP_LEAVE:
        if ((u8)++room->curveStep != HOP_STEPS)
            break;
        if (room->back->action == BRO_HIGH_JUMP_LEAVE)
        {
            BACK_BRO_JUMP_BACK(room, 4, 10);
            room->front->spriteOfsY = 0;
            room->back->shadowKind = SHADOW_SMALL;
            room->back->state = OBJ_STATE_WALK;
            BROS_SET_ACTION(room, BRO_HIGH_JUMP_OFF_UP);
            play_sound(SOUND_BRO_JUMP, -1);
        }
        else
        {
            if (room->underwater)
                obj_jump_at_speed(room->back, 0x387, 0x35, -1);
            else
                obj_jump_at_speed(room->back, DEFAULT_JUMP_SPEED, DEFAULT_GRAVITY, -1);
            BROS_SET_ACTION(room, BRO_HIGH_JUMP_HOP_UP);
            play_sound(SOUND_BRO_JUMP, -1);
        }
        break;
    case BRO_HIGH_JUMP_HOP_UP:
        if (room->back->speedZ > 0)
            break;
        BROS_SET_ACTION(room, BRO_HIGH_JUMP_HOP_DOWN);
        break;
    case BRO_HIGH_JUMP_HOP_DOWN:

        if (room->back->zOffset > room->front->zOffset + CARRY_HEIGHT)
            break;
        BROS_SET_ACTION(room, BRO_HIGH_JUMP_SPRING);
        room->curveStep = 0;
        break;
    case BRO_HIGH_JUMP_FLY_UP: /* he above hits his head: both fall */
        if (HIT_ABOVE(room->back))
        {
            room->front->zOffset = room->back->zOffset - CARRY_HEIGHT;
            room->front->speedZ = -room->front->speedZ;
        }
        if (room->front->speedZ < 0)
        {
            BROS_SET_ACTION(room, BRO_HIGH_JUMP_FLY_DOWN);
        }

    /* fall through */
    case BRO_HIGH_JUMP_FLY_DOWN:
        if (room->front->jumpFrame != -1)
            break;
        if (room->front->standingOn != -1 && room->entries[room->front->standingOn]->type == FIELD_OBJ_ENEMY)
            break;
        BRO_SNAP_TO_PIXEL(room->front);
        BRO_SNAP_TO_PIXEL(room->back); /* the one behind jumps down behind the other */
        x = TO_PIXELS(room->back->posX) + gDirVectors[(dir = room->back->dir, dir ^= 4) * 2] / 16;
        dy = gDirVectors[dir * 2 + 1];
        y = TO_PIXELS(room->back->posY) + (room->front->u.bro.slowdown ? dy / 32 : dy / 16);
        room->back->u.bro.busy = room->front->u.bro.busy = 1;
        room->back->speedX = room->back->speedY = 0;
        room->front->speedX = room->front->speedY = 0;
        room->front->moveSpeed = room->walkSpeed;
        obj_jump_to_height(room->back, 4, BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
        obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, x, y, 0, JUMP_FRAMES(room, 8));
        room->back->shadowKind = SHADOW_SMALL;
        room->back->state = OBJ_STATE_WALK;
        BROS_PART_BOXES(room);
        room->back->linkIndex = room->front->linkIndex;
        BROS_SET_ACTION(room, BRO_HIGH_JUMP_OFF_UP);
        play_sound(SOUND_BRO_JUMP, -1);
        break;
    case BRO_HIGH_JUMP_BLOCKED_UP:
        if (room->back->speedZ < 0)
        {
            obj_end_move(room->back);
            obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, room->returnX, room->returnY, 0,
                                    JUMP_FRAMES(room, 8));
            room->back->state = OBJ_STATE_WALK;
        }
    /* fall through */
    case BRO_HIGH_JUMP_OFF_UP:
        if (room->back->speedZ < 0)
        {
            room->back->action++;
            room->front->action++;
        }
    /* fall through */
    case BRO_HIGH_JUMP_BLOCKED_DOWN:
    case BRO_HIGH_JUMP_OFF_DOWN:
        if (!room->orderSwitched && obj_compare_depth(room->back, room->front))
        {
            BACK_BRO_UNDO_STEP_AT_HEIGHT(room);
            obj_end_move(room->back);
            room->back->linkIndex = room->back->u.bro.prevLinkIndex;
            room->orderSwitched = 1;
        }
        if (room->back->jumpFrame != -1)
            break;
        cameDown = room->back->action == BRO_HIGH_JUMP_OFF_DOWN;
        BROS_SET_BUTTONS(room, ACTIONS_NORMAL);
        BROS_LAND(room);
        if (cameDown)
            bros_line_up(room, 0);
        break;
    }
}

/* Luigi jumps onto Mario to press the water out of him. */
void bros_start_spray(struct Room *room)
{
    bros_halt(room);
    room->orderSwitched = 0;
    BACK_BRO_NOTE_RETURN(room);
    BROS_SET_ACTION(room, BRO_SPRAY_ON_UP);
    BROS_ENGAGE(room);
    BACK_BRO_JUMP_ONTO_FRONT(room, TO_PIXELS(room->front->posZ - room->back->posZ) + 32, 10);
    BROS_RESET_ANIM_SPEED(room);
    room->inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

/* Luigi hits Mario with the hammer so that he spits the water out. */
void bros_start_spit(struct Room *room)
{
    bros_halt(room);
    room->back->shadowOnGround = 1;
    BROS_SET_ACTION(room, BRO_SPIT_SWING);
    BROS_ENGAGE(room);
    room->back->airborne = 1;
    room->back->u.bro.onTileCorners = 0;
    room->back->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->back, BRO_SPRITE_LUIGI_HAMMER);
    obj_jump_to_height(room->back, 16, BRO_JUMP_GRAVITY >> room->underwater, room->walkSpeed);
    BROS_RESET_ANIM_SPEED(room);
    room->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
    room->inAction = 1;
    play_sound(SOUND_HAMMER_SWING, -1);
}

/* Mario spits everything out because he has had enough, or because something else begins. */
void bros_start_spit_out(struct Room *room)
{
    bros_halt(room);
    BROS_SET_ACTION(room, BRO_SPIT_ALL);
    BROS_ENGAGE(room);
    room->back->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->back, BRO_SPRITE_LUIGI_WAITS_FOR_WATER);
    room->front->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(room->front, BRO_SPRITE_MARIO_SPIT);
    BROS_RESET_ANIM_SPEED(room);
    shot_start(room->shots[0], TOOL_SPIT_ALL, room->front, 0);
    room->timer = 70;
    room->inAction = 1;
    play_sound(SOUND_SPRAY, -1);
}

/* The same for one bro on his own. */
void bro_start_spit_out(struct Room *room, struct FieldObj *bro)
{
    bros_stop(room, 1, 1);
    bro->action = BRO_SPIT_ALL;
    bro->u.bro.busy = 1;
    bro->spriteOfsY = 0;
    bro->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(bro, BRO_SPRITE_MARIO_SPIT);
    bro->animSpeed = bro->sprite->animSpeed = room->animSpeed;
    shot_start(room->shots[0], TOOL_SPIT_ALL, room->front, 0);
    bro->u.bro.counter = 70;
    room->inAction = 1;
    play_sound(SOUND_SPRAY, -1);
}

/* For the scripts: what comes out of the bros' shot now. 0 nothing, 1 only the action runs, else the
 * kind of the first shot that flies. */
u32 bros_shot_state(struct Room *room)
{
    s32 slot;

    for (slot = 0; slot < ROOM_SHOTS; slot++)
    {
        if (room->shots[slot]->active)
            return room->shots[slot]->kind == TOOL_SPRAY  ? TOOL_SPRAY
                   : room->shots[slot]->kind == TOOL_SPIT ? TOOL_SPIT
                                                          : TOOL_SPIT_ALL;
    }
    return room->pairMove == PAIR_MOVE_WATER;
}

extern const u16 gSpitHammerHeights[];
extern const u16 gSpraySizes[]; /* how high the one behind stands, and how wide Mario gets, for each step */

/* Mario gets lower and wider the more the one behind presses him down. */
#define SQUEEZE_FRONT_BRO(room)                                                                 \
    {                                                                                           \
        height = PIXELS(gSpraySizes[(SPRAY_STEPS - (room)->curveStep) * 2]);                    \
        (room)->back->zOffset = height - PIXELS(4);                                             \
        (room)->front->sprite->scaleY = height / 32;                                            \
        (room)->front->sprite->scaleX = gSpraySizes[(SPRAY_STEPS - (room)->curveStep) * 2 + 1]; \
    }

#define SPRAY_STEPS 8

/* One frame of drinking, spraying and spitting. */
void bros_step_water(struct Room *room)
{
    s32 height;
    u32 cameDown;

    if (room->back->action == BRO_SPIT_ALL)
    {
        if (--room->timer != 0)
            return;
        BROS_SET_BUTTONS(room, ACTIONS_NORMAL);
        BROS_SET_ACTION(room, ACTION_STAND);
        BROS_RESET_SPEED(room);
        BROS_RELEASE(room);
        room->front->u.bro.waterFilled = 0;
        room->pairMove = PAIR_MOVE_NONE;
        room->maySwitch = 1;
        room->inAction = 0;
        room->back->state = OBJ_STATE_TURN_WALK;
        bro_set_sprite(room->back, BRO_SPRITE_LUIGI);
        room->front->state = OBJ_STATE_TURN_WALK;
        bro_set_sprite(room->front, BRO_SPRITE_MARIO);
        FRONT_BRO_RESTORE_BUTTON(room);
        bro_update_button(room, room->front, 0, 0);
        shot_end(room->shots[0]);
        bros_line_up(room, 0);
        return;
    }
    if (room->back->action >= BRO_SPIT_SWING && room->back->action <= BRO_SPIT_BACK)
    {
        obj_check_move_end(room->front);
        switch (room->back->action)
        {
        case BRO_SPIT_SWING:
            obj_step_jump(room->back);
            if (room->fastMoves)
                obj_step_jump(room->back);
            BACK_BRO_STAY_ABOVE_FRONT(room);

            /* a new frame of the hammer; with frame 4 it hits */
            if (room->back->sprite->frameTime <= (u32)room->animSpeed)
            {
                room->front->sprite->scaleY = gSpitHammerHeights[room->back->sprite->frame];
                if (room->back->sprite->frame == 4)
                {
                    room->waterShots--;
                    shot_start(room->shots[room->waterShots], TOOL_SPIT, room->front, 0);
                    play_sound(SOUND_SPLASH, -1);
                }
            }
            if (!room->back->sprite->flags.bits.animDone)
                return;
            room->timer = 20;

            sprite_set_anim(room->back->sprite, room->back->sprite->anim + 5, 0, NULL, 0);
            BROS_SET_ACTION(room, BRO_SPIT_PAUSE);
            return;
        case BRO_SPIT_PAUSE:
            room->timer -= 1 << room->fastMoves;
            if (room->timer > 0)
                return;
            room->timer = 0;
            room->front->sprite->scaleY = SPRITE_FULL_SCALE;
            room->back->state = OBJ_STATE_TURN_WALK;
            bro_set_sprite(room->back, BRO_SPRITE_LUIGI);
            if (!room->noCombos)
                BACK_BRO_WALK_TO_FRONT(room, TO_PIXELS(room->front->posZ), room->walkSpeed);
            BROS_SET_ACTION(room, BRO_SPIT_BACK);
            room->back->shadowOnGround = 0;
            if (room->waterShots != 0)
                return;
            bro_set_sprite(room->front, BRO_SPRITE_MARIO);
            room->front->sprite->scaleY = SPRITE_FULL_SCALE;
            return;
        case BRO_SPIT_BACK:
            if ((bro_is_stuck(room, room->back) == 0 && room->back->zOffset == 0) ||
                obj_move_running(room->back) == 0)
            {
                BRO_STOP_ON_PIXEL(room->back);
                BROS_SET_ACTION(room, ACTION_STAND);
                BROS_RELEASE(room);
                BRO_STAND_ON_FLOOR(room->back);
                bros_line_up(room, 0);
                room->inAction = 0;
                if (room->waterShots == 0)
                {
                    BROS_SET_BUTTONS(room, ACTIONS_NORMAL);
                    {
                        struct FieldObj *back = room->back;
                        struct FieldObj *front = room->front;
                        back->savedMoveSpeed = front->savedMoveSpeed = room->walkSpeed;
                        back->moveSpeed = front->moveSpeed = room->walkSpeed;
                        back->walkSpeed = front->walkSpeed = room->walkSpeed;
                    }
                    FRONT_BRO_LOSE_WATER(room);
                    room->maySwitch = 1;
                    room->pairMove = PAIR_MOVE_NONE;
                }
                else if (room->fastMoves)
                    bro_start_spit_out(room, room->front);
            }
            else
            {
                BRO_WALK_ON(room, room->back);
            }
            return;
        }
        return;
    }
    switch (room->back->action)
    {
    case BRO_SPRAY_ON_UP:
    case BRO_SPRAY_ON_DOWN:
    case BRO_SPRAY_BLOCKED_UP:
    case BRO_SPRAY_BLOCKED_DOWN:
    case BRO_SPRAY_OFF_UP:
    case BRO_SPRAY_OFF_DOWN:
        back_bro_step_jump(room);
        break;
    case BRO_SPRAY_PRESS:
        room->curveStep--;
        room->timer--;
        if (room->curveStep >= 0)
        {
            SQUEEZE_FRONT_BRO(room);
        }
        break;
    case BRO_SPRAY_OUT:
        room->timer--;
        break;
    case BRO_SPRAY_STRETCH:
        room->curveStep++;
        SQUEEZE_FRONT_BRO(room);
        break;
    }
    BRO_SETTLE_IN_ROOM(room, room->front);
    BRO_SETTLE_IN_ROOM(room, room->back);
    switch (room->back->action)
    {
    case BRO_SPRAY_ON_UP:
        BACK_BRO_CHECK_JUMP_ONTO(room, BRO_SPRAY_ON_DOWN, BRO_SPRAY_BLOCKED_UP, BRO_SPRAY_BLOCKED_DOWN);
        break;
    case BRO_SPRAY_ON_DOWN:
        if (obj_move_running(room->back))
            break;
        BROS_SET_ACTION(room, BRO_SPRAY_PRESS);
        room->curveStep = SPRAY_STEPS;
        room->back->heading = room->front->heading;
        room->back->dir = room->front->dir;
        room->soundTimer = 4;
        break;
    case BRO_SPRAY_PRESS:
        if (--room->soundTimer == 0)
            play_sound(SOUND_SPRAY, -1);
        if (room->curveStep >= 0)
            break;
        BROS_SET_ACTION(room, BRO_SPRAY_OUT);
        room->waterShots = 0;
        room->timer = 60;
        break;
    case BRO_SPRAY_OUT:
        if (room->timer < 0)
        {
            room->maySwitch = 1;
            bro_set_sprite(room->front, BRO_SPRITE_MARIO);
            room->front->spriteKind = BRO_SPRITE_MARIO;
            room->front->idOverridden = 0;
            room->front->stateChanged = 0;
            BROS_SET_ACTION(room, BRO_SPRAY_STRETCH);
            break;
        }
        shot_start(room->shots[room->waterShots], TOOL_SPRAY, room->front, room->timer / 4);
        room->waterShots++;
        break;
    case BRO_SPRAY_STRETCH:
        if (room->curveStep != SPRAY_STEPS)
            break;
        BACK_BRO_JUMP_BACK(room, 4, 10);
        room->back->state = OBJ_STATE_WALK;
        BROS_SET_ACTION(room, BRO_SPRAY_OFF_UP);
        break;
    case BRO_SPRAY_BLOCKED_UP:
        if (room->back->speedZ < 0)
        {
            obj_end_move(room->back);
            obj_start_straight_move(room->back, MOVE_BY_FRAMES, 0, room->returnX, room->returnY, 0,
                                    JUMP_FRAMES(room, 8));
            room->back->state = OBJ_STATE_WALK;
        }
    /* fall through */
    case BRO_SPRAY_OFF_UP:
        if (room->back->speedZ < 0)
        {
            room->back->action++;
            room->front->action++;
        }
    /* fall through */
    case BRO_SPRAY_BLOCKED_DOWN:
    case BRO_SPRAY_OFF_DOWN:
        if (!room->orderSwitched && obj_compare_depth(room->back, room->front))
        {
            BACK_BRO_UNDO_STEP(room);
            obj_end_move(room->back);
            room->orderSwitched = 1;
        }
        if (room->back->jumpFrame != -1)
            break;
        if (room->back->action == BRO_SPRAY_OFF_DOWN)
        {
            BROS_SET_BUTTONS(room, ACTIONS_NORMAL);
            BROS_RESET_SPEED(room);
            FRONT_BRO_LOSE_WATER(room);
            room->waterShots = 0;
            room->pairMove = PAIR_MOVE_NONE;
            cameDown = 1;
        }
        else
            cameDown = 0;
        BROS_LAND(room);
        if (cameDown)
            bros_line_up(room, 0);
        if (room->fastMoves)
            bro_start_spit_out(room, room->front);
        break;
    }
}

/* The object the bro touches */
static inline struct FieldObj *bro_touched_obj(struct Room *room, struct FieldObj *bro)
{
    return room->entries[bro->u.bro.contactIndex];
}

/* Spin jump: Luigi jumps over to Mario and whirls him around. */
void bros_start_spin_jump(struct Room *room)
{
    s32 maxHeight;
    s32 jumpHeight;

    bros_stop(room, 1, 1);
    bros_update_buttons(room, 1);
    room->orderSwitched = 0;
    BACK_BRO_NOTE_RETURN(room);
    BROS_SET_BUTTONS(room, ACTIONS_SPIN_JUMP);
    BROS_SET_ACTION(room, BRO_SPIN_ON_UP);
    BROS_ENGAGE(room);
    room->spinPad = 0;
    room->savedDir = room->front->dir;

    /* 36 pixels higher than the other stands */
    maxHeight = 36;
    if (OBJ_Z(room->front) > OBJ_Z(room->back))
    {
        if (room->front->layers & room->back->layers)
            maxHeight = room->front->posZ - room->back->posZ + 36;
    }
    jumpHeight = TO_PIXELS((OBJ_Z(room->front)) - (OBJ_Z(room->back))) + 36;
    if (jumpHeight > maxHeight)
        jumpHeight = maxHeight;

    BACK_BRO_JUMP_ONTO_FRONT(room, jumpHeight, 8);
    room->inAction = 1;
    play_sound(SOUND_BRO_JUMP, -1);
}

/* While the bros spin low enough over the peg they touch they go on turning on it. */
void bros_spin_onto_peg(struct Room *room)
{
    struct FieldObj *peg;
    s32 brosZ;
    s32 pegZ;

    if (room->front->action != BRO_SPIN_FLY && room->front->action != BRO_SPIN_FROM_PEG)
        return;
    brosZ = TO_PIXELS(OBJ_Z(room->front));
    peg = bro_touched_obj(room, room->front);
    pegZ = OBJ_Z(peg);
    if (pegZ < 0)
        pegZ += ONE_PIXEL - 1;
    pegZ >>= 8;
    if (brosZ + 8 < pegZ)
        return;
    if (brosZ - 8 > pegZ)
        return;
    BROS_SET_ACTION(room, BRO_SPIN_TO_PEG);
    room->back->u.bro.busy = room->front->u.bro.busy = 1;
    peg = bro_touched_obj(room, room->front);
    obj_start_straight_move(room->front, MOVE_BY_SPEED, 0, TO_PIXELS(peg->posX), TO_PIXELS(peg->posY),
                            TO_PIXELS(OBJ_Z(room->front)), 0);
    room->iconsForce = 1;
    room->front->stoppedByObjs = 1;
    room->front->autoPriority = 0;
    /* the peg is drawn between the two */
    {
        struct Sprite *sprite = room->front->sprite;
        sprite->priority.bits.prio0 = sprite->priority.bits.prio1 =
            bro_touched_obj(room, room->front)->sprite->priority.bits.prio1;
    }
    room->back->autoPriority = 0;
    {
        struct Sprite *sprite = room->back->sprite;
        sprite->priority.bits.prio0 = sprite->priority.bits.prio1 =
            bro_touched_obj(room, room->front)->sprite->priority.bits.prio0;
    }
    sound_stop_song(SOUND_SPIN);
    play_sound(SOUND_PEG, -1);
}

/* A whirlwind takes the spinning bros up; it carries them 96 pixels high. */
void bros_spin_into_whirl(struct Room *room)
{
    struct FieldObj *whirlwind;

    if ((room->front->action < BRO_SPIN_READY || room->front->action > BRO_SPIN_FALL) &&
        room->front->action != BRO_SPIN_WHIRL_GLIDE)
        return;
    whirlwind = room->entries[room->front->u.bro.contactIndex];
    room->spinEntry = room->front->u.bro.contactIndex;
    room->spinZ = OBJ_Z(whirlwind) + PIXELS(96);
    BROS_SET_ACTION(room, BRO_SPIN_TO_WHIRL);
    room->back->u.bro.busy = room->front->u.bro.busy = 1;
    obj_start_straight_move(room->front, MOVE_BY_SPEED, 0, TO_PIXELS(whirlwind->posX),
                            TO_PIXELS(whirlwind->posY), TO_PIXELS(OBJ_Z(room->front)), 0);
    room->iconsForce = 1;
    room->spinTimer = 2;
    room->front->stoppedByObjs = 1;
    room->front->autoPriority = 0;
    room->front->sprite->priority.bits.prio0 = room->front->sprite->priority.bits.prio1 =
        whirlwind->sprite->priority.bits.prio1;
    room->back->autoPriority = 0;
    room->back->sprite->priority.bits.prio0 = room->back->sprite->priority.bits.prio1 =
        whirlwind->sprite->priority.bits.prio1;
    /* the whirlwind is drawn behind them */
    whirlwind->sprite->priority.bits.prio0 = whirlwind->sprite->priority.bits.prio1 - 1;
    whirlwind->autoPriority = 0;
    room->front->followsFloor = 0;
    room->back->state = room->front->state = OBJ_STATE_WALK;
}
