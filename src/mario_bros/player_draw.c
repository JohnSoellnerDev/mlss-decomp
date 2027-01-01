/* How the players of Mario Bros. look: their pictures, the signs of the battle, and the step of all of them
 * in a frame */

#include "mario_bros/player_draw.h"
#include "mario_bros/battle_draw.h"
#include "mario_bros/battle_result.h"
#include "mario_bros/classic.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/player_collision.h"
#include "mario_bros/player_motion.h"
#include "mario_bros/player_states.h"
#include "mario_bros/song.h"

/* Tiles of the signs */
#define SIGN_P_TILE      0x2F3
#define SIGN_NUMBER_TILE 0x337 /* "1", the others follow */
#define SIGN_O_TILE      0x168
#define SIGN_U_TILE      0x162
#define SIGN_T_TILE      0x226
#define LIVES_FACE_TILE  0x228
#define LIVES_TIMES_TILE 0x227
#define LIVES_DIGIT_TILE 0x240
#define CAP_TILE         0x1F6

/* The upper half of the hat is part of this tile; it moves with his head. */
#define HAT_TILE 0xC

/* ==========================================================================
 * Picture and camera
 * ========================================================================== */

/* The next picture of a player, and what else runs from frame to frame: he blinks while nothing hurts him,
 * his steps are heard. */
void mb_player_choose_pose(struct MbPlayer *player)
{
    u8 frame = player->frame;
    u8 timer = player->frameTimer;
    u8 state = player->state;
    u8 holds = player->holds;
    u8 helpless = player->helpless;

    u8 hidden = player->hidden;
    u16 safeTimer = player->safeTimer;
    u8 comboTimer = player->comboTimer;

    /* the combo timer counts down */
    if (comboTimer != 0)
        comboTimer--;

    player->comboTimer = comboTimer;
    player->safe = false;

    /* while the safe timer runs, he blinks */
    if (safeTimer != 0)
    {
        safeTimer--;
        player->safeTimer = safeTimer;
        player->safe = true;
        hidden = (gSafeBlinkMasks[safeTimer >> 4] & safeTimer) != 0;
    }
    else if (hidden)
    {
        hidden = false;
    }

    player->hidden = hidden;
    if (state > PLAYER_BUBBLE)
        return;

    /* on a platform he shows the front picture */
    if (state == PLAYER_ON_PLATFORM)
    {
        player->pose = POSE_FRONT;
        return;
    }

    /* the lost states: the pose comes from the table of lost poses */
    if (state > PLAYER_CARRIED)
    {
        frame = state - PLAYER_HIT;
        player->pose = gLostPoses[frame];

        /* in a bubble he shows the angel picture */
        if (state == PLAYER_BUBBLE)
            player->pose = POSE_ANGEL;

        return;
    }

    /* a throw shows the throw picture for a few frames */
    if (player->throwTimer != 0)
    {
        player->throwTimer--;
        player->pose = POSE_THROW;
        return;
    }

    /* crouching, with the carry picture when he holds someone */
    if (state == PLAYER_CROUCH)
    {
        player->pose = POSE_CROUCH;
        if (holds)
            player->pose = POSE_CARRY_CROUCH;

        return;
    }

    if (state == PLAYER_SQUASHED)
    {
        player->pose = POSE_SQUASHED;
        if (holds)
            player->pose = POSE_CARRY_CROUCH;

        return;
    }

    /* lifting: the next picture comes every four frames */
    if (state == PLAYER_LIFT_PLAYER || state == PLAYER_LIFT_THING)
    {
        timer++;
        if (timer > 3)
        {
            timer = 0;
            frame++;
        }

        player->frame = frame;
        player->frameTimer = timer;
        player->pose = gLiftPoses[frame];
        return;
    }

    /* carried: the squashed picture, unless he is helpless */
    if (state == PLAYER_CARRIED)
    {
        player->pose = POSE_SQUASHED;
        if (!helpless)
            return;
    }

    /* a kick shows the walk picture for a few frames */
    if (player->kickTimer != 0)
    {
        player->kickTimer--;
        player->pose = POSE_WALK_1;
        return;
    }

    /* in the air: the spin of a high jump, or the jump picture */
    if (player->airMode && !player->standsOn && !helpless)
    {
        if (player->airMode == AIR_HIGH_JUMP)
        {
            u8 spinFrame = player->spinFrame;
            u8 spinTimer = player->spinTimer;

            spinTimer++;
            if (spinTimer > 3)
            {
                spinTimer = 0;
                if (spinFrame < 5)
                    spinFrame++;
            }

            player->spinTimer = spinTimer;
            player->spinFrame = spinFrame;
            player->pose = gSpinPoses[spinFrame];
            return;
        }

        player->pose = POSE_JUMP;
        if (holds)
            player->pose = POSE_CARRY_1;

        return;
    }

    /* shocked: the squashed picture */
    if (player->shockTimer != 0)
    {
        player->pose = POSE_SQUASHED;
        return;
    }

    /* skidding: the skid picture */
    if (player->skids && !holds)
    {
        player->pose = POSE_SKID;
        return;
    }

    /* standing on ice without a direction key: the standing picture */
    if (player->onIce && !(gMb.heldKeys & (DPAD_LEFT | DPAD_RIGHT)))
    {
        if (holds)
            player->pose = POSE_CARRY_STAND;
        else
            player->pose = POSE_STAND;

        return;
    }

    /* standing is the default; carrying changes it */
    player->pose = POSE_STAND;
    if (holds && !helpless)
        player->pose = POSE_CARRY_STAND;

    /* walking: the legs change every few frames */
    if (player->vx != 0 || player->pushes || (gMb.heldKeys & (DPAD_LEFT | DPAD_RIGHT)))
    {
        u8 duration;

        if (holds && !helpless)
        {
            player->pose = gCarryPoses[frame];
        }
        else
        {
            player->pose = gWalkPoses[frame];
            if (helpless)
                player->pose = gCarriedPoses[frame];
        }

        /* holding B or R: the legs change twice as fast */
        duration = (gMb.heldKeys & (B_BUTTON | R_BUTTON)) ? 2 : 4;
        timer++;
        if (timer >= duration)
        {
            timer = 0;
            frame++;
            if (frame > 2)
                frame = 0;
        }

        player->frame = frame;
        player->frameTimer = timer;

        /* a step sound every ten frames, eight sounds in turn */
        timer = player->stepTimer;
        timer++;
        if (timer > 9)
        {
            timer = 0;
            frame = player->stepSound;
            m4a_song_start(gStepSongs[frame]);
            player->stepSound = (frame + 1) & 7;
        }

        player->stepTimer = timer;
    }
}

