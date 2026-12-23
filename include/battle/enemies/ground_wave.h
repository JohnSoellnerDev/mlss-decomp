#ifndef GUARD_BATTLE_ENEMIES_GROUND_WAVE_H
#define GUARD_BATTLE_ENEMIES_GROUND_WAVE_H

#include "global.h"
#include "battle/battle_engine.h"
#include "battle/damage.h"
#include "struct/actor.h"
#include "struct/sprite_node.h"
#include "system/ram_routines.h"

enum GroundWaveSprite
{
    SPRITE_GROUND_WAVE = 0x403C, /* white jags with a yellow edge */
    SPRITE_SLOW_GROUND_WAVE = 0x403D /* lower, with a pink edge */
};

static inline s32 wave_node_angle(s32 i, s32 count)
{
    return DIV(i * 0x60, count) + 0x50;
}

/* The next step of a wave: it widens by self->u.dx (8.8, `speedUp` more every frame) and its `count` nodes go
 * round on the half circle that points at the bros. Those that leave the field to the top end; `HIDE_LOW`
 * hides the ones behind the menu. Leaves the radius in `radius`. */
#define WAVE_WIDEN(self, speedUp, count, HIDE_LOW)                                      \
    {                                                                                   \
        self->u.dx += speedUp;                                                          \
        self->work.circle.radius += self->u.dx;                                         \
        radius = self->work.circle.radius / 0x100;                                      \
        node = ACTOR_NODE(self);                                                        \
        prev = node;                                                                    \
        i = 0;                                                                          \
        while (node != NULL)                                                            \
        {                                                                               \
            angle = wave_node_angle(i, count);                                          \
            node->x = self->targetX + radius * (gCosineTable[angle & 0xFF] / 0x40);     \
            node->y = self->targetY + (radius * (gSineTable[angle & 0xFF] / 0x40)) / 2; \
            HIDE_LOW(node)                                                              \
            if (node->y <= 0x4000)                                                      \
            {                                                                           \
                prev->next = NULL;                                                      \
                while (node != NULL)                                                    \
                    node = sprite_node_release(node);                                   \
                break;                                                                  \
            }                                                                           \
            i++;                                                                        \
            prev = node;                                                                \
            node = node->next;                                                          \
        }                                                                               \
    }

/* The distance of a bro from the middle of the wave; the field is seen from the side, so y counts twice */
#define WAVE_DISTANCE(self, bro)                   \
    {                                              \
        dx = (bro->baseX - self->targetX) / 0x100; \
        dy = (bro->baseY - self->targetY) / 0x100; \
        distance = SQRT(dx * dx + dy * (dy << 2)); \
    }

/* The wave runs over the bro, unless it is in the air */
#define WAVE_HITS(self, bro, canBeHit)                                                                     \
    if (distance - 8 < radius && radius < distance - 8 + 0x10 && bro->baseZ >= 0 && bro->baseZ <= 0x7FF && \
        (canBeHit))                                                                                        \
        enemy_attack_hit(self, bro, 0xFF);

#endif /* GUARD_BATTLE_ENEMIES_GROUND_WAVE_H */
