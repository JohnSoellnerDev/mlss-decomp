/* The way into a battle: the bros end what they are doing, each technique in its own way, and a star breaks
 * up the picture. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/bros/bro_class.h"
#include "field/bros/bro_contacts.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bro_tools.h"
#include "field/bros/bros.h"
#include "field/bros/bros_battle_start.h"
#include "field/bros/bros_pair_move.h"
#include "field/bros/bros_state.h"
#include "field/bros/bros_walk.h"
#include "field/field_map.h"
#include "field/field_map_load.h"
#include "field/hit_block.h"
#include "field/obj.h"
#include "field/obj_defs.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/room_build.h"
#include "field/room_camera.h"
#include "field/room_change.h"
#include "field/room_sprites.h"
#include "field/room_state.h"
#include "field/room_update.h"
#include "field/shot.h"
#include "gfx/canvas.h"
#include "gfx/ring_wipe.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "script/field_script.h"
#include "script/script_vars.h"
#include "struct/anim_set.h"
#include "struct/battle_params.h"
#include "struct/bro_action.h"
#include "struct/bro_button.h"
#include "struct/bro_sprite.h"
#include "struct/canvas.h"
#include "struct/field_map.h"
#include "struct/field_obj.h"
#include "struct/game_vars.h"
#include "struct/io_shadow.h"
#include "struct/map_tile.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/palette_fader.h"
#include "struct/party.h"
#include "struct/ring_wipe.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/task.h"

/* ==========================================================================
 * Which actions are techniques
 * ========================================================================== */

static u32 bro_action_is_technique(s32 action)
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

GlowStep gBattleHandChargeSteps[] = {
#include "data/field/bros/bros_battle_start/gBattleHandChargeSteps.inc"
};

u8 gRegrowStepsAlone[] = {
#include "data/field/bros/bros_battle_start/gRegrowStepsAlone.inc"
};

u16 gRegrowSizesAlone[] = {
#include "data/field/bros/bros_battle_start/gRegrowSizesAlone.inc"
};

u8 gRegrowStepsJoined[] = {
#include "data/field/bros/bros_battle_start/gRegrowStepsJoined.inc"
};

u16 gRegrowSizesJoined[] = {
#include "data/field/bros/bros_battle_start/gRegrowSizesJoined.inc"
};

u8 gRegrowSteps[] = {
#include "data/field/bros/bros_battle_start/gRegrowSteps.inc"
};

u16 gRegrowSizes[] = {
#include "data/field/bros/bros_battle_start/gRegrowSizes.inc"
};

/* 5 ids; the place of his one in it goes into statusIndex */
u16 gMiniMarioSprites[] = {
#include "data/field/bros/bros_battle_start/gMiniMarioSprites.inc"
};

#define STAR_VERTICES   20
#define STAR_FACES      26
#define STAR_FACE_BYTES 5
#define STAR_DISTANCE   0x800 /* from the eye to its middle */
#define STAR_FULL_SCALE 240   /* it fills the screen */
#define STAR_COLOUR     0x3DE /* yellow: what the screen is filled with at the end */

static Canvas *gBattleStarGfx;    /* the bitmap it is drawn into */
static s16 *gBattleStarVerts;     /* its vertices, turned: x and y on the screen, z */
static u8 *gBattleStarFaceOrder;  /* its faces, the furthest first */
static s16 *gBattleStarFaceDepth; /* the depth of each face */
static u8 gBattleStarAngleX;      /* how far it has turned about each axis */
static u8 gBattleStarAngleY;
static u8 gBattleStarAngleZ;
static s16 gBattleStarScale;     /* in 1/16 */
static u8 gBattleStarVblankSnap; /* frames the last picture took */

s16 gBattleStarVertices[] = {
#include "data/field/bros/bros_battle_start/gBattleStarVertices.inc"
};

/* 0: triangle, else quad; then its vertices */
u8 gBattleStarFaces[][STAR_FACE_BYTES] = {
#include "data/field/bros/bros_battle_start/gBattleStarFaces.inc"
};

u16 gGradientPaletteTable[] = {
#include "data/field/bros/bros_battle_start/gGradientPaletteTable.inc"
};

/* sounds by enum BattleStart: for both bros, Mario and Luigi */
u16 gRoomBattleStartSounds[] = {
#include "data/field/bros/bros_battle_start/gRoomBattleStartSounds.inc"
};

/* ==========================================================================
 * Way into a battle: the bros stop and the camera moves
 * ========================================================================== */

/* Begins the way into a battle (or, with `toBattle` 0, only stops the bros for a script): both bros drop what
 * they are doing, and the one who touched the enemy starts the move that opens the battle. */
