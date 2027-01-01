/* What is drawn before and after a round: "ROUND n", the coins of the winner, his name, and the table with
 * the faces of all players and the rounds that they have won. */

#include "mario_bros/result_draw.h"
#include "mario_bros/actor.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/battle_result.h"
#include "mario_bros/link_menu.h"
#include "mario_bros/main.h"
#include "mario_bros/panel_draw.h"
#include "mario_bros/pause.h"
#include "mario_bros/player_collision.h"
#include "mario_bros/player_draw.h"
#include "mario_bros/player_states.h"
#include "mario_bros/sprite_list.h"

/* ==========================================================================
 * Titles, coins and the winner
 * ========================================================================== */

/* "PHASE", "ROUND" */
const u16 gStageTitleTiles[2][5] = {
#include "data/mario_bros/result_draw/gStageTitleTiles.inc"
};

/* "TOTAL" */
const u16 gTotalTitleTiles[5] = {
#include "data/mario_bros/result_draw/gTotalTitleTiles.inc"
};

/* a light goes over the coins */
const u16 gCoinFlashTiles[10][5] = {
#include "data/mario_bros/result_draw/gCoinFlashTiles.inc"
};

const u16 gFaceTiles[4] = {
#include "data/mario_bros/result_draw/gFaceTiles.inc"
};

/* "PRESS START" */
const u16 gResultPressStartTiles[10] = {
#include "data/mario_bros/result_draw/gResultPressStartTiles.inc"
};

const u16 gUnusedLabelTiles[5] = {
#include "data/mario_bros/result_draw/gUnusedLabelTiles.inc"
};

/* "TRY AGAIN" */
const u16 gTryAgainTiles[8] = {
#include "data/mario_bros/result_draw/gTryAgainTiles.inc"
};

const u16 gTryAgainX[8] = {
#include "data/mario_bros/result_draw/gTryAgainX.inc"
};

/* by the number of players - 1 */
const s32 gResultPlayerX[4][4] = {
#include "data/mario_bros/result_draw/gResultPlayerX.inc"
};

const u8 gIWonPalettes[10] = {
#include "data/mario_bros/result_draw/gIWonPalettes.inc"
};

/* "I WON !" */
const u16 gIWonTiles[6] = {
#include "data/mario_bros/result_draw/gIWonTiles.inc"
};

/* "I LOST..." */
const u16 gILostTiles[7] = {
#include "data/mario_bros/result_draw/gILostTiles.inc"
};

/* "PHASE n", in a battle "ROUND n". In the first 24 frames every character is a dot that grows. */
void mb_draw_stage_title(u16 age, s32 x, s32 y)
{
    struct MbSprite sprite;
    u8 i;
    s32 started = false;
    struct MbStageTitle *title = gMb.game->stageTitle;
    u8 word;

    if (y > 160)
        return;

    sprite.y = y - 1;
    sprite.shape = OAM_SHAPE_TALL;

    if (age <= 16)
        sprite.tile = RESULT_TILE_SMALL_DOT;
    else if (age <= 24)
        sprite.tile = RESULT_TILE_BIG_DOT;

    sprite.hFlip = false;
    sprite.vFlip = false;
    sprite.palette = 6;
    sprite.priority = 0;
    sprite.objMode = 0;
    sprite.size = 0;
    word = 0;

    /* a battle says ROUND, the other games say PHASE */
    if (gMbGameKind == GAME_BATTLE)
        word = 1;

    /* the five letters of the word: dots until frame 24 */
    for (i = 0; i < 5; i++)
    {
        sprite.x = x;
        if (age > 24)
            sprite.tile = gStageTitleTiles[word][i];

        gMb.game->drawSprite(&sprite);
        x += 8;
    }

    x += 8;

    /* the digits from the left, without leading zeros */
    if (title->hundreds != 0)
    {
        sprite.x = x;
        if (age > 24)
            sprite.tile = RESULT_TILE_DIGIT + title->hundreds;

        gMb.game->drawSprite(&sprite);
        x += 8;
        started = true;
    }

    /* the tens digit is shown after a hundreds digit or when it is not zero */
    if (started || title->tens != 0)
    {
        sprite.x = x;
        if (age > 24)
            sprite.tile = RESULT_TILE_DIGIT + title->tens;

        gMb.game->drawSprite(&sprite);
    }

    /* the ones digit is always shown, even when it is zero */
    x += 8;
    sprite.x = x;
    if (age > 24)
        sprite.tile = RESULT_TILE_DIGIT + title->ones;

    gMb.game->drawSprite(&sprite);
}

