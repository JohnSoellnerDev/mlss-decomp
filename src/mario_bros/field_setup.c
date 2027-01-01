/* What a stage needs before its cells are loaded: the routines that run in RAM, the background layers and
 * their colours, the picture behind the field of a battle, coins and the places for the coins of the
 * players. */

#include "mario_bros/field_setup.h"
#include "agb/libagbsyscall.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/classic.h"
#include "mario_bros/enemy.h"
#include "mario_bros/link_menu.h"
#include "mario_bros/main.h"
#include "mario_bros/panel_draw.h"
#include "mario_bros/player_collision.h"
#include "mario_bros/player_draw.h"
#include "mario_bros/player_setup.h"
#include "mario_bros/result_draw.h"
#include "mario_bros/scene.h"
#include "mario_bros/score_panel.h"
#include "mario_bros/sprite_list.h"

#define METER_MAP  ((u16 *)BG_MAP(17))       /* BG0: the lower half is on the screen */
#define FIELD_MAP  (VRAM + FIELD_MAP_OFFSET) /* BG1 */
#define BACK_MAP   ((u16 *)BG_MAP(22))       /* BG3 */
#define RESULT_MAP ((u16 *)BG_MAP(23))       /* BG2 */

#define TILE_FRAME_GAP_LEFT  0x5D1E /* the lower edge ends beside the name */
#define TILE_FRAME_GAP_RIGHT 0x591E

/* of the coins of every player, as index into the tilemap of BG0 */
const u16 gMeterPlaces[4] = {
#include "data/mario_bros/field_setup/gMeterPlaces.inc"
};

/* The coins that every player has to collect; those of the player on this console are in a frame. */
void mb_draw_coin_meters(void)
{
    u8 playerMax = gMb.game->playerMax;
    u16 *map = METER_MAP;
    u8 i;
    u16 *left;
    u16 *right;

    /* the meters of the players: empty coin slots, then P and the number */
    for (i = 0; i < METER_COINS; i++)
        map[18 * 32 + 1 + i] = METER_TILE_EMPTY;

    map[19 * 32 + 2] = TILE_METER_P;
    map[19 * 32 + 3] = TILE_METER_NUMBER;

    /* meters for the other players, if there are any */
    if (playerMax != 0)
    {
        for (i = 0; i < METER_COINS; i++)
            map[18 * 32 + 24 + i] = METER_TILE_EMPTY;

        map[19 * 32 + 25] = TILE_METER_P;
        map[19 * 32 + 26] = TILE_METER_NUMBER + 1;

        if (playerMax > 1)
        {
            for (i = 0; i < METER_COINS; i++)
                map[18 * 32 + 8 + i] = METER_TILE_EMPTY;

            map[19 * 32 + 9] = TILE_METER_P;
            map[19 * 32 + 10] = TILE_METER_NUMBER + 2;

            if (playerMax > 2)
            {
                for (i = 0; i < METER_COINS; i++)
                    map[18 * 32 + 17 + i] = METER_TILE_EMPTY;

                map[19 * 32 + 18] = TILE_METER_P;
                map[19 * 32 + 19] = TILE_METER_NUMBER + 3;
            }
        }
    }

    /* a frame around the meter of this console, with a gap in its bottom edge */
    left = map + gMeterPlaces[gMb.game->localPlayer];
    *left = TILE_FRAME_TOP_LEFT;
    right = map + gMeterPlaces[gMb.game->localPlayer] + 6;
    *right = TILE_FRAME_TOP_RIGHT;

    left = map + gMeterPlaces[gMb.game->localPlayer] + 32;
    *left++ = TILE_FRAME_BOTTOM_LEFT;
    *left = TILE_FRAME_GAP_LEFT;
    left += 3;
    *left++ = TILE_FRAME_GAP_RIGHT;
    *left++ = TILE_FRAME_BOTTOM;
    *left = TILE_FRAME_BOTTOM_RIGHT;
}