void Room::start_battle_transition(u32 unused, u8 toBattle)
{
    /* the bros are busy and the music fades out */
    inTransition = 1;
    transitionTimer = 0;
    gfxState = TRANSITION_HIT;
    unusedKind = 2;
    transitionToBattle = toBattle;
    front->busy = back->busy = 1;
    music_set_volume(0, 0, 16);

    /* a real battle: the script pauses, the move opens it */
    if (toBattle != 0)
    {
        script->pause();

        /* a move opens the battle, unless the bros only touched the enemy */
        if (battleStart != BATTLE_START_TOUCH)
        {
            Bro *bro = bros[battleBro];
            Enemy *enemy = enemies[battleEntry];

            if (battleBody)
                enemy = (Enemy *)enemy->body;
            s32 enemyX = enemy->sprite->x;
            s32 enemyY = enemy->sprite->y;

            switch (battleStart)
            {
            /* stomp or spike gear: the bro jumps, a star shows at the hit */
            case BATTLE_START_STOMP:
            case BATTLE_START_SPIKE_GEAR:
                bro->jump_to_height(16, -1, -1);
                bro->show_battle_hit(BATTLE_HIT_STAR, 0);
                bro->attached->endMode = ANIM_VANISH;

                /* the second of the five animations of each direction: jumping */
                if (bro->spriteKind == BRO_SPRITE_MARIO || bro->spriteKind == BRO_SPRITE_MINI_MARIO ||
                    bro->spriteKind == BRO_SPRITE_LUIGI)
                {
                    sprite_set_anim(bro->sprite, (bro->sprite->anim % 5) + 5, 0, NULL, 0);
                }

                bro->attached->x = enemyX + 1;
                bro->attached->y = enemyY - enemy->spriteHeight + 2;
                break;

            /* hammer: a star shows at the hit and sits on the enemy */
            case BATTLE_START_HAMMER:
                bro->show_battle_hit(BATTLE_HIT_STAR, 1);
                bro->attached->x = enemyX + 1;
                bro->attached->y = enemyY - enemy->spriteHeight + 2;
                break;

            /* caught: the bro is hurt, without a jump */
            case BATTLE_START_CAUGHT:
                bro->show_battle_hit(BATTLE_HIT_HURTS, 0);
                break;

            /* spiked: the bro comes down, jumps up again and is hurt */
            case BATTLE_START_SPIKED:
                bro->end_jump();
                bro->jump_to_height(16, -1, -1);
                bro->show_battle_hit(BATTLE_HIT_HURTS, 0);
                break;
            }
        }

        /* the camera moves to the bro behind, and to the floor below him */
        if (battleScrolling)
        {
            s32 broZ;

            /* the bro behind: the height of the object he stands on, if any */
            if (back->linkIndex != -1)
                broZ = entries[back->linkIndex]->posZ + entries[back->linkIndex]->zOffset;
            else
                broZ = back->posZ;

            s32 scrollX = back->posX / ONE_PIXEL - 120;
            s32 scrollY = (back->posY - broZ) / ONE_PIXEL;
            start_scroll(1, 0, scrollX, scrollY - (back->jumpFrame != -1 ? followBottom : jumpFollowBottom),
                         12 * ONE_PIXEL);
        }
    }
    else
    {
        battleStart = BATTLE_START_TOUCH;
    }

    /* from now on the room runs the way into the battle */
    phase = ROOM_BATTLE;
}

/* ==========================================================================
 * The move that opens the battle hits the enemy
 * ========================================================================== */

