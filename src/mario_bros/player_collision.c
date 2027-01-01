/* What the players of Mario Bros. run into: the cells of the playing field, coins, the POW block and each
 * other */

#include "mario_bros/player_collision.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/bumped_floor.h"
#include "mario_bros/burst.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/classic.h"
#include "mario_bros/coin.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/player_motion.h"
#include "mario_bros/player_setup.h"
#include "mario_bros/pow_block.h"
#include "mario_bros/field_setup.h"
#include "mario_bros/song.h"

/* ==========================================================================
 * Letting go, coins and the POW block
 * ========================================================================== */

/* Throws what the player holds, or lets go of another player. */
void mb_player_let_go(struct MbPlayer *player)
{
    if (player->holds == HOLDS_ACTOR)
    {
        struct MbActor *egg = player->held.actor;
        struct MbActor *actor = egg;
        s32 vx = -0x240;

        if (egg->kind == ACTOR_EGG)
            egg->timer = 0;
        if (player->facesRight)
            vx = -vx;

        actor->vx = vx;
        actor->state++;
    }

    player->throwTimer = 32;
    player->priority = 1;
    player->holds = HOLDS_NOTHING;
    player->held.player = NULL;

    if (gMb.game->playerMax == 0 && gMbGameKind == GAME_CLASSIC)
        m4a_song_start(SONG_THROW);
}

/* The air mode of a player who does not stand on anything any more */
u8 mb_air_mode_without_floor(u8 airMode)
{
    if (airMode == AIR_HIGH_JUMP)
        return AIR_HIGH_JUMP;

    return AIR_JUMP;
}

/* The player takes the coin at a point of the field. Returns whether there is one. */
u8 mb_player_take_coin(struct MbPlayer *player, s16 x, s16 y, u8 cell)
{
    if (cell >= CELL_COIN && cell <= CELL_COIN + 7)
    {
        /* the cell says which part of the cell the coin is in: x and y move to its place */
        if (cell == CELL_COIN + 1 || cell == CELL_COIN + 3 || cell == CELL_COIN + 5 || cell == CELL_COIN + 7)
            x -= 8;
        if (cell == CELL_COIN + 2 || cell == CELL_COIN + 3 || cell == CELL_COIN + 6 || cell == CELL_COIN + 7)
            y -= 8;

        /* the coin is removed from the field */
        mb_cell_set_block(CELL_AIR, x, y);

        if (gMbGameKind == GAME_CLASSIC)
        {
            player->coins++;
            gMb.game->targetsLeft--;

            /* the last coin of a classic stage: the time is up and the song stops */
            if (gMb.game->targetsLeft == 0)
            {
                gMb.game->timer = 0;
                gMb.game->frozen = true;
                gMb.phase = CLASSIC_TIME_UP;
                m4a_song_stop(gMb.game->song);
            }
        }
        else if (player->coins < METER_COINS)
        {
            player->coins++;
            mb_player_show_coins(player);
        }

        mb_coin_spawn_taken(x << 8, y << 8, player);
        m4a_song_start(SONG_TAKE_COIN);
        return true;
    }

    return false;
}

/* A player who stands on the POW block lifts it with B. Returns the cell under his feet afterwards. */
u8 mb_player_lift_pow(struct MbPlayer *player, u8 cell, s16 x, s16 y)
{
    u16 index;

    if (cell < CELL_POW || cell > CELL_POW_HIT_TWICE + 3)
        return cell;

    /* not while he holds something, is in the air, or is throwing */
    if (player->holds)
        return cell;
    if (player->airMode)
        return cell;
    if (player->throwTimer)
        return cell;

    /* lifting needs the B button */
    if (!(gMb.pressedKeys & B_BUTTON))
        return cell;

    index = mb_pow_lift(player, x, y, cell);
    if (index == NO_ACTOR_U16)
        return cell;

    player->state = PLAYER_LIFT_THING;
    player->frameTimer = 0;
    player->frame = 0;
    player->priority = 2;
    player->holds = HOLDS_ACTOR;

    /* alone in a classic stage, its own lift song plays */
    if (gMb.game->playerMax == 0 && gMbGameKind == GAME_CLASSIC)
        m4a_song_start(SONG_LIFT_ALONE);
    else
        m4a_song_start(SONG_LIFT);

    player->held.actor = gMb.actors[index];
    return CELL_AIR;
}

