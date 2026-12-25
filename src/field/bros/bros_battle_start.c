/* The way into a battle: the bros end what they are doing, each technique in its own way. */

#include "global.h"
#include "field/bros/bro_class.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bro_tools.h"
#include "field/bros/bros.h"
#include "field/bros/bros_battle_start.h"
#include "field/bros/bros_walk.h"
#include "field/obj.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/room_camera.h"
#include "field/room_sprites.h"
#include "field/room_state.h"
#include "field/shot.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "struct/battle_params.h"
#include "struct/bro_action.h"
#include "struct/bro_sprite.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "struct/vtable.h"
#include "system/sound.h"
#include "system/task.h"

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

extern const u8 gRegrowSteps[];
extern const u16 gRegrowSizes[];

/* ==========================================================================
 * The way into a battle
 * ========================================================================== */

/* Begins the way into a battle (or, with `toBattle` 0, only stops the bros for a script): both bros drop what
 * they are doing, and the one who touched the enemy starts the move that opens the battle. */
void room_start_battle_transition(struct Room *room, u32 unused, u8 toBattle)
{
    s32 enemyX;
    s32 enemyY;
    s32 broZ;
    s32 scrollX;
    s32 scrollY;

    room->inTransition = 1;
    room->transitionTimer = 0;
    room->gfxState = TRANSITION_HIT;
    room->unusedKind = 2;
    room->transitionToBattle = toBattle;
    room->front->u.bro.busy = room->back->u.bro.busy = 1;
    music_set_volume(0, 0, 16);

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
                bro->u.bro.attached->flags.mode = ANIM_VANISH;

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
                broZ = OBJ_Z(room->entries[room->back->linkIndex]);
            else
                broZ = room->back->posZ;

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
                obj_reset_jump(bro);
            if (bro->u.bro.attached->flags.hidden)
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
            if (++room->transitionTimer == 30)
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
            if (++room->transitionTimer == 15)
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
                    bro_drop_technique(room, room->front);
                else
                    bro_spit_out_for_battle(room, room->front);
                break;

            case ACTIONS_UNDERGROUND:
                if (room->front->u.bro.joined)
                {
                    bro_drop_technique(room, room->entries[1]);
                    break;
                }

                if (room->together || bro->index == 1)
                    bro_dig_out_for_battle(room, room->entries[1]);
                else
                    room->gfxState = TRANSITION_STAR;
                break;

            case ACTIONS_BARREL:
                if (room->together)
                    bro_break_barrel_for_battle(room, room->entries[1]);
                else
                    room->gfxState = TRANSITION_STAR;
                break;

            case ACTIONS_BARREL_RIDE:
                bros_break_barrel_for_battle(room);
                break;

            case ACTIONS_MINI:
                if (room->back->action > BRO_MINI_HAND_BACK)
                    bro_regrow_for_battle(room, room->entries[0]);
                else if (room->front->u.bro.joined)
                    bro_drop_technique(room, room->entries[0]);
                else if (room->together || bro->index == 0)
                    bro_regrow_for_battle(room, room->entries[0]);
                else
                    room->gfxState = TRANSITION_STAR;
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
            room->front->sprite->flags.hold = 1;
            bro_step_motion(room->front, room->entries);
        }

        if (bro_action_is_technique(room->back->action))
        {
            bro_step_battle_start(room, room->back);
        }
        else
        {
            room->back->sprite->flags.hold = 1;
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
        bro->sprite->flags.mode = ANIM_HOLD_LAST;
        break;

    case BRO_HAND_THROW:
        if (!bro->sprite->flags.animDone)
            break;

        if (bro_tool_hits_obj(bro, TOOL_HAND, room->entries, room->entryCount) ||
            bro_tool_hits_tile(bro, TOOL_HAND))
        {
            bro->u.bro.counter = 5;
        }
        else
        {
            bro->u.bro.counter = 40;
        }

        bro->state = OBJ_STATE_STILL;
        bro->action = BRO_HAND_FLAME;
        BRO_THROW_GLOW(bro);
        break;

    case BRO_HAND_FLAME:
        if (bro->u.bro.attached->anim == GLOW_THROWN && bro->u.bro.attached->flags.animDone)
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
        if (!bro->sprite->flags.animDone)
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
        if (bro->blinkTimer == 0)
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
        room->back->sprite->flags.hold = 1;

        if (room->front->blinkTimer == -1)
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

/* ==========================================================================
 * Ending a technique before the battle
 * ========================================================================== */

/* One frame of growing again before a battle: gRegrowSteps names the size for every four frames. */
void bro_step_regrow(struct Room *room, struct FieldObj *bro)
{
    u8 step = gRegrowSteps[bro->u.bro.counter / 4];
    u32 last = step & REGROW_LAST;
    u8 anim = bro->sprite->anim;
    u8 frame = bro->sprite->frame;
    u32 size = step & REGROW_SIZE;

    bro_set_sprite(bro, gRegrowSizes[size + bro->u.bro.statusIndex * 2]);
    sprite_set_anim(bro->sprite, anim, frame, NULL, 0);
    bro->sprite->scaleY = gRegrowSizes[size + bro->u.bro.statusIndex * 2 + 1];

    if (last != 0)
    {
        room->gfxState = TRANSITION_STAR;
        room->resetsAction = 1;
    }
    else
    {
        bro->u.bro.counter++;
    }
}

/* The buried bro jumps out of the ground. */
void bro_dig_out_for_battle(struct Room *room, struct FieldObj *bro)
{
    bros_stop(room, 1, 1);
    bro->u.bro.underground = 0;
    bro->passesHardFloor = 1;
    bro->passesLedges = 1;
    bro->action = BRO_DIG_OUT;
    bro->u.bro.busy = 1;
    bro->spriteOfsY = 0;
    bro->u.bro.drawnBelowAll = 0;

    bro->state = OBJ_STATE_TURN_PLAY;
    bro_set_sprite(bro, BRO_SPRITE_LUIGI_DIG_OUT);
    bro->sprite->flags.mode = ANIM_HOLD_LAST;
    play_sound(SOUND_DIG, -1);
}

extern const u16 gMiniMarioSprites[]; /* 5 ids; the place of his one in it goes into statusIndex */

/* Mini Mario begins to grow. */
void bro_regrow_for_battle(struct Room *room, struct FieldObj *bro)
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        if (gMiniMarioSprites[i] == bro->spriteKind)
        {
            bro->u.bro.statusIndex = i;
            break;
        }
    }

    bros_stop(room, 1, 1);

    bro->state = OBJ_STATE_STILL;
    bro->action = BRO_MINI_BATTLE;
    bro->u.bro.busy = 1;
    bro->spriteOfsY = 0;

    if (bro->u.bro.joined)
    {
        bro->u.bro.partner->action = BRO_MINI_BATTLE;
        bro->u.bro.partner->u.bro.busy = 1;
        bro->u.bro.partner->spriteOfsY = 0;
    }

    bro->u.bro.counter = 0;
    play_sound(SOUND_GROW, -1);
}

