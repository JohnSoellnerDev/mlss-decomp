/* Attacks of Jojora's friends Chucklissa, Hoohoolia, Oholina and Teeheena (a hug, and a roll that carries the
 * hero away) and of Jojora, who freezes the heroes. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/jojora.h"
#include "battle/enemies/jojora_friends.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/hero_sprite.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "system/sound.h"

/* one of the four sisters */
enum SisterWork
{
    SISTER_LOOK, /* 0 or 1: which of the two sets of pictures */
    SISTER_HERO, /* PARTY_* of the hero she attacks */
    SISTER_CAUGHT = 3
};

enum SisterAction
{
    SISTER_STANDS = 0,
    SISTER_IS_HIT = 1,
    SISTER_STEPS_BACK = 3,
    SISTER_COMES_CLOSER = 4,
    SISTER_OPENS_ARMS = 5,
    SISTER_HOLDS_OUT_ARMS = 6,
    SISTER_RUSHES_TO_HUG = 7,
    SISTER_WALKS_HOME = 9,

    SISTER_WINKS_AT_MARIO = 10,
    SISTER_WINKS_AT_LUIGI = 11,
    SISTER_WALKS_OFF = 12,
    SISTER_IS_AWAY = 13,   /* nothing to see: she curls up beside the screen */
    SISTER_COMES_BACK = 14 /* after she rolled */
};

enum SisterSprite
{
    SPRITE_JOJORA_ICE = 0x4111, /* a peak of ice that comes out of the ground */
    SPRITE_SISTER_0 = 0x4112,   /* the blonde ones; by sister.look. The other half hangs on the child */
    SPRITE_SISTER_0_HALF = 0x4113,
    SPRITE_SISTER_1 = 0x4114, /* the ones with pink hair */
    SPRITE_SISTER_1_HALF = 0x4115,

    SPRITE_SISTER_HUGS_MARIO = 0x4116, /* the first of the sets that show the caught bro */
    SPRITE_SISTER_HUGS_LUIGI = 0x4118,

    SPRITE_SISTER_0_ROLLS_AT_MARIO = 0x4126,
    SPRITE_SISTER_0_ROLLS_AT_LUIGI = 0x4127,
    SPRITE_SISTER_1_ROLLS_AT_MARIO = 0x4128,
    SPRITE_SISTER_1_ROLLS_AT_LUIGI = 0x4129
};

#define SISTER_HOLDS_HERO 0 /* action of the sets that show the caught bro */

enum SisterEffect
{
    EFFECT_JOJORA_FREEZES = 0x1EC0,    /* the map shakes */
    EFFECT_SISTER_HUGS_MARIO = 0x1F5B, /* hearts rise */
    EFFECT_SISTER_HUGS_LUIGI = 0x1F74,
    EFFECT_SISTER_WINKS_AT_MARIO = 0x1F8D, /* a heart */
    EFFECT_SISTER_WINKS_AT_LUIGI = 0x1F95,
    EFFECT_SISTER_CURLS_UP = 0x1FA6,   /* the map shakes */
    EFFECT_SISTER_BALL_LANDS = 0x1FC7, /* it shakes, too */
    EFFECT_SISTER_BUMP = 0x1FCF,
    EFFECT_SISTER_BALL_DUST = 0x1FDC
};

/* Rows for actor_spawn_hitbox */
enum SisterHitbox
{
    HITBOX_JOJORA_ICE = 0x173E,
    HITBOX_SISTER_ARMS = 0x178E
};

static u16 sister_ball_sprite(Actor *obj)
{
    if (obj->work[SISTER_HERO] == PARTY_MARIO)
    {
        if (obj->work[SISTER_LOOK] == 0)
            return SPRITE_SISTER_0_ROLLS_AT_MARIO;

        return SPRITE_SISTER_1_ROLLS_AT_MARIO;
    }

    if (obj->work[SISTER_LOOK] == 0)
        return SPRITE_SISTER_0_ROLLS_AT_LUIGI;

    return SPRITE_SISTER_1_ROLLS_AT_LUIGI;
}

static void sister_hug_reach(Actor *obj);
static void sister_hug_grab(Actor *obj);
static void sister_hug_release(Actor *obj);
static void sister_roll_fall(Actor *obj);
static void sister_roll_run(Actor *obj);
static void sister_roll_toss_hero(Actor *obj);
static void sister_roll_hero_fly(Actor *obj);