/* ==========================================================================
 * Floor, ceiling and walls
 * ========================================================================== */

/* The cell under his feet: he lands, falls or is thrown up by a floor that somebody hits from below. */
void mb_player_check_floor(struct MbPlayer *player)
{
    s16 x = player->x >> 8;
    s32 y = player->y;
    u8 cell;

    /* ice is set again below, only for an ice cell */
    player->onIce = false;
    x += player->boxX;
    y += (player->boxY + player->boxH) << 8;
    cell = gMb.game->tileKindAt(x, y >> 8);
    if (mb_player_take_coin(player, x, y >> 8, cell) == true)
        return;

    /* rising: a thin floor is passed through from below */
    if (player->airMode != AIR_NONE && player->vy < 0)
    {
        if (cell >= CELL_THIN && cell <= CELL_THIN + 3)
            player->passesUp = true;

        player->skids = false;
        return;
    }

    cell = mb_player_lift_pow(player, cell, x, y >> 8);

    /* a floor that somebody hits from below throws him up */
    if (cell >= CELL_BUMP_LEFT && cell <= CELL_BUMP_RIGHT + 1)
    {
        player->vy = -JUMP_SPEED;
        player->airMode = mb_air_mode_without_floor(player->airMode);

        /* a player who carries someone lets go of him */
        if (player->holds)
        {
            /* Also for a thing: then this clears two bits behind its record. */
            player->held.player->holds = HOLDS_NOTHING;
            mb_player_let_go(player);
        }
        else if (player->starTimer == 0)
        {
            mb_player_squash(player);
        }

        return;
    }

    /* leaving the thin floor: passing it from below is over */
    if (cell < CELL_THIN || cell > CELL_THIN + 3)
        player->passesUp = false;

    /* air and background cells are no floor: he is in the air */
    if (cell >= CELL_BACKGROUND && cell <= CELL_BACKGROUND_LAST)
    {
        player->airMode = mb_air_mode_without_floor(player->airMode);
    }
    else if (cell == CELL_AIR)
    {
        player->airMode = mb_air_mode_without_floor(player->airMode);
    }
    else if (player->passesUp)
    {
        player->airMode = mb_air_mode_without_floor(player->airMode);
    }
    else if (!((cell >= CELL_POW + 2 && cell <= CELL_POW + 3) || cell == CELL_POW_HIT_ONCE + 2 ||
               cell == CELL_POW_HIT_ONCE + 3 || cell == CELL_POW_HIT_TWICE + 2 ||
               cell == CELL_POW_HIT_TWICE + 3))
    {
        u8 (*tileKindAt)(s16 x, s16 y);
        u8 floor;

        if (cell >= CELL_POW_HIT_ONCE && cell <= CELL_POW_HIT_ONCE + 1)
        {
            if ((y & 0x700) < 0x200)
                return;

            y -= 0x200;
        }

        if (cell >= CELL_POW_HIT_TWICE && cell <= CELL_POW_HIT_TWICE + 1)
        {
            if ((y & 0x700) < 0x400)
                return;

            y -= 0x400;
        }

        /* a player who skids slows down on the POW block */
        if (cell >= CELL_POW && cell <= CELL_POW_HIT_TWICE + 3 && player->skids)
        {
            s32 vx = player->vx;

            if (vx > 0x7F || vx < -0x7F)
            {
                vx >>= 1;
                player->vx = vx;
            }
        }

        /* the ice: he keeps sliding */
        if (cell >= CELL_ICE && cell <= CELL_ICE + 1)
            player->onIce = true;

        player->airMode = AIR_NONE;

        /* a small downward speed keeps him on the floor, except while the POW block shakes */
        if (gMb.game->powShake == 0)
            player->vy = 0x10;

        player->bumped = false;
        floor = cell;

        tileKindAt = gMb.game->tileKindAt;

        /* he is moved up until he is out of the floor cell */
        do
        {
            player->y -= 16;
            y -= 16;
            cell = tileKindAt(x, y >> 8);
        } while (cell == floor);

        /* standing on the floor ends the helpless state */
        player->helpless = false;
    }
}

