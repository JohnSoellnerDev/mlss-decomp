/* Attacks of Bowletta (number blocks over the heroes' heads that run against a clock, a Flaret she spits at a
 * spot on the ground or at a hero, meteors) and the Flaret's fireball. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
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
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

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
    BOWLETTA_DUCKS = 14, /* ducked, with her mouth open, while the meteors fall */
    BOWLETTA_ENDS_METEORS = 15 /* gets up again */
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
    SPRITE_METEOR = 0x404C, /* purple: falls beside the heroes */
    SPRITE_COUNTDOWN_DIGIT = 0x8031 /* its action is the digit shown */
};

enum BowlettaEffect
{
    EFFECT_BOWLETTA_CONJURES = 0x24BA, /* a flash of light */
    EFFECT_COUNT_BLOCK_APPEARS = 0x24C2, /* a ring of dust */
    EFFECT_COUNT_BLOCK_BURSTS = 0x24CB,
    EFFECT_COUNTDOWN_VANISHES = 0x24E0, /* a ring of dust for each block that is left */
    EFFECT_COUNTDOWN_RUNS = 0x24E9,
    EFFECT_BOWLETTA_INHALES = 0x24FB, /* it gets dark */
    EFFECT_BOWLETTA_BLOWS = 0x2503, /* light and sparks, the map shakes */
    EFFECT_BOWLETTA_BLOW_ENDS = 0x2515, /* the darkness ends */
    EFFECT_BOWLETTA_SPITS = 0x2539,
    EFFECT_FLARET_LANDS = 0x2541,
    EFFECT_FLARET_BURSTS = 0x254E, /* at the hero */
    EFFECT_BOWLETTA_CALLS_METEORS = 0x2563, /* it gets dark */
    EFFECT_METEORS_RAIN = 0x25A3, /* the map shakes */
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

/* The state that goes on when a meteor has hit her: work.meteors.hit */
enum MeteorsGoOn
{
    GO_ON_RAIN = 0x10,
    GO_ON_LAST = 0x11
};

/* How far the Flaret throws its fireball: work.pick.variant */
enum FlaretThrow
{
    THROW_FAR = 0, /* the whole way in one hop */
    THROW_NEAR = 1 /* two thirds of the way, then another hop */
};

#define METEOR_INTERVAL 50 /* frames between two meteors */
#define METEOR_EFFECT_INTERVAL 20
#define COUNTDOWN_EFFECT_INTERVAL 10
#define COUNT_BLOCK_HEIGHT 40

void bowletta_countdown_add_blocks(struct Actor *obj)
{
    struct Actor *children[2];
    s32 i;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, BOWLETTA_GRINS, 0, 0);
        for (i = 0; i < 2; i++)
        {
            struct ActorPart *bro = gWorld->slots[i + SLOT_MARIO];

            children[i] = actor_spawn(obj->part, SPRITE_COUNT_BLOCK, TO_PIXELS(bro->body.part->homeX),
                                      TO_PIXELS(bro->body.part->homeY),
                                      TO_PIXELS(bro->body.part->homeZ) + COUNT_BLOCK_HEIGHT, 0, 1);
            sprite_set_action(children[i], obj->work.countdown.hits, 0, 0);
            children[i]->child = obj->child;
            obj->child = children[i];
            children[i]->flags.noShadow = 1;
            children[i]->touchFlags.hitOnce = 0;
            children[i]->touchFlags.skipHurt = 0;
            children[i]->onEnd = actor_end_attack;
            children[i]->attack = obj->attack;
            children[i]->target = obj->target;
            contact_list_add_enemy(children[i]);
            children[i]->handlers[CONTACT_BODY] = count_block_touch;
            children[i]->timer = obj->work.countdown.hits;
            children[i]->state = NULL;
            effect_spawn_at(EFFECT_COUNT_BLOCK_APPEARS, TO_PIXELS(children[i]->posX),
                            TO_PIXELS(children[i]->posY), TO_PIXELS(children[i]->posZ), children[i]);
        }
        play_sound(SE_VANISH, -1);
        obj->state = bowletta_countdown_laugh;
    }
}

