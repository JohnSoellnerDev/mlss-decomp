#ifndef GUARD_MARIO_BROS_CLOSE_MESSAGE_H
#define GUARD_MARIO_BROS_CLOSE_MESSAGE_H

#include "global.h"
#include "mario_bros/effect.h"

struct MbPlayer;

extern const u16 gCloseMessageNumbers[4]; /* tiles: "1" to "4" */
extern const u16 gCloseMessageY[4];       /* 24.8, every player has a line of his own */

void mb_close_message_spawn(struct MbPlayer *player);
void mb_close_message_update(struct MbEffect *effect);

#endif /* GUARD_MARIO_BROS_CLOSE_MESSAGE_H */
