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

static void hammer_fly(struct Actor *obj);
static void hammer_bro_jump_throw_fall(struct Actor *obj);
static void jump_hammer_fly(struct Actor *obj);
static s32 hammer_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
static void hammer_deflected(struct Actor *obj);
static void hammer_bro_throw_wind_up(struct Actor *obj);
static void hammer_bro_throw_swing(struct Actor *obj);
static void hammer_bro_jump_throw_crouch(struct Actor *obj);
static void hammer_bro_jump_throw_jump(struct Actor *obj);
static void hammer_bro_throw_end(struct Actor *obj);
static void hammer_bro_jump_throw_end(struct Actor *obj);

/* The hammer flies in an arc to the place of the target */
static void hammer_throw(struct Actor *hammer, struct Actor *obj, s32 aimXOfs, s32 aimHOfs)
{
    struct ActorPart *target;

    hammer->onEnd = actor_end_attack;
    hammer->attack = obj->attack;
    hammer->target = obj->target;

    contact_list_add_enemy(hammer);
    hammer->handlers[CONTACT_HAMMER] = hammer_hit_by_hammer;

    hammer->work[0] = obj->work[0];
    hammer->work[1] = obj->work[1];
    hammer->work[2] = obj->work[2];
    hammer->work[3] = obj->work[3];

    hammer->drawGroup = -1;
    sprite_set_action(hammer, HAMMER_SPINS, SAME_SPRITE, 0);
    hammer->ground = obj->target->part->homeZ;
    target = obj->target->part;
    hammer->dhStep =
        jump_velocity(&hammer->dx, &hammer->dy, &hammer->dh, target->homeX - (hammer->baseX - aimXOfs),
                      target->homeY - hammer->baseY, hammer->ground - (hammer->baseZ - aimHOfs), PIXELS(92),
                      FIXED(4.4), FIXED(1), NULL);
}

static void hammer_bro_throw_release(struct Actor *obj)
{
    s32 aimHOfs = 4;
    s32 aimXOfs = 10;
    struct Actor *child;

    if (obj->sprite->animDone)
    {
        /* Lets go of a hammer that flies to the target. */
        child = actor_spawn(obj->part, SPRITE_HAMMER, TO_PIXELS(obj->baseX) - 20, TO_PIXELS(obj->baseY) - 1,
                            TO_PIXELS(obj->baseZ) + 20, obj->sprite->flipX, 1);
        obj->child = child;
        child->shadow = 1;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = obj->skipHurt;

        child->state = hammer_fly;
        hammer_throw(child, obj, aimXOfs, aimHOfs);
        obj->attack = NULL;
        sprite_set_action(obj, HAMMER_BRO_THROWS, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        play_sound(SE_ENEMY_THROW, -1);
        obj->state = hammer_bro_throw_end;
    }
}

static void hammer_fly(struct Actor *obj)
{
    obj->dx = obj->dx * FIXED(1) / 256;
    obj->dy = obj->dy * FIXED(1) / 256;
    obj->dh += obj->dhStep;

    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;

    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        actor_release(obj);
    }
}

