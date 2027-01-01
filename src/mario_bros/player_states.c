/* What a player of Mario Bros. does in one frame, for every state (enum MbPlayerState): he walks and jumps,
 * crouches, carries somebody or is carried, loses a life and comes back */

#include "mario_bros/player_states.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/battle_result.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/classic.h"
#include "mario_bros/enemy.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/player_collision.h"
#include "mario_bros/player_motion.h"
#include "mario_bros/player_setup.h"
#include "mario_bros/scene.h"
#include "mario_bros/song.h"

#define CHARGE_FRAMES   48
#define PLATFORM_FRAMES 64
#define GROW_FRAMES     24

/* ==========================================================================
 * Being hurt by enemies
 * ========================================================================== */

/* An enemy has touched him: a fireball burns him, a Freezie or an icicle freezes him. */
void mb_player_hurt(struct MbPlayer *player, struct MbActor *actor, u16 kind)
{
    u8 color = player->id * 16;

    /* a safe player is not hurt; an icicle that hits a thing does nothing */
    if (!player->safe && (kind != ACTOR_ICICLE || !actor->isThing))
    {
        u8 i;

        /* an enemy catches him and hits him; a bump from the floor does not */
        if (kind != ACTOR_BUMPED_FLOOR && !actor->isThing)
        {
            mb_enemy_catch_player(player, actor);
            mb_player_hit(player);
        }

        if (kind == ACTOR_FIREBALL || kind == ACTOR_FLAME)
        {
            /* in a one-player game the burn has its own song */
            if (gMb.game->playerMax == 0)
                m4a_song_start(SONG_BURNT_ALONE);
            for (i = 0; i < 16; i++)
                gMb.objPalette[color + i] = gBurntPalette[i];

            gMb.palRequest |= PAL_REQUEST_OBJ;
        }

        if (kind == ACTOR_FREEZIE || kind == ACTOR_ICICLE)
        {
            for (i = 0; i < 16; i++)
                gMb.objPalette[color + i] = gFrozenPalette[i];

            gMb.palRequest |= PAL_REQUEST_OBJ;
        }
    }
}

/* ==========================================================================
 * Walking, jumping and the high jump
 * ========================================================================== */

/* PLAYER_WALK: also in the air */
void mb_player_state_walk(struct MbPlayer *player)
{
    u16 starTimer = player->starTimer;
    u16 pressed = gMb.pressedKeys;
    u16 keys = gMb.heldKeys;
    s32 vx = player->vx;
    s32 vy;
    s32 speedUp = 20;
    u8 skids = player->skids;
    u8 size = player->size;
    struct MbActor *standsOn = player->standsOn;
    struct MbActor *actor = NULL;
    u8 airMode;
    u8 index;

    /* a helpless player does not steer or jump */
    if (player->helpless)
    {
        pressed = 0;
        keys = 0;
    }
    else
    {
        /* a player who can steer is no longer untouchable */
        player->untouchable = false;
    }

    /* the actor that touches him, if any */
    index = gMb.game->findHitActor(player);
    if (index != NO_ACTOR)
    {
        actor = gMb.actors[index];

        /* an enemy on its back, or any enemy with a star, is kicked */
        if (actor->onBack || starTimer != 0)
        {
            u8 roundOver = false;

            /* a coin that is touched goes onto the meter */
            if (actor->kind == ACTOR_COIN && player->coins < METER_COINS)
            {
                player->coins++;
                roundOver = mb_player_show_coins(player);
            }

            /* the kick sends the actor away */
            mb_player_kick(player, index);
            if (roundOver == true)
                return;
        }
        else
        {
            /* an enemy that is not on its back hurts him */
            mb_player_hurt(player, actor, actor->kind);
        }
    }

    vy = player->vy;

    airMode = player->airMode;

    /* on the ground, or on someone's head: a jump is possible */
    if ((!airMode || standsOn) && !player->helpless)
    {
        /* A starts the jump, higher when he runs fast */
        if (pressed & A_BUTTON)
        {
            vy = -JUMP_SPEED;
            if (vx > 0x7F || vx < -0x7F)
                vy -= RUN_JUMP_SPEED - JUMP_SPEED;

            airMode = AIR_JUMP;
            m4a_song_start(SONG_JUMP);

            /* a charged jump is a high jump, unless he holds someone */
            if (player->charged)
            {
                vy = -HIGH_JUMP_SPEED;
                player->charged = false;

                if (!player->holds)
                {
                    airMode = AIR_HIGH_JUMP;
                    if (gMb.game->playerMax == 0)
                        m4a_song_start(SONG_HIGH_JUMP_ALONE);
                }
            }
        }
    }
    else
    {
        /* in the air: gravity pulls him down */
        vy = mb_player_gravity(vy, keys);
    }

    if (keys & (DPAD_LEFT | DPAD_RIGHT))
    {
        /* a direction key cancels the charge */
        player->charged = false;

        /* small players speed up faster, and on ice it is slow */
        if (size <= SIZE_SMALL)
            speedUp = 32;
        if (player->onIce)
            speedUp = 4;
        if (starTimer != 0)
            speedUp += 8;

        /* the right key turns him to the right, unless a kick is still on */
        if (keys & DPAD_RIGHT)
        {
            if (player->kickTimer == 0)
                player->facesRight = true;

            skids = vx < 0;

            /* the speed rises to the walk speed; above it, it falls back */
            if (starTimer == 0)
            {
                if (vx < WALK_SPEED)
                {
                    vx += speedUp;
                }
                else if (vx > WALK_SPEED)
                {
                    vx -= 8;
                    if (vx < WALK_SPEED)
                        vx = WALK_SPEED;
                }
            }
            else
            {
                /* with a star he walks faster, up to the star speed */
                if (vx < STAR_WALK_SPEED)
                    vx += speedUp;
            }
        }
        else
        {
            if (player->kickTimer == 0)
                player->facesRight = false;

            skids = vx >= 0;

            if (starTimer == 0)
            {
                if (vx > -WALK_SPEED)
                {
                    vx -= speedUp;
                }
                else if (vx < -WALK_SPEED)
                {
                    vx += 8;
                    if (vx > -WALK_SPEED)
                        vx = -WALK_SPEED;
                }
            }
            else
            {
                if (vx > -STAR_WALK_SPEED)
                    vx -= speedUp;
            }
        }

        /* the way he last moved is the way he goes */
        if (vx != 0)
        {
            if (vx > 0)
                player->goesRight = true;
            else
                player->goesRight = false;
        }
    }
    else
    {
        s32 x = player->x;

        if (!player->helpless)
        {
            /* friction slows him down, but not at the two ends of the field */
            if (x >= 2 << 8 && x <= (FIELD_WIDTH - 14) << 8)
                vx = mb_player_friction(vx, size, player->onIce, airMode, player->standsOn);
        }
    }

    /* the new speed and air state are saved */
    player->airMode = airMode;
    player->vx = vx;
    if (vx == 0)
        skids = false;
    player->skids = skids;

    /* holding someone: the keys throw him, otherwise he runs */
    if (!player->holds)
        mb_player_run(player);
    else
        mb_player_throw(player, pressed);

    /* the move: first sideways, then up or down, then the field and the others */
    mb_player_move_x(player);
    player->vy = vy;
    mb_player_move_y(player);
    mb_player_check_field(player);
    mb_player_check_players(player);
    mb_player_touch_thing(player, actor);
    mb_player_skid_step(player);

    if (!airMode || standsOn)
    {
        /* down on the ground: he crouches */
        if ((keys & DPAD_DOWN) && player->state == PLAYER_WALK)
        {
            mb_player_set_posture(player, POSTURE_CROUCH);
            player->state = PLAYER_CROUCH;
            if (!player->charged)
                player->chargeTimer = 0;
        }
    }

    /* a star: its own steps run while it lasts */
    if (starTimer != 0)
        mb_player_star_step(player);

    /* the flashing while he is charged */
    mb_player_flash_step(player);
}

