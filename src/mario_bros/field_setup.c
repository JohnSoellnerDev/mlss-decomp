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

#define METER_MAP  (VRAM + 0x8800)           /* BG0: the lower half is on the screen */
#define FIELD_MAP  (VRAM + FIELD_MAP_OFFSET) /* BG1 */
#define BACK_MAP   ((u16 *)BG_MAP(22))       /* BG3 */
#define RESULT_MAP ((u16 *)BG_MAP(23))       /* BG2 */

#define TILE_FRAME_GAP_LEFT  0x5D1E /* the lower edge ends beside the name */
#define TILE_FRAME_GAP_RIGHT 0x591E

/* A place in METER_MAP: the row with the coins and the row with the names below it */
#define METER_COIN_PLACE(x) (18 * 32 + (x))
#define METER_NAME_PLACE(x) (19 * 32 + (x))

/* A tile of the layer whose tilemap is at the address map */
#define TILE_AT(map, place) (*(u16 *)((map) + (place) * 2))

/* The coins that every player has to collect; those of the player on this console are in a frame. */
void mb_draw_coin_meters(void)
{
    u8 playerMax = gMb.game->playerMax;
    u32 map = METER_MAP;
    u8 i;
    u16 *left;
    u16 *right;

    for (i = 0; i < METER_COINS; i++)
        TILE_AT(map, i + METER_COIN_PLACE(1)) = METER_TILE_EMPTY;

    TILE_AT(map, METER_NAME_PLACE(2)) = TILE_METER_P;
    TILE_AT(map, METER_NAME_PLACE(3)) = TILE_METER_NUMBER;

    if (playerMax != 0)
    {
        for (i = 0; i < METER_COINS; i++)
            TILE_AT(map, i + METER_COIN_PLACE(24)) = METER_TILE_EMPTY;

        TILE_AT(map, METER_NAME_PLACE(25)) = TILE_METER_P;
        TILE_AT(map, METER_NAME_PLACE(26)) = TILE_METER_NUMBER + 1;

        if (playerMax > 1)
        {
            for (i = 0; i < METER_COINS; i++)
                TILE_AT(map, i + METER_COIN_PLACE(8)) = METER_TILE_EMPTY;

            TILE_AT(map, METER_NAME_PLACE(9)) = TILE_METER_P;
            TILE_AT(map, METER_NAME_PLACE(10)) = TILE_METER_NUMBER + 2;

            if (playerMax > 2)
            {
                for (i = 0; i < METER_COINS; i++)
                    TILE_AT(map, i + METER_COIN_PLACE(17)) = METER_TILE_EMPTY;

                TILE_AT(map, METER_NAME_PLACE(18)) = TILE_METER_P;
                TILE_AT(map, METER_NAME_PLACE(19)) = TILE_METER_NUMBER + 3;
            }
        }
    }

    left = &TILE_AT(map, gMeterPlaces[gMb.game->localPlayer]);
    *left = TILE_FRAME_TOP_LEFT;
    right = &TILE_AT(map, gMeterPlaces[gMb.game->localPlayer]) + 6;
    *right = TILE_FRAME_TOP_RIGHT;

    left = &TILE_AT(map, gMeterPlaces[gMb.game->localPlayer]) + 32;
    *left++ = TILE_FRAME_BOTTOM_LEFT;
    *left = TILE_FRAME_GAP_LEFT;
    left += 3;
    *left++ = TILE_FRAME_GAP_RIGHT;
    *left++ = TILE_FRAME_BOTTOM;
    *left = TILE_FRAME_BOTTOM_RIGHT;
}

/* 8 x 8 blocks of 4 x 4 tiles */
#define DRAW_BLOCKS(layout, blocks)                \
    for (y = 0; y < 8; y++)                        \
    {                                              \
        for (x = 0; x < 8; x++)                    \
        {                                          \
            block = layout[x + y * 8];             \
            place = y * 128 + x * 4;               \
            for (i = 0; i < 4; i++)                \
            {                                      \
                u16 *map = BACK_MAP + place;       \
                                                   \
                map[i] = blocks[block][0][i];      \
                map[i + 32] = blocks[block][1][i]; \
                map[i + 64] = blocks[block][2][i]; \
                map[i + 96] = blocks[block][3][i]; \
            }                                      \
        }                                          \
    }

/* The picture behind the field of a battle. */
void mb_draw_back_picture(u8 style)
{
    u8 x;
    u8 y;
    u8 i;
    u8 block;
    u16 place;

    switch (style)
    {
    case FIELD_STYLE_PIPES:
    default:
        DRAW_BLOCKS(gBackPipesLayout, gBackPipesBlocks);
        break;
    case FIELD_STYLE_LAVA:
        DRAW_BLOCKS(gBackLavaLayout, gBackLavaBlocks);
        break;
    case FIELD_STYLE_CASTLE:
        DRAW_BLOCKS(gBackCastleLayout, gBackCastleBlocks);
        break;
    case FIELD_STYLE_SNOW:
        DRAW_BLOCKS(gBackSnowLayout, gBackSnowBlocks);
        break;
    }
}