static void sister_add_half_0(Actor *obj);
static void sister_add_half_1(Actor *obj);
static void sister_hug_wait(Actor *obj);
static void sister_hug_arrive(Actor *obj);
static void sister_hug_wind_up(Actor *obj);

static void hero_held_wait(Actor *obj);
static void sister_hug_home(Actor *obj);
static void sister_roll_walk_home(Actor *obj);
static s32 sister_hug_touch(Actor *obj, Actor *partner, s32 face);
static void sister_roll_walk_off(Actor *obj);
static void sister_roll_curl_up(Actor *obj);
static s32 sister_roll_touch(Actor *obj, Actor *partner, s32 face);
static s32 sister_roll_hit_by_hammer(Actor *obj, Actor *partner, s32 face);

static void jojora_freeze_arrive(Actor *obj);
static void jojora_freeze_wind_up(Actor *obj);
static void jojora_taunt_walk(Actor *obj);
static void jojora_taunt_arrive(Actor *obj);
static void jojora_taunt_wait(Actor *obj);
static void jojora_taunt_end(Actor *obj);
static void jojora_freeze_end(Actor *obj);
static void jojora_ice_end(Actor *obj);

/* ==========================================================================
 * Sister hugs: the sister holds the hero
 * ========================================================================== */

static void sister_hug_step_back(Actor *obj)
{
    gEffectFollower = NULL;
    obj->drawGroup = obj->target->drawGroup;
    obj->child->drawGroup = obj->target->drawGroup;
    sprite_set_action(obj, SISTER_STEPS_BACK, SAME_SPRITE, 0);
    sprite_set_action(obj->child, SISTER_STEPS_BACK, SAME_SPRITE, 0);

    obj->targetX = obj->baseX + 16 * ONE_PIXEL;
    obj->targetY = obj->baseY;
    obj->targetZ = obj->baseZ;
    obj->motionSpeed = Q8(1.0);
    obj->arrived = 1;
    obj->motionStart = 0;
    start_motion(obj);
    obj->state = sister_hug_wait;
}

static void sister_hug_approach(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, SISTER_COMES_CLOSER, SAME_SPRITE, 0);
        sprite_set_action(obj->child, SISTER_COMES_CLOSER, SAME_SPRITE, 0);
        obj->targetX = obj->target->part->homeX + 104 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = Q8(1.0);
        obj->arrived = 1;
        obj->motionStart = 0;
        start_motion(obj);

        play_sound(SE_ENEMY_CHARGE, -1);
        obj->state = sister_hug_arrive;
    }
}

static void sister_hug_leap(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, SISTER_RUSHES_TO_HUG, SAME_SPRITE, 0);
        sprite_set_action(obj->child, SISTER_RUSHES_TO_HUG, SAME_SPRITE, 0);
        obj->hitOnce = 1;
        obj->skipHurt = 1;
        obj->onEnd = actor_end_attack;
        gEffectFollower = actor_spawn_hitbox(obj, HITBOX_SISTER_ARMS);

        obj->handlers[CONTACT_BODY] = sister_hug_touch;
        obj->work[SISTER_CAUGHT] = 0;
        obj->targetX = obj->target->part->homeX + 24 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = Q8(1.6);
        obj->arrived = 1;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = sister_hug_reach;
    }
}

/* The hero ends up between the sister's two halves. */
static void sister_hug_reach(Actor *obj)
{
    gEffectFollower->pos.x = obj->pos.x;
    gEffectFollower->pos.y = obj->pos.y;
    gEffectFollower->pos.z = obj->pos.z;
    obj->drawDepth = obj->target->drawDepth - 1;
    obj->child->drawDepth = obj->target->drawDepth + 5;

    if (obj->motionLeft == 0)
    {
        obj->drawDepth = obj->target->drawDepth;
        obj->child->drawDepth = obj->target->drawDepth + 1;
        obj->state = sister_hug_grab;
    }
}