void bowletta_countdown_add_clock(struct Actor *obj)
{
    struct ActorPart *part;
    struct Actor *digit;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, BOWLETTA_LAUGHS, 0, 0);
        part = obj->part;
        digit = actor_spawn(part, SPRITE_COUNTDOWN_DIGIT, TO_PIXELS(part->homeX), TO_PIXELS(part->homeY),
                            TO_PIXELS(part->homeZ) + 64, 0, 1);
        sprite_set_action(digit, obj->work.countdown.seconds, 0, 0);
        digit->child = obj->child;
        obj->child = digit;
        digit->flags.noShadow = 1;
        digit->touchFlags.hitOnce = 0;
        digit->touchFlags.skipHurt = 0;
        digit->onEnd = actor_end_attack;
        share_attack(digit, obj);
        digit->timer = obj->work.countdown.seconds;
        digit->work.args.delay = 60;
        digit->state = count_clock_tick;
        obj->work.countdown.running = 1;
        obj->state = bowletta_countdown_wait;
        obj->work.countdown.effectTimer = COUNTDOWN_EFFECT_INTERVAL;
    }
}

extern const s32 gSpitSpotX[];
extern const s32 gSpitSpotY[];
extern const s32 gMeteorSpotX[];
extern const s32 gMeteorSpotY[];

static inline void place_effect_at_base(struct Actor *obj, u32 id)
{
    effect_spawn_at(id, BASE_PX(obj), obj);
}

void bowletta_countdown_blow(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, BOWLETTA_BLOWS, 0, 0);
        effect_spawn_at(EFFECT_BOWLETTA_BLOWS, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 5,
                        TO_PIXELS(obj->baseZ), obj);
        child = actor_spawn(obj->part, SPRITE_BOWLETTA_FIRE, TO_PIXELS(obj->part->homeX) - 72,
                            TO_PIXELS(obj->part->homeY) + 2, TO_PIXELS(obj->part->homeZ),
                            obj->sprite->oam.flipX, 1);
        child->child = obj->child;
        obj->child = child;
        child->flags.noShadow = 1;
        play_sound(SE_FLARE, -1);
        obj->state = bowletta_countdown_blow_start;
    }
}

void bowletta_countdown_blowing(struct Actor *obj)
{
    struct Actor *hero = &gWorld->slots[SLOT_MARIO]->body;

    if (hero->part->hp != 0 && hero->posZ <= 0 && obj->u.dx == 0)
    {
        enemy_attack_hit(obj, hero, 0xFF);
        obj->u.dx = 1;
    }
    hero = &gWorld->slots[SLOT_LUIGI]->body;
    if (hero->part->hp != 0 && hero->posZ <= 0 && obj->dy == 0)
    {
        enemy_attack_hit(obj, hero, 0xFF);
        obj->dy = 1;
    }
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj->child, BOWLETTA_FIRE_GOES_OUT, 0, 0);
        obj->state = bowletta_countdown_blow_stop;
    }
}

void bowletta_spit_release(struct Actor *obj)
{
    struct Actor *child;
    s32 aimDx;
    s32 aimDy;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, BOWLETTA_SPITS, 0, 0);
        place_effect_at_base(obj, EFFECT_BOWLETTA_SPITS);
        child = actor_spawn(obj->part, SPRITE_FLARET, TO_PIXELS(obj->part->homeX) - 0x10,
                            TO_PIXELS(obj->part->homeY) + 8, TO_PIXELS(obj->part->homeZ) + 0x10,
                            obj->sprite->oam.flipX, 1);
        sprite_set_action(child, FLARET_BURNS, 0, 0);
        child->child = obj->child;
        obj->child = child;
        child->showFlags.shadow = 1;
        child->touchFlags.hitOnce = 0;
        child->touchFlags.skipHurt = 0;
        SEND_SHOT(child, obj);
        child->state = spit_ball_fly;

        if ((u32)(obj->work.spitBall.spot - SPIT_AT_MARIO) <= SPIT_AT_LUIGI - SPIT_AT_MARIO)
        {
            child->targetX = obj->target->part->homeX;
            child->targetY = obj->target->part->homeY;
        }
        else
        {
            child->targetX = PIXELS(gSpitSpotX[obj->work.spitBall.spot]);
            child->targetY = PIXELS(gSpitSpotY[obj->work.spitBall.spot]);
        }
        child->targetZ = PIXELS(8);
        child->motionSpeed = 0x400;
        child->flags.absTarget = 1;
        child->motionStart = 0;
        start_motion(child);
        child->work.spitBall.spot = obj->work.spitBall.spot;
        child->work.spitBall.rotation = 0;

        aimDx = gSpitSpotX[obj->work.spitBall.spot] + 0x10;
        aimDx -= TO_PIXELS(obj->part->homeX);
        aimDy = -8 - TO_PIXELS(obj->part->homeZ);
        child->work.spitBall.rotation = (arc_tan2(aimDx, aimDy) >> 8) - ANGLE_TO_SPIN(64);
        play_sound(SE_ENEMY_FIRE, -1);
        obj->state = bowletta_spit_end;
    }
}