/* The cell over his head: he stops there, and a floor is pushed up. */
void mb_player_check_ceiling(struct MbPlayer *player)
{
    s16 boxY = player->boxY;
    s16 boxH = player->boxH;
    s16 x = (player->x >> 8) + player->boxX;
    s16 y = (player->y >> 8) + boxY - boxH;
    u8 cell = gMb.game->tileKindAt(x, y);
    s32 vy;

    /* air, thin cells and background do not stop the head */
    if (cell == CELL_AIR || (cell >= CELL_THIN && cell <= CELL_THIN + 3) ||
        (cell >= CELL_BACKGROUND && cell <= CELL_BACKGROUND_LAST))
        return;
    if (cell >= CELL_POW_HIT_ONCE + 2 && cell <= CELL_POW_HIT_ONCE + 3 && (y & 7) > 5)
        return;
    if (cell >= CELL_POW_HIT_TWICE + 2 && cell <= CELL_POW_HIT_TWICE + 3 && (y & 7) > 2)
        return;
    if (mb_player_take_coin(player, x, y, cell) == true)
        return;

    /* when he holds nothing, the floor is bumped and a POW hit is done */
    if (!player->holds)
    {
        if (gMbGameKind == GAME_BATTLE)
            mb_floor_bump(cell, player);
        else if (player->size != SIZE_OUT)
            mb_floor_bump(cell, player);

        mb_pow_hit(player, x, y, cell);
    }

    vy = player->vy;

    /* a solid floor over his head stops him; a high jump is cut short */
    if (cell >= CELL_FLOOR && cell <= CELL_BUMP_RIGHT + 1)
    {
        player->headInside = true;
        player->headStopped = true;
        if (player->airMode == AIR_HIGH_JUMP && vy < -0x180)
            vy = -0x180;
    }
    else if (vy < 0)
    {
        vy = 0;
    }

    player->vy = vy;
}

/* His head is in a floor: he is pushed down until it is out. */
void mb_player_leave_ceiling(struct MbPlayer *player)
{
    s16 boxY = player->boxY;
    s16 boxH = player->boxH;
    s16 x = (player->x >> 8) + player->boxX;
    s16 y = (player->y >> 8) + boxY - boxH;
    u8 airMode = player->airMode;
    u8 cell;
    u8 floor;

    if (airMode == AIR_JUMP)
        y += 4;

    /* the cell at his head: air or background means the head is out */
    cell = gMb.game->tileKindAt(x, y);
    if (cell == CELL_AIR || (cell >= CELL_THIN && cell <= CELL_THIN + 3) ||
        (cell >= CELL_BACKGROUND && cell <= CELL_BACKGROUND_LAST))
    {
        player->headInside = false;
        return;
    }

    /* a coin in the head is taken first */
    if (mb_player_take_coin(player, x, y, cell) == true)
        return;

    /* he is pushed down, one pixel at a time, while the cell stays the same floor */
    floor = cell;

    do
    {
        player->y += 0x100;
        y++;
        cell = mb_cell_get(x, y);
    } while (cell == floor);
}

/* A wall at this point pushes him back by `push`. y is in pixels, so the tests for the upper half of the
 * damaged POW block, made for 24.8, never see a wall there. */
void mb_player_check_wall_at(struct MbPlayer *player, s16 x, s16 y, s32 push)
{
    u8 cell = gMb.game->tileKindAt(x, y);

    if (cell == CELL_AIR || (cell >= CELL_THIN && cell <= CELL_THIN + 3) ||
        (cell >= CELL_BACKGROUND && cell <= CELL_BACKGROUND_LAST))
        return;
    if (cell >= CELL_POW_HIT_ONCE && cell <= CELL_POW_HIT_ONCE + 1 && (y & 0x700) < 0x200)
        return;
    if (cell >= CELL_POW_HIT_ONCE + 2 && cell <= CELL_POW_HIT_ONCE + 3 && (y & 7) > 5)
        return;

    if (cell >= CELL_POW_HIT_TWICE && cell <= CELL_POW_HIT_TWICE + 1 && (y & 0x700) < 0x400)
        return;
    if (cell >= CELL_POW_HIT_TWICE + 2 && cell <= CELL_POW_HIT_TWICE + 3 && (y & 7) > 2)
        return;
    if (mb_player_take_coin(player, x, y, cell) == true)
        return;

    player->pushX = push;
}

