#ifndef GUARD_BATTLE_BROS_HERO_MOVES_H
#define GUARD_BATTLE_BROS_HERO_MOVES_H

#include "global.h"
#include "battle/actor.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"

/* Lets these three bodies with all their children move, and the world's layers play their animations, at `percent` of
 * the normal speed */
inline void body_speed_set(struct Actor *a, struct Actor *b, struct Actor *partner, s32 percent)
{
    struct Actor *p;

    for (p = a; p != NULL; p = p->child)
        p->motionSpeed = percent * FIXED(1) / 100;

    for (p = b; p != NULL; p = p->child)
        p->motionSpeed = percent * FIXED(1) / 100;

    for (p = partner; p != NULL; p = p->child)
        p->motionSpeed = percent * FIXED(1) / 100;

    for (p = gWorld->layers; p != NULL; p = p->next)
    {
        if (p->sprite != NULL)
            p->sprite->animSpeed = percent * 16 / 100;
    }
}

/* The same while a timed button press is due: only for players who still have that help (`percent` 100: back to normal) */
inline void body_speed_slow(struct Actor *a, struct Actor *b, struct Actor *partner, s32 percent)
{
    if (gWorld->slowPress)
        body_speed_set(a, b, partner, percent);
    else
        body_speed_set(a, b, partner, 100);
}

/* The peak of a jump onto the target: `rise` pixels above a target without any height, and the less above it the higher
 * the target is */
inline void path_set_height_over(struct Actor *hero, struct Actor *target, s32 rise)
{
    s32 top;

    if (target == &target->part->body)
    {
        top = target->ofsZ;
    }
    else
    {
        actor_load_touch_box(target, 0);
        top = target->boxMaxZ;
    }

    top += TO_PIXELS(target->baseZ);
    top += DIV(rise * rise, rise + top * top / 64);
    hero->arcHeight = top;
}

#endif /* GUARD_BATTLE_BROS_HERO_MOVES_H */
