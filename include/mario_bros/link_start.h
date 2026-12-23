#ifndef GUARD_MARIO_BROS_LINK_START_H
#define GUARD_MARIO_BROS_LINK_START_H

#include "global.h"
#include "mario_bros/main.h"

extern MbFn *const gLinkStartPhaseTable[4]; /* gMb.phase */

void mb_link_start_sound(void);
void mb_link_start_init(void);
void mb_link_start_wait(void);
void mb_link_start_game(void);
void mb_link_start_step(void);

#endif /* GUARD_MARIO_BROS_LINK_START_H */