/* While she holds the hero, one picture for both of them: by hero, sister and state of health. */
static void sister_hug_grab(Actor *obj)
{
    /* the sister goes home without the hero */
    if (obj->work[SISTER_CAUGHT] == 0)
    {
        sprite_set_action(obj, SISTER_WALKS_HOME, SAME_SPRITE, 0);
        sprite_set_action(obj->child, SISTER_WALKS_HOME, SAME_SPRITE, 0);
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ;
        obj->motionSpeed = Q8(3.0);

        obj->arrived = 1;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = sister_hug_home;
        return;
    }

    if (obj->target->onEnd != NULL)
        obj->target->onEnd(obj->target);

    /* the hero waits while he is held; his picture is hidden */
    Actor *target = obj->target;
    target->state = hero_held_wait;
    u32 poisoned = (target->part->status & STATUS_POISONED) != 0;
    sprite_hide(target->sprite);

    if (obj->work[SISTER_HERO] == PARTY_MARIO)
    {
        if (obj->work[SISTER_LOOK] == 0)
        {
            /* a poisoned hero gets the pictures with the poison */
            if (poisoned != 0)
            {
                sprite_set_action(obj->child, SISTER_HOLDS_HERO, SPRITE_SISTER_HUGS_MARIO + 8 + 1, 0);
                sprite_set_action(obj, SISTER_HOLDS_HERO, SPRITE_SISTER_HUGS_MARIO + 8, 0);
            }
            else
            {
                sprite_set_action(obj->child, SISTER_HOLDS_HERO, SPRITE_SISTER_HUGS_MARIO + 1, 0);
                sprite_set_action(obj, SISTER_HOLDS_HERO, SPRITE_SISTER_HUGS_MARIO, 0);
            }
        }
        else if (poisoned != 0)
        {
            sprite_set_action(obj->child, SISTER_HOLDS_HERO, SPRITE_SISTER_HUGS_MARIO + 12 + 1, 0);
            sprite_set_action(obj, SISTER_HOLDS_HERO, SPRITE_SISTER_HUGS_MARIO + 12, 0);
        }
        else
        {
            sprite_set_action(obj->child, SISTER_HOLDS_HERO, SPRITE_SISTER_HUGS_MARIO + 4 + 1, 0);
            sprite_set_action(obj, SISTER_HOLDS_HERO, SPRITE_SISTER_HUGS_MARIO + 4, 0);
        }

        /* the hug starts: an effect at the sister */
        effect_spawn_at(EFFECT_SISTER_HUGS_MARIO, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
    }
    else
    {
        if (obj->work[SISTER_LOOK] == 0)
        {
            if (poisoned != 0)
            {
                sprite_set_action(obj->child, SISTER_HOLDS_HERO, SPRITE_SISTER_HUGS_LUIGI + 8 + 1, 0);
                sprite_set_action(obj, SISTER_HOLDS_HERO, SPRITE_SISTER_HUGS_LUIGI + 8, 0);
            }
            else
            {
                sprite_set_action(obj->child, SISTER_HOLDS_HERO, SPRITE_SISTER_HUGS_LUIGI + 1, 0);
                sprite_set_action(obj, SISTER_HOLDS_HERO, SPRITE_SISTER_HUGS_LUIGI, 0);
            }
        }
        else if (poisoned != 0)
        {
            sprite_set_action(obj->child, SISTER_HOLDS_HERO, SPRITE_SISTER_HUGS_LUIGI + 12 + 1, 0);
            sprite_set_action(obj, SISTER_HOLDS_HERO, SPRITE_SISTER_HUGS_LUIGI + 12, 0);
        }
        else
        {
            sprite_set_action(obj->child, SISTER_HOLDS_HERO, SPRITE_SISTER_HUGS_LUIGI + 4 + 1, 0);
            sprite_set_action(obj, SISTER_HOLDS_HERO, SPRITE_SISTER_HUGS_LUIGI + 4, 0);
        }

        effect_spawn_at(EFFECT_SISTER_HUGS_LUIGI, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
    }

    /* the grip sound, then the hold goes on until the release */
    play_sound(SE_TAKE_HOLD, -1);
    obj->state = sister_hug_release;
}

/* The sister lets the hero go when her hold is over: the hero is shown again and gets hit, and the sister
 * walks home. */
static void sister_hug_release(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        /* the hero is shown again and the sister lets him go */
        sprite_show(obj->target->sprite);
        obj->target->state = NULL;
        enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);

        /* the sister stands and walks home, in her look */
        if (obj->work[SISTER_LOOK] == 0)
        {
            sprite_set_action(obj, SISTER_STANDS, SPRITE_SISTER_0, 0);
            sprite_set_action(obj->child, SISTER_STANDS, SPRITE_SISTER_0_HALF, 0);
            sprite_set_action(obj, SISTER_WALKS_HOME, SAME_SPRITE, 0);
            sprite_set_action(obj->child, SISTER_WALKS_HOME, SAME_SPRITE, 0);
        }
        else
        {
            sprite_set_action(obj, SISTER_STANDS, SPRITE_SISTER_1, 0);
            sprite_set_action(obj->child, SISTER_STANDS, SPRITE_SISTER_1_HALF, 0);
            sprite_set_action(obj, SISTER_WALKS_HOME, SAME_SPRITE, 0);
            sprite_set_action(obj->child, SISTER_WALKS_HOME, SAME_SPRITE, 0);
        }

        /* the sister walks to her home spot */
        obj->targetX = obj->part->homeX;
        obj->targetY = obj->part->homeY;
        obj->targetZ = obj->part->homeZ;
        obj->motionSpeed = Q8(3.0);
        obj->arrived = 1;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = sister_hug_home;
    }
}

