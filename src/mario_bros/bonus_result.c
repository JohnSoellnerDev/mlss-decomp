/* The end of a bonus stage: a pipe for every player fills with the coins he has collected, 800 points each.
 * If the players have taken all of them, everybody gets extra points and a life. */

#include "agb/libagbsyscall.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/bonus_result.h"
#include "mario_bros/classic.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/player_draw.h"
#include "mario_bros/player_setup.h"
#include "mario_bros/result_draw.h"
#include "mario_bros/score_panel.h"
#include "mario_bros/song.h"

#define RESULT_MAP BG_MAP(18) /* the picture with the pipes */
#define RESULT_ROW 32         /* entries of the tilemap in a row */

/* Tile map entries in front of the picture */
#define PLAYER_LETTER 0x130 /* "P" in small letters, and "1" to "4" */
#define PLAYER_NUMBER 0x111
#define OWN_LETTER   0x14F /* "P" of the own player, three tiles high; the other rows follow after 16 tiles */
#define OWN_NUMBER   0x14B
#define COIN_TILE    0x114A /* one coin, three tiles high */
#define RESULT_TIMES 0x175  /* "x 800" */
#define RESULT_DIGIT 0x140

#define PLAYER_X (12 << 8)

#define COIN_FRAMES        11 /* until the next coin appears */
#define BONUS_LEAVE_FRAMES 300

/* 24.8 */
const s32 gBonusPlayerY[4][4] = {
#include "data/mario_bros/bonus_result/gBonusPlayerY.inc"
};

const u16 gPerfectTiles[8] = {
#include "data/mario_bros/bonus_result/gPerfectTiles.inc"
};

const u16 gNoBonusTiles[8] = {
#include "data/mario_bros/bonus_result/gNoBonusTiles.inc"
};

const u16 gPerfectPlaces[4] = {
#include "data/mario_bros/bonus_result/gPerfectPlaces.inc"
};

const u16 gNoBonusPlaces[4] = {
#include "data/mario_bros/bonus_result/gNoBonusPlaces.inc"
};

/* "ALL 3000PTS.", a single player does not get the "ALL" */
const u16 gPerfect3000Tiles[8] = {
#include "data/mario_bros/bonus_result/gPerfect3000Tiles.inc"
};

const u16 gPerfect5000Tiles[8] = {
#include "data/mario_bros/bonus_result/gPerfect5000Tiles.inc"
};

/* The time is over or all coins are collected. */
void mb_bonus_time_up(void)
{
    u16 timer = gMb.game->timer;

    mb_draw_field();
    timer++;
    gMb.game->timer = timer;

    if (timer > 179)
    {
        gMb.game->timer = 0;
        gMb.bldcnt = BLDCNT_TGT2_BG3 | BLDCNT_EFFECT_BLEND | BLDCNT_TGT1_BG1 | BLDCNT_TGT1_BD;
        gMb.bldalpha = 0x1010;
        gMb.bldy = 16;
        m4a_mplay_all_stop();
        gMb.phase++;
    }
}

/* The playing field fades out, then the picture with the pipes takes its place. */
void mb_bonus_result_load(void)
{
    s16 fade = gMb.bldy;

    /* the fade takes one step: the blend and the brightness go down */
    gMb.bldalpha--;
    fade--;
    gMb.bldy = fade;

    /* the music stops one step before the end of the fade */
    if (fade == 1)
        m4a_mplay_all_stop();

    /* the fade is done: the result picture is drawn */
    if (fade <= 0)
    {
        u8 i;
        struct MbPlayer *player;

        /* the screen is put back to the top left */
        gMb.scroll[1].y = 0;
        gMb.scroll[1].x = 0;
        gMb.bldy = 0;

        /* the result picture depends on the number of players */
        if (gMb.game->playerMax == 0)
            huff_uncomp(gBonusResultMap1, RESULT_MAP);
        else if (gMb.game->playerMax == 1)
            huff_uncomp(gBonusResultMap2, RESULT_MAP);
        else if (gMb.game->playerMax == 2)
            huff_uncomp(gBonusResultMap3, RESULT_MAP);
        else
            huff_uncomp(gBonusResultMap4, RESULT_MAP);

        /* the other players get a short name on their pipe; the own player's name is written in three rows */
        for (i = 0; i <= gMb.game->playerMax; i++)
        {
            u16 *map;

            map = (u16 *)(VRAM + gBonusPipePlaces[gMb.game->playerMax][i]);

            if (i != gMb.game->localPlayer)
            {
                map += RESULT_ROW;
                map[0] = PLAYER_LETTER;
                map[1] = i + PLAYER_NUMBER;
            }
            else
            {
                *map = OWN_LETTER;
                map += RESULT_ROW;
                *map = OWN_LETTER + 0x10;
                map += RESULT_ROW;
                *map = OWN_LETTER + 0x20;
                map -= RESULT_ROW * 2 - 1;

                *map = i + OWN_NUMBER;
                map += RESULT_ROW;
                *map = i + OWN_NUMBER + 0x10;
                map += RESULT_ROW;
                *map = i + OWN_NUMBER + 0x20;
            }
        }

        /* the local player stands in front of the pipes, unless he is out */
        player = gMb.players[gMb.game->localPlayer];
        if (!player->out)
        {
            player->x = (gMb.scroll[1].x << 8) + PLAYER_X;
            player->y = gBonusPlayerY[gMb.game->playerMax][gMb.game->localPlayer] + (gMb.scroll[1].y << 8);
            player->pose = POSE_FRONT;
            player->facesRight = false;
            player->helpless = false;
            mb_player_load_palette(player->id);
        }

        /* the result song starts and the next phase begins */
        m4a_song_start(SONG_RESULT);
        gMb.phase++;
        gMb.sleepOptions = RESET_SLEEP_OPTIONS & (SLEEP_OPTION_KEYS | SLEEP_OPTION_IDLE);
        RESET_FLAGS &= ~(SLEEP_OPTION_IDLE << 2);
    }
}