/* The walls on the side to which he moves, at two heights */
void mb_player_check_walls(struct MbPlayer *player)
{
    s16 x = (player->x >> 8) + player->boxX;

    if (!player->helpless && player->pushX == 0 && player->vx != 0)
    {
        u8 boxH;
        s16 y;
        s32 push;

        if (player->vx > 0)
        {
            x += player->boxW;
            push = -0x100;
        }
        else
        {
            x -= player->boxW;
            push = 0x100;
        }

        boxH = player->boxH;
        y = (player->y >> 8) + player->boxY - boxH / 2;
        mb_player_check_wall_at(player, x, y, push);
        if (player->pushX == 0)
            mb_player_check_wall_at(player, x, y + player->boxH, push);
    }
}

void mb_player_check_field(struct MbPlayer *player)
{
    if (player->headInside)
        mb_player_leave_ceiling(player);
    else
        mb_player_check_ceiling(player);

    mb_player_check_floor(player);
    if (player->wrapY == 0 && !player->headInside)
        mb_player_check_walls(player);
}

/* While he brakes: a sound and a cloud of dust every four frames */
void mb_player_skid_step(struct MbPlayer *player)
{
    u8 frames;

    if (player->skids && player->airMode == AIR_NONE)
    {
        frames = player->skidFrames;
        frames++;
        if (frames > 3)
        {
            m4a_song_start(SONG_SKID);
            frames = 0;

            if (player->cameraTurn == CAMERA_STAYS)
            {
                s32 x = player->x - 0x600;

                if (!player->goesRight)
                    x = player->x + 0xE00;
                mb_effect_spawn(EFFECT_DUST, x, player->y + 0x1A00);
            }
        }
    }
    else
    {
        frames = 0;
    }

    player->skidFrames = frames;
}

/* ==========================================================================
 * Players against each other
 * ========================================================================== */

/* How far a touch box reaches into another one from above, -1 if it does not. Only its lower half counts. */
s32 mb_overlap_from_above(s32 dx, s32 dy, s32 reachX, s32 reachY)
{
    if (dy >= 0 && dy <= reachY && dy >= reachY >> 1)
    {
        if (dx < 0)
            dx = ~dx + 1;
        if (dx <= reachX)
            return reachY - dy;
    }

    return -1;
}

/* How far a touch box reaches into another one from the side, 0 if it does not */
s32 mb_overlap_from_side(s32 dx, s32 dy, s32 reachX, s32 reachY)
{
    if (dx >= 0 && dx <= reachX)
    {
        if (dy < 0)
            dy = ~dy + 1;
        if (dy <= reachY)
            return reachX - dx;
    }

    return 0;
}

/* The speed with which a player is pushed away: a small one flies further when a big one runs into him. */
s32 mb_push_speed(s32 speed, u8 size, u8 otherSize)
{
    if (size > SIZE_SMALL)
        return speed;

    if (otherSize > SIZE_SMALL)
    {
        speed *= 0x160;
        speed >>= 8;
        if (speed > 0x2C0)
            speed = 0x2C0;
        if (speed < -0x2C0)
            speed = -0x2C0;
    }

    return speed;
}

/* Another player has run into him with this speed. Returns whether he can be pushed. */
u8 mb_player_push(struct MbPlayer *player, s32 speed, u8 otherSize)
{
    if (player->pushes || player->helpless)
        return false;

    /* on a platform he shows the push picture for 64 steps */
    if (player->state == PLAYER_ON_PLATFORM)
    {
        player->frameTimer = 64;
        player->frame = 3;
    }

    /* a squashed player jumps up */
    if (player->squashTimer)
    {
        player->vy = -0x380;
        player->airMode = AIR_JUMP;
    }
    else if (player->vx == 0)
    {
        player->skids = true;

        if (speed >= 0)
        {
            player->facesRight = true;
            player->goesRight = true;
        }
        else
        {
            player->facesRight = false;
            player->goesRight = false;
        }
    }

    if (player->vx == 0)
    {
        /* the speed is turned round, then changed by the sizes of both players */
        speed = -speed;
        speed = mb_push_speed(speed, player->size, otherSize);
        player->vx = speed;
    }

    return true;
}

