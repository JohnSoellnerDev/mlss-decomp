/* Attack of the Fuzzbush: burrs that bounce past the heroes. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/fuzzbush.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* throws one thing after the other */
enum VolleyWork
{
    VOLLEY_FIRST, /* index of the hero it starts with */
    VOLLEY_NEXT,
    VOLLEY_LEFT /* throws still to come */
};

enum FuzzbushAction
{
    FUZZBUSH_STRETCHES = 2,
    FUZZBUSH_WALKS = 3,
    FUZZBUSH_SHAKES_FOR_MARIO = 4, /* the crown bounces above its leg: Mario comes first */
    FUZZBUSH_SHAKES_FOR_LUIGI = 5, /* the same, but it starts downwards */
    FUZZBUSH_PAUSES = 6,
    FUZZBUSH_WINDS_UP = 7,
    FUZZBUSH_THROWS = 8,
    FUZZBUSH_RESTS = 9, /* after each throw */
    FUZZBUSH_IS_DONE = 10,
    FUZZBUSH_WALKS_HOME = 11
};

#define SPRITE_BURR 0x407F /* purple, with eyes and a mouth */

enum FuzzbushEffect
{
    EFFECT_FUZZBUSH_THROWS = 0xCFA, /* a few particles */
    EFFECT_BURR_BURSTS = 0xD0C      /* pink smoke */
};

extern const s32 gHeroHomeX[];
extern const s32 gHeroHomeY[];

static void burr_fly(struct Actor *obj);
static void fuzzbush_throw_start(struct Actor *obj);
static void fuzzbush_throw_walk(struct Actor *obj);
static void fuzzbush_throw_arrive(struct Actor *obj);
static void fuzzbush_throw_shake(struct Actor *obj);
static void fuzzbush_throw_raise(struct Actor *obj);
static void fuzzbush_throw_recover(struct Actor *obj);
static void fuzzbush_throw_next(struct Actor *obj);
static void fuzzbush_throw_end(struct Actor *obj);
static s32 burr_touch(struct Actor *obj, struct Actor *other, s32 face);

/* Aims 40 pixels in front of a hero who is still up. */
static void fuzzbush_throw_release(struct Actor *obj)
{
    struct Actor *child;
    struct Actor *mario;
    struct ActorPart *luigiPart;
    s32 dx;
    s32 dy;
    s32 duration;
    s32 half;
    s32 curve;

    if (!obj->sprite->animDone)
        return;

    sprite_set_action(obj, FUZZBUSH_THROWS, SAME_SPRITE, 0);
    effect_spawn_at(EFFECT_FUZZBUSH_THROWS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    child = actor_spawn(obj->part, SPRITE_BURR, obj->pos.x / ONE_PIXEL - 6, obj->pos.y / ONE_PIXEL,
                        obj->pos.z / ONE_PIXEL + 12, obj->sprite->flipX, 1);
    struct Actor *last = obj->child; /* never used */
    if (last == NULL)
        last = obj;

    child->shadow = 1;
    child->hitOnce = obj->hitOnce;
    child->skipHurt = obj->skipHurt;

    child->onEnd = actor_end_attack;
    child->attack = obj->attack;
    child->target = obj->target;

    contact_list_add_enemy(child);

    child->drawGroup = obj->drawGroup;
    child->handlers[CONTACT_BODY] = burr_touch;
    child->handlers[CONTACT_JUMP] = NULL;
    child->handlers[CONTACT_HAMMER] = NULL;

    child->dx = child->baseX / ONE_PIXEL;
    child->dy = child->baseY / ONE_PIXEL;
    child->dh = child->baseZ / ONE_PIXEL;

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigiPart = gWorld->slots[SLOT_LUIGI]->body.part;
    if (luigiPart->id >= 0 || mario->part->id >= 0)
    {
        struct ActorPart *part = mario->part;

        if (part->id < 0)
        {
            dx = part->homeX + 40 * ONE_PIXEL - child->dx * ONE_PIXEL;
            dy = part->homeY - child->dy * ONE_PIXEL;
        }
        else
        {
            dx = luigiPart->homeX + 40 * ONE_PIXEL - child->dx * ONE_PIXEL;
            dy = luigiPart->homeY - child->dy * ONE_PIXEL;
        }
    }
    else
    {
        dx = gHeroHomeX[obj->work[VOLLEY_NEXT] & 1] - child->dx * ONE_PIXEL;
        dy = gHeroHomeY[obj->work[VOLLEY_NEXT] & 1] - child->dy * ONE_PIXEL;
    }

    duration = gSqrt(dx * dx + dy * dy) / 460;
    half = duration / 2;
    curve = 8 * ONE_PIXEL / (half * half);

    if (curve == 1)
        curve = 2;
    child->work[ARC_CURVE] = -curve;
    child->work[ARC_FRAMES] = duration;
    child->work[ARC_DX] = dx;
    child->work[ARC_DY] = dy;

    child->timer = 0;
    child->targetZ = 8;
    child->state = burr_fly;
    obj->state = fuzzbush_throw_recover;
    play_sound(SE_ITEM_THROWN, -1);
}

/* Every bounce after the first is a small hop of 8 pixels to the left. targetZ: how high the hop goes, in
 * pixels */
static void burr_fly(struct Actor *obj)
{
    s32 frames;
    s32 halfFrames;
    s32 curve;

    s32 fromMiddle;

    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;

    fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->pos.z =
        fromMiddle * fromMiddle * obj->work[ARC_CURVE] + obj->targetZ * ONE_PIXEL + obj->dh * ONE_PIXEL;
    obj->timer++;

    if (obj->pos.z < 0)
    {
        obj->pos.z = 0;
        play_sound(SE_SOFT_LANDING, -1);

        if (obj->pos.x / ONE_PIXEL < -32)
        {
            actor_release(obj);
        }
        else
        {
            obj->dx = obj->baseX / ONE_PIXEL;
            obj->dy = obj->baseY / ONE_PIXEL;
            obj->dh = 0;
            obj->targetZ = 2;

            frames = gSqrt(8 * ONE_PIXEL * (8 * ONE_PIXEL)) / 665;
            halfFrames = frames / 2;
            curve = obj->targetZ * ONE_PIXEL / (halfFrames * halfFrames);

            if (curve == 1)
                curve = 2;
            obj->work[ARC_CURVE] = -curve;
            obj->work[ARC_FRAMES] = frames;
            obj->work[ARC_DX] = -8 * ONE_PIXEL;
            obj->work[ARC_DY] = 0;

            obj->timer = 0;
        }
    }
}

u32 fuzzbush_throw(struct Actor *obj)
{
    obj->work[VOLLEY_FIRST] = PARTY_MARIO;
    obj->state = fuzzbush_throw_start;
    return 1;
}

u32 fuzzbush_throw_other_first(struct Actor *obj)
{
    obj->work[VOLLEY_FIRST] = PARTY_LUIGI;
    obj->state = fuzzbush_throw_start;
    return 1;
}

static void fuzzbush_throw_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, FUZZBUSH_STRETCHES, SAME_SPRITE, 0);
        obj->state = fuzzbush_throw_walk;
    }
}

