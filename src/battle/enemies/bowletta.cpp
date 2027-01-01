/* Attacks of Bowletta (number blocks over the heroes' heads that run against a clock, a Flaret she spits at a
 * spot on the ground or at a hero, meteors) and the Flaret's fireball. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/bowletta.h"
#include "battle/enemies/shot.h"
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

/* Bowletta's number blocks */
enum CountdownWork
{
    COUNTDOWN_HITS,
    COUNTDOWN_SECONDS,
    COUNTDOWN_RUNNING,
    COUNTDOWN_EFFECT_TIMER
};

/* the Flaret she spits */
enum SpitBallWork
{
    SPIT_BALL_SPOT, /* enum SpitSpot */
    SPIT_BALL_ROTATION
};

/* her meteors */
enum MeteorsWork
{
    METEORS_WAIT, /* until the next one; first the number of meteors */
    METEORS_EFFECT_TIMER,
    METEORS_HIT = 3 /* set by a meteor that comes back; then enum MeteorsGoOn */
};

enum BowlettaAction
{
    BOWLETTA_STANDS = 0,
    BOWLETTA_IS_HIT = 1,
    BOWLETTA_CONJURES = 2, /* her eyes flash */
    BOWLETTA_GRINS = 3,
    BOWLETTA_OPENS_MOUTH = 4,
    BOWLETTA_LAUGHS = 5,

    BOWLETTA_INHALES = 6, /* and ducks */
    BOWLETTA_BLOWS = 7,
    BOWLETTA_GETS_UP = 8,

    BOWLETTA_TAKES_BREATH = 10,
    BOWLETTA_SPITS = 11,
    BOWLETTA_CALLS_METEORS = 13, /* roars and ducks */
    BOWLETTA_DUCKS = 14,         /* ducked, with her mouth open, while the meteors fall */
    BOWLETTA_ENDS_METEORS = 15   /* gets up again */
};

enum BowlettaFireAction
{
    BOWLETTA_FIRE_GROWS = 0,
    BOWLETTA_FIRE_BURNS = 1,
    BOWLETTA_FIRE_GOES_OUT = 2
};

/* It throws in the same way far and near, only the numbers of the actions differ. */
enum FlaretAction
{
    FLARET_GLOWS = 0, /* without flames */
    FLARET_BURNS = 2,
    FLARET_FLARES_UP_FAR = 3,
    FLARET_THROWS_FAR = 4,
    FLARET_FLARES_UP_NEAR = 5,
    FLARET_THROWS_NEAR = 6
};

enum MeteorAction
{
    METEOR_FALLS = 0,
    METEOR_FLIES_BACK = 1
};

enum BowlettaSprite
{
    SPRITE_BOWLETTA_FIRE = 0x4046,
    SPRITE_COUNT_BLOCK = 0x4047, /* its action is the number shown */
    SPRITE_FLARET = 0x4048,
    SPRITE_FLARET_FIREBALL = 0x4049,
    SPRITE_METEOR_MARIO = 0x404A, /* red */
    SPRITE_METEOR_LUIGI = 0x404B, /* green */
    SPRITE_METEOR = 0x404C        /* purple: falls beside the heroes */
};

enum BowlettaEffect
{
    EFFECT_BOWLETTA_CONJURES = 0x24BA,   /* a flash of light */
    EFFECT_COUNT_BLOCK_APPEARS = 0x24C2, /* a ring of dust */
    EFFECT_COUNT_BLOCK_BURSTS = 0x24CB,
    EFFECT_COUNTDOWN_VANISHES = 0x24E0, /* a ring of dust for each block that is left */

    EFFECT_COUNTDOWN_RUNS = 0x24E9,
    EFFECT_BOWLETTA_INHALES = 0x24FB,   /* it gets dark */
    EFFECT_BOWLETTA_BLOWS = 0x2503,     /* light and sparks, the map shakes */
    EFFECT_BOWLETTA_BLOW_ENDS = 0x2515, /* the darkness ends */

    EFFECT_BOWLETTA_SPITS = 0x2539,
    EFFECT_FLARET_LANDS = 0x2541,
    EFFECT_FLARET_BURSTS = 0x254E, /* at the hero */

    EFFECT_BOWLETTA_CALLS_METEORS = 0x2563, /* it gets dark */
    EFFECT_METEORS_RAIN = 0x25A3,           /* the map shakes */
    EFFECT_METEOR_LANDS = 0x25AB,
    EFFECT_METEOR_HITS_HERO = 0x25B9,
    EFFECT_METEOR_HITS_BOWLETTA = 0x25C7,
    EFFECT_METEOR_KNOCKED_BACK = 0x25D5
};

