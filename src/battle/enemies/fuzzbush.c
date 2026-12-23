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
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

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
    EFFECT_BURR_BURSTS = 0xD0C /* pink smoke */
};

extern const s32 gHeroHomeX[];
extern const s32 gHeroHomeY[];

/* Aims 40 pixels in front of a hero who is still up. */
void fuzzbush_throw_release(struct Actor *obj)
{
    struct Actor *child;
    struct Actor *mario;
    struct ActorPart *luigiPart;
    s32 dx;
    s32 dy;
    s32 duration;
    s32 half;
    s32 curve;
    u32 one;

    if (!obj->sprite->flags.animDone)
        return;
    sprite_set_action(obj, FUZZBUSH_THROWS, 0, 0);
    effect_spawn_at(EFFECT_FUZZBUSH_THROWS, BASE_PX(obj), obj);
    child = actor_spawn(obj->part, SPRITE_BURR, TO_PIXELS(obj->posX) - 6, TO_PIXELS(obj->posY),
                        TO_PIXELS(obj->posZ) + 12, obj->sprite->oam.flipX, one = 1);
    if (obj->child != NULL)
        obj_child_flags(obj, child, 1);
    else
        obj_child_flags(obj, child, 1);
    do
    {
        child->onEnd = actor_end_attack;
        share_attack(child, obj);
        contact_list_add_enemy(child);
    } while (0); /* without the loop `one` gets another register */
    child->drawGroup = obj->drawGroup;
    child->handlers[CONTACT_BODY] = burr_touch;
    child->handlers[CONTACT_JUMP] = NULL;
    child->handlers[CONTACT_HAMMER] = NULL;
    ARC_FROM_BASE(child);
    mario = &gWorld->slots[SLOT_MARIO]->body;
    luigiPart = gWorld->slots[SLOT_LUIGI]->body.part;
    if (luigiPart->id >= 0 || mario->part->id >= 0)
    {
        struct ActorPart *part = mario->part;

        if (part->id < 0)
        {
            dx = part->homeX + PIXELS(40) - PIXELS(child->u.dx);
            dy = part->homeY - PIXELS(child->dy);
        }
        else
        {
            dx = luigiPart->homeX + PIXELS(40) - PIXELS(child->u.dx);
            dy = luigiPart->homeY - PIXELS(child->dy);
        }
    }
    else
    {
        dx = gHeroHomeX[obj->work.volley.next & one] - PIXELS(child->u.dx);
        dy = gHeroHomeY[obj->work.volley.next & one] - PIXELS(child->dy);
    }
    duration = SQRT(dx * dx + dy * dy) / 0x1CC;
    half = duration / 2;
    curve = PIXELS(8) / (half * half);
    SET_ARC(child, curve, duration, dx, dy);
    child->timer = 0;
    child->targetZ = 8;
    child->state = burr_fly;
    obj->state = fuzzbush_throw_recover;
    play_sound(SE_ITEM_THROWN, -1);
}

/* Every bounce after the first is a small hop of 8 pixels to the left. targetZ: how high the hop goes, in
 * pixels */
void burr_fly(struct Actor *obj)
{
    s32 frames;
    s32 halfFrames;
    s32 curve;

    FLY_ARC_TO(obj, PIXELS(obj->targetZ));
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
            obj->u.dx = TO_PIXELS(obj->baseX);
            obj->dy = TO_PIXELS(obj->baseY);
            obj->dh = 0;
            obj->targetZ = 2;
            frames = SQRT(PIXELS(8) * PIXELS(8)) / 0x299;
            halfFrames = frames / 2;
            curve = PIXELS(obj->targetZ) / (halfFrames * halfFrames);
            SET_ARC(obj, curve, frames, -PIXELS(8), 0);
            obj->timer = 0;
        }
    }
}

s32 burr_touch(struct Actor *obj, struct Actor *other, s32 face)
{
    enemy_attack_hit(obj, other, FACE_UNKNOWN);
    effect_spawn_at(EFFECT_BURR_BURSTS, BASE_PX(obj), obj);
    actor_release(obj);
    return 0;
}

void fuzzbush_throw_recover(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, FUZZBUSH_RESTS, 0, 0);
        obj->timer = 2;
        obj->state = fuzzbush_throw_next;
    }
}

u32 fuzzbush_throw_other_first(struct Actor *obj)
{
    obj->work.volley.first = PARTY_LUIGI;
    obj->state = fuzzbush_throw_start;
    return 1;
}

u32 fuzzbush_throw(struct Actor *obj)
{
    obj->work.volley.first = PARTY_MARIO;
    obj->state = fuzzbush_throw_start;
    return 1;
}

void fuzzbush_throw_next(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        obj->work.volley.next++;
        if (--obj->work.volley.left > 0)
        {
            sprite_set_action(obj, FUZZBUSH_WINDS_UP, 0, 0);
            obj->state = fuzzbush_throw_release;
        }
        else
        {
            sprite_set_action(obj, FUZZBUSH_IS_DONE, 0, 0);
            obj->state = fuzzbush_throw_end;
        }
    }
}

void fuzzbush_throw_start(struct Actor *obj)
{
    if (!is_unpacking())
    {
        sprite_set_action(obj, FUZZBUSH_STRETCHES, 0, 0);
        obj->state = fuzzbush_throw_walk;
    }
}

void fuzzbush_throw_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, FUZZBUSH_WALKS_HOME, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void fuzzbush_throw_walk(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        MOVE_TO(obj, PIXELS(120), PIXELS(104), obj->baseZ, 0x180);
        sprite_set_action(obj, FUZZBUSH_WALKS, 0, 0);
        obj->state = fuzzbush_throw_arrive;
    }
}

void fuzzbush_throw_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work.volley.first == PARTY_MARIO)
            sprite_set_action(obj, FUZZBUSH_SHAKES_FOR_MARIO, 0, 0);
        else
            sprite_set_action(obj, FUZZBUSH_SHAKES_FOR_LUIGI, 0, 0);
        obj->timer = 4;
        obj->state = fuzzbush_throw_shake;
        play_sound(SE_APPARITION, -1);
    }
}

/* Three or four burrs. */
void fuzzbush_throw_shake(struct Actor *obj)
{
    if (obj->sprite->flags.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, FUZZBUSH_PAUSES, 0, 0);
        obj->work.volley.next = obj->work.volley.first;
        obj->work.volley.left = (mt19937_next() & 1) + 3;
        obj->state = fuzzbush_throw_raise;
    }
}

void fuzzbush_throw_raise(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, FUZZBUSH_WINDS_UP, 0, 0);
        obj->state = fuzzbush_throw_release;
    }
}
