/* The phases of a battle between linked consoles, except loading and the way to the next round: title and
 * play, the name of the winner, the faces of the players and the table with the rounds that everybody has
 * won. */

#include "mario_bros/battle_result.h"
#include "mario_bros/main.h"
#include "agb/libagbsyscall.h"
#include "mario_bros/m4a.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/panel_draw.h"
#include "mario_bros/player_draw.h"
#include "mario_bros/battle_draw.h"
#include "mario_bros/result_draw.h"
#include "mario_bros/song.h"
#include "mario_bros/spawn_schedule.h"

/* ==========================================================================
 * The title of a round and the winner
 * ========================================================================== */

/* "ROUND n" for two seconds, then the song of the round begins and the players may move. */
void mb_battle_title(void)
{
    u16 timer = gMb.game->timer + 1;

    gMb.game->timer = timer;
    mb_draw_stage_title(timer, 88, 64);
    mb_draw_local_player_sign();
    mb_draw_field();

    if (timer > 120)
    {
        gMb.game->timer = 121;

        if (gMPlayMusic.status & PLAYER_PAUSED)
        {
            m4a_song_start(gMb.game->song);
            gMb.game->frozen = false;
            gMb.phase = BATTLE_PLAY;
        }
    }
}

void mb_battle_play(void)
{
    mb_effects_update();
    mb_players_step();
    mb_update_actors();

    if (!gMb.game->frozen && !gMb.game->bonusCoins)
    {
        mb_spawn_enemies();
        mb_spawn_fireballs();
    }
}

/* The round is over: the winner's coins flash for a second. */
void mb_battle_end(void)
{
    u16 timer = gMb.game->timer;

    if (timer == 0)
    {
        mb_result_init();
        mb_result_draw_coins();
    }

    mb_draw_field();
    mb_result_flash_coins();
    timer++;
    gMb.game->timer = timer;

    if (timer >= 60)
    {
        gMb.game->timer = 0;
        gMb.game->result->iconScale = 0x200;
        if (gMb.game->winners)
            m4a_song_start(SONG_ROUND_WON);

        gMb.phase++;
    }
}

/* "MARIO WINS!"; a draw goes on at once. */
void mb_battle_winner_name(void)
{
    struct MbBattleResult *result = gMb.game->result;
    u16 timer = gMb.game->timer;
    u16 keys;
    u8 i;

    /* the field stays on the screen while the coins flash */
    mb_draw_field();
    mb_result_flash_coins();

    /* a draw has no name: the timer goes straight to its end */
    if (gMb.game->winners)
        mb_result_draw_winner(80, 56);
    else
        timer = 140;

    timer++;
    gMb.game->timer = timer;

    /* the name has been shown: the result screen starts to slide in from above */
    if (timer >= 140)
    {
        mb_result_draw_coins();
        gMb.game->timer = 0;
        result->slideY = -0x100;
        result->titleX = 88;
        result->titleY = result->slideY + 8;

        gMb.scroll[2].y = 0x100;
        gMb.phase++;
        m4a_song_stop(gMb.game->song);
        m4a_song_start(SONG_RESULT);
    }
}

/* ==========================================================================
 * Sliding in the result screen
 * ========================================================================== */

/* The result picture slides in, and at the end the next phase begins with its palettes. */
void mb_battle_result_slide_in(void)
{
    struct MbBattleResult *result = gMb.game->result;
    s32 slideY = result->slideY;

    /* the title and the picture move by two pixels a frame */
    result->titleY += 2;
    mb_draw_stage_title(25, 88, result->titleY);
    mb_draw_field();
    mb_result_scroll_home();

    /* the picture slides two pixels a frame, and stops at 0 */
    slideY += 2;
    if (slideY > 0)
        slideY = 0;
    result->slideY = slideY;

    /* the last 32 pixels of the slide come with a blend */
    if (slideY >= -32)
    {
        gMb.bldcnt =
            BLDCNT_TGT1_BG1 | BLDCNT_TGT1_BG2 | BLDCNT_EFFECT_BLEND | BLDCNT_TGT2_BG3 | BLDCNT_TGT2_BD;
        gMb.bldalpha = BLDALPHA_BLEND(6, 12);
        gMb.bldy = 11;
    }

    /* the slide is done: the scrolls go home and the next phase begins */
    if (slideY == 0)
    {
        gMb.scroll[2].x = 0;
        gMb.scroll[1].x = 0;
        gMb.scroll[0].x = 0;
        result->unused10 = 0;
        result->unused26 = 0;

        gMb.phase++;
        CpuCopy16(gResultObjPalettes, gMb.objPalette, sizeof(gMb.objPalette));
        gMb.bgPalette[0] = 0;
        gMb.palRequest = PAL_REQUEST_BG | PAL_REQUEST_OBJ;
    }
}