/* ==========================================================================
 * Sister rolls: the sister curls up and rolls
 * ========================================================================== */

static void sister_roll_start(Actor *obj)
{
    obj->drawGroup = obj->target->drawGroup;
    obj->child->drawGroup = obj->target->drawGroup;
    obj->drawDepth = obj->target->drawDepth;
    obj->child->drawDepth = obj->target->drawDepth + 1;

    if (obj->work[SISTER_HERO] == PARTY_MARIO)
    {
        sprite_set_action(obj, SISTER_WINKS_AT_MARIO, SAME_SPRITE, 0);
        sprite_set_action(obj->child, SISTER_WINKS_AT_MARIO, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_SISTER_WINKS_AT_MARIO, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
    }
    else
    {
        sprite_set_action(obj, SISTER_WINKS_AT_LUIGI, SAME_SPRITE, 0);
        sprite_set_action(obj->child, SISTER_WINKS_AT_LUIGI, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_SISTER_WINKS_AT_LUIGI, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
    }

    play_sound(SE_WIND_UP, -1);
    obj->state = sister_roll_walk_off;
}

/* u.dx keeps the shadow for sister_roll_toss_hero; targetZ is the speed she rises or falls at. */
static void sister_roll_launch(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_hide(obj->child->sprite);
        obj->child->attached = 0;
        sprite_set_action(obj, ONLY_ACTION, sister_ball_sprite(obj), 0);
        obj->pos.y = obj->target->part->homeY;
        obj->pos.z += 48 * ONE_PIXEL;
        obj->dh = 0;
        obj->targetZ = 3 * ONE_PIXEL;

        obj->dx = obj->shadow;
        obj->noShadow = 0;
        obj->shadow = 3;
        contact_list_add_enemy(obj);
        obj->handlers[CONTACT_BODY] = sister_roll_touch;
        obj->handlers[CONTACT_HAMMER] = sister_roll_hit_by_hammer;
        obj->state = sister_roll_fall;
    }
}

static void sister_roll_fall(Actor *obj)
{
    obj->pos.x -= 3 * ONE_PIXEL;
    obj->pos.z += obj->targetZ;
    obj->targetZ -= 0x33;
    obj->sprite->rotation += 256;

    if (obj->pos.z <= 48 * ONE_PIXEL)
    {
        play_sound(SE_THUD, -1);
        play_sound(SE_ENEMY_CHARGE, -1);
        effect_spawn_at(EFFECT_SISTER_BALL_LANDS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->pos.z = 48 * ONE_PIXEL;
        obj->timer = 10;
        obj->state = sister_roll_run;
    }
}

/* Takes the hero along to the left edge. */
static void sister_roll_run(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(EFFECT_SISTER_BALL_DUST, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL - 48, obj);
        obj->timer = 10;
    }

    obj->drawDepth = obj->target->drawDepth + 5;
    obj->pos.x -= 3 * ONE_PIXEL;
    obj->sprite->rotation += 256;
    if (obj->target->state == hero_held_wait)
        obj->target->pos.x -= 3 * ONE_PIXEL;

    if (obj->pos.x / ONE_PIXEL <= -64)
    {
        sound_stop_song(SE_ENEMY_CHARGE);
        play_sound(SE_BLAST, -1);
        effect_spawn_at(EFFECT_SISTER_BUMP, 0, obj->child->child->baseY / ONE_PIXEL,
                        obj->child->child->baseZ / ONE_PIXEL - 48, obj);
        obj->state = sister_roll_toss_hero;
    }
}

/* The hero flies back from there; targetZ keeps sister.look, as the arc takes its place. */
static void sister_roll_toss_hero(Actor *obj)
{
    obj->shadow = obj->dx;
    obj->noShadow = 0;
    contact_list_remove(obj);
    obj->targetZ = obj->work[SISTER_LOOK];
    obj->targetX = obj->target->part->homeX;
    obj->targetY = obj->target->part->homeY;
    obj->dx = obj->target->pos.x / ONE_PIXEL;
    obj->dy = obj->target->pos.y / ONE_PIXEL;
    obj->dh = obj->target->pos.z / ONE_PIXEL;

    s32 distX = obj->targetX - obj->dx * ONE_PIXEL;
    s32 distY = obj->targetY - obj->dy * ONE_PIXEL;
    s32 frames = gSqrt(distX * distX + distY * distY) / 0x380;
    s32 curve = 48 * ONE_PIXEL / ((frames / 2) * (frames / 2));
    if (curve == 1)
        curve = 2;

    obj->work[ARC_CURVE] = -curve;
    obj->work[ARC_FRAMES] = frames;
    obj->work[ARC_DX] = distX;
    obj->work[ARC_DY] = distY;
    obj->timer = 0;
    obj->state = sister_roll_hero_fly;
}

/* The hero flies through the air on an arc after the sister's roll; when he lands, the sister comes back
 * to her place. */
static void sister_roll_hero_fly(Actor *obj)
{
    obj->target->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->target->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;

    /* the arc: the height is highest in the middle of the way */
    s32 fromApex = obj->timer - obj->work[ARC_FRAMES] / 2;
    s32 drop = (fromApex * fromApex) * obj->work[ARC_CURVE];
    s32 apexH = obj->dh * ONE_PIXEL + 48 * ONE_PIXEL;
    obj->target->pos.z = drop + apexH;
    obj->timer++;

    if (obj->timer >= obj->work[ARC_FRAMES] / 2)
    {
        Actor *landed = obj->target;

        /* the hero has reached the ground: he is hit and the sister comes back */
        if (landed->pos.z <= 0)
        {
            landed->pos.z = landed->part->homeZ;
            obj->work[SISTER_LOOK] = obj->targetZ;
            landed->state = NULL;
            enemy_attack_hit(obj, landed, FACE_UNKNOWN);
            sprite_show(obj->child->sprite);

            /* the sister's look decides the picture */
            if (obj->work[SISTER_LOOK] == 0)
            {
                sprite_set_action(obj, SISTER_STANDS, SPRITE_SISTER_0, 0);
                sprite_set_action(obj, SISTER_COMES_BACK, SAME_SPRITE, 0);
                sprite_set_action(obj->child, SISTER_COMES_BACK, SAME_SPRITE, 0);
            }
            else
            {
                sprite_set_action(obj, SISTER_STANDS, SPRITE_SISTER_1, 0);
                sprite_set_action(obj, SISTER_COMES_BACK, SAME_SPRITE, 0);
                sprite_set_action(obj->child, SISTER_COMES_BACK, SAME_SPRITE, 0);
            }

            /* the sister is moved off the screen until she walks back */
            obj->sprite->rotation = 0;
            obj->pos.x = 300 * ONE_PIXEL;
            obj->pos.y = obj->part->homeY;
            obj->pos.z = obj->part->homeZ;
            obj->child->pos.x = 300 * ONE_PIXEL;
            obj->child->pos.y = obj->pos.y;
            obj->child->pos.z = obj->pos.z;
            obj->child->attached = 1;

            /* the sister's second half is drawn just in front of the hero */
            obj->drawGroup = obj->target->drawGroup;
            obj->child->drawGroup = obj->target->drawGroup;
            obj->drawDepth = obj->target->drawDepth;
            obj->child->drawDepth = obj->target->drawDepth + 1;

            /* the sister walks home on the ground */
            obj->targetX = obj->part->homeX;
            obj->targetY = obj->part->homeY;
            obj->targetZ = obj->part->homeZ;
            obj->motionSpeed = Q8(1.5);
            obj->arrived = 1;
            obj->motionStart = 0;
            start_motion(obj);
            obj->state = sister_roll_walk_home;
        }
    }
}

static void sister_roll_fly_back(Actor *obj)
{
    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;

    s32 h = ((obj->timer - obj->work[ARC_FRAMES] / 2) * (obj->timer - obj->work[ARC_FRAMES] / 2)) *
            obj->work[ARC_CURVE];
    s32 peakH = obj->dh * ONE_PIXEL + 40 * ONE_PIXEL;
    h += peakH;
    obj->pos.z = h;

    obj->child->pos.x = obj->pos.x;
    obj->child->pos.y = obj->pos.y;
    obj->child->pos.z = obj->pos.z;
    obj->timer++;

    if (obj->timer >= obj->work[ARC_FRAMES] / 2 && obj->pos.z <= 0)
        obj->state = enemy_go_home_when_there;
}

/* The sister is hit while she rolls: she is knocked back on an arc to her home spot. */
static void sister_roll_knocked_back(Actor *obj)
{
    effect_spawn_at(EFFECT_SISTER_BUMP, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL - 48, obj);
    sprite_show(obj->child->sprite);
    obj->child->attached = 1;

    /* the hit picture depends on the sister's look */
    if (obj->work[SISTER_LOOK] == 0)
    {
        sprite_set_action(obj, SISTER_STANDS, SPRITE_SISTER_0, 0);
        sprite_set_action(obj, SISTER_IS_HIT, SAME_SPRITE, 0);
        sprite_set_action(obj->child, SISTER_IS_HIT, SAME_SPRITE, 0);
    }
    else
    {
        sprite_set_action(obj, SISTER_STANDS, SPRITE_SISTER_1, 0);
        sprite_set_action(obj, SISTER_IS_HIT, SAME_SPRITE, 0);
        sprite_set_action(obj->child, SISTER_IS_HIT, SAME_SPRITE, 0);
    }

    obj->sprite->rotation = 0;
    obj->drawGroup = obj->target->drawGroup;
    obj->child->drawGroup = obj->target->drawGroup;
    obj->drawDepth = obj->target->drawDepth;
    obj->child->drawDepth = obj->target->drawDepth + 1;
    obj->pos.z -= 48 * ONE_PIXEL;

    if (obj->pos.z < 0)
        obj->pos.z = 0;

    /* the sister flies back to her home spot on an arc */
    obj->targetX = obj->part->homeX;
    obj->targetY = obj->part->homeY;
    obj->targetZ = obj->part->homeZ;
    obj->dx = obj->pos.x / ONE_PIXEL;
    obj->dy = obj->pos.y / ONE_PIXEL;
    obj->dh = obj->pos.z / ONE_PIXEL;

    /* the flight takes frames by the length of the way */
    s32 distX = obj->targetX - obj->dx * ONE_PIXEL;
    s32 distY = obj->targetY - obj->dy * ONE_PIXEL;
    s32 frames = gSqrt(distX * distX + distY * distY) / 0x280;
    s32 curve = 40 * ONE_PIXEL / ((frames / 2) * (frames / 2));
    if (curve == 1)
        curve = 2;

    obj->work[ARC_CURVE] = -curve;
    obj->work[ARC_FRAMES] = frames;
    obj->work[ARC_DX] = distX;
    obj->work[ARC_DY] = distY;
    obj->timer = 0;
    obj->state = sister_roll_fly_back;
}

void sister_init_look_0(ActorPart *part)
{
    part->body.state = sister_add_half_0;
}

/* A sister consists of two pictures, so that she can hold a hero between them. */
static void sister_add_half_0(Actor *obj)
{
    Actor *child = actor_spawn_child(obj, SPRITE_SISTER_0_HALF, NULL);

    child->noShadow = 1;
    child->attached = 1;
    child->drawDepth = obj->drawDepth + 1;
    sprite_set_action(obj, SISTER_STANDS, SAME_SPRITE, 0);
    obj->state = NULL;
}

void sister_init_look_1(ActorPart *part)
{
    part->body.state = sister_add_half_1;
}

static void sister_add_half_1(Actor *obj)
{
    Actor *child = actor_spawn_child(obj, SPRITE_SISTER_1_HALF, NULL);

    child->noShadow = 1;
    child->attached = 1;
    child->drawDepth = obj->drawDepth + 1;
    sprite_set_action(obj, SISTER_STANDS, SAME_SPRITE, 0);
    obj->state = NULL;
}

bool sister_hug(Actor *obj)
{
    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[SISTER_HERO] = PARTY_MARIO;
    else
        obj->work[SISTER_HERO] = PARTY_LUIGI;

    obj->state = sister_hug_step_back;
    return true;
}

bool sister_roll(Actor *obj)
{
    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[SISTER_HERO] = PARTY_MARIO;
    else
        obj->work[SISTER_HERO] = PARTY_LUIGI;

    obj->state = sister_roll_start;
    return true;
}

/* ==========================================================================
 * Jojora's freeze and taunt
 * ========================================================================== */

static void jojora_freeze_approach(Actor *obj)
{
    obj->drawGroup = obj->target->drawGroup;
    obj->drawDepth = obj->target->drawDepth - 5;
    sprite_set_action(obj, JOJORA_FLOATS_TO_HERO, SAME_SPRITE, 0);

    obj->targetX = obj->target->part->homeX + 24 * ONE_PIXEL;
    obj->targetY = obj->target->part->homeY;
    obj->targetZ = obj->baseZ;
    obj->motionSpeed = Q8(1.6);
    obj->arrived = 1;
    obj->motionStart = 0;
    start_motion(obj);

    play_sound(SE_JOJORA_FLOATS, -1);
    obj->state = jojora_freeze_arrive;
}

/* Jojora freezes the hero in an ice block once its strike animation is done and its timer has run out. */
static void jojora_freeze_strike(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (--obj->timer > 0)
            return;

        contact_list_remove(obj);
        if (obj->target->onEnd != NULL)
            obj->target->onEnd(obj->target);

        /* the hero waits, held, while the ice forms */
        obj->target->state = hero_held_wait;
        sprite_set_action(obj, JOJORA_LIFTS_WAND, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_JOJORA_FREEZES, obj->target->part->homeX / ONE_PIXEL,
                        obj->target->part->homeY / ONE_PIXEL, obj->target->part->homeZ / ONE_PIXEL, obj);

        /* the ice is a new actor at the hero's spot */
        Actor *ice = actor_spawn(obj->part, SPRITE_JOJORA_ICE, obj->target->part->homeX / ONE_PIXEL,
                                 obj->target->part->homeY / ONE_PIXEL, obj->target->part->homeZ / ONE_PIXEL,
                                 obj->sprite->flipX, 1);
        obj->child = ice;

        ice->drawGroup = obj->drawGroup;
        ice->drawDepth = obj->drawDepth;
        ice->noShadow = 1;
        ice->state = jojora_ice_end;

        /* the ice hurts like Jojora does */
        ice->hitOnce = obj->hitOnce;
        ice->skipHurt = obj->skipHurt;
        ice->onEnd = actor_end_attack;
        ice->attack = obj->attack;
        ice->target = obj->target;

        /* the ice has a hit box, and a hammer does nothing to it */
        gEffectFollower = actor_spawn_hitbox(ice, HITBOX_JOJORA_ICE);
        ice->handlers[CONTACT_HAMMER] = NULL;

        /* Jojora goes back to the side of the hero */
        obj->targetX = obj->target->part->homeX + 64 * ONE_PIXEL;
        obj->targetY = obj->target->part->homeY;
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = Q8(1.6);
        obj->arrived = 1;
        obj->motionStart = 0;
        start_motion(obj);

        play_sound(SE_JOJORA_FREEZES, -1);
        obj->state = jojora_freeze_end;
    }
}