/* A player lifts the one on whom he stands, or jumps off him if that one is held or holds somebody. */
void mb_player_lift_player(struct MbPlayer *player, struct MbPlayer *other)
{
    if (player->throwTimer || player->holds)
        return;

    /* the other one holds somebody: this one jumps off him instead */
    if (other->holds)
    {
        player->airMode = AIR_JUMP;
        player->vy = -0x100;
        player->charged = false;
        mb_burst_spawn(player->x + (player->boxX << 8), player->y + (player->boxY << 8),
                       other->x + (other->boxX << 8), other->y + (other->boxY << 8));
        m4a_song_start(SONG_STEP_ON);
    }
    else if (player->state <= PLAYER_CARRIED)
    {
        /* only a player who stands free can be lifted */
        player->state = PLAYER_LIFT_PLAYER;
        player->frameTimer = 0;
        player->frame = 0;
        player->priority = 2;
        player->holds = HOLDS_PLAYER;

        if (gMb.game->playerMax == 0 && gMbGameKind == GAME_CLASSIC)
            m4a_song_start(SONG_LIFT_ALONE);
        else
            m4a_song_start(SONG_LIFT);

        if (player->held.player)
            player->held.player->holds = HOLDS_NOTHING;

        player->held.player = other;
        other->state = PLAYER_CARRIED;
        mb_player_set_posture(other, POSTURE_STAND);
        other->holds = HOLDS_PLAYER;
        other->held.player = player;

        /* the lifted player is reset: squash, look and charge */
        other->squashTimer = 0;
        other->look = LOOK_AHEAD;
        other->charged = false;
        other->chargeTimer = 0;
        other->flashFrame = 0;
        mb_player_load_palette(other->id);
    }
}

/* One of two players was thrown and hits the other: that one is squashed, and he jumps off him if he was
 * above. */
void mb_players_squash_by_throw(struct MbPlayer *player, struct MbPlayer *other, s32 y, s32 otherY)
{
    /* a helpless other squashes this one, unless this one is still throwing */
    if (other->helpless)
    {
        if (player->throwTimer)
            return;

        /* this one is higher: it is squashed, and the other is kicked for 20 steps */
        if (y <= otherY)
        {
            mb_player_squash(player);
            other->kickTimer = 20;
        }
        else
        {
            mb_player_squash(player);
            other->airMode = AIR_JUMP;
            other->vy = -RUN_JUMP_SPEED;
            other->helpless = false;
            other->charged = false;
        }
    }

    /* the same the other way round, unless the other is still throwing */
    if (player->helpless && !other->throwTimer)
    {
        if (y <= otherY)
        {
            mb_player_squash(other);
            player->kickTimer = 20;
        }
        else
        {
            mb_player_squash(other);
            player->airMode = AIR_JUMP;
            player->vy = -RUN_JUMP_SPEED;
            player->helpless = false;
            player->charged = false;
        }
    }
}

/* A player against another one: he lands on him, or both push each other away. The field is closed to a ring,
 * so the sides are also tested one width of the field further. */
