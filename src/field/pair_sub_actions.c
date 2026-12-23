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

/* Game flags for the hammers the bros have got */
#define FLAG_HAMMER 0x203
#define FLAG_SUPER_HAMMER 0x204
#define FLAG_ULTRA_HAMMER 0x205

/* The way into the battle has come to a bro who has nothing (more) to end: the star begins. */
#define BRO_ACTIONS_ENDED(room)             \
    {                                       \
        (room)->gfxState = TRANSITION_STAR; \
        (room)->resetsAction = 1;           \
    }

/* The star of the hit, at the enemy's head */
#define PLACE_HIT_STAR(bro, who)                                     \
    {                                                                \
        (bro)->u.bro.attached->x = enemyX + 1;                       \
        (bro)->u.bro.attached->y = enemyY - (who)->spriteHeight + 2; \
    }

void bros_stop_surf(struct Room *room)
{
    BROS_SET_ACTION(room, BRO_SURF_STOP);
}

/* For the scripts: are the bros dashing? */
u8 bros_dashing(struct Room *room)
{
    u32 dashing = 0;
    s8 doing = room->front->u.bro.doing;

    if (doing == DOING_DASH_SPEED_UP || doing == DOING_DASH)
    {
        dashing = 1;
    }
    return dashing;
}

/* 1 while a whirlwind carries the bros. After that the icons show as usual. */
u8 bros_in_whirl(struct Room *room)
{
    if (room->front->action >= BRO_SPIN_TO_WHIRL && room->front->action <= BRO_SPIN_WHIRL_UP)
        return 1;
    room->iconsForce = 0;
    return 0;
}

/* 1 while the bros turn on a peg. */
u8 bros_on_peg(struct Room *room)
{
    if (room->front->action >= BRO_SPIN_TO_PEG && room->front->action <= BRO_SPIN_ON_PEG)
        return 1;
    room->iconsForce = 0;
    return 0;
}

/* Is the high jump or the spin jump under way? */
u8 bros_pair_jumping(struct Room *room)
{
    if (room->front->action >= BRO_HIGH_JUMP_ON_UP && room->front->action <= BRO_HIGH_JUMP_HOP_DOWN)
    {
        return 1;
    }
    if (room->front->action < BRO_SPIN_ON_UP || room->front->action > BRO_SPIN_READY)
    {
        return 0;
    }
    return 1;
}

/* Is one of the bros doing something other than walking, jumping and using his own tool? */
u8 bros_in_technique(struct Room *room)
{
    if (room->front->action > BRO_HAND_FLAME)
    {
        return 1;
    }
    if (room->back->action > BRO_HAND_FLAME)
    {
        return 1;
    }
    return 0;
}

void bros_end_pair_move_unstuck(struct Room *room, u32 miniOnly)
{
    bros_end_pair_move(room, miniOnly, 1);
}

/* The hammers the bros have: 0 none, 1 normal, 2 super, 3 ultra. */
u32 hammer_level(void *obj)
{
    u32 level;

    if (test_flag(gGameVars->roomFlags, NULL, FLAG_ULTRA_HAMMER) == 0)
    {
        if (test_flag(gGameVars->roomFlags, NULL, FLAG_SUPER_HAMMER) == 0)
            level = test_flag(gGameVars->roomFlags, NULL, FLAG_HAMMER) != 0;
        else
            level = 2;
    }
    else
    {
        level = 3;
    }
    return level;
}

/* The bros walk past each other to change places; when both have arrived the other one leads. */
void bros_step_change_places(struct Room *room)
{
    obj_step_move(room->front, room->entries);
    obj_step_move(room->back, room->entries);
    if (obj_move_running(room->front) == 0 && obj_move_running(room->back) == 0)
    {
        bros_switch_leader(room);
        bros_line_up(room, 0);
    }
}

/* Unused: whether bros who are apart walk together again when they touch. */
void room_set_joins_on_touch(struct Room *room, u32 value)
{
    room->joinsOnTouch = value;
}

/* Stops the sounds of the glowing hands. */
void bros_stop_hand_sounds(struct Room *room)
{
    STOP_HAND_SOUNDS();
}