/* PLAYER_CROUCH: after 48 frames he is ready for the high jump. */
void mb_player_state_crouch(struct MbPlayer *player)
{
    u8 airMode = player->airMode;
    u16 pressed = gMb.pressedKeys;
    u16 keys = gMb.heldKeys;
    struct MbActor *actor = NULL;
    s32 vy;
    u8 index = gMb.game->findHitActor(player);

    /* a touched actor is kicked, taken as a coin, or hurts him */
    if (index != NO_ACTOR)
    {
        actor = gMb.actors[index];
        if (actor->onBack || player->starTimer != 0)
        {
            u8 roundOver = false;

            if (actor->kind == ACTOR_COIN && player->coins < METER_COINS)
            {
                player->coins++;
                roundOver = mb_player_show_coins(player);
            }

            mb_player_kick(player, index);
            if (roundOver == true)
                return;
        }
        else
        {
            mb_player_hurt(player, actor, actor->kind);

            /* if the hit changed his state, the crouch ends here */
            if (gMb.game->playerMax == 0 || gMbNoCartridge == true)
            {
                if (player->state != PLAYER_CROUCH)
                    return;
            }
        }
    }

    vy = player->vy;

    /* in the air, gravity works while he crouches */
    if (airMode)
        vy = mb_player_gravity(vy, keys);
    if (player->starTimer != 0)
        mb_player_star_step(player);

    /* the charge does not run while he throws */
    if (player->throwTimer == 0)
    {
        if (!player->charged)
        {
            u8 timer = player->chargeTimer;

            /* the charge counts up while L is not held */
            if (!(keys & L_BUTTON))
                timer++;

            /* enough charge: he is charged, and the sound plays */
            if (timer >= CHARGE_FRAMES)
            {
                player->charged = true;
                player->spinTimer = 0;
                player->spinFrame = 0;
                timer = 0;
                m4a_song_start(SONG_CHARGED);

                if (gMb.game->playerMax == 0)
                    m4a_song_start(SONG_CHARGED_ALONE);
            }

            player->chargeTimer = timer;
        }
        else
        {
            mb_player_flash_step(player);
        }
    }

    /* letting go of down: he stands up */
    if (!(keys & DPAD_DOWN))
    {
        mb_player_set_posture(player, POSTURE_STAND);
        if (player->state <= PLAYER_CARRIED)
            player->state = PLAYER_WALK;

        airMode = AIR_NONE;
    }
    else if (!airMode && (gMb.pressedKeys & A_BUTTON))
    {
        mb_player_set_posture(player, POSTURE_STAND);
        player->state = PLAYER_WALK;
        vy = -JUMP_SPEED;
        airMode = AIR_JUMP;
        m4a_song_start(SONG_JUMP);

        if (player->charged)
        {
            vy = -HIGH_JUMP_SPEED;
            player->charged = false;

            if (!player->holds)
            {
                airMode = AIR_HIGH_JUMP;
                if (gMb.game->playerMax == 0)
                    m4a_song_start(SONG_HIGH_JUMP_ALONE);
            }
        }

        mb_player_flash_step(player);
    }

    /* holding someone while crouching: the keys throw him */
    if (player->holds)
        mb_player_throw(player, pressed);
    if (player->cameraTurn == CAMERA_STAYS)
        player->vx = mb_player_friction(player->vx, player->size, player->onIce, airMode, player->standsOn);

    player->airMode = airMode;
    player->vy = vy;
    mb_player_move_x(player);
    mb_player_move_y(player);
    mb_player_check_field(player);
    mb_player_check_players(player);
    mb_player_touch_thing(player, actor);
}

/* ==========================================================================
 * Players stood on and squashed
 * ========================================================================== */

/* Who stands on him, NULL if there is nobody */
struct MbPlayer *mb_player_find_rider(struct MbPlayer *player)
{
    u8 h = player->boxH;
    u8 id;
    s32 x, y;
    u8 i;

    /* a safe player has no rider */
    if (player->safe)
        return NULL;

    id = player->id;
    x = (player->x >> 8) + player->boxX;
    y = (player->y >> 8) + player->boxY;

