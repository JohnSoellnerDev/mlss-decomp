/* What the enemies have in common: the way out of the upper pipes and into the lower ones, meeting each
 * other, the POW block, a player who is caught and the kick that throws an enemy off the field */

#include "mario_bros/enemy.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/classic.h"
#include "mario_bros/freezie.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/pipe.h"
#include "mario_bros/player.h"
#include "mario_bros/song.h"
#include "mario_bros/sprite_list.h"

/* ==========================================================================
 * Pipes, the edges of the field and points
 * ========================================================================== */

/* where an actor waits in the left or right pipe */
const s32 gPipeStartX[2] = {
#include "data/mario_bros/enemy/gPipeStartX.inc"
};

/* a coin and a Freezie */
const s32 gPipeStartXWide[2] = {
#include "data/mario_bros/enemy/gPipeStartXWide.inc"
};

/* Battle: an enemy that has left the field comes out of a pipe again after a while. */
void mb_enemy_gone(struct MbActor *actor)
{
    u16 timer = actor->timer;

    timer--;
    actor->timer = timer;
    if (timer == 0)
        mb_reset_actor(actor);
}

/* Puts it into the upper pipe on the side from which it goes. */
void mb_enemy_set_spawn_pos(struct MbActor *actor)
{
    u16 kind = actor->kind;

    actor->y = 300 << 8;

    if (kind == ACTOR_COIN || kind == ACTOR_FREEZIE)
        actor->x = gPipeStartXWide[actor->goesRight];
    else
        actor->x = gPipeStartX[actor->goesRight];
}

/* Waits until the pipe is free. */
void mb_enemy_wait_pipe(struct MbActor *actor)
{
    if (mb_pipe_open_upper(actor))
        actor->state++;
}

/* Moves it through the upper pipe, 1 when it is outside. */
bool mb_enemy_leave_pipe(struct MbActor *actor)
{
    s32 x = actor->x;
    u16 kind = actor->kind;

    if (actor->goesRight)
        x += 91;
    else
        x -= 91;

    actor->x = x;

    if (kind == ACTOR_COIN || kind == ACTOR_FREEZIE)
    {
        if (x > 58 << 8 && x < 198 << 8)
            return true;
    }
    else
    {
        if (x > 64 << 8 && x < 192 << 8)
            return true;
    }

    return false;
}

/* The field is a ring: x + vx, on the other side when it leaves the field. */
s32 mb_wrap_x(s32 x, s32 vx)
{
    x += vx;
    if (x < -(FIELD_MARGIN << 8))
        x += FIELD_WIDTH << 8;
    if (x >= (FIELD_WIDTH - FIELD_MARGIN) << 8)
        x -= FIELD_WIDTH << 8;
    return x;
}

/* Points for the player who has hit the floor below it */
void mb_enemy_give_points(struct MbActor *actor, u8 points)
{
    u8 player =
        mb_bumped_floor_player((actor->x >> 8) + actor->boxX, (actor->y >> 8) + actor->boxY + actor->boxH);

    if (player != NO_PLAYER)
        mb_add_score(player, points);
}

/* Lets a number rise from a place of the field: enum MbPoints. A battle has no points. */
void mb_show_points(s32 x, s32 y, u16 points, u8 player)
{
    u16 index;

    if (gMbGameKind == GAME_BATTLE)
        return;

    if (points != POINTS_1UP)
    {
        index = mb_effect_spawn(EFFECT_POINTS, x, y);
        if (index != NO_EFFECT)
            gMb.effects[index]->tile = points;
    }
    else
    {
        index = mb_effect_spawn(EFFECT_POINTS, x, y - (16 << 8));
        if (index != NO_EFFECT)
            gMb.effects[index]->tile = points;

        m4a_song_start(SONG_COMBO_LIFE);
        index = mb_effect_spawn(EFFECT_POINTS, x, y);
        if (index != NO_EFFECT)
            gMb.effects[index]->tile = POINTS_3200;
    }
}

/* It has fallen into the water. */
void mb_enemy_splash(struct MbActor *actor)
{
    u16 index = mb_effect_spawn(EFFECT_SPLASH, actor->x, 0);

    if (index != NO_EFFECT)
        gMb.effects[index]->fromRight = actor->fromRight;
}

/* ==========================================================================
 * Other actors in the way
 * ========================================================================== */

