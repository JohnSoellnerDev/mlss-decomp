/* Attacks of Bowletta (number blocks over the heroes' heads that run against a clock, a ball she spits at a
 * spot on the ground, meteors) and the Flaret's fireball. */

#include "global.h"
#include "struct/actor.h"
#include "struct/world.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "actor/actor_candidates.h"
#include "actor/anim_sets.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "actor/actor_motion.h"
#include "battle/partner_contact.h"
#include "system/mt19937.h"
#include "system/ram_routines.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "actor/actor_inline.h"

void bowletta_countdown_add_blocks(struct Actor *obj)
{
    struct Actor *children[2];
    struct ActorPart *bro;
    s32 i;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        for (i = 0; i < 2; i++)
        {
            bro = gWorld->slots[i + SLOT_MARIO];
            children[i] =
                actor_spawn(obj->part, 0x4047, bro->body.part->homeX / 0x100, bro->body.part->homeY / 0x100,
                            bro->body.part->homeZ / 0x100 + 0x28, 0, 1);
            sprite_set_action(children[i], obj->work.countdown.hits, 0, 0);
            children[i]->child = obj->child;
            obj->child = children[i];
            children[i]->flags.bits.noShadow = 1;
            children[i]->touchFlags.bits.hitOnce = 0;
            children[i]->touchFlags.bits.skipHurt = 0;
            children[i]->handler68 = actor_end_attack;
            children[i]->attack = obj->attack;
            children[i]->target = obj->target;
            contact_list_add_enemy(children[i]);
            children[i]->handlers[0] = count_block_touch;
            children[i]->timer = obj->work.countdown.hits;
            children[i]->state = NULL;
            effect_spawn_at(0x24C2, children[i]->posX / 0x100, children[i]->posY / 0x100,
                            children[i]->posZ / 0x100, children[i]);
        }
        play_sound(0x119, -1);
        obj->state = bowletta_countdown_laugh;
    }
}

/* Object type of the number sprite that counts down once a second (its action is the digit shown). */
#define OBJ_COUNTDOWN_DIGIT 0x8031

void bowletta_countdown_add_clock(struct Actor *obj)
{
    struct ActorPart *part;
    struct Actor *digit;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 5, 0, 0);
        part = obj->part;
        digit = actor_spawn(part, OBJ_COUNTDOWN_DIGIT, part->homeX / 0x100, part->homeY / 0x100,
                            (part->homeZ / 0x100) + 0x40, 0, 1);
        sprite_set_action(digit, obj->work.countdown.seconds, 0, 0);
        digit->child = obj->child;
        obj->child = digit;
        digit->flags.bits.noShadow = 1;
        digit->touchFlags.bits.hitOnce = 0;
        digit->touchFlags.bits.skipHurt = 0;
        digit->handler68 = actor_end_attack;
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

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 7, 0, 0);
        effect_spawn_at(0x2503, obj->baseX / 0x100, obj->baseY / 0x100 + 5, obj->baseZ / 0x100, obj);
        child = actor_spawn(obj->part, 0x4046, obj->part->homeX / 0x100 - 72, obj->part->homeY / 0x100 + 2,
                            obj->part->homeZ / 0x100, obj->sprite->oam.bits.flipX, 1);
        child->child = obj->child;
        obj->child = child;
        child->flags.bits.noShadow = 1;
        play_sound(0x9D, -1);
        obj->state = bowletta_countdown_blow_start;
    }
}

void bowletta_countdown_blowing(struct Actor *obj)
{
    struct Actor *hero;

    hero = &gWorld->slots[SLOT_MARIO]->body;
    if (hero->part->hp != 0 && hero->posZ <= 0 && obj->u.dx == 0)
    {
        partner_link_update(obj, hero, 0xFF);
        obj->u.dx = 1;
    }
    hero = &gWorld->slots[SLOT_LUIGI]->body;
    if (hero->part->hp != 0 && hero->posZ <= 0 && obj->dy == 0)
    {
        partner_link_update(obj, hero, 0xFF);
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

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        place_effect_at_base(obj, 0x2539);
        child = actor_spawn(obj->part, 0x4048, obj->part->homeX / 0x100 - 0x10, obj->part->homeY / 0x100 + 8,
                            obj->part->homeZ / 0x100 + 0x10, obj->sprite->oam.bits.flipX, 1);
        sprite_set_action(child, 2, 0, 0);
        child->child = obj->child;
        obj->child = child;
        child->showFlags.bits.shadow = 1;
        child->touchFlags.bits.hitOnce = 0;
        child->touchFlags.bits.skipHurt = 0;
        child->handler68 = actor_end_attack;
        share_attack(child, obj);
        contact_list_add_enemy(child);
        child->state = spit_ball_fly;

        if ((u32)(obj->work.spitBall.spot - 3) <= 1)
        {
            child->targetX = obj->target->part->homeX;
            child->targetY = obj->target->part->homeY;
        }
        else
        {
            child->targetX = gSpitSpotX[obj->work.spitBall.spot] << 8;
            child->targetY = gSpitSpotY[obj->work.spitBall.spot] << 8;
        }
        child->targetZ = 0x800;
        child->motionSpeed = 0x400;
        child->flags.bits.absTarget = 1;
        child->motionStart = 0;
        start_motion(child);
        child->work.spitBall.spot = obj->work.spitBall.spot;
        child->work.spitBall.rotation = 0;

        aimDx = gSpitSpotX[obj->work.spitBall.spot] + 0x10;
        aimDx -= obj->part->homeX / 0x100;
        aimDy = -8 - obj->part->homeZ / 0x100;
        child->work.spitBall.rotation = (arc_tan2(aimDx, aimDy) >> 8) + 0xFFFFC000;
        play_sound(0x86, -1);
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
            play_sound(0x8B, -1);
        }
        else
        {
            place_effect_at_base(obj, 0x2541);
            obj->state = NULL;
            obj->posZ = 0;
            sprite_set_action(obj, 0, 0, 0);
            play_sound(0x8B, -1);
        }
    }
}