    /* another player whose feet are on his head */
    for (i = 0; i < PLAYER_COUNT; i++)
    {
        if (id != i)
        {
            struct MbPlayer *other = gMb.players[i];

            if (other->state != PLAYER_NONE)
            {
                s32 dx = (other->x >> 8) + other->boxX;

                dx -= x;
                if (dx < 0)
                    dx = -dx;

                /* close enough to the side to stand on him */
                if (dx <= other->boxW * 2)
                {
                    u8 reach = other->boxH + h;
                    s32 dy = y - ((other->y >> 8) + other->boxY);

                    if (dy >= 0 && dy <= reach)
                    {
                        /* a safe rider does not count */
                        if (!other->safe)
                            return other;

                        return NULL;
                    }
                }
            }
        }
    }

    return NULL;
}

/* ==========================================================================
 * Squashed under another player
 * ========================================================================== */

/* PLAYER_SQUASHED: he lies under the feet of another player for a while; pressing keys shortens it. When he
 * gets up, he throws the other one off. */
void mb_player_state_squashed(struct MbPlayer *player)
{
    u8 timer = player->squashTimer;
    u8 frame = player->squashFrame;
    u16 keys = gMb.heldKeys;
    u16 pressed = gMb.pressedKeys;
    struct MbActor *actor = NULL;
    struct MbPlayer *rider;
    u8 index = gMb.game->findHitActor(player);

    /* a touched actor: kicked, or it hurts him */
    if (index != NO_ACTOR)
    {
        actor = gMb.actors[index];
        if (actor->onBack || player->starTimer != 0)
        {
            u8 roundOver = false;

            if (actor->kind == ACTOR_COIN && player->coins < METER_COINS)
            {
                player->coins++;
                roundOver = mb_player_show_coins(player);
            }

            mb_player_kick(player, index);
            if (roundOver == true)
                return;
        }
        else
        {
            mb_player_hurt(player, actor, actor->kind);
        }
    }

    /* the friction slows him while the camera stays */
    if (player->cameraTurn == CAMERA_STAYS)
    {
        player->vx =
            mb_player_friction(player->vx, player->size, player->onIce, player->airMode, player->standsOn);
    }

    /* in the air, gravity works on him */
    if (player->airMode)
        player->vy = mb_player_gravity(player->vy, keys);

    mb_player_move_x(player);
    mb_player_move_y(player);
    mb_player_check_field(player);
    mb_player_check_players(player);
    mb_player_touch_thing(player, actor);

    /* who stands on him now, after the moves */
    rider = mb_player_find_rider(player);
    timer--;

    /* a direction key turns him around and shortens the squash */
    if (pressed & (DPAD_LEFT | DPAD_RIGHT))
    {
        player->goesRight = player->facesRight ^= 1;
        if (timer > 1)
            timer -= 2;
    }

    /* A lets him jump out; the one who stands on him jumps too */
    if (!player->airMode && (gMb.pressedKeys & A_BUTTON))
    {
        player->airMode = AIR_JUMP;
        player->vy = -0x100;
        if (timer > 2)
            timer -= 3;

        if (rider)
        {
            rider->airMode = AIR_JUMP;
            rider->vy = -0x100;
        }

        /* a charge is lost when he jumps out */
        if (player->charged)
        {
            player->flashFrame = 1;
            player->charged = false;
        }
    }
    else if (player->vx == 0)
    {
        /* a press to the side starts him walking, and ends a charge */
        if (pressed & DPAD_RIGHT)
        {
            player->vx = WALK_SPEED;

            if (player->charged)
            {
                player->flashFrame = 1;
                player->charged = false;
            }
        }

        if (pressed & DPAD_LEFT)
        {
            player->vx = -WALK_SPEED;

            if (player->charged)
            {
                player->flashFrame = 1;
                player->charged = false;
            }
        }
    }

    mb_player_flash_step(player);
    player->squashTimer = timer;
    player->squashFrame = frame;

    /* the squash is over: he gets up, and the one on him is thrown up */
    if (timer == 0)
    {
        mb_player_set_posture(player, POSTURE_STAND);
        if (player->state <= PLAYER_CARRIED)
            player->state = PLAYER_WALK;

        if (rider)
        {
            rider->airMode = AIR_JUMP;
            rider->bumped = false;
            rider->vy = -RUN_JUMP_SPEED;
            rider->charged = false;
        }
    }
}

/* ==========================================================================
 * Lifting another player
 * ========================================================================== */

/* PLAYER_LIFT_PLAYER */
void mb_player_state_lift_player(struct MbPlayer *player)
{
    struct MbPlayer *other = player->held.player;
    u8 frame = player->frame;

    other->vy = -0x140;

    if (frame > 4)
    {
        other->airMode = AIR_NONE;
        other->vy = 0;
        other->onIce = false;

        player->priority = 2;
        player->frameTimer = 0;
        player->frame = 0;
        player->squashTimer = 0;
        player->state = PLAYER_WALK;
        mb_player_set_posture(player, POSTURE_STAND);

        if (gMb.game->playerMax == 0)
            m4a_song_start(SONG_LIFTED_ALONE);
    }
}

/* ==========================================================================
 * Carried by another player
 * ========================================================================== */

/* PLAYER_CARRIED: he moves with the other player until that one throws him or he has pressed enough keys to
 * get free. */
