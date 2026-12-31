/* Attacks of Queen Bean: the punch, and the bean that hatches a Beanie. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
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

static void queen_bean_punch_walk(struct Actor *obj);
static void queen_bean_punch_land(struct Actor *obj);
static void queen_bean_punch_go_home(struct Actor *obj);
static void beanie_bean_start(struct Actor *bean);
static void beanie_bean_bounce(struct Actor *bean);
static void beanie_bean_hatch(struct Actor *bean);
static s32 beanie_bean_on_jump(struct Actor *bean, struct Actor *bro, s32 face);
static void queen_bean_throw_aim(struct Actor *obj);
static void queen_bean_throw_wind_up(struct Actor *obj);
static void queen_bean_punch_wind_up(struct Actor *obj);
static void queen_bean_punch_end(struct Actor *obj);
static s32 queen_bean_punch_on_hammer(struct Actor *obj, struct Actor *bro, s32 face);
static void queen_bean_throw_end(struct Actor *obj);

static void queen_bean_punch_approach(struct Actor *obj)
{
    struct ActorPart *bro = obj->target->part;

    if (obj->part->enemyState != QUEEN_BEAN_FAR_ARM)
    {
        obj->dx = TO_PIXELS(bro->homeX) + 46;
        path_set_end(obj, TO_PIXELS(bro->homeX) + 46, TO_PIXELS(bro->homeY) - 2, TO_PIXELS(bro->homeZ),
                     FIXED(1));
    }
    else
    {
        obj->dx = TO_PIXELS(bro->homeX) + 64;
        path_set_end(obj, TO_PIXELS(bro->homeX) + 64, TO_PIXELS(bro->homeY), TO_PIXELS(bro->homeZ), FIXED(1));
    }

    path_set_speed(obj, FIXED(1));
    sprite_set_action(obj, QUEEN_BEAN_WALKS, SAME_SPRITE, 0);
    obj->work[PUNCH_DUST_TIMER] = 0;
    obj->state = queen_bean_punch_walk;
}

static void queen_bean_punch_walk(struct Actor *obj)
{
    if (WHOLE_PIXELS(obj->targetX) != WHOLE_PIXELS(obj->baseX))
    {
        if (obj->work[PUNCH_DUST_TIMER] == 0)
        {
            effect_spawn_at(TO_PIXELS(obj->baseX) < obj->dx ? EFFECT_QUEEN_BEAN_DUST_RIGHT
                                                            : EFFECT_QUEEN_BEAN_DUST_LEFT,
                            TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY), TO_PIXELS(obj->baseZ), obj);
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

static void queen_bean_punch_strike(struct Actor *obj)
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

static void queen_bean_punch_land(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, QUEEN_BEAN_FIST_LANDS + obj->part->enemyState, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        obj->sprite->animSpeed = ANIM_SPEED(1);
        effect_spawn_at(obj->part->enemyState != QUEEN_BEAN_FAR_ARM ? EFFECT_QUEEN_BEAN_PUNCH_LANDS_NEAR
                                                                    : EFFECT_QUEEN_BEAN_PUNCH_LANDS_FAR,
                        TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY), TO_PIXELS(obj->baseZ), obj);
        obj->state = queen_bean_punch_go_home;
        play_sound(SE_BUMP, -1);
    }
}

/* Or stays, when she attacks once more. */
static void queen_bean_punch_go_home(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->work[PUNCH_GOES_HOME] != 0)
        {
            path_set_end(obj, TO_PIXELS(obj->part->homeX), TO_PIXELS(obj->part->homeY),
                         TO_PIXELS(obj->part->homeZ), FIXED(1));
            path_set_speed(obj, FIXED(2));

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
u32 queen_bean_punch_start_far(struct Actor *obj)
{
    obj->state = queen_bean_punch_approach;
    obj->part->enemyState = QUEEN_BEAN_FAR_ARM;
    return 1;
}

/* The same with the other arm. */
u32 queen_bean_punch_start_near(struct Actor *obj)
{
    obj->state = queen_bean_punch_approach;
    obj->part->enemyState = QUEEN_BEAN_NEAR_ARM;
    return 1;
}

static void queen_bean_throw_bean(struct Actor *obj)
{
    struct Actor *bean;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, QUEEN_BEAN_SPITS_BEAN, SAME_SPRITE, 0);

        bean = actor_spawn_child(obj, SPRITE_BEANIE_BEAN, NULL);

        /* Moves an object from where it appeared, in pixels. */
        bean->posX = bean->baseX += PIXELS(-12);
        bean->posY = bean->baseY += PIXELS(2);
        bean->posZ = bean->baseZ += PIXELS(48);

        bean->motionSpeed = FIXED(1);
        bean->state = beanie_bean_start;
        bean->shadow = 2;
        contact_list_add_enemy(bean);
        bean->handlers[CONTACT_JUMP] = beanie_bean_on_jump;

        effect_spawn_at(EFFECT_QUEEN_BEAN_SPITS_BEAN, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                        TO_PIXELS(obj->baseZ), obj);
        obj->state = queen_bean_throw_end;
        play_sound(SE_SEED, -1);
    }
}