/* "TOTAL" */
void mb_draw_total_title(s32 x, s32 y)
{
    struct MbSprite sprite;
    u8 i;

    if (y > 160)
        return;

    sprite.y = y - 1;
    sprite.shape = OAM_SHAPE_TALL;
    sprite.hFlip = false;
    sprite.vFlip = false;
    sprite.palette = 6;
    sprite.priority = 0;
    sprite.objMode = 0;
    sprite.size = 0;

    for (i = 0; i < 5; i++)
    {
        sprite.x = x;
        sprite.tile = gTotalTitleTiles[i];
        gMb.game->drawSprite(&sprite);
        x += 8;
    }
}

void mb_result_init(void)
{
    struct MbBattleResult *result;
    u8 winner;
    u8 i;
    u16 n;

    if (gMb.game->result == NULL)
        gMb.game->result = mb_heap_alloc(&gMb.heap, sizeof(struct MbBattleResult));

    result = gMb.game->result;
    winner = 0;
    while (gMb.game->winners != gFigureMaskTable[winner])
        winner++;

    result->winner = winner;
    result->flashTimer = 0;
    result->flashFrame = 0;
    n = 0x800;

    for (i = 0; i < 7; i++)
    {
        result->unused16[i] = n;
        n += 0x100;
    }
}

/* The coins of all players at the upper edge of the screen */
void mb_result_draw_coins(void)
{
    u8 player;

    for (player = 0; player <= gMb.game->playerMax; player++)
    {
        u8 i;
        u16 *map = gMeterTilemaps[player];
        struct MbPlayer *p = gMb.players[player];

        for (i = 0; i < p->coins; i++)
            *map++ = METER_TILE_COIN;
    }
}

/* A light goes over the five coins of the winner. */
void mb_result_flash_coins(void)
{
    struct MbBattleResult *result = gMb.game->result;
    u8 frame = result->flashFrame;
    u16 timer = result->flashTimer;

    if (gMb.game->winners != 0)
    {
        u8 winner;

        /* the winner's number: the player whose bit is in the winners mask */
        winner = 0;
        while (gMb.game->winners != gFigureMaskTable[winner])
            winner++;

        if (gMb.players[winner]->coins >= METER_COINS)
        {
            u16 *map;
            u8 i;

            map = gMeterTilemaps[winner];

            timer++;

            /* every fifth tick the light moves on to its next of ten frames */
            if (timer > 4)
            {
                timer = 0;
                frame++;
                if (frame > 9)
                    frame = 0;
            }

            result->flashTimer = timer;
            result->flashFrame = frame;

            /* the five coins of the meter get the tiles of this frame */
            for (i = 0; i < METER_COINS; i++)
                *map++ = gCoinFlashTiles[frame][i];
        }
    }
}

/* "Pn WINS!": P, the number, W, IN, the two parts of S, and the exclamation mark */
void mb_result_draw_winner(s32 x, s32 y)
{
    struct MbSprite sprite;
    u8 winner = gMb.game->result->winner;
    s32 numberX;

    sprite.y = y;
    sprite.hFlip = false;
    sprite.vFlip = false;
    sprite.palette = winner;
    sprite.priority = 0;
    sprite.objMode = 0;

    /* the sign behind the text: one big square sprite */
    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.size = 1;
    sprite.x = x;
    sprite.tile = 0x2F3;
    gMb.game->drawSprite(&sprite);

    /* the winner's number, at its own place on the sign */
    numberX = x + gSignNumberX[winner];
    sprite.x = numberX;
    sprite.tile = gWinnerNumberTiles[winner];
    gMb.game->drawSprite(&sprite);

    sprite.palette = winner;
    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.size = 1;

    /* the word after the number, from left to right */
    x = numberX + 20;
    sprite.x = x;
    sprite.tile = 0x164;
    gMb.game->drawSprite(&sprite);
    sprite.x += 16;
    sprite.tile = 0x166;
    gMb.game->drawSprite(&sprite);

    /* the last part of the word, in tall sprites */
    sprite.shape = OAM_SHAPE_TALL;
    sprite.x += 16;
    sprite.size = 0;
    sprite.tile = 0x223;
    gMb.game->drawSprite(&sprite);

    sprite.x += 8;
    sprite.tile = 0x1AA;
    gMb.game->drawSprite(&sprite);
    sprite.x += 7;
    sprite.tile = 0x1E8;
    gMb.game->drawSprite(&sprite);
}

