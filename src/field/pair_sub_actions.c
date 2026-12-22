/* What the scripts ask about the bros and tell them, and the way into a battle: the bros end what they are
 * doing. */

#include "global.h"
#include "struct/script.h"
#include "struct/room.h"
#include "field/map_loader.h"
#include "field/obj_entry_update.h"
#include "field/obj_flags.h"
#include "field/obj_motion.h"
#include "field/obj_move.h"
#include "field/obj_settle_on_tiles.h"
#include "field/bros.h"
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
#include "struct/bro_button.h"
#include "struct/bro_sprite.h"

extern const u8 gButtonScriptValues[];

void bros_stop_surf(struct Room *obj)
{
    obj->back->action = obj->front->action = BRO_SURF_STOP;
}

/* For the scripts: do the bros dash (contact tool 0x15 or 0x1C)? */
u8 bros_dashing(struct Room *pair)
{
    u32 hit = 0;
    s8 kind = pair->front->u.bro.pose;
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
    if (obj->front->action >= BRO_SPIN_TO_WHIRL && obj->front->action <= BRO_SPIN_WHIRL_UP)
        return 1;
    flags = (u16 *)((u8 *)obj + 0x20A);
    *flags = mask & *flags;
    return 0;
}

/* 1 while the bros turn on a peg. */
u8 bros_on_peg(struct Room *pair)
{
    if (pair->front->action >= BRO_SPIN_TO_PEG && pair->front->action <= BRO_SPIN_ON_PEG)
        return 1;
    pair->iconsForce = 0;
    return 0;
}

/* Is the high jump or the spin jump under way? */
u8 bros_pair_jumping(struct Room *pair)
{
    if (pair->front->action >= BRO_HIGH_JUMP_ON_UP && pair->front->action <= BRO_HIGH_JUMP_HOP_DOWN)
    {
        return 1;
    }
    if (pair->front->action < BRO_SPIN_ON_UP || pair->front->action > BRO_SPIN_READY)
    {
        return 0;
    }
    return 1;
}

/* Is one of the bros doing something other than walking, jumping and using his own tool? */
u8 bros_in_technique(struct Room *pair)
{
    if (pair->front->action > BRO_HAND_FLAME)
    {
        return 1;
    }
    if (pair->back->action > BRO_HAND_FLAME)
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
    obj_step_move(obj->front, obj->entries);
    obj_step_move(obj->back, obj->entries);
    if (obj_move_running(obj->front) == 0 && obj_move_running(obj->back) == 0)
    {
        bros_switch_leader(obj);
        bros_line_up(obj, 0);
    }
}

/* Unused. */
void set_flags_208_bit3(struct Room *obj, u32 value)
{
    obj->joinsOnTouch = value;
}

/* Stops the sounds of the glowing hands. 0xDA is stopped twice. */
void bros_stop_hand_sounds(struct Room *obj)
{
    sound_stop_song(SOUND_FIRE_CHARGE);
    sound_stop_song(SOUND_THUNDER_CHARGE);
    sound_stop_song(SOUND_DASH);
    sound_stop_song(SOUND_SYNC);
    sound_stop_song(SOUND_SYNC);
}

/* The bro in front puts away the hammer or the hand he is using. */
void front_bro_end_tool(struct Room *obj)
{
    if (obj->front->action >= BRO_HAMMER_SWING && obj->front->action <= BRO_HAMMER_HIT_LOW)
    {
        bro_end_hammer(obj->front);
    }
    else if (obj->front->action >= BRO_HAND_CHARGE && obj->front->action <= BRO_HAND_FLAME)
    {
        bro_end_hand(obj->front);
    }
}

/* What the button of the bro shows, for the scripts. */
u8 bro_button_value(struct Room *obj, u32 idx)
{
    struct BroButtonState *frames = obj->entries[idx]->u.bro.button;
    u32 index = !obj->entries[idx]->u.bro.leads;
    u8 *counters = (u8 *)frames + 0x10;
    u8 value = counters[index];
    if (obj->entries[idx]->u.bro.leads || !obj->together || frames->actionSet == ACTIONS_BARREL_RIDE)
        value = gButtonScriptValues[value];
    return value;
}