enum BowlettaSound
{
    SE_BOWLETTA_ROAR = 0x4B, /* calls the meteors */
    SE_METEOR_LANDS = 0x76,
    SE_CLOCK_TICK = 0xA8
};

/* Where a meteor falls: index of gMeteorSpotX */
enum MeteorSpot
{
    METEOR_ON_MARIO = 0,
    METEOR_ON_LUIGI = 1,
    METEOR_BESIDE = 2 /* the first of six */
};

/* Where she spits a Flaret: index of gSpitSpotX; it stays on the ground at the first three. */
enum SpitSpot
{
    SPIT_AT_MARIO = 3,
    SPIT_AT_LUIGI = 4
};

/* The state that goes on when a meteor has hit her: work[METEORS_HIT] */
enum MeteorsGoOn
{
    GO_ON_RAIN = 0x10,
    GO_ON_LAST = 0x11
};

/* How far the Flaret throws its fireball: work[PICK_VARIANT] */
enum FlaretThrow
{
    THROW_FAR = 0, /* the whole way in one hop */
    THROW_NEAR = 1 /* two thirds of the way, then another hop */
};

#define METEOR_INTERVAL           50 /* frames between two meteors */
#define METEOR_EFFECT_INTERVAL    20
#define COUNTDOWN_EFFECT_INTERVAL 10
#define COUNT_BLOCK_HEIGHT        40

s32 gSpitSpotX[] = {
#include "data/battle/enemies/bowletta/gSpitSpotX.inc"
};

s32 gSpitSpotY[] = {
#include "data/battle/enemies/bowletta/gSpitSpotY.inc"
};

s32 gMeteorSpotX[] = {
#include "data/battle/enemies/bowletta/gMeteorSpotX.inc"
};

s32 gMeteorSpotY[] = {
#include "data/battle/enemies/bowletta/gMeteorSpotY.inc"
};

static void bowletta_countdown_conjure(Actor *obj);
static void spit_ball_fly(Actor *obj);
static s32 meteor_hit_by_hammer(Actor *obj, Actor *partner, s32 face);
static void meteor_fly_back(Actor *obj);

static void bowletta_meteors_last(Actor *obj);
static void flaret_fireball_hop(Actor *obj);
static void bowletta_countdown_laugh(Actor *obj);
static void bowletta_countdown_wait(Actor *obj);
static void bowletta_countdown_inhale(Actor *obj);
static void bowletta_countdown_blow_start(Actor *obj);
static void bowletta_countdown_blow_stop(Actor *obj);
static void bowletta_countdown_end(Actor *obj);

static void count_clock_tick(Actor *obj);
static s32 count_block_touch(Actor *obj, Actor *other, s32 face);
static void count_block_bounce(Actor *obj);
static void bowletta_clear_children(Actor *obj);
static void bowletta_spit_start(Actor *obj);
static void bowletta_meteors_call(Actor *obj);
static void bowletta_meteors_start(Actor *obj);
static void flaret_fireball_start(Actor *obj);

static void bowletta_spit_end(Actor *obj);
static void meteor_land(Actor *obj);
static s32 meteor_touch(Actor *obj, Actor *partner, s32 face);
static void bowletta_meteors_end(Actor *obj);
static void bowletta_meteors_hurt(Actor *obj);
static void flaret_fireball_end(Actor *obj);

/* A block with a number appears above each of the heroes. */
static void bowletta_countdown_add_blocks(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BOWLETTA_GRINS, SAME_SPRITE, 0);

        for (s32 i = 0; i < 2; i++)
        {
            Actor *children[2];
            ActorPart *bro = gWorld->slots[i + SLOT_MARIO];

            children[i] = actor_spawn(obj->part, SPRITE_COUNT_BLOCK, bro->body.part->homeX / ONE_PIXEL,
                                      bro->body.part->homeY / ONE_PIXEL,
                                      bro->body.part->homeZ / ONE_PIXEL + COUNT_BLOCK_HEIGHT, 0, 1);
            /* the number is the count of hits it takes */
            sprite_set_action(children[i], obj->work[COUNTDOWN_HITS], SAME_SPRITE, 0);
            children[i]->child = obj->child;

            obj->child = children[i];
            children[i]->noShadow = 1;
            children[i]->hitOnce = 0;
            children[i]->skipHurt = 0;
            children[i]->onEnd = actor_end_attack;

            /* a hero hits it from below, by jumping */
            children[i]->attack = obj->attack;
            children[i]->target = obj->target;
            contact_list_add_enemy(children[i]);
            children[i]->handlers[CONTACT_BODY] = count_block_touch;
            children[i]->timer = obj->work[COUNTDOWN_HITS];
            children[i]->state = NULL;

            effect_spawn_at(EFFECT_COUNT_BLOCK_APPEARS, children[i]->pos.x / ONE_PIXEL,
                            children[i]->pos.y / ONE_PIXEL, children[i]->pos.z / ONE_PIXEL, children[i]);
        }

        play_sound(SE_VANISH, -1);
        obj->state = bowletta_countdown_laugh;
    }
}