/* ==========================================================================
 * Faces and boxes
 * ========================================================================== */

/* The face of a player, with four tears around it if he cries */
void mb_draw_face(s32 x, s32 y, u8 face, s32 palette, u8 affineMode)
{
    struct MbSprite sprite;
    u16 scale = gMb.game->result->iconScale;
    struct MbOam *oam = &gMb.oam[0];

    /* the face is zoomed by the result's scale; sprites 0 and 3 both get it */
    oam->affineParam = scale;
    oam = &gMb.oam[3];
    oam->affineParam = scale;

    sprite.x = x;
    sprite.y = y;
    sprite.palette = palette;
    sprite.tile = gFaceTiles[face];
    sprite.priority = 0;
    sprite.objMode = 0;
    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.size = 2;
    mb_sprite_add_affine(&sprite, affineMode, 0);

    if (face == FACE_CRY)
    {
        /* four tears, each one a sprite of its own, round the face */
        sprite.palette = 11;
        sprite.x = x + 24;
        sprite.y = y + 27;
        sprite.tile = RESULT_TILE_TEAR_3;
        sprite.size = 0;
        mb_sprite_add_affine(&sprite, affineMode, 0);

        sprite.x = x + 18;
        sprite.y = y + 31;
        sprite.tile = RESULT_TILE_TEAR_2;
        sprite.size = 0;
        mb_sprite_add_affine(&sprite, affineMode, 0);

        sprite.x = x + 28;
        sprite.y = y + 19;
        sprite.tile = RESULT_TILE_TEAR_4;
        mb_sprite_add_affine(&sprite, affineMode, 0);
        sprite.x = x + 12;
        sprite.y = y + 31;
        sprite.tile = RESULT_TILE_TEAR_1;
        mb_sprite_add_affine(&sprite, affineMode, 0);
    }
}

/* The layers go back to the top, a few pixels in every frame. */
void mb_result_scroll_home(void)
{
    s16 y1 = gMb.scroll[1].y;
    s16 y2 = gMb.scroll[2].y;
    s16 y3 = gMb.scroll[3].y;

    /* the first layer goes back up by four pixels each frame, and stops at the top */
    if (y1 != 0)
    {
        y1 -= 4;
        if (y1 < 0)
            y1 = 0;
    }

    gMb.scroll[1].y = y1;

    /* the second layer goes back more slowly, two pixels a frame */
    if (y2 != 0)
    {
        y2 -= 2;
        if (y2 < 0)
            y2 = 0;
    }

    gMb.scroll[2].y = y2;

    if (y3 != 0)
    {
        y3 -= 4;
        if (y3 < 0)
            y3 = 0;
    }

    gMb.scroll[3].y = y3;
}

/* Never called: "PP" between the corner marks */
void mb_draw_framed_number(s32 x, s32 y)
{
    struct MbSprite sprite;

    /* the frame has four corner tiles; this is the top left one */
    sprite.x = x;
    sprite.y = y;
    sprite.hFlip = false;
    sprite.vFlip = false;
    sprite.palette = 6;
    sprite.tile = RESULT_TILE_CORNER_TOP;
    sprite.priority = 0;
    sprite.objMode = 0;

    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.size = 0;
    gMb.game->drawSprite(&sprite);
    sprite.y = y + 8;
    sprite.tile = RESULT_TILE_CORNER_BOTTOM;
    gMb.game->drawSprite(&sprite);

    /* the right corners are the left ones mirrored */
    sprite.x = x + 24;
    sprite.y = y;
    sprite.hFlip = true;
    sprite.tile = RESULT_TILE_CORNER_TOP;
    gMb.game->drawSprite(&sprite);

    sprite.y = y + 8;
    sprite.tile = RESULT_TILE_CORNER_BOTTOM;
    gMb.game->drawSprite(&sprite);

    /* the two P letters are tall, in palette 11 */
    sprite.palette = 11;
    sprite.x = x + 8;
    sprite.y = y;
    sprite.hFlip = false;
    sprite.vFlip = false;
    sprite.shape = OAM_SHAPE_TALL;
    sprite.tile = RESULT_TILE_P;
    gMb.game->drawSprite(&sprite);

    sprite.x = x + 16;
    sprite.tile = RESULT_TILE_P;
    gMb.game->drawSprite(&sprite);
}

