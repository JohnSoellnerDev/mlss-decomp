/* The players of Mario Bros.: their records, palettes and touch boxes, and what a hit does to them */

#include "mario_bros/cell_grid.h"
#include "mario_bros/player_setup.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/song.h"
#include "mario_bros/star_sparkle.h"
#include "mario_bros/trash_can.h"

void mb_player_load_palette(u8 player)
{
    u16 *palette = gMb.objPalette;
    u8 color = player * 16;
    const u16 *colors = gPlayerPalettes[player][0];
    u8 i;

    for (i = 0; i < 16; i++, color++)
        palette[color] = colors[i];

    gMb.palRequest |= PAL_REQUEST_OBJ;
}

/* The players at the start of a stage. In the classic game a player without lives only watches. */
void mb_players_init(void)
{
    u8 count = gMb.game->playerMax + 1;
    u8 facesRight[PLAYER_COUNT];
    u8 i;

    memcpy(facesRight, gPlayerStartFacesRight, sizeof(facesRight));

    for (i = 0; i < PLAYER_COUNT; i++)
    {
        /* a player without a record gets one from the heap, then every player is reset to the start values */
        if (!gMb.players[i])
            gMb.players[i] = mb_heap_alloc(&gMb.heap, sizeof(struct MbPlayer));

        memcpy(gMb.players[i], &gPlayerInit, sizeof(struct MbPlayer));
    }

    /* only the players of this game are placed on the field */
    for (i = 0; i < count; i++)
    {
        struct MbPlayer *player = gMb.players[i];

        player->state = PLAYER_START;
        player->id = i;
        player->palette = i;
        player->x = gPlayerStartX[i];
        player->cameraX = gPlayerStartCameraX[i];
        player->goesRight = player->facesRight = facesRight[player->id];

        if (gMbGameKind == GAME_CLASSIC)
        {
            if ((gMb.game->playersOver & gFigureMaskTable[i]) || gMb.game->lives[i] >= 100)
            {
                player->untouchable = true;
                player->size = SIZE_OUT;
                player->state = PLAYER_OVER;
                player->hidden = true;
                player->out = 1;
                mb_player_load_palette(player->id);
                gMb.game->lives[i] = 0;
            }
        }
        else
        {
            player->size = SIZE_SUPER;
        }
    }
}

void mb_players_free(void)
{
    u8 i;

    for (i = 0; i < PLAYER_COUNT; i++)
    {
        if (gMb.players[i])
        {
            mb_heap_free(&gMb.heap, gMb.players[i]);
            gMb.players[i] = NULL;
        }
    }
}

/* Sets the height of the body box, which depends on his posture and on his size. */
void mb_player_set_posture(struct MbPlayer *player, u8 posture)
{
    u8 size = player->size;
    u8 h = 0;
    u8 y = 0;

    switch (posture)
    {
    case POSTURE_STAND:
        y = 19;
        h = 12;

        /* small players, and the classic game, have a shorter box */
        if (size <= SIZE_SMALL || gMbGameKind == GAME_CLASSIC)
        {
            y = 22;
            h = 9;
        }

        break;

    case POSTURE_SQUASHED:
        /* squashed and crouching: the box is low */
        y = 24;
        h = 7;
        break;

    case POSTURE_CROUCH:
        y = 24;
        h = 7;
        break;
    }

    /* the box is stored for the collisions */
    player->boxY = y;
    player->boxH = h;
}

/* Another player has jumped on him. */
void mb_player_squash(struct MbPlayer *player)
{
    if (player->state <= PLAYER_CARRIED)
    {
        mb_player_set_posture(player, POSTURE_SQUASHED);
        player->squashTimer = 128;
        player->squashFrame = 0;
        player->state = PLAYER_SQUASHED;
    }
}

