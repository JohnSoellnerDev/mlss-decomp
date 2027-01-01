/* How the players of Mario Bros. move: speed, camera and gravity, and what they do to the actors they
 * touch */

#include "mario_bros/player_motion.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/burst.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/close_message.h"
#include "mario_bros/enemy.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/player_collision.h"
#include "mario_bros/player_setup.h"
#include "mario_bros/shell.h"
#include "mario_bros/song.h"

#define KICK_FRAMES  20
#define COMBO_FRAMES 52

/* ==========================================================================
 * Coins and kicks
 * ========================================================================== */

/* In a battle the coins of a player turn as soon as he has four of them. */
void mb_player_turn_coins(struct MbPlayer *player)
{
    u8 coins = player->coins;

    /* only in a battle, and only for a player who is in the field */
    if (gMbGameKind != GAME_CLASSIC && player->size != SIZE_OUT)
    {
        u16 *map;
        u8 i;

        /* below the last coin: the meter shows the coins, after a turn */
        if (coins < METER_COINS - 1)
        {
            if (player->coinsTurn)
            {
                map = gMeterTilemaps[player->id];
                player->coinTimer = 0;
                player->coinsTurn = false;
                player->coinFrame = 0;

                /* each cell of the meter is a coin or empty */
                for (i = 1; i <= METER_COINS; i++)
                {
                    if (i <= coins)
                        *map = METER_TILE_COIN;
                    else
                        *map = METER_TILE_EMPTY;

                    map++;
                }
            }
        }
        else
        {
            u8 timer;
            u8 frame;

            /* the CLOSE message appears when the meter starts to turn */
            if (!player->coinsTurn)
                mb_close_message_spawn(player);

            timer = player->coinTimer;
            frame = player->coinFrame;

            /* the coins turn: a new picture every six frames */
            timer++;
            if (timer > 5)
            {
                timer = 0;

                frame++;
                if (frame >= COIN_TURN_FRAMES)
                {
                    frame = 0;

                    /* the turn is complete: the coin sound plays */
                    m4a_song_start(SONG_COIN);
                }
            }

            player->coinTimer = timer;
            player->coinFrame = frame;
            map = gMeterTilemaps[player->id];
            player->coinsTurn = true;

            /* the first three cells show the turning coin */
            for (i = 0; i < METER_COINS - 1; i++)
            {
                *map = gCoinTurnTiles[frame][i];
                map++;
            }
        }
    }
}

/* The player kicks an actor off the field or takes a coin. Several enemies in a row give more and more
 * points. */
void mb_player_kick(struct MbPlayer *player, u8 index)
{
    u8 id = player->id;
    s32 x = player->x;
    s32 y = player->y + 0x800;
    struct MbActor *actor = gMb.actors[index];
    s32 middleX = x + (player->boxX << 8);
    s32 otherX = actor->x + (actor->boxX << 8);
    u8 toRight = false;
    u8 combo;
    u16 points;
    struct MbCoinWork *coin;

    /* the actor is kicked to the side it is on, away from the player */
    if (middleX < otherX)
        toRight = true;
    mb_enemy_kick(index, toRight);

    /* the last enemy is kicked: players who are finished or hit miss the end */
    if (gMbGameKind == GAME_CLASSIC && gMb.game->targetsLeft == 0)
    {
        u8 i;

        for (i = 0; i <= gMb.game->playerMax; i++)
        {
            struct MbPlayer *other = gMb.players[i];

            if (other->state == PLAYER_FINISHED ||
                (other->state >= PLAYER_HIT && other->state <= PLAYER_COME_BACK))
            {
                other->missedEnd = true;
            }
        }
    }

    if (toRight)
        x += 0x1000;
    else
        x -= 0x1200;

    coin = actor->work.coin;

    /* a coin is taken: it counts for the player, and nothing is kicked */
    if (actor->kind == ACTOR_COIN)
    {
        coin->player = id;
        coin->number = player->coins;
        return;
    }

    /* the player turns toward the kick */
    player->facesRight = toRight;
    if (!player->holds)
        player->kickTimer = KICK_FRAMES;

    combo = player->combo;

    /* the first kick, or too late for the combo: no combo */
    if (player->comboTimer == 0)
    {
        combo = 0;
        m4a_song_start(gKickSongs[0]);
    }
    else
    {
        /* another kick in time: one step more combo, at most four */
        combo++;
        if (combo > 3)
            combo = 4;
        m4a_song_start(gKickSongs[combo]);
    }

    /* the single player of the classic game also hears the throw */
    if (gMb.game->playerMax == 0 && gMbGameKind == GAME_CLASSIC)
        m4a_song_start(SONG_THROW);

    /* a kick restarts the combo time */
    player->comboTimer = COMBO_FRAMES;
    player->combo = combo;

    /* a turtle and a fireball react to the kick in their own way */
    if (actor->kind == ACTOR_KOOPA)
        actor->onBump(actor);
    if (actor->kind == ACTOR_FIREBALL)
        actor->onPow(actor);

    /* the points of the combo are shown and added to the score */
    points = gKickPoints[combo];
    mb_show_points(x, y, points, id);
    mb_add_score(id, points);
    m4a_song_start(SONG_KICK);
    y = player->y + (player->boxY << 8);
    middleX = player->x + (player->boxX << 8);

    /* the burst goes out in the direction he faces */
    if (player->facesRight)
        otherX = middleX + 0x1800;
    else
        otherX = middleX - 0x1800;

    mb_burst_spawn(middleX, y, otherX, y + 0x800);
}