/* The first other actor in the way of this one (index in gMb.actors), NO_ACTOR if there is none. When both
 * stand at the same place this one is pushed back a little. The game runs a copy of it in RAM
 * (MbGame.findOverlap). */
u8 mb_enemy_find_overlap(struct MbActor *actor)
{
    u8 index = actor->index;
    u8 goesRight = actor->goesRight;
    s32 x = actor->x + (actor->boxX << 8);
    s32 y = (actor->y >> 8) + actor->boxY;
    u8 w = actor->boxW;
    u8 h = actor->boxH;
    u8 i;

    /* the other actors are checked one by one */
    for (i = 0; i < ACTOR_COUNT; i++)
    {
        if (i != index)
        {
            struct MbActor *other = gMb.actors[i];
            u32 kind = other->kind;

            /* fireballs, icicles and flames are not in the way */
            if (!other->untouchable && kind != ACTOR_FIREBALL && kind != ACTOR_ICICLE && kind != ACTOR_FLAME)
            {
                s32 reachY = h + other->boxH;
                s32 distance = (other->y >> 8) + other->boxY - y;

                if (distance < 0)
                    distance = -distance;

                /* at the same height: now the distance along the floor counts */
                if (distance <= reachY)
                {
                    s32 reachX = w + other->boxW;
                    s32 otherX = other->x + (other->boxX << 8);

                    /* a shell counts the distance both ways */
                    if (actor->kind == ACTOR_SHELL && kind != ACTOR_SHELL)
                    {
                        distance = x - otherX;
                        if (distance < 0)
                            distance = -distance;
                    }
                    else
                    {
                        /* the other must be ahead of it: to the right, or to the left when it walks left */
                        distance = otherX - x;
                        if (!goesRight)
                            distance = x - otherX;
                    }

                    /* in front of it and close: it is in the way */
                    if (distance > 0)
                    {
                        if (distance >> 8 <= reachX)
                            return i;
                    }
                    else if (distance == 0)
                    {
                        /* at the same place this one is pushed back by 3 */
                        if (!goesRight)
                            actor->x += 3;
                        else
                            actor->x -= 3;

                        return i;
                    }

                    /* across the ring: the other one is moved a whole turn of the field, and checked again */
                    if (x <= otherX)
                        x += FIELD_WIDTH << 8;
                    else
                        otherX += FIELD_WIDTH << 8;

                    distance = otherX - x;
                    if (!goesRight)
                        distance = x - otherX;

                    if (distance > 0)
                    {
                        if (distance >> 8 <= reachX)
                            return i;
                    }
                    else if (distance == 0)
                    {
                        if (!goesRight)
                            actor->x += 3;
                        else
                            actor->x -= 3;

                        return i;
                    }
                }
            }
        }
    }

    return NO_ACTOR;
}

/* ==========================================================================
 * The POW block and catching a player
 * ========================================================================== */

/* The player has hit the POW block: what stands on a floor is shaken. */
void mb_actor_pow(struct MbActor *actor, u8 player)
{
    u8 shaken = 0;

    if (gMb.game->playerMax == 0 || gMbNoCartridge == 1)
    {
        if (!actor->inAir && actor->state != 0 && (!actor->untouchable || actor->edgeTimer != 0))
            shaken = 1;
    }
    else
    {
        if (!actor->inAir && (!actor->untouchable || actor->edgeTimer != 0))
            shaken = 1;
    }

    if (shaken)
    {
        if (actor->kind == ACTOR_COIN)
        {
            /* in a battle the coin jumps up; otherwise the player who hit the block takes it */
            if (gMbGameKind == GAME_BATTLE)
            {
                actor->vy = -0x200;
                actor->inAir = true;
            }
            else
            {
                actor->onPow(actor);
                actor->work.coin->player = player;
            }
        }
        else
        {
            actor->onPow(actor);
            actor->priority = 2;
        }
    }
    else if (actor->kind == ACTOR_TRASH_CAN)
    {
        /* a trash can reacts to the POW block even when nothing is shaken */
        actor->onPow(actor);
    }
}

