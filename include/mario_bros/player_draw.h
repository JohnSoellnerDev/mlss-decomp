#ifndef GUARD_MARIO_BROS_PLAYER_DRAW_H
#define GUARD_MARIO_BROS_PLAYER_DRAW_H

#include "global.h"

struct MbOam;
struct MbPlayer;
struct MbSprite;

#define POSE_COUNT 30

extern const struct MbOam *const gPoseSprites[POSE_COUNT]; /* enum MbPlayerPose: Super Mario */
extern const struct MbOam *const gPoseSpritesSmall[POSE_COUNT];
extern const s32 gCapX[4]; /* where the cap of every player lies who is out */
extern const s32 gBattleCapX[4];

extern const u8 gLiftPoses[6];
extern const u8 gSpinPoses[6]; /* of the high jump */
extern const u8 gLostPoses[6]; /* from PLAYER_HIT to PLAYER_BUBBLE */
extern const u8 gWalkPoses[3];
extern const u8 gCarriedPoses[3];
extern const u8 gCarryPoses[3];

extern const u16 gStepSongs[8];
extern const u8 gSafeBlinkMasks[16];   /* he blinks faster and faster while nothing hurts him */
extern const u16 gSignNumberX[4];      /* from the "P" of a sign to the number of the player */
extern const s32 gCloseSprites[3 * 5]; /* "CLOSE": y, shape, x, tile and palette of three sprites */
extern const u16 gClearTiles[7];       /* "CLEAR!!" */
extern const u16 gClearX[7];           /* from one letter to the next */

void mb_player_choose_pose(struct MbPlayer *player);
u16 mb_player_look(s32 y, u16 cameraY, struct MbPlayer *player);
void mb_draw_sign_player(struct MbSprite *sprite, struct MbPlayer *player);
void mb_draw_sign_out(struct MbSprite *sprite);
void mb_player_draw_falling_sign(struct MbPlayer *player);
void mb_player_draw_own_sign(struct MbPlayer *player);
void mb_draw_clear(void);
void mb_player_draw_messages(struct MbPlayer *player);
void mb_player_draw_lives(struct MbPlayer *player);
void mb_players_draw_caps(void);
void mb_player_draw(struct MbPlayer *player);
void mb_players_step(void);

#endif /* GUARD_MARIO_BROS_PLAYER_DRAW_H */
