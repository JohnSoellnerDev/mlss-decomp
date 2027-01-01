#ifndef GUARD_BATTLE_UNUSED_LIB_H
#define GUARD_BATTLE_UNUSED_LIB_H

#include "global.h"

struct Actor;
struct ObjList;
struct ObjListNode;
class ScreenFade;
class ShadowSprite;
struct Sprite;

bool unused_motion_step(Actor *obj);
void unused_motion_start(Actor *m);
bool unused_fall_step(Actor *obj);
void unused_other_hero_go_home(Actor *obj);

#endif /* GUARD_BATTLE_UNUSED_LIB_H */