/* Waits for the move that opens the battle to hit the enemy, then for the picture to break up. */
void Room::step_battle_transition()
{
    if (inTransition == 0)
        return;

    if (battleScrolling)
    {
        step_scroll();
        battleScrolling = is_scrolling();
    }

    Bro *bro = bros[battleBro];

    /* until the move hits: each kind of move ends in its own way */
    if (gfxState == TRANSITION_HIT)
    {
        Enemy *enemy = enemies[battleEntry];

        if (battleBody)
            enemy = (Enemy *)enemy->body;
        s32 enemyX = enemy->sprite->x;
        s32 enemyY = enemy->sprite->y;

        switch (battleStart)
        {
        case BATTLE_START_STOMP:
        case BATTLE_START_SPIKE_GEAR:
            /* stomp: the bro lands; the end comes when the star has vanished */
            if (bro->speedZ < 0)
                bro->reset_jump();

            if (bro->attached->hidden)
            {
                transitionTimer = 0;
                gfxState = TRANSITION_END_ACTIONS;
            }
            else
            {
                bro->attached->x = enemyX + 1;
                bro->attached->y = enemyY - entries[battleEntry]->spriteHeight + 2;
            }

            break;

        case BATTLE_START_HAMMER:
            /* hammer: 30 frames, then the end */
            if (++transitionTimer == 30)
            {
                transitionTimer = 0;
                gfxState = TRANSITION_END_ACTIONS;
            }
            else
            {
                bro->attached->x = enemyX + 1;
                bro->attached->y = enemyY - entries[battleEntry]->spriteHeight + 2;
            }

            break;

        case BATTLE_START_CAUGHT:
            /* caught: 15 frames, then the end */
            if (++transitionTimer == 15)
            {
                transitionTimer = 0;
                gfxState = TRANSITION_END_ACTIONS;
            }

            break;

        case BATTLE_START_SPIKED:
            /* spiked: the end comes when the bro comes down */
            if (bro->speedZ < 0)
            {
                bro->reset_jump();
                transitionTimer = 0;
                gfxState = TRANSITION_END_ACTIONS;
            }

            break;

        default:
            gfxState = TRANSITION_END_ACTIONS;
            break;
        }

        /* the move ends: the bros stop what they were doing */
        if (gfxState == TRANSITION_END_ACTIONS)
        {
            /* joined bros end their move and jump first */
            if (front->joined)
            {
                front->end_move();
                front->end_jump();
                back->end_move();
                back->end_jump();
            }

            switch (front->button->actionSet)
            {
            case ACTIONS_WATER:
                /* water: a joined pair drops the technique, else he spits */
                if (front->joined)
                    bro_drop_technique(front);
                else
                    bro_spit_out_for_battle(front);

                break;

            case ACTIONS_UNDERGROUND:
                /* underground: joined, the back bro drops his technique */
                if (front->joined)
                {
                    bro_drop_technique(bros[1]);
                    break;
                }

                /* the second bro digs out; otherwise only the star shows */
                if (together || bro->index == 1)
                    bro_dig_out_for_battle(bros[1]);
                else
                    gfxState = TRANSITION_STAR;

                break;

            case ACTIONS_BARREL:
                /* barrel: together, the second bro breaks it, else only the star */
                if (together)
                    bro_break_barrel_for_battle(bros[1]);
                else
                    gfxState = TRANSITION_STAR;

                break;

            case ACTIONS_BARREL_RIDE:
                /* riding the barrel: both bros break it */
                bros_break_barrel_for_battle();
                break;

            case ACTIONS_MINI:
                /* mini: Mario grows again, or a joined pair drops its technique */
                if (back->action > BRO_MINI_HAND_BACK)
                    bro_regrow_for_battle(bros[0]);
                else if (front->joined)
                    bro_drop_technique(bros[0]);
                else if (together || bro->index == 0)
                    bro_regrow_for_battle(bros[0]);
                else
                    gfxState = TRANSITION_STAR;

                break;

            case ACTIONS_DASH:
            case ACTIONS_SYNC:
            case ACTIONS_SQUASH_LUIGI:
            case ACTIONS_SQUASH_MARIO:
            case ACTIONS_BURN_LUIGI:
            case ACTIONS_ZAP_MARIO:
                /* dash, sync, squash, burn and zap: only the star, no picture of their own */
                gfxState = TRANSITION_STAR;
                resetsAction = 1;
                break;

            default:
                gfxState = TRANSITION_STAR;
                break;
            }
        }
    }
    else if (gfxState != TRANSITION_END_ACTIONS && !battleScrolling)
    {
        /* the star turns out of the picture; the battle begins when it is done */
        step_battle_star();

        if (inTransition)
        {
            transitionTimer++;
        }
        else
        {
            /* the star is gone: the bro's picture goes, the room is idle again */
            sprite_delist(bro->attached);
            phase = ROOM_IDLE;
            front->busy = back->busy = 0;
        }
    }
}

/* ==========================================================================
 * The bros finish what they do before a battle
 * ========================================================================== */

/* Is the way into a battle still going on? */
bool Room::in_transition()
{
    return inTransition != 0;
}

/* Lets the bros end what they were doing while the way into the battle runs. */
void Room::bros_step_battle_start()
{
    if (front->joined)
    {
        bros_step_joined_battle_start();
    }
    else
    {
        if (bro_action_is_technique(front->action))
        {
            bro_step_battle_start(front);
        }
        else
        {
            front->sprite->hold = 1;
            front->step_motion(entries);
        }

        if (bro_action_is_technique(back->action))
        {
            bro_step_battle_start(back);
        }
        else
        {
            back->sprite->hold = 1;
            back->step_motion(entries);
        }
    }
}

