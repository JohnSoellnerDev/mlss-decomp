/* Attacks of Mom Piranha: a fireball, and lashes with a vine from close up. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/mom_piranha.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "effect/point_model.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/sound.h"

enum MomPiranhaAction
{
    MOM_PIRANHA_STANDS = 0,
    MOM_PIRANHA_OPENS_MOUTH = 2,
    MOM_PIRANHA_GATHERS_FIRE = 3,
    MOM_PIRANHA_SPITS = 4,
    MOM_PIRANHA_WALKS = 5,

    /* the lashes that start above */
    MOM_PIRANHA_HALTS = 6,
    MOM_PIRANHA_RAISES_VINE = 7,
    MOM_PIRANHA_HOLDS_VINE_HIGH = 8,
    MOM_PIRANHA_LASHES_DOWN = 9,
    MOM_PIRANHA_STOPS_VINE_LOW = 10,
    MOM_PIRANHA_LASHES_BACK_UP = 11,
    MOM_PIRANHA_TAKES_BACK_HIGH_VINE = 12,

    MOM_PIRANHA_WALKS_HOME = 13,

    /* the lashes that start below */
    MOM_PIRANHA_HALTS_VINE_DOWN = 14,
    MOM_PIRANHA_LOWERS_VINE = 15,
    MOM_PIRANHA_HOLDS_VINE_LOW = 16,
    MOM_PIRANHA_LASHES_UP = 17,
    MOM_PIRANHA_STOPS_VINE_HIGH = 18,
    MOM_PIRANHA_LASHES_BACK_DOWN = 19,
    MOM_PIRANHA_TAKES_BACK_LOW_VINE = 20
};

#define SPRITE_MOM_PIRANHA_VINE 0x40D0 /* its thorns */

enum MomPiranhaEffect
{
    EFFECT_MOM_PIRANHA_GATHERS_FIRE = 0x1BFE, /* the ball grows in her mouth */
    EFFECT_MOM_PIRANHA_SPITS = 0x1C07,        /* the map shakes */
    EFFECT_MOM_FIREBALL_BURSTS = 0x1C19,
    EFFECT_LASH_HITS = 0x1C4A,
    EFFECT_MOM_PIRANHA_DUST = 0x1C52, /* on her way to the bros */
    EFFECT_MOM_PIRANHA_DUST_HOME = 0x1C5B
};

/* Rows for actor_spawn_hitbox */
enum MomPiranhaHitbox
{
    HITBOX_LASH_DOWN = 0x1534,
    HITBOX_LASH_BACK_UP = 0x1569,
    HITBOX_LASH_UP = 0x159E,
    HITBOX_LASH_BACK_DOWN = 0x15D3
};

/* work[TURN_SIDE] */
enum LashSide
{
    LASH_FROM_ABOVE = 0,
    LASH_FROM_BELOW = 1
};

static void mom_piranha_fireball_start(Actor *obj);
static void mom_piranha_fireball_inhale(Actor *obj);
static void mom_piranha_lash_approach(Actor *obj);
static void mom_piranha_fireball_end(Actor *obj);
static void mom_fireball_top(Actor *obj);
static void mom_fireball_fall(Actor *obj);
static void mom_fireball_gone(Actor *obj);
static void mom_fireball_return(Actor *obj);
static void mom_fireball_enemies_wait(Actor *obj);

static void mom_piranha_lash_walk(Actor *obj);
static void mom_piranha_lash_ready(Actor *obj);
static s32 mom_fireball_touch(Actor *obj, Actor *partner, s32 face);
static s32 mom_fireball_hit_by_hammer(Actor *obj, Actor *partner, s32 face);

static void mom_piranha_lash_wind_up(Actor *obj);
static void mom_piranha_lash_first(Actor *obj);
static void mom_piranha_lash_swing_back(Actor *obj);
static void mom_piranha_lash_second(Actor *obj);
static void mom_piranha_lash_repeat(Actor *obj);
static void mom_piranha_lash_go_home(Actor *obj);
static void mom_piranha_lash_walk_home(Actor *obj);
static s32 mom_piranha_lash_touch(Actor *obj, Actor *partner, s32 face);

