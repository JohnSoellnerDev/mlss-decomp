#ifndef GUARD_ACTOR_OWNER_MOVES_H
#define GUARD_ACTOR_OWNER_MOVES_H

#include "global.h"

struct Actor;

/* The Lakipea, which throws an egg that turns into a Sharpea, and the Sharpea's own attack; at the top the end
 * of Luigi's part in the Thunder Bros. */

void thunder_adv_luigi_lands(struct Actor *actor);
void thunder_bros_luigi_back(struct Actor *obj);
void sharpea_dash_hopping(struct Actor *obj);
void sharpea_dash_run(struct Actor *obj);
void sharpea_dash_back_off(struct Actor *obj);
void sharpea_dash_stop(struct Actor *obj);
u32 sharpea_dash(struct Actor *obj);
void sharpea_dash_approach(struct Actor *obj);
void sharpea_dash_hop(struct Actor *obj);
s32 sharpea_dash_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
s32 sharpea_dash_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void lakipea_throw_hatching_release(struct Actor *obj);
void hatching_egg_first_hop(struct Actor *obj);
void hatching_egg_second_hop(struct Actor *obj);
void hatched_sharpea_hopping(struct Actor *obj);
void hatched_sharpea_run(struct Actor *obj);
void hatched_sharpea_back_off(struct Actor *obj);
void lakipea_throw_plain_release(struct Actor *obj);
void plain_egg_first_hop(struct Actor *obj);
void plain_egg_second_hop(struct Actor *obj);
void plain_egg_third_hop(struct Actor *obj);
void lakipea_throw_plain_end(struct Actor *obj);
void hatched_sharpea_uncurl(struct Actor *obj);
void lakipea_throw_hatching_end(struct Actor *obj);
s32 lakipea_egg_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
u32 lakipea_throw_plain_start(struct Actor *obj);
u32 lakipea_throw_hatching_start(struct Actor *obj);
u32 lakipea_throw_egg(struct Actor *obj);
void lakipea_throw_plain(struct Actor *obj);
void hatched_sharpea_hop(struct Actor *obj);
void lakipea_throw_hatching(struct Actor *obj);
void lakipea_egg_fall(struct Actor *obj);
void lakipea_throw_plain_look(struct Actor *obj);
void lakipea_throw_hatching_look(struct Actor *obj);
void lakipea_throw_plain_raise(struct Actor *obj);
void lakipea_throw_hatching_raise(struct Actor *obj);
void lakipea_throw_plain_swing(struct Actor *obj);
void lakipea_throw_hatching_swing(struct Actor *obj);

#endif /* GUARD_ACTOR_OWNER_MOVES_H */
