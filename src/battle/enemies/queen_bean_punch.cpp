/* Attacks of Queen Bean: the punch, and the bean that hatches a Beanie. */

#include "global.h"
#include "battle/actor.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/enemies/koopalings.h"
#include "battle/enemies/queen_bean.h"
#include "battle/enemies/queen_bean_punch.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_params.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* Queen Bean */
enum PunchWork
{
    PUNCH_GOES_HOME, /* after the punch */
    PUNCH_DUST_TIMER = 3
};

/* the bean she throws */
enum BeanWork
{
    BEAN_SLOT,    /* of the Beanie that hatches from it */
    BEAN_FALL = 3 /* never read */
};

enum QueenBeanPunchEffect
{
    EFFECT_QUEEN_BEAN_PUNCH_LANDS_FAR = 0x27F5, /* the map shakes, smoke to both sides */
    EFFECT_QUEEN_BEAN_PUNCH_LANDS_NEAR = 0x2803,
    EFFECT_QUEEN_BEAN_SPITS_BEAN = 0x28F8, /* four white sparks */
    EFFECT_BEANIE_HATCHES = 0x2900,        /* a ring of smoke */
    EFFECT_QUEEN_BEAN_DUST_LEFT = 0x2971,
    EFFECT_QUEEN_BEAN_DUST_RIGHT = 0x297A
};

/* The hitboxes of her fists (actor_spawn_hitbox) */
enum QueenBeanHitbox
{
    HITBOX_QUEEN_BEAN_FAR_FIST = 0x18A6,
    HITBOX_QUEEN_BEAN_NEAR_FIST = 0x18BA
};

enum QueenBeanSound
{
    SE_BEANIE_BEAN_BOUNCES = 0x2F,
    SE_QUEEN_BEAN_WIND_UP = 0x8A
};

/* The arm she punches with: ActorPart.enemyState, which is added to the action */
enum QueenBeanArm
{
    QUEEN_BEAN_FAR_ARM = 0,
    QUEEN_BEAN_NEAR_ARM = 4
};

#define SPRITE_BEANIE_BEAN 0x403E

static void queen_bean_punch_walk(Actor *obj);
static void queen_bean_punch_land(Actor *obj);
static void queen_bean_punch_go_home(Actor *obj);
static void beanie_bean_start(Actor *bean);
static void beanie_bean_bounce(Actor *bean);
static void beanie_bean_hatch(Actor *bean);
static s32 beanie_bean_on_jump(Actor *bean, Actor *bro, s32 face);

static void queen_bean_throw_aim(Actor *obj);
static void queen_bean_throw_wind_up(Actor *obj);
static void queen_bean_punch_wind_up(Actor *obj);
static void queen_bean_punch_end(Actor *obj);
static s32 queen_bean_punch_on_hammer(Actor *obj, Actor *bro, s32 face);
static void queen_bean_throw_end(Actor *obj);

static void queen_bean_punch_approach(Actor *obj)
{
    ActorPart *bro = obj->target->part;

    if (obj->part->enemyState != QUEEN_BEAN_FAR_ARM)
    {
        obj->dx = bro->homeX / ONE_PIXEL + 46;
        path_set_end(obj, bro->homeX / ONE_PIXEL + 46, bro->homeY / ONE_PIXEL - 2, bro->homeZ / ONE_PIXEL,
                     0x100);
    }
    else
    {
        obj->dx = bro->homeX / ONE_PIXEL + 64;
        path_set_end(obj, bro->homeX / ONE_PIXEL + 64, bro->homeY / ONE_PIXEL, bro->homeZ / ONE_PIXEL, 0x100);
    }

    path_set_speed(obj, 0x100);
    sprite_set_action(obj, QUEEN_BEAN_WALKS, SAME_SPRITE, 0);
    obj->work[PUNCH_DUST_TIMER] = 0;
    obj->state = queen_bean_punch_walk;
}

