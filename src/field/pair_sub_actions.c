/* Pair state checks and helpers, sub-action start and stop, the pair's animation update and the
 * step of both members. */

#include "global.h"
#include "struct/script.h"
#include "struct/room.h"
#include "field/map_loader.h"
#include "field/obj_entry_update.h"
#include "field/obj_flags.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"
#include "field/obj_settle_on_tiles.h"
#include "field/pair_steps.h"
#include "field/pair_sub_actions.h"
#include "field/pair_units.h"
#include "gfx/sprite_parts.h"
#include "hero/hero_follow.h"
#include "scene/obj_blocks.h"
#include "scene/pair_frame.h"
#include "text/text_window.h"
#include "field/obj_child_forward.h"
#include "field/obj_collision.h"
#include "scene/scene_modes.h"
#include "system/agb_main.h"
#include "globals.h"
#include "struct/vtable.h"
#include "struct/field_obj.h"
#include "struct/sprite.h"
#include "struct/bro_slot.h"

extern const u8 gEntryValueRemap[];

void bros_stop_surf(struct Room *obj)
{
    obj->subB->action = obj->subA->action = BRO_SURF_STOP;
}

/* For the scripts: do the bros dash (contact tool 0x15 or 0x1C)? */
u8 bros_dashing(struct Room *pair)
{
    u32 hit = 0;
    s8 kind = pair->subA->u.bro.pose;
    if (kind == 0x1C || kind == 0x15)
    {
        hit = 1;
    }
    return hit;
}

/* 1 while a whirlwind carries the bros. After that the camera and the height are theirs again. */
u8 bros_in_whirl(struct Room *obj)
{
    u16 *flags;
    s32 mask = ~0x180;
    if (obj->subA->action >= BRO_SPIN_TO_WHIRL && obj->subA->action <= BRO_SPIN_WHIRL_UP)
        return 1;
    flags = (u16 *)((u8 *)obj + 0x20A);
    *flags = mask & *flags;
    return 0;
}

/* 1 while the bros turn on a peg. */
u8 bros_on_peg(struct Room *pair)
{
    if (pair->subA->action >= BRO_SPIN_TO_PEG && pair->subA->action <= BRO_SPIN_ON_PEG)
        return 1;
    pair->iconsForce = 0;
    return 0;
}

/* Is the high jump or the spin jump under way? */
u8 bros_pair_jumping(struct Room *pair)
{
    if (pair->subA->action >= BRO_HIGH_JUMP_ON_UP && pair->subA->action <= BRO_HIGH_JUMP_HOP_DOWN)
    {
        return 1;
    }
    if (pair->subA->action < BRO_SPIN_ON_UP || pair->subA->action > BRO_SPIN_READY)
    {
        return 0;
    }
    return 1;
}

/* Is one of the bros doing something other than walking, jumping and using his own tool? */
u8 bros_in_technique(struct Room *pair)
{
    if (pair->subA->action > BRO_HAND_FLAME)
    {
        return 1;
    }
    if (pair->subB->action > BRO_HAND_FLAME)
    {
        return 1;
    }
    return 0;
}

void bros_end_pair_move_unstuck(struct Room *pair, u32 phase)
{
    bros_end_pair_move(pair, phase, 1);
}

/* The hammers the bros have: 0 none, 1 normal, 2 super, 3 ultra. */
u32 hammer_level(void *obj)
{
    u32 stage;
    if (test_flag(gSaveData->roomFlags, NULL, 0x205) == 0)
    {
        if (test_flag(gSaveData->roomFlags, NULL, 0x204) == 0)
        {
            stage = test_flag(gSaveData->roomFlags, NULL, 0x203) != 0;
        }
        else
        {
            stage = 2;
        }
    }
    else
    {
        stage = 3;
    }
    return stage;
}

/* The bros walk past each other to change places; when both have arrived the other one leads. */
void bros_step_change_places(struct Room *obj)
{
    obj_step_move(obj->subA, obj->entries);
    obj_step_move(obj->subB, obj->entries);
    if (obj_move_running(obj->subA) == 0 && obj_move_running(obj->subB) == 0)
    {
        select_sub_pair(obj);
        pair_turn_and_sample(obj, 0);
    }
}