/* ==========================================================================
 * Bowletta's countdown
 * ========================================================================== */

/* Bowletta laughs and puts a number on the countdown: a clock that ticks. */
static void bowletta_countdown_add_clock(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BOWLETTA_LAUGHS, SAME_SPRITE, 0);
        ActorPart *part = obj->part;
        Actor *digit = actor_spawn(part, SPRITE_NUMBER, part->homeX / ONE_PIXEL, part->homeY / ONE_PIXEL,
                                   part->homeZ / ONE_PIXEL + 64, 0, 1);
        sprite_set_action(digit, obj->work[COUNTDOWN_SECONDS], SAME_SPRITE, 0);
        digit->child = obj->child;

        /* the new clock joins Bowletta's children */
        obj->child = digit;
        digit->noShadow = 1;
        digit->hitOnce = 0;
        digit->skipHurt = 0;
        digit->onEnd = actor_end_attack;
        digit->attack = obj->attack;
        digit->target = obj->target;

        /* the clock counts down from the seconds */
        digit->timer = obj->work[COUNTDOWN_SECONDS];
        digit->work[ARG_DELAY] = 60;
        digit->state = count_clock_tick;

        /* the countdown is now running */
        obj->work[COUNTDOWN_RUNNING] = 1;
        obj->state = bowletta_countdown_wait;
        obj->work[COUNTDOWN_EFFECT_TIMER] = COUNTDOWN_EFFECT_INTERVAL;
    }
}

static void bowletta_countdown_blow(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BOWLETTA_BLOWS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_BOWLETTA_BLOWS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL + 5,
                        obj->baseZ / ONE_PIXEL, obj);

        Actor *child = actor_spawn(obj->part, SPRITE_BOWLETTA_FIRE, obj->part->homeX / ONE_PIXEL - 72,
                                   obj->part->homeY / ONE_PIXEL + 2, obj->part->homeZ / ONE_PIXEL,
                                   obj->sprite->flipX, 1);
        child->child = obj->child;

        obj->child = child;
        child->noShadow = 1;
        play_sound(SE_FLARE, -1);
        obj->state = bowletta_countdown_blow_start;
    }
}

static void bowletta_countdown_blowing(Actor *obj)
{
    Actor *hero = &gWorld->slots[SLOT_MARIO]->body;

    if (hero->part->hp != 0 && hero->pos.z <= 0 && obj->dx == 0)
    {
        enemy_attack_hit(obj, hero, FACE_UNKNOWN);
        obj->dx = 1;
    }

    hero = &gWorld->slots[SLOT_LUIGI]->body;
    if (hero->part->hp != 0 && hero->pos.z <= 0 && obj->dy == 0)
    {
        enemy_attack_hit(obj, hero, FACE_UNKNOWN);
        obj->dy = 1;
    }

    if (--obj->timer <= 0)
    {
        sprite_set_action(obj->child, BOWLETTA_FIRE_GOES_OUT, SAME_SPRITE, 0);
        obj->state = bowletta_countdown_blow_stop;
    }
}

/* The arguments: how often each block has to be hit (0: 5) and the seconds for it (0: 4). Afterwards the blow
 * hurts every hero who stands on the ground. */
bool bowletta_countdown(Actor *obj)
{
    if (obj->work[COUNTDOWN_HITS] == 0)
        obj->work[COUNTDOWN_HITS] = 5;
    if (obj->work[COUNTDOWN_SECONDS] == 0)
        obj->work[COUNTDOWN_SECONDS] = 4;

    obj->state = bowletta_countdown_conjure;
    return true;
}

