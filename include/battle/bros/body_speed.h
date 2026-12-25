#ifndef GUARD_BATTLE_BROS_BODY_SPEED_H
#define GUARD_BATTLE_BROS_BODY_SPEED_H

#include "global.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/world.h"

/* body_speed_N(a, b, partner): lets these three bodies with all their children move, and the world's layers
 * play their animations, at N percent of the normal speed */
#define DEFINE_BODY_SPEED(name, percent)                                             \
    static inline void name(struct Actor *a, struct Actor *b, struct Actor *partner) \
    {                                                                                \
        struct Actor *p;                                                             \
                                                                                     \
        for (p = a; p != NULL; p = p->child)                                         \
            p->motionSpeed = FIXED(percent) / 100;                                   \
                                                                                     \
        for (p = b; p != NULL; p = p->child)                                         \
            p->motionSpeed = FIXED(percent) / 100;                                   \
                                                                                     \
        for (p = partner; p != NULL; p = p->child)                                   \
            p->motionSpeed = FIXED(percent) / 100;                                   \
                                                                                     \
        for (p = gWorld->layers; p != NULL; p = p->next)                             \
        {                                                                            \
            if (p->sprite != NULL)                                                   \
                p->sprite->animSpeed = (percent) * 16 / 100;                         \
        }                                                                            \
    }

DEFINE_BODY_SPEED(body_speed_100, 100)
DEFINE_BODY_SPEED(body_speed_60, 60)
DEFINE_BODY_SPEED(body_speed_50, 50)
DEFINE_BODY_SPEED(body_speed_40, 40)
DEFINE_BODY_SPEED(body_speed_30, 30)
DEFINE_BODY_SPEED(body_speed_25, 25)
DEFINE_BODY_SPEED(body_speed_20, 20)

/* Back to full speed once a timed button press is decided */
static inline void body_speed_reset(struct Actor *a, struct Actor *b, struct Actor *partner)
{
    if (gWorld->brosFlags.slowPress)
        body_speed_100(a, b, partner);
    else
        body_speed_100(a, b, partner);
}

#endif /* GUARD_BATTLE_BROS_BODY_SPEED_H */
