/* The pictures of the screens before a game over the link cable: messages, the choice between the classic
 * game and the battle, and the players who are there */

#include "mario_bros/link_draw.h"
#include "mario_bros/main.h"
#include "struct/sio_multi_cnt.h"

#define GAME_KIND_MAP ((u16 *)BG_MAP(29) + 11 * 32 + 12)
#define NAME_PALETTE  11
#define SIGN_Y        80

#include "data/mario_bros/link_draw/gLinkMessages_refs.inc"

/* enum MbLinkMessage */
const struct MbLinkLetter *const gLinkMessages[] = {
#include "data/mario_bros/link_draw/gLinkMessages.inc"
};

const u8 gClassicTilesTop[GAME_KIND_TILES] = {
#include "data/mario_bros/link_draw/gClassicTilesTop.inc"
};

const u8 gClassicTilesBottom[GAME_KIND_TILES] = {
#include "data/mario_bros/link_draw/gClassicTilesBottom.inc"
};

const u8 gBattleTilesTop[6] = {
#include "data/mario_bros/link_draw/gBattleTilesTop.inc"
};

const u8 gBattleTilesBottom[6] = {
#include "data/mario_bros/link_draw/gBattleTilesBottom.inc"
};

const struct MbBadgeSprite gBadgeSprites[BADGE_SPRITE_COUNT] = {
#include "data/mario_bros/link_draw/gBadgeSprites.inc"
};

const u8 gBadgeX[LINK_PLAYERS_MAX] = {
#include "data/mario_bros/link_draw/gBadgeX.inc"
};

/* MbTitle.badgeDimmed */
const u8 gBadgeBlinkFrames[2] = {
#include "data/mario_bros/link_draw/gBadgeBlinkFrames.inc"
};

const u8 gLinkBroPalettes[LINK_PLAYERS_MAX] = {
#include "data/mario_bros/link_draw/gLinkBroPalettes.inc"
};

/* 8.8 */
const u16 gLinkBroX[LINK_PLAYERS_MAX] = {
#include "data/mario_bros/link_draw/gLinkBroX.inc"
};

const u16 gLevelTitleTiles[2 * 8] = {
#include "data/mario_bros/link_draw/gLevelTitleTiles.inc"
};

const u16 gFireballTitleTiles[2 * 10] = {
#include "data/mario_bros/link_draw/gFireballTitleTiles.inc"
};

const u16 gHandicapTitleTiles[2 * 10] = {
#include "data/mario_bros/link_draw/gHandicapTitleTiles.inc"
};

const u16 gLevelNameTiles[3 * 6] = {
#include "data/mario_bros/link_draw/gLevelNameTiles.inc"
};

const u16 gFireballNameTiles[2 * 3] = {
#include "data/mario_bros/link_draw/gFireballNameTiles.inc"
};

/* bytes */
const u16 gHandicapMapOffsets[LINK_PLAYERS_MAX] = {
#include "data/mario_bros/link_draw/gHandicapMapOffsets.inc"
};

/* Draws a link message as a row of letter sprites at height y. */
void mb_link_draw_message(u8 message, u8 y)
{
    const struct MbLinkLetter *letters = gLinkMessages[message];
    u8 i;

    for (i = 0; letters[i].x != LINK_LETTER_END; i++)
    {
        struct MbOam *oam;

        /* 128: all entries are in use */
        if ((s8)gMb.oamCount < 0)
            continue;

        oam = &gMb.oam[gMb.oamCount++];
        oam->y = y;
        oam->affineMode = 0;
        oam->objMode = 1;
        oam->mosaic = 0;
        oam->bpp = 0;

        /* each letter is one tall sprite */
        oam->shape = OAM_SHAPE_TALL;
        oam->x = letters[i].x;
        oam->matrixNum = 0;
        oam->vFlip = false;
        oam->hFlip = false;

        oam->size = 0;
        oam->tile = letters[i].tile;
        oam->priority = 0;
        oam->palette = 11;
    }
}

