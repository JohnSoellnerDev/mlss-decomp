#ifndef GUARD_MARIO_BROS_PANEL_DRAW_H
#define GUARD_MARIO_BROS_PANEL_DRAW_H

#include "global.h"

/* The number of the level in decimal digits (gMb.game->levelDigits) */
struct MbLevelDigits
{
    /* 0 */ u8 unk0;
    /* 1 */ u8 ones;
    /* 2 */ u8 tens;
    /* 3 */ u8 hundreds;
};

void mb_draw_hud_row(u16 age, s32 x, s32 y);
void mb_draw_hud_strip(s32 x, s32 y);

#endif /* GUARD_MARIO_BROS_PANEL_DRAW_H */
