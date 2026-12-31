#ifndef GUARD_BATTLE_UNUSED_LIB_H
#define GUARD_BATTLE_UNUSED_LIB_H

#include "global.h"

struct Actor;
struct ObjList;
struct ObjListNode;
struct ScreenFade;
struct ShadowSprite;
struct Sprite;

bool unused_motion_step(struct Actor *obj);
void unused_motion_start(struct Actor *m);
bool unused_fall_step(struct Actor *obj);
void unused_other_hero_go_home(struct Actor *obj);

#endif /* GUARD_BATTLE_UNUSED_LIB_H */
