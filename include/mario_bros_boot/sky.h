#ifndef GUARD_MARIO_BROS_BOOT_SKY_H
#define GUARD_MARIO_BROS_BOOT_SKY_H

#include "global.h"

#define SKY_OBJECT_COUNT 24

enum SkyObjectKind
{
    SKY_OBJECT_NONE,
    SKY_OBJECT_CLOUD,
    SKY_OBJECT_STAR
};

/* A cloud or a star. Positions and speeds are in 1/256 pixels. */
struct SkyObject
{
    /* 00 */ u8 kind;  /* enum SkyObjectKind */
    /* 01 */ u8 frame; /* index into the sprites of its kind */
    /* 02 */ u8 affineMode;
    /* 03 */ u8 matrix;
    /* 04 */ u32 x;
    /* 08 */ u32 y;
    /* 0C */ s32 speed;
    /* 10 */ u8 objMode : 2;
};

void boot_sky_init(void);
void boot_sky_step(void);

#endif /* GUARD_MARIO_BROS_BOOT_SKY_H */