/* A frame around columns x rows tiles at a place of a tilemap */
void mb_draw_box(u16 *map, u8 columns, u8 rows, u8 palette)
{
    u16 *line = map;
    u8 i;

    *map++ = 0xA4 | TILEMAP_PALETTE(palette);

    /* the top edge: the edge tiles between the two corners */
    for (i = 0; i < columns; i++)
        *map++ = 0x6A | TILEMAP_PALETTE(palette);

    *map = 0xA5 | TILEMAP_PALETTE(palette);
    map = line + 32;
    line = map;
    *map = 0xA4 | TILEMAP_PALETTE(palette);

    for (i = 0; i < rows; i++)
    {
        u8 j;

        *map++ = 0x7F | TILEMAP_PALETTE(palette);

        /* the inside tiles of the row, between its two sides */
        for (j = 0; j < columns; j++)
            *map++ = 0x13F | TILEMAP_PALETTE(palette);

        *map = 0x8F | TILEMAP_PALETTE(palette);
        line += 32;
        map = line;
    }

    *map++ = 0xB4 | TILEMAP_PALETTE(palette);

    /* the bottom edge: the edge tiles between the two corners */
    for (i = 0; i < columns; i++)
        *map++ = 0x6B | TILEMAP_PALETTE(palette);

    *map = 0xB5 | TILEMAP_PALETTE(palette);
}

/* A box for the face of every player */
void mb_result_draw_boxes(void)
{
    u16 *map = BG_MAP(19);

    if (gMb.game->playerMax == 1)
    {
        mb_draw_box(map + 4 * 32 + 6, 5, 11, 4);
        mb_draw_box(map + 4 * 32 + 17, 5, 11, 6);
    }
    else if (gMb.game->playerMax == 2)
    {
        mb_draw_box(map + 4 * 32 + 3, 5, 11, 4);
        mb_draw_box(map + 4 * 32 + 12, 5, 11, 14);
        mb_draw_box(map + 4 * 32 + 21, 5, 11, 6);
    }
    else if (gMb.game->playerMax == 3)
    {
        mb_draw_box(map + 4 * 32 + 1, 5, 11, 4);
        mb_draw_box(map + 4 * 32 + 8, 5, 11, 14);
        mb_draw_box(map + 4 * 32 + 15, 5, 11, 15);
        mb_draw_box(map + 4 * 32 + 22, 5, 11, 6);
    }

    gMb.palRequest = PAL_REQUEST_OBJ;
}

/* ==========================================================================
 * Press Start and try again
 * ========================================================================== */

/* "PRESS START" */
void mb_result_draw_press_start(s32 x)
{
    struct MbSprite sprite;
    u8 i;

    sprite.y = 144;
    sprite.hFlip = false;
    sprite.vFlip = false;
    sprite.palette = 9;

    /* the classic game has another colour for the words */
    if (gMbGameKind == GAME_CLASSIC)
        sprite.palette = 15;

    sprite.priority = 0;
    sprite.objMode = 0;
    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.size = 0;

    for (i = 0; i < 5; i++)
    {
        sprite.x = x;
        sprite.tile = gResultPressStartTiles[i];
        gMb.game->drawSprite(&sprite);
        x += 8;
    }

    /* a space between the two words */
    x += 8;

    for (; i < 10; i++)
    {
        sprite.x = x;
        sprite.tile = gResultPressStartTiles[i];
        gMb.game->drawSprite(&sprite);
        x += 8;
    }
}

/* Never called: one tile above a row of four */
void mb_draw_unused_label(s32 x)
{
    struct MbSprite sprite;
    u8 i;

    sprite.y = 136;
    sprite.hFlip = false;
    sprite.vFlip = false;
    sprite.palette = 9;
    sprite.priority = 0;
    sprite.objMode = 0;
    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.size = 0;

    sprite.x = x + 8;
    sprite.tile = gUnusedLabelTiles[0];
    gMb.game->drawSprite(&sprite);
    sprite.y = 144;

    for (i = 1; i < 5; i++)
    {
        sprite.x = x;
        sprite.tile = gUnusedLabelTiles[i];
        gMb.game->drawSprite(&sprite);
        x += 8;
    }
}

/* "TRY AGAIN" */
void mb_result_draw_try_again(s32 x)
{
    struct MbSprite sprite;
    u8 i;

    sprite.hFlip = false;
    sprite.vFlip = false;
    sprite.palette = 9;
    sprite.priority = 0;
    sprite.objMode = 0;
    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.size = 0;
    sprite.y = 144;

    for (i = 0; i < 8; i++)
    {
        sprite.x = x + gTryAgainX[i];
        sprite.tile = gTryAgainTiles[i];
        gMb.game->drawSprite(&sprite);
    }
}