static void queen_bean_punch_walk(Actor *obj)
{
    if ((obj->targetX & ~PIXEL_FRAC_MASK) != (obj->baseX & ~PIXEL_FRAC_MASK))
    {
        if (obj->work[PUNCH_DUST_TIMER] == 0)
        {
            effect_spawn_at(obj->baseX / ONE_PIXEL < obj->dx ? EFFECT_QUEEN_BEAN_DUST_RIGHT
                                                             : EFFECT_QUEEN_BEAN_DUST_LEFT,
                            obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, obj);
            obj->work[PUNCH_DUST_TIMER] = 10;
        }

        obj->work[PUNCH_DUST_TIMER]--;
    }

    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, QUEEN_BEAN_RAISES_FIST + obj->part->enemyState, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->state = queen_bean_punch_wind_up;
    }
}

static void queen_bean_punch_strike(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        obj->timer--;

        if (obj->timer == 0)
        {
            sprite_set_action(obj, QUEEN_BEAN_SWINGS_FIST + obj->part->enemyState, SAME_SPRITE, 0);
            obj->sprite->endMode = ANIM_HOLD_LAST;
            obj->sprite->animSpeed = 6;
            actor_spawn_hitbox(obj, obj->part->enemyState != QUEEN_BEAN_FAR_ARM ? HITBOX_QUEEN_BEAN_NEAR_FIST
                                                                                : HITBOX_QUEEN_BEAN_FAR_FIST);

            obj->handlers[CONTACT_HAMMER] = queen_bean_punch_on_hammer;
            obj->state = queen_bean_punch_land;
            sound_stop_song(SE_QUEEN_BEAN_WIND_UP);
            play_sound(SE_VANISH, -1);
        }
    }
}

static void queen_bean_punch_land(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, QUEEN_BEAN_FIST_LANDS + obj->part->enemyState, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        obj->sprite->animSpeed = 16;
        effect_spawn_at(obj->part->enemyState != QUEEN_BEAN_FAR_ARM ? EFFECT_QUEEN_BEAN_PUNCH_LANDS_NEAR
                                                                    : EFFECT_QUEEN_BEAN_PUNCH_LANDS_FAR,
                        obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, obj);
        obj->state = queen_bean_punch_go_home;
        play_sound(SE_BUMP, -1);
    }
}

/* Or stays, when she attacks once more. */
static void queen_bean_punch_go_home(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->work[PUNCH_GOES_HOME] != 0)
        {
            path_set_end(obj, obj->part->homeX / ONE_PIXEL, obj->part->homeY / ONE_PIXEL,
                         obj->part->homeZ / ONE_PIXEL, 0x100);
            path_set_speed(obj, 0x200);
            sprite_set_action(obj, QUEEN_BEAN_WALKS, SAME_SPRITE, 0);
            obj->work[PUNCH_DUST_TIMER] = 0;
            obj->state = queen_bean_punch_end;
        }
        else
        {
            sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
            obj->state = NULL;
        }
    }
}

/* Queen Bean walks up to the bro and punches with one arm; he can hit the fist with the hammer. */
bool queen_bean_punch_start_far(Actor *obj)
{
    obj->state = queen_bean_punch_approach;
    obj->part->enemyState = QUEEN_BEAN_FAR_ARM;
    return true;
}

/* The same with the other arm. */
bool queen_bean_punch_start_near(Actor *obj)
{
    obj->state = queen_bean_punch_approach;
    obj->part->enemyState = QUEEN_BEAN_NEAR_ARM;
    return true;
}

static void queen_bean_throw_bean(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, QUEEN_BEAN_SPITS_BEAN, SAME_SPRITE, 0);
        Actor *bean = actor_spawn_child(obj, SPRITE_BEANIE_BEAN, NULL);

        /* Moves an object from where it appeared, in pixels. */
        bean->pos.x = bean->baseX -= 12 * ONE_PIXEL;
        bean->pos.y = bean->baseY += 2 * ONE_PIXEL;
        bean->pos.z = bean->baseZ += 48 * ONE_PIXEL;
        bean->motionSpeed = 0x100;
        bean->state = beanie_bean_start;
        bean->shadow = 2;
        contact_list_add_enemy(bean);
        bean->handlers[CONTACT_JUMP] = beanie_bean_on_jump;

        effect_spawn_at(EFFECT_QUEEN_BEAN_SPITS_BEAN, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->state = queen_bean_throw_end;
        play_sound(SE_SEED, -1);
    }
}