void mb_player_state_carried(struct MbPlayer *player)
{
    struct MbPlayer *carrier = player->held.player;
    s32 height = 0x1200;
    u16 pressed = gMb.pressedKeys;
    u8 carrierState = carrier->state;
    u8 presses = player->squashTimer;
    u16 cameraY;
    u8 index;
    s16 x, y;
    u8 cell;

    /* while the carrier lifts him, only the vertical move is done */
    if (carrierState == PLAYER_LIFT_PLAYER)
    {
        mb_player_move_y(player);
        return;
    }

    /* an enemy on its back is kicked, another one catches him */
    index = gMb.game->findHitActor(player);
    if (index != NO_ACTOR)
    {
        struct MbActor *actor = gMb.actors[index];

        if (actor->onBack || player->starTimer != 0)
        {
            u8 roundOver = false;

            if (actor->kind == ACTOR_COIN && player->coins < METER_COINS)
            {
                player->coins++;
                roundOver = mb_player_show_coins(player);
            }

            mb_player_kick(player, index);
            if (roundOver == true)
                return;
        }
        else
        {
            u16 kind = actor->kind;

            if (kind != ACTOR_BUMPED_FLOOR)
            {
                u8 i;

                mb_enemy_catch_player(player, actor);
                index = player->id * 16; /* his palette */

                if (kind != ACTOR_ICICLE || !actor->isThing)
                {
                    /* the hit, unless it is an icicle that is a thing */
                    mb_player_hit(player);

                    /* a frozen player is shown in the ice colors */
                    if (kind == ACTOR_FREEZIE || kind == ACTOR_ICICLE)
                    {
                        for (i = 0; i < 16; i++)
                            gMb.objPalette[index + i] = gFrozenPalette[i];

                        gMb.palRequest |= PAL_REQUEST_OBJ;
                    }
                }

                /* a burning player is shown in the burnt colors */
                if (kind == ACTOR_FIREBALL || kind == ACTOR_FLAME)
                {
                    if (gMb.game->playerMax == 0)
                        m4a_song_start(SONG_BURNT_ALONE);
                    for (i = 0; i < 16; i++)
                        gMb.objPalette[index + i] = gBurntPalette[i];

                    gMb.palRequest |= PAL_REQUEST_OBJ;
                }

                return;
            }
        }
    }

    /* the height he is carried at depends on the sizes */
    if (carrier->size <= SIZE_SMALL || gMbGameKind == GAME_CLASSIC)
        height = 0xB00;

    if (player->size <= SIZE_SMALL || gMbGameKind == GAME_CLASSIC)
    {
        height = 0x1300;
        if (carrier->size <= SIZE_SMALL || gMbGameKind == GAME_CLASSIC)
            height = 0xB00;
    }

    /* the carrier crouches or is squashed: he is carried lower */
    if (carrierState == PLAYER_CROUCH || carrier->squashTimer != 0)
        height = 0x800;

    /* he is helpless and moves with the carrier */
    player->helpless = true;
    player->x = carrier->x;
    player->y = carrier->y - height;
    if (carrier->pose == POSE_CARRY_1)
        player->y -= 0x100;

    player->vx = WALK_SPEED;

    /* the camera follows the carrier */
    player->cameraX = carrier->cameraX;
    cameraY = carrier->cameraY;
    if (cameraY < 240)
        cameraY = 240;
    player->cameraY = cameraY;

    /* presses count up: after enough of them he breaks free */
    if (pressed & (A_BUTTON | DPAD_LEFT | DPAD_RIGHT))
    {
        presses++;
        if (pressed & DPAD_RIGHT)
            player->facesRight = true;
        if (pressed & DPAD_LEFT)
            player->facesRight = false;

        player->squashTimer = presses;
    }

    /* a coin under his feet or at his body is taken */
    x = (player->x >> 8) + player->boxX;

    y = player->y >> 8;
    cell = gMb.game->tileKindAt(x, y);
    if (!mb_player_take_coin(player, x, y, cell))
    {
        y += player->boxY;
        cell = gMb.game->tileKindAt(x, y);
        mb_player_take_coin(player, x, y, cell);
    }

    /* enough presses: the carrier lets go of him */
    if (presses >= 32)
    {
        mb_player_let_go(carrier);
        player->holds = HOLDS_NOTHING;
    }

    /* free again: he jumps off, in the direction the carrier faces */
    if (!player->holds)
    {
        s32 vx = carrier->facesRight ? WALK_SPEED : -WALK_SPEED;

        player->vx = vx + carrier->vx;
        player->vy = 0;
        player->airMode = AIR_JUMP;
        player->squashTimer = 0;
        player->held.player = NULL;
        player->signTimer = 300;

        if (player->state <= PLAYER_CARRIED)
            player->state = PLAYER_WALK;
    }
}

/* ==========================================================================
 * Lifting a thing
 * ========================================================================== */

/* PLAYER_LIFT_THING */
void mb_player_state_lift_thing(struct MbPlayer *player)
{
    struct MbActor *actor = player->held.actor;
    u8 frame = player->frame;

    actor->vy = -0x140;

    if (frame > 4)
    {
        mb_player_set_posture(player, POSTURE_STAND);
        actor->vy = 0;

        player->priority = 2;
        player->frameTimer = 0;
        player->frame = 0;
        player->squashTimer = 0;
        player->state = PLAYER_WALK;

        if (gMb.game->playerMax == 0)
            m4a_song_start(SONG_LIFTED_ALONE);
    }
}

/* ==========================================================================
 * Hit, falling off the field and coming back
 * ========================================================================== */

/* PLAYER_HIT: a moment of shock, then he jumps up and drops. In a battle he floats back into the game instead
 * when his last life is lost. */
void mb_player_state_hit(struct MbPlayer *player)
{
    u8 timer = player->stateTimer - 1;

    player->stateTimer = timer;

    if (timer & 0x80)
    {
        player->vy = -0x300;
        player->state++;
        player->stateTimer = 60;
        if (gMb.game->playerMax == 0 && gMbGameKind == GAME_CLASSIC)
            m4a_song_start(SONG_LOSE_LIFE_ALONE);

        m4a_song_start(SONG_LOSE_LIFE);

        if (gMbGameKind != GAME_CLASSIC && player->size == SIZE_OUT)
        {
            player->state = PLAYER_BUBBLE;
            player->goesRight = true;
            player->vx = 0x100;
            player->vy = -0x80;
        }
    }
}

/* PLAYER_DROP: falls into the water below the field */
void mb_player_state_drop(struct MbPlayer *player)
{
    u8 timer = player->stateTimer;
    s32 vy = player->vy;
    s32 y = player->y;

    /* gravity pulls him down, up to a maximum speed */
    y += vy;
    vy += 0x20;
    if (vy > 0x492)
        vy = 0x492;

    /* when he falls, the camera follows him down, but not past its lowest place */
    if (vy >= 0)
    {
        u16 cameraY = player->cameraY + (vy >> 8);

        if (cameraY > CAMERA_Y_MAX)
            cameraY = CAMERA_Y_MAX;
        player->cameraY = cameraY;
    }

    player->y = y;
    player->vy = vy;

    if (timer != 0)
    {
        timer--;
        player->stateTimer = timer;
    }

    if (y >= 512 << 8)
    {
        u16 index;

        /* he hits the water: a splash sound and a splash effect */
        m4a_song_start(SONG_SPLASH);
        index = mb_effect_spawn(EFFECT_SPLASH, player->x, 200 << 8);
        if (index != NO_EFFECT)
            gMb.effects[index]->noCoin = true;

        player->stateTimer = 100;
        player->state++;
    }
}