/* At the top of the jump. */
static void hammer_bro_jump_throw_release(struct Actor *obj)
{
    s32 aimHOfs = 4;
    s32 aimXOfs = 10;
    struct Actor *child;

    obj->dx = obj->dx * FIXED(0.99) / 256;
    obj->dy = obj->dy * FIXED(0.99) / 256;
    obj->dh += obj->dhStep;

    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;

    if (obj->dh <= 0)
    {
        /* Lets go of a hammer that flies to the target. */
        child = actor_spawn(obj->part, SPRITE_HAMMER, TO_PIXELS(obj->baseX) - 20, TO_PIXELS(obj->baseY) - 1,
                            TO_PIXELS(obj->baseZ) + 20, obj->sprite->flipX, 1);
        obj->child = child;
        child->shadow = 1;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = obj->skipHurt;

        child->state = jump_hammer_fly;
        hammer_throw(child, obj, aimXOfs, aimHOfs);
        obj->attack = NULL;
        sprite_set_action(obj, HAMMER_BRO_THROWS_IN_JUMP, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        play_sound(SE_ENEMY_THROW, -1);
        obj->state = hammer_bro_jump_throw_fall;
    }
}

static void hammer_bro_jump_throw_fall(struct Actor *obj)
{
    obj->dx = obj->dx * FIXED(0.99) / 256;
    obj->dy = obj->dy * FIXED(0.99) / 256;
    obj->dh += obj->dhStep;

    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;

    if (obj->dh <= 0 && obj->posZ <= obj->part->homeZ)
    {
        obj->posZ = obj->part->homeZ;
        obj->state = hammer_bro_jump_throw_end;
    }
}

static void jump_hammer_fly(struct Actor *obj)
{
    obj->dx = obj->dx * FIXED(1) / 256;
    obj->dy = obj->dy * FIXED(1) / 256;
    obj->dh += obj->dhStep;

    obj->posX = obj->baseX + obj->dx;
    obj->posY = obj->baseY + obj->dy;
    obj->posZ = obj->baseZ + obj->dh;

    if (obj->dh <= 0 && obj->posZ <= obj->ground)
    {
        obj->posZ = obj->ground;
        actor_release(obj);
    }
}

u32 hammer_bro_random(struct Actor *obj)
{
    if (rand_below(1, mt19937_next()) != 0)
        obj->state = hammer_bro_throw_wind_up;
    else
        obj->state = hammer_bro_jump_throw_crouch;

    return 1;
}

u32 hammer_bro_throw(struct Actor *obj)
{
    obj->state = hammer_bro_throw_wind_up;
    return 1;
}

u32 hammer_bro_jump_throw(struct Actor *obj)
{
    obj->state = hammer_bro_jump_throw_crouch;
    return 1;
}

static s32 hammer_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact == CONTACT_PARRIED)
    {
        obj->dx = -obj->dx / 2;
        obj->dy = 0;
        obj->dh = 0;
        obj->state = hammer_deflected;
        sprite_set_action(obj, REST_ACTION, SAME_SPRITE, 0);
    }

    return contact;
}

static void hammer_deflected(struct Actor *obj)
{
    /* A shot that a hammer knocked back falls until it is off the screen. */
    s32 x;
    s32 y;
    s32 z;
    obj->posX = obj->baseX + obj->dx;
    obj->posZ = obj->baseZ + obj->dh;
    obj->dh -= FIXED(0.37);

    x = TO_PIXELS(obj->posX);
    y = TO_PIXELS(obj->posY);
    z = TO_PIXELS(obj->posZ);
    world_to_screen(&x, &y, &z, 0);

    if (x < -16 || y > 272)
        actor_release(obj);
}

static void hammer_bro_throw_wind_up(struct Actor *obj)
{
    obj->timer = 48;
    actor_play_timed(obj, HAMMER_BRO_WINDS_UP, 27);
    obj->savedState = hammer_bro_throw_swing;
}

static void hammer_bro_throw_swing(struct Actor *obj)
{
    sprite_set_action(obj, HAMMER_BRO_WINDS_UP, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    obj->state = hammer_bro_throw_release;
}

static void hammer_bro_jump_throw_crouch(struct Actor *obj)
{
    obj->timer = 48;
    actor_play_timed(obj, HAMMER_BRO_WINDS_UP_IN_JUMP, 27);
    obj->savedState = hammer_bro_jump_throw_jump;
}

static void hammer_bro_jump_throw_jump(struct Actor *obj)
{
    obj->dhStep =
        jump_velocity(&obj->dx, &obj->dy, &obj->dh, 0, 0, 0, PIXELS(20), FIXED(4.6), FIXED(0.99), NULL);
    play_sound(SE_ENEMY_JUMP, -1);
    sprite_set_action(obj, HAMMER_BRO_WINDS_UP_IN_JUMP, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    obj->state = hammer_bro_jump_throw_release;
}

static void hammer_bro_throw_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}

static void hammer_bro_jump_throw_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
        actor_end_attack(obj);
}
