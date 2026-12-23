/* Attacks of Bowletta (number blocks over the heroes' heads that run against a clock, a ball she spits at a
 * spot on the ground, meteors) and the Flaret's fireball. */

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

void bowletta_countdown_add_blocks(struct Actor *obj)
{
    struct Actor *children[2];
    s32 i;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        for (i = 0; i < 2; i++)
        {
            struct ActorPart *bro = gWorld->slots[i + SLOT_MARIO];

            children[i] =
                actor_spawn(obj->part, 0x4047, TO_PIXELS(bro->body.part->homeX),
                            TO_PIXELS(bro->body.part->homeY), TO_PIXELS(bro->body.part->homeZ) + 0x28, 0, 1);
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
            effect_spawn_at(0x24C2, TO_PIXELS(children[i]->posX), TO_PIXELS(children[i]->posY),
                            TO_PIXELS(children[i]->posZ), children[i]);
        }
        play_sound(SE_VANISH, -1);
        obj->state = bowletta_countdown_laugh;
    }
}

/* Object type of the number sprite that counts down once a second (its action is the digit shown). */
#define OBJ_COUNTDOWN_DIGIT 0x8031

void bowletta_countdown_add_clock(struct Actor *obj)
{
    struct ActorPart *part;
    struct Actor *digit;

    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 5, 0, 0);
        part = obj->part;
        digit = actor_spawn(part, OBJ_COUNTDOWN_DIGIT, TO_PIXELS(part->homeX), TO_PIXELS(part->homeY),
                            TO_PIXELS(part->homeZ) + 0x40, 0, 1);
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
        obj->work.countdown.effectTimer = 10;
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
        sprite_set_action(obj, 7, 0, 0);
        effect_spawn_at(0x2503, TO_PIXELS(obj->baseX), TO_PIXELS(obj->baseY) + 5, TO_PIXELS(obj->baseZ), obj);
        child =
            actor_spawn(obj->part, 0x4046, TO_PIXELS(obj->part->homeX) - 72, TO_PIXELS(obj->part->homeY) + 2,
                        TO_PIXELS(obj->part->homeZ), obj->sprite->oam.flipX, 1);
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
        sprite_set_action(obj->child, 2, 0, 0);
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
        sprite_set_action(obj, 0xB, 0, 0);
        place_effect_at_base(obj, 0x2539);
        child = actor_spawn(obj->part, 0x4048, TO_PIXELS(obj->part->homeX) - 0x10,
                            TO_PIXELS(obj->part->homeY) + 8, TO_PIXELS(obj->part->homeZ) + 0x10,
                            obj->sprite->oam.flipX, 1);
        sprite_set_action(child, 2, 0, 0);
        child->child = obj->child;
        obj->child = child;
        child->showFlags.shadow = 1;
        child->touchFlags.hitOnce = 0;
        child->touchFlags.skipHurt = 0;
        SEND_SHOT(child, obj);
        child->state = spit_ball_fly;

        if ((u32)(obj->work.spitBall.spot - 3) <= 1)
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
        child->work.spitBall.rotation = (arc_tan2(aimDx, aimDy) >> 8) - 0x4000;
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
        if (obj->work.spitBall.spot > 2)
        {
            place_effect_at_base(obj, 0x254E);
            actor_release(obj);
            play_sound(SE_THUD, -1);
        }
        else
        {
            place_effect_at_base(obj, 0x2541);
            obj->state = NULL;
            obj->posZ = 0;
            sprite_set_action(obj, 0, 0, 0);
            play_sound(SE_THUD, -1);
        }
    }
}

