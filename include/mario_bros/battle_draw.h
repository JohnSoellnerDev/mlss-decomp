#ifndef GUARD_MARIO_BROS_BATTLE_DRAW_H
#define GUARD_MARIO_BROS_BATTLE_DRAW_H

#include "global.h"

struct MbPlayer;

void mb_anim_coins(void);
void mb_anim_water(void);
void mb_draw_player_sign(struct MbPlayer *player, s32 lift);
void mb_draw_local_player_sign(void);
void mb_battle_reset(void);
void mb_battle_anim_wall(void);
void mb_battle_draw_players(void);

#endif /* GUARD_MARIO_BROS_BATTLE_DRAW_H */