static void beanie_bean_start(Actor *bean)
{
    ActorPart *bro = bean->part->body.target->part;

    bean->targetX = bro->homeX;
    bean->targetY = bro->homeY;
    bean->targetZ = 8 * ONE_PIXEL;
    bean->pos.vx = bean->baseX / ONE_PIXEL;
    bean->pos.vy = bean->baseY / ONE_PIXEL;
    bean->pos.vz = bean->baseZ / ONE_PIXEL;

    s32 dx = bean->targetX - bean->baseX;
    s32 dy = bean->targetY - bean->baseY;
    s32 frames = gSqrt(dx * dx + dy * dy) / 460;
    s32 fall = bean->baseZ / (frames * frames);

    bean->work[BEAN_FALL] = fall > 1 ? fall : fall < -1 ? -fall : 2;
    bean->dx = dx / ONE_PIXEL;
    bean->dy = dy / ONE_PIXEL;
    bean->dh = frames;
    bean->timer = 0;
    bean->arcHeight = 0x400;
    bean->drawDepth = bro->body.drawDepth - 10;
    bean->state = beanie_bean_bounce;
}

/* It is gone when it has left the screen on the left. */
static void beanie_bean_bounce(Actor *bean)
{
    bean->pos.x = bean->dx * bean->timer * ONE_PIXEL / bean->dh + bean->pos.vx * ONE_PIXEL;
    bean->pos.y = bean->dy * bean->timer * ONE_PIXEL / bean->dh + bean->pos.vy * ONE_PIXEL;
    bean->pos.z += bean->arcHeight;
    bean->arcHeight -= 0xCC;
    bean->sprite->rotation += 2892;
    bean->timer++;

    if (bean->pos.z <= 8 * ONE_PIXEL)
    {
        bean->pos.z = 8 * ONE_PIXEL;
        bean->arcHeight = -(bean->arcHeight << 8) / 0x180;
        play_sound(SE_BEANIE_BEAN_BOUNCES, -1);
    }

    if (bean->pos.x / ONE_PIXEL <= -32)
        actor_release(bean);
}

static void beanie_bean_fly_back(Actor *bean)
{
    bean->pos.x = bean->dx * bean->timer * ONE_PIXEL / bean->dh + bean->pos.vx * ONE_PIXEL;
    bean->pos.y = bean->dy * bean->timer * ONE_PIXEL / bean->dh + bean->pos.vy * ONE_PIXEL;
    bean->sprite->rotation -= 2892;
    bean->timer++;

    if (bean->dh <= bean->timer)
    {
        bean->pos.x = bean->targetX;
        bean->pos.y = bean->targetY;
        bean->state = beanie_bean_hatch;
    }
}

static void beanie_bean_hatch(Actor *bean)
{
    ActorPart *beanie = gWorld->slots[bean->work[BEAN_SLOT]];
    Actor *body = &beanie->body;

    beanie->sprite->flipX = beanie->flip;
    body->pos.x = beanie->homeX;
    body->pos.y = beanie->homeY;
    body->pos.z = beanie->homeZ;
    sprite_set_action(body, REST_ACTION, OWN_SPRITE, 0);
    sprite_show(body->sprite);
    effect_spawn_at(EFFECT_BEANIE_HATCHES, bean->baseX / ONE_PIXEL, bean->baseY / ONE_PIXEL,
                    bean->baseZ / ONE_PIXEL, bean);

    actor_release(bean);
    bean->state = NULL;
    play_sound(SE_SHOT_BURST, -1);
}

/* A jump on a bean parries it: for a bean of slot 3 or more, the enemy of that slot is placed in the
 * battle and the bean flies to it. */