void mb_link_blink_message(u8 message, u8 y)
{
    struct MbTitle *title = &gMb.scene->title;
    u16 timer = title->timer;

    if (timer & 0x10)
        mb_link_draw_message(message, y);
}

/* "CLASSIC" and "BATTLE"; the chosen one flashes. */
void mb_link_draw_game_kinds(void)
{
    struct MbTitle *title = &gMb.scene->title;
    u16 palette;
    u16 *map;
    u8 i;

    palette = TILEMAP_PALETTE(NAME_PALETTE);
    if (gMbGameKind == GAME_CLASSIC)
        palette = TILEMAP_PALETTE(title->chosenPalette + NAME_PALETTE);

    map = GAME_KIND_MAP;
    for (i = 0; i < sizeof(gClassicTilesTop); i++)
        *map++ = palette + gClassicTilesTop[i];

    map = GAME_KIND_MAP + 32;
    for (i = 0; i < sizeof(gClassicTilesTop); i++)
        *map++ = palette + gClassicTilesBottom[i];

    palette = TILEMAP_PALETTE(NAME_PALETTE);
    if (gMbGameKind == GAME_BATTLE)
        palette = TILEMAP_PALETTE(title->chosenPalette + NAME_PALETTE);

    map = GAME_KIND_MAP + 2 * 32;
    for (i = 0; i < sizeof(gBattleTilesTop); i++)
        *map++ = palette + gBattleTilesTop[i];

    map = GAME_KIND_MAP + 3 * 32;
    for (i = 0; i < sizeof(gBattleTilesTop); i++)
        *map++ = palette + gBattleTilesBottom[i];
}

void mb_link_clear_game_kinds(void)
{
    u8 row;

    for (row = 0; row < 4; row++)
    {
        u8 i;
        u16 *map = GAME_KIND_MAP + row * 32;

        for (i = 0; i < GAME_KIND_TILES; i++)
            *map++ = 0;
    }
}

/* The hand in front of the chosen kind of game */
void mb_link_draw_cursor(void)
{
    struct MbOam *oam = &gMb.oam[gMb.oamCount++];

    oam->y = gMbGameKind * 16 + 92;
    oam->x = 76;
    oam->size = 1;
    oam->tile = 0x214;
    oam->palette = 2;
}

/* "1P" to "4P" under the players; the badge of the player on this console blinks in his colour. */
void mb_link_draw_badges(void)
{
    u8 id = (REG_SIOCNT & SIO_ID) >> 4;
    struct MbTitle *title = &gMb.scene->title;
    u8 dimmed = title->badgeDimmed;
    u8 timer = title->badgeTimer;
    u8 player;

    /* the badges blink: the timer counts and switches the dimmed state */
    timer++;
    if (timer >= gBadgeBlinkFrames[dimmed])
    {
        timer = 0;
        title->badgeDimmed = dimmed ^ 1;
    }

    title->badgeTimer = timer;

    /* each player: the sprites of the badge, then one more below them */
    for (player = 0; player < gMbPlayerCount; player++)
    {
        struct MbOam *oam;
        u8 i;

        for (i = 0; i < BADGE_SPRITE_COUNT; i++)
        {
            oam = &gMb.oam[gMb.oamCount++];
            oam->y = gBadgeSprites[i].y + 128;
            oam->affineMode = 0;
            oam->objMode = 0;
            oam->mosaic = 0;
            oam->bpp = 0;

            oam->shape = gBadgeSprites[i].shape;
            oam->x = gBadgeSprites[i].x + gBadgeX[player];
            oam->matrixNum = 0;
            oam->vFlip = false;
            oam->hFlip = false;
            oam->size = gBadgeSprites[i].size;
            oam->tile = gBadgeSprites[i].tile;
            oam->priority = 0;

            /* only the badge of this console's player has its colour */
            if (player == id && !dimmed)
                oam->palette = player + 12;
            else
                oam->palette = 4;
        }

        oam = &gMb.oam[gMb.oamCount++];
        oam->y = 136;
        oam->affineMode = 0;
        oam->objMode = 0;
        oam->mosaic = 0;
        oam->bpp = 0;

        oam->shape = OAM_SHAPE_SQUARE;
        oam->x = gBadgeX[player] + 24;
        oam->matrixNum = 0;
        oam->vFlip = false;
        oam->hFlip = false;
        oam->size = 1;
        oam->tile = player * 2 + 0x2C0;
        oam->priority = 0;

        if (player == id && !dimmed)
            oam->palette = player + 12;
        else
            oam->palette = 4;
    }
}