void mb_players_touch(struct MbPlayer *player, struct MbPlayer *other)
{
    u8 size = player->size;
    s32 x = player->x;
    s32 y = player->y;
    s32 vx = player->vx;
    s32 tmp = player->vy; /* later the other one's x, one width of the field further */
    s32 middleX = x + (player->boxX << 8);
    s32 middleY = y + (player->boxY << 8);
    s32 otherX = other->x + (other->boxX << 8);
    s32 otherY = other->y + (other->boxY << 8);
    s32 reachX = (player->boxW + other->boxW) << 8;
    s32 reachY = (player->boxH + other->boxH) << 8;
    s32 depth;

    /* the player comes down on the other one from above */
    depth = mb_overlap_from_above(middleX - otherX, otherY - middleY, reachX, reachY);
    if (depth >= 0)
    {
        /* a star: the one who does not have it is hit */
        if (player->starTimer || other->starTimer)
        {
            if (other->starTimer)
            {
                mb_player_hit(player);
                return;
            }

            mb_player_hit(other);
        }
        else
        {
            /* a player who is not rising lands on the other one */
            if (tmp >= 0)
            {
                player->airMode = AIR_NONE;
                player->bumped = false;
                player->vy = 0x10;
                y -= depth;

                /* a helpless player does not squash anybody */
                if (!player->helpless && other->state <= PLAYER_CARRIED)
                {
                    struct MbActor *standsOn = other->standsOn;

                    /* the other one is in the air: his rise stops, he is not squashed */
                    if (other->airMode != AIR_NONE && !standsOn)
                    {
                        if (other->vy < 0)
                            other->vy = 0;
                    }
                    else if ((gMb.heldKeys & B_BUTTON) && !player->holds)
                    {
                        mb_player_lift_player(player, other);
                    }
                    else
                    {
                        /* a jump on the other one: he is squashed, and the player bounces up */
                        mb_player_squash(other);
                        player->airMode = AIR_JUMP;
                        player->vy = -0x100;
                        player->charged = false;

                        /* the bounce pushes the player a bit away from the other one's side */
                        if (middleX - otherX < 0)
                            vx -= 0x20;
                        else
                            vx += 0x20;

                        /* a burst at the squash, and the step sound */
                        mb_burst_spawn(middleX, middleY, otherX, otherY);
                        m4a_song_start(SONG_STEP_ON);
                    }
                }
            }

            /* the squash from a throw is checked as well */
            mb_players_squash_by_throw(player, other, middleY, otherY);
        }
    }

    middleY = y + (player->boxY << 8);

    /* a helpless other one is checked again, from above */
    if (other->helpless)
    {
        depth = mb_overlap_from_above(middleX - otherX, middleY - otherY, reachX, reachY);
        if (depth >= 0)
        {
            if (player->starTimer || other->starTimer)
            {
                if (other->starTimer)
                {
                    mb_player_hit(player);
                    return;
                }

                mb_player_hit(other);
            }
            else
            {
                /* the other one is squashed and moved out of the overlap */
                mb_players_squash_by_throw(player, other, middleY, otherY);
                other->y -= depth;
                otherY = other->y + (other->boxY << 8);
            }
        }
    }

    /* side by side: the players push each other apart */
    depth = mb_overlap_from_side(middleX - otherX, middleY - otherY, reachX, reachY - 4);
    if (depth)
    {
        if (player->starTimer || other->starTimer)
        {
            if (other->starTimer)
            {
                mb_player_hit(player);
                return;
            }

            mb_player_hit(other);
        }
        else
        {
            /* the player moves back out of the overlap */
            x += depth;

            if (vx > -(0x200))
                vx = (0x200);
            else
                vx = -vx;

            /* the push speed depends on the sizes of both players */
            vx = mb_push_speed(vx, size, other->size);
            if (mb_player_push(other, vx, size) == true)
                mb_burst_spawn(middleX, middleY, otherX, otherY);

            /* a bump: the sound plays */
            m4a_song_start(SONG_RUN_INTO);
            if (other->pushes)
                player->pushesBack = true;

            player->skids = false;
            mb_players_squash_by_throw(player, other, middleY, otherY);
        }
    }

    /* the other one again, one field width further: the field is a ring */
    tmp = otherX + (BATTLE_FIELD_WIDTH << 8);
    depth = mb_overlap_from_side(middleX - tmp, middleY - otherY, reachX, reachY - 4);
    if (depth)
    {
        if (player->starTimer || other->starTimer)
        {
            if (other->starTimer)
            {
                mb_player_hit(player);
                return;
            }

            mb_player_hit(other);
        }
        else
        {
            x += depth;

            if (vx > -(0x200))
                vx = (0x200);
            else
                vx = -vx;

            vx = mb_push_speed(vx, size, other->size);
            if (mb_player_push(other, vx, size) == true)
                mb_burst_spawn(middleX, middleY, otherX, otherY);

            m4a_song_start(SONG_RUN_INTO);
            if (other->pushes)
                player->pushesBack = true;

            player->skids = false;
            mb_players_squash_by_throw(player, other, middleY, otherY);
        }
    }

    /* the other one is to the right of him: he is pushed to the left */
    depth = mb_overlap_from_side(otherX - middleX, middleY - otherY, reachX, reachY - 4);
    if (depth)
    {
        if (player->starTimer || other->starTimer)
        {
            if (other->starTimer)
            {
                mb_player_hit(player);
                return;
            }

            mb_player_hit(other);
        }
        else
        {
            x -= depth;

            if (vx < -(-0x200))
                vx = (-0x200);
            else
                vx = -vx;

            vx = mb_push_speed(vx, size, other->size);
            if (mb_player_push(other, vx, size) == true)
                mb_burst_spawn(middleX, middleY, otherX, otherY);

            m4a_song_start(SONG_RUN_INTO);
            if (other->pushes)
                player->pushesBack = true;

            player->skids = false;
            mb_players_squash_by_throw(player, other, middleY, otherY);
        }
    }

    /* the ring copy of the other one, on the right: he is pushed to the left */
    depth = mb_overlap_from_side(tmp - middleX, middleY - otherY, reachX, reachY - 4);
    if (depth)
    {
        if (player->starTimer || other->starTimer)
        {
            if (other->starTimer)
            {
                mb_player_hit(player);
                return;
            }

            mb_player_hit(other);
        }
        else
        {
            x -= depth;

            if (vx < -(-0x200))
                vx = (-0x200);
            else
                vx = -vx;

            vx = mb_push_speed(vx, size, other->size);
            if (mb_player_push(other, vx, size) == true)
                mb_burst_spawn(middleX, middleY, otherX, otherY);

            m4a_song_start(SONG_RUN_INTO);
            if (other->pushes)
                player->pushesBack = true;

            player->skids = false;
            mb_players_squash_by_throw(player, other, middleY, otherY);
        }
    }

    /* the new speed and position are saved */
    player->vx = vx;
    player->x = x;
    player->y = y;
}