/* Up above the hero, then straight down. */
static void mom_piranha_fireball_spit(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, MOM_PIRANHA_SPITS, SAME_SPRITE, 0);
        play_sound(SE_CANNON_SHOT, -1);
        effect_spawn_at(EFFECT_MOM_PIRANHA_SPITS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        Actor *child =
            actor_spawn(obj->part, FX_SPRITE_PINK_ORB, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL + 2,
                        obj->baseZ / ONE_PIXEL + 32, obj->sprite->flipX, 1);
        obj->child = child;

        child->shadow = 6;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = obj->skipHurt;
        child->onEnd = actor_end_attack;
        child->attack = obj->attack;
        child->target = obj->target;

        contact_list_add_enemy(child);
        child->handlers[CONTACT_BODY] = mom_fireball_touch;
        child->handlers[CONTACT_HAMMER] = mom_fireball_hit_by_hammer;
        child->targetX = obj->target->part->homeX;
        child->targetY = obj->target->part->homeY;
        child->targetZ = obj->target->part->homeZ + 128 * ONE_PIXEL;

        child->arrived = 1;
        child->motionSpeed = Q8(4.0);
        child->motionStart = 0;
        start_motion(child);
        child->drawGroup = obj->drawGroup;
        child->state = mom_fireball_top;
        obj->state = mom_piranha_fireball_end;
    }
}

/* ==========================================================================
 * Mom Piranha's fireball
 * ========================================================================== */

bool mom_piranha_fireball(Actor *obj)
{
    obj->state = mom_piranha_fireball_start;
    return true;
}

static void mom_piranha_fireball_start(Actor *obj)
{
    sprite_set_action(obj, MOM_PIRANHA_OPENS_MOUTH, SAME_SPRITE, 0);
    obj->state = mom_piranha_fireball_inhale;
}

static void mom_piranha_fireball_inhale(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, MOM_PIRANHA_GATHERS_FIRE, SAME_SPRITE, 0);
        play_sound(SE_ENERGY_CHARGE, -1);
        effect_spawn_at(EFFECT_MOM_PIRANHA_GATHERS_FIRE, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->state = mom_piranha_fireball_spit;
    }
}

/* turn.time, the argument, is how often it lashes there and back. */
bool mom_piranha_lash(Actor *obj)
{
    obj->work[TURN_SIDE] = LASH_FROM_ABOVE;
    obj->state = mom_piranha_lash_approach;
    return true;
}

/* The same with the vine from below. */
bool mom_piranha_lash_other_hand(Actor *obj)
{
    obj->work[TURN_SIDE] = LASH_FROM_BELOW;
    obj->state = mom_piranha_lash_approach;
    return true;
}

static void mom_piranha_lash_approach(Actor *obj)
{
    sprite_set_action(obj, MOM_PIRANHA_WALKS, SAME_SPRITE, 0);
    obj->targetX = obj->baseX - 72 * ONE_PIXEL;
    obj->targetY = obj->baseY;
    obj->targetZ = obj->baseZ;
    obj->arrived = 1;
    obj->motionSpeed = Q8(1.5);
    obj->motionStart = 0;
    start_motion(obj);

    obj->timer = 10;
    play_sound(SE_ENEMY_CHARGE, -1);
    obj->state = mom_piranha_lash_walk;
}

static void mom_piranha_fireball_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, MOM_PIRANHA_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static void mom_fireball_top(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 8;
        obj->state = mom_fireball_fall;
    }
}

static void mom_fireball_fall(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj->targetX = obj->target->part->homeX;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->target->part->homeZ;
        obj->arrived = 1;
        obj->motionSpeed = Q8(1.4);
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = mom_fireball_gone;
    }
}

static void mom_fireball_gone(Actor *obj)
{
    if (obj->motionLeft == 0)
        actor_release(obj);
}