/* Shows the buttons of the bros again (bit 0 the one in front, bit 1 the one behind). */
void bros_refresh_buttons(struct Room *obj, u32 subMask)
{
    if ((subMask & 1) != 0)
    {
        bro_restore_action_set(obj->front);
        bro_update_button(obj, obj->front, 0, 0);
    }
    if ((subMask & 2) != 0)
    {
        bro_restore_action_set(obj->back);
        bro_update_button(obj, obj->back, obj->together, 0);
    }
}

/* Puts the buttons of the bros back to the jump (bits as above). */
void bros_reset_buttons(struct Room *obj, u32 unitMask)
{
    if ((unitMask & 1) != 0)
    {
        obj->front->u.bro.button->listPos[0] = 0;
        bro_update_button(obj, obj->front, 0, 0);
    }
    if ((unitMask & 2) != 0)
    {
        obj->back->u.bro.button->listPos[1] = 0;
        bro_update_button(obj, obj->back, obj->together, 0);
    }
}

/* Loads the icon of the bro's button into VRAM. */
void bro_load_button_icon(struct Room *room, struct FieldObj *sub)
{
    struct UnpackJob *tiles = room->gfx->tiles[4];
    const u8 *firstTileOfs = gButtonIconTiles;
    u32 frame = sub->u.bro.button->action;
    dma_copy_or_queue(tiles->dst + (firstTileOfs[frame] << 5), (void *)(0x06010DC0 + (sub->index << 10)),
                      gButtonIconSizes[frame] << 5, 0x20, 0);
}

/* The bros find out about link `idx`: what it shows on layer 3 appears. */
void room_mark_link(struct Room *obj, struct FieldObj *idx)
{
    s32 linkIdx = obj_link_on_floor(idx);
    if (linkIdx >= 0)
    {
        u32 used = obj->linksReported;
        u32 bit = 1 << linkIdx;
        if ((used & bit) == 0)
        {
            u32 value;
            field_map_make_changes_by_id(obj->map, linkIdx);
            value = obj->linksReported;
            value |= bit;
            obj->linksReported = value;
            play_sound(SOUND_SECRET, -1);
        }
    }
}

/* A buried bro cannot come out where something stands above him: that blocks his button. */
void bro_check_dig_out(struct Room *pair, struct FieldObj *sub)
{
    if (sub->u.bro.underground)
    {
        bro_scan_objs_above(sub, &pair->entries[2], pair->entryCount - 2);
        if (bro_in_low_passage(sub) != 0)
        {
            if (sub->u.bro.button->actionSet != ACTIONS_UNDERGROUND_TALK)
            {
                sub->u.bro.button->blockReasons |= BLOCK_JUMP;
            }
        }
    }
}