/* ==========================================================================
 * Speed, camera and gravity
 * ========================================================================== */

/* One frame to the left or right. The camera follows when he is not in the middle of the screen; when he
 * leaves the field on one side, it travels to the other one, and he waits. */
void mb_player_move_x(struct MbPlayer *player)
{
    s32 cameraX = player->cameraX << 8;
    u8 turn = player->cameraTurn;
    s32 x = player->x;
    s16 screenX;
    s32 way;
    s32 toRight;

    /* the camera works in the same fractions as the player */
    cameraX |= player->x & 0xFF;
    screenX = (x - cameraX) >> 8;

    /* the camera either stays, or travels to the other side of the field */
    switch (turn)
    {
    case CAMERA_STAYS:
        /* a push moves him this frame; his speed is then zero */
        if (player->pushX == 0)
        {
            way = player->vx;
        }
        else
        {
            way = player->pushX;
            player->pushX = 0;
            player->vx = 0;
        }

        x += way;

        /* the side he moves to, or the side he faces when he does not move */
        if (way != 0)
            toRight = way > 0;
        else
            toRight = player->goesRight;

        if (toRight)
        {
            /* he is past the middle of the screen: the camera moves along */
            if (screenX > 104)
            {
                if (cameraX < CAMERA_X_MAX)
                {
                    cameraX += way;
                    if (cameraX > CAMERA_X_MAX)
                        cameraX = CAMERA_X_MAX;
                }

                /* past the right edge he reappears on the left, and the camera travels there */
                if (x > (FIELD_WIDTH - 8) << 8)
                {
                    x -= FIELD_WIDTH << 8;
                    turn = CAMERA_TO_LEFT;
                    if (!player->skids && player->vx < 0x100)
                        player->vx = 0x100;
                }
            }
        }
        else
        {
            if (screenX < 104)
            {
                if (cameraX > CAMERA_X_MIN)
                {
                    cameraX += way;
                    if (cameraX < CAMERA_X_MIN)
                        cameraX = CAMERA_X_MIN;
                }

                /* past the left edge he reappears on the right side */
                if (x < -8 << 8)
                {
                    x += FIELD_WIDTH << 8;
                    turn = CAMERA_TO_RIGHT;
                    if (!player->skids && player->vx > -0x100)
                        player->vx = -0x100;
                }
            }
        }

        break;

    case CAMERA_TO_RIGHT:
        /* the camera moves two pixels per frame, until its edge */
        cameraX += 0x200;
        if (cameraX > CAMERA_X_MAX)
        {
            cameraX = CAMERA_X_MAX;
            turn = CAMERA_STAYS;
        }

        break;

    case CAMERA_TO_LEFT:
        cameraX -= 0x200;
        if (cameraX < CAMERA_X_MIN)
        {
            cameraX = CAMERA_X_MIN;
            turn = CAMERA_STAYS;
        }

        break;
    }

    /* the new position and camera are saved */
    player->x = x;
    player->cameraX = cameraX >> 8;
    player->cameraTurn = turn;
}