/* 35 % for each hero, but not twice in a row for the same one, else one of six other spots. */
u32 bowletta_add_meteor(struct Actor *obj, s16 lastKind)
{
    u8 roll = mt19937_next() % 100;
    u8 kind;
    struct Actor *child;

    if (roll <= 34)
        kind = 0;
    else if (roll <= 69)
        kind = 1;
    else
        kind = mt19937_next() % 6 + 2;
    if (kind == lastKind && kind <= 1)
        kind += 2;

    switch (kind)
    {
    case 0:
        child =
            actor_spawn(obj->part, 0x404A, TO_PIXELS(obj->part->homeX) + 0x40, TO_PIXELS(obj->part->homeY),
                        TO_PIXELS(obj->part->homeZ) + 0xA0, obj->sprite->oam.flipX, 1);
        break;
    case 1:
        child =
            actor_spawn(obj->part, 0x404B, TO_PIXELS(obj->part->homeX) + 0x40, TO_PIXELS(obj->part->homeY),
                        TO_PIXELS(obj->part->homeZ) + 0xA0, obj->sprite->oam.flipX, kind);
        break;
    default:
        child =
            actor_spawn(obj->part, 0x404C, TO_PIXELS(obj->part->homeX) + 0x40, TO_PIXELS(obj->part->homeY),
                        TO_PIXELS(obj->part->homeZ) + 0xA0, obj->sprite->oam.flipX, 1);
        break;
    }
    child->child = obj->child;
    obj->child = child;

    WALK_TO(child, PIXELS(gMeteorSpotX[kind]), PIXELS(gMeteorSpotY[kind]), PIXELS(16), 0x2CC);
    child->touchFlags.hitOnce = 0;
    child->touchFlags.skipHurt = 0;
    SEND_SHOT(child, obj);

    child->handlers[CONTACT_BODY] = meteor_touch;
    child->handlers[CONTACT_HAMMER] = meteor_hit_by_hammer;
    child->u.dx = TO_PIXELS(obj->part->homeX);
    child->dy = TO_PIXELS(obj->part->homeY);
    child->state = meteor_land;
    return kind;
}

s32 meteor_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 result = hammer_contact_check(obj, partner, kind);
    s32 dx;
    s32 dy;

    if (result != 0)
        return result;
    place_effect_at_base(obj, 0x25D5);
    sprite_set_action(obj, 1, 0, 0);

    obj->targetX = PIXELS(obj->u.dx);
    obj->targetY = PIXELS(obj->dy);
    ARC_FROM_POS(obj);
    START_ARC(obj, 0x3800, 0x400);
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
        place_effect_at_base(obj, 0x25C7);
        actor_release(obj);
        obj->part->body.work.meteors.hit = 1;
        play_sound(SE_FLY_BACK, -1);
    }
}

/* A meteor a hero has knocked back hits her. */
static inline void bowletta_hurt_by_meteor(struct Actor *obj, s32 hit)
{
    bro_attack_hit(obj->target, obj, TO_PIXELS(obj->posX), TO_PIXELS(obj->posZ),
                   HIT_BY(obj->target) | HIT_HAMMER | HIT_COUNTER);
    sprite_set_action(obj, 1, 0, 0);
    obj->u.dx = 0x1E;
    obj->state = bowletta_meteors_hurt;
    obj->work.meteors.hit = hit;
}

void bowletta_meteors_rain(struct Actor *obj)
{
    if (obj->work.meteors.hit != 0)
    {
        bowletta_hurt_by_meteor(obj, 0x10);
    }
    else
    {
        if (--obj->work.meteors.wait <= 0)
        {
            obj->dh = bowletta_add_meteor(obj, obj->dh);
            obj->work.meteors.wait = 0x32;
            if (--obj->timer <= 0)
                obj->state = bowletta_meteors_last;
            play_sound(SE_QUAKE, -1);
        }
        if (--obj->work.meteors.effectTimer <= 0)
        {
            place_effect_at_base(obj, 0x25A3);
            obj->work.meteors.effectTimer = 0x14;
        }
    }
}