/* bros_set_pair_move for the scripts. */
void bros_set_pair_move_unstuck(struct Room *obj, u32 mode)
{
    bros_set_pair_move(obj, mode, 1);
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
    obj->front->u.bro.busy = obj->back->u.bro.busy = 1;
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
                obj_jump_to_height(unit, 0x10, -1, -1);
                bro_show_battle_hit(unit, 0, 0);
                unit->u.bro.attached->flags.bits.mode = ANIM_VANISH;
                if (unit->spriteKind == BRO_SPRITE_MARIO || unit->spriteKind == BRO_SPRITE_MINI_MARIO ||
                    unit->spriteKind == BRO_SPRITE_LUIGI)
                {
                    sprite_set_anim(unit->sprite, (unit->sprite->anim % 5) + 5, 0, NULL, 0);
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
                obj_jump_to_height(unit, 0x10, -1, -1);
                bro_show_battle_hit(unit, 1, 0);
                break;
            }
        }
        if (obj->battleScrolling)
        {
            if (obj->back->linkIndex != -1)
            {
                e = obj->entries[obj->back->linkIndex];
                refY = e->posZ + e->zOffset;
            }
            else
            {
                refY = obj->back->posZ;
            }
            offX = obj->back->posX / 0x100 - 0x78;
            offY = (obj->back->posY - refY) / 0x100;
            if (obj->back->jumpFrame != -1)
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
            if (unit->u.bro.attached->flags.bits.hidden)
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
            if (obj->front->u.bro.joined)
            {
                obj_end_move(obj->front);
                obj_end_jump(obj->front);
                obj_end_move(obj->back);
                obj_end_jump(obj->back);
            }
            switch (obj->front->u.bro.button->actionSet)
            {
            case ACTIONS_WATER:
                if (obj->front->u.bro.joined)
                {
                    bro_drop_technique(obj, obj->front);
                }
                else
                {
                    bro_spit_out_for_battle(obj, obj->front);
                }
                break;
            case ACTIONS_UNDERGROUND:
                if (obj->front->u.bro.joined)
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
                if (obj->back->action > BRO_MINI_HAND_BACK)
                {
                    bro_regrow_for_battle(obj, obj->entries[0]);
                }
                else if (obj->front->u.bro.joined)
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
        room_step_battle_star(obj);
        if (obj->inTransition)
        {
            obj->transitionTimer++;
        }
        else
        {
            unlink_d54(unit->u.bro.attached);
            obj->phase = ROOM_IDLE;
            obj->front->u.bro.busy = obj->back->u.bro.busy = 0;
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
    if (pair->front->u.bro.joined)
    {
        bros_step_joined_battle_start(pair);
    }
    else
    {
        if (is_member_step_state(pair->front->action))
        {
            bro_step_battle_start(pair, pair->front);
        }
        else
        {
            pair->front->sprite->flags.bits.hold = 1;
            bro_step_motion(pair->front, pair->entries);
        }
        if (is_member_step_state(pair->back->action))
        {
            bro_step_battle_start(pair, pair->back);
        }
        else
        {
            pair->back->sprite->flags.bits.hold = 1;
            bro_step_motion(pair->back, pair->entries);
        }
    }
}

extern const struct GlowStep gBattleHandChargeSteps[];
extern const u8 gRegrowStepsAlone[];
extern const u16 gRegrowSizesAlone[];

/* The same for one bro on his own. */
void bro_step_battle_start(struct Room *obj, struct FieldObj *sub)
{
    u32 i;
    const struct GlowStep *step;
    u8 size;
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
        if (sub->u.bro.counter < HAND_CHARGE_FRAMES)
        {
            sub->u.bro.counter++;
            for (step = gBattleHandChargeSteps, i = 0; i < 4; i++, step++)
            {
                if (step->frame == sub->u.bro.counter)
                    sprite_set_anim(sub->u.bro.attached, step->anim, 0, NULL, 0);
            }
        }
        if (obj->keys->held & sub->u.bro.button->key)
            break;
        if (sub->u.bro.counter < HAND_CHARGE_FRAMES)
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
        if (bro_tool_hits_obj(sub, 1, obj->entries, obj->entryCount) || bro_tool_hits_tile(sub, 1))
            sub->u.bro.counter = 5;
        else
            sub->u.bro.counter = 0x28;
        sub->state = 0;
        sub->action = BRO_HAND_FLAME;
        sprite_set_anim(sub->u.bro.attached, GLOW_THROWN, 0, NULL, 0);
        sub->u.bro.attached->flags.bits.mode = ANIM_HOLD_LAST;
        break;
    case BRO_HAND_FLAME:
        if (sub->u.bro.attached->anim == GLOW_THROWN && sub->u.bro.attached->flags.bits.animDone)
            sprite_set_anim(sub->u.bro.attached, GLOW_OUT, 0, NULL, 0);
        if (sub->u.bro.counter != 0 && --sub->u.bro.counter == 0)
        {
            bro_end_hand(sub);
            sub->u.bro.partner->u.bro.busy = 0;
        }
        break;
    case BRO_SPIT_ALL:
        if (--sub->u.bro.counter == 0)
        {
            bro_set_sprite(sub, BRO_SPRITE_MARIO);
            shot_end(obj->shots[0]);
            obj->gfxState = 0;
            obj->resetsAction = 1;
        }
        break;
    case BRO_DIG_OUT:
        if (!sub->sprite->flags.bits.animDone)
            break;
        sub->state = 2;
        sub->dir = DIR8_DOWN_LEFT;
        obj_jump_to_height(sub, 0xC, 0x75 >> obj->underwater, -1);
        bro_set_sprite(sub, BRO_SPRITE_LUIGI);
        sub->airborne = 0;
        sub->u.bro.counter = 0;
        sub->action = BRO_DIG_OUT_JUMP;
        break;
    case BRO_DIG_OUT_JUMP:
        sub->u.bro.counter++;
        if (sub->u.bro.counter & ((2 << obj->underwater) >> obj->fastMoves))
            sub->dir++;
        obj_step_jump(sub);
        bro_settle_on_floor(sub, obj->entries, 0, 0);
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
        obj_step_jump(sub);
        bro_settle_on_floor(sub, obj->entries, 0, 0);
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
        size = gRegrowStepsAlone[sub->u.bro.counter / 4];
        last = size & 0x80;
        recA = sub->sprite->anim;
        recB = sub->sprite->frame;
        entry = size & 0x7F;
        bro_set_sprite(sub, gRegrowSizesAlone[entry + (sub->u.bro.statusIndex << 1)]);
        sprite_set_anim(sub->sprite, recA, recB, NULL, 0);
        sub->sprite->scaleY = gRegrowSizesAlone[(entry + (sub->u.bro.statusIndex << 1)) + 1];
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

extern const u8 gRegrowStepsJoined[];
extern const u16 gRegrowSizesJoined[];

/* The same for bros who are doing something together. */
void bros_step_joined_battle_start(struct Room *pair)
{
    u8 frameCode;
    u8 lastFrame;
    u8 recordA;
    u8 recordB;
    u32 spriteIndex;

    switch (pair->back->action)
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
        obj_step_jump(pair->back);
        bro_settle_on_floor(pair->back, pair->entries, 0, 0);
        break;
    case BRO_HIGH_JUMP_FLY_UP:
    case BRO_HIGH_JUMP_FLY_DOWN:
    case BRO_SPIN_FALL:
        obj_step_jump(pair->front);
        bro_settle_on_floor(pair->front, pair->entries, 0, 0);
        pair->back->onUpperFloor = pair->front->onUpperFloor;
        pair->back->dir = pair->front->dir;
        pair->back->heading = pair->front->heading;
        pair->back->posX = pair->front->posX;
        pair->back->posY = pair->front->posY;
        pair->back->posZ = pair->front->posZ;
        pair->back->zOffset = pair->front->zOffset + 0x1C00;
        pair->back->cellX = pair->front->cellX;
        pair->back->cellY = pair->front->cellY;
        break;
    case BRO_MINI_JUMP:
    case BRO_MINI_JUMP_BLOCKED_UP:
    case BRO_MINI_JUMP_BLOCKED_DOWN:
    case BRO_MINI_JUMP_LAND:
    case BRO_MINI_JUMP_OFF_UP:
    case BRO_MINI_JUMP_OFF_DOWN:
        obj_step_jump(pair->front);
        bro_settle_on_floor(pair->front, pair->entries, 0, 0);
        break;
    case BRO_MINI_BATTLE:
        /* Advance front's sprite animation one frame code; the code's low 7 bits pick the sprite id,
         * bit 7 marks the last frame, which ends the pair's action. */
        frameCode = gRegrowStepsJoined[pair->front->u.bro.counter / 4];
        lastFrame = frameCode & 0x80;
        recordA = pair->front->sprite->anim;
        recordB = pair->front->sprite->frame;
        spriteIndex = frameCode & 0x7F;
        bro_set_sprite(pair->front, gRegrowSizesJoined[spriteIndex + (pair->front->u.bro.statusIndex << 1)]);
        sprite_set_anim(pair->front->sprite, recordA, recordB, NULL, 0);
        pair->front->sprite->scaleY =
            gRegrowSizesJoined[(spriteIndex + (pair->front->u.bro.statusIndex << 1)) + 1];
        if (lastFrame != 0)
        {
            pair->gfxState = 0;
            pair->resetsAction = 1;
        }
        else
        {
            pair->front->u.bro.counter++;
        }
        break;
    case BRO_BARREL_BREAK:
    case BRO_BARREL_BATTLE:
        obj_step_jump(pair->front);
        bro_settle_on_floor(pair->front, pair->entries, 0, 0);
        if (pair->front->speedZ < 0)
        {
            pair->front->zOffset = pair->front->prev.zOffset;
            pair->gfxState = 0;
            pair->resetsAction = 1;
        }
        break;
    case BRO_BLINK:
        pair->back->sprite->flags.bits.hold = 1;
        if (((s8)pair->front->blinkTimer) == -1)
        {
            pair->back->stoppedByTiles = 1;
            pair->back->airborne = 0;
            pair->back->followsFloor = 1;
            pair->gfxState = 0;
            pair->resetsAction = 1;
        }
        break;
    default:
        obj_step_jump(pair->front);
        bro_settle_on_floor(pair->front, pair->entries, 0, 0);
        obj_step_jump(pair->back);
        bro_settle_on_floor(pair->back, pair->entries, 0, 0);
        break;
    }
}