/* It has caught a player: it turns to him, the shorter way round the field, and laughs for a second. */
void mb_enemy_catch_player(struct MbPlayer *player, struct MbActor *actor)
{
    s32 playerX = player->x;
    s32 x = actor->x;

    if (actor->kind == ACTOR_FIREBALL)
    {
        actor->timer = actor->frame;
        actor->untouchable = true;
    }
    else
    {
        /* Bowser, and a freezie that is stopped or melting, do not react to a player */
        if (actor->kind == ACTOR_BOWSER)
            return;
        if (actor->kind == ACTOR_FREEZIE && (actor->state == FREEZIE_STOP || actor->state == FREEZIE_MELT))
            return;

        if (playerX < x)
        {
            if (x - playerX >= 120 << 8)
                actor->hFlip = true;
            else
                actor->hFlip = false;
        }
        else
        {
            if (playerX - x < 120 << 8)
                actor->hFlip = true;
            else
                actor->hFlip = false;
        }

        /* the laugh lasts 60 steps */
        actor->timer = 60;
    }

    /* then the actor goes into its taunt state */
    actor->state = actor->tauntState;
}

/* ==========================================================================
 * Kicking enemies off the field and their fall
 * ========================================================================== */

/* A player kicks it off the field. With the last enemy the stage is cleared; the last but one makes it
 * faster. */
void mb_enemy_kick(u8 index, u8 toRight)
{
    struct MbActor *actor = gMb.actors[index];
    u16 kind = gMb.actorKinds[index];
    u16 i;

    /* the other kinds of actor are not kicked */
    if (kind > ACTOR_FREEZIE)
        return;

    /* these react to the POW block instead of a kick */
    if (kind > ACTOR_SPINY)
    {
        actor->onPow(actor);
        return;
    }

    /* the kick throws it to the right or the left, as the player kicks */
    if (kind == ACTOR_SHELL)
    {
        if (toRight)
            actor->vx = 0x280;
        else
            actor->vx = -0x280;
    }
    else
    {
        if (toRight)
            actor->vx = 0x280;
        else
            actor->vx = -0x280;
    }

    /* it jumps up and cannot be hit while it falls */
    actor->vy = -0x200;
    actor->inAir = true;
    actor->untouchable = true;
    actor->kicked = 1;
    actor->state = actor->kickedState;

    /* in a battle the kick is all; the count of targets is for a stage */
    if (gMbGameKind == GAME_BATTLE)
        return;

    /* one enemy less to kick in a stage */
    gMb.game->targetsLeft--;

    /* one left: the last enemy is told */
    if (gMb.game->targetsLeft == 1)
    {
        for (i = 0; i < ACTOR_COUNT; i++)
        {
            if (i != index && (gMb.actorKinds[i] >= ACTOR_KOOPA && gMb.actorKinds[i] <= ACTOR_SPINY))
            {
                actor = gMb.actors[i];
                if (!actor->kicked && actor->onLastOne)
                {
                    actor->onLastOne(actor);
                    return;
                }
            }
        }
    }
    else if (gMb.game->targetsLeft == 0)
    {
        /* the last enemy is gone: the players still in play finish the stage */
        i = 0;

        for (index = 0; index <= gMb.game->playerMax; index++)
        {
            struct MbPlayer *player = gMb.players[index];

            if (!(player->state >= PLAYER_HIT && player->state <= PLAYER_BUBBLE) &&
                player->state != PLAYER_CONTINUE)
            {
                player->state = PLAYER_FINISHED;
                i++;
            }
        }

        gMb.game->timer = 0;

        /* the stage is cleared only when every player has finished */
        if (i >= gMb.game->playerMax + 1)
            gMb.phase = CLASSIC_CLEARED;

        m4a_song_start(SONG_CLEARED);
    }
}

/* It was kicked and falls past all floors. In a battle it goes on to nextState to come back later. */
void mb_actor_fall_out(struct MbActor *actor, u8 nextState)
{
    s32 x = actor->x;
    s32 y = actor->y;
    s32 vx = actor->vx;
    s32 vy = actor->vy;

    /* the sideways speed goes back to zero, by 8 each step */
    if (vx < 0)
    {
        vx += 8;
        if (vx > 0)
            vx = 0;
    }
    else if (vx != 0)
    {
        vx -= 8;
        if (vx < 0)
            vx = 0;
    }

    /* it falls faster each step; the field wraps around sideways */
    vy += ENEMY_GRAVITY;
    x = mb_wrap_x(x, vx);
    y += vy;
    actor->x = x;
    actor->y = y;
    actor->vx = vx;
    actor->vy = vy;

    /* under the bottom of the field: a splash */
    if (y > 496 << 8)
    {
        mb_enemy_splash(actor);
        m4a_song_start(SONG_SPLASH);

        if (gMbGameKind == GAME_CLASSIC)
        {
            mb_actor_remove(actor);
        }
        else
        {
            actor->timer = 300;
            actor->state = nextState;
        }
    }
}

