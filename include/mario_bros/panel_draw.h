#ifndef GUARD_MARIO_BROS_PANEL_DRAW_H
#define GUARD_MARIO_BROS_PANEL_DRAW_H

#include "global.h"

/* "PHASE n" before a stage and the sign "BONUS GAME" (gMb.game->stageTitle) */
struct MbStageTitle
{
    /* 0 */ u8 unk0;
    /* 1 */ u8 ones; /* the number of the level in decimal digits */
    /* 2 */ u8 tens;
    /* 3 */ u8 hundreds;
    /* 4 */ s32 signX; /* 24.8; comes from the right, stays for two seconds and leaves to the left */
    /* 8 */ s32 signEndX;
    /* C */ u8 signArrived;
    /* D */ u8 signTimer; /* frames in the middle; SIGN_GONE */
    /* E */ u8 colorTimer; /* the lamps of the sign blink */
    /* F */ u8 color;
};

#define SIGN_GONE 0xFF

void mb_draw_stage_title(u16 age, s32 x, s32 y);
void mb_draw_total_title(s32 x, s32 y);

#endif /* GUARD_MARIO_BROS_PANEL_DRAW_H */