/* The own player, and the players that are out */
void mb_bonus_draw_players(void)
{
    u8 i;

    mb_players_draw_caps();

    for (i = 0; i <= gMb.game->playerMax; i++)
    {
        struct MbPlayer *player;

        player = gMb.players[i];
        if (i == gMb.game->localPlayer || player->out)
            gMb.game->drawPlayer(player);
    }
}

void mb_bonus_result_fade_in(void)
{
    s16 fade = gMb.bldy;

    mb_bonus_draw_players();
    gMb.bldalpha++;
    fade++;
    gMb.bldy = fade;

    if (fade > 15)
    {
        gMb.phase++;
        gMb.bldcnt = BLDCNT_EFFECT_DARKEN | BLDCNT_TGT1_BG1 | BLDCNT_TGT1_BG3;
        gMb.bldy = 5;
    }
}

void mb_bonus_result_begin(void)
{
    u16 timer = gMb.game->timer;

    mb_bonus_draw_players();
    timer++;
    gMb.game->timer = timer;

    if (timer > 59)
    {
        u8 i;

        for (i = 0; i < PLAYER_COUNT; i++)
            gMb.players[i]->frame = 0;

        gMb.game->timer = 0;
        gMb.phase++;
    }
}

/* The coins of one player appear one after the other in his pipe. */
void mb_bonus_count_coins(void)
{
    u8 id = (gMb.phase - CLASSIC_COUNT_COINS) >> 1;
    u16 timer = gMb.game->timer;
    struct MbPlayer *player = gMb.players[id];
    u8 shown = player->frame;

    /* the players are drawn while the coins come one at a time */
    mb_bonus_draw_players();
    timer++;
    gMb.game->timer = timer;

    if (timer >= COIN_FRAMES)
    {
        u16 *map;

        gMb.game->timer = 0;
        map = (u16 *)(VRAM + gBonusPipePlaces[gMb.game->playerMax][id]);

        /* a coin is left: it goes into the pipe and adds 800 points */
        if (player->coins != 0)
        {
            *(map + shown + 3) = COIN_TILE;
            *(map + shown + RESULT_ROW + 3) = COIN_TILE + 0x10;
            *(map + shown + RESULT_ROW * 2 + 3) = COIN_TILE + 0x20;

            shown++;
            player->coins--;
            player->frame = shown;
            gMb.game->bonusCoins--;
            mb_add_score(id, POINTS_800);
            mb_redraw_panel();
            m4a_song_start(SONG_COIN);
        }
        else
        {
            /* no coin left: the times sign and the digits are written under the pipe */
            map[RESULT_ROW + 14] = RESULT_TIMES;
            map[RESULT_ROW + 16] = RESULT_DIGIT + 8;
            map[RESULT_ROW + 17] = RESULT_DIGIT;
            map[RESULT_ROW + 18] = RESULT_DIGIT;
            gMb.game->timer = 0;
            player->frame = 0;

            /* the last player's pipe ends the count; the others go on with the next player */
            if (id >= gMb.game->playerMax)
                gMb.phase = CLASSIC_ALL_COUNTED;
            else
                gMb.phase++;
        }
    }
}

void mb_bonus_next_player(void)
{
    u16 timer = gMb.game->timer;

    mb_bonus_draw_players();
    timer++;
    gMb.game->timer = timer;

    if (timer > 29)
    {
        gMb.game->timer = 0;
        gMb.phase++;
    }
}

void mb_bonus_all_counted(void)
{
    u16 timer = gMb.game->timer;

    mb_bonus_draw_players();
    timer++;
    gMb.game->timer = timer;

    if (timer > 44)
    {
        gMb.game->timer = 0;
        gMb.phase++;
    }
}

