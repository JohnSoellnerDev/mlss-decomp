#ifndef GUARD_MARIO_BROS_PLAYER_SETUP_H
#define GUARD_MARIO_BROS_PLAYER_SETUP_H

#include "global.h"

struct MbPlayer;

/* mb_player_set_posture: the height of a player's touch box */
enum MbPlayerPosture
{
    POSTURE_STAND = 0,
    POSTURE_SQUASHED = 1,
    POSTURE_CROUCH = 2
};

#define PALETTE_FRAMES 4 /* pictures of a flashing palette */

extern const struct MbPlayer gPlayerInit;                        /* a player before the game */
extern const s32 gPlayerStartX[4];                               /* where every player starts: x, 24.8 */
extern const u16 gPlayerStartCameraX[4];                         /* and his camera */
extern const u8 gPlayerStartFacesRight[4];                       /* and whether he faces to the right */
extern const u16 *const gPlayerFlashPalettes[4][PALETTE_FRAMES]; /* flashing before the high jump */
extern const u16 *const gPlayerPalettes[4][PALETTE_FRAMES];      /* 0: normal; all of them with a star */
extern const u16 *const gStarSparkleColors[PALETTE_FRAMES];      /* three colours of the sparks around him */

void mb_player_load_palette(u8 player);
void mb_players_init(void);
void mb_players_free(void);
void mb_player_set_posture(struct MbPlayer *player, u8 posture);
void mb_player_squash(struct MbPlayer *player);
void mb_player_flash_step(struct MbPlayer *player);
void mb_player_star_step(struct MbPlayer *player);
u8 mb_player_find_actor(struct MbPlayer *player);
void mb_player_hit(struct MbPlayer *player);
void mb_player_start(struct MbPlayer *player);

#endif /* GUARD_MARIO_BROS_PLAYER_SETUP_H */