void mb_result_count_win(void)
{
    u8 winner = gMb.game->result->winner;
    u8 wins = gMb.game->wins[winner] + 1;

    if (wins > 98)
        wins = 99;
    gMb.game->wins[winner] = wins;
}

/* ==========================================================================
 * Wins and the table
 * ========================================================================== */

/* A white star with jagged edges behind the wins of the champion */
void mb_draw_burst(s32 x, s32 y)
{
    struct MbSprite sprite;

    sprite.priority = 0;
    sprite.objMode = 0;
    sprite.size = 0;
    sprite.palette = 0;
    sprite.shape = OAM_SHAPE_TALL;
    sprite.hFlip = false;
    sprite.vFlip = false;

    /* the star: the corners first, then the edges, then the middle */
    sprite.x = x;
    sprite.y = y;
    sprite.tile = RESULT_TILE_BURST_LEFT_TOP;
    gMb.game->drawSprite(&sprite);
    sprite.y = y + 16;
    sprite.tile = RESULT_TILE_BURST_LEFT_BOTTOM;
    gMb.game->drawSprite(&sprite);

    sprite.hFlip = true;
    sprite.vFlip = true;
    sprite.x = x + 32;
    sprite.y = y;
    sprite.tile = RESULT_TILE_BURST_LEFT_BOTTOM;
    gMb.game->drawSprite(&sprite);

    sprite.y = y + 16;
    sprite.tile = RESULT_TILE_BURST_LEFT_TOP;
    gMb.game->drawSprite(&sprite);

    /* the points of the star: the edges between the corners */
    sprite.shape = OAM_SHAPE_WIDE;
    sprite.hFlip = false;
    sprite.vFlip = false;
    sprite.x = x + 8;
    sprite.y = y;
    sprite.tile = RESULT_TILE_BURST_EDGE;
    gMb.game->drawSprite(&sprite);

    sprite.hFlip = true;
    sprite.vFlip = true;
    sprite.x = x + 16;
    sprite.y = y + 24;
    sprite.tile = RESULT_TILE_BURST_EDGE;
    gMb.game->drawSprite(&sprite);

    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.hFlip = true;
    sprite.vFlip = false;
    sprite.x = x + 24;
    sprite.y = y;
    sprite.tile = RESULT_TILE_BURST_EDGE;
    gMb.game->drawSprite(&sprite);

    sprite.hFlip = false;
    sprite.vFlip = true;
    sprite.x = x + 8;
    sprite.y = y + 24;
    sprite.tile = RESULT_TILE_BURST_EDGE;
    gMb.game->drawSprite(&sprite);

    /* the middle: six sprites of the same tile */
    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.hFlip = false;
    sprite.vFlip = false;
    sprite.x = x + 8;
    sprite.y = y + 8;
    sprite.tile = RESULT_TILE_BURST_INSIDE;

    gMb.game->drawSprite(&sprite);
    sprite.x = x + 16;
    sprite.y = y + 8;
    gMb.game->drawSprite(&sprite);

    sprite.x = x + 24;
    sprite.y = y + 8;
    gMb.game->drawSprite(&sprite);
    sprite.x = x + 8;
    sprite.y = y + 16;
    gMb.game->drawSprite(&sprite);

    sprite.x = x + 16;
    sprite.y = y + 16;
    gMb.game->drawSprite(&sprite);
    sprite.x = x + 24;
    sprite.y = y + 16;
    gMb.game->drawSprite(&sprite);
}

/* "Pn" below the face of a player */
void mb_draw_face_number(s32 x, s32 y, u8 player)
{
    struct MbSprite sprite;

    sprite.hFlip = false;
    sprite.vFlip = false;
    sprite.priority = 0;
    sprite.objMode = 0;
    sprite.x = x;
    sprite.y = y;

    sprite.shape = OAM_SHAPE_TALL;
    sprite.size = 0;
    sprite.palette = 11;
    sprite.tile = RESULT_TILE_P;
    gMb.game->drawSprite(&sprite);

    x += 8;
    sprite.x = x;
    sprite.tile = gFaceNumberTiles[player];
    gMb.game->drawSprite(&sprite);
}

