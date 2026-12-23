#ifndef GUARD_BATTLE_GAME_OVER_H
#define GUARD_BATTLE_GAME_OVER_H

#include "global.h"

struct TaskNode;

void game_over_show_text(struct TaskNode *owner);
void game_over_text_falls(struct TaskNode *owner);
void game_over_wipe_start(struct TaskNode *owner);
void game_over_wipe_close(struct TaskNode *owner);
void game_over_wipe_done(void *shape);
void game_over_end(struct TaskNode *owner);
void game_over_wipe_finish(struct TaskNode *owner);
void game_over_wipe_pause(struct TaskNode *owner);
void game_over_prepare_bg(struct TaskNode *owner);
void game_over_wait_panels(struct TaskNode *owner);
void game_over_start(void);

#endif /* GUARD_BATTLE_GAME_OVER_H */