void mb_battle_result_hold(void)
{
    struct MbBattleResult *result = gMb.game->result;
    u16 timer = gMb.game->timer;
    u16 keys;
    u8 i;

    mb_draw_stage_title(25, 88, result->titleY);
    mb_draw_field();
    result->unused10 = 224;
    timer++;
    gMb.game->timer = timer;

    if (timer >= 60)
    {
        result->unused10 = 0;
        result->frameTimers[0] = 0;
        result->frames[0] = 0;
        gMb.phase++;
    }
}

/* The face of a player beside y; the others move faster than the player of this console. Nothing calls it. */
void mb_battle_draw_icon_step(struct MbBattleResult *result, s32 y, u8 player, u8 animated)
{
    u8 face = FACE_HIDDEN;

    if (player == gMb.game->localPlayer)
        face = FACE_SMILE;

    if (animated)
    {
        u8 timer = result->frameTimers[0];
        u8 frame = result->frames[0];

        timer++;
        if (timer >= (player == gMb.game->localPlayer ? gWinnerFaceDurations : gLoserFaceDurations)[frame])
        {
            timer = 0;
            frame = (frame + 1) & 3;
        }

        result->frameTimers[0] = timer;
        result->frames[0] = frame;
        face += frame & 1;
    }

    mb_draw_face(88 - y, 56, face, gMb.game->localPlayer, 3);
}

void mb_battle_result_wait_1(void)
{
    mb_draw_stage_title(25, 88, gMb.game->result->titleY);
    mb_draw_field();
    gMb.phase++;
}

void mb_battle_result_wait_2(void)
{
    mb_draw_stage_title(25, 88, gMb.game->result->titleY);
    mb_draw_field();
    gMb.phase++;
}

void mb_battle_frames_draw(void)
{
    struct MbBattleResult *result = gMb.game->result;

    mb_draw_stage_title(25, 88, result->titleY);
    mb_draw_field();
    result->unused24 = 13;

    gMb.game->timer = 0;
    mb_result_draw_boxes();
    gMb.phase++;
}

void mb_battle_frames_ready(void)
{
    struct MbBattleResult *result = gMb.game->result;

    mb_draw_stage_title(25, 88, result->titleY);
    mb_draw_field();
    gMb.game->timer = 0;

    result->championTimer = 0;
    result->blinkTimer = 0;
    gMb.phase++;
}

/* ==========================================================================
 * The faces of the players in the result
 * ========================================================================== */

/* The frames with the faces come in from the right. */
void mb_battle_players_slide_in(void)
{
    struct MbBattleResult *result = gMb.game->result;
    u16 scrollX = gMb.scroll[1].x;

    mb_draw_stage_title(25, 88, result->titleY);
    mb_battle_draw_players();
    mb_result_draw_table(0x100 - scrollX, RESULT_VIEW_WAIT);
    scrollX += 4;
    gMb.scroll[1].x = scrollX;

    if (scrollX >= 0x100)
    {
        gMb.game->timer = 0;
        result->frameTimers[0] = 0;
        result->frameTimers[1] = 0;
        result->frameTimers[2] = 0;
        result->frameTimers[3] = 0;

        result->frames[0] = 0;
        result->frames[1] = 0;
        result->frames[2] = 0;
        result->frames[3] = 0;
        gMb.phase++;
    }
}

/* After a second and a half everybody sees who has won. */
void mb_battle_players_react(void)
{
    u16 timer = gMb.game->timer;

    mb_draw_stage_title(25, 88, gMb.game->result->titleY);
    mb_battle_draw_players();

    /* first the players wait, then they react */
    if (timer < 90)
        mb_result_draw_table(0, RESULT_VIEW_WAIT);
    else
        mb_result_draw_table(0, RESULT_VIEW_REACT);

    /* at the reaction the jingle for a won or a lost round plays once */
    if (timer == 90)
    {
        if (gMb.game->winners)
            m4a_song_start(SONG_CONFIRM);
        else
            m4a_song_start(SONG_ROUND_LOST);
    }

    /* the reaction lasts until 300 steps, then the next phase starts with its own jingle */
    if (timer < 300)
    {
        timer++;
        gMb.game->timer = timer;
    }
    else
    {
        gMb.game->timer = 0;
        mb_result_nop();
        gMb.phase++;
        m4a_song_start(SONG_NOTICE);
    }
}