bool jojora_freeze(Actor *obj)
{
    obj->state = jojora_freeze_approach;
    return true;
}

/* No script starts this one. */
u32 jojora_taunt(Actor *obj)
{
    obj->state = jojora_taunt_walk;
    return 1;
}

static void sister_hug_wait(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 30;
        obj->state = sister_hug_approach;
    }
}

static void sister_hug_arrive(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_ENEMY_CHARGE);
        sprite_set_action(obj, SISTER_OPENS_ARMS, SAME_SPRITE, 0);
        sprite_set_action(obj->child, SISTER_OPENS_ARMS, SAME_SPRITE, 0);
        obj->state = sister_hug_wind_up;
    }
}

static void sister_hug_wind_up(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SISTER_HOLDS_OUT_ARMS, SAME_SPRITE, 0);
        sprite_set_action(obj->child, SISTER_HOLDS_OUT_ARMS, SAME_SPRITE, 0);
        obj->timer = 4;
        obj->state = sister_hug_leap;
    }
}

/* State of a hero whose picture the enemy has taken over. */
static void hero_held_wait(Actor *obj) {}

static void sister_hug_home(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->state = NULL;
        obj->child->state = NULL;
    }
}

static void sister_roll_walk_home(Actor *obj)
{
    Actor *child = obj->child;

    child->pos.x = obj->pos.x;
    child->pos.y = obj->pos.y;
    child->pos.z = obj->pos.z;

    if (obj->motionLeft == 0)
    {
        obj->state = NULL;
        child->state = NULL;
    }
}

