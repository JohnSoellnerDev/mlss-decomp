#ifndef GUARD_MARIO_BROS_LINK_DRAW_H
#define GUARD_MARIO_BROS_LINK_DRAW_H

#include "global.h"
#include "mario_bros/link.h"

#define BADGE_SPRITE_COUNT 7
#define GAME_KIND_TILES    7 /* room for the longer name */

/* gLinkMessages */
enum MbLinkMessage
{
    LINK_MESSAGE_PRESS_START,
    LINK_MESSAGE_CHECKING,
    LINK_MESSAGE_PLEASE_WAIT,
    LINK_MESSAGE_ERROR,
    LINK_MESSAGE_TRANSMITTING
};

/* A letter of a message; the last one has the x LINK_LETTER_END. */
struct MbLinkLetter
{
    u16 x;
    u16 tile;
};

#define LINK_LETTER_END 0xFFFF

/* One of the sprites that make the badge of a player ("1P") */
struct MbBadgeSprite
{
    /* 0 */ u8 shape : 4;
    /* 0 */ u8 size  : 4;
    /* 1 */ u8 x;
    /* 2 */ u8 y;
    /* 4 */ u16 tile;
};

extern const struct MbLinkLetter *const gLinkMessages[]; /* enum MbLinkMessage */
extern const u8 gClassicTilesTop[GAME_KIND_TILES];
extern const u8 gClassicTilesBottom[GAME_KIND_TILES];
extern const u8 gBattleTilesTop[6];
extern const u8 gBattleTilesBottom[6];
extern const struct MbBadgeSprite gBadgeSprites[BADGE_SPRITE_COUNT];
extern const u8 gBadgeX[LINK_PLAYERS_MAX];
extern const u8 gBadgeBlinkFrames[2]; /* MbTitle.badgeDimmed */
extern const u8 gLinkBroPalettes[LINK_PLAYERS_MAX];
extern const u16 gLinkBroX[LINK_PLAYERS_MAX]; /* 8.8 */

void mb_link_draw_message(u8 message, u8 y);
void mb_link_blink_message(u8 message, u8 y);
void mb_link_draw_game_kinds(void);
void mb_link_clear_game_kinds(void);
void mb_link_draw_cursor(void);
void mb_link_draw_badges(void);
void mb_link_init_bros(void);
void mb_link_draw_bros(void);
u8 mb_link_players_ready(void);

#endif /* GUARD_MARIO_BROS_LINK_DRAW_H */
