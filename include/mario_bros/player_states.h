#ifndef GUARD_MARIO_BROS_PLAYER_STATES_H
#define GUARD_MARIO_BROS_PLAYER_STATES_H

#include "global.h"

struct MbActor;
struct MbPlayer;

typedef void MbPlayerFn(struct MbPlayer *player);

extern const u16 gBurntPalette[16];  /* of a player whom a fireball or a flame has hit */
extern const u16 gFrozenPalette[16]; /* a Freezie or an icicle */
extern const u16 gPlatformTiles[3];  /* the platform of a player who comes back gets smaller */
extern const u8 gGrowPoses[6];
extern MbPlayerFn *const gPlayerStateHandlers[26]; /* enum MbPlayerState */

/* What hurts and moves a player */
void mb_player_hurt(struct MbPlayer *player, struct MbActor *actor, u16 kind);
void mb_player_state_walk(struct MbPlayer *player);
void mb_player_state_crouch(struct MbPlayer *player);
struct MbPlayer *mb_player_find_rider(struct MbPlayer *player);
void mb_player_state_squashed(struct MbPlayer *player);
void mb_player_state_lift_player(struct MbPlayer *player);
void mb_player_state_carried(struct MbPlayer *player);

/* Lifting, dropping and the platform */
void mb_player_state_lift_thing(struct MbPlayer *player);
void mb_player_state_hit(struct MbPlayer *player);
void mb_player_state_drop(struct MbPlayer *player);
void mb_player_come_back(struct MbPlayer *player);
void mb_player_state_lost(struct MbPlayer *player);
void mb_draw_platform(s32 x, s32 y, u16 tile);

/* Coming back and changing size */
void mb_player_state_come_back(struct MbPlayer *player);
void mb_player_state_on_platform(struct MbPlayer *player);
void mb_player_state_grow(struct MbPlayer *player);
void mb_player_state_shrink(struct MbPlayer *player);
void mb_player_state_bubble(struct MbPlayer *player);
void mb_player_state_idle(struct MbPlayer *player);

/* The camera, winning and the end */
void mb_player_move_camera(struct MbPlayer *player);
void mb_player_state_winner(struct MbPlayer *player);
void mb_classic_leave(void);
void mb_player_state_continue(struct MbPlayer *player);
void mb_player_state_over(struct MbPlayer *player);
u8 mb_count_players_left(void);

/* Sign, watch and the last states */
void mb_player_state_sign_fall(struct MbPlayer *player);
void mb_player_state_watch(struct MbPlayer *player);
void mb_player_state_22(struct MbPlayer *player);
void mb_player_state_23(struct MbPlayer *player);
void mb_player_state_24(struct MbPlayer *player);
void mb_player_state_25(struct MbPlayer *player);

#endif /* GUARD_MARIO_BROS_PLAYER_STATES_H */