static void beanie_bean_start(struct Actor *bean)
{
    struct ActorPart *bro = bean->part->body.target->part;

    bean->targetX = bro->homeX;
    bean->targetY = bro->homeY;
    bean->targetZ = PIXELS(8);
    bean->vx = TO_PIXELS(bean->baseX);
    bean->vy = TO_PIXELS(bean->baseY);
    bean->vz = TO_PIXELS(bean->baseZ);

    s32 dx = bean->targetX - bean->baseX;
    s32 dy = bean->targetY - bean->baseY;
    s32 frames = SQRT(dx * dx + dy * dy) / 460;
    s32 fall = bean->baseZ / (frames * frames);

    bean->work[BEAN_FALL] = fall > 1 ? fall : fall < -1 ? -fall : 2;

    bean->dx = TO_PIXELS(dx);
    bean->dy = TO_PIXELS(dy);
    bean->dh = frames;
    bean->timer = 0;

    bean->arcHeight = FIXED(4);
    bean->drawDepth = bro->body.drawDepth - 10;

    bean->state = beanie_bean_bounce;
}

/* It is gone when it has left the screen on the left. */
static void beanie_bean_bounce(struct Actor *bean)
{
    bean->posX = PIXELS(bean->dx * bean->timer) / bean->dh + PIXELS(bean->vx);
    bean->posY = PIXELS(bean->dy * bean->timer) / bean->dh + PIXELS(bean->vy);
    bean->posZ += bean->arcHeight;
    bean->arcHeight -= FIXED(0.8);
    bean->sprite->rotation += 2892;
    bean->timer++;

    if (bean->posZ <= PIXELS(8))
    {
        bean->posZ = PIXELS(8);
        bean->arcHeight = -(bean->arcHeight << 8) / FIXED(1.5);
        play_sound(SE_BEANIE_BEAN_BOUNCES, -1);
    }

    if (TO_PIXELS(bean->posX) <= -32)
        actor_release(bean);
}

static void beanie_bean_fly_back(struct Actor *bean)
{
    bean->posX = PIXELS(bean->dx * bean->timer) / bean->dh + PIXELS(bean->vx);
    bean->posY = PIXELS(bean->dy * bean->timer) / bean->dh + PIXELS(bean->vy);
    bean->sprite->rotation -= 2892;

    bean->timer++;
    if (bean->dh <= bean->timer)
    {
        bean->posX = bean->targetX;
        bean->posY = bean->targetY;
        bean->state = beanie_bean_hatch;
    }
}

static void beanie_bean_hatch(struct Actor *bean)
{
    struct ActorPart *beanie;
    struct Actor *body;

    beanie = gWorld->slots[bean->work[BEAN_SLOT]];
    body = &beanie->body;
    beanie->sprite->flipX = beanie->flip;
    body->posX = beanie->homeX;
    body->posY = beanie->homeY;
    body->posZ = beanie->homeZ;

    sprite_set_action(body, REST_ACTION, OWN_SPRITE, 0);
    sprite_show(body->sprite);
    effect_spawn_at(EFFECT_BEANIE_HATCHES, TO_PIXELS(bean->baseX), TO_PIXELS(bean->baseY),
                    TO_PIXELS(bean->baseZ), bean);

    actor_release(bean);
    bean->state = NULL;
    play_sound(SE_SHOT_BURST, -1);
}

