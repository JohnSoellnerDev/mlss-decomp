/* Attacks of the Hammer Bro. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/hammer_bro.h"
#include "battle/enemies/shot.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/sound.h"

enum HammerBroAction
{
    HAMMER_BRO_WINDS_UP = 2, /* swings the hammer behind his back */
    HAMMER_BRO_THROWS = 3,
    HAMMER_BRO_WINDS_UP_IN_JUMP = 4, /* the pictures are those of 2 and 3 */
    HAMMER_BRO_THROWS_IN_JUMP = 5
};

enum ThrownHammerAction
{
    HAMMER_SPINS = 0
};

/* Lets go of a hammer that flies to the target. The caller has the locals child and target. */
#define THROW_HAMMER(obj, flyState)                                                                        \
    child =                                                                                                \
        actor_spawn((obj)->part, SPRITE_HAMMER, TO_PIXELS((obj)->baseX) - 20, TO_PIXELS((obj)->baseY) - 1, \
                    TO_PIXELS((obj)->baseZ) + 20, (obj)->sprite->oam.flipX, 1);                            \
    (obj)->child = child;                                                                                  \
    obj_child_flags(obj, child, 1);                                                                        \
    child->state = flyState;                                                                               \
    child->onEnd = actor_end_attack;                                                                       \
    share_attack(child, obj);                                                                              \
    contact_list_add_enemy(child);                                                                         \
    child->handlers[CONTACT_HAMMER] = hammer_hit_by_hammer;                                                \
    pass_work(child, obj);                                                                                 \
    child->drawGroup = -1;                                                                                 \
    PLAY(child, HAMMER_SPINS);                                                                             \
    child->ground = (obj)->target->part->homeZ;                                                            \
    target = (obj)->target->part;                                                                          \
    child->dhStep =                                                                                        \
        jump_velocity(&child->u.dx, &child->dy, &child->dh, target->homeX - (child->baseX - aimXOfs),      \
                      target->homeY - child->baseY, child->ground - (child->baseZ - aimHOfs), PIXELS(92),  \
                      FIXED(4.4), FIXED(1), NULL);                                                         \
    (obj)->attack = NULL

void hammer_bro_throw_release(struct Actor *obj)
{
    s32 aimHOfs = 4;
    s32 aimXOfs = 10;
    struct Actor *child;
    struct ActorPart *target;

    if (obj->sprite->flags.animDone)
    {
        THROW_HAMMER(obj, hammer_fly);
        PLAY_ONCE(obj, HAMMER_BRO_THROWS);
        play_sound(SE_ENEMY_THROW, -1);
        obj->state = hammer_bro_throw_end;
    }
}

void hammer_fly(struct Actor *obj)
{
    HOP_FRAME(obj, FIXED(1));
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        actor_release(obj);
    }
}

/* At the top of the jump. */
void hammer_bro_jump_throw_release(struct Actor *obj)
{
    s32 aimHOfs = 4;
    s32 aimXOfs = 10;
    struct Actor *child;
    struct ActorPart *target;

    HOP_FRAME(obj, FIXED(0.99));
    if (obj->dh <= 0)
    {
        THROW_HAMMER(obj, jump_hammer_fly);
        PLAY_ONCE(obj, HAMMER_BRO_THROWS_IN_JUMP);
        play_sound(SE_ENEMY_THROW, -1);
        obj->state = hammer_bro_jump_throw_fall;
    }
}

void hammer_bro_jump_throw_fall(struct Actor *obj)
{
    HOP_FRAME(obj, FIXED(0.99));
    if (obj->dh <= 0 && obj->posZ <= obj->part->homeZ)
    {
        obj->posZ = obj->part->homeZ;
        obj->state = hammer_bro_jump_throw_end;
    }
}

void jump_hammer_fly(struct Actor *obj)
{
    HOP_FRAME(obj, FIXED(1));
    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        actor_release(obj);
    }
}

void hammer_bro_jump_throw_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_end_attack(obj);
}

void hammer_bro_throw_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
        actor_end_attack(obj);
}

s32 hammer_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact == CONTACT_PARRIED)
    {
        KNOCK_BACK_SHOT(obj, hammer_deflected);
    }

    return contact;
}

u32 hammer_bro_jump_throw(struct Actor *obj)
{
    obj->state = hammer_bro_jump_throw_crouch;
    return 1;
}

u32 hammer_bro_throw(struct Actor *obj)
{
    obj->state = hammer_bro_throw_wind_up;
    return 1;
}

u32 hammer_bro_random(struct Actor *obj)
{
    if (RANDOM(1) != 0)
        obj->state = hammer_bro_throw_wind_up;
    else
        obj->state = hammer_bro_jump_throw_crouch;

    return 1;
}

void hammer_bro_jump_throw_crouch(struct Actor *obj)
{
    obj->timer = 48;
    actor_play_timed(obj, HAMMER_BRO_WINDS_UP_IN_JUMP, 27);
    obj->savedState = hammer_bro_jump_throw_jump;
}

void hammer_bro_throw_wind_up(struct Actor *obj)
{
    obj->timer = 48;
    actor_play_timed(obj, HAMMER_BRO_WINDS_UP, 27);
    obj->savedState = hammer_bro_throw_swing;
}

void hammer_deflected(struct Actor *obj)
{
    knocked_shot_fall(obj);
}

void hammer_bro_jump_throw_jump(struct Actor *obj)
{
    obj->dhStep =
        jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, 0, 0, 0, PIXELS(20), FIXED(4.6), FIXED(0.99), NULL);
    play_sound(SE_ENEMY_JUMP, -1);
    PLAY_ONCE(obj, HAMMER_BRO_WINDS_UP_IN_JUMP);
    obj->state = hammer_bro_jump_throw_release;
}

void hammer_bro_throw_swing(struct Actor *obj)
{
    PLAY_ONCE(obj, HAMMER_BRO_WINDS_UP);
    obj->state = hammer_bro_throw_release;
}
