#ifndef GUARD_MARIO_BROS_PLAYER_DRAW_H
#define GUARD_MARIO_BROS_PLAYER_DRAW_H

#include "global.h"

struct MbPlayer;

void mb_figure_oam_all(void);
void mb_figure_draw_points(struct MbPlayer *player);
void mb_figure_display_step(struct MbPlayer *player);
void mb_figures_frame(void);

#endif /* GUARD_MARIO_BROS_PLAYER_DRAW_H */