/* The same for one bro on his own. */
void Room::bro_step_battle_start(Bro *bro)
{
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
        /* charging counts frames until the hand is full */
        if (bro->counter < HAND_CHARGE_FRAMES)
        {
            bro->counter++;

            const GlowStep *step = gBattleHandChargeSteps;
            for (u32 i = 0; i < 4; i++, step++)
            {
                if (step->frame == bro->counter)
                    sprite_set_anim(bro->attached, step->anim, 0, NULL, 0);
            }
        }

        /* the button is still held: the charge goes on */
        if (keys->held & bro->button->key)
            break;

        /* let go too early: the hand ends and the partner is free */
        if (bro->counter < HAND_CHARGE_FRAMES)
        {
            bro->end_hand();
            bro->partner->busy = 0;
            break;
        }

        /* let go when full: the hand is thrown */
        bro->action = BRO_HAND_THROW;
        bro->sync_facing(1);
        bro->sprite->endMode = ANIM_HOLD_LAST;
        break;

    case BRO_HAND_THROW:
        if (!bro->sprite->animDone)
            break;

        /* the hand hits an enemy or a wall: a short flame, else a long one */
        if (bro->tool_hits_obj(TOOL_HAND, entries, entryCount) || bro->tool_hits_tile(TOOL_HAND))
        {
            bro->counter = 5;
        }
        else
        {
            bro->counter = 40;
        }

        /* the hand is a flame that stays in place */
        bro->state = OBJ_STATE_STILL;
        bro->action = BRO_HAND_FLAME;
        sprite_set_anim(bro->attached, GLOW_THROWN, 0, NULL, 0);
        bro->attached->endMode = ANIM_HOLD_LAST;
        break;

    case BRO_HAND_FLAME:
        /* the thrown glow ends and the glow fades out */
        if (bro->attached->anim == GLOW_THROWN && bro->attached->animDone)
            sprite_set_anim(bro->attached, GLOW_OUT, 0, NULL, 0);

        /* the flame burns out: the hand ends and the partner is free */
        if (bro->counter != 0 && --bro->counter == 0)
        {
            bro->end_hand();
            bro->partner->busy = 0;
        }

        break;

    case BRO_SPIT_ALL:
        /* spitting: when the water is out, Mario is back and the star shows */
        if (--bro->counter == 0)
        {
            bro->set_sprite(BRO_SPRITE_MARIO);
            shots[0]->end();
            gfxState = TRANSITION_STAR;
            resetsAction = 1;
        }

        break;

    case BRO_DIG_OUT:
        if (!bro->sprite->animDone)
            break;

        /* out of the ground: Luigi jumps, then turns to his heading */
        bro->state = OBJ_STATE_WALK;
        bro->dir = DIR8_DOWN_LEFT;
        bro->jump_to_height(12, DEFAULT_GRAVITY >> underwater, -1);
        bro->set_sprite(BRO_SPRITE_LUIGI);
        bro->airborne = 0;
        bro->counter = 0;
        bro->action = BRO_DIG_OUT_JUMP;
        break;

    case BRO_DIG_OUT_JUMP:
        /* he turns around until he faces his heading */
        bro->counter++;
        if (bro->counter & ((2 << underwater) >> fastMoves))
            bro->dir++;

        bro->step_jump();
        bro->settle_on_floor(entries, false, false);
        bro->sync_facing(1);

        /* landing: the star shows once he faces his heading */
        if (bro->speedZ < 0)
        {
            bro->zOffset = bro->prev.zOffset;

            if (bro->dir == (bro->heading >> 5))
            {
                gfxState = TRANSITION_STAR;
                resetsAction = 1;
            }
        }

        break;

    case BRO_BARREL_ENTER:
    case BRO_BARREL_ENTER_JUMP:
        break;

    case BRO_BARREL_BREAK:
        /* jumping out of the barrel; the star shows when he lands */
        bro->step_jump();
        bro->settle_on_floor(entries, false, false);
        bro->sync_facing(1);

        if (bro->speedZ < 0)
        {
            bro->zOffset = bro->prev.zOffset;
            bro->onlyMeetsBoards = 0;
            gfxState = TRANSITION_STAR;
            resetsAction = 1;
        }

        break;

    case BRO_MINI_BATTLE:
        /* bro_step_regrow */
        code = gRegrowStepsAlone[bro->counter / 4];
        last = code & REGROW_LAST;
        anim = bro->sprite->anim;
        frame = bro->sprite->frame;
        size = code & REGROW_SIZE;
        bro->set_sprite(gRegrowSizesAlone[size + bro->statusIndex * 2]);
        sprite_set_anim(bro->sprite, anim, frame, NULL, 0);
        bro->sprite->scaleY = gRegrowSizesAlone[size + bro->statusIndex * 2 + 1];

        /* the last step of the regrow: the star shows; else one more frame */
        if (last != 0)
        {
            gfxState = TRANSITION_STAR;
            resetsAction = 1;
        }
        else
        {
            bro->counter++;
        }

        break;

    case BRO_BLINK:
        /* the blink is over: the star shows */
        if (bro->blinkTimer == 0)
        {
            gfxState = TRANSITION_STAR;
            resetsAction = 1;
        }

        break;
    }
}