/* The player against all others */
void mb_player_check_players(struct MbPlayer *player)
{
    if (!player->safe && player->size != SIZE_OUT)
    {
        u8 id = player->id;
        u8 i;

        for (i = 0; i < PLAYER_COUNT; i++)
        {
            if (id != i)
            {
                struct MbPlayer *other = gMb.players[i];

                if (!other->untouchable && other->size != SIZE_OUT && other->state <= PLAYER_LIFT_THING &&
                    !other->safe)
                {
                    mb_players_touch(player, other);
                    if (player->state > PLAYER_CARRIED)
                        break;
                }
            }
        }
    }
}

/* ==========================================================================
 * The end of a round
 * ========================================================================== */

/* The end of a round of the battle: somebody has five coins or is the last one. */
void mb_battle_end_round(void)
{
    /* only a battle has rounds; a classic game has no winner here */
    if (gMbGameKind != GAME_CLASSIC)
    {
        u8 i;

        for (i = 0; i < PLAYER_COUNT; i++)
        {
            struct MbPlayer *player = gMb.players[i];

            if (player->state != PLAYER_NONE)
            {
                /* a player with all his coins wins the round */
                if (player->coins >= METER_COINS)
                    gMb.game->winners = gFigureMaskTable[i];

                /* every player still in the round is a winner now, and cannot be touched */
                player->untouchable = true;
                player->state = PLAYER_WINNER;

                if (player->holds == HOLDS_ACTOR)
                {
                    mb_actor_remove(player->held.actor);
                    player->holds = HOLDS_NOTHING;
                }

                if (player->airMode == AIR_HIGH_JUMP)
                {
                    player->airMode = AIR_JUMP;
                    player->pose = POSE_JUMP;
                }
            }
        }

        gMb.game->frozen = true;
    }
}

/* Shows the coins of a player at the upper edge of the screen. With the fifth one he wins the round: returns
 * true. */
u8 mb_player_show_coins(struct MbPlayer *player)
{
    u8 coins = player->coins;
    u16 *map = gMeterTilemaps[player->id];

    /* never more than the meter holds */
    if (coins > METER_COINS)
    {
        player->coins = METER_COINS;
        coins = METER_COINS;
    }

    if (gMbGameKind != GAME_CLASSIC)
    {
        u8 i;

        /* one meter cell for each coin: a coin, or an empty one */
        for (i = 1; i <= METER_COINS; i++)
        {
            if (i <= coins)
                *map = METER_TILE_COIN;
            else
                *map = METER_TILE_EMPTY;

            map++;
        }

        /* the full meter: this player has won the round */
        if (coins >= METER_COINS)
        {
            player->holds = HOLDS_NOTHING;
            player->held.player = NULL;
            player->priority = 1;
            player->overTimer = 0;
            player->frame = 0;
            player->frameTimer = 0;
            mb_battle_end_round();
            return true;
        }
    }

    return false;
}