/* One frame up or down, and the camera after him */
void mb_player_move_y(struct MbPlayer *player)
{
    s32 y = player->y;
    s32 vy = player->vy;
    u16 cameraY = player->cameraY;
    s16 screenY = 0;
    s16 cameraMax = CAMERA_Y_MAX;
    s16 wrapY = player->wrapY;

    /* a player who is stopped by the head does not rise until he falls */
    if (player->headStopped)
    {
        if (vy >= 0)
        {
            y += vy;
            player->headStopped = false;
        }
    }
    else
    {
        y += vy;
    }

    /* while the POW block shakes, the camera does not move */
    if (gMb.game->powShake)
    {
        player->y = y;
        return;
    }

    /* above the top of the field: the camera goes back to the top */
    if (y < 0)
    {
        player->y = y;
        player->cameraY = 0;
        return;
    }

    /* the field wraps around vertically: the camera moves around with him */
    if (wrapY != 0)
    {
        if (vy >= 0 && y > 0xD100)
        {
            cameraY += 6;

            wrapY += 6;
            if (wrapY >= 160)
            {
                cameraY = 0;
                wrapY = 0;
                y -= 0x10000;
            }
        }
        else
        {
            cameraY -= 6;

            wrapY -= 6;
            if (wrapY & 0x8000)
            {
                cameraY = cameraMax;
                wrapY = 0;
            }
        }
    }
    else
    {
        screenY = (y >> 8) - cameraY;

        /* he is near the top of the screen: the camera goes up with him */
        if (screenY < 48)
        {
            if (vy < 0)
            {
                cameraY -= 2;
                if (screenY < 16)
                    cameraY -= 2;
            }

            if (cameraY & 0x8000)
                cameraY = 0;

            player->look = LOOK_AHEAD;
        }

        /* falling fast, and low on the screen: the camera goes down */
        if (screenY > 64 && vy > 0x10)
        {
            cameraY += 4;
            if (screenY > 96)
                cameraY += 8;
            if (!(cameraY & 0x8000) && cameraY > cameraMax)
                cameraY = cameraMax;

            player->look = LOOK_AHEAD;
        }
    }

    player->y = y;
    player->wrapY = wrapY;

    /* a charged player: the camera moves on unless L is held in the air */
    if ((!(gMb.heldKeys & L_BUTTON) || player->standsOn) && player->charged)
    {
        cameraY = player->cameraY;

        if (screenY < 120)
        {
            cameraY -= 2;
        }
        else
        {
            if (screenY > 122)
                cameraY += 4;
            if (cameraY > cameraMax)
                cameraY = cameraMax;
        }
    }

    /* the camera is only stored when it is inside its range */
    if (cameraY > CAMERA_Y_MIN)
        player->cameraY = cameraY;
}

/* Gets faster while B or R is held, and slower again without it. */
void mb_player_run(struct MbPlayer *player)
{
    s32 vx = player->vx;
    u16 keys = gMb.heldKeys;

    /* a player who is moving and not helpless changes his speed */
    if (vx != 0 && !player->helpless)
    {
        u16 starTimer = player->starTimer;
        u8 facesRight = player->facesRight;

        /* B or R with a direction key: he runs, up to the run speed */
        if (((keys & B_BUTTON) || (keys & R_BUTTON)) && (keys & (DPAD_LEFT | DPAD_RIGHT)))
        {
            if (vx >= 0)
            {
                /* only in the direction he faces, and not while he kicks */
                if (!facesRight || player->kickTimer)
                    return;

                /* without a star: speed rises to the run speed, and comes down to it */
                if (starTimer == 0)
                {
                    if (vx < RUN_SPEED)
                    {
                        vx += 0x20;
                    }
                    else if (vx > RUN_SPEED)
                    {
                        vx -= 8;
                        if (vx < RUN_SPEED)
                            vx = RUN_SPEED;
                    }
                }
                else
                {
                    /* with a star: the speed goes up to the star's run speed */
                    if (vx < STAR_RUN_SPEED)
                        vx += 8;
                    else
                        vx = STAR_RUN_SPEED;
                }
            }
            else
            {
                if (facesRight || player->kickTimer)
                    return;

                if (starTimer == 0)
                {
                    if (vx > -RUN_SPEED)
                    {
                        vx -= 0x20;
                    }
                    else if (vx < -RUN_SPEED)
                    {
                        vx += 8;
                        if (vx > -RUN_SPEED)
                            vx = -RUN_SPEED;
                    }
                }
                else
                {
                    if (vx > -STAR_RUN_SPEED)
                        vx -= 8;
                    else
                        vx = -STAR_RUN_SPEED;
                }
            }
        }
        else
        {
            /* without B or R: the speed falls back to the walk speed */
            if (vx >= 0)
            {
                if (!facesRight)
                    return;
                if (vx > WALK_SPEED)
                    vx -= 0x20;
            }
            else
            {
                if (facesRight)
                    return;
                if (vx < -WALK_SPEED)
                    vx += 0x20;
            }
        }

        player->vx = vx;
    }
}

/* Gravity; while A is held, a jump goes higher. */
s32 mb_player_gravity(s32 vy, u16 keys)
{
    if (keys & A_BUTTON)
        vy += 0x28;
    else
        vy += 0x38;

    if (vy >= 0)
    {
        if (vy >= FALL_SPEED_MAX)
            vy = FALL_SPEED_MAX;
    }

    return vy;
}

