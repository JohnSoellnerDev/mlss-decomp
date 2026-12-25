#ifndef GUARD_BATTLE_ENEMIES_MECHA_BLOOPER_H
#define GUARD_BATTLE_ENEMIES_MECHA_BLOOPER_H

#include "global.h"

struct Actor;

void mecha_blooper_add_parts(struct Actor *obj);
void mecha_blooper_launch_part(struct Actor *obj);
void bullet_bill_get_ready(struct Actor *obj);
void bullet_bill_launched(struct Actor *obj);

void mecha_blooper_rebuild_start(struct Actor *obj);
bool mecha_blooper_rebuild(struct Actor *obj);
void bullet_bill_rise(struct Actor *obj);
void mecha_blooper_launch_end(struct Actor *obj);

u32 mecha_blooper_launch(struct Actor *obj);
u32 bullet_bill_launch(struct Actor *obj);

void mecha_blooper_init(struct Actor *obj);
void mecha_blooper_grow_parts(struct Actor *obj);
void mecha_blooper_launch_start(struct Actor *obj);
void mecha_blooper_set_up(struct Actor *obj);
void mecha_blooper_rebuild_end(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_MECHA_BLOOPER_H */