/* "n/5": the rounds that a player has won. The number of the winner shrinks to a dot before it changes. */
void mb_draw_wins(s32 x, s32 y, u8 view, u8 player)
{
    struct MbSprite sprite;

    /* the wins are shown only in the later views */
    if (view < RESULT_VIEW_TOTAL)
        return;

    sprite.shape = OAM_SHAPE_TALL;
    sprite.size = 0;
    sprite.hFlip = false;
    sprite.vFlip = false;
    sprite.priority = 0;
    sprite.objMode = 0;
    sprite.palette = 6;
    sprite.y = y;

    /* in the dot views, the winner's number is a dot instead */
    if (!(view >= RESULT_VIEW_BIG_DOT && view <= RESULT_VIEW_SMALL_DOT) || !(gMb.game->winners >> player & 1))
    {
        u16 bcd = mb_byte_to_bcd(gMb.game->wins[player]);

        /* the wins, then a slash and the maximum of rounds */
        sprite.x = x - 8;
        sprite.tile = (bcd & 0xF) + RESULT_TILE_DIGIT;
        gMb.game->drawSprite(&sprite);

        sprite.x += 8;
        sprite.tile = RESULT_TILE_SLASH;
        gMb.game->drawSprite(&sprite);
        sprite.x += 8;
        sprite.tile = RESULT_TILE_DIGIT + BATTLE_WINS_MAX;
        gMb.game->drawSprite(&sprite);
    }
    else
    {
        /* the dot is big or small, as in the view */
        if (view == RESULT_VIEW_BIG_DOT)
            sprite.tile = RESULT_TILE_BIG_DOT;
        else
            sprite.tile = RESULT_TILE_SMALL_DOT;

        sprite.x = x - 8;
        gMb.game->drawSprite(&sprite);
        sprite.x += 8;
        sprite.tile = RESULT_TILE_SLASH;
        gMb.game->drawSprite(&sprite);

        sprite.x += 8;
        sprite.tile = RESULT_TILE_DIGIT + BATTLE_WINS_MAX;
        gMb.game->drawSprite(&sprite);
    }
}

/* The table with the number, the face and the wins of every player, and corner marks around the number of the
 * player of this console. After a round his face says "DRAW", "YOU WIN" or "YOU LOSE", at the end of the
 * battle "I WON !" or "I LOST...". Winners laugh and losers cry; the champion also shows the V sign, and a
 * star flashes behind his wins. */
