#ifndef GUARD_BATTLE_BATTLE_VRAM_H
#define GUARD_BATTLE_BATTLE_VRAM_H

#include "gba/types.h"

/* Whether tiles are still being unpacked. The files of the enemies know it as a number
 * (battle/enemies/unpacking.h). */
bool is_unpacking(void);

#endif /* GUARD_BATTLE_BATTLE_VRAM_H */