static void bowletta_countdown_conjure(Actor *obj)
{
    sprite_set_action(obj, BOWLETTA_CONJURES, SAME_SPRITE, 0);
    effect_spawn_at(EFFECT_BOWLETTA_CONJURES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    obj->state = bowletta_countdown_add_blocks;
}

/* ==========================================================================
 * Bowletta spits Flarets
 * ========================================================================== */

/* Bowletta spits a Flaret: a ball that flies to a hero or to a spot on the ground. */
static void bowletta_spit_release(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BOWLETTA_SPITS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_BOWLETTA_SPITS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);

        /* the Flaret is spawned in front of Bowletta */
        Actor *child = actor_spawn(obj->part, SPRITE_FLARET, obj->part->homeX / ONE_PIXEL - 16,
                                   obj->part->homeY / ONE_PIXEL + 8, obj->part->homeZ / ONE_PIXEL + 16,
                                   obj->sprite->flipX, 1);
        sprite_set_action(child, FLARET_BURNS, SAME_SPRITE, 0);
        child->child = obj->child;

        obj->child = child;
        child->shadow = 1;
        child->hitOnce = 0;
        child->skipHurt = 0;

        child->onEnd = actor_end_attack;
        child->attack = obj->attack;
        child->target = obj->target;
        contact_list_add_enemy(child);
        child->state = spit_ball_fly;

        /* a hero: the ball flies to him, else to a spot on the ground */
        if (obj->work[SPIT_BALL_SPOT] == SPIT_AT_MARIO || obj->work[SPIT_BALL_SPOT] == SPIT_AT_LUIGI)
        {
            child->targetX = obj->target->part->homeX;
            child->targetY = obj->target->part->homeY;
        }
        else
        {
            child->targetX = gSpitSpotX[obj->work[SPIT_BALL_SPOT]] * ONE_PIXEL;
            child->targetY = gSpitSpotY[obj->work[SPIT_BALL_SPOT]] * ONE_PIXEL;
        }

        /* the ball is thrown with a fixed speed and height */
        child->targetZ = 8 * ONE_PIXEL;
        child->motionSpeed = 0x400;
        child->arrived = 1;
        child->motionStart = 0;
        start_motion(child);
        child->work[SPIT_BALL_SPOT] = obj->work[SPIT_BALL_SPOT];
        child->work[SPIT_BALL_ROTATION] = 0;

        /* the ball turns toward its spot */
        s32 aimDx = gSpitSpotX[obj->work[SPIT_BALL_SPOT]] + 16;
        aimDx -= obj->part->homeX / ONE_PIXEL;
        s32 aimDy = -8 - obj->part->homeZ / ONE_PIXEL;
        child->work[SPIT_BALL_ROTATION] = (arc_tan2(aimDx, aimDy) >> 8) - 0x4000;
        play_sound(SE_ENEMY_FIRE, -1);
        obj->state = bowletta_spit_end;
    }
}

/* The Flaret flies until it lands: on a hero it bursts, on the ground it stays and glows. */
static void spit_ball_fly(Actor *obj)
{
    obj->sprite->rotation = obj->work[SPIT_BALL_ROTATION];

    /* the flight is over */
    if (obj->motionLeft == 0)
    {
        obj->sprite->rotation = 0;

        /* on a hero it bursts and is gone */
        if (obj->work[SPIT_BALL_SPOT] >= SPIT_AT_MARIO)
        {
            effect_spawn_at(EFFECT_FLARET_BURSTS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);
            actor_release(obj);
            play_sound(SE_THUD, -1);
        }
        else
        {
            effect_spawn_at(EFFECT_FLARET_LANDS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);

            obj->state = NULL;
            obj->pos.z = 0;
            sprite_set_action(obj, FLARET_GLOWS, SAME_SPRITE, 0);
            play_sound(SE_THUD, -1);
        }
    }
}

/* ==========================================================================
 * Meteors fall on the heroes
 * ========================================================================== */

