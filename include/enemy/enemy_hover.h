#ifndef GUARD_ENEMY_ENEMY_HOVER_H
#define GUARD_ENEMY_ENEMY_HOVER_H

#include "struct/enemy_params.h"
#include "struct/field_obj.h"
#include "system/ram_routines.h"

/* What the flying enemies do in every frame. pivotZ is the height they hover at, zOffset swings around it; arcPos is
 * the angle of that swing (0x100 = a full turn) and advances with the speed of the sprite's animation. */

/* The sine of an angle, 0x100 = 1.0 */
#define SINE(angle) (gSineTable[(angle) & 0xFF] / 0x40)

#define ENEMY_BOB_ADVANCE(enemy)                                                                           \
    {                                                                                                      \
        s32 bobSpeed = (enemy)->arcStep;                                                                   \
                                                                                                           \
        (enemy)->arcPos = ((((enemy)->sprite->animSpeed * bobSpeed + 8) / 0x10) + (enemy)->arcPos) & 0xFF; \
    }

/* Bobs up and down by hover.bobAmp pixels */
#define ENEMY_BOB(enemy, hover)                                                                   \
    {                                                                                             \
        u8 amplitude = (hover).bobAmp;                                                            \
                                                                                                  \
        (enemy)->zOffset = ((enemy)->pivotZ - (enemy)->posZ) + amplitude * SINE((enemy)->arcPos); \
        ENEMY_BOB_ADVANCE(enemy);                                                                 \
    }

/* Rises or sinks towards hover.height above the ground */
#define ENEMY_KEEP_HEIGHT(enemy, hover)                          \
    {                                                            \
        u16 height = (hover).height;                             \
        u16 speed = (hover).speed;                               \
        s32 targetHeight = CELLS(height);                        \
                                                                 \
        if ((enemy)->pivotZ - (enemy)->posZ > targetHeight)      \
        {                                                        \
            (enemy)->pivotZ -= speed;                            \
            if ((enemy)->pivotZ - (enemy)->posZ <= targetHeight) \
                (enemy)->pivotZ = (enemy)->posZ + targetHeight;  \
        }                                                        \
        else if ((enemy)->pivotZ - (enemy)->posZ < targetHeight) \
        {                                                        \
            (enemy)->pivotZ += speed;                            \
            if ((enemy)->pivotZ - (enemy)->posZ >= targetHeight) \
                (enemy)->pivotZ = (enemy)->posZ + targetHeight;  \
        }                                                        \
    }

#endif /* GUARD_ENEMY_ENEMY_HOVER_H */