/* The bro in front puts away the hammer or the hand he is using. */
void front_bro_end_tool(struct Room *room)
{
    BRO_END_TOOL(room->front);
}

/* What the button of the bro shows, for the scripts. */
u8 bro_button_value(struct Room *room, u32 broIndex)
{
    struct BroButtonState *button = room->entries[broIndex]->u.bro.button;
    u32 list = !room->entries[broIndex]->u.bro.leads;
    u8 value = button->listPos[list];

    if (room->entries[broIndex]->u.bro.leads || !room->together || button->actionSet == ACTIONS_BARREL_RIDE)
        value = gButtonScriptValues[value];
    return value;
}

/* Shows the buttons of the bros again (bit 0 the one in front, bit 1 the one behind). */
void bros_refresh_buttons(struct Room *room, u32 which)
{
    if ((which & 1) != 0)
    {
        bro_restore_action_set(room->front);
        bro_update_button(room, room->front, 0, 0);
    }
    if ((which & 2) != 0)
    {
        bro_restore_action_set(room->back);
        bro_update_button(room, room->back, room->together, 0);
    }
}

/* Puts the buttons of the bros back to the jump (bits as above). */
void bros_reset_buttons(struct Room *room, u32 which)
{
    if ((which & 1) != 0)
    {
        room->front->u.bro.button->listPos[0] = 0;
        bro_update_button(room, room->front, 0, 0);
    }
    if ((which & 2) != 0)
    {
        room->back->u.bro.button->listPos[1] = 0;
        bro_update_button(room, room->back, room->together, 0);
    }
}

/* Loads the icon of the bro's button into VRAM. */
void bro_load_button_icon(struct Room *room, struct FieldObj *bro)
{
    struct UnpackJob *tiles = room->gfx->tiles[4];
    const u8 *firstTiles = gButtonIconTiles;
    u32 action = bro->u.bro.button->action;

    dma_copy_or_queue(tiles->dst + (firstTiles[action] << 5),
                      (void *)(OBJ_VRAM + 0x6E * 0x20 + (bro->index << 10)), gButtonIconSizes[action] << 5,
                      0x20, 0);
}

/* The bro steps on a spot that shows something on layer 3 for the first time. */
void room_mark_link(struct Room *room, struct FieldObj *bro)
{
    s32 link = obj_link_on_floor(bro);

    if (link >= 0)
    {
        s32 mask;

        if (!(room->linksReported & (mask = 1 << link)))
        {
            field_map_make_changes_by_id(room->map, link);
            room->linksReported |= mask;
            play_sound(SOUND_SECRET, -1);
        }
    }
}

/* A buried bro cannot come out where something stands above him: that blocks his button. */
void bro_check_dig_out(struct Room *room, struct FieldObj *bro)
{
    if (bro->u.bro.underground)
    {
        bro_scan_objs_above(bro, &room->entries[2], room->entryCount - 2);
        if (bro_in_low_passage(bro) != 0 && bro->u.bro.button->actionSet != ACTIONS_UNDERGROUND_TALK)
        {
            bro->u.bro.button->blockReasons |= BLOCK_JUMP;
        }
    }
}

/* bros_set_pair_move for the scripts. */
void bros_set_pair_move_unstuck(struct Room *room, u32 mode)
{
    bros_set_pair_move(room, mode, 1);
}

/* Begins the way into a battle (or, with `toBattle` 0, only stops the bros for a script): both bros drop what they
 * are doing, and the one who touched the enemy starts the move that opens the battle. */