void spit_ball_fly(struct Actor *obj)
{
    obj->sprite->rotation = obj->work.spitBall.rotation;
    if (obj->motionLeft == 0)
    {
        obj->sprite->rotation = 0;
        if (obj->work.spitBall.spot >= SPIT_AT_MARIO)
        {
            place_effect_at_base(obj, EFFECT_FLARET_BURSTS);
            actor_release(obj);
            play_sound(SE_THUD, -1);
        }
        else
        {
            place_effect_at_base(obj, EFFECT_FLARET_LANDS);
            obj->state = NULL;
            obj->posZ = 0;
            sprite_set_action(obj, FLARET_GLOWS, 0, 0);
            play_sound(SE_THUD, -1);
        }
    }
}

/* 35 % for each hero, but not twice in a row for the same one, else one of six other spots. */
u32 bowletta_add_meteor(struct Actor *obj, s16 lastSpot)
{
    u8 roll = mt19937_next() % 100;
    u8 spot;
    struct Actor *child;

    if (roll <= 34)
        spot = METEOR_ON_MARIO;
    else if (roll <= 69)
        spot = METEOR_ON_LUIGI;
    else
        spot = mt19937_next() % 6 + METEOR_BESIDE;
    if (spot == lastSpot && spot < METEOR_BESIDE)
        spot += METEOR_BESIDE;

    switch (spot)
    {
    case METEOR_ON_MARIO:
        child = actor_spawn(obj->part, SPRITE_METEOR_MARIO, TO_PIXELS(obj->part->homeX) + 64,
                            TO_PIXELS(obj->part->homeY), TO_PIXELS(obj->part->homeZ) + 160,
                            obj->sprite->oam.flipX, 1);
        break;
    case METEOR_ON_LUIGI:
        child = actor_spawn(obj->part, SPRITE_METEOR_LUIGI, TO_PIXELS(obj->part->homeX) + 64,
                            TO_PIXELS(obj->part->homeY), TO_PIXELS(obj->part->homeZ) + 160,
                            obj->sprite->oam.flipX, spot);
        break;
    default:
        child = actor_spawn(obj->part, SPRITE_METEOR, TO_PIXELS(obj->part->homeX) + 64,
                            TO_PIXELS(obj->part->homeY), TO_PIXELS(obj->part->homeZ) + 160,
                            obj->sprite->oam.flipX, 1);
        break;
    }
    child->child = obj->child;
    obj->child = child;

    WALK_TO(child, PIXELS(gMeteorSpotX[spot]), PIXELS(gMeteorSpotY[spot]), PIXELS(16), 0x2CC);
    child->touchFlags.hitOnce = 0;
    child->touchFlags.skipHurt = 0;
    SEND_SHOT(child, obj);

    child->handlers[CONTACT_BODY] = meteor_touch;
    child->handlers[CONTACT_HAMMER] = meteor_hit_by_hammer;
    child->u.dx = TO_PIXELS(obj->part->homeX);
    child->dy = TO_PIXELS(obj->part->homeY);
    child->state = meteor_land;
    return spot;
}

s32 meteor_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 result = hammer_contact_check(obj, partner, kind);
    s32 dx;
    s32 dy;

    if (result != 0)
        return result;
    place_effect_at_base(obj, EFFECT_METEOR_KNOCKED_BACK);
    sprite_set_action(obj, METEOR_FLIES_BACK, 0, 0);

    obj->targetX = PIXELS(obj->u.dx); /* where she stands */
    obj->targetY = PIXELS(obj->dy);
    ARC_FROM_POS(obj);
    START_ARC(obj, PIXELS(56), 0x400);
    obj->timer = result;
    obj->state = meteor_fly_back;
    obj->targetZ = result;
    return 0;
}