static void mom_fireball_fly_back(Actor *obj)
{
    obj->targetX = obj->part->homeX;
    obj->targetY = obj->part->homeY;
    obj->targetZ = obj->part->homeZ;
    obj->dx = obj->baseX / ONE_PIXEL;
    obj->dy = obj->baseY / ONE_PIXEL;
    obj->dh = obj->baseZ / ONE_PIXEL;

    s32 distX = obj->targetX - obj->dx * ONE_PIXEL;
    s32 distY = obj->targetY - obj->dy * ONE_PIXEL;
    s32 frames = gSqrt(distX * distX + distY * distY) / 0x500;
    s32 curve = 56 * ONE_PIXEL / ((frames / 2) * (frames / 2));
    if (curve == 1)
        curve = 2;

    obj->work[ARC_CURVE] = -curve;
    obj->work[ARC_FRAMES] = frames;
    obj->work[ARC_DX] = distX;
    obj->work[ARC_DY] = distY;
    obj->timer = 0;
    obj->state = mom_fireball_return;
}

/* Hit with the hammer it goes back to Mom Piranha and hurts every enemy. */
static void mom_fireball_return(Actor *obj)
{
    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;
    s32 fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->pos.z = fromMiddle * fromMiddle * obj->work[ARC_CURVE] + 56 * ONE_PIXEL + obj->dh * ONE_PIXEL;
    obj->timer++;

    if (obj->timer > obj->work[ARC_FRAMES])
    {
        effect_spawn_at(EFFECT_MOM_FIREBALL_BURSTS, obj->part->homeX / ONE_PIXEL,
                        obj->part->homeY / ONE_PIXEL, obj->part->homeZ / ONE_PIXEL, obj);
        Actor *body = &obj->part->body;
        u32 hit = (obj->target->part->id == PART_ID_MARIO ? HIT_MARIO : HIT_LUIGI) | HIT_HAMMER | HIT_COUNTER;

        for (s32 i = 0; i < SLOT_MARIO; i++)
        {
            Actor *enemy = &gWorld->slots[i]->body;

            if (enemy->side == SIDE_ENEMY)
            {
                bro_attack_hit(body->target, enemy, enemy->pos.x / ONE_PIXEL, enemy->pos.z / ONE_PIXEL, hit);
                sprite_set_action(enemy, ENEMY_HURT, SAME_SPRITE, 0);
            }
        }

        obj->targetX = 30; /* frames until they recover */
        obj->state = mom_fireball_enemies_wait;
        obj->sprite->hidden = 1;
        obj->pos.x = 300 * ONE_PIXEL; /* outside the screen */
        play_sound(SE_BLAST, -1);
    }
}

static void mom_fireball_enemies_wait(Actor *obj)
{
    if (--obj->targetX <= 0)
    {
        for (s32 i = 0; i < SLOT_MARIO; i++)
        {
            Actor *enemy = &gWorld->slots[i]->body;

            if (enemy->side == SIDE_ENEMY)
            {
                if (enemy->part->hp != 0)
                    sprite_set_action(enemy, ENEMY_STANDS, SAME_SPRITE, 0);
                else
                    enemy_defeat(enemy);
            }
        }

        obj->state = NULL;
        actor_release(obj);
    }
}

static void mom_piranha_lash_walk(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj->timer = 10;
        effect_spawn_at(EFFECT_MOM_PIRANHA_DUST, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
    }

    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_CHARGE);

        if (obj->work[TURN_SIDE] == LASH_FROM_ABOVE)
            sprite_set_action(obj, MOM_PIRANHA_HALTS, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, MOM_PIRANHA_HALTS_VINE_DOWN, SAME_SPRITE, 0);

        obj->timer = 0;
        obj->state = mom_piranha_lash_ready;
    }
}