/* Puts him on a platform at the top of the field. */
void mb_player_come_back(struct MbPlayer *player)
{
    player->x = gPlayerStartX[player->id];
    player->cameraX = gPlayerStartCameraX[player->id];
    player->y = 184 << 8;
    player->cameraY = CAMERA_Y_MIN + 1;

    player->vy = 0;
    player->vx = 0;
    player->facesRight = false;
    player->skids = false;
    player->airMode = AIR_NONE;
    player->cameraTurn = CAMERA_STAYS;
    player->state = PLAYER_COME_BACK;
    m4a_song_start(SONG_COME_BACK);
}

/* ==========================================================================
 * Losing a life: the continue and the game over
 * ========================================================================== */

/* PLAYER_LOST: he comes back if he has another life. Without one, he may continue in the classic game while
 * there are credits. */
void mb_player_state_lost(struct MbPlayer *player)
{
    u8 timer = player->stateTimer - 1;

    player->stateTimer = timer;

    /* the wait is over: what happens next depends on the lives */
    if (timer & 0x80)
    {
        u8 i;

        /* classic game: with lives he comes back, otherwise he may continue */
        if (gMbGameKind == GAME_CLASSIC)
        {
            u8 lives = gMb.game->lives[player->id];

            gMb.game->redrawPanel = true;

            if (lives != 0)
            {
                /* enemies are still left: he comes back on a platform */
                if (gMb.game->targetsLeft != 0)
                {
                    mb_player_come_back(player);
                    if (gMb.game->lives[player->id] > 99)
                        gMb.game->lives[player->id] = 99;

                    player->frame = 0;
                }
                else
                {
                    /* no enemies left: he has finished the game */
                    player->state = PLAYER_FINISHED;

                    /* when all players have finished, the stage is cleared */
                    if (gMb.game->continueQueue[0] == 0)
                    {
                        for (i = 0; i <= gMb.game->playerMax; i++)
                        {
                            if (gMb.players[i]->state != PLAYER_FINISHED)
                                return;
                        }

                        gMb.phase = CLASSIC_CLEARED;
                    }
                }
            }
            else
            {
                u8 id;

                /* no life left: he is hidden and waits */
                player->hidden = true;
                player->overTimer = 0;
                player->declines = false;
                id = player->id;

                /* he joins the queue of players who may continue */
                for (i = 0; i < PLAYER_COUNT; i++)
                {
                    if (gMb.game->continueQueue[i] == 0)
                    {
                        gMb.game->continueQueue[i] = id + 1;
                        break;
                    }
                }

                /* credits left: he is asked whether he continues */
                if (gMb.game->credits != 0)
                {
                    player->state = PLAYER_CONTINUE;
                    player->size = SIZE_OUT;
                    player->frameTimer = 60;

                    if (id == gMb.game->localPlayer)
                    {
                        m4a_song_start(SONG_CONTINUE);
                        m4a_mplay_volume_control(&gMPlayMusic, MUSIC_TRACKS, MUSIC_VOLUME_LOW);
                    }
                }
                else
                {
                    /* no credits: he is out of the game for good */
                    gMb.game->lives[id] = 0;
                    gMb.game->playersOver |= gFigureMaskTable[id];
                    player->size = SIZE_OUT;
                    player->overTimer = 0;
                    player->state = PLAYER_OVER;
                    player->out = 1;

                    /* the queue moves up by one */
                    gMb.game->continueQueue[0] = gMb.game->continueQueue[1];
                    gMb.game->continueQueue[1] = gMb.game->continueQueue[2];
                    gMb.game->continueQueue[2] = gMb.game->continueQueue[3];
                    gMb.game->continueQueue[3] = 0;
                    mb_player_load_palette(id);

                    if (id == gMb.game->localPlayer)
                        m4a_song_start(SONG_GAME_OVER);
                }

                gMb.phase = CLASSIC_PLAY_ON;
            }
        }
        else
        {
            /* in a battle his sign is thrown up and falls down */
            player->state = PLAYER_SIGN_FALL;
            player->signX = (player->cameraX << 8) + (80 << 8);
            player->signY = (player->cameraY << 8) + (176 << 8);
            player->vx = 0;
            player->vy = -0x480;

            /* his coin meter is emptied */
            if (player->coinsTurn)
            {
                u16 *map = gMeterTilemaps[player->id];

                for (i = 0; i < METER_COINS - 1; i++)
                    *map++ = METER_TILE_COIN;
                if (gMbNoCartridge == true)
                    player->size = SIZE_OUT;
            }
        }

        mb_player_load_palette(player->id);
    }
}

/* ==========================================================================
 * The platform a player comes back on
 * ========================================================================== */

void mb_draw_platform(s32 x, s32 y, u16 tile)
{
    struct MbSprite sprite;

    sprite.x = x;
    sprite.y = y;
    sprite.hFlip = false;
    sprite.vFlip = false;
    sprite.palette = 8;

    sprite.tile = tile;
    sprite.priority = 1;
    sprite.objMode = 0;
    sprite.shape = OAM_SHAPE_WIDE;
    sprite.size = 0;
    gMb.game->drawSprite(&sprite);
}

/* PLAYER_COME_BACK */
void mb_player_state_come_back(struct MbPlayer *player)
{
    s32 x = player->x >> 8;
    s32 y = player->y;
    s32 screenY;
    s32 top;

    /* the last target is gone: he is finished, and the game is cleared unless a continue is queued */
    if (gMb.game->targetsLeft == 0)
    {
        player->state = PLAYER_FINISHED;
        if (gMb.game->continueQueue[0] == 0)
            gMb.phase = CLASSIC_CLEARED;

        return;
    }

    /* he comes down half a pixel each frame, until he reaches the platform */
    y += 0x80;
    player->y = y;
    x -= gMb.scroll[1].x;
    screenY = y >> 8;
    top = gMb.scroll[1].y - 32;
    mb_draw_platform(x, screenY - top, gPlatformTiles[0]);

    /* he reaches the platform: he is no longer untouchable and stands */
    if (y >= 248 << 8)
    {
        player->untouchable = false;
        player->frameTimer = 0;
        player->frame = 0;
        player->squashTimer = 0;
        mb_player_set_posture(player, POSTURE_STAND);
        player->state = PLAYER_ON_PLATFORM;
    }
}