/* The brother of every player stands above his badge. Bug: airborne is only cleared for the first one;
 * nothing reads it before a game. */
void mb_link_init_bros(void)
{
    struct MbTitle *title = &gMb.scene->title;
    u8 i;

    for (i = 0; i < LINK_PLAYERS_MAX; i++)
    {
        title->bros[i].x = gLinkBroX[i];
        title->bros[i].y = 96 << 8;
        title->bros[0].airborne = false;
        title->bros[i].frame = 2;
        title->bros[i].frameTimer = 0;
        title->bros[i].facesRight = ~(i & 1);
        title->bros[i].palette = gLinkBroPalettes[i];
    }
}

/* The brother of the player on this console runs on the spot below a sign with his number. */
void mb_link_draw_bros(void)
{
    struct MbTitle *title = &gMb.scene->title;
    u8 id = (REG_SIOCNT & SIO_ID) >> 4;
    u8 frameTimer;
    u8 i;
    struct MbOam *oam;

    /* the brother's animation: a new frame every fourth time */
    frameTimer = title->bros[id].frameTimer + 1;
    title->bros[id].frameTimer = frameTimer;

    if (!(frameTimer & 3))
    {
        u8 frame;

        frame = title->bros[id].frame + 1;
        if (frame > 2)
            frame = 0;
        title->bros[id].frame = frame;
    }

    for (i = 0; i < gMbPlayerCount; i++)
        mb_title_draw_bro(i);

    /* the sign with his number */
    oam = &gMb.oam[gMb.oamCount++];
    oam->y = SIGN_Y;
    oam->affineMode = 0;
    oam->objMode = 0;
    oam->mosaic = 0;
    oam->bpp = 0;

    oam->shape = OAM_SHAPE_TALL;
    oam->x = (gLinkBroX[id] >> 8) + 8;
    oam->matrixNum = 0;
    oam->vFlip = false;
    oam->hFlip = false;
    oam->size = 0;
    oam->tile = id + 0x252;
    oam->priority = 0;
    oam->palette = 10;

    oam = &gMb.oam[gMb.oamCount++];
    oam->y = SIGN_Y;
    oam->affineMode = 0;
    oam->objMode = 0;
    oam->mosaic = 0;
    oam->bpp = 0;

    oam->shape = OAM_SHAPE_TALL;
    oam->x = gLinkBroX[id] >> 8;
    oam->matrixNum = 0;
    oam->vFlip = false;
    oam->hFlip = false;
    oam->size = 0;
    oam->tile = 0x256;
    oam->priority = 0;
    oam->palette = 10;
}

/* Counts the consoles on the cable. true if there is at least one more and all the others are ready */
u8 mb_link_players_ready(void)
{
    u8 mask = 0xE;
    u8 i;
    u8 ready;

    for (i = LINK_PLAYERS_MAX - 1; i != 0; mask >>= 1, i--)
    {
        if (REG_SIOMULTI(i) != LINK_WORD_FREE)
            break;
    }

    mask &= 0xE;
    gMbPlayerCount = i + 1;
    if (mask == 0)
        return false;

    ready = true;

    for (i = 1; i < gMbPlayerCount; i++)
    {
        if (REG_SIOMULTI(i) != LINK_WORD_CHILD)
            ready = false;
    }

    return ready;
}
