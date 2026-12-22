#ifndef GUARD_HERO_WORLD_MODE_H
#define GUARD_HERO_WORLD_MODE_H

#include "global.h"
#include "struct/world.h"

extern struct World *gWorld;

/* World mode bits 4-5: the buttons (A, B) of the timed presses so far. */
static inline void world_mode_add_key(u32 key)
{
    gWorld->mode.bits.pressDone |= key;
}

/* World mode bits 4-5: set bit 4. */
static inline void world_mode_set_bit4(void)
{
    gWorld->mode.bits.pressDone |= 1;
}

/* World mode bits 4-5: set bit 5. */
static inline void world_mode_set_bit5(void)
{
    gWorld->mode.bits.pressDone |= 2;
}

/* World mode bit 2 is set (bits 2-3 hold more than bit 3). */
static inline u32 world_mode_bit2(void)
{
    return (gWorld->mode.bits.pressOpen & ~2) != 0;
}

/* World mode bit 3 is set (bits 2-3 hold more than bit 2). */
static inline u32 world_mode_bit3(void)
{
    return (gWorld->mode.bits.pressOpen & ~1) != 0;
}

/* Bits 2-3 of the world's mode byte other than those in key are set. */
static inline u32 world_mode_other_keys(u32 key)
{
    return (gWorld->mode.bits.pressOpen & ~key) != 0;
}

#endif // GUARD_HERO_WORLD_MODE_H