/* 35 % for each hero, but not twice in a row for the same one, else one of six other spots. */
static u32 bowletta_add_meteor(Actor *obj, s16 lastSpot)
{
    u8 roll = mt19937_next() % 100;
    u8 spot;
    Actor *child;

    if (roll <= 34)
        spot = METEOR_ON_MARIO;
    else if (roll <= 69)
        spot = METEOR_ON_LUIGI;
    else
        spot = mt19937_next() % 6 + METEOR_BESIDE;

    /* the same hero twice in a row: a spot beside instead */
    if (spot == lastSpot && spot < METEOR_BESIDE)
        spot += METEOR_BESIDE;

    switch (spot)
    {
    case METEOR_ON_MARIO:
        child = actor_spawn(obj->part, SPRITE_METEOR_MARIO, obj->part->homeX / ONE_PIXEL + 64,
                            obj->part->homeY / ONE_PIXEL, obj->part->homeZ / ONE_PIXEL + 160,
                            obj->sprite->flipX, 1);
        break;

    case METEOR_ON_LUIGI:
        child = actor_spawn(obj->part, SPRITE_METEOR_LUIGI, obj->part->homeX / ONE_PIXEL + 64,
                            obj->part->homeY / ONE_PIXEL, obj->part->homeZ / ONE_PIXEL + 160,
                            obj->sprite->flipX, spot);
        break;

    default:
        child = actor_spawn(obj->part, SPRITE_METEOR, obj->part->homeX / ONE_PIXEL + 64,
                            obj->part->homeY / ONE_PIXEL, obj->part->homeZ / ONE_PIXEL + 160,
                            obj->sprite->flipX, 1);
        break;
    }

    /* the meteor joins Bowletta's children */
    child->child = obj->child;
    obj->child = child;

    /* the meteor falls to its spot */
    child->targetX = gMeteorSpotX[spot] * ONE_PIXEL;
    child->targetY = gMeteorSpotY[spot] * ONE_PIXEL;
    child->targetZ = 16 * ONE_PIXEL;
    child->motionSpeed = 0x2CC;
    child->arrived = 1;
    child->motionStart = 0;
    start_motion(child);

    child->hitOnce = 0;
    child->skipHurt = 0;
    child->onEnd = actor_end_attack;
    child->attack = obj->attack;
    child->target = obj->target;
    contact_list_add_enemy(child);

    /* touching a meteor hurts; a hammer knocks it back */
    child->handlers[CONTACT_BODY] = meteor_touch;
    child->handlers[CONTACT_HAMMER] = meteor_hit_by_hammer;
    child->dx = obj->part->homeX / ONE_PIXEL;
    child->dy = obj->part->homeY / ONE_PIXEL;
    child->state = meteor_land;
    return spot;
}

/* A hammer that parries a meteor sends it flying back to Bowletta. */
static s32 meteor_hit_by_hammer(Actor *obj, Actor *partner, s32 face)
{
    u32 result = hammer_contact_check(obj, partner, face);

    if (result != CONTACT_PARRIED)
        return result;

    /* the knocked-back effect shows */
    effect_spawn_at(EFFECT_METEOR_KNOCKED_BACK, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);

    sprite_set_action(obj, METEOR_FLIES_BACK, SAME_SPRITE, 0);
    obj->targetX = obj->dx * ONE_PIXEL; /* where she stands */
    obj->targetY = obj->dy * ONE_PIXEL;
    obj->dx = obj->pos.x / ONE_PIXEL;
    obj->dy = obj->pos.y / ONE_PIXEL;
    obj->dh = obj->pos.z / ONE_PIXEL;

    /* the way back, with its arc, in frames */
    s32 distX = obj->targetX - obj->dx * ONE_PIXEL;
    s32 distY = obj->targetY - obj->dy * ONE_PIXEL;
    s32 frames = gSqrt(distX * distX + distY * distY) / 0x400;
    s32 curve = 56 * ONE_PIXEL / ((frames / 2) * (frames / 2));
    if (curve == 1)
        curve = 2;

    obj->work[ARC_CURVE] = -curve;
    obj->work[ARC_FRAMES] = frames;
    obj->work[ARC_DX] = distX;
    obj->work[ARC_DY] = distY;
    obj->timer = result;
    obj->state = meteor_fly_back;
    obj->targetZ = result;

    return CONTACT_PARRIED;
}

