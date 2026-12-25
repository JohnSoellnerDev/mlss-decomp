/* The scores and lives of all players in BG0 */

#include "mario_bros/score_panel.h"
#include "mario_bros/main.h"

/* A cell of the tilemap, seen from the first digit of a score */
#define PANEL_CELL(place, x, y) (*(u16 *)((u32)BG_MAP(16) + (y) * 0x40 + (x) * 2 + (place)))

/* Sets a cell of the panel */
#define PANEL_PUT(place, x, y, value)    \
    {                                    \
        tile = &PANEL_CELL(place, x, y); \
        *tile = value;                   \
    }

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
    u16 digits[6];
    u16 *tile;
    u8 i;
    u8 j;
    u8 shown;
    u16 place;

    if (gMbGameKind == GAME_BATTLE)
        return;
    if (!gMb.game->redrawPanel)
        return;

    gMb.game->redrawPanel = false;

    for (i = 0; i <= gMb.game->playerMax; i++)
    {
        tile = &PANEL_CELL(gPanelPlaces[i], 0, 0);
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
        PANEL_PUT(gPanelPlaces[i], 2, 1, TILE_METER_P)
        PANEL_PUT(gPanelPlaces[i], 3, 1, TILE_METER_NUMBER + i)
    }

    place = gPanelPlaces[gMb.game->localPlayer];
    PANEL_PUT(place, -1, 0, TILE_FRAME_LEFT)
    PANEL_CELL(place, -1, 1) = TILE_FRAME_BOTTOM_LEFT;
    PANEL_CELL(place, 0, 1) = TILE_FRAME_BOTTOM;
    PANEL_CELL(place, 1, 1) = TILE_FRAME_TOP_RIGHT;
    PANEL_CELL(place, 4, 1) = TILE_FRAME_TOP_LEFT;

    PANEL_CELL(place, 5, 1) = TILE_FRAME_BOTTOM;
    tile[7] = TILE_FRAME_RIGHT;
    PANEL_CELL(place, 6, 1) = TILE_FRAME_BOTTOM_RIGHT;
    for (i = 0; i <= gMb.game->playerMax; i++)
    {
        if (gMb.pause)
        {
            PANEL_PUT(gPanelPlaces[i], 1, -1, TILE_PLAYER_ICON + i * 2)
            PANEL_PUT(gPanelPlaces[i], 2, -1, TILE_PLAYER_ICON + 1 + i * 2)
            PANEL_PUT(gPanelPlaces[i], 3, -1, TILE_TIMES)
            tile = &PANEL_CELL(gPanelPlaces[i], 4, -1);

            if (gMb.game->lives[i] > 9)
            {
                *tile = (u8)(gMb.game->lives[i] / 10) + TILE_DIGIT;
                tile = &PANEL_CELL(gPanelPlaces[i], 5, -1);
            }
            else
            {
                *tile = 0;
                tile = &PANEL_CELL(gPanelPlaces[i], 5, -1);
            }

            *tile = (u8)(gMb.game->lives[i] % 10) + TILE_DIGIT;
        }
        else
        {
            PANEL_PUT(gPanelPlaces[i], 1, -1, 0)
            PANEL_PUT(gPanelPlaces[i], 2, -1, 0)
            PANEL_PUT(gPanelPlaces[i], 3, -1, 0)
            PANEL_PUT(gPanelPlaces[i], 4, -1, 0)
            PANEL_PUT(gPanelPlaces[i], 5, -1, 0)
        }
    }
}