void room_start_battle_transition(struct Room *room, u32 unused, u32 toBattleArg)
{
    u8 toBattle = toBattleArg;
    s32 enemyX;
    s32 enemyY;
    s32 broZ;
    s32 scrollX;
    s32 scrollY;

    room->inTransition = 1;
    room->transitionTimer = 0;
    room->gfxState = TRANSITION_HIT;
    room->unk291_3 = 2;
    room->transitionToBattle = toBattle;
    room->front->u.bro.busy = room->back->u.bro.busy = 1;
    music_set_volume(0, 0, 0x10);
    if (toBattle != 0)
    {
        task_pause(&room->script->base->task);
        if (room->battleStart != BATTLE_START_TOUCH)
        {
            struct FieldObj *bro = room->entries[room->battleBro];
            struct FieldObj *enemy = room->entries[room->battleEntry];

            if (room->battleBody)
                enemy = enemy->u.enemy.body;
            enemyX = enemy->sprite->x;
            enemyY = enemy->sprite->y;
            switch (room->battleStart)
            {
            case BATTLE_START_STOMP:
            case BATTLE_START_SPIKE_GEAR:
                obj_jump_to_height(bro, 16, -1, -1);
                bro_show_battle_hit(bro, BATTLE_HIT_STAR, 0);
                bro->u.bro.attached->flags.bits.mode = ANIM_VANISH;
                /* the second of the five animations of each direction: jumping */
                if (bro->spriteKind == BRO_SPRITE_MARIO || bro->spriteKind == BRO_SPRITE_MINI_MARIO ||
                    bro->spriteKind == BRO_SPRITE_LUIGI)
                {
                    sprite_set_anim(bro->sprite, (bro->sprite->anim % 5) + 5, 0, NULL, 0);
                }
                PLACE_HIT_STAR(bro, enemy);
                break;
            case BATTLE_START_HAMMER:
                bro_show_battle_hit(bro, BATTLE_HIT_STAR, 1);
                PLACE_HIT_STAR(bro, enemy);
                break;
            case BATTLE_START_CAUGHT:
                bro_show_battle_hit(bro, BATTLE_HIT_HURTS, 0);
                break;
            case BATTLE_START_SPIKED:
                obj_end_jump(bro);
                obj_jump_to_height(bro, 16, -1, -1);
                bro_show_battle_hit(bro, BATTLE_HIT_HURTS, 0);
                break;
            }
        }
        /* the camera moves to the bro behind, and to the floor below him */
        if (room->battleScrolling)
        {
            if (room->back->linkIndex != -1)
            {
                broZ = OBJ_Z(room->entries[room->back->linkIndex]);
            }
            else
            {
                broZ = room->back->posZ;
            }
            scrollX = TO_PIXELS(room->back->posX) - 120;
            scrollY = TO_PIXELS(room->back->posY - broZ);
            room_start_scroll(room, 1, 0, scrollX,
                              scrollY -
                                  (room->back->jumpFrame != -1 ? room->followBottom : room->jumpFollowBottom),
                              PIXELS(12));
        }
    }
    else
    {
        room->battleStart = BATTLE_START_TOUCH;
    }
    room->phase = ROOM_BATTLE;
}

