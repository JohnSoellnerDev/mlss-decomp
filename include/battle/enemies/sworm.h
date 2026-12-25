#ifndef GUARD_BATTLE_ENEMIES_SWORM_H
#define GUARD_BATTLE_ENEMIES_SWORM_H

#include "global.h"

struct Actor;

void sworm_ambush_tunnel(struct Actor *obj);
void sworm_ambush_burst_out(struct Actor *obj);
s32 sworm_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);
u32 sworm_ambush(struct Actor *obj);
u32 sworm_bite(struct Actor *obj);
u32 sworm_random(struct Actor *obj);

void sworm_ambush_hang(struct Actor *obj);
void sworm_ambush_dig(struct Actor *obj);
void sworm_bite_dig(struct Actor *obj);
void sworm_retreat(struct Actor *obj);
void sworm_ambush_fall(struct Actor *obj);
void sworm_ambush_go_under(struct Actor *obj);
void sworm_bite_go_under(struct Actor *obj);
void sworm_dig_home(struct Actor *obj);
void sworm_retreat_when_calm(struct Actor *obj);

void sworm_ambush_surface(struct Actor *obj);
void sworm_bite_surface(struct Actor *obj);
void sworm_home_go_under(struct Actor *obj);
void sworm_ambush_surfaced(struct Actor *obj);
void sworm_bite_surfaced(struct Actor *obj);
void sworm_home_surface(struct Actor *obj);
void sworm_bite_rise(struct Actor *obj);
void sworm_home_rise(struct Actor *obj);

s32 sworm_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
void sworm_bite_risen(struct Actor *obj);
void sworm_home_stand(struct Actor *obj);
void sworm_bite_stand(struct Actor *obj);
void sworm_bite_rear_up(struct Actor *obj);
void sworm_bite_reared_up(struct Actor *obj);
void sworm_bite_snap(struct Actor *obj);
void sworm_bite_snapped(struct Actor *obj);
void sworm_bite_end(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_SWORM_H */
