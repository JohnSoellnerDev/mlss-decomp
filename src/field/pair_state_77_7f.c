/* Pair start for state 0x77 and the push and carry states 0x77 to 0x7F. */

#include "global.h"
#include "field/bros.h"
#include "struct/room.h"
#include "struct/stack_arg.h"
#include "field/map_loader.h"
#include "field/pair_steps.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "field/obj_boxes.h"
#include "field/obj_child_forward.h"
#include "field/obj_flags.h"
#include "field/obj_tile_collide.h"
#include "scene/entity_update.h"
#include "scene/scene_obj_state.h"
#include "system/agb_main.h"
#include "field/obj_move.h"
#include "field/pair_state_77_7f.h"
#include "globals.h"
#include "struct/vtable.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "struct/bro_sprite.h"

/* A key tick of timer26E and the record B loads at that tick. */
extern struct GlowStep gSyncChargeSteps[];

u8 bro_check_exit(void *obj, void *sub, u8 engage, u8 zoneFlag, ByteArg flag2);

/* bros_update_buttons, whose argument has to be a byte here to match */
static inline void bros_update_buttons_u8(struct Room *room, u8 which)
{
    if (which & 1)
    {
        bro_restore_action_set(room->front);
        bro_update_button(room, room->front, 0, 0);
    }
    if (which > 1)
    {
        bro_restore_action_set(room->back);
        bro_update_button(room, room->back, room->together, 0);
    }
}

/* Sync technique: Mario electrifies Luigi, who then does what Mario does. */
void bros_start_sync(struct Room *obj)
{
    u8 *fa;
    u8 *fb;
    u16 zero;

    bros_stop(obj, 1, 1);
    bros_update_buttons_u8(obj, 1);

    fb = (u8 *)(obj->back)->u.bro.button;
    fa = (u8 *)(obj->front)->u.bro.button;
    zero = 0;
    fa[0] = 0xD;
    fb[0] = 0xD;
    obj->back->action = obj->front->action = BRO_SYNC_CHARGE;
    BROS_ENGAGE(obj);
    obj->back->airborne = 1;
    obj->back->followsFloor = 0;
    obj->back->u.bro.insideObj = 1;
    obj->back->u.bro.onTileCorners = 1;
    bro_attach_glow(obj->back, 2);

    obj->unk26A_6 = 0;
    obj->timer = zero;
    obj->maySwitch = 0;
    obj->inAction = 1;
    obj->front->state = 4;
    bro_set_sprite(obj->front, BRO_SPRITE_MARIO_GETS_ZAPPED);
    obj->back->state = 4;
    bro_set_sprite(obj->back, BRO_SPRITE_LUIGI_HAND);
    obj->pairMove = PAIR_MOVE_SYNC;
    play_sound(SOUND_THUNDER_CHARGE, -1);
}

/* The bro steps on a spot that shows something on layer 3 for the first time. */
static inline void bro_mark_link(struct Room *obj, struct FieldObj *sub)
{
    s32 idx = obj_link_on_floor(sub);

    if (idx >= 0)
    {
        s32 mask;

        if (!(obj->linksReported & (mask = 1 << idx)))
        {
            u32 lo;

            field_map_make_changes_by_id(obj->map, idx);
            lo = obj->linksReported;
            obj->linksReported = lo | mask;
            play_sound(SOUND_SECRET, -1);
        }
    }
}

