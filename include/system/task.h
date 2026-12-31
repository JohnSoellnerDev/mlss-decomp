#ifndef GUARD_SYSTEM_TASK_H
#define GUARD_SYSTEM_TASK_H

#include "global.h"

struct Task;

void run_tasks(void);
bool task_is_linked(struct Task *task);
void tasks_resume_all(void);
void tasks_pause_all(void);

#endif /* GUARD_SYSTEM_TASK_H */
