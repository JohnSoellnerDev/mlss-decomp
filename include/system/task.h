#ifndef GUARD_SYSTEM_TASK_H
#define GUARD_SYSTEM_TASK_H

#include "global.h"

struct Task;

struct Task *task_insert(struct Task *task, u8 prio, const u8 *tag);
void run_tasks(void);
bool task_is_linked(struct Task *task);
void tasks_resume_all(void);
void tasks_pause_all(void);
void task_resume(struct Task *task);
void task_pause(struct Task *task);
void task_remove(struct Task *task, u32 flags);

#endif /* GUARD_SYSTEM_TASK_H */