/* Turns it on while it falls, an eighth in four frames. */
void mb_actor_spin(struct MbActor *actor)
{
    u8 frame = actor->frame;
    u8 frameTimer = actor->frameTimer;

    frameTimer++;
    if (frameTimer > 3)
    {
        frameTimer = 0;

        if (actor->vx < 0)
            frame--;
        else
            frame++;

        frame &= 7;
        actor->frame = frame;
    }

    actor->frameTimer = frameTimer;
}

/* Draws it turned: the matrices 16 to 23 are the eighths of a turn. */
void mb_actor_draw_spinning(struct MbActor *actor)
{
    s32 y = (actor->y >> 8) - gMb.scroll[1].y - 8;

    if (y < -32)
        return;
    if (y > 160)
        return;

    {
        struct MbSprite sprite;

        sprite.x = mb_screen_x(actor->x - (8 << 8));
        sprite.y = y;
        sprite.palette = actor->palette;
        sprite.tile = actor->tile;
        sprite.priority = actor->priority;
        sprite.objMode = 0;
        sprite.shape = OAM_SHAPE_SQUARE;
        sprite.size = 1;
        mb_sprite_add_affine(&sprite, 3, actor->frame + 16);
    }
}

/* For the states in which nothing happens */
void mb_actor_no_step(struct MbActor *actor) {}

/* ==========================================================================
 * Enemies going into a lower pipe
 * ========================================================================== */

/* Has it come to the mouth of a lower pipe, on the side to which it goes? */
bool mb_enemy_at_lower_pipe(struct MbActor *actor)
{
    s16 y = actor->y >> 8;

    /* only on the floor, low down, and while it moves */
    if (actor->vx != 0 && y > 447 && !actor->inAir)
    {
        s16 x = actor->x >> 8;
        u8 goesRight = actor->goesRight;
        u8 cell;

        /* the cell in front of it, on the side it walks to */
        if (goesRight)
            x += 16;

        cell = gMb.game->tileKindAt(x, y);

        /* the mouth of a right pipe, for one that walks right */
        if ((cell == CELL_RIGHT_PIPE + 2 || cell == CELL_RIGHT_PIPE + 3 || cell == CELL_RIGHT_PIPE + 13 ||
             cell == CELL_RIGHT_PIPE + 33 || cell == CELL_RIGHT_PIPE + 34 || cell == CELL_RIGHT_PIPE + 35 ||
             cell == CELL_RIGHT_PIPE + 74 || cell == CELL_RIGHT_PIPE + 75 || cell == CELL_RIGHT_PIPE + 85 ||
             cell == CELL_RIGHT_PIPE + 105 || cell == CELL_RIGHT_PIPE + 106 ||
             cell == CELL_RIGHT_PIPE + 107) &&
            goesRight)
            return true;

        if ((cell == CELL_LEFT_PIPE + 2 || cell == CELL_LEFT_PIPE + 3 || cell == CELL_LEFT_PIPE + 13 ||
             cell == CELL_LEFT_PIPE + 33 || cell == CELL_LEFT_PIPE + 34 || cell == CELL_LEFT_PIPE + 35 ||
             cell == CELL_LEFT_PIPE + 74 || cell == CELL_LEFT_PIPE + 75 || cell == CELL_LEFT_PIPE + 85 ||
             cell == CELL_LEFT_PIPE + 105 || cell == CELL_LEFT_PIPE + 106 || cell == CELL_LEFT_PIPE + 107) &&
            !goesRight)
            return true;
    }

    return false;
}

/* Moves it into the lower pipe, 1 when it is inside. */
bool mb_enemy_enter_pipe(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    s32 vx = actor->vx;
    s32 vy = actor->vy;

    vy += ENEMY_GRAVITY;
    if (vy > 0)
        vy = 0;

    x += vx;
    y += vy;
    actor->x = x;
    actor->y = y;
    actor->vx = vx;
    actor->vy = vy;

    if (x < 12 << 8 || x > 244 << 8)
        return true;

    return false;
}
