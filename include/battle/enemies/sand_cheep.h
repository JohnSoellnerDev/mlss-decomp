#ifndef GUARD_BATTLE_ENEMIES_SAND_CHEEP_H
#define GUARD_BATTLE_ENEMIES_SAND_CHEEP_H

#include "global.h"

struct Actor;

void sand_fish_approach(struct Actor *obj);
void sand_fish_emerge(struct Actor *obj);
void sand_cheep_leap_fly(struct Actor *obj);
s32 sand_cheep_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
void sharkbone_bite_open(struct Actor *obj);

void sand_cheep_leap_land(struct Actor *obj);
void sand_fish_arrive(struct Actor *obj);
u32 sharkbone_bite(struct Actor *obj);
u32 sand_cheep_leap(struct Actor *obj);
void sand_cheep_hit_wait(struct Actor *obj);
void sharkbone_bite_snap(struct Actor *obj);
void sand_cheep_leap_sink(struct Actor *obj);

void sand_fish_start(struct Actor *obj);
s32 sharkbone_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);
void sharkbone_bite_hold(struct Actor *obj);
void sand_cheep_leap_swim_off(struct Actor *obj);
void sharkbone_hit_wait(struct Actor *obj);
void sharkbone_bite_end(struct Actor *obj);
void sharkbone_bite_close(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_SAND_CHEEP_H */