void mb_fill_map(u16 tile, u16 *map)
{
    u16 i;

    for (i = 0; i < 0x400; i++)
        *map++ = tile;
}

/* ==========================================================================
 * Sliding the faces out, then the brick wall
 * ========================================================================== */

/* The faces leave to the left, then the picture behind them fades to black and the brick wall takes its
 * place. */
void mb_battle_players_slide_out(void)
{
    u16 timer = gMb.game->timer;
    struct MbBattleResult *result = gMb.game->result;

    mb_draw_stage_title(25, result->titleX, result->titleY);
    mb_battle_draw_players();

    /* the first second: the table and the field move, four pixels a frame */
    if (timer < 60)
    {
        mb_result_draw_table(result->titleX - 88, RESULT_VIEW_REACT);
        result->titleX -= 4;
        gMb.scroll[1].x += 4;
        gMb.scroll[2].x += 4;
        timer++;
        gMb.game->timer = timer;
    }
    else if (timer < 124)
    {
        mb_result_draw_table(result->titleX - 88, RESULT_VIEW_REACT);

        /* every second frame the colours fade one step darker */
        if (!(timer & 1))
        {
            u8 i;

            for (i = 0; i < 64; i++)
            {
                u16 darker;
                u16 part;

                /* colours 13 and 14 do not fade */
                if (i == 13 || i == 14)
                    continue;

                part = gMb.bgPalette[0x60 + i] & 0x1F;
                if (part)
                    part--;

                darker = part;
                part = gMb.bgPalette[0x60 + i] >> 5 & 0x1F;
                if (part)
                    part--;

                darker |= part << 5;
                part = gMb.bgPalette[0x60 + i] >> 10 & 0x1F;
                if (part)
                    part--;

                gMb.bgPalette[0x60 + i] = darker | part << 10;
            }

            gMb.palRequest = PAL_REQUEST_BG;
        }

        timer++;
        gMb.game->timer = timer;
    }
    else
    {
        /* the fade is done: the wall replaces the picture and the result song plays */
        gMb.game->timer = 0;
        gMb.phase++;
        gMb.dispcnt &= ~DISPCNT_BG0_ON;

        REG_DISPCNT = gMb.dispcnt;
        CpuFastFill(0, BG_TILES(0, 7), TILE_SIZE_4BPP);
        mb_fill_map(0xE007, BG_MAP(22));
        gMb.game->wallTimer = -1; /* the first step makes it 0 */
        gMb.bgPalette[0] = 0;
        m4a_song_start_or_change(SONG_RESULT);

        gMb.scroll[1].x = 0;
        gMb.scroll[2].x = 0x100;
        result->titleX = 0x100 + 88;
        gMb.bldalpha = BLDALPHA_BLEND(11, 5);
    }
}

/* ==========================================================================
 * The total of the wins
 * ========================================================================== */

/* The totals of the players slide in over the brick wall. After the slide the notice song starts and the
 * next phase begins. */
void mb_battle_total_slide_in(void)
{
    struct MbBattleResult *result = gMb.game->result;
    u16 timer = gMb.game->timer;
    u16 keys;
    u8 i;

    /* the wall animates behind the totals */
    mb_battle_anim_wall();

    /* the totals are drawn; from the 60th frame the table moves in */
    if (timer < 124)
    {
        mb_draw_total_title(188 - result->titleX, 8);
        mb_result_draw_table(result->titleX - 88, RESULT_VIEW_TOTAL_SLIDE);

        if (timer >= 60)
        {
            gMb.scroll[1].x += 4;
            gMb.scroll[2].x -= 4;
            result->titleX -= 4;
        }

        timer++;
        gMb.game->timer = timer;
    }
    else
    {
        /* the slide is over: the table shows the totals, then the notice song starts */
        mb_result_draw_table(0, RESULT_VIEW_TOTAL_SLIDE);
        mb_draw_total_title(100, 8);

        m4a_song_start(SONG_NOTICE);
        gMb.game->timer = 0;
        gMb.phase++;
        gMb.scroll[1].x = 0x100;
        gMb.scroll[2].x = 0;
    }
}

