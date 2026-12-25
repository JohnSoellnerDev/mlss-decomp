#ifndef GUARD_MARIO_BROS_PLAYER_COLLISION_H
#define GUARD_MARIO_BROS_PLAYER_COLLISION_H

#include "global.h"

struct MbPlayer;

/* The coins that every player has in a battle, at the upper edge of the screen */
#define METER_COINS      5
#define METER_TILE_EMPTY 0x513D
#define METER_TILE_COIN  0x513E

extern u16 *const gMeterTilemaps[4]; /* for every player: where they are in the tilemap */

void mb_player_let_go(struct MbPlayer *player);
u8 mb_air_mode_without_floor(u8 airMode);
u8 mb_player_take_coin(struct MbPlayer *player, s16 x, s16 y, u8 cell);
u8 mb_player_lift_pow(struct MbPlayer *player, u8 cell, s16 x, s16 y);
void mb_player_check_floor(struct MbPlayer *player);
void mb_player_check_ceiling(struct MbPlayer *player);

void mb_player_leave_ceiling(struct MbPlayer *player);
void mb_player_check_wall_at(struct MbPlayer *player, s16 x, s16 y, s32 push);
void mb_player_check_walls(struct MbPlayer *player);
void mb_player_check_field(struct MbPlayer *player);
void mb_player_skid_step(struct MbPlayer *player);

s32 mb_overlap_from_above(s32 dx, s32 dy, s32 reachX, s32 reachY);
s32 mb_overlap_from_side(s32 dx, s32 dy, s32 reachX, s32 reachY);
s32 mb_push_speed(s32 speed, u8 size, u8 otherSize);
u8 mb_player_push(struct MbPlayer *player, s32 speed, u8 otherSize);

void mb_player_lift_player(struct MbPlayer *player, struct MbPlayer *other);
void mb_players_squash_by_throw(struct MbPlayer *player, struct MbPlayer *other, s32 y, s32 otherY);
void mb_players_touch(struct MbPlayer *player, struct MbPlayer *other);
void mb_player_check_players(struct MbPlayer *player);
void mb_battle_end_round(void);
u8 mb_player_show_coins(struct MbPlayer *player);

#endif /* GUARD_MARIO_BROS_PLAYER_COLLISION_H */