/* PLAYER_ON_PLATFORM: the platform shrinks and vanishes; any key that moves him makes it vanish at once. */
void mb_player_state_on_platform(struct MbPlayer *player)
{
    u8 frame = player->frame;
    u8 timer = player->frameTimer;
    u16 pressed = gMb.pressedKeys;
    s32 x = player->x >> 8;
    s32 y;
    s32 top;

    /* no enemies left: the player finishes on the platform */
    if (gMb.game->targetsLeft == 0)
    {
        player->state = PLAYER_FINISHED;
        if (gMb.game->continueQueue[0] == 0)
            gMb.phase = CLASSIC_CLEARED;

        return;
    }

    /* the platform is drawn where the camera sees it */
    x -= gMb.scroll[1].x;
    y = player->y >> 8;
    top = gMb.scroll[1].y - 32;
    mb_draw_platform(x, y - top, gPlatformTiles[frame]);

    /* a key that moves him ends the platform at once */
    if (pressed & (A_BUTTON | DPAD_LEFT | DPAD_RIGHT))
    {
        timer = PLATFORM_FRAMES;
        frame = 3;
    }

    /* the platform shrinks one picture at a time */
    timer++;
    player->frameTimer = timer;

    if (timer >= PLATFORM_FRAMES)
    {
        player->frameTimer = 0;
        frame++;
        player->frame = frame;

        if (frame > 2)
        {
            s32 vx;

            /* the key that is pressed decides how he leaves the platform */
            if (pressed == A_BUTTON)
            {
                player->vy = -JUMP_SPEED;
                m4a_song_start(SONG_JUMP);
            }

            vx = 0;

            if (pressed == DPAD_LEFT)
            {
                vx = -WALK_SPEED;
                player->facesRight = false;
            }

            if (pressed == DPAD_RIGHT)
            {
                vx = WALK_SPEED;
                player->facesRight = true;
            }

            player->vx = vx;
            player->airMode = AIR_JUMP;
            player->charged = false;
            player->frameTimer = 0;
            player->frame = 0;
            player->state = PLAYER_WALK;
        }
    }
}

/* ==========================================================================
 * Growing, shrinking and bubbles
 * ========================================================================== */

/* PLAYER_GROW */
void mb_player_state_grow(struct MbPlayer *player)
{
    u8 timer = player->growTimer;

    mb_player_flash_step(player);
    timer++;
    player->pose = gGrowPoses[timer / 4];
    player->growTimer = timer;

    if (timer >= GROW_FRAMES)
    {
        mb_player_set_posture(player, POSTURE_STAND);
        player->untouchable = false;
        player->growTimer = 0;
        player->state = player->nextState;
    }
}

/* PLAYER_SHRINK: nothing hurts him for a while after it. */
void mb_player_state_shrink(struct MbPlayer *player)
{
    u8 timer = player->growTimer;

    timer++;
    player->pose = gGrowPoses[timer / 4];
    player->growTimer = timer;

    if (timer >= GROW_FRAMES)
    {
        u8 size = player->size;

        size--;
        if (size == SIZE_OUT)
            size = SIZE_SMALL;

        player->size = size;
        mb_player_set_posture(player, POSTURE_STAND);
        player->untouchable = false;
        player->growTimer = 0;
        player->state = player->nextState;
        player->flashFrame = 1;
        mb_player_flash_step(player);
        player->safeTimer = 255;
    }
}

/* PLAYER_BUBBLE: he rises and sways from side to side for three seconds. */
void mb_player_state_bubble(struct MbPlayer *player)
{
    u8 goesRight = player->goesRight;
    u16 timer = player->bubbleTimer;
    s32 vx = player->vx;

    player->x += vx;
    player->y += player->vy;

    /* the bubble sways: its speed changes by 8 each frame, between one pixel left and one pixel right */
    if (goesRight)
    {
        vx -= 8;
        if (vx <= -0x100)
        {
            vx = -0x100;
            goesRight = false;
        }
    }
    else
    {
        vx += 8;
        if (vx >= 0x100)
        {
            vx = 0x100;
            goesRight = true;
        }
    }

    player->goesRight = goesRight;
    player->vx = vx;
    timer++;
    player->bubbleTimer = timer;

    /* after 180 frames the bubble bursts: he comes back and flashes */
    if (timer >= 180)
    {
        player->bubbleTimer = 0;
        mb_player_come_back(player);
        player->flashFrame = 1;
        mb_player_flash_step(player);
    }
}

/* PLAYER_IN_CAN and PLAYER_FINISHED */
void mb_player_state_idle(struct MbPlayer *player)
{
    if (player->starTimer != 0)
        mb_player_star_step(player);
    if (player->throwTimer != 0)
        player->throwTimer = 0;
}

/* ==========================================================================
 * Looking around with the control pad
 * ========================================================================== */

/* A player who is out looks around with the control pad. */
void mb_player_move_camera(struct MbPlayer *player)
{
    u16 keys = gMb.heldKeys;

    /* the control pad moves the camera, and the player moves with it */
    if (keys & (DPAD_LEFT | DPAD_RIGHT | DPAD_UP | DPAD_DOWN))
    {
        s32 x = player->x;
        s32 y = player->y;
        u16 cameraX = player->cameraX;
        u16 cameraY = player->cameraY;

        /* up: the camera goes up; the player moves along until its edge */
        if (keys & DPAD_UP)
        {
            cameraY -= 2;
            if (cameraY < CAMERA_Y_MIN + 1)
                cameraY = CAMERA_Y_MIN + 1;
            else
                y -= 0x200;
        }

        /* down: the same the other way */
        if (keys & DPAD_DOWN)
        {
            cameraY += 2;
            if (cameraY > CAMERA_Y_MAX)
                cameraY = CAMERA_Y_MAX;
            else
                y += 0x200;
        }

        player->y = y;
        player->cameraY = cameraY;

        /* left and right: the same across the field */
        if (keys & DPAD_LEFT)
        {
            cameraX -= 2;
            if (cameraX < CAMERA_X_MIN >> 8)
                cameraX = CAMERA_X_MIN >> 8;
            else
                x -= 0x200;
        }

        if (keys & DPAD_RIGHT)
        {
            cameraX += 2;
            if (cameraX > CAMERA_X_MAX >> 8)
                cameraX = CAMERA_X_MAX >> 8;
            else
                x += 0x200;
        }

        player->x = x;
        player->cameraX = cameraX;
    }
}