/* One frame of walking in step (BRO_SYNC and on). */
void bros_step_sync(struct Room *obj)
{
    s32 settle;

    if (obj->phase > ROOM_ENTER)
    {
        if ((obj->front->action >= BRO_SYNC_STAND && obj->front->action <= BRO_SYNC_WALK) &&
            obj->back->action > BRO_SYNC_FLAME && obj->back->action <= BRO_SYNC_WALK)
        {
            u16 ofsX = 0;
            u16 ofsY = 0;
            u8 dir;

            if (!obj->front->u.bro.busy && obj->keys != NULL)
            {
                u32 code = (obj->keys->held & DPAD_ANY) >> 4;

                dir = gDpadHeadingTable[code];
                if (dir != 0xFF)
                {
                    ofsX = gTileCodeOffsets[code * 2];
                    ofsY = gTileCodeOffsets[code * 2 + 1];
                }
            }
            obj->front->speedX = obj->back->speedX = ofsX;
            obj->front->speedY = obj->back->speedY = ofsY;
            if (ofsX != 0 || ofsY != 0)
            {
                obj->front->action = obj->back->action = BRO_SYNC_WALK;
                obj->front->heading = obj->back->heading = dir;
            }
            else
            {
                obj->front->action = obj->back->action = BRO_SYNC_STAND;
            }
        }
        else if (obj->front->action == BRO_SYNC_FOLLOW || obj->back->action == BRO_SYNC_FOLLOW)
        {
            back_bro_follow_trail(obj);
        }

        bro_step_motion(obj->front, obj->entries);
        bro_step_motion(obj->back, obj->entries);

        if (obj->front->u.bro.wasInZone || obj->back->u.bro.wasInZone)
        {
            obj->front->u.bro.wasInZone = obj->back->u.bro.wasInZone = 1;
        }
        {
            u8 zero = 0;
            u8 engaged;

            engaged = bro_check_exit(obj, obj->front, obj->front->action == BRO_SYNC_WALK, 1, zero);
            if (engaged == 0)
                bro_check_exit(obj, obj->back, obj->front->action == BRO_SYNC_WALK, 1, engaged);
        }
        {
            struct FieldObj *lead;
            struct FieldObj *follow;
            s32 x;
            s32 y;

            if (obj->back->action == BRO_SYNC_FALL || obj->back->action > BRO_SYNC_FOLLOW)
            {
                lead = obj->back;
                follow = obj->front;
            }
            else
            {
                lead = obj->front;
                follow = obj->back;
            }
            x = lead->posX;
            y = lead->posY;
            bro_resolve_room_contacts(obj, lead);
            obj_check_move_end(lead);
            obj_check_move_end(follow);
            OBJ_CALL(lead, stopAtTiles);
            follow->posX -= x - lead->posX;
            follow->posY -= y - lead->posY;
            x = follow->posX;
            y = follow->posY;
            bro_resolve_room_contacts(obj, follow);
            OBJ_CALL(follow, stopAtTiles);
            if (follow->action == BRO_SYNC_FOLLOW && HIT_TILE(follow))
            {
                follow->posX = lead->posX;
                follow->posY = lead->posY;
            }
            else
            {
                lead->posX -= x - follow->posX;
                lead->posY -= y - follow->posY;
            }
        }
        bro_settle_on_floor(obj->front, obj->entries, 0, 0);
        bro_settle_on_floor(obj->back, obj->entries, 0, 0);
        bro_mark_link(obj, obj->front);
        bro_mark_link(obj, obj->back);
    }
    /* A part in 0x7C whose entry is gone ends its move (0x7E); one in 0x7D that found an entry
       goes back to 0x7C and stops. */
    settle = 0;

    switch (obj->front->action)
    {
    case BRO_SYNC_FALL:
        if (obj->front->jumpFrame == -1)
            obj->front->action = BRO_SYNC_LANDED;
        else if (obj->back->action == BRO_SYNC_FOLLOW)
            bros_extend_trail(obj);
        break;
    case BRO_SYNC_FOLLOW:
        if (obj->front->jumpFrame >= 0)
        {
            struct FieldObj *a2;

            obj->front->action = BRO_SYNC_FALL;
            a2 = obj->front;
            a2->speedY = settle;
            a2->speedX = settle;
        }
        break;
    }

    switch (obj->back->action)
    {
    case BRO_SYNC_FALL:
        if (obj->back->jumpFrame == -1)
            obj->back->action = BRO_SYNC_LANDED;
        else if (obj->front->action == BRO_SYNC_FOLLOW)
            bros_extend_trail(obj);
        break;
    case BRO_SYNC_FOLLOW:
        if (obj->back->jumpFrame >= 0)
        {
            struct FieldObj *b2;

            obj->back->action = BRO_SYNC_FALL;
            b2 = obj->back;
            b2->speedY = 0;
            b2->speedX = 0;
        }
        break;
    }

    if (obj->front->action == BRO_SYNC_LANDED && obj->back->action == BRO_SYNC_LANDED)
    {
        settle = 2;
    }
    else if (obj->front->slopeDir || obj->back->slopeDir)
    {
        settle = 2;
    }
    else if (obj->phase <= ROOM_PLAY)
    {
        switch (obj->back->action)
        {
        case BRO_SYNC_CHARGE:
            if (obj->timer < HAND_CHARGE_FRAMES)
            {
                struct GlowStep *entry;
                u32 i;

                obj->timer++;
                entry = gSyncChargeSteps;
                for (i = 0; i < 4; i++, entry++)
                {
                    if (entry->frame == obj->timer)
                    {
                        sprite_set_anim(obj->back->u.bro.attached, entry->anim, 0, NULL, 0);
                        if (obj->timer == HAND_CHARGE_FRAMES - 1)
                        {
                            sound_stop_song(SOUND_THUNDER_CHARGE);
                            play_sound(SOUND_THUNDER_READY, -1);
                        }
                    }
                }
            }
            if (obj->fastMoves)
            {
                settle = 2;
                break;
            }

            if (obj->keys->held & obj->back->u.bro.button->key)
                break;
            if (obj->timer < HAND_CHARGE_FRAMES)
            {
                sound_stop_song(SOUND_THUNDER_CHARGE);
                settle = 2;
                break;
            }
            sound_stop_song(SOUND_THUNDER_READY);
            obj->back->action = obj->front->action = BRO_SYNC_THROW;
            OBJ_CALL(obj->back, syncFacing, 1);
            obj->back->sprite->flags.bits.mode = ANIM_HOLD_LAST;
            play_sound(SOUND_SYNC, -1);
            break;
        case BRO_SYNC_THROW:

            if (!obj->back->sprite->flags.bits.animDone)
                break;
            obj->back->state = 0;
            obj->back->action = obj->front->action = BRO_SYNC_FLAME;
            sprite_set_anim(obj->back->u.bro.attached, GLOW_THROWN, 0, NULL, 0);
            obj->back->u.bro.attached->flags.bits.mode = ANIM_HOLD_LAST;
            break;
        case BRO_SYNC_FLAME:
        {
            struct FieldObj **slotB = &obj->back;
            struct FieldObj **entry;
            s32 i;

            if ((*slotB)->u.bro.attached->anim != GLOW_THROWN)
                break;
            if (!(*slotB)->u.bro.attached->flags.bits.animDone)
                break;
            (*slotB)->u.bro.busy = obj->front->u.bro.busy = 0;
            obj->front->action = (*slotB)->action = BRO_SYNC_STAND;
            bros_line_up(obj, 0);
            obj->front->state = 1;
            (*slotB)->state = 2;
            sprite_set_anim((*slotB)->u.bro.attached, GLOW_OUT, 0, NULL, 0);
            bro_set_sprite(obj->front, BRO_SPRITE_MARIO_ZAPPED);
            bro_set_sprite(*slotB, BRO_SPRITE_LUIGI_SYNC);
            obj->timer = 0xF0;
            (*slotB)->u.bro.onTileCorners = bro_hits_tile(*slotB);
            (*slotB)->airborne = (*slotB)->u.bro.onTileCorners;
            entry = &obj->entries[2];
            for (i = 0; i < obj->entryCount - 2; i++, entry++)
            {
                if (bro_overlaps_obj(obj->back, *entry))
                    break;
            }
            if (i == obj->entryCount - 2)
                obj->back->u.bro.insideObj = 0;
            obj->flying = 0;
            break;
        }
        case BRO_SYNC_STAND:
        case BRO_SYNC_WALK:
        {
            struct FieldObj **slotB;

            if (obj->phase <= ROOM_ENTER)
                break;
            if (room_test_keys(obj, KEYS_CHANGE_PLACES) || room_test_keys(obj, KEYS_FRONT_BUTTON) ||
                room_test_keys(obj, KEYS_BACK_BUTTON) || room_test_keys(obj, KEYS_FRONT_SWITCH) ||
                room_test_keys(obj, KEYS_BACK_SWITCH))
                play_buzzer(obj);

            if (obj->front->jumpFrame >= 0)
            {
                obj->front->action = BRO_SYNC_FALL;
            }
            else if (obj->back->jumpFrame >= 0)
            {
                bros_line_up(obj, 1);
                obj->front->action = BRO_SYNC_FOLLOW;
                obj->catchUp = 1;
            }
            if (obj->back->jumpFrame >= 0)
            {
                obj->back->action = BRO_SYNC_FALL;
            }
            else if (obj->front->jumpFrame >= 0)
            {
                if (bro_hits_tile(obj->back))
                {
                    BACK_BRO_PUT_ONTO_FRONT(obj);
                }
                bros_line_up(obj, 0);
                obj->back->action = BRO_SYNC_FOLLOW;
                obj->catchUp = 1;
            }

            slotB = &obj->back;
            if ((*slotB)->zOffset == 0)
                (*slotB)->followsFloor = 1;
            if (FIELD_OBJ_BYTE(*slotB, 0x35A) & 2)
            {
                (*slotB)->u.bro.onTileCorners = bro_hits_tile(*slotB);
                (*slotB)->airborne = (*slotB)->u.bro.onTileCorners;
            }
            if ((*slotB)->u.bro.insideObj)
            {
                struct FieldObj **entry = &obj->entries[2];
                s32 i;

                for (i = 0; i < obj->entryCount - 2; i++, entry++)
                {
                    if (bro_overlaps_obj(obj->back, *entry))
                        break;
                }
                if (i == obj->entryCount - 2)
                    obj->back->u.bro.insideObj = 0;
            }

            if (obj->front->action > BRO_SYNC_WALK || obj->back->action > BRO_SYNC_WALK)
            {
                slotB = &obj->back;
                bro_set_sprite(*slotB, BRO_SPRITE_LUIGI);
                bro_set_sprite(obj->front, BRO_SPRITE_MARIO);
                (*slotB)->state = 2;
                obj->front->state = 2;
                unlink_d54((*slotB)->u.bro.attached);
                (*slotB)->followsFloor = 1;
                {
                    struct FieldObj *a = obj->front;
                    struct FieldObj *b = *slotB;
                    b->speedY = 0;
                    b->speedX = 0;
                    a->speedY = 0;
                    a->speedX = 0;
                }
                sound_stop_song(SOUND_SYNC);
                break;
            }
            if (!obj->unk26A_6)
                obj->timer--;
            if (!obj->fastMoves && obj->timer > 0)
                break;
            settle = 2;
            break;
        }
        case BRO_SYNC_BACK:
        {
            struct FieldObj **slotB = &obj->back;

            if (!((bro_is_stuck(obj, *slotB) || ((*slotB)->zOffset != 0 && (*slotB)->standingOn == -1)) &&
                  obj_move_running(*slotB)))
            {
                if (obj_move_running(obj->back) == 1)
                {
                    BRO_SNAP_TO_PIXEL(obj->back);
                }
                obj_end_move(obj->back);
                settle = 2;
            }
            else
            {
                obj_step_move(*slotB, obj->entries);
                obj_check_move_end(*slotB);
                bro_settle_on_floor(*slotB, obj->entries, 0, 0);
            }
            break;
        }
        }
    }

    if (settle != 0)
    {
        struct FieldObj *b0 = obj->back;
        struct FieldObj *a0 = obj->front;

        b0->moveSpeed = a0->moveSpeed = obj->walkSpeed;
        b0->walkSpeed = a0->walkSpeed = obj->walkSpeed;
        obj->back->heading = obj->back->dir << 5;
        obj->front->heading = obj->front->dir << 5;
        obj->back->state = 3;
        obj->front->state = 3;
        bro_set_sprite(obj->back, BRO_SPRITE_LUIGI);
        bro_set_sprite(obj->front, BRO_SPRITE_MARIO);
        unlink_d54(obj->back->u.bro.attached);
        sound_stop_song(SOUND_THUNDER_READY);
        sound_stop_song(SOUND_SYNC);
        if (settle == 1)
        {
            obj->back->followsFloor = 0;
            obj->front->speedX = obj->back->speedX = 0;
            obj->front->speedY = obj->back->speedY = 0;
            obj_start_straight_move(obj->back, MOVE_BY_SPEED, 0, obj->front->posX / 0x100,
                                    obj->front->posY / 0x100,
                                    (obj->front->posZ + obj->front->zOffset) / 0x100, obj->walkSpeed);
            obj->back->action = obj->front->action = BRO_SYNC_BACK;
        }
        else
        {
            u8 *fb = (u8 *)obj->back->u.bro.button;

            obj->front->u.bro.button->actionSet = ACTIONS_NORMAL;
            fb[0] = 0;
            obj->back->action = obj->front->action = ACTION_STAND;
            obj->back->u.bro.busy = obj->front->u.bro.busy = 0;
            obj->back->u.bro.joined = obj->front->u.bro.joined = 0;
            obj->back->airborne = 0;
            obj->back->followsFloor = 1;
            obj->back->u.bro.insideObj = 0;
            obj->back->u.bro.onTileCorners = 0;
            obj->pairMove = PAIR_MOVE_NONE;
            obj->inAction = 0;
            obj->maySwitch = 1;
            obj->flying = 0;
            bros_line_up(obj, 0);
        }
    }
}