/* Unused. */
void set_flags_208_bit3(struct Room *obj, u32 value)
{
    obj->unk208_3 = value;
}

/* Stops the sounds of the glowing hands. 0xDA is stopped twice. */
void bros_stop_hand_sounds(struct Room *obj)
{
    sound_stop_song(0x157);
    sound_stop_song(0x87);
    sound_stop_song(0xDB);
    sound_stop_song(0xDA);
    sound_stop_song(0xDA);
}

/* The bro in front puts away the hammer or the hand he is using. */
void front_bro_end_tool(struct Room *obj)
{
    if (obj->subA->action >= BRO_HAMMER_SWING && obj->subA->action <= BRO_HAMMER_HIT_LOW)
    {
        obj_start_state(obj->subA);
    }
    else if (obj->subA->action >= BRO_HAND_CHARGE && obj->subA->action <= BRO_HAND_FLAME)
    {
        bro_end_hand(obj->subA);
    }
}

/* What the button of the bro shows, for the scripts. */
u8 bro_button_value(struct Room *obj, u32 idx)
{
    struct BroSlot *frames = obj->entries[idx]->u.bro.slot;
    u32 index = !obj->entries[idx]->u.bro.leads;
    u8 *counters = (u8 *)frames + 0x10;
    u8 value = counters[index];
    if (obj->entries[idx]->u.bro.leads || !obj->together || frames->actionSet == ACTIONS_BARREL_RIDE)
        value = gEntryValueRemap[value];
    return value;
}

/* Shows the buttons of the bros again (bit 0 the one in front, bit 1 the one behind). */
void bros_refresh_buttons(struct Room *obj, u32 subMask)
{
    if ((subMask & 1) != 0)
    {
        obj_shift_state_slots(obj->subA);
        advance_anim_frame(obj, obj->subA, 0, 0);
    }
    if ((subMask & 2) != 0)
    {
        obj_shift_state_slots(obj->subB);
        advance_anim_frame(obj, obj->subB, obj->together, 0);
    }
}

/* Puts the buttons of the bros back to the jump (bits as above). */
void bros_reset_buttons(struct Room *obj, u32 unitMask)
{
    if ((unitMask & 1) != 0)
    {
        obj->subA->u.bro.slot->listPos[0] = 0;
        advance_anim_frame(obj, obj->subA, 0, 0);
    }
    if ((unitMask & 2) != 0)
    {
        obj->subB->u.bro.slot->listPos[1] = 0;
        advance_anim_frame(obj, obj->subB, obj->together, 0);
    }
}

/* Loads the icon of the bro's button into VRAM. */
void bro_load_button_icon(struct Room *room, struct FieldObj *sub)
{
    struct UnpackJob *tiles = room->gfx->tiles[4];
    const u8 *firstTileOfs = gRomTileOfsA;
    u32 frame = sub->u.bro.slot->action;
    dma_copy_or_queue(tiles->dst + (firstTileOfs[frame] << 5), (void *)(0x06010DC0 + (sub->index << 10)),
                      gRomTileOfsB[frame] << 5, 0x20, 0);
}

/* The bros find out about link `idx`: what it shows on layer 3 appears. */
void room_mark_link(struct Room *obj, struct FieldObj *idx)
{
    s32 linkIdx = obj_link_index(idx);
    if (linkIdx >= 0)
    {
        u32 used = obj->linksReported;
        u32 bit = 1 << linkIdx;
        if ((used & bit) == 0)
        {
            u32 value;
            layer3_entries_by_attr(obj->map, linkIdx);
            value = obj->linksReported;
            value |= bit;
            obj->linksReported = value;
            play_sound(0x53, -1);
        }
    }
}

/* A buried bro cannot come out where something stands above him: that blocks his button. */
void bro_check_dig_out(struct Room *pair, struct FieldObj *sub)
{
    if (sub->u.bro.underground)
    {
        obj_scan_contacts(sub, &pair->entries[2], pair->entryCount - 2);
        if (obj_probe_ledge(sub) != 0)
        {
            if (sub->u.bro.slot->actionSet != ACTIONS_UNDERGROUND_TALK)
            {
                sub->u.bro.slot->blockReasons |= 1;
            }
        }
    }
}

