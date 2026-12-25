#ifndef GUARD_MARIO_BROS_LINK_GAME_H
#define GUARD_MARIO_BROS_LINK_GAME_H

#include "global.h"
#include "mario_bros/main.h"

/* gMb.stage in a game over the link cable; STAGE_GAME is the same as for a single player */
#define LINK_STAGE_START 0
#define LINK_STAGE_LOST  2 /* "ERROR": the other consoles do not answer any more */

extern MbFn *const gLinkGameIrqHandlers[14];
extern MbFn *const gLinkClassicStageTable[3]; /* gMb.stage */
extern MbFn *const gLinkBattleStageTable[3];
extern const u8 gLinkErrorTilesUpper[3 * 32]; /* "E", "R" and "O" */
extern const u8 gLinkErrorTilesLower[3 * 32];
extern const u8 gLinkErrorLetters[5];
extern const u16 gBattleObjPalette[0x100];

void mb_link_vblank_handler(void);
void mb_link_irq_nop(void);
void mb_link_game_init(void);
void mb_link_game_main(void);
u8 mb_link_classic_can_pause(u16 keys);
void mb_link_classic_loop(void);
void mb_link_restart(void);
void mb_link_lost_step(void);
u8 mb_link_battle_can_pause(u16 keys);
void mb_link_lost(void);
void mb_link_battle_loop(void);

#endif /* GUARD_MARIO_BROS_LINK_GAME_H */