/* ==========================================================================
 * Joined bros finish their jump before a battle
 * ========================================================================== */

/* The same for bros who are doing something together. */
void Room::bros_step_joined_battle_start()
{
    u8 code;
    u8 last;
    u8 anim;
    u8 frame;
    u32 size;

    switch (back->action)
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
        /* the back bro jumps or grows on his own, on the floor */
        back->step_jump();
        back->settle_on_floor(entries, false, false);
        break;

    /* the front bro flies or falls, the back bro is carried along */
    case BRO_HIGH_JUMP_FLY_UP:
    case BRO_HIGH_JUMP_FLY_DOWN:
    case BRO_SPIN_FALL:
        front->step_jump();
        front->settle_on_floor(entries, false, false);
        back->onUpperFloor = front->onUpperFloor;
        back->dir = front->dir;
        back->heading = front->heading;

        back->posX = front->posX;
        back->posY = front->posY;
        back->posZ = front->posZ;
        back->zOffset = front->zOffset + CARRY_HEIGHT;
        back->cellX = front->cellX;
        back->cellY = front->cellY;
        break;

    /* mini jumps: only the front bro jumps */
    case BRO_MINI_JUMP:
    case BRO_MINI_JUMP_BLOCKED_UP:
    case BRO_MINI_JUMP_BLOCKED_DOWN:
    case BRO_MINI_JUMP_LAND:
    case BRO_MINI_JUMP_OFF_UP:
    case BRO_MINI_JUMP_OFF_DOWN:
        front->step_jump();
        front->settle_on_floor(entries, false, false);
        break;

    /* the front bro grows again; the star shows at the end */
    case BRO_MINI_BATTLE:
        /* Room::bro_step_regrow for the one in front */
        code = gRegrowStepsJoined[front->counter / 4];
        last = code & REGROW_LAST;
        anim = front->sprite->anim;
        frame = front->sprite->frame;
        size = code & REGROW_SIZE;
        front->set_sprite(gRegrowSizesJoined[size + front->statusIndex * 2]);
        sprite_set_anim(front->sprite, anim, frame, NULL, 0);
        front->sprite->scaleY = gRegrowSizesJoined[size + front->statusIndex * 2 + 1];

        if (last != 0)
        {
            gfxState = TRANSITION_STAR;
            resetsAction = 1;
        }
        else
        {
            front->counter++;
        }

        break;

    /* the front bro jumps out of the barrel; the star shows when he lands */
    case BRO_BARREL_BREAK:
    case BRO_BARREL_BATTLE:
        front->step_jump();
        front->settle_on_floor(entries, false, false);

        if (front->speedZ < 0)
        {
            front->zOffset = front->prev.zOffset;
            gfxState = TRANSITION_STAR;
            resetsAction = 1;
        }

        break;

    /* the back bro holds still; the blink of the front bro ends the move */
    case BRO_BLINK:
        back->sprite->hold = 1;

        if (front->blinkTimer == -1)
        {
            back->stoppedByTiles = 1;
            back->airborne = 0;
            back->followsFloor = 1;
            gfxState = TRANSITION_STAR;
            resetsAction = 1;
        }

        break;

    /* any other move: both bros jump and settle on the floor */
    default:
        front->step_jump();
        front->settle_on_floor(entries, false, false);
        back->step_jump();
        back->settle_on_floor(entries, false, false);
        break;
    }
}

/* ==========================================================================
 * Bros come back for a battle: dig, regrow, barrel
 * ========================================================================== */

/* One frame of growing again before a battle: gRegrowSteps names the size for every four frames. */
void Room::bro_step_regrow(Bro *bro)
{
    u8 step = gRegrowSteps[bro->counter / 4];
    u32 last = step & REGROW_LAST;
    u8 anim = bro->sprite->anim;
    u8 frame = bro->sprite->frame;
    u32 size = step & REGROW_SIZE;
    bro->set_sprite(gRegrowSizes[size + bro->statusIndex * 2]);
    sprite_set_anim(bro->sprite, anim, frame, NULL, 0);
    bro->sprite->scaleY = gRegrowSizes[size + bro->statusIndex * 2 + 1];

    if (last != 0)
    {
        gfxState = TRANSITION_STAR;
        resetsAction = 1;
    }
    else
    {
        bro->counter++;
    }
}