static s32 sister_hug_touch(Actor *obj, Actor *partner, s32 face)
{
    obj->work[SISTER_CAUGHT] = 1;
    obj->motionLeft = 0;
    obj->state = sister_hug_reach;
    return 0;
}

static void sister_roll_walk_off(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SISTER_WALKS_OFF, SAME_SPRITE, 0);
        sprite_set_action(obj->child, SISTER_WALKS_OFF, SAME_SPRITE, 0);
        obj->targetX = obj->baseX + 128 * ONE_PIXEL;
        obj->targetY = obj->baseY;
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = Q8(2.0);
        obj->arrived = 1;
        obj->motionStart = 0;
        start_motion(obj);

        play_sound(SE_ENEMY_CHARGE, -1);
        obj->state = sister_roll_curl_up;
    }
}

static void sister_roll_curl_up(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, SISTER_IS_AWAY, SAME_SPRITE, 0);
        sprite_set_action(obj->child, SISTER_IS_AWAY, SAME_SPRITE, 0);

        sound_stop_song(SE_ENEMY_CHARGE);
        play_sound(SE_QUAKE, -1);
        effect_spawn_at(EFFECT_SISTER_CURLS_UP, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->state = sister_roll_launch;
    }
}

static s32 sister_roll_touch(Actor *obj, Actor *partner, s32 face)
{
    void (*callback)(Actor *) = obj->target->onEnd;

    if (callback != NULL)
        callback(obj->target);

    obj->target->state = hero_held_wait;
    obj->state = sister_roll_run;
    return 0;
}