/* 35 % for each hero, but not twice in a row for the same one, else one of six other spots. */
u32 bowletta_add_meteor(struct Actor *obj, u32 lastKindArg)
{
    u8 kind;
    u8 roll;
    s16 lastKind;
    struct Actor *child;

    lastKind = lastKindArg;
    roll = mt19937_next() % 100;
    if (roll <= 34)
    {
        kind = 0;
    }
    else if (roll <= 69)
    {
        kind = 1;
    }
    else
    {
        kind = mt19937_next() % 6 + 2;
    }
    if (kind == lastKind && kind <= 1)
    {
        kind += 2;
    }

    switch (kind)
    {
    case 0:
        child = actor_spawn(obj->part, 0x404A, obj->part->homeX / 0x100 + 0x40, obj->part->homeY / 0x100,
                            obj->part->homeZ / 0x100 + 0xA0, obj->sprite->oam.bits.flipX, 1);
        break;
    case 1:
        child = actor_spawn(obj->part, 0x404B, obj->part->homeX / 0x100 + 0x40, obj->part->homeY / 0x100,
                            obj->part->homeZ / 0x100 + 0xA0, obj->sprite->oam.bits.flipX, kind);
        break;
    default:
        child = actor_spawn(obj->part, 0x404C, obj->part->homeX / 0x100 + 0x40, obj->part->homeY / 0x100,
                            obj->part->homeZ / 0x100 + 0xA0, obj->sprite->oam.bits.flipX, 1);
        break;
    }
    child->child = obj->child;
    obj->child = child;

    WALK_TO(child, gMeteorSpotX[kind] << 8, gMeteorSpotY[kind] << 8, 0x1000, 0x2CC);
    child->touchFlags.bits.hitOnce = 0;
    child->touchFlags.bits.skipHurt = 0;
    child->handler68 = actor_end_attack;
    share_attack(child, obj);
    contact_list_add_enemy(child);

    child->handlers[0] = meteor_touch;
    child->handlers[2] = meteor_hit_by_hammer;
    child->u.dx = obj->part->homeX / 0x100;
    child->dy = obj->part->homeY / 0x100;
    child->state = meteor_land;
    return kind;
}

s32 meteor_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 result;
    s32 dx;
    s32 dy;

    result = hammer_contact_check(obj, partner, kind);
    if (result != 0)
    {
        return result;
    }
    place_effect_at_base(obj, 0x25D5);
    sprite_set_action(obj, 1, 0, 0);

    obj->targetX = obj->u.dx << 8;
    obj->targetY = obj->dy << 8;
    ARC_FROM_POS(obj);
    START_ARC(obj, 0x3800, 0x400);
    obj->timer = result;
    obj->state = meteor_fly_back;
    obj->targetZ = result;
    return 0;
}

void meteor_fly_back(struct Actor *obj)
{
    obj->targetZ -= 0x800;
    obj->sprite->rotation = obj->targetZ;
    FLY_ARC(obj, 0x3800);
    if (obj->timer >= obj->work.arc.frames)
    {
        place_effect_at_base(obj, 0x25C7);
        actor_release(obj);
        obj->part->body.work.meteors.hit = 1;
        play_sound(0xCC, -1);
    }
}

