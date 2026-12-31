#ifndef GUARD_BATTLE_BATTLE_STEPS_H
#define GUARD_BATTLE_BATTLE_STEPS_H

#include "global.h"

struct Actor;
struct PartTemplate;
struct ResultCount;
struct TaskNode;

void hint_scene_gesture(struct TaskNode *owner);

void dodge_signs_show_attack(struct Actor *obj);

void turn_resume_action(struct TaskNode *owner);
void turn_start_item(struct TaskNode *owner);

#endif /* GUARD_BATTLE_BATTLE_STEPS_H */
