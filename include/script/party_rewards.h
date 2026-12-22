#ifndef GUARD_SCRIPT_PARTY_REWARDS_H
#define GUARD_SCRIPT_PARTY_REWARDS_H

#include "global.h"

/* agbcc: -fno-builtin */

void party_init(void);
u32 party_give(u8 kind, u8 id, u8 amount);
void party_update_stats(u8 bro);
void clear_on_b_button(u8 *flag);

#endif /* GUARD_SCRIPT_PARTY_REWARDS_H */