void bowletta_meteors_rain(struct Actor *obj)
{
    if (obj->work.meteors.hit != 0)
    {
        resolve_contact_action(obj->target, obj, obj->posX / 0x100, obj->posZ / 0x100,
                               HIT_BY(obj->target) | HIT_HAMMER | HIT_COUNTER);
        sprite_set_action(obj, 1, 0, 0);
        obj->u.dx = 0x1E;
        obj->state = bowletta_meteors_hurt;
        obj->work.meteors.hit = 0x10;
    }
    else
    {
        if (--obj->work.meteors.wait <= 0)
        {
            obj->dh = bowletta_add_meteor(obj, obj->dh);
            obj->work.meteors.wait = 0x32;
            if (--obj->timer <= 0)
            {
                obj->state = bowletta_meteors_last;
            }
            play_sound(0x8C, -1);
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
        resolve_contact_action(obj->target, obj, obj->posX / 0x100, obj->posZ / 0x100,
                               HIT_BY(obj->target) | HIT_HAMMER | HIT_COUNTER);
        sprite_set_action(obj, 1, 0, 0);
        obj->u.dx = 0x1E;
        obj->state = bowletta_meteors_hurt;
        obj->work.meteors.hit = 0x11;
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
    struct Actor *child;
    s32 startX;
    s32 startY;
    s32 aimX;
    s32 aimY;
    s32 *hopX;
    s32 *hopY;
    s32 dx;
    s32 dy;
    s32 dist;
    s32 duration;
    s32 half;
    s32 curve;

    if (obj->sprite->flags.bits.animDone)
    {
        child = actor_spawn(obj->part, 0x4049, HOME_PX(obj->part), obj->sprite->oam.bits.flipX, 1);
        child->child = obj->child;
        obj->child = child;
        child->showFlags.bits.shadow = 1;
        child->touchFlags.bits.hitOnce = 0;
        child->touchFlags.bits.skipHurt = 0;
        child->handler68 = actor_end_attack;
        share_attack(child, obj);
        contact_list_add_enemy(child);

        startX = child->posX;
        startY = child->posY;
        aimX = obj->target->part->homeX;
        aimY = obj->target->part->homeY;
        hopX = &child->targetX;
        dx = aimX - startX;
        *hopX = dx;
        hopY = &child->targetY;
        dy = aimY - startY;
        *hopY = dy;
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
            {
                child->targetZ = 0x30;
            }
        }

        child->u.dx = startX / 0x100;
        child->dy = startY / 0x100;
        child->dh = 0;
        duration = dist / 0x1B3;
        half = duration / 2;
        curve = (child->targetZ << 8) / (half * half);
        if (curve == 1)
        {
            curve = 2;
        }
        child->work.arc.curve = -curve;
        child->work.arc.frames = duration;
        child->work.arc.dx = dx;
        child->work.arc.dy = dy;
        child->timer = 0;
        child->state = flaret_fireball_hop;
        play_sound(0x9C, -1);
        obj->state = flaret_fireball_end;
    }
}

void flaret_fireball_hop(struct Actor *obj)
{
    if (obj->posX / 0x100 < -0x20)
    {
        actor_release(obj);
    }
    else
    {
        obj->sprite->rotation += 0x600;
        FLY_ARC_TO(obj, obj->targetZ << 8);
        if (obj->timer > obj->work.arc.frames / 2 && obj->posZ / 0x100 <= 7)
        {
            obj->posZ = 0x800;
            obj->u.dx = obj->posX / 0x100;
            obj->dy = obj->posY / 0x100;
            obj->timer = 0;
        }
    }
}

void flaret_fireball_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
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
            {
                obj->state = bowletta_meteors_rain;
            }
            else
            {
                obj->state = bowletta_meteors_last;
            }
            obj->work.meteors.hit = 0;
        }
    }
}

void bowletta_meteors_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

s32 meteor_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    partner_link_update(obj, partner, 0xFF);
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
    if (obj->sprite->flags.bits.animDone)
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
        play_sound(0x47, -1);
        sprite_set_action(obj, *wait, 0, 0);
        obj->targetZ = 0x300;
        obj->state = count_block_bounce;
        other->dh = 0;
    }
    else
    {
        play_sound(0x55, -1);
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
            play_sound(0x10A, -1);
        }
        else
        {
            play_sound(0xA8, -1);
        }
    }
}

void bowletta_countdown_blow_stop(struct Actor *obj)
{
    if (obj->child->sprite->flags.bits.animDone)
    {
        actor_release(obj->child);
        sprite_set_action(obj, 8, 0, 0);
        place_effect_at_base(obj, 0x2515);
        obj->state = bowletta_countdown_end;
    }
}

void bowletta_countdown_blow_start(struct Actor *obj)
{
    if (obj->child->sprite->flags.bits.animDone)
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
    {
        obj->state = bowletta_countdown_inhale;
    }
}

void bowletta_countdown_laugh(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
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
    {
        obj->work.countdown.hits = 5;
    }
    if (obj->work.countdown.seconds == 0)
    {
        obj->work.countdown.seconds = 4;
    }
    obj->state = bowletta_countdown_conjure;
    return 1;
}

void flaret_fireball_start(struct Actor *obj)
{
    obj->work.pick.variant = mt19937_next() & 1;
    if (obj->work.pick.variant == 0)
    {
        sprite_set_action(obj, 3, 0, 0);
    }
    else
    {
        sprite_set_action(obj, 5, 0, 0);
    }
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
    {
        actor_release(obj->child);
    }
    obj->state = NULL;
}

void count_block_bounce(struct Actor *obj)
{
    obj->posZ += obj->targetZ;
    obj->targetZ -= 0x80;
    if ((obj->posZ / 0x100) <= 0x28)
    {
        obj->posZ = 0x2800;
        obj->state = NULL;
    }
}

void bowletta_countdown_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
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
    if (obj->sprite->flags.bits.animDone)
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
    if (obj->sprite->flags.bits.animDone)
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
