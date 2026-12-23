/* The menu of the pause */

#include "mario_bros/battle_result.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/panel_draw.h"
#include "mario_bros/pause.h"
#include "mario_bros/roller.h"
#include "mario_bros/song.h"

#define PAUSE_CURSOR_TILE 0x251
#define WINS_DIGIT_TILE 0x320
#define WINS_SLASH_TILE 0x9C

/* Three decimal digits, 4 bits each */
u32 mb_byte_to_bcd(u8 number)
{
    u16 bcd = 0;

    while (number >= 100)
    {
        number -= 100;
        bcd += 0x100;
    }
    while (number >= 10)
    {
        number -= 10;
        bcd += 0x10;
    }
    bcd += number;
    return bcd;
}

/* "CONTINUE" and "QUIT", or "START OVER" for more than one player. In a battle also the wins of every player. */
void mb_pause_menu(u16 keys)
{
    u8 pause = gMb.pause;
    struct MbSprite sprite;
    u16 wins;
    u8 i;
    u8 j;

    if ((pause == PAUSE_CONTINUE && (keys & (DPAD_DOWN | SELECT_BUTTON))) ||
        (pause == PAUSE_QUIT && (keys & (DPAD_UP | SELECT_BUTTON))))
    {
        pause++;
        if (pause > PAUSE_QUIT)
            pause = PAUSE_CONTINUE;
        m4a_song_start(SONG_CURSOR);
    }
    gMb.pause = pause;

    sprite.shape = 2;
    sprite.hFlip = FALSE;
    sprite.vFlip = FALSE;
    sprite.priority = 0;
    sprite.objMode = 0;
    sprite.size = 0;
    sprite.palette = 6;
    mb_draw_hud_row(25, 88, 48);
    sprite.shape = 0;
    sprite.palette = 9;
    sprite.y = 76;
    for (i = 0; i < 8; i++)
    {
        sprite.x = gPauseContinueX[i];
        sprite.tile = gPauseContinueTiles[i];
        gMb.game->drawSprite(&sprite);
    }
    if (gMbGameKind == GAME_CLASSIC && gMb.game->playerMax == 0)
    {
        sprite.y = 92;
        for (i = 0; i < 5; i++)
        {
            sprite.x = gPauseQuitX[i];
            sprite.tile = gPauseQuitTiles[i];
            gMb.game->drawSprite(&sprite);
        }
    }
    else
    {
        sprite.y = 92;
        for (i = 0; i < 9; i++)
        {
            sprite.x = gPauseStartOverX[i];
            sprite.tile = gPauseStartOverTiles[i];
            gMb.game->drawSprite(&sprite);
        }
    }
    sprite.y = (pause - 1) * 16 + 76;
    sprite.x = 74;
    sprite.tile = PAUSE_CURSOR_TILE;
    sprite.palette = 8;
    gMb.game->drawSprite(&sprite);

    if (gMbGameKind == GAME_BATTLE)
    {
        sprite.shape = 2;
        sprite.palette = 6;
        for (i = 0; i <= gMb.game->playerMax; i++)
        {
            sprite.x = gPauseWinsPlaces[i][0];
            sprite.y = gPauseWinsPlaces[i][1];
            sprite.shape = 2;
            wins = mb_byte_to_bcd(gMb.game->wins[i]);
            sprite.tile = (wins & 0xF) + WINS_DIGIT_TILE;
            gMb.game->drawSprite(&sprite);
            sprite.x += 8;
            sprite.tile = WINS_SLASH_TILE;
            gMb.game->drawSprite(&sprite);
            sprite.x += 8;
            sprite.tile = WINS_DIGIT_TILE + BATTLE_WINS_MAX;
            gMb.game->drawSprite(&sprite);
        }
        sprite.shape = 0;
    }

    sprite.palette = 6;
    sprite.size = 1;
    sprite.y = 64;
    for (i = 0; i < 3; i++, sprite.y += 16)
    {
        for (j = 0, sprite.x = 64; j < PAUSE_BOX_COLUMNS; j++, sprite.x += 16)
        {
            sprite.tile = gPauseBoxTiles[i * PAUSE_BOX_COLUMNS + j];
            if (j != PAUSE_BOX_COLUMNS - 1)
                sprite.hFlip = FALSE;
            else
                sprite.hFlip = TRUE;
            gMb.game->drawSprite(&sprite);
        }
    }
    mb_draw_figures_and_effects();
}