/* pair_set_mode for the scripts. */
void bros_set_pair_move(struct Room *obj, u32 mode)
{
    pair_set_mode(obj, mode, 1);
}

/* Begins the way into a battle (or, with flag 0, only stops the bros for a script): both bros drop what they
 * are doing, and the one who touched the enemy starts the move that opens the battle. */
void room_start_battle_transition(struct Room *obj, u32 unused, u32 flag)
{
    struct FieldObj *unit;
    struct FieldObj *src;
    struct FieldObj *e;
    u8 active;
    s32 srcX;
    s32 srcY;
    s32 refY;
    s32 offX;
    s32 offY;
    u8 *ofs;

    active = flag;
    obj->inTransition = 1;
    obj->transitionTimer = 0;
    obj->gfxState = 0xFE;
    obj->unk291_3 = 2;
    obj->transitionToBattle = active;
    obj->subA->u.bro.busy = obj->subB->u.bro.busy = 1;
    music_set_volume(0, 0, 0x10);
    if (active != 0)
    {
        set_flag_2_2(&obj->script->base->task);
        if (obj->battleStart != BATTLE_START_TOUCH)
        {
            unit = obj->entries[obj->battleBro];
            src = obj->entries[obj->battleEntry];
            if (obj->battleBody)
            {
                src = src->u.enemy.body;
            }
            srcX = src->sprite->x;
            srcY = src->sprite->y;
            switch (obj->battleStart)
            {
            case BATTLE_START_STOMP:
            case BATTLE_START_SPIKE_GEAR:
                motion_obj_set_move_target(unit, 0x10, -1, -1);
                bro_show_battle_hit(unit, 0, 0);
                unit->u.bro.attached->flags.bits.mode = ANIM_VANISH;
                if (unit->spriteKind == 0x1001 || unit->spriteKind == 0x1028 || unit->spriteKind == 0x1002)
                {
                    obj_load_record(unit->sprite, (unit->sprite->anim % 5) + 5, 0, NULL, 0);
                }
                unit->u.bro.attached->x = srcX + 1;
                unit->u.bro.attached->y = srcY - src->spriteHeight + 2;
                break;
            case BATTLE_START_HAMMER:
                bro_show_battle_hit(unit, 0, 1);
                unit->u.bro.attached->x = srcX + 1;
                unit->u.bro.attached->y = srcY - src->spriteHeight + 2;
                break;
            case BATTLE_START_CAUGHT:
                bro_show_battle_hit(unit, 1, 0);
                break;
            case BATTLE_START_SPIKED:
                obj_end_jump(unit);
                motion_obj_set_move_target(unit, 0x10, -1, -1);
                bro_show_battle_hit(unit, 1, 0);
                break;
            }
        }
        if (obj->battleScrolling)
        {
            if (obj->subB->linkIndex != -1)
            {
                e = obj->entries[obj->subB->linkIndex];
                refY = e->posZ + e->zOffset;
            }
            else
            {
                refY = obj->subB->posZ;
            }
            offX = obj->subB->posX / 0x100 - 0x78;
            offY = (obj->subB->posY - refY) / 0x100;
            if (obj->subB->jumpFrame != -1)
            {
                ofs = &obj->followBottom;
            }
            else
            {
                ofs = &obj->jumpFollowBottom;
            }
            sprites_obj_set_move_target(obj, 1, 0, offX, offY - *ofs, 0xC00);
        }
    }
    else
    {
        obj->battleStart = BATTLE_START_TOUCH;
    }
    obj->phase = ROOM_BATTLE;
}