static void meteor_fly_back(Actor *obj)
{
    obj->targetZ -= 8 * ONE_PIXEL;
    obj->sprite->rotation = obj->targetZ;
    s32 fromMiddle;
    obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
    obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;

    fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
    obj->pos.z = fromMiddle * fromMiddle * obj->work[ARC_CURVE] + 56 * ONE_PIXEL + obj->dh * ONE_PIXEL;
    obj->timer++;

    if (obj->timer >= obj->work[ARC_FRAMES])
    {
        effect_spawn_at(EFFECT_METEOR_HITS_BOWLETTA, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        actor_release(obj);
        obj->part->body.work[METEORS_HIT] = 1;
        play_sound(SE_FLY_BACK, -1);
    }
}

/* Meteors rain down one after the other; a meteor a hero has knocked back hits Bowletta. */
static void bowletta_meteors_rain(Actor *obj)
{
    if (obj->work[METEORS_HIT] != 0)
    {
        /* A meteor a hero has knocked back hits her. */
        bro_attack_hit(obj->target, obj, obj->pos.x / ONE_PIXEL, obj->pos.z / ONE_PIXEL,
                       (obj->target->part->id == PART_ID_MARIO ? HIT_MARIO : HIT_LUIGI) | HIT_HAMMER |
                           HIT_COUNTER);
        sprite_set_action(obj, BOWLETTA_IS_HIT, SAME_SPRITE, 0);
        obj->dx = 30;
        obj->state = bowletta_meteors_hurt;
        obj->work[METEORS_HIT] = GO_ON_RAIN;
    }
    else
    {
        /* each interval a new meteor falls */
        if (--obj->work[METEORS_WAIT] <= 0)
        {
            obj->dh = bowletta_add_meteor(obj, obj->dh); /* the last spot */
            obj->work[METEORS_WAIT] = METEOR_INTERVAL;
            if (--obj->timer <= 0)
                obj->state = bowletta_meteors_last;

            play_sound(SE_QUAKE, -1);
        }

        /* the rain effect shows in its own interval */
        if (--obj->work[METEORS_EFFECT_TIMER] <= 0)
        {
            effect_spawn_at(EFFECT_METEORS_RAIN, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                            obj->baseZ / ONE_PIXEL, obj);
            obj->work[METEORS_EFFECT_TIMER] = METEOR_EFFECT_INTERVAL;
        }
    }
}

static void bowletta_meteors_last(Actor *obj)
{
    if (obj->work[METEORS_HIT] != 0)
    {
        /* A meteor a hero has knocked back hits her. */
        bro_attack_hit(obj->target, obj, obj->pos.x / ONE_PIXEL, obj->pos.z / ONE_PIXEL,
                       (obj->target->part->id == PART_ID_MARIO ? HIT_MARIO : HIT_LUIGI) | HIT_HAMMER |
                           HIT_COUNTER);
        sprite_set_action(obj, BOWLETTA_IS_HIT, SAME_SPRITE, 0);
        obj->dx = 30;
        obj->state = bowletta_meteors_hurt;
        obj->work[METEORS_HIT] = GO_ON_LAST;
    }
    else if (obj->child == NULL)
    {
        sprite_set_action(obj, BOWLETTA_ENDS_METEORS, SAME_SPRITE, 0);
        obj->state = bowletta_meteors_end;
    }
}

/* The argument is an enum SpitSpot: the Flaret bursts at a hero and stays on the ground elsewhere. */
bool bowletta_spit(Actor *obj)
{
    obj->state = bowletta_spit_start;
    return true;
}

/* Takes the Flarets she has spat away again. */
bool bowletta_clear(Actor *obj)
{
    obj->state = bowletta_clear_children;
    return true;
}

/* The argument is the number of meteors. */
bool bowletta_meteors(Actor *obj)
{
    obj->state = bowletta_meteors_call;
    return true;
}

/* ==========================================================================
 * Flarets hop to the heroes
 * ========================================================================== */

/* One long hop to the hero, or two thirds of the way and then another one. */
static void flaret_fireball_throw(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        s32 dist;
        s32 dy;
        s32 dx;
        Actor *child =
            actor_spawn(obj->part, SPRITE_FLARET_FIREBALL, obj->part->homeX / ONE_PIXEL,
                        obj->part->homeY / ONE_PIXEL, obj->part->homeZ / ONE_PIXEL, obj->sprite->flipX, 1);

        /* it joins the list of what the Flaret has thrown, and hits in its place */
        child->child = obj->child;
        obj->child = child;
        child->shadow = 1;
        child->hitOnce = 0;
        child->skipHurt = 0;

        child->onEnd = actor_end_attack;
        child->attack = obj->attack;
        child->target = obj->target;
        contact_list_add_enemy(child);

        /* from where it starts to the place of the hero */
        s32 startX = child->pos.x;
        s32 startY = child->pos.y;
        s32 aimX = obj->target->part->homeX;
        s32 aimY = obj->target->part->homeY;
        child->targetX = dx = aimX - startX;
        child->targetY = dy = aimY - startY;

        /* in one hop, or to two thirds of the way; the longer the hop, the higher */
        if (obj->work[PICK_VARIANT] == THROW_FAR)
        {
            sprite_set_action(obj, FLARET_THROWS_FAR, SAME_SPRITE, 0);
            dist = gSqrt(dx * dx + dy * dy);
            child->targetZ = dist / 0x300;
        }
        else
        {
            sprite_set_action(obj, FLARET_THROWS_NEAR, SAME_SPRITE, 0);
            child->targetX = dx * 2 / 3;
            child->targetY = dy * 2 / 3;

            dx = child->targetX;
            dy = child->targetY;
            dist = gSqrt(dx * dx + dy * dy);
            child->targetZ = dist / 0x200;

            if (child->targetZ < 48)
                child->targetZ = 48;
        }

        /* the arc: how long it takes, and how much it curves for that height */
        child->dx = startX / ONE_PIXEL;
        child->dy = startY / ONE_PIXEL;
        child->dh = 0;

        s32 duration = dist / 435;
        s32 half = duration / 2;
        s32 curve = (child->targetZ << 8) / (half * half);
        if (curve == 1)
            curve = 2;

        child->work[ARC_CURVE] = -curve;
        child->work[ARC_FRAMES] = duration;
        child->work[ARC_DX] = dx;
        child->work[ARC_DY] = dy;
        child->timer = 0;
        child->state = flaret_fireball_hop;
        play_sound(SE_FIRE_BALL, -1);

        obj->state = flaret_fireball_end;
    }
}

