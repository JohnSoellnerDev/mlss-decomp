#ifndef GUARD_BATTLE_BATTLE_VRAM_H
#define GUARD_BATTLE_BATTLE_VRAM_H

#include "gba/types.h"

/* In a preload list: ends the resource groups; single resource ids follow. */
#define PRELOAD_GROUPS_END 0xFFFF

/* Whether tiles are still being unpacked. The files of the enemies know it as a number
 * (battle/enemies/unpacking.h). */
bool is_unpacking(void);

#endif /* GUARD_BATTLE_BATTLE_VRAM_H */