/* Waits for the move that opens the battle to hit the enemy, then for the picture to break up. */
void room_step_battle_transition(struct Room *obj)
{
    struct FieldObj *unit;
    struct FieldObj *src;
    s32 srcX;
    s32 srcY;

    if (obj->inTransition == 0)
        return;
    if (obj->battleScrolling)
    {
        sprites_obj_step_move(obj);
        obj->battleScrolling = obj_has_pending_bits(obj);
    }
    unit = obj->entries[obj->battleBro];
    if ((s8)obj->gfxState == -2)
    {
        src = obj->entries[obj->battleEntry];
        if (obj->battleBody)
        {
            src = src->u.enemy.body;
        }
        srcX = src->sprite->x;
        srcY = src->sprite->y;
        switch (obj->battleStart)
        {
        case BATTLE_START_STOMP:
        case BATTLE_START_SPIKE_GEAR:
            if (unit->speedZ < 0)
            {
                obj_reset_jump(unit);
            }
            if (unit->u.bro.attached->flags.bits.refresh)
            {
                obj->transitionTimer = 0;
                obj->gfxState = 0xFF;
            }
            else
            {
                unit->u.bro.attached->x = srcX + 1;
                unit->u.bro.attached->y = srcY - obj->entries[obj->battleEntry]->spriteHeight + 2;
            }
            break;
        case BATTLE_START_HAMMER:
            if ((s16)++obj->transitionTimer == 30)
            {
                obj->transitionTimer = 0;
                obj->gfxState = 0xFF;
            }
            else
            {
                unit->u.bro.attached->x = srcX + 1;
                unit->u.bro.attached->y = srcY - obj->entries[obj->battleEntry]->spriteHeight + 2;
            }
            break;
        case BATTLE_START_CAUGHT:
            if ((s16)++obj->transitionTimer == 15)
            {
                obj->transitionTimer = 0;
                obj->gfxState = 0xFF;
            }
            break;
        case BATTLE_START_SPIKED:
            if (unit->speedZ < 0)
            {
                obj_reset_jump(unit);
                obj->transitionTimer = 0;
                obj->gfxState = 0xFF;
            }
            break;
        default:
            obj->gfxState |= 0xFF;
            break;
        }
        if ((s8)obj->gfxState == -1)
        {
            if (obj->subA->u.bro.joined)
            {
                obj_end_move(obj->subA);
                obj_end_jump(obj->subA);
                obj_end_move(obj->subB);
                obj_end_jump(obj->subB);
            }
            switch (obj->subA->u.bro.slot->actionSet)
            {
            case ACTIONS_WATER:
                if (obj->subA->u.bro.joined)
                {
                    bro_drop_technique(obj, obj->subA);
                }
                else
                {
                    bro_spit_out_for_battle(obj, obj->subA);
                }
                break;
            case ACTIONS_UNDERGROUND:
                if (obj->subA->u.bro.joined)
                {
                    bro_drop_technique(obj, obj->entries[1]);
                    break;
                }
                if (obj->together || unit->index == 1)
                {
                    bro_dig_out_for_battle(obj, obj->entries[1]);
                }
                else
                {
                    obj->gfxState = 0;
                }
                break;
            case ACTIONS_BARREL:
                if (obj->together)
                {
                    bro_break_barrel_for_battle(obj, obj->entries[1]);
                }
                else
                {
                    obj->gfxState = 0;
                }
                break;
            case ACTIONS_BARREL_RIDE:
                bros_break_barrel_for_battle(obj);
                break;
            case ACTIONS_MINI:
                if (obj->subB->action > BRO_MINI_HAND_BACK)
                {
                    bro_regrow_for_battle(obj, obj->entries[0]);
                }
                else if (obj->subA->u.bro.joined)
                {
                    bro_drop_technique(obj, obj->entries[0]);
                }
                else
                {
                    if (obj->together || unit->index == 0)
                    {
                        bro_regrow_for_battle(obj, obj->entries[0]);
                    }
                    else
                    {
                        obj->gfxState = 0;
                    }
                }
                break;
            case ACTIONS_DASH:
            case ACTIONS_SYNC:
            case ACTIONS_SQUASH_LUIGI:
            case ACTIONS_SQUASH_MARIO:
            case ACTIONS_BURN_LUIGI:
            case ACTIONS_ZAP_MARIO:
                obj->gfxState = 0;
                obj->resetsAction = 1;
                break;
            default:
                obj->gfxState = 0;
                break;
            }
        }
    }
    else if ((s8)obj->gfxState != -1 && !obj->battleScrolling)
    {
        update_obj_gfx_state(obj);
        if (obj->inTransition)
        {
            obj->transitionTimer++;
        }
        else
        {
            unlink_d54(unit->u.bro.attached);
            obj->phase = ROOM_IDLE;
            obj->subA->u.bro.busy = obj->subB->u.bro.busy = 0;
        }
    }
}

