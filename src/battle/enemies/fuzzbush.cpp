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
    effect_spawn_at(EFFECT_FUZZBUSH_THROWS, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                    TO_PIXELS(obj->baseZ), obj);
    child = actor_spawn(obj->part, SPRITE_BURR, TO_PIXELS(obj->posX) - 6, TO_PIXELS(obj->posY),
                        TO_PIXELS(obj->posZ) + 12, obj->sprite->flipX, 1);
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

    child->dx = TO_PIXELS(child->baseX);
    child->dy = TO_PIXELS(child->baseY);
    child->dh = TO_PIXELS(child->baseZ);

    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigiPart = gWorld->slots[SLOT_LUIGI]->body.part;
    if (luigiPart->id >= 0 || mario->part->id >= 0)
    {
        struct ActorPart *part = mario->part;

        if (part->id < 0)
        {
            dx = part->homeX + PIXELS(40) - PIXELS(child->dx);
            dy = part->homeY - PIXELS(child->dy);
        }
        else
        {
            dx = luigiPart->homeX + PIXELS(40) - PIXELS(child->dx);
            dy = luigiPart->homeY - PIXELS(child->dy);
        }
    }
    else
    {
        dx = gHeroHomeX[obj->work[VOLLEY_NEXT] & 1] - PIXELS(child->dx);
        dy = gHeroHomeY[obj->work[VOLLEY_NEXT] & 1] - PIXELS(child->dy);
    }

    duration = SQRT(dx * dx + dy * dy) / 460;
    half = duration / 2;
    curve = PIXELS(8) / (half * half);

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

    obj->posX = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + PIXELS(obj->dx);
    obj->posY = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + PIXELS(obj->dy);

    fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->posZ = fromMiddle * fromMiddle * obj->work[ARC_CURVE] + PIXELS(obj->targetZ) + PIXELS(obj->dh);
    obj->timer++;

    if (obj->posZ < 0)
    {
        obj->posZ = 0;
        play_sound(SE_SOFT_LANDING, -1);

        if (TO_PIXELS(obj->posX) < -32)
        {
            actor_release(obj);
        }
        else
        {
            obj->dx = TO_PIXELS(obj->baseX);
            obj->dy = TO_PIXELS(obj->baseY);
            obj->dh = 0;
            obj->targetZ = 2;

            frames = SQRT(PIXELS(8) * PIXELS(8)) / 665;
            halfFrames = frames / 2;
            curve = PIXELS(obj->targetZ) / (halfFrames * halfFrames);

            if (curve == 1)
                curve = 2;
            obj->work[ARC_CURVE] = -curve;
            obj->work[ARC_FRAMES] = frames;
            obj->work[ARC_DX] = -PIXELS(8);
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
        obj->targetX = PIXELS(120);
        obj->targetY = PIXELS(104);
        obj->targetZ = obj->baseZ;

        obj->arrived = 1;
        obj->motionSpeed = FIXED(1.5);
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
    effect_spawn_at(EFFECT_BURR_BURSTS, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY), TO_PIXELS(obj->baseZ),
                    obj);
    actor_release(obj);

    return 0;
}