void bowletta_meteors_last(struct Actor *obj)
{
    if (obj->work.meteors.hit != 0)
    {
        bowletta_hurt_by_meteor(obj, 0x11);
    }
    else if (obj->child == NULL)
    {
        sprite_set_action(obj, 0xF, 0, 0);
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
        struct Actor *child = actor_spawn(obj->part, 0x4049, HOME_PX(obj->part), obj->sprite->oam.flipX, 1);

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
        if (obj->work.pick.variant == 0)
        {
            sprite_set_action(obj, 4, 0, 0);
            dist = SQRT(dx * dx + dy * dy);
            child->targetZ = dist / 0x300;
        }
        else
        {
            sprite_set_action(obj, 6, 0, 0);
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
        obj->sprite->rotation += 0x600;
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
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

/* work.meteors.hit tells which of the two states goes on. */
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
            sprite_set_action(obj, 0xE, 0, 0);
            if (obj->work.meteors.hit == 0x10)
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
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

s32 meteor_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    enemy_attack_hit(obj, partner, 0xFF);
    place_effect_at_base(obj, 0x25B9);
    actor_release(obj);
    return 0;
}

void meteor_land(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        place_effect_at_base(obj, 0x25AB);
        play_sound(0x76, -1);
        actor_release(obj);
    }
}

void bowletta_spit_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

s32 count_block_touch(struct Actor *obj, struct Actor *other, s32 kind)
{
    s16 *wait = &obj->timer;

    (*wait)--;
    if (*wait != 0)
    {
        play_sound(SE_KNOCK, -1);
        sprite_set_action(obj, *wait, 0, 0);
        obj->targetZ = PIXELS(3);
        obj->state = count_block_bounce;
        other->dh = 0;
    }
    else
    {
        play_sound(SE_BUMP, -1);
        place_effect_at_base(obj, 0x24CB);
        actor_release(obj);
    }
    return 0;
}

void count_clock_tick(struct Actor *obj)
{
    if (--obj->work.args.delay <= 0)
    {
        obj->work.args.delay = 0x3C;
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
            play_sound(0xA8, -1);
        }
    }
}

void bowletta_countdown_blow_stop(struct Actor *obj)
{
    if (obj->child->sprite->flags.animDone)
    {
        actor_release(obj->child);
        sprite_set_action(obj, 8, 0, 0);
        place_effect_at_base(obj, 0x2515);
        obj->state = bowletta_countdown_end;
    }
}

void bowletta_countdown_blow_start(struct Actor *obj)
{
    if (obj->child->sprite->flags.animDone)
    {
        sprite_set_action(obj->child, 1, 0, 0);
        obj->timer = 0x14;
        obj->dy = 0;
        obj->u.dx = 0;
        obj->state = bowletta_countdown_blowing;
    }
}

void bowletta_countdown_wait(struct Actor *obj)
{
    if (--obj->work.countdown.effectTimer <= 0)
    {
        place_effect_at_base(obj, 0x24E9);
        obj->work.countdown.effectTimer = 0xA;
    }
    if (obj->work.countdown.running == 0)
        obj->state = bowletta_countdown_inhale;
}

void bowletta_countdown_laugh(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 4, 0, 0);
        place_effect_at_base(obj, 0x25F5);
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

/* Takes the spat balls away again. */
s32 bowletta_clear(struct Actor *obj)
{
    obj->state = bowletta_clear_children;
    return 1;
}

/* The argument is the spot; at 3 and 4 the ball goes for the hero and bursts, at the others it stays on the
 * ground. */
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
    if (obj->work.pick.variant == 0)
        sprite_set_action(obj, 3, 0, 0);
    else
        sprite_set_action(obj, 5, 0, 0);
    obj->state = flaret_fireball_throw;
}

void bowletta_meteors_call(struct Actor *obj)
{
    sprite_set_action(obj, 0xD, 0, 0);
    place_effect_at_base(obj, 0x2563);
    play_sound(0x4B, -1);
    obj->state = bowletta_meteors_start;
}

void bowletta_spit_start(struct Actor *obj)
{
    sprite_set_action(obj, 0xA, 0, 0);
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
    if (TO_PIXELS(obj->posZ) <= 0x28)
    {
        obj->posZ = PIXELS(40);
        obj->state = NULL;
    }
}

void bowletta_countdown_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        while (obj->child != NULL)
        {
            effect_spawn_at(0x24E0, BASE_PX(obj->child), obj);
            actor_release(obj->child);
        }
        obj->state = NULL;
    }
}

void bowletta_countdown_inhale(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 6, 0, 0);
        place_effect_at_base(obj, 0x24FB);
        obj->state = bowletta_countdown_blow;
    }
}

void bowletta_countdown_conjure(struct Actor *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    place_effect_at_base(obj, 0x24BA);
    obj->state = bowletta_countdown_add_blocks;
}

void bowletta_meteors_start(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0xE, 0, 0);
        obj->timer = obj->work.meteors.wait;
        obj->work.meteors.wait = 0x32;
        obj->work.meteors.effectTimer = 0x14;
        obj->work.meteors.hit = 0;
        obj->dh = 3;
        obj->state = bowletta_meteors_rain;
    }
}