static inline u32 is_member_step_state(s32 s)
{
    switch (s)
    {
    case BRO_HAMMER_SWING:
    case BRO_HAMMER_STOP_HIGH:
    case BRO_HAMMER_STOP_LOW:
    case BRO_HAMMER_HIT_HIGH:
    case BRO_HAMMER_HIT_LOW:
    case BRO_HAND_CHARGE:
    case BRO_HAND_THROW:
    case BRO_HAND_FLAME:
    case BRO_BLINK:
    case BRO_SPIT_ALL:
    case BRO_DIG_OUT:
    case BRO_DIG_OUT_JUMP:
    case BRO_BARREL_ENTER:
    case BRO_BARREL_ENTER_JUMP:
    case BRO_BARREL_BREAK:
    case BRO_MINI_BATTLE:
        return 1;
    default:
        return 0;
    }
}

/* Lets the bros end what they were doing while the way into the battle runs. */
void bros_step_battle_start(struct Room *pair)
{
    if (pair->subA->u.bro.joined)
    {
        bros_step_joined_battle_start(pair);
    }
    else
    {
        if (is_member_step_state(pair->subA->action))
        {
            bro_step_battle_start(pair, pair->subA);
        }
        else
        {
            pair->subA->sprite->flags.bits.hold = 1;
            child_forward_obj_step_motion(pair->subA, pair->entries);
        }
        if (is_member_step_state(pair->subB->action))
        {
            bro_step_battle_start(pair, pair->subB);
        }
        else
        {
            pair->subB->sprite->flags.bits.hold = 1;
            child_forward_obj_step_motion(pair->subB, pair->entries);
        }
    }
}

struct RecPair
{
    u16 frame;
    u16 rec;
};

extern const struct RecPair gRecPairs[];
extern const u8 gKindTable14a8[];
extern const u16 gIdTable14b4[];

