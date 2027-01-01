#ifndef GUARD_BATTLE_BATTLE_TASK_H
#define GUARD_BATTLE_BATTLE_TASK_H

#include "global.h"

#include "struct/task.h"
struct BattleParams;
class Task;
struct TaskNode;

void battle_start_music(TaskNode *node);

/* Runs a battle */
class BattleTask : public Task
{
public:
    BattleTask(u32 prio, const char *tag, BattleParams *params);
    ~BattleTask();
    virtual void run();
};

#endif /* GUARD_BATTLE_BATTLE_TASK_H */