/* With L a player who stands looks up or down: the camera moves until he is near the edge of the screen. The
 * new y of the camera */
u16 mb_player_look(s32 y, u16 cameraY, struct MbPlayer *player)
{
    u8 look = player->look;
    u16 keys = gMb.pressedKeys;

    /* the camera looks only while nothing shakes, and the player is not charged or in air mode */
    if (gMb.game->powShake == 0 && !player->charged && !player->airMode &&
        player->state <= PLAYER_LIFT_PLAYER)
    {
        /* with two or more players the keys are those of the local player's own pad */
        if (gMb.game->playerMax != 0)
            keys = gMb.playerKeys[gMb.game->localPlayer][KEYS_PRESSED];

        if (!(keys & L_BUTTON))
        {
            if (look == LOOK_AHEAD)
                return cameraY;
        }
        else
        {
            /* while the L button is held, the look goes on to the next direction, and a sound plays */
            look++;
            if (look > LOOK_DOWN)
                look = LOOK_UP;

            player->look = look;
            if ((y >> 8) - cameraY >= 120 && cameraY >= CAMERA_Y_MAX)
                return cameraY;
            if ((y >> 8) - cameraY <= 56 && cameraY <= CAMERA_Y_MIN + 1)
                return cameraY;

            m4a_song_start(SONG_LOOK);
        }

        if (look == LOOK_UP && cameraY > CAMERA_Y_MIN + 1 && (y >> 8) - cameraY < 120)
            cameraY -= 2;
        if (look == LOOK_DOWN && cameraY < CAMERA_Y_MAX && (y >> 8) - cameraY >= 56)
            cameraY += 2;
    }

    return cameraY;
}

/* ==========================================================================
 * Signs and messages
 * ========================================================================== */

/* "P1" to "P4" of a sign; leaves the sprite at the number. */
void mb_draw_sign_player(struct MbSprite *sprite, struct MbPlayer *player)
{
    sprite->x = (player->signX >> 8) - player->cameraX;
    sprite->y = (player->signY >> 8) - player->cameraY;
    sprite->hFlip = false;
    sprite->vFlip = false;
    sprite->palette = 15;

    sprite->priority = 0;
    sprite->objMode = 0;
    sprite->shape = OAM_SHAPE_SQUARE;
    sprite->size = 1;
    sprite->tile = SIGN_P_TILE;
    gMb.game->drawSprite(sprite);

    sprite->x += gSignNumberX[player->id];
    sprite->tile = SIGN_NUMBER_TILE + player->id * 2;
    gMb.game->drawSprite(sprite);
}