/* Waits for the move that opens the battle to hit the enemy, then for the picture to break up. */
void room_step_battle_transition(struct Room *room)
{
    struct FieldObj *bro;
    s32 enemyX;
    s32 enemyY;

    if (room->inTransition == 0)
        return;
    if (room->battleScrolling)
    {
        room_step_scroll(room);
        room->battleScrolling = room_is_scrolling(room);
    }
    bro = room->entries[room->battleBro];
    if (room->gfxState == TRANSITION_HIT)
    {
        struct FieldObj *enemy = room->entries[room->battleEntry];

        if (room->battleBody)
            enemy = enemy->u.enemy.body;
        enemyX = enemy->sprite->x;
        enemyY = enemy->sprite->y;
        switch (room->battleStart)
        {
        case BATTLE_START_STOMP:
        case BATTLE_START_SPIKE_GEAR:
            if (bro->speedZ < 0)
            {
                obj_reset_jump(bro);
            }
            if (bro->u.bro.attached->flags.bits.hidden)
            {
                room->transitionTimer = 0;
                room->gfxState = TRANSITION_END_ACTIONS;
            }
            else
            {
                PLACE_HIT_STAR(bro, room->entries[room->battleEntry]);
            }
            break;
        case BATTLE_START_HAMMER:
            if ((s16)++room->transitionTimer == 30)
            {
                room->transitionTimer = 0;
                room->gfxState = TRANSITION_END_ACTIONS;
            }
            else
            {
                PLACE_HIT_STAR(bro, room->entries[room->battleEntry]);
            }
            break;
        case BATTLE_START_CAUGHT:
            if ((s16)++room->transitionTimer == 15)
            {
                room->transitionTimer = 0;
                room->gfxState = TRANSITION_END_ACTIONS;
            }
            break;
        case BATTLE_START_SPIKED:
            if (bro->speedZ < 0)
            {
                obj_reset_jump(bro);
                room->transitionTimer = 0;
                room->gfxState = TRANSITION_END_ACTIONS;
            }
            break;
        default:
            room->gfxState = TRANSITION_END_ACTIONS;
            break;
        }
        if (room->gfxState == TRANSITION_END_ACTIONS)
        {
            if (room->front->u.bro.joined)
            {
                obj_end_move(room->front);
                obj_end_jump(room->front);
                obj_end_move(room->back);
                obj_end_jump(room->back);
            }
            switch (room->front->u.bro.button->actionSet)
            {
            case ACTIONS_WATER:
                if (room->front->u.bro.joined)
                {
                    bro_drop_technique(room, room->front);
                }
                else
                {
                    bro_spit_out_for_battle(room, room->front);
                }
                break;
            case ACTIONS_UNDERGROUND:
                if (room->front->u.bro.joined)
                {
                    bro_drop_technique(room, room->entries[1]);
                    break;
                }
                if (room->together || bro->index == 1)
                {
                    bro_dig_out_for_battle(room, room->entries[1]);
                }
                else
                {
                    room->gfxState = TRANSITION_STAR;
                }
                break;
            case ACTIONS_BARREL:
                if (room->together)
                {
                    bro_break_barrel_for_battle(room, room->entries[1]);
                }
                else
                {
                    room->gfxState = TRANSITION_STAR;
                }
                break;
            case ACTIONS_BARREL_RIDE:
                bros_break_barrel_for_battle(room);
                break;
            case ACTIONS_MINI:
                if (room->back->action > BRO_MINI_HAND_BACK)
                {
                    bro_regrow_for_battle(room, room->entries[0]);
                }
                else if (room->front->u.bro.joined)
                {
                    bro_drop_technique(room, room->entries[0]);
                }
                else if (room->together || bro->index == 0)
                {
                    bro_regrow_for_battle(room, room->entries[0]);
                }
                else
                {
                    room->gfxState = TRANSITION_STAR;
                }
                break;
            case ACTIONS_DASH:
            case ACTIONS_SYNC:
            case ACTIONS_SQUASH_LUIGI:
            case ACTIONS_SQUASH_MARIO:
            case ACTIONS_BURN_LUIGI:
            case ACTIONS_ZAP_MARIO:
                BRO_ACTIONS_ENDED(room);
                break;
            default:
                room->gfxState = TRANSITION_STAR;
                break;
            }
        }
    }
    else if (room->gfxState != TRANSITION_END_ACTIONS && !room->battleScrolling)
    {
        room_step_battle_star(room);
        if (room->inTransition)
        {
            room->transitionTimer++;
        }
        else
        {
            sprite_delist(bro->u.bro.attached);
            room->phase = ROOM_IDLE;
            room->front->u.bro.busy = room->back->u.bro.busy = 0;
        }
    }
}

