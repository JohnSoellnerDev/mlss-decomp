#ifndef GUARD_SYSTEM_PARTY_H
#define GUARD_SYSTEM_PARTY_H

#include "global.h"

void party_init(void);
u32 party_give(u8 kind, u8 id, u8 amount);
void party_update_stats(u8 bro);
void clear_on_b_button(u8 *flag);

#endif /* GUARD_SYSTEM_PARTY_H */