/* The picture behind the field of a battle. */
void mb_draw_back_picture(u8 style)
{
    u8 x, y;
    u8 i;
    u8 block;
    u16 place;

    switch (style)
    {
    case FIELD_STYLE_PIPES:
    default:
        /* the picture: eight by eight blocks of four by four tiles */
        for (y = 0; y < 8; y++)
        {
            for (x = 0; x < 8; x++)
            {
                block = gBackPipesLayout[x + y * 8];
                place = y * 128 + x * 4;

                for (i = 0; i < 4; i++)
                {
                    u16 *map = BACK_MAP + place;

                    map[i] = gBackPipesBlocks[block][0][i];
                    map[i + 32] = gBackPipesBlocks[block][1][i];
                    map[i + 64] = gBackPipesBlocks[block][2][i];
                    map[i + 96] = gBackPipesBlocks[block][3][i];
                }
            }
        }

        break;

    case FIELD_STYLE_LAVA:
        for (y = 0; y < 8; y++)
        {
            for (x = 0; x < 8; x++)
            {
                block = gBackLavaLayout[x + y * 8];
                place = y * 128 + x * 4;

                for (i = 0; i < 4; i++)
                {
                    u16 *map = BACK_MAP + place;

                    map[i] = gBackLavaBlocks[block][0][i];
                    map[i + 32] = gBackLavaBlocks[block][1][i];
                    map[i + 64] = gBackLavaBlocks[block][2][i];
                    map[i + 96] = gBackLavaBlocks[block][3][i];
                }
            }
        }

        break;

    case FIELD_STYLE_CASTLE:
        for (y = 0; y < 8; y++)
        {
            for (x = 0; x < 8; x++)
            {
                block = gBackCastleLayout[x + y * 8];
                place = y * 128 + x * 4;

                for (i = 0; i < 4; i++)
                {
                    u16 *map = BACK_MAP + place;

                    map[i] = gBackCastleBlocks[block][0][i];
                    map[i + 32] = gBackCastleBlocks[block][1][i];
                    map[i + 64] = gBackCastleBlocks[block][2][i];
                    map[i + 96] = gBackCastleBlocks[block][3][i];
                }
            }
        }

        break;

    case FIELD_STYLE_SNOW:
        for (y = 0; y < 8; y++)
        {
            for (x = 0; x < 8; x++)
            {
                block = gBackSnowLayout[x + y * 8];
                place = y * 128 + x * 4;

                for (i = 0; i < 4; i++)
                {
                    u16 *map = BACK_MAP + place;

                    map[i] = gBackSnowBlocks[block][0][i];
                    map[i + 32] = gBackSnowBlocks[block][1][i];
                    map[i + 64] = gBackSnowBlocks[block][2][i];
                    map[i + 96] = gBackSnowBlocks[block][3][i];
                }
            }
        }

        break;
    }
}

/* The coins of a bonus stage: x and y in tiles and the kind of each, COINS_END at the end. Every coin is two
 * cells wide and two cells high. */
void mb_place_coins(const u8 *coins)
{
    u32 map = FIELD_MAP;
    u32 line; /* y of two cells, then the address of their tiles */

    /* no coins until the list is placed */
    gMb.game->hasCoins = false;
    if (coins == NULL)
        return;

    while (*coins != COINS_END)
    {
        u16 row;
        u16 column;
        u16 x = *coins++ * 8;
        u16 y = *coins++ * 8;
        u8 kind = *coins++;
        u16 cell = CELL_COIN;

        /* the other kind of coin uses the cells four further on */
        if (kind)
            cell = CELL_COIN + 4;

        /* a coin is a square of four cells: two rows of two */
        line = y;
        mb_cell_set(cell, x, line);
        mb_cell_set(cell + 1, x + 8, line);
        line += 8;
        mb_cell_set(cell + 2, x, line);
        mb_cell_set(cell + 3, x + 8, line);

        /* the map address of the coin: the block of the screen, then the place in it */
        column = (x >> 2) & 0x3E;
        if (x > 255)
            column |= FIELD_MAP_BLOCK_RIGHT;

        row = (y & 0xF8) << 3;
        if (y > 255)
            row |= FIELD_MAP_BLOCK_DOWN;

        line = column + (row + map);
        *(u16 *)line = gCellTiles[cell];
        cell++;
        *(u16 *)(line + 2) = gCellTiles[cell];

        /* the second row of the coin */
        row += 0x40;
        cell++;
        line = column + (row + map);
        *(u16 *)line = gCellTiles[cell];
        cell++;
        *(u16 *)(line + 2) = gCellTiles[cell];
    }

    gMb.game->hasCoins = true;
}