/* The child is the vine while it lashes; it has the same actions, and no picture in the others. */
static void mom_piranha_lash_ready(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        if (obj->work[TURN_SIDE] == LASH_FROM_ABOVE)
            sprite_set_action(obj, MOM_PIRANHA_RAISES_VINE, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, MOM_PIRANHA_LOWERS_VINE, SAME_SPRITE, 0);

        Actor *child = actor_spawn(obj->part, SPRITE_MOM_PIRANHA_VINE, obj->baseX / ONE_PIXEL,
                                   obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, obj->sprite->flipX, 1);
        obj->child = child;

        child->noShadow = 1;
        child->hitOnce = obj->hitOnce;
        child->skipHurt = obj->skipHurt;
        child->onEnd = actor_end_attack;
        child->attack = obj->attack;
        child->target = obj->target;
        child->drawDepth = obj->drawDepth + 1;

        obj->state = mom_piranha_lash_wind_up;
    }
}

/* Bursts and hurts both heroes. */
static s32 mom_fireball_touch(Actor *obj, Actor *partner, s32 face)
{
    effect_spawn_at(EFFECT_MOM_FIREBALL_BURSTS, obj->target->part->homeX / ONE_PIXEL,
                    obj->target->part->homeY / ONE_PIXEL, obj->target->part->homeZ / ONE_PIXEL, obj);
    play_sound(SE_BLAST, -1);
    Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;

    if (mario->side == SIDE_HERO)
        enemy_attack_hit(obj, mario, FACE_UNKNOWN);
    if (luigi->side == SIDE_HERO)
        enemy_attack_hit(obj, luigi, FACE_UNKNOWN);

    obj->state = NULL;
    actor_release(obj);
    return 0;
}

static s32 mom_fireball_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    obj->state = mom_fireball_fly_back;
    return CONTACT_PARRIED;
}

static void mom_piranha_lash_wind_up(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->work[TURN_SIDE] == LASH_FROM_ABOVE)
            sprite_set_action(obj, MOM_PIRANHA_HOLDS_VINE_HIGH, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, MOM_PIRANHA_HOLDS_VINE_LOW, SAME_SPRITE, 0);

        obj->timer = 8;
        obj->state = mom_piranha_lash_first;
    }
}

/* ==========================================================================
 * Mom Piranha's vine lashes
 * ========================================================================== */

/* The first lash: Mom Piranha and her vine whip from above or from below, and the hit box follows the
 * vine. */
static void mom_piranha_lash_first(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        obj->hitOnce = obj->hitOnce; /* changes nothing */
        obj->skipHurt = 0;
        obj->targetX = 0; /* the lash there */

        /* One lash: the action of her and of the vine and what it hits with, for each side */
        u32 hitbox;
        play_sound(SE_VANISH, -1);

        if (obj->work[TURN_SIDE] == LASH_FROM_ABOVE)
        {
            sprite_set_action(obj, MOM_PIRANHA_LASHES_DOWN, SAME_SPRITE, 0);
            sprite_set_action(obj->child, MOM_PIRANHA_LASHES_DOWN, SAME_SPRITE, 0);
            hitbox = HITBOX_LASH_DOWN;
        }
        else
        {
            sprite_set_action(obj, MOM_PIRANHA_LASHES_UP, SAME_SPRITE, 0);
            sprite_set_action(obj->child, MOM_PIRANHA_LASHES_UP, SAME_SPRITE, 0);
            hitbox = HITBOX_LASH_UP;
        }

        gEffectFollower = actor_spawn_hitbox(obj, hitbox);
        obj->handlers[CONTACT_BODY] = mom_piranha_lash_touch;
        obj->state = mom_piranha_lash_swing_back;
    }
}

static void mom_piranha_lash_swing_back(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->work[TURN_SIDE] == LASH_FROM_ABOVE)
        {
            sprite_set_action(obj, MOM_PIRANHA_STOPS_VINE_LOW, SAME_SPRITE, 0);
            sprite_set_action(obj->child, MOM_PIRANHA_STOPS_VINE_LOW, SAME_SPRITE, 0);
        }
        else
        {
            sprite_set_action(obj, MOM_PIRANHA_STOPS_VINE_HIGH, SAME_SPRITE, 0);
            sprite_set_action(obj->child, MOM_PIRANHA_STOPS_VINE_HIGH, SAME_SPRITE, 0);
        }

        obj->timer = 8;
        obj->state = mom_piranha_lash_second;
    }
}