/* The buried bro jumps out of the ground. */
void Room::bro_dig_out_for_battle(Bro *bro)
{
    bros_stop(1, 1);
    bro->underground = 0;
    bro->passesHardFloor = 1;
    bro->passesLedges = 1;
    bro->action = BRO_DIG_OUT;
    bro->busy = 1;
    bro->spriteOfsY = 0;
    bro->drawnBelowAll = 0;

    bro->state = OBJ_STATE_TURN_PLAY;
    bro->set_sprite(BRO_SPRITE_LUIGI_DIG_OUT);
    bro->sprite->endMode = ANIM_HOLD_LAST;
    play_sound(SOUND_DIG, -1);
}

/* Mini Mario begins to grow. */
void Room::bro_regrow_for_battle(Bro *bro)
{
    for (s32 i = 0; i < 5; i++)
    {
        if (gMiniMarioSprites[i] == bro->spriteKind)
        {
            bro->statusIndex = i;
            break;
        }
    }

    bros_stop(1, 1);
    bro->state = OBJ_STATE_STILL;
    bro->action = BRO_MINI_BATTLE;
    bro->busy = 1;
    bro->spriteOfsY = 0;

    if (bro->joined)
    {
        bro->partner->action = BRO_MINI_BATTLE;
        bro->partner->busy = 1;
        bro->partner->spriteOfsY = 0;
    }

    bro->counter = 0;
    play_sound(SOUND_GROW, -1);
}

/* The bro jumps out of his barrel, which breaks. */
void Room::bro_break_barrel_for_battle(Bro *bro)
{
    bros_stop(1, 1);
    bro->action = BRO_BARREL_BREAK;
    bro->busy = 1;
    bro->spriteOfsY = 0;

    if (bro->joined)
    {
        bro->partner->action = BRO_BARREL_BREAK;
        bro->partner->busy = 1;
        bro->partner->spriteOfsY = 0;
    }

    bro->set_sprite(BRO_SPRITE_LUIGI);
    bro->jump_to_height(24, DEFAULT_GRAVITY, walkSpeed);
    bro->sync_facing(1);
    bro->spriteOfsY = 0;
    bro->attach_barrel_debris();
    bro->attached->animSpeed = animSpeed;
    play_sound(SOUND_BARREL_BREAK, -1);
}

/* The same while the other stands on it. */
void Room::bros_break_barrel_for_battle()
{
    bros_stop(1, 1);
    back->action = front->action = BRO_BARREL_BATTLE;
    back->busy = front->busy = 1;
    back->spriteOfsY = front->spriteOfsY = 0;

    front->set_sprite(BRO_SPRITE_LUIGI);
    front->jump_to_height(24, DEFAULT_GRAVITY, walkSpeed);
    front->sync_facing(1);
    drawnInFront = 0;
    front->attach_barrel_debris();
    front->attached->animSpeed = animSpeed;
    play_sound(SOUND_BARREL_BREAK, -1);
}

/* Mario spits the water out. */
void Room::bro_spit_out_for_battle(Bro *bro)
{
    bros_stop(1, 1);
    bro->action = BRO_SPIT_ALL;
    bro->busy = 1;
    bro->spriteOfsY = 0;
    bro->state = OBJ_STATE_TURN_PLAY;
    bro->set_sprite(BRO_SPRITE_MARIO_SPIT);
    bro->animSpeed = bro->sprite->animSpeed = animSpeed;

    shots[0]->start(TOOL_SPIT_ALL, front, 0);
    bro->counter = 70;
    play_sound(SOUND_SPRAY, -1);
}

/* Any other technique: the bro just looks normal again and blinks. */
void Room::bro_drop_technique(Bro *bro)
{
    s32 normalSprite;

    bro->action = BRO_BLINK;
    if (bro->joined)
        bro->partner->action = BRO_BLINK;
    for (s32 i = 0; i < ROOM_SHOTS; i++)
        shots[i]->end();

    if (bro->index == 0)
        normalSprite = BRO_SPRITE_MARIO;
    else
        normalSprite = BRO_SPRITE_LUIGI;

    bro->set_sprite(normalSprite);
    Sprite *sprite = bro->sprite;
    sprite->scaleY = 0x100;
    sprite->scaleX = 0x100;

    bro->spriteOfsY = 0;
    bro->start_blink(BLINK_SLOWER);
    play_sound(SOUND_DROP_TECHNIQUE, -1);
}

/* ==========================================================================
 * The star that turns out of the picture
 * ========================================================================== */

/* One frame of the star that turns out of the picture before a battle: a solid with 20 corners and 26 faces,
 * drawn by hand into a bitmap, until it fills the screen. */
