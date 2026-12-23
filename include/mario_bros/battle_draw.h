#ifndef GUARD_MARIO_BROS_BATTLE_DRAW_H
#define GUARD_MARIO_BROS_BATTLE_DRAW_H

#include "global.h"

struct MbPlayer;

extern const u16 gCoinAnimTiles[7]; /* offsets in VRAM; the second half of a coin is two pictures ahead */
extern const u16 gPlayerNumberTiles[4];
extern const u8 gPlayerSignLift[8]; /* pixels */

void mb_anim_coins(void);
void mb_anim_water(void);
void mb_draw_player_sign(struct MbPlayer *player, s32 lift);
void mb_draw_local_player_sign(void);
void mb_battle_reset(void);
void mb_battle_anim_wall(void);
void mb_battle_draw_players(void);

#endif /* GUARD_MARIO_BROS_BATTLE_DRAW_H */