/* The second lash swings the vine back the other way; the lash then repeats. */
static void mom_piranha_lash_second(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        obj->targetX = 1; /* the lash back */

        /* One lash: the action of her and of the vine and what it hits with, for each side */
        u32 hitbox;
        play_sound(SE_VANISH, -1);

        /* the vine swings back: its hit box is set for the way back */
        if (obj->work[TURN_SIDE] == LASH_FROM_ABOVE)
        {
            sprite_set_action(obj, MOM_PIRANHA_LASHES_BACK_UP, SAME_SPRITE, 0);
            sprite_set_action(obj->child, MOM_PIRANHA_LASHES_BACK_UP, SAME_SPRITE, 0);
            hitbox = HITBOX_LASH_BACK_UP;
        }
        else
        {
            sprite_set_action(obj, MOM_PIRANHA_LASHES_BACK_DOWN, SAME_SPRITE, 0);
            sprite_set_action(obj->child, MOM_PIRANHA_LASHES_BACK_DOWN, SAME_SPRITE, 0);
            hitbox = HITBOX_LASH_BACK_DOWN;
        }

        gEffectFollower = actor_spawn_hitbox(obj, hitbox);
        obj->handlers[CONTACT_BODY] = mom_piranha_lash_touch;
        obj->state = mom_piranha_lash_repeat;
    }
}

/* After the lash, Mom Piranha repeats it a number of times, then takes the vine back and goes home. */
static void mom_piranha_lash_repeat(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        /* there is another lash to come */
        if (--obj->work[TURN_TIME] > 0)
        {
            if (obj->work[TURN_SIDE] == LASH_FROM_ABOVE)
                sprite_set_action(obj, MOM_PIRANHA_HOLDS_VINE_HIGH, SAME_SPRITE, 0);
            else
                sprite_set_action(obj, MOM_PIRANHA_HOLDS_VINE_LOW, SAME_SPRITE, 0);

            /* the next lash starts after 8 frames */
            obj->timer = 8;
            obj->state = mom_piranha_lash_first;
        }
        else
        {
            /* the lashes are over: the vine is gone */
            actor_release(obj->child);

            /* Mom Piranha takes back the vine, high or low */
            if (obj->work[TURN_SIDE] == LASH_FROM_ABOVE)
                sprite_set_action(obj, MOM_PIRANHA_TAKES_BACK_HIGH_VINE, SAME_SPRITE, 0);
            else
                sprite_set_action(obj, MOM_PIRANHA_TAKES_BACK_LOW_VINE, SAME_SPRITE, 0);

            obj->state = mom_piranha_lash_go_home;
        }
    }
}

static void mom_piranha_lash_go_home(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, MOM_PIRANHA_WALKS_HOME, SAME_SPRITE, 0);
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ;

        obj->arrived = 1;
        obj->motionSpeed = Q8(1.5);
        obj->motionStart = 0;
        start_motion(obj);
        obj->timer = 10;
        obj->state = mom_piranha_lash_walk_home;
    }
}

static void mom_piranha_lash_walk_home(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        obj->timer = 10;
        effect_spawn_at(EFFECT_MOM_PIRANHA_DUST_HOME, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
    }

    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, MOM_PIRANHA_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static s32 mom_piranha_lash_touch(Actor *obj, Actor *partner, s32 face)
{
    effect_spawn_at(EFFECT_LASH_HITS, partner->baseX / ONE_PIXEL, partner->baseY / ONE_PIXEL,
                    partner->baseZ / ONE_PIXEL, obj);
    enemy_attack_hit(obj, partner, FACE_UNKNOWN);

    if (obj->targetX == 0)
        obj->state = mom_piranha_lash_swing_back;
    else
        obj->state = mom_piranha_lash_repeat;

    return 0;
}