void meteor_fly_back(struct Actor *obj)
{
    obj->targetZ -= PIXELS(8);
    obj->sprite->rotation = obj->targetZ;
    FLY_ARC(obj, PIXELS(56));
    if (obj->timer >= obj->work.arc.frames)
    {
        place_effect_at_base(obj, EFFECT_METEOR_HITS_BOWLETTA);
        actor_release(obj);
        obj->part->body.work.meteors.hit = 1;
        play_sound(SE_FLY_BACK, -1);
    }
}

/* A meteor a hero has knocked back hits her. */
static inline void bowletta_hurt_by_meteor(struct Actor *obj, s32 goOn)
{
    bro_attack_hit(obj->target, obj, TO_PIXELS(obj->posX), TO_PIXELS(obj->posZ),
                   HIT_BY(obj->target) | HIT_HAMMER | HIT_COUNTER);
    sprite_set_action(obj, BOWLETTA_IS_HIT, 0, 0);
    obj->u.dx = 30;
    obj->state = bowletta_meteors_hurt;
    obj->work.meteors.hit = goOn;
}

void bowletta_meteors_rain(struct Actor *obj)
{
    if (obj->work.meteors.hit != 0)
    {
        bowletta_hurt_by_meteor(obj, GO_ON_RAIN);
    }
    else
    {
        if (--obj->work.meteors.wait <= 0)
        {
            obj->dh = bowletta_add_meteor(obj, obj->dh); /* the last spot */
            obj->work.meteors.wait = METEOR_INTERVAL;
            if (--obj->timer <= 0)
                obj->state = bowletta_meteors_last;
            play_sound(SE_QUAKE, -1);
        }
        if (--obj->work.meteors.effectTimer <= 0)
        {
            place_effect_at_base(obj, EFFECT_METEORS_RAIN);
            obj->work.meteors.effectTimer = METEOR_EFFECT_INTERVAL;
        }
    }
}

void bowletta_meteors_last(struct Actor *obj)
{
    if (obj->work.meteors.hit != 0)
    {
        bowletta_hurt_by_meteor(obj, GO_ON_LAST);
    }
    else if (obj->child == NULL)
    {
        sprite_set_action(obj, BOWLETTA_ENDS_METEORS, 0, 0);
        obj->state = bowletta_meteors_end;
    }
}

/* One long hop to the hero, or two thirds of the way and then another one. */
void flaret_fireball_throw(struct Actor *obj)
{
    s32 startX;
    s32 startY;
    s32 aimX;
    s32 aimY;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 duration;
    s32 half;
    s32 curve;

    if (obj->sprite->flags.animDone)
    {
        struct Actor *child =
            actor_spawn(obj->part, SPRITE_FLARET_FIREBALL, HOME_PX(obj->part), obj->sprite->oam.flipX, 1);

        child->child = obj->child;
        obj->child = child;
        child->showFlags.shadow = 1;
        child->touchFlags.hitOnce = 0;
        child->touchFlags.skipHurt = 0;
        SEND_SHOT(child, obj);

        startX = child->posX;
        startY = child->posY;
        aimX = obj->target->part->homeX;
        aimY = obj->target->part->homeY;
        child->targetX = dx = aimX - startX;
        child->targetY = dy = aimY - startY;
        if (obj->work.pick.variant == THROW_FAR)
        {
            sprite_set_action(obj, FLARET_THROWS_FAR, 0, 0);
            dist = SQRT(dx * dx + dy * dy);
            child->targetZ = dist / 0x300;
        }
        else
        {
            sprite_set_action(obj, FLARET_THROWS_NEAR, 0, 0);
            child->targetX = dx * 2 / 3;
            child->targetY = dy * 2 / 3;
            dx = child->targetX;
            dy = child->targetY;
            dist = SQRT(dx * dx + dy * dy);
            child->targetZ = dist / 0x200;
            if (child->targetZ <= 0x2F)
                child->targetZ = 0x30;
        }

        child->u.dx = TO_PIXELS(startX);
        child->dy = TO_PIXELS(startY);
        child->dh = 0;
        duration = dist / 0x1B3;
        half = duration / 2;
        curve = (child->targetZ << 8) / (half * half);
        SET_ARC(child, curve, duration, dx, dy);
        child->timer = 0;
        child->state = flaret_fireball_hop;
        play_sound(SE_FIRE_BALL, -1);
        obj->state = flaret_fireball_end;
    }
}