/* The same for one bro on his own. */
void bro_step_battle_start(struct Room *obj, struct FieldObj *sub)
{
    u32 i;
    const struct RecPair *pair;
    u8 step;
    u8 last;
    u8 recA;
    u8 recB;
    u8 dir;
    u32 entry;

    switch (sub->action)
    {
    case BRO_HAMMER_SWING:
    case BRO_HAMMER_STOP_HIGH:
    case BRO_HAMMER_STOP_LOW:
    case BRO_HAMMER_HIT_HIGH:
    case BRO_HAMMER_HIT_LOW:
        break;
    case BRO_HAND_CHARGE:
        if (sub->u.bro.counter <= 0x3B)
        {
            sub->u.bro.counter++;
            for (pair = gRecPairs, i = 0; i < 4; i++, pair++)
            {
                if (pair->frame == sub->u.bro.counter)
                    obj_load_record(sub->u.bro.attached, pair->rec, 0, NULL, 0);
            }
        }
        if (obj->keys->held & sub->u.bro.slot->button)
            break;
        if (sub->u.bro.counter <= 0x3B)
        {
            bro_end_hand(sub);
            sub->u.bro.partner->u.bro.busy = 0;
            break;
        }
        sub->action = BRO_HAND_THROW;
        OBJ_CALL(sub, syncFacing, 1);
        sub->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        break;
    case BRO_HAND_THROW:
        if (!sub->sprite->flags.bits.animDone)
            break;
        if (find_obj_contact(sub, 1, obj->entries, obj->entryCount) || probe_obj_cells(sub, 1))
            sub->u.bro.counter = 5;
        else
            sub->u.bro.counter = 0x28;
        sub->state = 0;
        sub->action = BRO_HAND_FLAME;
        obj_load_record(sub->u.bro.attached, 5, 0, NULL, 0);
        sub->u.bro.attached->flags.bits.mode = ANIM_HOLD_LAST;
        break;
    case BRO_HAND_FLAME:
        if (sub->u.bro.attached->anim == 5 && sub->u.bro.attached->flags.bits.animDone)
            obj_load_record(sub->u.bro.attached, 6, 0, NULL, 0);
        if (sub->u.bro.counter != 0 && --sub->u.bro.counter == 0)
        {
            bro_end_hand(sub);
            sub->u.bro.partner->u.bro.busy = 0;
        }
        break;
    case BRO_SPIT_ALL:
        if (--sub->u.bro.counter == 0)
        {
            bro_set_sprite(sub, 0x1001);
            obj_release_oam(obj->shots[0]);
            obj->gfxState = 0;
            obj->resetsAction = 1;
        }
        break;
    case BRO_DIG_OUT:
        if (!sub->sprite->flags.bits.animDone)
            break;
        sub->state = 2;
        sub->dir = 5;
        motion_obj_set_move_target(sub, 0xC, 0x75 >> obj->underwater, -1);
        bro_set_sprite(sub, 0x1002);
        sub->airborne = 0;
        sub->u.bro.counter = 0;
        sub->action = BRO_DIG_OUT_JUMP;
        break;
    case BRO_DIG_OUT_JUMP:
        sub->u.bro.counter++;
        if (sub->u.bro.counter & ((2 << obj->underwater) >> obj->fastMoves))
            sub->dir++;
        motion_obj_step_motion(sub);
        update_linked_pos(sub, obj->entries, 0, 0);
        OBJ_CALL(sub, syncFacing, 1);
        if (sub->speedZ < 0)
        {
            sub->zOffset = sub->prev.zOffset;
            dir = sub->dir;
            if (dir == (sub->heading >> 5))
            {
                obj->gfxState = 0;
                obj->resetsAction = 1;
            }
        }
        break;
    case BRO_BARREL_ENTER:
    case BRO_BARREL_ENTER_JUMP:
        break;
    case BRO_BARREL_BREAK:
        motion_obj_step_motion(sub);
        update_linked_pos(sub, obj->entries, 0, 0);
        OBJ_CALL(sub, syncFacing, 1);
        if (sub->speedZ < 0)
        {
            sub->zOffset = sub->prev.zOffset;
            sub->u.bro.onlyMeetsBoards = 0;
            obj->gfxState = 0;
            obj->resetsAction = 1;
        }
        break;
    case BRO_MINI_BATTLE:
        step = gKindTable14a8[sub->u.bro.counter / 4];
        last = step & 0x80;
        recA = sub->sprite->anim;
        recB = sub->sprite->frame;
        entry = step & 0x7F;
        bro_set_sprite(sub, gIdTable14b4[entry + (sub->u.bro.statusIndex << 1)]);
        obj_load_record(sub->sprite, recA, recB, NULL, 0);
        sub->sprite->scaleY = gIdTable14b4[(entry + (sub->u.bro.statusIndex << 1)) + 1];
        if (last != 0)
        {
            obj->gfxState = 0;
            obj->resetsAction = 1;
        }
        else
        {
            sub->u.bro.counter++;
        }
        break;
    case BRO_BLINK:
        if (((s8)sub->blinkTimer) == 0)
        {
            obj->gfxState = 0;
            obj->resetsAction = 1;
        }
        break;
    }
}

extern const u8 gPairSpriteCodeTable[];
extern const u16 gPairSpriteIdTable[];