/* ==========================================================================
 * The end of the round and of the classic game
 * ========================================================================== */

/* PLAYER_WINNER: the round of the battle ends. */
void mb_player_state_winner(struct MbPlayer *player)
{
    if (player->size != SIZE_OUT && gMb.game->winners == gFigureMaskTable[player->id])
    {
        u8 i;

        player->helpless = false;

        /* everybody still in the game is shown again, and the safe time after a hit ends */
        for (i = 0; i <= gMb.game->playerMax; i++)
        {
            struct MbPlayer *other = gMb.players[i];

            if (other->size != SIZE_OUT)
            {
                mb_player_load_palette(other->id);

                if (other->safeTimer != 0)
                {
                    other->hidden = false;
                    other->safeTimer = 0;
                }
            }
        }

        /* the winner poses when he is not in air mode */
        if (!player->airMode || (gMbNoCartridge == true && player->standsOn))
        {
            player->facesRight = false;
            player->pose = POSE_WIN;
        }

        /* the battle is over: the timer stops, and the star song and the game's song end */
        gMb.game->timer = 0;
        gMb.phase = BATTLE_END;
        m4a_song_stop(SONG_STAR);
        m4a_song_stop(gMb.game->song);
    }
}

/* The classic game ends: the screen fades out, to white with several players. */
void mb_classic_leave(void)
{
    if (gMb.game->playerMax != 0)
    {
        gMb.bldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
    }
    else
    {
        gMb.bldy = 0;
        gMb.bldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
    }

    gMb.phase = CLASSIC_END;
}

/* ==========================================================================
 * The question to continue
 * ========================================================================== */

/* PLAYER_CONTINUE: the first one in the queue is asked "CONTINUE?" */
void mb_player_state_continue(struct MbPlayer *player)
{
    u8 declines = player->declines;
    u8 id = player->id;
    u8 timer = player->frameTimer;
    u16 overTimer = player->overTimer;
    u16 pressed;

    /* no credits: the question is not asked, he is out */
    if (gMb.game->credits == 0)
    {
        gMb.game->playersOver |= gFigureMaskTable[id];
        player->overTimer = 0;
        player->state = PLAYER_OVER;
        player->size = SIZE_OUT;
        player->out = 1;

        gMb.game->continueQueue[0] = gMb.game->continueQueue[1];
        gMb.game->continueQueue[1] = gMb.game->continueQueue[2];
        gMb.game->continueQueue[2] = gMb.game->continueQueue[3];
        gMb.game->continueQueue[3] = 0;
        mb_player_load_palette(id);

        if (id == gMb.game->localPlayer)
            m4a_song_start(SONG_GAME_OVER);

        return;
    }

    /* the question waits a while, then only the first in the queue is asked */
    if (overTimer < 104)
        return;
    if (gMb.game->continueQueue[0] != id + 1)
        return;

    /* with more players, his own keys answer the question */
    if (gMb.game->playerMax != 0)
        pressed = gMb.playerKeys[id][KEYS_PRESSED];
    else
        pressed = gMb.pressedKeys;

    /* up, down or Select switches between the answers */
    if (pressed & (SELECT_BUTTON | DPAD_UP | DPAD_DOWN))
    {
        declines = (declines + 1) & 1;
        player->declines = declines;
        if (id == gMb.game->localPlayer)
            m4a_song_start(SONG_CURSOR);
    }

    /* the answer is taken when the timer has run down */
    timer--;
    if (timer != 0)
    {
        player->frameTimer = timer;
        return;
    }

    /* only A confirms the answer */
    if (!(pressed & A_BUTTON))
        return;

    m4a_song_start(SONG_CONFIRM);

    /* No: he is out of the game, and his lives are gone */
    if (declines)
    {
        gMb.game->lives[id] = 0;
        player->size = SIZE_OUT;
        gMb.game->playersOver |= gFigureMaskTable[id];

        player->overTimer = 0;
        player->state = PLAYER_OVER;
        player->out = 1;
        mb_player_load_palette(id);

        if (player->id == gMb.game->localPlayer)
            m4a_song_start(SONG_GAME_OVER);
    }
    else
    {
        /* yes: he comes back with three lives and no score */
        if (gMb.game->targetsLeft != 0)
        {
            mb_player_come_back(player);
        }
        else
        {
            player->state = PLAYER_FINISHED;
            player->missedEnd = true;
            gMb.game->timer = 100;
        }

        player->size = SIZE_SMALL;
        gMb.game->scores[id] = 0;
        gMb.game->redrawPanel = true;
        gMb.game->lives[id] = 3;
        gMb.game->scoreToLife[id] = EXTRA_LIFE_SCORE;
        gMb.game->credits--;

        /* the phase of the game depends on who is still out */
        if (gMb.game->playersOver == 0)
            gMb.phase = CLASSIC_PLAY;
        if (gMb.game->continueQueue[1] != 0)
            gMb.phase = CLASSIC_PLAY_ON;
        if (id == gMb.game->localPlayer)
            m4a_mplay_volume_control(&gMPlayMusic, MUSIC_TRACKS, MUSIC_VOLUME_FULL);
    }

    player->frameTimer = 0;
    player->hidden = false;

    /* the next one in the queue moves up */
    gMb.game->continueQueue[0] = gMb.game->continueQueue[1];
    gMb.game->continueQueue[1] = gMb.game->continueQueue[2];
    gMb.game->continueQueue[2] = gMb.game->continueQueue[3];
    gMb.game->continueQueue[3] = 0;

    /* no enemies and nobody waiting: the stage is cleared */
    if (gMb.game->targetsLeft == 0 && gMb.game->continueQueue[0] == 0)
        gMb.phase = CLASSIC_CLEARED;
}