/* "OUT" */
void mb_draw_sign_out(struct MbSprite *sprite)
{
    sprite->shape = OAM_SHAPE_TALL;
    sprite->size = 0;
    sprite->tile = SIGN_O_TILE;
    gMb.game->drawSprite(sprite);

    sprite->shape = OAM_SHAPE_SQUARE;
    sprite->x += 6;
    sprite->size = 1;
    sprite->tile = SIGN_U_TILE;
    gMb.game->drawSprite(sprite);

    sprite->shape = OAM_SHAPE_SQUARE;
    sprite->x += 13;
    sprite->size = 1;
    sprite->tile = SIGN_T_TILE;
    gMb.game->drawSprite(sprite);
}

/* PLAYER_SIGN_FALL: "P1 OUT" */
void mb_player_draw_falling_sign(struct MbPlayer *player)
{
    if (player->state == PLAYER_SIGN_FALL)
    {
        struct MbSprite sprite;

        mb_draw_sign_player(&sprite, player);
        sprite.x += 24;
        mb_draw_sign_out(&sprite);
    }
}

/* The sign stays on the console of a player who is out until somebody has won. */
void mb_player_draw_own_sign(struct MbPlayer *player)
{
    if (gMb.game->localPlayer == player->id && player->out == 1 && gMb.game->winners == 0)
    {
        struct MbSprite sprite;

        mb_draw_sign_player(&sprite, player);
        sprite.x += 24;
        mb_draw_sign_out(&sprite);
    }
}

/* "CLEAR!!" for a player who was not there when the last enemy was defeated */
void mb_draw_clear(void)
{
    struct MbSprite sprite;
    u8 i;

    sprite.shape = OAM_SHAPE_TALL;
    sprite.size = 0;
    sprite.palette = 10;
    sprite.hFlip = false;
    sprite.vFlip = false;
    sprite.priority = 0;
    sprite.objMode = 0;
    sprite.x = 96;
    sprite.y = 64;

    for (i = 0; i < 7; i++)
    {
        sprite.x += gClearX[i];
        sprite.tile = gClearTiles[i];
        gMb.game->drawSprite(&sprite);
    }
}

/* Draws the falling sign of a player in the battle, and clears his message in the classic game. */
void mb_player_draw_messages(struct MbPlayer *player)
{
    if (gMbGameKind == GAME_CLASSIC)
    {
        /* the local player missed the end: the message is cleared */
        if (player->id == gMb.game->localPlayer && player->size != SIZE_OUT && player->missedEnd)
            mb_draw_clear();
    }
    else if (gMb.phase < BATTLE_END && gMb.pause == PAUSE_OFF)
    {
        s32 y;

        /* the falling sign: its speed grows every frame */
        if (player->state == PLAYER_SIGN_DROP || player->signFalls == 3)
        {
            y = player->signY + player->signVy;
            player->signY = y;
            player->signVy += 0x14;
        }

        /* the sign is drawn only while it is near the screen */
        y = (player->signY >> 8) - player->cameraY;
        if (y < -32)
            return;
        if (y > 160)
            return;

        mb_player_draw_falling_sign(player);
    }
}

/* His lives over a player who has come back on a platform: a face, "x" and the number */
void mb_player_draw_lives(struct MbPlayer *player)
{
    if (gMbGameKind == GAME_CLASSIC && player->pose == POSE_FRONT)
    {
        u8 digits[2];
        struct MbSprite sprite;
        s32 y = (player->y >> 8) - gMb.scroll[1].y + 40;

        if (y < -32)
            return;
        if (y > 160)
            return;

        /* the lives as two digits, tens and units */
        digits[1] = gMb.game->lives[player->id] / 10;
        digits[0] = gMb.game->lives[player->id] % 10;

        /* the face, then the x, then the digits from left to right */
        sprite.x = (player->x >> 8) - gMb.scroll[1].x - 12;
        sprite.y = y;
        sprite.hFlip = false;
        sprite.vFlip = false;
        sprite.palette = player->palette;
        sprite.tile = LIVES_FACE_TILE;

        sprite.priority = 0;
        sprite.objMode = 0;
        sprite.shape = OAM_SHAPE_WIDE;
        sprite.size = 0;
        gMb.game->drawSprite(&sprite);

        sprite.shape = OAM_SHAPE_SQUARE;
        sprite.x += 16;
        sprite.tile = LIVES_TIMES_TILE;
        gMb.game->drawSprite(&sprite);
        sprite.palette = 12;
        sprite.x += 8;

        /* a tens digit of zero is left out */
        if (digits[1] != 0)
        {
            sprite.tile = digits[1] + LIVES_DIGIT_TILE;
            gMb.game->drawSprite(&sprite);
        }

        sprite.x += 8;
        sprite.tile = digits[0] + LIVES_DIGIT_TILE;
        gMb.game->drawSprite(&sprite);
    }
}