/* The coins of a bonus stage: x and y in tiles and the kind of each, COINS_END at the end. Every coin is two
 * cells wide and two cells high. */
void mb_place_coins(const u8 *coins)
{
    u32 map = FIELD_MAP;
    u16 column;
    u16 row;
    u32 line; /* y of two cells, then the address of their tiles */

    gMb.game->hasCoins = false;
    if (coins == NULL)
        return;

    while (*coins != COINS_END)
    {
        u16 x = *coins++ * 8;
        u16 y = *coins++ * 8;
        u8 kind = *coins++;
        u16 cell = CELL_COIN;

        if (kind)
            cell = CELL_COIN + 4;

        line = y;
        mb_cell_set(cell, x, line);
        mb_cell_set(cell + 1, x + 8, line);
        line += 8;
        mb_cell_set(cell + 2, x, line);
        mb_cell_set(cell + 3, x + 8, line);

        column = (x >> 2) & 0x3E;
        if (x > 255)
            column |= FIELD_MAP_BLOCK_RIGHT;

        row = (y & 0xF8) << 3;
        if (y > 255)
            row |= FIELD_MAP_BLOCK_DOWN;
        line = column + (row + map);
        TILE_AT(line, 0) = gCellTiles[cell];
        cell++;
        TILE_AT(line, 1) = gCellTiles[cell];

        row += 0x40;
        cell++;
        line = column + (row + map);
        TILE_AT(line, 0) = gCellTiles[cell];
        cell++;
        TILE_AT(line, 1) = gCellTiles[cell];
    }

    gMb.game->hasCoins = true;
}

/* A routine that is called often is copied into RAM, where it runs faster. The size is the distance to the
 * function that follows it; the 1 marks Thumb code. */
#define COPY_TO_RAM(pointer, routine, next, size) \
    if (pointer == NULL)                          \
    {                                             \
        size = (u32)next - (u32)routine;          \
        pointer = mb_heap_alloc(&gMb.heap, size); \
        DmaCopy16(3, routine, pointer, size);     \
        pointer = (void *)((u32)pointer + 1);     \
    }

/* Everything a stage of the kind scene needs before its cells are loaded; counts the stage as well. */
void mb_field_setup(const struct MbSceneRecord *scene)
{
    struct MbField *field;
    struct MbStageTitle *title;
    u16 number; /* bytes of a routine, then the number of the stage */
    u8 digit;

    mb_heap_coalesce(&gMb.heap);
    COPY_TO_RAM(gMb.game->findOverlap, mb_enemy_find_overlap, mb_actor_pow, number);
    COPY_TO_RAM(gMb.game->tileKindAt, mb_cell_get, mb_cell32_put, number);
    COPY_TO_RAM(gMb.game->findHitActor, mb_player_find_actor, mb_player_hit, number);
    COPY_TO_RAM(gMb.game->drawSprite, mb_sprite_add, mb_actor_draw, number);
    COPY_TO_RAM(gMb.game->drawPlayer, mb_player_draw, mb_players_step, number);

    REG_BG0CNT = gMb.bg0cnt = BGCNT_SCREENBASE(16) | BGCNT_TXT256x512;
    REG_BG1CNT = gMb.bg1cnt = BGCNT_PRIORITY(2) | BGCNT_SCREENBASE(18) | BGCNT_TXT512x512;
    REG_BG2CNT = gMb.bg2cnt = BGCNT_SCREENBASE(23) | BGCNT_TXT512x512;
    REG_BG3CNT = gMb.bg3cnt = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(22);
    CpuCopy16(gBattleBgPalette, gMb.bgPalette, sizeof(gMb.bgPalette));
    CpuCopy16(gBattleObjPalette, gMb.objPalette, sizeof(gMb.objPalette));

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

    CpuCopy16(gMb.bgPalette, (void *)BG_PLTT, sizeof(gMb.bgPalette));
    CpuCopy16(gMb.objPalette, (void *)OBJ_PLTT, sizeof(gMb.objPalette));
    CpuFill16(0, BG_MAP(16), 0xE00);
    CpuFill16(0, RESULT_MAP, 0x2000);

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
    title = gMb.game->stageTitle;
    title->unused0 = 0;
    number = gMb.level;
    number++;
    if (number > 99)
        number = 99;
    gMb.level = number;

    digit = 0;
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

    mb_draw_back_picture(scene->style);
    mb_fill_oam_shadow();
    gMb.oamCount = 0;
    gMb.oamTail = 111;
    CpuCopy32(gMb.oam, (void *)OAM, sizeof(gMb.oam));
    mb_draw_box(RESULT_MAP + 9, 10, 2, 2);
    gMb.game->waterFrame = gMb.game->waterTimer = 0;
    gMb.game->timer = 0;
    gMb.game->frozen = true;
}