static s32 beanie_bean_on_jump(struct Actor *bean, struct Actor *bro, s32 face)
{
    struct ActorPart *part;
    const struct BattleEntry *battle;
    const struct BattlePlace *place;
    s32 slot;
    s32 hit = jump_contact_check(bean, bro, face);

    if (hit != CONTACT_PARRIED)
        return hit;

    bean->posZ = PIXELS(8);
    bean->arcHeight = 0;

    slot = bean->work[BEAN_SLOT];
    if (slot > 2)
    {
        battle = gWorld->pickedBattle;
        place = &gBattleLayouts[battle->layout][slot];
        part =
            place_part_in_slot(slot, battle->enemies[slot].id, place->x, place->y, place->z, place->flipX, 0);
        part->body.side = SIDE_OUT;
        gWorld->enemiesLeft--;

        bean->targetX = part->homeX;
        bean->targetY = part->homeY;
        bean->targetZ = part->homeZ;
        bean->vx = TO_PIXELS(bean->baseX);
        bean->vy = TO_PIXELS(bean->baseY);

        s32 dx = bean->targetX - bean->baseX;
        s32 dy = bean->targetY - bean->baseY;
        s32 frames = SQRT(dx * dx + dy * dy) / FIXED(2.5);
        s32 fall = bean->baseZ / (frames * frames);
        bean->work[BEAN_FALL] = fall > 1 ? fall : fall < -1 ? -fall : 2;

        bean->dx = TO_PIXELS(dx);
        bean->dy = TO_PIXELS(dy);
        bean->dh = frames;
        bean->timer = 0;

        bean->part->enemyState = 1;

        bean->state = beanie_bean_fly_back;
    }

    return CONTACT_PARRIED;
}

/* Queen Bean spits a bean that bounces towards the bro. When he jumps on it, it flies behind her and a
 * Beanie hatches from it. */
u32 queen_bean_throw_start(struct Actor *obj)
{
    obj->state = queen_bean_throw_aim;
    obj->part->enemyState = 0;
    return 1;
}

static void queen_bean_throw_aim(struct Actor *obj)
{
    u16 bro = ~obj->target->part->id;

    sprite_set_action(obj, bro ? QUEEN_BEAN_AIMS_AT_LUIGI : QUEEN_BEAN_AIMS_AT_MARIO, SAME_SPRITE, 0);
    obj->timer = 2;
    obj->state = queen_bean_throw_wind_up;
}

static void queen_bean_throw_wind_up(struct Actor *obj)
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

static void queen_bean_punch_wind_up(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, QUEEN_BEAN_HOLDS_FIST + obj->part->enemyState, SAME_SPRITE, 0);
        obj->timer = 3;
        obj->state = queen_bean_punch_strike;
        play_sound(SE_QUEEN_BEAN_WIND_UP, -1);
    }
}

static void queen_bean_punch_end(struct Actor *obj)
{
    if (obj->work[PUNCH_DUST_TIMER] == 0)
    {
        effect_spawn_at(EFFECT_QUEEN_BEAN_DUST_RIGHT, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY),
                        TO_PIXELS(obj->baseZ), obj);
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
static s32 queen_bean_punch_on_hammer(struct Actor *obj, struct Actor *bro, s32 face)
{
    s32 hit = enemy_hit_by_hammer(obj, bro, face);

    if (hit == 0)
    {
        struct ActorPart *part = bro->part;

        part->body.hurt = 1;
        part->body.skipHurt = 1;
        obj->state = queen_bean_punch_go_home;
        obj->sprite->animSpeed = ANIM_SPEED(1);
        return CONTACT_PARRIED;
    }

    return hit;
}

static void queen_bean_throw_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, REST_ACTION, OWN_SPRITE, 0);
        obj->state = NULL;
    }
}