/* The Flaret hops along an arc; on each landing it starts another hop from there, and leaves the screen on
 * the left. */
static void flaret_fireball_hop(Actor *obj)
{
    if (obj->pos.x / ONE_PIXEL < -32)
    {
        actor_release(obj);
    }
    else
    {
        /* the fireball turns as it flies */
        obj->sprite->rotation += 0x600;
        s32 fromMiddle;
        obj->pos.x = (obj->work[ARC_DX] * obj->timer) / obj->work[ARC_FRAMES] + obj->dx * ONE_PIXEL;
        obj->pos.y = (obj->work[ARC_DY] * obj->timer) / obj->work[ARC_FRAMES] + obj->dy * ONE_PIXEL;

        fromMiddle = obj->timer - obj->work[ARC_FRAMES] / 2;
        obj->pos.z =
            fromMiddle * fromMiddle * obj->work[ARC_CURVE] + obj->targetZ * ONE_PIXEL + obj->dh * ONE_PIXEL;
        obj->timer++;

        /* at a landing the next hop starts from here */
        if (obj->timer > obj->work[ARC_FRAMES] / 2 && obj->pos.z / ONE_PIXEL <= 7)
        {
            obj->pos.z = 8 * ONE_PIXEL;
            obj->dx = obj->pos.x / ONE_PIXEL;
            obj->dy = obj->pos.y / ONE_PIXEL;
            obj->timer = 0;
        }
    }
}

bool flaret_fireball(Actor *obj)
{
    obj->state = flaret_fireball_start;
    return true;
}

/* ==========================================================================
 * The countdown ends with the blocks
 * ========================================================================== */

static void bowletta_countdown_laugh(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BOWLETTA_OPENS_MOUTH, SAME_SPRITE, 0);
        effect_spawn_at(0x25F5, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL, obj->baseZ / ONE_PIXEL, obj);

        /* one single command, its meaning is unknown */
        obj->state = bowletta_countdown_add_clock;
    }
}

static void bowletta_countdown_wait(Actor *obj)
{
    if (--obj->work[COUNTDOWN_EFFECT_TIMER] <= 0)
    {
        effect_spawn_at(EFFECT_COUNTDOWN_RUNS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->work[COUNTDOWN_EFFECT_TIMER] = COUNTDOWN_EFFECT_INTERVAL;
    }

    if (obj->work[COUNTDOWN_RUNNING] == 0)
        obj->state = bowletta_countdown_inhale;
}

static void bowletta_countdown_inhale(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BOWLETTA_INHALES, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_BOWLETTA_INHALES, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->state = bowletta_countdown_blow;
    }
}

static void bowletta_countdown_blow_start(Actor *obj)
{
    if (obj->child->sprite->animDone)
    {
        sprite_set_action(obj->child, BOWLETTA_FIRE_BURNS, SAME_SPRITE, 0);
        obj->timer = 20;
        obj->dy = 0;
        obj->dx = 0;
        obj->state = bowletta_countdown_blowing;
    }
}

static void bowletta_countdown_blow_stop(Actor *obj)
{
    if (obj->child->sprite->animDone)
    {
        actor_release(obj->child);
        sprite_set_action(obj, BOWLETTA_GETS_UP, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_BOWLETTA_BLOW_ENDS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->state = bowletta_countdown_end;
    }
}

static void bowletta_countdown_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BOWLETTA_STANDS, SAME_SPRITE, 0);

        while (obj->child != NULL)
        {
            effect_spawn_at(EFFECT_COUNTDOWN_VANISHES, obj->child->baseX / ONE_PIXEL,
                            obj->child->baseY / ONE_PIXEL, obj->child->baseZ / ONE_PIXEL, obj);
            actor_release(obj->child);
        }

        obj->state = NULL;
    }
}

