#ifndef GUARD_ENEMY_ENEMY_FALL_LANDING_H
#define GUARD_ENEMY_ENEMY_FALL_LANDING_H

#include "global.h"

struct Enemy;
struct Owner;

/* Enemy lunge and fall states: the fall that ends in a landing, the hop to a partner and the per-frame draw flags. */

void enemy_move_axis(struct Owner *owner, struct Enemy *ent, u32 *stateOut);
void enemy_fall_landing_step(struct Owner *owner, struct Enemy *ent, u32 *stateOut);
void enemy_hop_to_partner(struct Owner *owner, struct Enemy *ent, u32 *stateOut);
void enemy_state_step_xyz(struct Owner *owner, struct Enemy *ent, u32 *stateOut);
void enemy_update_draw_flags(struct Owner *owner, struct Enemy *ent);
void set_box_flag_1d8(struct Owner *owner, struct Enemy *ent, u32 *stateOut);
void enemy_start_fall(struct Owner *owner, struct Enemy *ent, u32 *stateOut);
void fall_landing_pick_1d8(struct Owner *owner, struct Enemy *ent, u32 *stateOut);
void enemy_seek_partner_axis(struct Owner *owner, struct Enemy *ent, u32 *stateOut);
void enemy_check_owner_box(struct Owner *owner, struct Enemy *ent);
void enemy_start_fall_alt(struct Owner *owner, struct Enemy *ent, u32 *stateOut);

#endif /* GUARD_ENEMY_ENEMY_FALL_LANDING_H */