/* The next picture of the flashing while he is ready for the high jump, otherwise his normal colours again */
void mb_player_flash_step(struct MbPlayer *player)
{
    /* with a star, the flashing is left out */
    if (player->starTimer == 0)
    {
        u8 frame = player->flashFrame;
        u8 timer = player->chargeTimer;
        u16 *palette;
        const u16 *colors;
        u8 bank;
        u8 color;
        u8 i;

        /* charged: the colors change every other frame, four pictures in turn */
        if (player->charged)
        {
            timer++;
            if (timer > 1)
            {
                timer = 0;
                frame = (frame + 1) & 3;
            }
        }
        else
        {
            timer = 0;

            /* not charged: the flash ends on the normal colors */
            if (frame == 0)
            {
                player->chargeTimer = 0;
                return;
            }

            frame = 0;
        }

        player->chargeTimer = timer;
        player->flashFrame = frame;
        bank = player->palette;

        /* this player's 16 sprite colors are replaced */
        palette = gMb.objPalette;
        colors = gPlayerFlashPalettes[bank][frame];
        color = bank * 16;
        for (i = 0; i < 16; i++, color++)
            palette[color] = colors[i];

        /* the sprite colors are sent at the next vertical blank */
        gMb.palRequest |= PAL_REQUEST_OBJ;
    }
}

/* One frame with a star */
void mb_player_star_step(struct MbPlayer *player)
{
    u8 bank = player->palette;
    u8 state = player->state;
    u16 timer = player->starTimer;
    u16 *palette = gMb.objPalette;
    const u16 *colors;
    u8 frame;
    u8 color;
    u8 i;

    timer--;
    player->starTimer = timer;

    /* the star runs out: the game's song starts again; until then sparkles appear */
    if (timer == 0)
    {
        if (state <= PLAYER_FINISHED)
            m4a_song_start(gMb.game->song);
    }
    else
    {
        mb_star_sparkle_spawn(player);
    }

    /* the colours of the player change every two frames, four frames in all */
    frame = (timer >> 1) & 3;
    colors = gPlayerPalettes[bank][frame];
    color = bank * 16;
    for (i = 0; i < 16; i++, color++)
        palette[color] = colors[i];

    /* the sparkle colours change with the same frame */
    palette = &gMb.objPalette[SPARKLE_COLOR];
    colors = gStarSparkleColors[frame];
    for (i = 0; i < 3; i++)
        palette[i] = colors[i];

    gMb.palRequest |= PAL_REQUEST_OBJ;
}

/* The actor that a player touches, as index into gMb.actors, or NO_ACTOR. A trash can carries him: he lands
 * on its lid or, if somebody has thrown him over an open one, falls into it. */
u8 mb_player_find_actor(struct MbPlayer *player)
{
    u8 size = player->size;
    s32 x = (player->x >> 8) + player->boxX;
    s32 y = (player->y >> 8) + player->boxY;
    s32 w = player->boxW;
    s32 h = player->boxH;
    s32 wrapX = x + BATTLE_FIELD_WIDTH;
    u8 i;

    /* he stands on nothing, unless a lid or an actor says so */
    player->standsOn = NULL;

    /* an untouchable player finds no actor */
    if (!player->untouchable)
    {
        /* the actors are checked one by one, and the first one touched is used */
        for (i = 0; i < ACTOR_COUNT; i++)
        {
            struct MbActor *actor = gMb.actors[i];
            s32 reachX, actorX;
            s32 dx, dy;

            /* a touchable actor: the box is checked here and one field width further */
            if (!actor->untouchable && size != SIZE_OUT)
            {
                s32 reachY, actorY;

                reachX = w + actor->boxW / 2;
                reachY = h + actor->boxH / 2;
                actorX = (actor->x >> 8) + actor->boxX;
                actorY = (actor->y >> 8) + actor->boxY;

                dx = actorX - x;
                if (dx < 0)
                    dx = ~dx + 1;

                if (reachX >= dx)
                {
                    dy = actorY - y;
                    if (dy < 0)
                        dy = ~dy + 1;
                    if (reachY >= dy)
                        return i;
                }

                dx = actorX - wrapX;
                if (dx < 0)
                    dx = ~dx + 1;

                if (reachX >= dx)
                {
                    dy = actorY - y;
                    if (dy < 0)
                        dy = ~dy + 1;
                    if (reachY >= dy)
                        return i;
                }
            }
            else if (actor->kind == ACTOR_TRASH_CAN)
            {
                s32 boxH;

                reachX = w + actor->boxW;
                boxH = actor->boxH;
                actorX = (actor->x >> 8) + actor->boxX;
                dx = actorX - x;
                if (dx < 0)
                    dx = ~dx + 1;

                if (reachX >= dx)
                {
                    s32 top = actor->y >> 8;
                    s32 lid = top + 1;

                    /* how far the feet are from the lid */
                    dy = lid - (y + h);
                    if (dy >= -15 && dy <= 0 && player->airMode != AIR_NONE && player->vy > 0 &&
                        !actor->inAir)
                    {
                        struct MbCanWork *work = actor->work.can;
                        s16 middle = (player->y >> 8) + player->boxY;
                        s16 canMiddle = top + actor->boxY;

                        /* a closed can: he stands on its lid; a helpless one bounces off */
                        if (actor->tile != CAN_OPEN)
                        {
                            player->airMode = AIR_JUMP;
                            player->y = (player->y + (dy << 8)) & ~0xFF;
                            player->bumped = false;

                            if (player->helpless)
                            {
                                player->vy = -player->vy;
                                player->helpless = false;
                            }
                            else
                            {
                                player->vy = 0x100;
                                player->standsOn = actor;
                                work->onLid = player;
                            }
                        }
                        else if (actor->state == CAN_WAIT && middle < canMiddle + boxH)
                        {
                            /* he lets go of a player he carries, and falls into the can */
                            if (player->holds == HOLDS_PLAYER)
                            {
                                struct MbPlayer *other = player->held.player;

                                player->holds = HOLDS_NOTHING;
                                player->held.player = NULL;
                                if (other)
                                    other->holds = HOLDS_NOTHING;
                            }

                            /* he is put inside the can, which catches him */
                            player->x = actor->x + (actor->boxX << 8) - (player->boxW << 8);
                            player->vx = 0;
                            player->priority = 3;
                            player->state = PLAYER_IN_CAN;
                            actor->state = CAN_CATCH;
                            work->inside = player;
                        }

                        break;
                    }
                }
            }
        }
    }

    return NO_ACTOR;
}