static s32 sister_roll_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 contact = hammer_contact_check(obj, partner, face);

    if (contact != CONTACT_PARRIED)
        return contact;

    obj->state = sister_roll_knocked_back;
    sound_stop_song(SE_ENEMY_CHARGE);
    play_sound(SE_BLAST, -1);
    return CONTACT_PARRIED;
}

static void jojora_freeze_arrive(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(SE_JOJORA_FLOATS);
        sprite_set_action(obj, JOJORA_LOWERS_WAND, SAME_SPRITE, 0);
        contact_list_add_enemy(obj);
        play_sound(SE_CAST, -1);
        obj->state = jojora_freeze_wind_up;
    }
}

static void jojora_freeze_wind_up(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, JOJORA_WAND_GLOWS, SAME_SPRITE, 0);
        obj->timer = 10;
        obj->state = jojora_freeze_strike;
    }
}

static void jojora_taunt_walk(Actor *obj)
{
    sprite_set_action(obj, JOJORA_FLOATS_TO_HEROES, SAME_SPRITE, 0);
    obj->targetX = obj->target->part->homeX + 56 * ONE_PIXEL;
    obj->targetY = obj->target->part->homeY;
    obj->targetZ = obj->baseZ;
    obj->motionSpeed = Q8(1.5);
    obj->arrived = 1;
    obj->motionStart = 0;
    start_motion(obj);
    obj->state = jojora_taunt_arrive;
}

static void jojora_taunt_arrive(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, JOJORA_WHIRLS_WAND, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_JOJORA_INHALES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->state = jojora_taunt_wait;
    }
}

static void jojora_taunt_wait(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, JOJORA_HOLDS_UP_WAND, SAME_SPRITE, 0);
        obj->timer = 60;
        obj->state = jojora_taunt_end;
    }
}

static void jojora_taunt_end(Actor *obj)
{
    if (obj->sprite->animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, JOJORA_FLOATS_BACK, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static void jojora_freeze_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        obj->target->state = NULL;
        sprite_set_action(obj, JOJORA_FLOATS_HOME, SAME_SPRITE, 0);
        obj->state = enemy_go_home_when_there;
    }
}

static void jojora_ice_end(Actor *obj)
{
    if (obj->sprite->animDone)
        actor_release(obj);
}
