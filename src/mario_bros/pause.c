/* The menu of the pause */

#include "mario_bros/battle_result.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/pause.h"
#include "mario_bros/result_draw.h"
#include "mario_bros/song.h"

#define PAUSE_CURSOR_TILE 0x251

/* the letters of "CONTINUE", "QUIT" and "START OVER" */
const u16 gPauseContinueTiles[8] = {
#include "data/mario_bros/pause/gPauseContinueTiles.inc"
};

const u16 gPauseContinueX[8] = {
#include "data/mario_bros/pause/gPauseContinueX.inc"
};

const u16 gPauseQuitTiles[5] = {
#include "data/mario_bros/pause/gPauseQuitTiles.inc"
};

const u16 gPauseQuitX[5] = {
#include "data/mario_bros/pause/gPauseQuitX.inc"
};

const u16 gPauseStartOverTiles[9] = {
#include "data/mario_bros/pause/gPauseStartOverTiles.inc"
};

const u16 gPauseStartOverX[9] = {
#include "data/mario_bros/pause/gPauseStartOverX.inc"
};

/* the box behind the menu, in sprites of 16 x 16 pixels */
const u16 gPauseBoxTiles[3 * PAUSE_BOX_COLUMNS] = {
#include "data/mario_bros/pause/gPauseBoxTiles.inc"
};

/* x and y for every player */
const u16 gPauseWinsPlaces[4][2] = {
#include "data/mario_bros/pause/gPauseWinsPlaces.inc"
};

/* nothing uses it */
const u16 gUnusedBoxEdgeTiles[] = {
#include "data/mario_bros/pause/gUnusedBoxEdgeTiles.inc"
};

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

/* "CONTINUE" and "QUIT", or "START OVER" for more than one player. In a battle also the wins of every
 * player. */
void mb_pause_menu(u16 keys)
{
    u8 pause = gMb.pause;
    struct MbSprite sprite;
    u8 i;

    /* the cursor toggles between the two entries with Down, Up or Select */
    if ((pause == PAUSE_CONTINUE && (keys & (DPAD_DOWN | SELECT_BUTTON))) ||
        (pause == PAUSE_QUIT && (keys & (DPAD_UP | SELECT_BUTTON))))
    {
        pause++;
        if (pause > PAUSE_QUIT)
            pause = PAUSE_CONTINUE;

        m4a_song_start(SONG_CURSOR);
    }

    gMb.pause = pause;

    /* one sprite is reused for every letter and symbol */
    sprite.shape = OAM_SHAPE_TALL;
    sprite.hFlip = false;
    sprite.vFlip = false;
    sprite.priority = 0;
    sprite.objMode = 0;
    sprite.size = 0;
    sprite.palette = 6;

    mb_draw_stage_title(25, 88, 48);
    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.palette = 9;
    sprite.y = 76;

    /* the eight letters of CONTINUE */
    for (i = 0; i < 8; i++)
    {
        sprite.x = gPauseContinueX[i];
        sprite.tile = gPauseContinueTiles[i];
        gMb.game->drawSprite(&sprite);
    }

    /* one player in the classic game gets QUIT; otherwise START OVER */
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

    /* the cursor sits next to the chosen entry */
    sprite.y = (pause - 1) * 16 + 76;
    sprite.x = 74;
    sprite.tile = PAUSE_CURSOR_TILE;
    sprite.palette = 8;
    gMb.game->drawSprite(&sprite);

    /* in a battle: the wins of each player, out of the maximum */
    if (gMbGameKind == GAME_BATTLE)
    {
        sprite.shape = OAM_SHAPE_TALL;
        sprite.palette = 6;

        for (i = 0; i <= gMb.game->playerMax; i++)
        {
            u16 wins;

            sprite.x = gPauseWinsPlaces[i][0];
            sprite.y = gPauseWinsPlaces[i][1];
            sprite.shape = OAM_SHAPE_TALL;

            wins = mb_byte_to_bcd(gMb.game->wins[i]);
            sprite.tile = (wins & 0xF) + RESULT_TILE_DIGIT;
            gMb.game->drawSprite(&sprite);
            sprite.x += 8;
            sprite.tile = RESULT_TILE_SLASH;

            gMb.game->drawSprite(&sprite);
            sprite.x += 8;
            sprite.tile = RESULT_TILE_DIGIT + BATTLE_WINS_MAX;
            gMb.game->drawSprite(&sprite);
        }

        sprite.shape = OAM_SHAPE_SQUARE;
    }

    sprite.palette = 6;
    sprite.size = 1;
    sprite.y = 64;

    /* the box around the menu, row by row */
    for (i = 0; i < 3; i++, sprite.y += 16)
    {
        u8 j;

        for (j = 0, sprite.x = 64; j < PAUSE_BOX_COLUMNS; j++, sprite.x += 16)
        {
            sprite.tile = gPauseBoxTiles[i * PAUSE_BOX_COLUMNS + j];

            /* the last tile of each row is mirrored */
            if (j != PAUSE_BOX_COLUMNS - 1)
                sprite.hFlip = false;
            else
                sprite.hFlip = true;

            gMb.game->drawSprite(&sprite);
        }
    }

    mb_draw_field();
}