void flaret_fireball_hop(struct Actor *obj)
{
    if (TO_PIXELS(obj->posX) < -0x20)
    {
        actor_release(obj);
    }
    else
    {
        obj->sprite->rotation += ANGLE_TO_SPIN(6);
        FLY_ARC_TO(obj, PIXELS(obj->targetZ));
        if (obj->timer > obj->work.arc.frames / 2 && TO_PIXELS(obj->posZ) <= 7)
        {
            obj->posZ = PIXELS(8);
            obj->u.dx = TO_PIXELS(obj->posX);
            obj->dy = TO_PIXELS(obj->posY);
            obj->timer = 0;
        }
    }
}

void flaret_fireball_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, FLARET_GLOWS, 0, 0);
        obj->state = NULL;
    }
}

void bowletta_meteors_hurt(struct Actor *obj)
{
    if (--obj->u.dx <= 0)
    {
        if (obj->part->hp == 0)
        {
            enemy_defeat(obj);
        }
        else
        {
            sprite_set_action(obj, BOWLETTA_DUCKS, 0, 0);
            if (obj->work.meteors.hit == GO_ON_RAIN)
                obj->state = bowletta_meteors_rain;
            else
                obj->state = bowletta_meteors_last;
            obj->work.meteors.hit = 0;
        }
    }
}

void bowletta_meteors_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, BOWLETTA_STANDS, 0, 0);
        obj->state = NULL;
    }
}

s32 meteor_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    enemy_attack_hit(obj, partner, 0xFF);
    place_effect_at_base(obj, EFFECT_METEOR_HITS_HERO);
    actor_release(obj);
    return 0;
}

void meteor_land(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        place_effect_at_base(obj, EFFECT_METEOR_LANDS);
        play_sound(SE_METEOR_LANDS, -1);
        actor_release(obj);
    }
}

void bowletta_spit_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, BOWLETTA_STANDS, 0, 0);
        obj->state = NULL;
    }
}

s32 count_block_touch(struct Actor *obj, struct Actor *other, s32 kind)
{
    s16 *hits = &obj->timer; /* still needed */

    (*hits)--;
    if (*hits != 0)
    {
        play_sound(SE_KNOCK, -1);
        sprite_set_action(obj, *hits, 0, 0);
        obj->targetZ = PIXELS(3);
        obj->state = count_block_bounce;
        other->dh = 0;
    }
    else
    {
        play_sound(SE_BUMP, -1);
        place_effect_at_base(obj, EFFECT_COUNT_BLOCK_BURSTS);
        actor_release(obj);
    }
    return 0;
}

void count_clock_tick(struct Actor *obj)
{
    if (--obj->work.args.delay <= 0)
    {
        obj->work.args.delay = 60;
        obj->timer--;
        sprite_set_action(obj, obj->timer, 0, 0);
        if (obj->timer == 0)
        {
            obj->part->body.work.countdown.running = 0;
            actor_release(obj);
            play_sound(SE_COUNT_DOWN, -1);
        }
        else
        {
            play_sound(SE_CLOCK_TICK, -1);
        }
    }
}

void bowletta_countdown_blow_stop(struct Actor *obj)
{
    if (obj->child->sprite->flags.animDone)
    {
        actor_release(obj->child);
        sprite_set_action(obj, BOWLETTA_GETS_UP, 0, 0);
        place_effect_at_base(obj, EFFECT_BOWLETTA_BLOW_ENDS);
        obj->state = bowletta_countdown_end;
    }
}

void bowletta_countdown_blow_start(struct Actor *obj)
{
    if (obj->child->sprite->flags.animDone)
    {
        sprite_set_action(obj->child, BOWLETTA_FIRE_BURNS, 0, 0);
        obj->timer = 20;
        obj->dy = 0;
        obj->u.dx = 0;
        obj->state = bowletta_countdown_blowing;
    }
}

void bowletta_countdown_wait(struct Actor *obj)
{
    if (--obj->work.countdown.effectTimer <= 0)
    {
        place_effect_at_base(obj, EFFECT_COUNTDOWN_RUNS);
        obj->work.countdown.effectTimer = COUNTDOWN_EFFECT_INTERVAL;
    }
    if (obj->work.countdown.running == 0)
        obj->state = bowletta_countdown_inhale;
}