/* Of a player who is out only the cap is left at the bottom of the screen. */
void mb_players_draw_caps(void)
{
    u8 i;

    for (i = 0; i < PLAYER_COUNT; i++)
    {
        struct MbPlayer *player = gMb.players[i];

        if (player->state != PLAYER_NONE && player->size == SIZE_OUT)
        {
            struct MbOam *oam = &gMb.oam[gMb.oamCount++];

            oam->y = 128;
            oam->affineMode = 0;
            oam->objMode = 0;
            oam->mosaic = 0;
            oam->bpp = 0;
            oam->shape = OAM_SHAPE_SQUARE;

            /* the classic game and the battle put the cap at different places */
            if (gMbGameKind == GAME_CLASSIC)
                oam->x = gCapX[player->id];
            else
                oam->x = gBattleCapX[player->id];

            oam->matrixNum = 0;
            oam->vFlip = false;
            oam->hFlip = false;
            oam->size = 1;
            oam->tile = CAP_TILE;
            oam->priority = 0;
            oam->palette = player->palette;
        }
    }
}

/* ==========================================================================
 * Drawing and stepping the players
 * ========================================================================== */

/* mb_field_setup copies this function into RAM, MbGame.drawPlayer is the copy. In a battle "CLOSE" stands
 * over a player with four coins: he needs only one more. */
void mb_player_draw(struct MbPlayer *player)
{
    s32 x = (player->x >> 8) - gMb.scroll[1].x;
    s32 y;
    u8 palette = player->palette;
    u8 priority;
    u8 facesRight;
    u8 size = player->size;
    u8 pose = player->pose;
    u8 id = player->id;
    u8 objMode = 0;
    const struct MbOam *list;
    struct MbOam *oam;

    /* the battle result is shown: no players are drawn */
    if (gMbGameKind == GAME_BATTLE && gMb.phase >= BATTLE_RESULT_HOLD)
        return;
    if (size == SIZE_OUT && id != gMb.game->localPlayer && pose != POSE_ANGEL)
        return;

    y = (player->y >> 8) - gMb.scroll[1].y;

    /* above or below the screen: nothing is drawn */
    if (y < -32)
        return;
    if (y > 160)
        return;

    priority = player->priority;
    facesRight = player->facesRight;

    /* a hidden player (blinking) is not drawn */
    if (player->hidden)
        return;
    if (player->out && !(player->signFalls & 1))
        return;

    /* small players, and the classic game before the results, use the small pictures */
    if (size <= SIZE_SMALL || (gMbGameKind == GAME_CLASSIC && gMb.phase <= CLASSIC_RESULT_LOAD))
        list = gPoseSpritesSmall[pose];
    else
        list = gPoseSprites[pose];

    oam = &gMb.oam[gMb.oamCount++];

    /* the list of sprites of the pose, until its end mark */
    while (list->affineParam != 0xFFFF)
    {
        oam->y = list->y + y;
        oam->affineMode = list->affineMode;
        oam->objMode = objMode;
        oam->mosaic = list->mosaic;
        oam->bpp = list->bpp;
        oam->shape = list->shape;
        oam->x = x + list->x;

        /* the hat is two pixels further right when he faces right */
        if (list->tile == HAT_TILE && facesRight)
            oam->x += 2;

        oam->matrixNum = list->matrixNum;
        oam->vFlip = list->vFlip;

        /* spinning poses take the flip from the list; the others face the way he faces */
        if (pose < POSE_SPIN_1 || pose > POSE_SPIN_4)
            oam->hFlip = facesRight;
        else
            oam->hFlip = list->hFlip;

        oam->size = list->size;
        oam->tile = list->tile;
        oam->priority = priority;
        oam->palette = palette;
        oam++;
        gMb.oamCount++;
        list++;
    }

    /* in a battle, four coins: the word CLOSE stands over him */
    if (gMbGameKind == GAME_BATTLE && player->coins == METER_COINS - 1)
    {
        u8 n;
        u8 i;

        if (size > SIZE_SMALL)
            y -= 8;
        if (pose == POSE_WALK_1 || pose == POSE_CARRY_1)
            y--;

        /* the word is placed above the head */
        y -= 2;
        n = 0;

        for (i = 0; i < 3; i++)
        {
            oam = &gMb.oam[gMb.oamCount++];
            oam->y = y + gCloseSprites[n++];
            oam->affineMode = 0;
            oam->objMode = objMode;
            oam->mosaic = 0;
            oam->bpp = 0;
            oam->shape = gCloseSprites[n++];

            oam->x = x + gCloseSprites[n++];
            oam->matrixNum = 0;
            oam->vFlip = false;
            oam->hFlip = false;
            oam->size = 0;
            oam->tile = gCloseSprites[n++];
            oam->priority = priority;
            oam->palette = gCloseSprites[n++];
        }
    }
}

