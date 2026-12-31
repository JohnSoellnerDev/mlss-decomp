/* Attacks of the Sworm: it digs up to the hero and bites. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/enemies/sworm.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "system/sound.h"

enum SwormWork
{
    SWORM_NO_SECOND_HIT = 3 /* never set */
};

/* The sand around it belongs to all of the pictures. */
enum SwormAction
{
    SWORM_STANDS = 0,
    SWORM_DIGS_IN = 2,
    SWORM_MOUND_COMES_UP = 3, /* only the sand is seen */
    SWORM_MOUND_CREEPS = 4,
    SWORM_COMES_OUT = 5,
    SWORM_STANDS_IN_ATTACK = 6,
    SWORM_STRETCHES = 7, /* its neck gets long and short again */
    SWORM_BITES = 8,
    SWORM_BURSTS_OUT = 9,

    SWORM_AMBUSH_WAITS = 10,
    SWORM_AMBUSH_BARES_TEETH = 11
};

enum SwormHitbox
{
    HITBOX_SWORM_BITES = 0x1349,
    HITBOX_SWORM_BURSTS_OUT = 0x138A,
    HITBOX_SWORM_AMBUSH_TEETH = 0x13CA
};

static void sworm_ambush_burst_out(struct Actor *obj);
static void sworm_dig_home(struct Actor *obj);
static void sworm_home_go_under(struct Actor *obj);
static void sworm_home_surface(struct Actor *obj);
static void sworm_home_rise(struct Actor *obj);
static void sworm_home_stand(struct Actor *obj);
static void sworm_bite_surface(struct Actor *obj);
static void sworm_bite_surfaced(struct Actor *obj);
static void sworm_bite_rise(struct Actor *obj);
static void sworm_bite_risen(struct Actor *obj);
static void sworm_bite_stand(struct Actor *obj);
static void sworm_bite_rear_up(struct Actor *obj);
static void sworm_bite_reared_up(struct Actor *obj);
static void sworm_bite_snap(struct Actor *obj);
static void sworm_bite_snapped(struct Actor *obj);
static void sworm_bite_end(struct Actor *obj);
static s32 sworm_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
static void sworm_ambush_surface(struct Actor *obj);
static void sworm_ambush_surfaced(struct Actor *obj);
static void sworm_retreat(struct Actor *obj);
static void sworm_bite_dig(struct Actor *obj);
static void sworm_ambush_dig(struct Actor *obj);
static void sworm_ambush_hang(struct Actor *obj);

/* A mound of earth creeps to the hero. */
static void sworm_ambush_tunnel(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;

        obj->arrived = 1;
        obj->motionSpeed = FIXED(1);
        obj->motionStart = 0;
        start_motion(obj);

        sprite_set_action(obj, SWORM_MOUND_CREEPS, SAME_SPRITE, 0);
        obj->timer = 8;
        obj->state = sworm_ambush_burst_out;
    }
}

u32 sworm_random(struct Actor *obj)
{
    obj->state = sworm_bite_dig;
    if (rand_below(2, mt19937_next()) != 0)
        obj->state = sworm_ambush_dig;
    return 1;
}

/* It comes up in front of the hero and bites. */
u32 sworm_bite(struct Actor *obj)
{
    obj->state = sworm_bite_dig;
    return 1;
}

/* It digs itself in and shoots out of the ground under the hero. */
u32 sworm_ambush(struct Actor *obj)
{
    obj->state = sworm_ambush_dig;
    return 1;
}

static s32 sworm_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face)
{
    struct Actor *link = &obj->part->body;
    u32 contact = enemy_hit_by_jump(link, partner, face);

    if (contact == CONTACT_PARRIED)
        sworm_retreat(link);
    return contact;
}

static void sworm_ambush_burst_out(struct Actor *obj)
{
    s32 index = obj->motionLeft;

    if (index == 0 && --obj->timer < 0)
    {
        obj->work[SWORM_NO_SECOND_HIT] = 0;
        sprite_set_action(obj, SWORM_BURSTS_OUT, SAME_SPRITE, 0);
        actor_spawn_hitbox(obj, HITBOX_SWORM_BURSTS_OUT);
        play_sound(SE_SWING, -1);
        obj->handlers[CONTACT_JUMP] = sworm_hit_by_jump;
        obj->onHit = (void(*))index;
        obj->timer = 0;

        obj->state = sworm_ambush_hang;
    }
}

static void sworm_retreat_when_calm(struct Actor *obj)
{
    if (obj->sprite->anim == SWORM_STANDS)
    {
        obj->timer = 0;
        obj->state = sworm_dig_home;
    }
}

static void sworm_dig_home(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        play_sound(SE_ENEMY_DIG, -1);
        sprite_set_action(obj, SWORM_DIGS_IN, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = sworm_home_go_under;
    }
}

static void sworm_home_go_under(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_hide(obj->sprite);

        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ;

        obj->arrived = 1;
        obj->motionSpeed = FIXED(4);
        obj->motionStart = 0;
        start_motion(obj);

        obj->state = sworm_home_surface;
    }
}

static void sworm_home_surface(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        play_sound(SE_SWING, -1);
        sprite_set_action(obj, SWORM_MOUND_COMES_UP, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = sworm_home_rise;
    }
}

static void sworm_home_rise(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SWORM_COMES_OUT, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->state = sworm_home_stand;
    }
}