/* The number of the winner turns over. */
void mb_battle_total_count(void)
{
    u16 timer = gMb.game->timer;

    mb_draw_total_title(100, 8);

    /* the total is shown; then the dots change: big, small, big */
    if (timer < 60)
        mb_result_draw_table(0, RESULT_VIEW_TOTAL);
    else if (timer < 68)
        mb_result_draw_table(0, RESULT_VIEW_BIG_DOT);
    else if (timer < 76)
        mb_result_draw_table(0, RESULT_VIEW_SMALL_DOT);
    else
        mb_result_draw_table(0, RESULT_VIEW_BIG_DOT);

    mb_battle_anim_wall();

    /* at step 60 the winner's win is counted onto the total */
    if (timer == 60)
        mb_result_count_win();

    if (timer < 84)
    {
        timer++;
        gMb.game->timer = timer;
    }
    else
    {
        /* with a winner the confirm jingle plays when the count is over */
        if (gMb.game->winners)
            m4a_song_start(SONG_CONFIRM);

        gMb.game->timer = 0;
        gMb.phase++;
    }
}

/* ==========================================================================
 * The champion and starting the next round
 * ========================================================================== */

/* Goes on with BATTLE_PRESS_START, or with BATTLE_CHAMPION when somebody has won five rounds. */
void mb_battle_champion_check(void)
{
    u16 timer = gMb.game->timer;

    mb_draw_total_title(100, 8);
    mb_result_draw_table(0, RESULT_VIEW_NEW_TOTAL);
    mb_battle_anim_wall();

    /* the total stays for 60 steps, then the most wins are looked up */
    if (timer < 60)
    {
        timer++;
        gMb.game->timer = timer;
    }
    else
    {
        u8 i;
        u8 most;

        gMb.game->timer = 0;
        most = 0;

        /* the highest number of wins of all players */
        for (i = 0; i <= gMb.game->playerMax; i++)
        {
            if (most < gMb.game->wins[i])
                most = gMb.game->wins[i];
        }

        /* below the win limit the next round comes, otherwise the champion */
        if (most < BATTLE_WINS_MAX)
            gMb.phase++;
        else
            gMb.phase += 2;
    }
}

/* One of the players starts the next round. */
void mb_battle_press_start(void)
{
    struct MbBattleResult *result = gMb.game->result;
    u16 keys;
    u8 i;

    mb_draw_total_title(100, 8);
    mb_result_draw_table(0, RESULT_VIEW_LOCAL_BLINK);
    mb_battle_anim_wall();
    if (gMb.frameCounter & 0x10)
        mb_result_draw_press_start(76);

    keys = 0;
    for (i = 0; i <= gMb.game->playerMax; i++)
        keys |= gMb.playerKeys[i][KEYS_PRESSED];

    if (keys & (A_BUTTON | START_BUTTON))
    {
        m4a_song_start(SONG_CONFIRM);
        mb_heap_free(&gMb.heap, gMb.game->stageTitle);
        gMb.game->stageTitle = NULL;
        mb_heap_free(&gMb.heap, result);
        gMb.game->result = NULL;
        gMb.bldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
        gMb.phase = BATTLE_NEXT_ROUND;
    }
}

void mb_battle_champion(void)
{
    struct MbBattleResult *result = gMb.game->result;

    mb_draw_total_title(100, 8);
    mb_result_draw_table(0, RESULT_VIEW_NEW_TOTAL);
    mb_battle_anim_wall();

    if (result->winner == gMb.game->localPlayer)
        m4a_song_start(SONG_CHAMPION);
    else
        m4a_song_start(SONG_ROUND_LOST);

    gMb.game->timer = 0;
    gMb.phase++;
}

/* The champion cheers for four seconds, then one of the players starts a new battle. */
void mb_battle_try_again(void)
{
    struct MbBattleResult *result = gMb.game->result;
    u16 timer = gMb.game->timer;
    u16 keys;
    u8 i;

    mb_draw_total_title(100, 8);
    mb_result_draw_table(0, RESULT_VIEW_CHAMPION);
    mb_battle_anim_wall();

    /* the try again text blinks */
    if (gMb.frameCounter & 8)
        mb_result_draw_try_again(84);

    /* the champion cheers for 240 steps, then A or Start starts the next battle */
    if (timer < 240)
    {
        timer++;
        gMb.game->timer = timer;
        return;
    }

    keys = 0;
    for (i = 0; i <= gMb.game->playerMax; i++)
        keys |= gMb.playerKeys[i][KEYS_PRESSED];

    /* A or Start: the result and the stage title are freed and the screen darkens */
    if (keys & (A_BUTTON | START_BUTTON))
    {
        m4a_song_start(SONG_CONFIRM);
        mb_heap_free(&gMb.heap, gMb.game->stageTitle);
        gMb.game->stageTitle = NULL;
        mb_heap_free(&gMb.heap, result);
        gMb.game->result = NULL;
        gMb.bldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
        gMb.phase = BATTLE_NEXT_ROUND;
    }
}