/* The bro jumps out of his barrel, which breaks. */
void bro_break_barrel_for_battle(struct Room *room, struct FieldObj *bro)
{
    bros_stop(room, 1, 1);
    bro->action = BRO_BARREL_BREAK;
    bro->u.bro.busy = 1;
    bro->spriteOfsY = 0;

    if (bro->u.bro.joined)
    {
        bro->u.bro.partner->action = BRO_BARREL_BREAK;
        bro->u.bro.partner->u.bro.busy = 1;
        bro->u.bro.partner->spriteOfsY = 0;
    }

    bro_set_sprite(bro, BRO_SPRITE_LUIGI);
    obj_jump_to_height(bro, 24, DEFAULT_GRAVITY, room->walkSpeed);
    OBJ_CALL(bro, syncFacing, 1);
    bro->spriteOfsY = 0;
    bro_attach_barrel_debris(bro);
    bro->u.bro.attached->animSpeed = room->animSpeed;
    play_sound(SOUND_BARREL_BREAK, -1);
}

/* The same while the other stands on it. */
void bros_break_barrel_for_battle(struct Room *room)
{
    bros_stop(room, 1, 1);
    BROS_SET_ACTION(room, BRO_BARREL_BATTLE);
    room->back->u.bro.busy = room->front->u.bro.busy = 1;
    room->back->spriteOfsY = room->front->spriteOfsY = 0;

    bro_set_sprite(room->front, BRO_SPRITE_LUIGI);
    obj_jump_to_height(room->front, 24, DEFAULT_GRAVITY, room->walkSpeed);
    OBJ_CALL(room->front, syncFacing, 1);
    room->drawnInFront = 0;
    bro_attach_barrel_debris(room->front);

    room->front->u.bro.attached->animSpeed = room->animSpeed;
    play_sound(SOUND_BARREL_BREAK, -1);
}

/* Mario spits the water out. */
void bro_spit_out_for_battle(struct Room *room, struct FieldObj *bro)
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
    play_sound(SOUND_SPRAY, -1);
}

/* Any other technique: the bro just looks normal again and blinks. */
void bro_drop_technique(struct Room *room, struct FieldObj *bro)
{
    s32 i;
    s32 normalSprite;
    struct Sprite *sprite;

    bro->action = BRO_BLINK;
    if (bro->u.bro.joined)
        bro->u.bro.partner->action = BRO_BLINK;

    for (i = 0; i < ROOM_SHOTS; i++)
        shot_end(room->shots[i]);

    if (bro->index == 0)
        normalSprite = BRO_SPRITE_MARIO;
    else
        normalSprite = BRO_SPRITE_LUIGI;

    bro_set_sprite(bro, normalSprite);
    sprite = bro->sprite;
    sprite->scaleY = FIXED(1);
    sprite->scaleX = FIXED(1);
    bro->spriteOfsY = 0;
    OBJ_CALL(bro, startBlink, BLINK_SLOWER);
    play_sound(SOUND_DROP_TECHNIQUE, -1);
}
