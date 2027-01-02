#ifndef GUARD_BATTLE_BATTLE_STEPS_H
#define GUARD_BATTLE_BATTLE_STEPS_H

#include "global.h"

struct Actor;
struct PartTemplate;
struct ResultCount;
struct TaskNode;

void hint_scene_gesture(TaskNode *owner);

void dodge_signs_show_attack(Actor *obj);

void turn_resume_action(TaskNode *owner);
void turn_start_item(TaskNode *owner);

extern u8 **gTextLangTable[];

#endif /* GUARD_BATTLE_BATTLE_STEPS_H */