/* "NO BONUS" or "PERFECT" appears letter by letter. */
void mb_bonus_verdict(void)
{
    u16 letter = gMb.game->timer;
    u16 *map;

    /* a letter appears every second frame */
    mb_bonus_draw_players();
    letter++;
    gMb.game->timer = letter;
    letter >>= 1;

    /* coins are left: NO BONUS is written letter by letter */
    if (gMb.game->bonusCoins != 0)
    {
        map = (u16 *)(VRAM + gNoBonusPlaces[gMb.game->playerMax]);
        map[letter] = gNoBonusTiles[letter];

        /* the word is done after its seventh letter: its song plays */
        if (letter <= 6)
            return;

        m4a_song_start(SONG_NO_BONUS);
    }
    else
    {
        u8 i;

        map = (u16 *)(VRAM + gPerfectPlaces[gMb.game->playerMax]);
        map[letter] = gPerfectTiles[letter];
        if (letter <= 6)
            return;

        /* after PERFECT the number of the bonus follows: 3000 in level 4, else 5000 */
        letter += 2;

        if (gMb.level == 4)
        {
            if (gMb.game->playerMax == 0)
                i = 2;
            else
                i = 0;

            for (; i < 8; i++)
                *(map + letter + i) = gPerfect3000Tiles[i];

            /* each player still in the game gets the points; the own player poses as the winner */
            for (i = 0; i <= gMb.game->playerMax; i++)
            {
                struct MbPlayer *player = gMb.players[i];

                if (!player->out)
                {
                    if (i == gMb.game->localPlayer)
                        player->pose = POSE_WIN;

                    mb_add_score(i, POINTS_1000);
                    mb_add_score(i, POINTS_1000);
                    mb_add_score(i, POINTS_1000);
                }
            }
        }
        else
        {
            if (gMb.game->playerMax == 0)
                i = 2;
            else
                i = 0;

            for (; i < 8; i++)
                *(map + letter + i) = gPerfect5000Tiles[i];

            for (i = 0; i <= gMb.game->playerMax; i++)
            {
                struct MbPlayer *player = gMb.players[i];

                if (!player->out)
                {
                    if (i == gMb.game->localPlayer)
                        player->pose = POSE_WIN;

                    mb_add_score(i, POINTS_1000);
                    mb_add_score(i, POINTS_1600);
                    mb_add_score(i, POINTS_2400);
                }
            }
        }

        /* the panel shows the new score, and the PERFECT song plays */
        mb_redraw_panel();
        m4a_song_start(SONG_PERFECT);
    }

    /* the verdict is over: the next phase is the leave phase */
    gMb.game->timer = 0;
    gMb.phase = CLASSIC_RESULT_LEAVE;
}

/* After "PERFECT" every player gets a life. The next stage comes after five seconds or with A or Start. */
void mb_bonus_leave(void)
{
    u16 keys = gMb.pressedKeys;
    u16 timer = gMb.game->timer;
    u8 i;

    /* the first frame: with PERFECT every player gets a life; with NO BONUS the wait starts at frame 100 */
    if (timer == 0)
    {
        if (gMb.game->bonusCoins == 0)
        {
            for (i = 0; i <= gMb.game->playerMax; i++)
            {
                if (!gMb.players[i]->out)
                {
                    gMb.game->lives[i]++;
                    if (gMb.game->lives[i] > 99)
                        gMb.game->lives[i] = 99;
                }
            }

            m4a_song_start(SONG_EXTRA_LIFE);
        }
        else
        {
            timer = 100;
        }
    }

    mb_bonus_draw_players();

    /* with PERFECT a sprite is drawn on the right of each player still in */
    if (gMb.game->bonusCoins == 0)
    {
        struct MbSprite sprite;

        sprite.hFlip = false;
        sprite.vFlip = false;
        sprite.priority = 0;
        sprite.objMode = 0;
        sprite.shape = OAM_SHAPE_WIDE;

        sprite.size = 2;
        sprite.x = 200;
        sprite.tile = 0x2B8;
        sprite.palette = 11;

        for (i = 0; i <= gMb.game->playerMax; i++)
        {
            if (!gMb.players[i]->out)
            {
                sprite.y = (gBonusPlayerY[gMb.game->playerMax][i] >> 8) + 12;
                gMb.game->drawSprite(&sprite);
            }
        }
    }

    /* after 150 frames, A or Start moves on to the next stage at once */
    if (timer > 150)
    {
        if (gMb.game->playerMax != 0)
        {
            keys = 0;
            for (i = 0; i <= gMb.game->playerMax; i++)
                keys |= gMb.playerKeys[i][KEYS_PRESSED];
        }

        if (keys & (A_BUTTON | START_BUTTON))
        {
            m4a_song_start(SONG_CURSOR);
            timer = BONUS_LEAVE_FRAMES;
        }
    }

    /* the wait goes on; the stage ends when it is over */
    timer++;
    gMb.game->timer = timer;

    if (timer >= BONUS_LEAVE_FRAMES)
    {
        /* the screen darkens, then the next stage begins */
        gMb.game->timer = 0;
        gMb.bldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
        if (gMb.game->playerMax == 0)
            gMb.bldy = 0;

        gMb.phase = CLASSIC_NEXT_STAGE;
        RESET_FLAGS = (RESET_FLAGS & ~(3 << 2)) | (gMb.sleepOptions << 2);
    }
}