static void sworm_home_stand(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SWORM_STANDS_IN_ATTACK, SAME_SPRITE, 0);
        actor_end_attack(obj);
    }
}

static void sworm_bite_go_under(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_hide(obj->sprite);

        obj->targetX = obj->target->part->homeX + PIXELS(32);
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;

        obj->arrived = 1;
        obj->motionSpeed = FIXED(2);
        obj->motionStart = 0;
        start_motion(obj);

        obj->state = sworm_bite_surface;
    }
}

static void sworm_bite_surface(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, SWORM_MOUND_COMES_UP, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->timer = 32;
        obj->state = sworm_bite_surfaced;
    }
}

static void sworm_bite_surfaced(struct Actor *obj)
{
    if (obj->sprite->animDone)
        obj->state = sworm_bite_rise;
}

static void sworm_bite_rise(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_JUMP] = sworm_hit_by_jump;
        obj->handlers[CONTACT_HAMMER] = sworm_hit_by_hammer;
        obj->handlers[3] = sworm_hit_by_hammer;
        sprite_set_action(obj, SWORM_COMES_OUT, SAME_SPRITE, 0);
        play_sound(SE_ENEMY_DIG, -1);

        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = sworm_bite_risen;
    }
}

static void sworm_bite_risen(struct Actor *obj)
{
    if (obj->sprite->animDone)
        obj->state = sworm_bite_stand;
}

static void sworm_bite_stand(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        sprite_set_action(obj, SWORM_STANDS_IN_ATTACK, SAME_SPRITE, 0);
        obj->timer = 0;
        obj->state = sworm_bite_rear_up;
    }
}

static void sworm_bite_rear_up(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        sprite_set_action(obj, SWORM_STRETCHES, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->timer = 0;
        obj->state = sworm_bite_reared_up;
    }
}

static void sworm_bite_reared_up(struct Actor *obj)
{
    if (obj->sprite->animDone)
        obj->state = sworm_bite_snap;
}

static void sworm_bite_snap(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        sprite_set_action(obj, SWORM_BITES, SAME_SPRITE, 0);
        play_sound(SE_ENEMY_STRIKE, -1);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        actor_spawn_hitbox(obj, HITBOX_SWORM_BITES);
        obj->handlers[CONTACT_HAMMER] = sworm_hit_by_hammer;
        obj->onHit = NULL;

        obj->state = sworm_bite_snapped;
    }
}

static void sworm_bite_snapped(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        obj->timer = 0;
        obj->state = sworm_bite_end;
    }
}

static void sworm_bite_end(struct Actor *obj)
{
    if (--obj->timer < 0)
    {
        contact_list_remove(obj);
        sprite_set_action(obj, SWORM_STANDS_IN_ATTACK, SAME_SPRITE, 0);
        obj->timer = 8;
        obj->state = sworm_dig_home;
    }
}

static s32 sworm_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face)
{
    struct Actor *link = &obj->part->body;
    u32 result = enemy_hit_by_hammer(link, partner, face);

    if (result == 0)
        sworm_retreat(link);
    return result;
}

static void sworm_ambush_go_under(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_hide(obj->sprite);

        obj->targetX = obj->target->part->homeX + PIXELS(32);
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;

        obj->arrived = 1;
        obj->motionSpeed = FIXED(2);
        obj->motionStart = 0;
        start_motion(obj);

        obj->state = sworm_ambush_surface;
    }
}

static void sworm_ambush_surface(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, SWORM_MOUND_COMES_UP, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->timer = 8;
        obj->state = sworm_ambush_surfaced;
    }
}

static void sworm_ambush_surfaced(struct Actor *obj)
{
    if (obj->sprite->animDone)
        obj->state = sworm_ambush_tunnel;
}

static void sworm_ambush_fall(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        s32 flag = obj->work[SWORM_NO_SECOND_HIT];

        if (flag != 0)
        {
            sprite_set_action(obj, SWORM_AMBUSH_WAITS, SAME_SPRITE, 0);
        }
        else
        {
            sprite_set_action(obj, SWORM_AMBUSH_BARES_TEETH, SAME_SPRITE, 0);
            actor_spawn_hitbox(obj, HITBOX_SWORM_AMBUSH_TEETH);
            obj->handlers[CONTACT_JUMP] = sworm_hit_by_jump;
            obj->onHit = (void(*))flag;
        }

        obj->timer = 24;
        obj->state = sworm_dig_home;
    }
}

static void sworm_retreat(struct Actor *obj)
{
    if (obj->part->hp != 0)
        obj->state = sworm_retreat_when_calm;
}

static void sworm_bite_dig(struct Actor *obj)
{
    obj->timer = 0;
    sprite_set_action(obj, SWORM_DIGS_IN, SAME_SPRITE, 0);
    play_sound(SE_ENEMY_DIG, -1);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    obj->state = sworm_bite_go_under;
}

static void sworm_ambush_dig(struct Actor *obj)
{
    sprite_set_action(obj, SWORM_DIGS_IN, SAME_SPRITE, 0);
    play_sound(SE_ENEMY_DIG, -1);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    obj->state = sworm_ambush_go_under;
}

static void sworm_ambush_hang(struct Actor *obj)
{
    if (--obj->timer < 0)
        obj->state = sworm_ambush_fall;
}
