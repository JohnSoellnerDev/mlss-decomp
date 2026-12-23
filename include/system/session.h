#ifndef GUARD_SYSTEM_SESSION_H
#define GUARD_SYSTEM_SESSION_H

#include "global.h"

void save_slot_store(void);

void field_start(u32 fromSave);
void session_free(void);
void session_alloc(u32 unused);
void session_restart(void);
void start_logo_or_format(void);
void key_sound_update(void);
void key_sound_set_mask(u32 mask);

#endif /* GUARD_SYSTEM_SESSION_H */
