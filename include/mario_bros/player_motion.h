#ifndef GUARD_MARIO_BROS_PLAYER_MOTION_H
#define GUARD_MARIO_BROS_PLAYER_MOTION_H

#include "global.h"

struct MbActor;
struct MbPlayer;

/* Limits of MbPlayer.cameraX, 24.8, and of MbPlayer.cameraY, in pixels */
#define CAMERA_X_MIN 0x800
#define CAMERA_X_MAX 0x1800
#define CAMERA_Y_MIN 263
#define CAMERA_Y_MAX 336

/* 24.8 pixels a frame; the limits after which a player is pulled back */
#define WALK_SPEED      0x11F
#define RUN_SPEED       0x13E
#define STAR_WALK_SPEED 0x127 /* with a star */
#define STAR_RUN_SPEED  0x154

/* The speeds with which a jump starts, 24.8 pixels a frame; the high one after a crouch (MbPlayer.charged) */
#define JUMP_SPEED      0x410
#define RUN_JUMP_SPEED  0x492 /* also when he is let go or jumps off another player */
#define HIGH_JUMP_SPEED 0x548
#define FALL_SPEED_MAX  0x410

#define COIN_TURN_FRAMES 10

extern const u16 gCoinTurnTiles[COIN_TURN_FRAMES][4]; /* tiles of the four coins that turn */
extern const u16 gKickPoints[5]; /* enum MbPoints for the enemies that are kicked in a row */
extern const u16 gKickSongs[5];

void mb_player_turn_coins(struct MbPlayer *player);
void mb_player_kick(struct MbPlayer *player, u8 index);
void mb_player_move_x(struct MbPlayer *player);
void mb_player_move_y(struct MbPlayer *player);
void mb_player_run(struct MbPlayer *player);
s32 mb_player_gravity(s32 vy, u16 keys);
s32 mb_player_friction(s32 vx, u8 size, u8 onIce, u8 airMode, struct MbActor *standsOn);
void mb_player_throw(struct MbPlayer *player, u16 keys);
void mb_player_touch_thing(struct MbPlayer *player, struct MbActor *actor);

#endif /* GUARD_MARIO_BROS_PLAYER_MOTION_H */