static void count_clock_tick(Actor *obj)
{
    if (--obj->work[ARG_DELAY] <= 0)
    {
        obj->work[ARG_DELAY] = 60;
        obj->timer--;
        sprite_set_action(obj, obj->timer, SAME_SPRITE, 0);

        if (obj->timer == 0)
        {
            obj->part->body.work[COUNTDOWN_RUNNING] = 0;
            actor_release(obj);
            play_sound(SE_COUNT_DOWN, -1);
        }
        else
        {
            play_sound(SE_CLOCK_TICK, -1);
        }
    }
}

static s32 count_block_touch(Actor *obj, Actor *other, s32 face)
{
    s16 *hits = &obj->timer; /* before it breaks */

    (*hits)--;

    if (*hits != 0)
    {
        play_sound(SE_KNOCK, -1);
        sprite_set_action(obj, *hits, SAME_SPRITE, 0);
        obj->targetZ = 3 * ONE_PIXEL;
        obj->state = count_block_bounce;
        other->dh = 0;
    }
    else
    {
        play_sound(SE_BUMP, -1);
        effect_spawn_at(EFFECT_COUNT_BLOCK_BURSTS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        actor_release(obj);
    }

    return 0;
}

static void count_block_bounce(Actor *obj)
{
    obj->pos.z += obj->targetZ;
    obj->targetZ -= 0x80;

    if (obj->pos.z / ONE_PIXEL <= COUNT_BLOCK_HEIGHT)
    {
        obj->pos.z = COUNT_BLOCK_HEIGHT * ONE_PIXEL;
        obj->state = NULL;
    }
}

static void bowletta_clear_children(Actor *obj)
{
    while (obj->child != NULL)
        actor_release(obj->child);

    obj->state = NULL;
}

/* ==========================================================================
 * The attacks start and end
 * ========================================================================== */

static void bowletta_spit_start(Actor *obj)
{
    sprite_set_action(obj, BOWLETTA_TAKES_BREATH, SAME_SPRITE, 0);
    obj->state = bowletta_spit_release;
}

static void bowletta_meteors_call(Actor *obj)
{
    sprite_set_action(obj, BOWLETTA_CALLS_METEORS, SAME_SPRITE, 0);
    effect_spawn_at(EFFECT_BOWLETTA_CALLS_METEORS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    play_sound(SE_BOWLETTA_ROAR, -1);
    obj->state = bowletta_meteors_start;
}

static void bowletta_meteors_start(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BOWLETTA_DUCKS, SAME_SPRITE, 0);
        obj->timer = obj->work[METEORS_WAIT]; /* the number of meteors */
        obj->work[METEORS_WAIT] = METEOR_INTERVAL;
        obj->work[METEORS_EFFECT_TIMER] = METEOR_EFFECT_INTERVAL;
        obj->work[METEORS_HIT] = 0;
        obj->dh = METEOR_BESIDE + 1;
        obj->state = bowletta_meteors_rain;
    }
}

static void flaret_fireball_start(Actor *obj)
{
    obj->work[PICK_VARIANT] = mt19937_next() & 1;

    if (obj->work[PICK_VARIANT] == THROW_FAR)
        sprite_set_action(obj, FLARET_FLARES_UP_FAR, SAME_SPRITE, 0);
    else
        sprite_set_action(obj, FLARET_FLARES_UP_NEAR, SAME_SPRITE, 0);

    obj->state = flaret_fireball_throw;
}

static void bowletta_spit_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BOWLETTA_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static void meteor_land(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        effect_spawn_at(EFFECT_METEOR_LANDS, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        play_sound(SE_METEOR_LANDS, -1);
        actor_release(obj);
    }
}

static s32 meteor_touch(Actor *obj, Actor *partner, s32 face)
{
    enemy_attack_hit(obj, partner, FACE_UNKNOWN);
    effect_spawn_at(EFFECT_METEOR_HITS_HERO, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                    obj->baseZ / ONE_PIXEL, obj);
    actor_release(obj);
    return 0;
}

static void bowletta_meteors_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, BOWLETTA_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static void bowletta_meteors_hurt(Actor *obj)
{
    if (--obj->dx <= 0)
    {
        if (obj->part->hp == 0)
        {
            enemy_defeat(obj);
        }
        else
        {
            sprite_set_action(obj, BOWLETTA_DUCKS, SAME_SPRITE, 0);

            if (obj->work[METEORS_HIT] == GO_ON_RAIN)
                obj->state = bowletta_meteors_rain;
            else
                obj->state = bowletta_meteors_last;

            obj->work[METEORS_HIT] = 0;
        }
    }
}

static void flaret_fireball_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, FLARET_GLOWS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}