/* One frame of all players: their state, then the camera of this console, then their pictures. With several
 * players the keys of each one stand in gMb.heldKeys and gMb.pressedKeys while it is his turn. */
void mb_players_step(void)
{
    struct MbPlayer *player;
    u8 i = 0;

    /* with more players, each player's sign is drawn while the battle runs */
    if (gMb.game->playerMax != 0 && gMb.phase < BATTLE_END && gMb.pause == PAUSE_OFF)
    {
        for (i = 0; i < PLAYER_COUNT; i++)
        {
            player = gMb.players[i];
            if (player->state != PLAYER_NONE)
                mb_player_draw_own_sign(player);
        }
    }

    mb_players_draw_caps();

    if (gMb.game->playerMax != 0)
    {
        u8 localPlayer = gMb.game->localPlayer;

        /* with more players: each one's keys are used for his turn */
        for (i = 0; i < PLAYER_COUNT; i++)
        {
            player = gMb.players[i];
            if (player->state != PLAYER_NONE)
            {
                u8 timer;

                gMb.pressedKeys = gMb.playerKeys[i][KEYS_PRESSED];
                gMb.heldKeys = gMb.playerKeys[i][KEYS_HELD];

                /* shocked: no keys, and pressing left or right shortens the shock */
                timer = player->shockTimer;
                if (timer != 0)
                {
                    timer--;
                    if (timer != 0 && (gMb.pressedKeys & (DPAD_LEFT | DPAD_RIGHT)))
                        timer--;

                    player->shockTimer = timer;
                    gMb.pressedKeys = 0;
                    gMb.heldKeys = 0;
                }

                /* his state, coins and pose are updated, skipped while his sign falls */
                if (!(player->signFalls & 1))
                {
                    gPlayerStateHandlers[player->state](player);
                    mb_player_turn_coins(player);

                    /* the pose is chosen only for the states up to shrinking */
                    if (player->state <= PLAYER_SHRINK)
                        mb_player_choose_pose(player);
                }
            }
        }

        /* then the keys of the local player are back */
        gMb.pressedKeys = gMb.playerKeys[localPlayer][KEYS_PRESSED];
        gMb.heldKeys = gMb.playerKeys[localPlayer][KEYS_HELD];
        player = gMb.players[localPlayer];
        player->cameraY = mb_player_look(player->y, player->cameraY, player);

        /* the screen scroll is set with the vertical blank interrupt off */
        REG_IE &= ~IRQ_VBLANK;

        gMb.scroll[1].x = player->cameraX;
        gMb.scroll[1].y = player->cameraY;

        /* the background in the back moves at half the speed of the camera */
        gMb.scroll[3].x = player->cameraX / 2;
        gMb.scroll[3].y = player->cameraY / 2;
        REG_IE |= IRQ_VBLANK;

        /* each player: his picture, his lives, his sign and his message */
        for (i = 0; i < PLAYER_COUNT; i++)
        {
            player = gMb.players[i];
            if (player->state != PLAYER_NONE)
            {
                gMb.game->drawPlayer(player);
                mb_player_draw_lives(player);

                /* the sign is shown while its timer runs */
                if (player->signTimer != 0 && !player->holds)
                {
                    player->signTimer--;
                    mb_draw_player_sign(player, 0);
                }

                mb_player_draw_messages(player);
            }
        }
    }
    else
    {
        /* with one player, his state, camera and picture are done here */
        player = gMb.players[i];
        gPlayerStateHandlers[player->state](player);
        mb_player_turn_coins(player);
        player->cameraY = mb_player_look(player->y, player->cameraY, player);

        gMb.scroll[1].x = player->cameraX;
        gMb.scroll[1].y = player->cameraY;
        gMb.scroll[3].x = player->cameraX / 2;
        gMb.scroll[3].y = player->cameraY / 2;

        if (player->state <= PLAYER_SHRINK)
            mb_player_choose_pose(player);

        if (player->state != PLAYER_NONE)
        {
            gMb.game->drawPlayer(player);
            mb_player_draw_lives(player);
        }
    }
}