/* The same for bros who are doing something together. */
void bros_step_joined_battle_start(struct Room *pair)
{
    u8 frameCode;
    u8 lastFrame;
    u8 recordA;
    u8 recordB;
    u32 spriteIndex;

    switch (pair->subB->action)
    {
    case BRO_HIGH_JUMP_ON_UP:
    case BRO_HIGH_JUMP_ON_DOWN:
    case BRO_HIGH_JUMP_BLOCKED_UP:
    case BRO_HIGH_JUMP_BLOCKED_DOWN:
    case BRO_HIGH_JUMP_HOP_UP:
    case BRO_HIGH_JUMP_HOP_DOWN:
    case BRO_HIGH_JUMP_OFF_UP:
    case BRO_HIGH_JUMP_OFF_DOWN:
    case BRO_SPIN_ON_UP:
    case BRO_SPIN_ON_DOWN:
    case BRO_SPIN_BLOCKED_UP:
    case BRO_SPIN_BLOCKED_DOWN:
    case BRO_SPIN_OFF_UP:
    case BRO_SPIN_OFF_DOWN:
    case BRO_BURY_SWING:
    case BRO_BURIED_JUMP_ON_UP:
    case BRO_BURIED_JUMP_ON_DOWN:
    case BRO_BURIED_JUMP_BLOCKED_UP:
    case BRO_BURIED_JUMP_BLOCKED_DOWN:
    case BRO_BURIED_JUMP_OFF_UP:
    case BRO_BURIED_JUMP_OFF_DOWN:
    case BRO_BARREL_MOUNT_UP:
    case BRO_BARREL_MOUNT_DOWN:
    case BRO_BARREL_BLOCKED_UP:
    case BRO_BARREL_BLOCKED_DOWN:
    case BRO_BARREL_DISMOUNT_UP:
    case BRO_BARREL_DISMOUNT_DOWN:
    case BRO_SHRINK_SWING:
    case BRO_GROW_SWING:
    case BRO_GROW_FLAT:
    case BRO_GROW_STRETCH:
    case BRO_GROW_SETTLE:
        motion_obj_step_motion(pair->subB);
        update_linked_pos(pair->subB, pair->entries, 0, 0);
        break;
    case BRO_HIGH_JUMP_FLY_UP:
    case BRO_HIGH_JUMP_FLY_DOWN:
    case BRO_SPIN_FALL:
        motion_obj_step_motion(pair->subA);
        update_linked_pos(pair->subA, pair->entries, 0, 0);
        pair->subB->onUpperFloor = pair->subA->onUpperFloor;
        pair->subB->dir = pair->subA->dir;
        pair->subB->heading = pair->subA->heading;
        pair->subB->posX = pair->subA->posX;
        pair->subB->posY = pair->subA->posY;
        pair->subB->posZ = pair->subA->posZ;
        pair->subB->zOffset = pair->subA->zOffset + 0x1C00;
        pair->subB->cellX = pair->subA->cellX;
        pair->subB->cellY = pair->subA->cellY;
        break;
    case BRO_MINI_JUMP:
    case BRO_MINI_JUMP_BLOCKED_UP:
    case BRO_MINI_JUMP_BLOCKED_DOWN:
    case BRO_MINI_JUMP_LAND:
    case BRO_MINI_JUMP_OFF_UP:
    case BRO_MINI_JUMP_OFF_DOWN:
        motion_obj_step_motion(pair->subA);
        update_linked_pos(pair->subA, pair->entries, 0, 0);
        break;
    case BRO_MINI_BATTLE:
        /* Advance subA's sprite animation one frame code; the code's low 7 bits pick the sprite id,
         * bit 7 marks the last frame, which ends the pair's action. */
        frameCode = gPairSpriteCodeTable[pair->subA->u.bro.counter / 4];
        lastFrame = frameCode & 0x80;
        recordA = pair->subA->sprite->anim;
        recordB = pair->subA->sprite->frame;
        spriteIndex = frameCode & 0x7F;
        bro_set_sprite(pair->subA, gPairSpriteIdTable[spriteIndex + (pair->subA->u.bro.statusIndex << 1)]);
        obj_load_record(pair->subA->sprite, recordA, recordB, NULL, 0);
        pair->subA->sprite->scaleY =
            gPairSpriteIdTable[(spriteIndex + (pair->subA->u.bro.statusIndex << 1)) + 1];
        if (lastFrame != 0)
        {
            pair->gfxState = 0;
            pair->resetsAction = 1;
        }
        else
        {
            pair->subA->u.bro.counter++;
        }
        break;
    case BRO_BARREL_BREAK:
    case BRO_BARREL_BATTLE:
        motion_obj_step_motion(pair->subA);
        update_linked_pos(pair->subA, pair->entries, 0, 0);
        if (pair->subA->speedZ < 0)
        {
            pair->subA->zOffset = pair->subA->prev.zOffset;
            pair->gfxState = 0;
            pair->resetsAction = 1;
        }
        break;
    case BRO_BLINK:
        pair->subB->sprite->flags.bits.hold = 1;
        if (((s8)pair->subA->blinkTimer) == -1)
        {
            pair->subB->stoppedByTiles = 1;
            pair->subB->airborne = 0;
            pair->subB->followsFloor = 1;
            pair->gfxState = 0;
            pair->resetsAction = 1;
        }
        break;
    default:
        motion_obj_step_motion(pair->subA);
        update_linked_pos(pair->subA, pair->entries, 0, 0);
        motion_obj_step_motion(pair->subB);
        update_linked_pos(pair->subB, pair->entries, 0, 0);
        break;
    }
}
