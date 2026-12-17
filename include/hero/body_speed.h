#ifndef GUARD_HERO_BODY_SPEED_H
#define GUARD_HERO_BODY_SPEED_H

#include "global.h"
#include "struct/hero_body.h"
#include "struct/hero_sprite.h"
#include "struct/world.h"

extern struct World *gWorld;

/* Animation speed 100 %: the bodies of the chains a, b and partner (each followed through child)
 * get frame 0x100 (0x100 is full speed), every sprite in gWorld->layers frame 0x10 (0x10 is full speed). */
static inline void body_speed_100(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->motionSpeed = 0x100;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->motionSpeed = 0x100;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->motionSpeed = 0x100;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->animSpeed = 0x10;
        p = p->next;
    }
}

/* Animation speed 60 %: the bodies of the chains a, b and partner (each followed through child)
 * get frame 0x99 (0x100 is full speed), every sprite in gWorld->layers frame 9 (0x10 is full speed). */
static inline void body_speed_60(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->motionSpeed = 0x99;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->motionSpeed = 0x99;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->motionSpeed = 0x99;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->animSpeed = 9;
        p = p->next;
    }
}

/* Animation speed 50 %: the bodies of the chains a, b and partner (each followed through child)
 * get frame 0x80 (0x100 is full speed), every sprite in gWorld->layers frame 8 (0x10 is full speed). */
static inline void body_speed_50(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->motionSpeed = 0x80;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->motionSpeed = 0x80;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->motionSpeed = 0x80;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->animSpeed = 8;
        p = p->next;
    }
}

/* Animation speed 40 %: the bodies of the chains a, b and partner (each followed through child)
 * get frame 0x66 (0x100 is full speed), every sprite in gWorld->layers frame 6 (0x10 is full speed). */
static inline void body_speed_40(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->motionSpeed = 0x66;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->motionSpeed = 0x66;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->motionSpeed = 0x66;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->animSpeed = 6;
        p = p->next;
    }
}

/* Animation speed 30 %: the bodies of the chains a, b and partner (each followed through child)
 * get frame 0x4C (0x100 is full speed), every sprite in gWorld->layers frame 4 (0x10 is full speed). */
static inline void body_speed_30(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->motionSpeed = 0x4C;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->motionSpeed = 0x4C;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->motionSpeed = 0x4C;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->animSpeed = 4;
        p = p->next;
    }
}

/* Animation speed 25 %: the bodies of the chains a, b and partner (each followed through child)
 * get frame 0x40 (0x100 is full speed), every sprite in gWorld->layers frame 4 (0x10 is full speed). */
static inline void body_speed_25(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->motionSpeed = 0x40;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->motionSpeed = 0x40;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->motionSpeed = 0x40;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->animSpeed = 4;
        p = p->next;
    }
}

/* Animation speed 20 %: the bodies of the chains a, b and partner (each followed through child)
 * get frame 0x33 (0x100 is full speed), every sprite in gWorld->layers frame 3 (0x10 is full speed). */
static inline void body_speed_20(struct HeroBody *a, struct HeroBody *b, struct HeroBody *partner)
{
    struct HeroBody *p;

    p = a;
    while (p != 0)
    {
        p->motionSpeed = 0x33;
        p = p->child;
    }
    p = b;
    while (p != 0)
    {
        p->motionSpeed = 0x33;
        p = p->child;
    }
    p = partner;
    while (p != 0)
    {
        p->motionSpeed = 0x33;
        p = p->child;
    }
    p = gWorld->layers;
    while (p != 0)
    {
        if (p->sprite != 0)
            p->sprite->animSpeed = 3;
        p = p->next;
    }
}

#endif // GUARD_HERO_BODY_SPEED_H