void mb_result_draw_table(s32 x, u8 view)
{
    u8 faces[4];
    struct MbSprite sprite;
    s32 y = 40;
    struct MbBattleResult *result = gMb.game->result;
    u8 timer;
    u8 face;
    u8 i;

    /* the number of each player, at the top of his place */
    for (i = 0; i <= gMb.game->playerMax; i++)
        mb_draw_face_number(x + gResultPlayerX[gMb.game->playerMax][i] + 12, y, i);

    for (i = 0; i <= gMb.game->playerMax; i++)
    {
        /* the local player's wins blink in one view */
        if (view != RESULT_VIEW_LOCAL_BLINK || i != gMb.game->localPlayer || (gMb.frameCounter & 0x20))
            mb_draw_wins(x + gResultPlayerX[gMb.game->playerMax][i] + 16, y + 72, view, i);
    }

    sprite.hFlip = false;
    sprite.vFlip = false;
    sprite.priority = 0;
    sprite.objMode = 0;

    /* the winners smile, the others are hidden for now */
    for (i = 0; i <= gMb.game->playerMax; i++)
    {
        if (!(gMb.game->winners >> i & 1))
            faces[i] = FACE_HIDDEN;
        else
            faces[i] = FACE_SMILE;
    }

    /* after a round the faces react: their pictures change with the timers */
    if (view == RESULT_VIEW_REACT || view == RESULT_VIEW_CHAMPION)
    {
        for (i = 0; i <= gMb.game->playerMax; i++)
        {
            u8 frame;
            u8 palette;

            timer = result->frameTimers[i];

            frame = result->frames[i];
            timer++;

            /* winners and losers have different timings for their pictures */
            if (timer >= (faces[i] != FACE_SMILE ? gLoserFaceDurations : gWinnerFaceDurations)[frame])
            {
                timer = 0;
                frame = (frame + 1) & 3;
            }

            face = faces[i] + (frame & 1);
            palette = i;

            /* the champion view: a V sign, scaled unless the face smiles */
            if (face <= FACE_LAUGH && view == RESULT_VIEW_CHAMPION)
            {
                u16 scale = 0x100;
                struct MbOam *oam;

                sprite.y = y + 44;

                if (face != FACE_SMILE)
                {
                    scale = 0xE0;
                    sprite.y = y + 47;
                }

                sprite.x = x + gResultPlayerX[gMb.game->playerMax][i] - 12;
                sprite.palette = 0;
                sprite.tile = RESULT_TILE_V_SIGN;
                sprite.priority = 0;
                sprite.objMode = 0;
                sprite.shape = OAM_SHAPE_SQUARE;
                sprite.size = 1;
                mb_sprite_add_affine(&sprite, 3, 31);

                oam = &gMb.oam[124];
                oam->affineParam = scale;
                oam = &gMb.oam[127];
                oam->affineParam = scale;
            }

            if (view == RESULT_VIEW_CHAMPION && faces[i] == FACE_HIDDEN)
                palette = 15;
            mb_draw_face(x + gResultPlayerX[gMb.game->playerMax][i] + 4, y + 36, face, palette, 0);
            result->frameTimers[i] = timer;
            result->frames[i] = frame;
        }
    }
    else if ((view >= RESULT_VIEW_TOTAL_SLIDE && view <= RESULT_VIEW_NEW_TOTAL) ||
             view == RESULT_VIEW_LOCAL_BLINK)
    {
        for (i = 0; i <= gMb.game->playerMax; i++)
            mb_draw_face(x + gResultPlayerX[gMb.game->playerMax][i] + 4, y + 36, FACE_SMILE, i, 0);
    }
    else
    {
        for (i = 0; i <= gMb.game->playerMax; i++)
        {
            face = faces[i];
            mb_draw_face(x + gResultPlayerX[gMb.game->playerMax][i] + 4, y + 36, face, i, 0);
        }
    }

    /* under the face: DRAW when nobody won, otherwise YOU LOSE or YOU WIN */
    if (view == RESULT_VIEW_REACT)
    {
        u8 j;

        sprite.priority = 0;
        sprite.objMode = 0;
        sprite.shape = OAM_SHAPE_SQUARE;
        sprite.y = y + 18;
        sprite.palette = gMb.game->localPlayer;
        sprite.size = 1;

        if (gMb.game->winners == 0)
        {
            sprite.x = x + gResultPlayerX[gMb.game->playerMax][gMb.game->localPlayer] - 4;

            for (j = 0; j < 3; j++)
            {
                sprite.tile = gDrawTiles[j];
                gMb.game->drawSprite(&sprite);
                sprite.x += 16;
            }
        }
        else if (!(gMb.game->winners >> gMb.game->localPlayer & 1))
        {
            s32 left = x + gResultPlayerX[gMb.game->playerMax][gMb.game->localPlayer];

            /* the text sits over the local player's place; with four players it moves */
            sprite.x = left - 23;

            if (gMb.game->playerMax == 3)
            {
                if (gMb.game->localPlayer == 0)
                    sprite.x = left - 16;
                else if (gMb.game->localPlayer == 1)
                    sprite.x = left - 28;
            }

            for (j = 0; j < 5; j++)
            {
                sprite.tile = gYouLoseTiles[j];
                gMb.game->drawSprite(&sprite);
                sprite.x += 16;
                if (j == 1)
                    sprite.x += 6;
            }
        }
        else
        {
            sprite.x = x + gResultPlayerX[gMb.game->playerMax][gMb.game->localPlayer] - 14;

            for (j = 0; j < 4; j++)
            {
                sprite.tile = gYouWinTiles[j];
                gMb.game->drawSprite(&sprite);
                sprite.x += 16;
                if (j == 1)
                    sprite.x += 6;
            }
        }
    }
    else if (view == RESULT_VIEW_CHAMPION)
    {
        sprite.priority = 0;
        sprite.objMode = 0;
        sprite.shape = OAM_SHAPE_SQUARE;
        sprite.y = y + 18;

        /* the local player lost the battle: the text reads I LOST */
        if (!(gMb.game->winners >> gMb.game->localPlayer & 1))
        {
            sprite.x = x + gResultPlayerX[gMb.game->playerMax][gMb.game->localPlayer] - 21;

            if (sprite.x < 0)
                sprite.x = 0;
            else if (sprite.x > 156)
                sprite.x = 156;

            sprite.shape = OAM_SHAPE_TALL;
            sprite.size = 0;
            sprite.palette = 5;
            sprite.tile = gILostTiles[0];
            gMb.game->drawSprite(&sprite);

            sprite.shape = OAM_SHAPE_SQUARE;
            sprite.size = 1;
            sprite.x += 12;
            sprite.tile = gILostTiles[1];
            gMb.game->drawSprite(&sprite);

            sprite.x += 16;
            sprite.tile = gILostTiles[2];
            gMb.game->drawSprite(&sprite);
            sprite.x += 16;
            sprite.tile = gILostTiles[3];
            gMb.game->drawSprite(&sprite);

            sprite.x += 16;
            sprite.y += 8;
            sprite.size = 0;
            sprite.tile = gILostTiles[4];
            gMb.game->drawSprite(&sprite);

            sprite.x += 8;
            sprite.tile = gILostTiles[5];
            gMb.game->drawSprite(&sprite);
            sprite.x += 8;
            sprite.tile = gILostTiles[6];
            gMb.game->drawSprite(&sprite);
        }
        else
        {
            u8 step = result->championTimer;

            /* the palette of I WON changes every other frame, in ten steps */
            if (!(gMb.frameCounter & 1))
            {
                step++;
                if (step > 9)
                    step = 0;
            }

            result->championTimer = step;
            sprite.palette = gIWonPalettes[step];
            sprite.x = x + gResultPlayerX[gMb.game->playerMax][gMb.game->localPlayer] - 14;

            if (sprite.x < 0)
                sprite.x = 0;
            else if (sprite.x > 174)
                sprite.x = 174;

            sprite.shape = OAM_SHAPE_TALL;
            sprite.size = 0;
            sprite.tile = gIWonTiles[0];
            gMb.game->drawSprite(&sprite);
            sprite.x += 14;
            sprite.tile = gIWonTiles[1];

            gMb.game->drawSprite(&sprite);
            sprite.x += 8;
            sprite.tile = gIWonTiles[2];
            gMb.game->drawSprite(&sprite);

            sprite.x += 7;
            sprite.shape = OAM_SHAPE_SQUARE;
            sprite.size = 1;
            sprite.tile = gIWonTiles[3];
            gMb.game->drawSprite(&sprite);

            sprite.x += 16;
            sprite.shape = OAM_SHAPE_TALL;
            sprite.size = 0;
            sprite.tile = gIWonTiles[4];
            gMb.game->drawSprite(&sprite);

            sprite.x += 13;
            sprite.tile = gIWonTiles[5];
            gMb.game->drawSprite(&sprite);
        }
    }

    /* the stars behind the champions blink: on for ten of every twenty frames */
    if (view == RESULT_VIEW_CHAMPION && gMb.game->winners != 0)
    {
        timer = result->blinkTimer;
        timer++;
        if (timer > 20)
            timer = 0;

        for (i = 0; i <= gMb.game->playerMax; i++)
        {
            if ((gMb.game->winners >> i & 1) && timer < 10)
                mb_draw_burst(x + gResultPlayerX[gMb.game->playerMax][i], 104);
        }

        result->blinkTimer = timer;
    }

    /* the corner marks around the local player's number */
    if (view != RESULT_VIEW_LOCAL_BLINK || (gMb.frameCounter & 0x20))
    {
        sprite.x = x + gResultPlayerX[gMb.game->playerMax][gMb.game->localPlayer] + 4;
        sprite.y = y;
        sprite.shape = OAM_SHAPE_SQUARE;
        sprite.size = 0;
        sprite.palette = 6;
        sprite.tile = RESULT_TILE_CORNER_TOP;

        gMb.game->drawSprite(&sprite);
        sprite.y = y + 8;
        sprite.tile = RESULT_TILE_CORNER_BOTTOM;
        gMb.game->drawSprite(&sprite);

        sprite.x += 24;
        sprite.y = y;
        sprite.hFlip = true;
        sprite.tile = RESULT_TILE_CORNER_TOP;
        gMb.game->drawSprite(&sprite);

        sprite.y = y + 8;
        sprite.tile = RESULT_TILE_CORNER_BOTTOM;
        gMb.game->drawSprite(&sprite);
    }
}

void mb_result_nop(void) {}

/* The players and the actors of a round while its title or its end is shown */
void mb_draw_field(void)
{
    u8 i;

    mb_effects_update();
    mb_players_draw_caps();

    for (i = 0; i < PLAYER_COUNT; i++)
    {
        struct MbPlayer *player;

        player = gMb.players[i];
        if (player->state != PLAYER_NONE)
        {
            if (player->pose == POSE_FRONT)
            {
                s32 x = (player->x >> 8) - gMb.scroll[1].x;
                s32 y = player->y >> 8;
                s32 top = gMb.scroll[1].y - 32;

                mb_draw_platform(x, y - top, gPlatformTiles[player->frame]);
            }

            gMb.game->drawPlayer(player);
            mb_player_draw_lives(player);
            mb_player_draw_messages(player);
        }
    }

    mb_update_actors();
}