/* The speed of a player who slides or brakes: little friction in the air and on ice */
s32 mb_player_friction(s32 vx, u8 size, u8 onIce, u8 airMode, struct MbActor *standsOn)
{
    s32 friction = 20;

    if (airMode && !standsOn)
        friction = 2;
    if (onIce)
        friction = 4;

    if (vx != 0)
    {
        if (vx < 0)
        {
            vx += friction;
            if (vx >= 0)
                vx = 0;
        }
        else
        {
            vx -= friction;
            if (vx <= 0)
                vx = 0;
        }
    }

    return vx;
}

/* ==========================================================================
 * Throwing and touching things
 * ========================================================================== */

/* With B the player throws what he carries. */
void mb_player_throw(struct MbPlayer *player, u16 keys)
{
    if (keys & B_BUTTON)
    {
        u8 holds = player->holds;
        struct MbPlayer *other = player->held.player;

        if (other)
        {
            mb_player_let_go(player);
            if (holds != HOLDS_ACTOR)
                other->holds = HOLDS_NOTHING;

            m4a_song_start(SONG_THROW_AWAY);
        }
    }
}

/* The player touches an icicle, which breaks, or a shell: a lying one is kicked or lifted, a sliding one
 * hurts him unless he jumps on it. */
void mb_player_touch_thing(struct MbPlayer *player, struct MbActor *actor)
{
    u16 starTimer = player->starTimer;
    u16 safeTimer = player->safeTimer;

    /* nothing is touched: no actor, or not a thing */
    if (!actor)
        return;
    if (!actor->isThing)
        return;
    if (actor->untouchable)
        return;

    /* a player who is safe touches nothing */
    if (!player->safe)
    {
        /* an icicle breaks at the touch */
        if (actor->kind == ACTOR_ICICLE)
        {
            actor->state = actor->kickedState;
        }
        else
        {
            s32 vx = actor->vx;
            s16 feet = (player->y >> 8) + (player->boxY + player->boxH);
            s16 top = (actor->y >> 8) + actor->boxY + 2;

            /* his feet are lower than the top of the actor: he touches it from the side */
            if (feet > top)
            {
                /* a sliding shell hurts him, unless he has a star */
                if (vx != 0)
                {
                    s16 x = (player->x >> 8) + player->boxX;
                    u8 w = player->boxW;
                    s16 actorX = (actor->x >> 8) + actor->boxX;

                    if (vx > 0)
                    {
                        if (x + w >= actorX && starTimer == 0 && safeTimer == 0)
                            mb_player_hit(player);
                    }
                    else
                    {
                        if (x - w <= actorX && starTimer == 0 && safeTimer == 0)
                            mb_player_hit(player);
                    }
                }
                else
                {
                    if (!player->holds)
                        player->kickTimer = KICK_FRAMES;

                    /* the lying shell is kicked in the direction he faces */
                    vx = -0x200;
                    if (player->facesRight)
                        vx = -vx;

                    actor->vx = vx;
                    actor->untouchable = true;
                    actor->state = actor->kickedState;
                    actor->timer = 0;
                    m4a_song_start(SONG_KNOCK);
                }
            }
            else if (vx != 0)
            {
                actor->vx = 0;
                player->airMode = AIR_JUMP;
                player->vy = -JUMP_SPEED;
                actor->priority = 2;
                m4a_song_start(SONG_STEP_ON);
            }
            else if (player->vy >= 0)
            {
                /* he lands on the lying shell, on its top */
                player->airMode = AIR_NONE;
                player->bumped = false;
                player->vy = 0x10;

                top -= 5;
                if (feet >= top)
                {
                    s16 depth = feet - top;

                    if (depth > 0)
                        player->y -= depth << 8;
                }

                /* B pressed on a lying shell: he lifts it */
                if (!player->holds && (gMb.heldKeys & B_BUTTON) && player->throwTimer == 0)
                {
                    player->state = PLAYER_LIFT_THING;
                    player->frameTimer = 0;
                    player->frame = 0;
                    player->priority = 2;
                    player->holds = HOLDS_ACTOR;

                    if (gMb.game->playerMax == 0 && gMbGameKind == GAME_CLASSIC)
                        m4a_song_start(SONG_LIFT_ALONE);
                    else
                        m4a_song_start(SONG_LIFT);

                    player->held.actor = actor;
                    actor->vy = -0x180;
                    actor->vx = 0;
                    actor->priority = 0;
                    actor->work.shell->player = player;
                    actor->state = SHELL_CARRIED;
                }
            }
        }
    }
}
