/* The scores and lives of all players in BG0 */

#include "mario_bros/score_panel.h"
#include "mario_bros/main.h"

#define TILE_DIGIT       0x4140
#define TILE_NO_DIGIT    0x4170
#define TILE_TIMES       0x175
#define TILE_PLAYER_ICON 0x7160 /* two tiles for each player */

/* The six digits of number */
void mb_number_to_tiles(u32 number, u16 *tiles)
{
    u16 digits[10];
    u8 digit;

    memcpy(digits, gDigitTiles, sizeof(digits));
    digit = 0;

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

    tiles[4] = digits[digit];
    digit = number;
    tiles[5] = digits[digit];
}

void mb_redraw_panel(void)
{
    u16 *tile;
    u8 i;
    u16 place;

    if (gMbGameKind == GAME_BATTLE)
        return;
    if (!gMb.game->redrawPanel)
        return;

    gMb.game->redrawPanel = false;

    for (i = 0; i <= gMb.game->playerMax; i++)
    {
        u8 shown;
        u8 j;
        u16 digits[6];

        tile = BG_MAP(16) + gPanelPlaces[i];
        mb_number_to_tiles(gMb.game->scores[i], digits);
        shown = false;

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
