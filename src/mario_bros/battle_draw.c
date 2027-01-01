/* Drawing for the battle: moving tiles of the playing field and of the result, the signs above the players */

#include "mario_bros/battle_draw.h"
#include "mario_bros/main.h"
#include "agb/libagbsyscall.h"
#include "mario_bros/player_draw.h"

/* The first level that a battle loads, for every group of courses */
#define BATTLE_LEVELS_1 3
#define BATTLE_LEVELS_2 7
#define BATTLE_LEVELS_3 11

/* offsets in VRAM; the second half of a coin is two pictures ahead */
const u16 gCoinAnimTiles[7] = {
#include "data/mario_bros/battle_draw/gCoinAnimTiles.inc"
};

const u16 gPlayerNumberTiles[4] = {
#include "data/mario_bros/battle_draw/gPlayerNumberTiles.inc"
};

/* pixels */
const u8 gPlayerSignLift[8] = {
#include "data/mario_bros/battle_draw/gPlayerSignLift.inc"
};

/* The coins on the field turn: five pictures, six frames each. */
void mb_anim_coins(void)
{
    if (gMb.game->hasCoins)
    {
        gMb.game->coinTimer++;

        if (gMb.game->coinTimer > 5)
        {
            u8 frame;

            gMb.game->coinTimer = 0;
            frame = gMb.game->coinFrame;
            frame++;
            if (frame > 4)
                frame = 0;

            gMb.game->coinFrame = frame;
            CpuFastCopy((void *)(VRAM + gCoinAnimTiles[frame]), BG_TILES(0, 0x90), 4 * 0x20);
            CpuFastCopy((void *)(VRAM + gCoinAnimTiles[frame + 2]), BG_TILES(0, 0x94), 4 * 0x20);
        }
    }
}

/* The water at the bottom: three pictures, ten frames each */
void mb_anim_water(void)
{
    u8 timer = gMb.game->waterTimer + 1;

    gMb.game->waterTimer = timer;

    if (timer > 9)
    {
        u8 frame;

        gMb.game->waterTimer = 0;
        frame = gMb.game->waterFrame + 1;
        if (frame > 2)
            frame = 0;

        gMb.game->waterFrame = frame;
        CpuFastCopy(BG_TILES(0, 10) + frame * 2 * 0x20, BG_TILES(0, 0x6C), 2 * 0x20);
    }
}

/* "P1" to "P4" with an arrow above the head of a player, lift pixels higher than usual */
void mb_draw_player_sign(struct MbPlayer *player, s32 lift)
{
    u8 id = player->id;
    u16 numbers[4];
    struct MbSprite sprite;
    s32 y;

    /* a copy of the four number tiles: the one of this player is used below */
    memcpy(numbers, gPlayerNumberTiles, sizeof(numbers));
    y = (player->y >> 8) - gMb.scroll[1].y;

    /* a big player has his sign higher, and a helpless one lower */
    if (player->size > 1)
        y -= 8;
    if (player->helpless)
        y -= 6;

    sprite.x = (player->x >> 8) - gMb.scroll[1].x;
    sprite.y = y - lift;
    sprite.hFlip = false;
    sprite.vFlip = false;
    sprite.palette = id;

    sprite.priority = 0;
    sprite.objMode = 0;
    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.size = 0;
    sprite.tile = 0xAB;
    gMb.game->drawSprite(&sprite);

    /* the number goes right of the first tile; the arrow is under both */
    sprite.x += 8;
    sprite.tile = numbers[id];
    gMb.game->drawSprite(&sprite);

    sprite.x -= 4;
    sprite.y += 8;
    sprite.tile = 0x354;
    gMb.game->drawSprite(&sprite);
}

/* The sign of the player on this console moves up and down. */
void mb_draw_local_player_sign(void)
{
    u8 i;

    for (i = 0; i < PLAYER_COUNT; i++)
    {
        if (i == gMb.game->localPlayer)
        {
            struct MbPlayer *player = gMb.players[i];

            if (player->size)
                mb_draw_player_sign(player, gPlayerSignLift[gMb.frameCounter >> 2 & 7]);
        }
    }
}

/* A new battle: nobody has won a round yet. */
void mb_battle_reset(void)
{
    u8 i;

    if (gMb.game->battleLevel == 0)
        gMb.game->sceneNumber = BATTLE_LEVELS_1;
    else if (gMb.game->battleLevel == 1)
        gMb.game->sceneNumber = BATTLE_LEVELS_2;
    else
        gMb.game->sceneNumber = BATTLE_LEVELS_3;

    gMb.level = 0;
    gMb.game->wins[0] = 0;
    gMb.game->wins[1] = 0;
    gMb.game->wins[2] = 0;
    gMb.game->wins[3] = 0;

    for (i = 0; i <= gMb.game->playerMax; i++)
        gMb.game->lives[i] = 3;
}

/* The tile that fills the wall behind the totals: it opens, then it repeats the last four pictures. */
void mb_battle_anim_wall(void)
{
    void *tile;

    /* the wall's timer counts one frame */
    gMb.game->wallTimer++;

    /* the wall opens at frames 10 to 34; from 44 on it cycles, and 60 goes back to 44 */
    switch (gMb.game->wallTimer)
    {
    case 10:
        tile = BG_TILES(0, 0xC6);
        break;

    case 16:
        tile = BG_TILES(0, 0xC7);
        break;

    case 24:
        tile = BG_TILES(0, 0xC8);
        break;

    case 34:
        tile = BG_TILES(0, 0xC9);
        break;

    case 48:
        tile = BG_TILES(0, 0xD7);
        break;

    case 52:
        tile = BG_TILES(0, 0xD8);
        break;

    case 56:
        tile = BG_TILES(0, 0xD9);
        break;

    case 60:
        gMb.game->wallTimer = 44;

        /* fallthrough */

    case 44:
        tile = BG_TILES(0, 0xD6);
        break;

    default:
        return;
    }

    /* the chosen picture goes into the wall's tile */
    CpuFastCopy(tile, BG_TILES(0, 7), TILE_SIZE_4BPP);
}

/* The players while the result slides in and out again */
void mb_battle_draw_players(void)
{
    u8 i;

    mb_players_draw_caps();

    for (i = 0; i <= gMb.game->playerMax; i++)
    {
        struct MbPlayer *player = gMb.players[i];

        gMb.game->drawPlayer(player);
        mb_player_draw_lives(player);

        if (player->signTimer != 0 && !player->holds)
        {
            player->signTimer--;
            mb_draw_player_sign(player, 0);
        }

        mb_player_draw_messages(player);
    }
}
