/* The scores and lives of all players in BG0 */

#include "mario_bros/score_panel.h"
#include "mario_bros/main.h"

#define TILE_DIGIT       0x4140
#define TILE_NO_DIGIT    0x4170
#define TILE_TIMES       0x175
#define TILE_PLAYER_ICON 0x7160 /* two tiles for each player */

/* of the score of every player, as offset in the tilemap of BG0 */
const u16 gPanelPlaces[4] = {
#include "data/mario_bros/score_panel/gPanelPlaces.inc"
};

const u16 gDigitTiles[10] = {
#include "data/mario_bros/score_panel/gDigitTiles.inc"
};

/* Every player starts with three lives and no points. */
void mb_reset_players(void)
{
    u8 i;

    for (i = 0; i < PLAYER_COUNT; i++)
    {
        gMb.game->scores[i] = 0;
        gMb.game->lives[i] = 3;
        gMb.game->continueQueue[i] = 0;
    }

    gMb.game->redrawPanel = false;
    gMb.game->playersOver = 0;
}

/* The six digits of number */
void mb_number_to_tiles(u32 number, u16 *tiles)
{
    u16 digits[10];
    u8 digit;

    /* the digit tiles are copied first */
    memcpy(digits, gDigitTiles, sizeof(digits));
    digit = 0;

    /* six digits, from the largest, leading zeros included */
    while (number > 99999)
    {
        digit++;
        number -= 100000;
    }

    tiles[0] = digits[digit];
    digit = 0;

    while (number > 9999)
    {
        digit++;
        number -= 10000;
    }

    tiles[1] = digits[digit];
    digit = 0;

    while (number > 999)
    {
        digit++;
        number -= 1000;
    }

    tiles[2] = digits[digit];
    digit = 0;

    while (number > 99)
    {
        digit++;
        number -= 100;
    }

    tiles[3] = digits[digit];
    digit = 0;

    while (number > 9)
    {
        digit++;
        number -= 10;
    }

    /* the tens and the ones are what is left of the number */
    tiles[4] = digits[digit];
    digit = number;
    tiles[5] = digits[digit];
}

/* Draws the score panel of the classic game again, when it is marked for a redraw. */
void mb_redraw_panel(void)
{
    u16 *tile;
    u8 i;
    u16 place;

    /* the panel is only drawn in the classic game */
    if (gMbGameKind == GAME_BATTLE)
        return;
    if (!gMb.game->redrawPanel)
        return;

    gMb.game->redrawPanel = false;

    /* the score of each player, with the meter and its number */
    for (i = 0; i <= gMb.game->playerMax; i++)
    {
        u8 shown;
        u8 j;
        u16 digits[6];

        tile = BG_MAP(16) + gPanelPlaces[i];
        mb_number_to_tiles(gMb.game->scores[i], digits);
        shown = false;

        /* zeros in front of the score are left out */
        for (j = 0; j < 5; j++)
        {
            if (shown)
            {
                *tile = digits[j];
            }
            else if ((digits[j] & 0x3FF) == (TILE_DIGIT & 0x3FF))
            {
                *tile = TILE_NO_DIGIT;
            }
            else
            {
                *tile = digits[j];
                shown = true;
            }

            tile++;
        }

        *tile = digits[5];
        tile = BG_MAP(16) + gPanelPlaces[i] + 0x44;
        *tile = TILE_METER_P;
        tile = BG_MAP(16) + gPanelPlaces[i] + 0x46;
        *tile = TILE_METER_NUMBER + i;
    }

    /* the frame around the score of the local player */
    place = gPanelPlaces[gMb.game->localPlayer];
    tile = BG_MAP(16) + place - 0x2;
    *tile = TILE_FRAME_LEFT;
    *(u16 *)(BG_MAP(16) + place + 0x3E) = TILE_FRAME_BOTTOM_LEFT;
    *(u16 *)(BG_MAP(16) + place + 0x40) = TILE_FRAME_BOTTOM;
    *(u16 *)(BG_MAP(16) + place + 0x42) = TILE_FRAME_TOP_RIGHT;
    *(u16 *)(BG_MAP(16) + place + 0x48) = TILE_FRAME_TOP_LEFT;

    *(u16 *)(BG_MAP(16) + place + 0x4A) = TILE_FRAME_BOTTOM;
    tile[7] = TILE_FRAME_RIGHT;
    *(u16 *)(BG_MAP(16) + place + 0x4C) = TILE_FRAME_BOTTOM_RIGHT;

    /* in the pause the lives are shown; otherwise the places are cleared */
    for (i = 0; i <= gMb.game->playerMax; i++)
    {
        if (gMb.pause)
        {
            tile = BG_MAP(16) + gPanelPlaces[i] - 0x3E;
            *tile = TILE_PLAYER_ICON + i * 2;
            tile = BG_MAP(16) + gPanelPlaces[i] - 0x3C;
            *tile = TILE_PLAYER_ICON + 1 + i * 2;
            tile = BG_MAP(16) + gPanelPlaces[i] - 0x3A;
            *tile = TILE_TIMES;
            tile = BG_MAP(16) + gPanelPlaces[i] - 0x38;

            /* the tens digit of the lives is shown from ten lives on */
            if (gMb.game->lives[i] > 9)
            {
                *tile = (u8)(gMb.game->lives[i] / 10) + TILE_DIGIT;
                tile = BG_MAP(16) + gPanelPlaces[i] - 0x36;
            }
            else
            {
                *tile = 0;
                tile = BG_MAP(16) + gPanelPlaces[i] - 0x36;
            }

            *tile = (u8)(gMb.game->lives[i] % 10) + TILE_DIGIT;
        }
        else
        {
            tile = BG_MAP(16) + gPanelPlaces[i] - 0x3E;
            *tile = 0;
            tile = BG_MAP(16) + gPanelPlaces[i] - 0x3C;
            *tile = 0;
            tile = BG_MAP(16) + gPanelPlaces[i] - 0x3A;
            *tile = 0;
            tile = BG_MAP(16) + gPanelPlaces[i] - 0x38;
            *tile = 0;
            tile = BG_MAP(16) + gPanelPlaces[i] - 0x36;
            *tile = 0;
        }
    }
}