static inline u32 bro_action_is_technique(s32 action)
{
    switch (action)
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
void bros_step_battle_start(struct Room *room)
{
    if (room->front->u.bro.joined)
    {
        bros_step_joined_battle_start(room);
    }
    else
    {
        if (bro_action_is_technique(room->front->action))
        {
            bro_step_battle_start(room, room->front);
        }
        else
        {
            room->front->sprite->flags.bits.hold = 1;
            bro_step_motion(room->front, room->entries);
        }
        if (bro_action_is_technique(room->back->action))
        {
            bro_step_battle_start(room, room->back);
        }
        else
        {
            room->back->sprite->flags.bits.hold = 1;
            bro_step_motion(room->back, room->entries);
        }
    }
}

extern const struct GlowStep gBattleHandChargeSteps[];
extern const u8 gRegrowStepsAlone[];
extern const u16 gRegrowSizesAlone[];

/* The same for one bro on his own. */
void bro_step_battle_start(struct Room *room, struct FieldObj *bro)
{
    u32 i;
    const struct GlowStep *step;
    u8 code;
    u8 last;
    u8 anim;
    u8 frame;
    u32 size;

    switch (bro->action)
    {
    case BRO_HAMMER_SWING:
    case BRO_HAMMER_STOP_HIGH:
    case BRO_HAMMER_STOP_LOW:
    case BRO_HAMMER_HIT_HIGH:
    case BRO_HAMMER_HIT_LOW:
        break;
    case BRO_HAND_CHARGE:
        if (bro->u.bro.counter < HAND_CHARGE_FRAMES)
        {
            bro->u.bro.counter++;
            step = gBattleHandChargeSteps;
            for (i = 0; i < 4; i++, step++)
            {
                if (step->frame == bro->u.bro.counter)
                    sprite_set_anim(bro->u.bro.attached, step->anim, 0, NULL, 0);
            }
        }
        if (room->keys->held & bro->u.bro.button->key)
            break;
        if (bro->u.bro.counter < HAND_CHARGE_FRAMES)
        {
            bro_end_hand(bro);
            bro->u.bro.partner->u.bro.busy = 0;
            break;
        }
        bro->action = BRO_HAND_THROW;
        OBJ_CALL(bro, syncFacing, 1);
        bro->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        break;
    case BRO_HAND_THROW:
        if (!bro->sprite->flags.bits.animDone)
            break;
        if (bro_tool_hits_obj(bro, TOOL_HAND, room->entries, room->entryCount) ||
            bro_tool_hits_tile(bro, TOOL_HAND))
            bro->u.bro.counter = 5;
        else
            bro->u.bro.counter = 40;
        bro->state = OBJ_STATE_STILL;
        bro->action = BRO_HAND_FLAME;
        BRO_THROW_GLOW(bro);
        break;
    case BRO_HAND_FLAME:
        if (bro->u.bro.attached->anim == GLOW_THROWN && bro->u.bro.attached->flags.bits.animDone)
            sprite_set_anim(bro->u.bro.attached, GLOW_OUT, 0, NULL, 0);
        if (bro->u.bro.counter != 0 && --bro->u.bro.counter == 0)
        {
            bro_end_hand(bro);
            bro->u.bro.partner->u.bro.busy = 0;
        }
        break;
    case BRO_SPIT_ALL:
        if (--bro->u.bro.counter == 0)
        {
            bro_set_sprite(bro, BRO_SPRITE_MARIO);
            shot_end(room->shots[0]);
            BRO_ACTIONS_ENDED(room);
        }
        break;
    case BRO_DIG_OUT:
        if (!bro->sprite->flags.bits.animDone)
            break;
        bro->state = OBJ_STATE_WALK;
        bro->dir = DIR8_DOWN_LEFT;
        obj_jump_to_height(bro, 12, DEFAULT_GRAVITY >> room->underwater, -1);
        bro_set_sprite(bro, BRO_SPRITE_LUIGI);
        bro->airborne = 0;
        bro->u.bro.counter = 0;
        bro->action = BRO_DIG_OUT_JUMP;
        break;
    case BRO_DIG_OUT_JUMP:
        /* he turns around until he faces his heading */
        bro->u.bro.counter++;
        if (bro->u.bro.counter & ((2 << room->underwater) >> room->fastMoves))
            bro->dir++;
        obj_step_jump(bro);
        bro_settle_on_floor(bro, room->entries, 0, 0);
        OBJ_CALL(bro, syncFacing, 1);
        if (bro->speedZ < 0)
        {
            bro->zOffset = bro->prev.zOffset;
            if (obj_dir(bro) == (bro->heading >> 5))
            {
                BRO_ACTIONS_ENDED(room);
            }
        }
        break;
    case BRO_BARREL_ENTER:
    case BRO_BARREL_ENTER_JUMP:
        break;
    case BRO_BARREL_BREAK:
        obj_step_jump(bro);
        bro_settle_on_floor(bro, room->entries, 0, 0);
        OBJ_CALL(bro, syncFacing, 1);
        if (bro->speedZ < 0)
        {
            bro->zOffset = bro->prev.zOffset;
            bro->u.bro.onlyMeetsBoards = 0;
            BRO_ACTIONS_ENDED(room);
        }
        break;
    case BRO_MINI_BATTLE:
        /* bro_step_regrow */
        code = gRegrowStepsAlone[bro->u.bro.counter / 4];
        last = code & REGROW_LAST;
        anim = bro->sprite->anim;
        frame = bro->sprite->frame;
        size = code & REGROW_SIZE;
        bro_set_sprite(bro, gRegrowSizesAlone[size + bro->u.bro.statusIndex * 2]);
        sprite_set_anim(bro->sprite, anim, frame, NULL, 0);
        bro->sprite->scaleY = gRegrowSizesAlone[size + bro->u.bro.statusIndex * 2 + 1];
        if (last != 0)
        {
            BRO_ACTIONS_ENDED(room);
        }
        else
        {
            bro->u.bro.counter++;
        }
        break;
    case BRO_BLINK:
        if ((s8)bro->blinkTimer == 0)
        {
            BRO_ACTIONS_ENDED(room);
        }
        break;
    }
}

extern const u8 gRegrowStepsJoined[];
extern const u16 gRegrowSizesJoined[];

/* The same for bros who are doing something together. */
void bros_step_joined_battle_start(struct Room *room)
{
    u8 code;
    u8 last;
    u8 anim;
    u8 frame;
    u32 size;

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
        obj_step_jump(room->back);
        bro_settle_on_floor(room->back, room->entries, 0, 0);
        break;
    case BRO_HIGH_JUMP_FLY_UP:
    case BRO_HIGH_JUMP_FLY_DOWN:
    case BRO_SPIN_FALL:
        obj_step_jump(room->front);
        bro_settle_on_floor(room->front, room->entries, 0, 0);
        room->back->onUpperFloor = room->front->onUpperFloor;
        room->back->dir = room->front->dir;
        room->back->heading = room->front->heading;
        BACK_BRO_RIDE(room, CARRY_HEIGHT);
        break;
    case BRO_MINI_JUMP:
    case BRO_MINI_JUMP_BLOCKED_UP:
    case BRO_MINI_JUMP_BLOCKED_DOWN:
    case BRO_MINI_JUMP_LAND:
    case BRO_MINI_JUMP_OFF_UP:
    case BRO_MINI_JUMP_OFF_DOWN:
        obj_step_jump(room->front);
        bro_settle_on_floor(room->front, room->entries, 0, 0);
        break;
    case BRO_MINI_BATTLE:
        /* bro_step_regrow for the one in front */
        code = gRegrowStepsJoined[room->front->u.bro.counter / 4];
        last = code & REGROW_LAST;
        anim = room->front->sprite->anim;
        frame = room->front->sprite->frame;
        size = code & REGROW_SIZE;
        bro_set_sprite(room->front, gRegrowSizesJoined[size + room->front->u.bro.statusIndex * 2]);
        sprite_set_anim(room->front->sprite, anim, frame, NULL, 0);
        room->front->sprite->scaleY = gRegrowSizesJoined[size + room->front->u.bro.statusIndex * 2 + 1];
        if (last != 0)
        {
            BRO_ACTIONS_ENDED(room);
        }
        else
        {
            room->front->u.bro.counter++;
        }
        break;
    case BRO_BARREL_BREAK:
    case BRO_BARREL_BATTLE:
        obj_step_jump(room->front);
        bro_settle_on_floor(room->front, room->entries, 0, 0);
        if (room->front->speedZ < 0)
        {
            room->front->zOffset = room->front->prev.zOffset;
            BRO_ACTIONS_ENDED(room);
        }
        break;
    case BRO_BLINK:
        room->back->sprite->flags.bits.hold = 1;
        if ((s8)room->front->blinkTimer == -1)
        {
            room->back->stoppedByTiles = 1;
            room->back->airborne = 0;
            room->back->followsFloor = 1;
            BRO_ACTIONS_ENDED(room);
        }
        break;
    default:
        obj_step_jump(room->front);
        bro_settle_on_floor(room->front, room->entries, 0, 0);
        obj_step_jump(room->back);
        bro_settle_on_floor(room->back, room->entries, 0, 0);
        break;
    }
}
