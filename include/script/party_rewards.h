#ifndef GUARD_SCRIPT_PARTY_REWARDS_H
#define GUARD_SCRIPT_PARTY_REWARDS_H

#include "global.h"

/* New-game party setup and reward grants to the party, with a small input helper. */

void init_party_state(void);
u32 give_reward(u8 kind, u8 id, u8 amount);
void recalc_char_stats(u8 heroIdx);
void clear_byte_if_sys_flag(u8 *flag);

#endif /* GUARD_SCRIPT_PARTY_REWARDS_H */