void Room::step_battle_star()
{
    switch (gfxState)
    {
    /* the fader, the wipe, the map and the text go; the star can be drawn */
    case TRANSITION_STAR:
        gSys.oamHold = 1;
        gBgRequestPtr->bg0On = 0;
        script->pause();
        delete fader;

        fader = NULL;
        script->free_text();
        delete ringWipe;

        ringWipe = NULL;
        delete map;
        map = NULL;
        delete entryTask;

        entryTask = NULL;
        keep_palettes(ALL_PALETTES, ALL_PALETTES);
        set_vblank_handler(NULL, 0);
        DmaStop(0);
        gfxState++;
        break;

    case TRANSITION_STAR_SPRITES:
        delete oamTask;
        oamTask = NULL;

        /* the sprites with top priority drop to the next priority */
        for (s32 oamIndex = 0; oamIndex < 128; oamIndex++)
        {
            if (gSys.oam[0][oamIndex].attr2.bits.priority == 0)
                gSys.oam[0][oamIndex].attr2.bits.priority = 1;
        }

        /* pending sprite callbacks are freed first */
        if (callbacksPending)
        {
            sprites_free();
            callbacksPending = 0;
        }

        /* buffers for the picture, corners, face order and depths */
        gBattleStarGfx = new (0, "BGBM", 1) Canvas(VRAM_OFFSET(BG_MAP(22)), VRAM_OFFSET(BG_MAP(21)), 15);
        gBattleStarVerts = new (0, "PBUF", 1) s16[STAR_VERTICES * 3];
        gBattleStarFaceOrder = new (0, "SBUF", 1) u8[STAR_FACES];
        gBattleStarFaceDepth = new (0, "SZBF", 1) s16[STAR_FACES];

        /* the star starts flat, at size 0 */
        gBattleStarAngleX = 0;
        gBattleStarAngleY = 0;
        gBattleStarAngleZ = 0;
        gBattleStarScale = 0;
        gfxState++;
        break;

    /* the screen of the star goes on: backdrop, background and sound */
    case TRANSITION_STAR_GRAPHICS:
        gBattleStarGfx->upload_map();
        gBgRequestPtr->bg0Vofs = 0;
        gBgRequestPtr->bg0Hofs = 0;

        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(21);
        CpuCopy32(gGradientPaletteTable, BG_PALETTE(15), PALETTE_SIZE);
        gSys.bgPalDirty |= 1 << 15;
        gBgRequestPtr->bg0On = 1;

        /* the start sound depends on who starts the battle */
        if (together || switching)
            play_sound(gRoomBattleStartSounds[battleStart], -1);
        else if (transitionToBattle)
            play_sound(gRoomBattleStartSounds[(battleBro + 1) * 6 + battleStart], -1);
        else
            play_sound(gRoomBattleStartSounds[(leader + 1) * 6 + battleStart], -1);

        gfxState++;
        break;

    case TRANSITION_STAR_GROWS:
        /* full size: the screen is filled with the star's colour */
        if (gBattleStarScale >= STAR_FULL_SCALE)
        {
            gSys.palMask = 0;
            gMemFill(STAR_COLOUR << 16 | STAR_COLOUR, BG_PALETTE(0), PLTT_SIZE);
            gMemFill(STAR_COLOUR << 16 | STAR_COLOUR, (void *)PLTT, PLTT_SIZE);
            gfxState++;

            gBattleStarScale = 0;
            gBattleStarAngleX = 0;
            gBattleStarAngleY = 0;
            gBattleStarAngleZ = 0;
        }
        else
        {
            u8 swapped;

            /* a new frame: the picture is cleared and the corners are copied */
            gBattleStarGfx->fill(0);
            CpuCopy16(gBattleStarVertices, gBattleStarVerts, STAR_VERTICES * 3 * sizeof(s16));

            /* turned about x, y and z, then seen in perspective */
            s16 *vertex = gBattleStarVerts;

            for (u32 vertexNum = 0; vertexNum < STAR_VERTICES; vertexNum++)
            {
                s32 second;
                s32 first;

                vertex[1] = (gCosineTable[gBattleStarAngleX] * (first = vertex[1]) +
                             gSineTable[gBattleStarAngleX] * (second = vertex[2])) /
                            SINE_ONE;
                vertex[2] =
                    (gSineTable[gBattleStarAngleX] * -first + gCosineTable[gBattleStarAngleX] * second) /
                    SINE_ONE;

                vertex[0] = (gCosineTable[gBattleStarAngleY] * (first = vertex[0]) -
                             gSineTable[gBattleStarAngleY] * (second = vertex[2])) /
                            SINE_ONE;
                vertex[2] =
                    (gSineTable[gBattleStarAngleY] * first + gCosineTable[gBattleStarAngleY] * second) /
                    SINE_ONE;

                vertex[0] = (gCosineTable[gBattleStarAngleZ] * (first = vertex[0]) -
                             gSineTable[gBattleStarAngleZ] * (second = vertex[1])) /
                            SINE_ONE;
                vertex[1] =
                    (gSineTable[gBattleStarAngleZ] * first + gCosineTable[gBattleStarAngleZ] * second) /
                    SINE_ONE;

                vertex[2] -= STAR_DISTANCE;
                vertex[0] = DIV(-(vertex[0] * STAR_DISTANCE), vertex[2]) * gBattleStarScale / 16;
                vertex[1] = DIV(-(vertex[1] * STAR_DISTANCE), vertex[2]) * gBattleStarScale / 16;
                vertex[0] += 120;
                vertex[1] += 80;
                vertex += 3;
            }

            /* the faces are drawn from the back to the front, by the mean depth of their corners */
            u8 *order = gBattleStarFaceOrder;
            s16 *depth = gBattleStarFaceDepth;
            const u8 *face = gBattleStarFaces[0];

            for (u32 faceNum = 0; faceNum < STAR_FACES; faceNum++)
            {
                *order++ = faceNum;

                if (face[0] == 0)
                {
                    *depth++ = (gBattleStarVerts[face[1] * 3 + 2] + gBattleStarVerts[face[2] * 3 + 2] +
                                gBattleStarVerts[face[3] * 3 + 2]) /
                               3;
                }
                else
                {
                    s16 *quadDepth = depth;
                    s32 sum = gBattleStarVerts[face[1] * 3 + 2] + gBattleStarVerts[face[2] * 3 + 2] +
                              gBattleStarVerts[face[3] * 3 + 2] + gBattleStarVerts[face[4] * 3 + 2];

                    /* sum / 4, but with the step of depth in front of it */
                    depth = quadDepth + 1;
                    if (sum < 0)
                        sum += 3;
                    *quadDepth = sum >> 2;
                }

                face += STAR_FACE_BYTES;
            }

            /* bubble sort of the faces by depth, until no two swap */
            do
            {
                swapped = false;
                order = gBattleStarFaceOrder;

                for (u32 pos = 0; pos < STAR_FACES - 1; pos++)
                {
                    if (gBattleStarFaceDepth[order[0]] > gBattleStarFaceDepth[order[1]])
                    {
                        u8 nearer = order[0];

                        order[0] = order[1];
                        order[1] = nearer;
                        swapped = true;
                    }

                    order++;
                }
            } while (swapped);

            order = gBattleStarFaceOrder;

            for (u32 drawn = 0; drawn < STAR_FACES; drawn++)
            {
                u8 faceNumDrawn = *order++;

                face = gBattleStarFaces[faceNumDrawn];

                /* both kinds of faces are left out where they show their back */
                if (face[0] == 0)
                {
                    gBattleStarGfx->draw_triangle(
                        gBattleStarVerts[face[1] * 3], gBattleStarVerts[face[1] * 3 + 1],
                        gBattleStarVerts[face[2] * 3], gBattleStarVerts[face[2] * 3 + 1],
                        gBattleStarVerts[face[3] * 3], gBattleStarVerts[face[3] * 3 + 1], 15, true);
                }
                else
                {
                    gBattleStarGfx->draw_quad(
                        gBattleStarVerts[face[1] * 3], gBattleStarVerts[face[1] * 3 + 1],
                        gBattleStarVerts[face[2] * 3], gBattleStarVerts[face[2] * 3 + 1],
                        gBattleStarVerts[face[3] * 3], gBattleStarVerts[face[3] * 3 + 1],
                        gBattleStarVerts[face[4] * 3], gBattleStarVerts[face[4] * 3 + 1], 8, true);
                }
            }

            /* the longer the picture took, the further it goes on */
            gBattleStarGfx->make_tiles();
            gBattleStarGfx->upload_tiles();
            gBattleStarVblankSnap = gSys.vblankCount;
            gBattleStarScale += gBattleStarVblankSnap * 4;
            gBattleStarAngleY += gBattleStarVblankSnap * 4;
            gBattleStarAngleZ += gBattleStarVblankSnap * 4;
        }

        break;

    /* the battle can begin */
    case 4:
        delete gBattleStarFaceDepth;
        delete gBattleStarFaceOrder;
        delete gBattleStarVerts;
        delete gBattleStarGfx;

        inTransition = 0;
        gSys.oamHold = 0;
        battle.fadeColour = STAR_COLOUR;
        if (!transitionToBattle)
            script->resume();

        break;
    }
}