static void fuzzbush_throw_walk(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        obj->targetX = 120 * ONE_PIXEL;
        obj->targetY = 104 * ONE_PIXEL;
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = 0x180;
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, FUZZBUSH_WALKS, SAME_SPRITE, 0);
        obj->state = fuzzbush_throw_arrive;
    }
}

static void fuzzbush_throw_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work[VOLLEY_FIRST] == PARTY_MARIO)
            sprite_set_action(obj, FUZZBUSH_SHAKES_FOR_MARIO, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, FUZZBUSH_SHAKES_FOR_LUIGI, SAME_SPRITE, 0);

        obj->timer = 4;
        obj->state = fuzzbush_throw_shake;
        play_sound(SE_APPARITION, -1);
    }
}

/* Three or four burrs. */
static void fuzzbush_throw_shake(struct Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, FUZZBUSH_PAUSES, SAME_SPRITE, 0);
        obj->work[VOLLEY_NEXT] = obj->work[VOLLEY_FIRST];
        obj->work[VOLLEY_LEFT] = (mt19937_next() & 1) + 3;
        obj->state = fuzzbush_throw_raise;
    }
}

static void fuzzbush_throw_raise(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, FUZZBUSH_WINDS_UP, SAME_SPRITE, 0);
        obj->state = fuzzbush_throw_release;
    }
}

static void fuzzbush_throw_recover(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, FUZZBUSH_RESTS, SAME_SPRITE, 0);
        obj->timer = 2;
        obj->state = fuzzbush_throw_next;
    }
}

static void fuzzbush_throw_next(struct Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        obj->work[VOLLEY_NEXT]++;

        if (--obj->work[VOLLEY_LEFT] > 0)
        {
            sprite_set_action(obj, FUZZBUSH_WINDS_UP, SAME_SPRITE, 0);
            obj->state = fuzzbush_throw_release;
        }
        else
        {
            sprite_set_action(obj, FUZZBUSH_IS_DONE, SAME_SPRITE, 0);
            obj->state = fuzzbush_throw_end;
        }
    }
}

static void fuzzbush_throw_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, FUZZBUSH_WALKS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static s32 burr_touch(struct Actor *obj, struct Actor *other, s32 face)
{
    enemy_attack_hit(obj, other, FACE_UNKNOWN);
    effect_spawn_at(EFFECT_BURR_BURSTS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    actor_release(obj);

    return 0;
}