void bowletta_countdown_laugh(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, BOWLETTA_OPENS_MOUTH, 0, 0);
        place_effect_at_base(obj, 0x25F5); /* one single command, its meaning is unknown */
        obj->state = bowletta_countdown_add_clock;
    }
}

s32 flaret_fireball(struct Actor *obj)
{
    obj->state = flaret_fireball_start;
    return 1;
}

/* The argument is the number of meteors. */
s32 bowletta_meteors(struct Actor *obj)
{
    obj->state = bowletta_meteors_call;
    return 1;
}

/* Takes the Flarets she has spat away again. */
s32 bowletta_clear(struct Actor *obj)
{
    obj->state = bowletta_clear_children;
    return 1;
}

/* The argument is an enum SpitSpot: the Flaret bursts at a hero and stays on the ground elsewhere. */
s32 bowletta_spit(struct Actor *obj)
{
    obj->state = bowletta_spit_start;
    return 1;
}

/* The arguments: how often each block has to be hit (0: 5) and the seconds for it (0: 4). Afterwards the blow
 * hurts every hero who stands on the ground. */
s32 bowletta_countdown(struct Actor *obj)
{
    if (obj->work.countdown.hits == 0)
        obj->work.countdown.hits = 5;
    if (obj->work.countdown.seconds == 0)
        obj->work.countdown.seconds = 4;
    obj->state = bowletta_countdown_conjure;
    return 1;
}

void flaret_fireball_start(struct Actor *obj)
{
    obj->work.pick.variant = mt19937_next() & 1;
    if (obj->work.pick.variant == THROW_FAR)
        sprite_set_action(obj, FLARET_FLARES_UP_FAR, 0, 0);
    else
        sprite_set_action(obj, FLARET_FLARES_UP_NEAR, 0, 0);
    obj->state = flaret_fireball_throw;
}

void bowletta_meteors_call(struct Actor *obj)
{
    sprite_set_action(obj, BOWLETTA_CALLS_METEORS, 0, 0);
    place_effect_at_base(obj, EFFECT_BOWLETTA_CALLS_METEORS);
    play_sound(SE_BOWLETTA_ROAR, -1);
    obj->state = bowletta_meteors_start;
}

void bowletta_spit_start(struct Actor *obj)
{
    sprite_set_action(obj, BOWLETTA_TAKES_BREATH, 0, 0);
    obj->state = bowletta_spit_release;
}

void bowletta_clear_children(struct Actor *obj)
{
    while (obj->child != NULL)
        actor_release(obj->child);
    obj->state = NULL;
}

void count_block_bounce(struct Actor *obj)
{
    obj->posZ += obj->targetZ;
    obj->targetZ -= 0x80;
    if (TO_PIXELS(obj->posZ) <= COUNT_BLOCK_HEIGHT)
    {
        obj->posZ = PIXELS(COUNT_BLOCK_HEIGHT);
        obj->state = NULL;
    }
}

void bowletta_countdown_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, BOWLETTA_STANDS, 0, 0);
        while (obj->child != NULL)
        {
            effect_spawn_at(EFFECT_COUNTDOWN_VANISHES, BASE_PX(obj->child), obj);
            actor_release(obj->child);
        }
        obj->state = NULL;
    }
}

void bowletta_countdown_inhale(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, BOWLETTA_INHALES, 0, 0);
        place_effect_at_base(obj, EFFECT_BOWLETTA_INHALES);
        obj->state = bowletta_countdown_blow;
    }
}

void bowletta_countdown_conjure(struct Actor *obj)
{
    sprite_set_action(obj, BOWLETTA_CONJURES, 0, 0);
    place_effect_at_base(obj, EFFECT_BOWLETTA_CONJURES);
    obj->state = bowletta_countdown_add_blocks;
}

void bowletta_meteors_start(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, BOWLETTA_DUCKS, 0, 0);
        obj->timer = obj->work.meteors.wait; /* the number of meteors */
        obj->work.meteors.wait = METEOR_INTERVAL;
        obj->work.meteors.effectTimer = METEOR_EFFECT_INTERVAL;
        obj->work.meteors.hit = 0;
        obj->dh = METEOR_BESIDE + 1;
        obj->state = bowletta_meteors_rain;
    }
}