static s32 beanie_bean_on_jump(Actor *bean, Actor *bro, s32 face)
{
    s32 hit = jump_contact_check(bean, bro, face);

    if (hit != CONTACT_PARRIED)
        return hit;

    /* the bean is put back up and stops its arc */
    bean->pos.z = 8 * ONE_PIXEL;
    bean->arcHeight = 0;

    s32 slot = bean->work[BEAN_SLOT];
    if (slot > 2)
    {
        ActorPart *part;
        const BattleEntry *battle = gWorld->pickedBattle;
        const BattlePlace *place = &gBattleLayouts[battle->layout][slot];

        /* the enemy of that slot is placed in the battle */
        part =
            place_part_in_slot(slot, battle->enemies[slot].id, place->x, place->y, place->z, place->flipX, 0);
        part->body.side = SIDE_OUT;
        gWorld->enemiesLeft--;

        /* the bean flies to the new enemy's home spot */
        bean->targetX = part->homeX;
        bean->targetY = part->homeY;
        bean->targetZ = part->homeZ;
        bean->pos.vx = bean->baseX / ONE_PIXEL;
        bean->pos.vy = bean->baseY / ONE_PIXEL;

        /* the flight: its frames depend on the distance */
        s32 dx = bean->targetX - bean->baseX;
        s32 dy = bean->targetY - bean->baseY;
        s32 frames = gSqrt(dx * dx + dy * dy) / 0x280;
        s32 fall = bean->baseZ / (frames * frames);
        bean->work[BEAN_FALL] = fall > 1 ? fall : fall < -1 ? -fall : 2;

        /* the flight's speeds are stored */
        bean->dx = dx / ONE_PIXEL;
        bean->dy = dy / ONE_PIXEL;
        bean->dh = frames;
        bean->timer = 0;
        bean->part->enemyState = 1;
        bean->state = beanie_bean_fly_back;
    }

    return CONTACT_PARRIED;
}

/* Queen Bean spits a bean that bounces towards the bro. When he jumps on it, it flies behind her and a
 * Beanie hatches from it. */
bool queen_bean_throw_start(Actor *obj)
{
    obj->state = queen_bean_throw_aim;
    obj->part->enemyState = 0;
    return true;
}

static void queen_bean_throw_aim(Actor *obj)
{
    u16 bro = ~obj->target->part->id;

    sprite_set_action(obj, bro ? QUEEN_BEAN_AIMS_AT_LUIGI : QUEEN_BEAN_AIMS_AT_MARIO, SAME_SPRITE, 0);
    obj->timer = 2;
    obj->state = queen_bean_throw_wind_up;
}

static void queen_bean_throw_wind_up(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->timer != 0)
        {
            obj->timer--;
        }
        else
        {
            sprite_set_action(obj, QUEEN_BEAN_DRAWS_BREATH, SAME_SPRITE, 0);
            obj->sprite->endMode = ANIM_HOLD_LAST;
            obj->state = queen_bean_throw_bean;
        }
    }
}

static void queen_bean_punch_wind_up(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, QUEEN_BEAN_HOLDS_FIST + obj->part->enemyState, SAME_SPRITE, 0);
        obj->timer = 3;
        obj->state = queen_bean_punch_strike;
        play_sound(SE_QUEEN_BEAN_WIND_UP, -1);
    }
}

static void queen_bean_punch_end(Actor *obj)
{
    if (obj->work[PUNCH_DUST_TIMER] == 0)
    {
        effect_spawn_at(EFFECT_QUEEN_BEAN_DUST_RIGHT, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->work[PUNCH_DUST_TIMER] = 10;
    }

    obj->work[PUNCH_DUST_TIMER] -= 1;

    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        obj->state = NULL;
    }
}

/* She does not hurt him any more. */
static s32 queen_bean_punch_on_hammer(Actor *obj, Actor *bro, s32 face)
{
    s32 hit = enemy_hit_by_hammer(obj, bro, face);

    if (hit == 0)
    {
        ActorPart *part = bro->part;

        part->body.hurt = 1;
        part->body.skipHurt = 1;
        obj->state = queen_bean_punch_go_home;
        obj->sprite->animSpeed = 16;
        return CONTACT_PARRIED;
    }

    return hit;
}

static void queen_bean_throw_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        obj->state = NULL;
    }
}
