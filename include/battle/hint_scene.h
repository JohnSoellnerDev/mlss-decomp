#ifndef GUARD_BATTLE_HINT_SCENE_H
#define GUARD_BATTLE_HINT_SCENE_H

#include "global.h"

struct TaskNode;

void hint_scene_notice(struct TaskNode *owner);
void hint_scene_other_turns(struct TaskNode *owner);
void hint_scene_other_asks(struct TaskNode *owner);
void hint_scene_tell(struct TaskNode *owner);
void hint_scene_other_wonders(struct TaskNode *owner);
void hint_scene_other_gets_it(struct TaskNode *owner);
void hint_scene_cheer(struct TaskNode *owner);
void hint_scene_end(struct TaskNode *owner);

#endif /* GUARD_BATTLE_HINT_SCENE_H */
