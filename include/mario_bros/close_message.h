#ifndef GUARD_MARIO_BROS_CLOSE_MESSAGE_H
#define GUARD_MARIO_BROS_CLOSE_MESSAGE_H

#include "global.h"
#include "mario_bros/effect.h"

struct MbPlayer;

void mb_close_message_spawn(struct MbPlayer *player);
void mb_close_message_update(struct MbEffect *effect);

#endif /* GUARD_MARIO_BROS_CLOSE_MESSAGE_H */