/* Everything a stage of the kind scene needs before its cells are loaded; counts the stage as well. */
void mb_field_setup(const struct MbSceneRecord *scene)
{
    struct MbField *field;
    struct MbStageTitle *title;
    u16 number; /* bytes of a routine, then the number of the stage */
    u8 digit;

    /* the heap is tidied before the stage is set up */
    mb_heap_coalesce(&gMb.heap);

    /* the helper routines are copied to RAM the first time only */
    if (gMb.game->findOverlap == NULL)
    {
        number = (u32)mb_actor_pow - (u32)mb_enemy_find_overlap;
        gMb.game->findOverlap = mb_heap_alloc(&gMb.heap, number);
        DmaCopy16(3, mb_enemy_find_overlap, gMb.game->findOverlap, number);
        gMb.game->findOverlap = (void *)((u32)gMb.game->findOverlap + 1);
    }

    if (gMb.game->tileKindAt == NULL)
    {
        number = (u32)mb_cell32_put - (u32)mb_cell_get;
        gMb.game->tileKindAt = mb_heap_alloc(&gMb.heap, number);
        DmaCopy16(3, mb_cell_get, gMb.game->tileKindAt, number);
        gMb.game->tileKindAt = (void *)((u32)gMb.game->tileKindAt + 1);
    }

    if (gMb.game->findHitActor == NULL)
    {
        number = (u32)mb_player_hit - (u32)mb_player_find_actor;
        gMb.game->findHitActor = mb_heap_alloc(&gMb.heap, number);
        DmaCopy16(3, mb_player_find_actor, gMb.game->findHitActor, number);
        gMb.game->findHitActor = (void *)((u32)gMb.game->findHitActor + 1);
    }

    if (gMb.game->drawSprite == NULL)
    {
        number = (u32)mb_actor_draw - (u32)mb_sprite_add;
        gMb.game->drawSprite = mb_heap_alloc(&gMb.heap, number);
        DmaCopy16(3, mb_sprite_add, gMb.game->drawSprite, number);
        gMb.game->drawSprite = (void *)((u32)gMb.game->drawSprite + 1);
    }

    if (gMb.game->drawPlayer == NULL)
    {
        number = (u32)mb_players_step - (u32)mb_player_draw;
        gMb.game->drawPlayer = mb_heap_alloc(&gMb.heap, number);
        DmaCopy16(3, mb_player_draw, gMb.game->drawPlayer, number);
        gMb.game->drawPlayer = (void *)((u32)gMb.game->drawPlayer + 1);
    }

    /* the four background layers of the field */
    REG_BG0CNT = gMb.bg0cnt = BGCNT_SCREENBASE(16) | BGCNT_TXT256x512;
    REG_BG1CNT = gMb.bg1cnt = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(18) | BGCNT_TXT512x512;
    REG_BG2CNT = gMb.bg2cnt = BGCNT_SCREENBASE(23) | BGCNT_TXT512x512;
    REG_BG3CNT = gMb.bg3cnt = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(22);
    CpuCopy16(gBattleBgPalette, gMb.bgPalette, sizeof(gMb.bgPalette));
    CpuCopy16(gBattleObjPalette, gMb.objPalette, sizeof(gMb.objPalette));

    /* the castle battle uses the lava colours */
    if (gMbGameKind == GAME_BATTLE && scene->style == FIELD_STYLE_CASTLE)
    {
        gMb.bgPalette[0x13] = gLavaColors[0];
        gMb.bgPalette[0x14] = gLavaColors[1];
        gMb.bgPalette[0x15] = gLavaColors[2];
        gMb.bgPalette[0x16] = gLavaColors[3];
        gMb.objPalette[0xC9] = gLavaColors[1];
        gMb.objPalette[0xCA] = gLavaColors[2];
        gMb.objPalette[0xCB] = gLavaColors[3];
    }

    /* the palettes go to the hardware; then the maps are cleared */
    CpuCopy16(gMb.bgPalette, (void *)BG_PLTT, sizeof(gMb.bgPalette));
    CpuCopy16(gMb.objPalette, (void *)OBJ_PLTT, sizeof(gMb.objPalette));
    CpuFill16(0, BG_MAP(16), 0xE00);
    CpuFill16(0, RESULT_MAP, 0x2000);

    /* the field is allocated once; later stages reuse it */
    if (gMb.scene == NULL)
    {
        gMb.scene = mb_heap_alloc(&gMb.heap, sizeof(struct MbField));
        field = &gMb.scene->field;
        field->cells = NULL;
    }
    else
    {
        field = &gMb.scene->field;
    }

    if (field->cells == NULL)
        field->cells = mb_heap_alloc(&gMb.heap, 64 * 64);
    if (gMb.game->stageTitle == NULL)
        gMb.game->stageTitle = mb_heap_alloc(&gMb.heap, sizeof(struct MbStageTitle));

    /* the stage number goes up by one, at most 99; the title gets its digits */
    title = gMb.game->stageTitle;
    title->unused0 = 0;
    number = gMb.level;
    number++;
    if (number > 99)
        number = 99;

    gMb.level = number;
    digit = 0;

    /* the digits are found by subtracting */
    while (number > 99)
    {
        digit++;
        number -= 100;
    }

    title->hundreds = digit;
    digit = 0;

    while (number > 9)
    {
        digit++;
        number -= 10;
    }

    title->tens = digit;
    title->ones = number;

    /* the background picture of this style */
    mb_draw_back_picture(scene->style);
    mb_fill_oam_shadow();
    gMb.oamCount = 0;
    gMb.oamTail = 111;
    CpuCopy32(gMb.oam, (void *)OAM, sizeof(gMb.oam));

    /* a small box is drawn in the result map */
    mb_draw_box(RESULT_MAP + 9, 10, 2, 2);
    gMb.game->waterFrame = gMb.game->waterTimer = 0;
    gMb.game->timer = 0;
    gMb.game->frozen = true;
}