/* An enemy has hit him: he shrinks or loses a life, and lets go of what he holds. */
void mb_player_hit(struct MbPlayer *player)
{
    u8 size = player->size;
    u8 state = player->state;
    u8 helpless = player->helpless;

    /* a hit counts only for a player who is not safe */
    if (state <= PLAYER_CARRIED && !player->safe)
    {
        /* he cannot be touched for a while */
        player->stateTimer = 50;
        player->untouchable = true;
        player->helpless = false;

        /* a big player shrinks; a small one loses a life */
        if (size > SIZE_SMALL)
        {
            player->nextState = state;
            if (state == PLAYER_CARRIED)
                player->nextState = PLAYER_WALK;

            player->state = PLAYER_SHRINK;
            player->growTimer = 0;
            m4a_song_start(SONG_SHRINK);
        }
        else
        {
            /* in the classic game a small player loses a life */
            if (gMbGameKind == GAME_CLASSIC)
                gMb.game->lives[player->id]--;

            player->state = PLAYER_HIT;
            player->look = LOOK_AHEAD;
            m4a_song_start(SONG_HIT);
        }

        /* a hit ends the charge */
        player->charged = false;
        mb_player_flash_step(player);

        /* what he held is thrown away from him */
        if (player->holds == HOLDS_ACTOR)
        {
            struct MbActor *actor = player->held.actor;
            s32 vx = -0x240;

            if (actor->kind == ACTOR_SHELL || actor->kind == ACTOR_KOOPA)
                vx = 0x100;
            if (player->facesRight)
                vx = -vx;

            actor->vx = vx;
            actor->state++;
        }
        else
        {
            struct MbPlayer *other = player->held.player;

            /* the player he held is let go */
            if (other->state <= PLAYER_CARRIED)
            {
                other->holds = HOLDS_NOTHING;

                if (!other->helpless)
                {
                    other->priority = 1;
                    other->held.player = NULL;
                }
            }
        }

        player->priority = 1;
        player->held.player = NULL;
        player->holds = HOLDS_NOTHING;

        /* a helpless player is put in the air, and his sign is shown */
        if (helpless)
        {
            player->vy = 0;
            player->airMode = AIR_JUMP;
            player->squashTimer = 0;
            player->signTimer = 300;
        }
    }
}

/* A player starts a stage. */
void mb_player_start(struct MbPlayer *player)
{
    player->boxX = 8;
    player->boxW = 6;
    mb_player_set_posture(player, POSTURE_STAND);
    player->vx = 0;
    player->vy = 0x10;
    player->untouchable = false;
    player->state++;
    gMb.game->burstCount = 0;
}