/* ==========================================================================
 * Out of the game: watching the others
 * ========================================================================== */

/* PLAYER_OVER: he watches the others. When all of them are out, a new game begins or the title screen comes
 * back. */
void mb_player_state_over(struct MbPlayer *player)
{
    u16 pressed = gMb.pressedKeys;
    u16 timer = player->overTimer;
    u8 over;
    u8 i;

    /* no enemies and nobody waiting: the stage is cleared after a while */
    if (gMb.game->targetsLeft == 0 && gMb.game->continueQueue[0] == 0)
    {
        if (timer > 330)
        {
            gMb.game->timer = 150;
            gMb.phase = CLASSIC_CLEARED;
        }
        else
        {
            player->overTimer = timer + 1;
        }

        return;
    }

    /* how many players are out already */
    over = 0;

    for (i = 0; i <= gMb.game->playerMax; i++)
    {
        if (gMb.players[i]->state == PLAYER_OVER)
            over++;
    }

    /* others are still playing: he looks around */
    if (over != gMb.game->playerMax + 1)
    {
        mb_player_move_camera(player);
        return;
    }

    /* all are out: he waits for a while, then the choice comes */
    if (timer <= 330)
    {
        player->overTimer = timer + 1;
        return;
    }

    /* with more players, the keys of all of them count */
    if (gMb.game->playerMax != 0)
    {
        pressed = 0;
        for (i = 0; i <= gMb.game->playerMax; i++)
            pressed |= gMb.playerKeys[i][KEYS_PRESSED];
    }

    /* A or Start: with more players a new game starts, otherwise the game ends */
    if (pressed & (A_BUTTON | START_BUTTON))
    {
        m4a_song_start(SONG_CONFIRM);

        if (gMb.game->playerMax != 0)
        {
            gMb.bldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_LIGHTEN;
            gMb.phase = CLASSIC_NEXT_STAGE;
            gMb.game->sceneNumber = SCENE_BEFORE_FIRST;
            gMb.level = 0;
            gMb.game->playersOver = 0;
            gMb.game->credits = gMb.game->playerMax + 1;

            /* all scores, lives and wins start again */
            for (i = 0; i < PLAYER_COUNT; i++)
            {
                gMb.game->wins[i] = 0;
                gMb.game->scores[i] = 0;
                gMb.game->scoreToLife[i] = EXTRA_LIFE_SCORE;
                gMb.game->lives[i] = 3;
                gMb.game->continueQueue[i] = 0;
            }
        }
        else
        {
            mb_classic_leave();
        }
    }
}

/* ==========================================================================
 * Battle: who is left, and the winner
 * ========================================================================== */

/* Battle: how many players are not out yet */
u8 mb_count_players_left(void)
{
    u8 i;
    u8 out = 0;

    for (i = 0; i <= gMb.game->playerMax; i++)
    {
        u8 state = gMb.players[i]->state;

        if (state >= PLAYER_WATCH && state < PLAYER_NONE)
            out++;
    }

    return gMb.game->playerMax - --out;
}

/* PLAYER_SIGN_FALL */
void mb_player_state_sign_fall(struct MbPlayer *player)
{
    u16 timer = player->overTimer;
    s32 y = player->signY;
    s32 vy = player->vy;

    y += vy;

    vy += 0x14;
    if (vy < 0)
    {
        player->vy = vy;
        player->signY = y;
    }
    else if (timer < 50)
    {
        /* he waits 50 frames in the air, and the sign song plays when they are over */
        timer++;
        player->overTimer = timer;
        if (timer == 50)
            m4a_song_start(SONG_SIGN);
    }
    else
    {
        player->vy = vy;
        player->signY = y;

        /* when he is 176 pixels below the camera he is out and watches the others */
        if (y >= (player->cameraY << 8) + (176 << 8))
        {
            player->overTimer = 0;
            player->signY = (player->cameraY << 8) + (64 << 8);
            player->vy = 0;
            player->size = SIZE_OUT;
            player->state = PLAYER_WATCH;
        }
    }
}

/* PLAYER_WATCH: when only one player is left, he has won. */
void mb_player_state_watch(struct MbPlayer *player)
{
    u8 state = 0;
    struct MbPlayer *other = NULL;
    u8 left;

    /* the watching player is out of the fight */
    player->out = 1;

    left = mb_count_players_left();

    /* nobody is left: the battle ends without a winner */
    if (left == 0)
    {
        gMb.phase = BATTLE_END;
        gMb.game->timer = 0;
        gMb.game->winners = 0;
        gMb.game->frozen = true;
        m4a_song_stop(SONG_STAR);
        m4a_song_stop(gMb.game->song);
        return;
    }

    /* the camera of the watching player can still look around */
    mb_player_move_camera(player);

    /* one player is left: he is the winner once he is on the ground */
    if (left == 1)
    {
        u8 i;

        for (i = 0; i <= gMb.game->playerMax; i++)
        {
            other = gMb.players[i];
            state = other->state;
            if (state < PLAYER_WATCH || state >= PLAYER_NONE)
                break;
        }

        if ((!other->airMode || (gMbNoCartridge == true && other->standsOn)) && state <= PLAYER_CARRIED)
        {
            player->signFalls = 0;
            other->signFalls = 0;
            other->out = 0;
            other->signX = (other->cameraX << 8) + (64 << 8);
            other->signY = (other->cameraY << 8) + (64 << 8);

            /* the round ends; the winner shows his sign */
            mb_battle_end_round();
            other->state = PLAYER_WINNER;
            gMb.game->timer = 0;
            gMb.game->winners = gFigureMaskTable[other->id];
            m4a_song_stop(SONG_STAR);
            m4a_song_stop(gMb.game->song);
        }
    }
}

/* The states 22 to 25 do nothing. */
void mb_player_state_22(struct MbPlayer *player) {}

void mb_player_state_23(struct MbPlayer *player) {}

void mb_player_state_24(struct MbPlayer *player) {}

void mb_player_state_25(struct MbPlayer *player) {}
