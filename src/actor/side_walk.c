/* Attacks of Hermie III (slams a claw, spits shots), the Oho Jee (circles the heroes or runs around them), the
 * four sisters Chucklissa, Hoohoolia, Oholina and Teeheena (a hug, and a roll that carries the hero away) and
 * Jojora. */

#include "global.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"
#include "actor/actor_motion.h"
#include "actor/side_walk.h"
#include "effect/particle_points.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "battle/partner_contact.h"
#include "gfx/sprite_list.h"
#include "actor/actor_candidates.h"
#include "system/mt19937.h"
#include "globals.h"
#include "actor/actor_inline.h"
#include "actor/actor_shot.h"

void hermie_slam_wait(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        sound_stop_song(0x7C);
        if (obj->work.turn.action != 0)
        {
            if (obj->work.turn.side == 0)
            {
                sprite_set_action(obj, 9, 0, 0);
            }
            else
            {
                sprite_set_action(obj, 0xF, 0, 0);
            }
            obj->state = hermie_slam_switch;
        }
        else
        {
            if (obj->work.turn.side == 0)
            {
                sprite_set_action(obj, 0x1E, 0, 0);
            }
            else
            {
                sprite_set_action(obj, 0x1F, 0, 0);
            }
            obj->timer = 3;
            obj->state = hermie_slam_strike;
        }
    }
}

void hermie_slam_strike(struct Actor *obj)
{
    u32 effectId;

    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        play_sound(0x44, -1);
        obj->work.turn.time = 0;
        if (obj->work.turn.side == 0)
        {
            sprite_set_action(obj, 0xA, 0, 0);
            effectId = 0x163A;
        }
        else
        {
            sprite_set_action(obj, 0x10, 0, 0);
            effectId = 0x16BC;
        }
        gEffectFollower = actor_spawn_hitbox(obj, effectId);
        obj->touchFlags.bits.hitOnce = 1;
        obj->handlers[0] = hermie_claw_touch;
        obj->handlers[1] = hermie_claw_hit_by_jump;
        obj->sprite->animSpeed = obj->work.turn.speed;
        obj->state = hermie_slam_follow_through;
    }
}

void hermie_spit_shoot(struct Actor *obj)
{
    struct ActorPart *heroA;
    struct Actor *shot;

    if (obj->sprite->flags.bits.animDone)
    {
        heroA = gWorld->slots[SLOT_MARIO];
        if (!(gWorld->slots[SLOT_LUIGI]->body.mode.bits.side == SIDE_HERO ||
              heroA->body.mode.bits.side == SIDE_HERO))
        {
            sprite_set_action(obj, 0, 0, 0);
            obj->state = NULL;
        }
        else
        {
            sprite_set_action(obj, 0x16, 0, 0);
            effect_spawn_at(0x1DF0, obj->baseX / 256, obj->baseY / 256, obj->baseZ / 256, obj);
            shot = actor_spawn(obj->part, 0x4101, obj->baseX / 256 - 26, obj->baseY / 256 + 2,
                               obj->baseZ / 256 + 11, obj->sprite->oam.bits.flipX, 1);
            obj->child = shot;
            shot->showFlags.bits.shadow = 2;
            shot->touchFlags.bits.hitOnce = obj->touchFlags.bits.hitOnce;
            shot->touchFlags.bits.skipHurt = 0;
            shot->onEnd = actor_end_attack;
            share_attack(shot, obj);
            shot->drawGroup = obj->drawGroup;
            contact_list_add_enemy(shot);
            shot->handlers[0] = hermie_shot_touch;
            shot->handlers[2] = hermie_shot_hit_by_hammer;
            shot->state = hermie_shot_aim;
            shot->work.bob.speed = obj->work.spit.speed;
            sprite_set_action(shot, 1, 0, 0);
            shot->dh = 0;
            play_sound(0x12B, -1);
            obj->state = hermie_spit_next;
        }
    }
}

/* Picks one of the heroes who are still up. */
void hermie_shot_aim(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    s32 found = 0;
    s32 pick;

    do
    {
        pick = mt19937_next() & 1;
        if (pick == 0)
        {
            if (mario->mode.bits.side == SIDE_HERO)
                found = 1;
        }
        else if (luigi->mode.bits.side == SIDE_HERO)
            found = 1;
        if (luigi->mode.bits.side != SIDE_HERO && mario->mode.bits.side != SIDE_HERO)
        {
            actor_release(obj);
            return;
        }
    } while (found == 0);
    if (pick == 0)
    {
        obj->targetX = mario->part->homeX - obj->baseX;
        obj->targetY = mario->part->homeY - obj->baseY;
    }
    else
    {
        obj->targetX = luigi->part->homeX - obj->baseX;
        obj->targetY = luigi->part->homeY - obj->baseY;
    }
    obj->u.dx = obj->baseX / 0x100;
    obj->dy = obj->baseY / 0x100;
    obj->targetZ = obj->baseZ;
    obj->work.bob.phase = 0;
    obj->state = hermie_shot_fly;
}

/* On a line through the hero, bobbing up and down. */
void hermie_shot_fly(struct Actor *obj)
{
    s32 offsetY;

    obj->posX -= obj->work.bob.speed;
    offsetY = ((obj->posX - (obj->u.dx << 8)) * obj->targetY) / obj->targetX;
    obj->posY = offsetY + (obj->dy << 8);
    obj->posZ = obj->targetZ + (gSineTable[(u8)obj->work.bob.phase] / 0x40 << 3);
    obj->work.bob.phase += mt19937_next() & 7;
    if (obj->sprite->flags.bits.animDone && obj->dh == 0)
    {
        obj->dh++;
        sprite_set_action(obj, 0, 0, 0);
    }
    if (obj->posX / 0x100 <= -0x20)
    {
        actor_release(obj);
    }
}

s32 hermie_shot_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    return smash_shot(obj, partner, kind, 0x1DF8);
}

s32 hermie_shot_touch(struct Actor *obj, struct Actor *other, s32 kind)
{
    effect_spawn_at(0x1E01, BASE_PX(obj), obj);
    enemy_attack_hit(obj, other, 0xFF);
    actor_release(obj);
    return 0;
}

void hermie_spit_next(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        if (--obj->work.spit.shots <= 0)
        {
            obj->state = NULL;
        }
        else
        {
            obj->timer = obj->work.spit.pause;
            obj->state = hermie_spit_wait;
        }
    }
}

/* The damage goes to the claw's own body. */
s32 hermie_claw_hit_by_jump(struct Actor *obj, struct Actor *other, s32 kind)
{
    struct ActorPart *part;
    struct Actor *claw;
    u32 contact = jump_contact_check(obj, other, kind);

    if (contact != 0)
    {
        return contact;
    }
    if (obj->work.turn.side == 0)
    {
        part = gWorld->slots[2];
    }
    else
    {
        part = gWorld->slots[1];
    }
    claw = &part->body;
    bro_attack_hit(other, claw, claw->posX / 0x100, claw->posZ / 0x100, HIT_BY(other) | HIT_COUNTER);
    return 0;
}

s32 hermie_claw_touch(struct Actor *obj, struct Actor *other, s32 kind)
{
    obj->work.turn.time = 1;
    enemy_attack_hit(obj, other, 0xFF);
    return 0;
}

void hermie_slam_follow_through(struct Actor *obj)
{
    u32 effectId;

    if (obj->sprite->flags.bits.animDone)
    {
        obj->sprite->animSpeed = 0x10;
        if (obj->work.turn.side == 0)
        {
            sprite_set_action(obj, 0xC, 0, 0);
            effectId = 0x1660;
        }
        else
        {
            sprite_set_action(obj, 0x12, 0, 0);
            effectId = 0x16E2;
        }
        gEffectFollower = actor_spawn_hitbox(obj, effectId);
        obj->handlers[0] = hermie_claw_touch;
        obj->handlers[1] = hermie_claw_hit_by_jump;
        obj->state = hermie_slam_end;
    }
}

/* Lowers the claw it has shown and takes the other one. */
void hermie_slam_switch(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->work.turn.side = (obj->work.turn.side + 1) & 1;
        obj->work.turn.time = 0;
        obj->work.turn.action = 0;
        if (obj->work.turn.side == 0)
        {
            sprite_set_action(obj, 7, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 0xD, 0, 0);
        }
        obj->state = hermie_slam_raise;
    }
}

void hermie_slam_raise(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.turn.side == 0)
        {
            sprite_set_action(obj, 8, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 0xE, 0, 0);
        }
        obj->timer = obj->work.turn.time;
        play_sound(0x7C, -1);
        obj->state = hermie_slam_wait;
    }
}

/* The arguments: how many shots (0: chosen by chance), their speed and the pause between them. */
u32 hermie_spit(struct Actor *obj)
{
    s32 prevCount = obj->work.spit.shots;

    if (obj->work.spit.shots == 0)
    {
        obj->work.spit.shots = mt19937_next() % 5;
        obj->work.spit.speed = 0x100;
        obj->work.spit.pause = prevCount;
    }
    obj->state = hermie_spit_start;
    return 1;
}

/* What the attack does when its script gives it no arguments */
#define SLAM_DEFAULT_ARGS(obj)                                                                   \
    {                                                                                            \
        if (obj->work.turn.time == 0 && obj->work.turn.speed == 0 && obj->work.turn.action == 0) \
        {                                                                                        \
            obj->work.turn.time = 8;                                                             \
            obj->work.turn.speed = 0x10;                                                         \
            obj->work.turn.action = 0;                                                           \
        }                                                                                        \
    }

u32 hermie_slam_other_claw(struct Actor *obj)
{
    SLAM_DEFAULT_ARGS(obj);
    obj->work.turn.side = 1;
    obj->state = hermie_slam_start;
    return 1;
}

/* The arguments: frames until the slam, the speed of its animation, and whether it switches claws first. */
u32 hermie_slam(struct Actor *obj)
{
    SLAM_DEFAULT_ARGS(obj);
    obj->work.turn.side = 0;
    obj->state = hermie_slam_start;
    return 1;
}

void hermie_spit_wait(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 0x15, 0, 0);
        obj->state = hermie_spit_shoot;
    }
}

void hermie_spit_start(struct Actor *obj)
{
    sprite_set_action(obj, 0x14, 0, 0);
    effect_spawn_at(0x1DE6, BASE_PX(obj), obj);
    obj->state = hermie_spit_open;
}

void hermie_slam_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->sprite->animSpeed = 0x10;
        obj->state = NULL;
    }
}

void hermie_slam_start(struct Actor *obj)
{
    if (obj->work.turn.side == 0)
    {
        sprite_set_action(obj, 7, 0, 0);
    }
    else
    {
        sprite_set_action(obj, 0xD, 0, 0);
    }
    obj->state = hermie_slam_raise;
}

void hermie_spit_open(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0x15, 0, 0);
        obj->state = hermie_spit_shoot;
    }
}

/* Lands, then walks in front of the heroes: to bothX when two are left (u.dx is 1), to oneX for a single one. */
#define OHO_JEE_HOP_DOWN(obj, bothX, oneX, nextState)                                  \
    {                                                                                  \
        struct Actor *heroA;                                                           \
                                                                                       \
        obj->posZ += obj->targetX;                                                     \
        obj->targetX -= obj->targetZ;                                                  \
        if (obj->posZ <= 0)                                                            \
        {                                                                              \
            obj->posZ = 0;                                                             \
            sprite_set_action(obj, 3, 0, 0);                                           \
            heroA = &gWorld->slots[SLOT_MARIO]->body;                                  \
            if (gWorld->slots[SLOT_LUIGI]->body.part->id >= 0 || heroA->part->id >= 0) \
            {                                                                          \
                obj->u.dx = 1;                                                         \
                WALK_TO(obj, bothX, 0x6C00, obj->baseZ, 0x200);                        \
            }                                                                          \
            else                                                                       \
            {                                                                          \
                obj->u.dx = 0;                                                         \
                WALK_TO(obj, oneX, 0x6C00, obj->baseZ, 0x200);                         \
            }                                                                          \
            obj->state = nextState;                                                    \
            play_sound(0x81, -1);                                                      \
        }                                                                              \
    }

/* u.dx: whether a hero stands in the front row; otherwise the circle lies further left. */
void oho_jee_circle_hop_down(struct Actor *obj)
{
    OHO_JEE_HOP_DOWN(obj, 0x7800, 0x5800, oho_jee_circle_arrive);
}

/* targetX and targetY are now the radii of the ellipse, targetZ the angle. */
void oho_jee_circle_set_off(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        play_sound(0xD2, -1);
        obj->onEnd = actor_end_attack;
        obj->touchFlags.bits.hitOnce = 0;
        obj->touchFlags.bits.skipHurt = 0;
        contact_list_add_enemy(obj);
        obj->handlers[0] = oho_jee_circle_touch;
        if (obj->u.dx != 0)
        {
            obj->targetX = (obj->baseX - 0x5000) / 0x100;
        }
        else
        {
            obj->targetX = (obj->baseX - 0x3000) / 0x100;
        }
        obj->targetY = 18;
        obj->targetZ = 0;
        obj->timer = 10;
        obj->state = oho_jee_circle_run;
    }
}

void oho_jee_circle_run(struct Actor *obj)
{
    s32 limit;

    if (--obj->timer <= 0)
    {
        if (obj->targetZ > 0x80)
        {
            effect_spawn_at(0x20F5, BASE_PX(obj), obj);
        }
        else
        {
            effect_spawn_at(0x20EC, BASE_PX(obj), obj);
        }
        obj->timer = 10;
    }

    if (obj->u.dx != 0)
    {
        obj->posX = (gCosineTable[(u8)obj->targetZ] / 0x40) * obj->targetX + 0x5000;
    }
    else
    {
        obj->posX = (gCosineTable[(u8)obj->targetZ] / 0x40) * obj->targetX + 0x3000;
    }
    obj->posY = (gSineTable[(u8)obj->targetZ] / 0x40) * obj->targetY + 0x6C00;

    obj->targetZ += obj->work.sway.speed;
    limit = obj->work.sway.count << 8;
    if (obj->targetZ > limit || obj->targetZ < -limit)
    {
        if (obj->u.dx != 0)
        {
            obj->posX = 0x7800;
        }
        else
        {
            obj->posX = 0x5800;
        }
        obj->posY = 0x6C00;
        obj->timer = 0x2D;
        obj->state = oho_jee_circle_end;
    }
}

void oho_jee_round_hop_down(struct Actor *obj)
{
    OHO_JEE_HOP_DOWN(obj, 0x8000, 0x6800, oho_jee_round_arrive);
}

/* Runs along the sides of a diamond around the heroes; sway.step is the side. */
void oho_jee_round_begin(struct Actor *obj)
{
    obj->work.sway.step = 0;
    if (obj->work.sway.side != 0)
    {
        obj->targetY = 0x5A00;
    }
    else
    {
        obj->targetY = 0x7E00;
    }
    if (obj->u.dx != 0)
    {
        obj->targetX = 0x4800;
    }
    else
    {
        obj->targetX = 0x3000;
    }
    obj->targetZ = obj->baseZ;
    obj->motionSpeed = obj->work.sway.speed;
    obj->flags.bits.absTarget = 1;
    obj->motionStart = 0;
    start_motion(obj);
    obj->timer = 10;
    obj->state = oho_jee_round_side_1;
}

void oho_jee_round_side_1(struct Actor *obj)
{
    TRAIL_EFFECT(obj, 0x2122, 10);
    if (obj->motionLeft == 0)
    {
        obj->work.sway.step = 1;
        obj->targetY = 0x6C00;
        if (obj->u.dx != 0)
        {
            obj->targetX = 0x2800;
        }
        else
        {
            obj->targetX = -0x800;
        }
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = obj->work.sway.speed;
        obj->flags.bits.absTarget = 1;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = oho_jee_round_side_2;
    }
}

void oho_jee_round_side_2(struct Actor *obj)
{
    TRAIL_EFFECT(obj, 0x2122, 10);
    if (obj->motionLeft == 0)
    {
        obj->work.sway.step = 2;
        if (obj->work.sway.side != 0)
        {
            obj->targetY = 0x7E00;
        }
        else
        {
            obj->targetY = 0x5A00;
        }
        if (obj->u.dx != 0)
        {
            obj->targetX = 0x4800;
        }
        else
        {
            obj->targetX = 0x3000;
        }
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = obj->work.sway.speed;
        obj->flags.bits.absTarget = 1;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = oho_jee_round_side_3;
    }
}

void oho_jee_round_side_3(struct Actor *obj)
{
    TRAIL_EFFECT(obj, 0x212B, 10);
    if (obj->motionLeft == 0)
    {
        obj->work.sway.step = 3;
        obj->targetY = 0x6C00;
        if (obj->u.dx != 0)
        {
            obj->targetX = 0x8000;
        }
        else
        {
            obj->targetX = 0x6800;
        }
        obj->targetZ = obj->baseZ;
        obj->motionSpeed = obj->work.sway.speed;
        obj->flags.bits.absTarget = 1;
        obj->motionStart = 0;
        start_motion(obj);
        obj->state = oho_jee_round_side_4;
    }
}

void oho_jee_round_side_4(struct Actor *obj)
{
    TRAIL_EFFECT(obj, 0x212B, 10);
    if (obj->motionLeft == 0)
    {
        if (--obj->work.sway.count > 0)
        {
            oho_jee_round_begin(obj);
        }
        else
        {
            obj->timer = 0x2D;
            obj->state = oho_jee_round_end;
        }
    }
}

void oho_jee_round_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x81);
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = 4;
        obj->state = oho_jee_round_set_off;
    }
}

s32 oho_jee_circle_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    enemy_attack_hit(obj, partner, 0xFF);
    obj->state = oho_jee_circle_run;
    return 0;
}

void oho_jee_round_end(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sound_stop_song(0xD2);
        sprite_set_action(obj, 6, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void oho_jee_circle_end(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sound_stop_song(0xD2);
        sprite_set_action(obj, 6, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void oho_jee_circle_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x81);
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = 4;
        obj->state = oho_jee_circle_set_off;
    }
}

/* The arguments: which way round, how many rounds (0: 2, and the way by chance) and the speed. */
u32 oho_jee_round(struct Actor *obj)
{
    if (obj->work.sway.count == 0)
    {
        obj->work.sway.side = mt19937_next() & 1;
        obj->work.sway.count = 2;
        obj->work.sway.speed = 0x280;
    }
    obj->state = oho_jee_round_hop_up;
    return 1;
}

/* The same arguments. */
u32 oho_jee_circle(struct Actor *obj)
{
    if (obj->work.sway.count == 0)
    {
        obj->work.sway.side = mt19937_next() & 1;
        obj->work.sway.count = 3;
        obj->work.sway.speed = 2;
    }
    if (obj->work.sway.side != 0)
    {
        obj->work.sway.speed = -obj->work.sway.speed;
    }
    obj->state = oho_jee_circle_hop_up;
    return 1;
}

void oho_jee_round_set_off(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        play_sound(0xD2, -1);
        sprite_set_action(obj, 5, 0, 0);
        obj->onEnd = actor_end_attack;
        obj->touchFlags.bits.hitOnce = 0;
        obj->touchFlags.bits.skipHurt = 0;
        contact_list_add_enemy(obj);
        obj->handlers[0] = oho_jee_round_touch;
        obj->state = oho_jee_round_begin;
    }
}

void oho_jee_round_hop_up(struct Actor *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    obj->targetX = 0x300;
    obj->targetZ = 0x33;
    obj->state = oho_jee_round_hop_down;
}

void oho_jee_circle_hop_up(struct Actor *obj)
{
    sprite_set_action(obj, 2, 0, 0);
    obj->targetX = 0x300;
    obj->targetZ = 0x33;
    obj->state = oho_jee_circle_hop_down;
}

s32 oho_jee_round_touch(struct Actor *obj, struct Actor *part, s32 kind)
{
    enemy_attack_hit(obj, part, 0xFF);
    switch (obj->work.sway.step)
    {
    case 0:
        obj->state = oho_jee_round_side_1;
        break;
    case 1:
        obj->state = oho_jee_round_side_2;
        break;
    case 2:
        obj->state = oho_jee_round_side_3;
        break;
    default:
        obj->state = oho_jee_round_side_4;
        break;
    }
    return 0;
}

/* Both halves of a sister */
#define SISTER_ACTION(obj, action)                     \
    {                                                  \
        sprite_set_action(obj, action, 0, 0);          \
        sprite_set_action((obj)->child, action, 0, 0); \
    }

void sister_hug_step_back(struct Actor *obj)
{
    gEffectFollower = NULL;
    obj->drawGroup = obj->target->drawGroup;
    obj->child->drawGroup = obj->target->drawGroup;
    SISTER_ACTION(obj, 3);
    WALK_TO(obj, obj->baseX + 0x1000, obj->baseY, obj->baseZ, 0x100);
    obj->state = sister_hug_wait;
}

void sister_hug_approach(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        SISTER_ACTION(obj, 4);
        WALK_TO(obj, obj->target->part->homeX + 0x6800, obj->target->part->homeY, obj->baseZ, 0x100);
        play_sound(0x6C, -1);
        obj->state = sister_hug_arrive;
    }
}

void sister_hug_leap(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        SISTER_ACTION(obj, 7);
        obj->touchFlags.bits.hitOnce = 1;
        obj->touchFlags.bits.skipHurt = 1;
        obj->onEnd = actor_end_attack;
        gEffectFollower = actor_spawn_hitbox(obj, 0x178E);
        obj->handlers[0] = sister_hug_touch;
        obj->work.sister.caught = 0;
        WALK_TO(obj, obj->target->part->homeX + 0x1800, obj->target->part->homeY, obj->baseZ, 0x199);
        obj->state = sister_hug_reach;
    }
}

/* The hero ends up between the sister's two halves. */
void sister_hug_reach(struct Actor *obj)
{
    gEffectFollower->posX = obj->posX;
    gEffectFollower->posY = obj->posY;
    gEffectFollower->posZ = obj->posZ;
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
void sister_hug_grab(struct Actor *obj)
{
    struct Actor *target;
    u32 ownerFlagged;

    if (obj->work.sister.caught == 0)
    {
        SISTER_ACTION(obj, 9);
        WALK_TO(obj, obj->part->homeX, obj->part->homeY, obj->part->homeZ, 0x300);
        obj->state = sister_hug_home;
        return;
    }
    if (obj->target->onEnd != NULL)
    {
        obj->target->onEnd(obj->target);
    }
    target = obj->target;
    target->state = hero_held_wait;
    ownerFlagged = (target->part->status & STATUS_POISONED) != 0;
    sprite_hide(target->sprite);
    if (obj->work.sister.hero == 0)
    {
        if (obj->work.sister.look == 0)
        {
            if (ownerFlagged != 0)
            {
                sprite_set_action(obj->child, 0, 0x411F, 0);
                sprite_set_action(obj, 0, 0x411E, 0);
            }
            else
            {
                sprite_set_action(obj->child, 0, 0x4117, 0);
                sprite_set_action(obj, 0, 0x4116, 0);
            }
        }
        else if (ownerFlagged != 0)
        {
            sprite_set_action(obj->child, 0, 0x4123, 0);
            sprite_set_action(obj, 0, 0x4122, 0);
        }
        else
        {
            sprite_set_action(obj->child, 0, 0x411B, 0);
            sprite_set_action(obj, 0, 0x411A, 0);
        }
        effect_spawn_at(0x1F5B, BASE_PX(obj), obj);
    }
    else
    {
        if (obj->work.sister.look == 0)
        {
            if (ownerFlagged != 0)
            {
                sprite_set_action(obj->child, 0, 0x4121, 0);
                sprite_set_action(obj, 0, 0x4120, 0);
            }
            else
            {
                sprite_set_action(obj->child, 0, 0x4119, 0);
                sprite_set_action(obj, 0, 0x4118, 0);
            }
        }
        else if (ownerFlagged != 0)
        {
            sprite_set_action(obj->child, 0, 0x4125, 0);
            sprite_set_action(obj, 0, 0x4124, 0);
        }
        else
        {
            sprite_set_action(obj->child, 0, 0x411D, 0);
            sprite_set_action(obj, 0, 0x411C, 0);
        }
        effect_spawn_at(0x1F74, BASE_PX(obj), obj);
    }
    play_sound(0xAE, -1);
    obj->state = sister_hug_release;
}

void sister_hug_release(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_show(obj->target->sprite);
        obj->target->state = NULL;
        enemy_attack_hit(obj, obj->target, 0xFF);
        if (obj->work.sister.look == 0)
        {
            sprite_set_action(obj, 0, 0x4112, 0);
            sprite_set_action(obj->child, 0, 0x4113, 0);
            SISTER_ACTION(obj, 9);
        }
        else
        {
            sprite_set_action(obj, 0, 0x4114, 0);
            sprite_set_action(obj->child, 0, 0x4115, 0);
            SISTER_ACTION(obj, 9);
        }
        WALK_TO(obj, obj->part->homeX, obj->part->homeY, obj->part->homeZ, 0x300);
        obj->state = sister_hug_home;
    }
}

void sister_roll_start(struct Actor *obj)
{
    obj->drawGroup = obj->target->drawGroup;
    obj->child->drawGroup = obj->target->drawGroup;
    obj->drawDepth = obj->target->drawDepth;
    obj->child->drawDepth = obj->target->drawDepth + 1;
    if (obj->work.sister.hero == 0)
    {
        SISTER_ACTION(obj, 0xA);
        effect_spawn_at(0x1F8D, BASE_PX(obj), obj);
    }
    else
    {
        SISTER_ACTION(obj, 0xB);
        effect_spawn_at(0x1F95, BASE_PX(obj), obj);
    }
    play_sound(0x88, -1);
    obj->state = sister_roll_walk_off;
}

static inline u16 sister_ball_sprite(struct Actor *obj)
{
    if (obj->work.sister.hero == 0)
    {
        if (obj->work.sister.look == 0)
            return 0x4126;
        return 0x4128;
    }
    if (obj->work.sister.look == 0)
        return 0x4127;
    return 0x4129;
}

/* u.dx keeps the shadow for sister_roll_toss_hero. */
void sister_roll_launch(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_hide(obj->child->sprite);
        obj->child->flags.bits.attached = 0;
        sprite_set_action(obj, 0, sister_ball_sprite(obj), 0);
        obj->posY = obj->target->part->homeY;
        obj->posZ += 0x3000;
        obj->dh = 0;
        obj->targetZ = 0x300;
        obj->u.dx = obj->showFlags.bits.shadow;
        obj->flags.bits.noShadow = 0;
        obj->showFlags.bits.shadow = 3;
        contact_list_add_enemy(obj);
        obj->handlers[0] = sister_roll_touch;
        obj->handlers[2] = sister_roll_hit_by_hammer;
        obj->state = sister_roll_fall;
    }
}

void sister_roll_fall(struct Actor *obj)
{
    obj->posX -= 0x300;
    obj->posZ += obj->targetZ;
    obj->targetZ -= 0x33;
    obj->sprite->rotation += 0x100;
    if (obj->posZ <= 0x3000)
    {
        play_sound(0x8B, -1);
        play_sound(0x6C, -1);
        effect_spawn_at(0x1FC7, BASE_PX(obj), obj);
        obj->posZ = 0x3000;
        obj->timer = 10;
        obj->state = sister_roll_run;
    }
}

/* Takes the hero along to the left edge. */
void sister_roll_run(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        effect_spawn_at(0x1FDC, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100 - 0x30, obj);
        obj->timer = 10;
    }
    obj->drawDepth = obj->target->drawDepth + 5;
    obj->posX -= 0x300;
    obj->sprite->rotation += 0x100;
    if (obj->target->state == hero_held_wait)
    {
        obj->target->posX -= 0x300;
    }
    if (obj->posX / 0x100 <= -0x40)
    {
        sound_stop_song(0x6C);
        play_sound(0x40, -1);
        effect_spawn_at(0x1FCF, 0, obj->child->child->baseY / 0x100, obj->child->child->baseZ / 0x100 - 0x30,
                        obj);
        obj->state = sister_roll_toss_hero;
    }
}

/* The hero flies back from there; targetZ keeps sister.look, as the arc takes its place. */
void sister_roll_toss_hero(struct Actor *obj)
{
    obj->showFlags.bits.shadow = obj->u.dx;
    obj->flags.bits.noShadow = 0;
    contact_list_remove(obj);
    obj->targetZ = obj->work.sister.look;
    obj->targetX = obj->target->part->homeX;
    obj->targetY = obj->target->part->homeY;
    obj->u.dx = obj->target->posX / 0x100;
    obj->dy = obj->target->posY / 0x100;
    obj->dh = obj->target->posZ / 0x100;
    START_ARC(obj, 0x3000, 0x380);
    obj->timer = 0;
    obj->state = sister_roll_hero_fly;
}

void sister_roll_hero_fly(struct Actor *obj)
{
    struct Actor *owner;
    s32 fromApex;
    s32 drop;
    s32 apexH;

    owner = obj->target;
    owner->posX = (obj->work.arc.dx * obj->timer) / obj->work.arc.frames + (obj->u.dx << 8);
    owner->posY = (obj->work.arc.dy * obj->timer) / obj->work.arc.frames + (obj->dy << 8);
    fromApex = obj->timer - obj->work.arc.frames / 2;
    drop = (fromApex * fromApex) * obj->work.arc.curve;
    apexH = (obj->dh << 8) + 0x3000;
    owner->posZ = drop + apexH;
    obj->timer++;
    if (obj->timer >= obj->work.arc.frames / 2)
    {
        struct Actor *carried = obj->target;

        if (carried->posZ <= 0)
        {
            /* landed */
            carried->posZ = carried->part->homeZ;
            obj->work.sister.look = obj->targetZ;
            carried->state = NULL;
            enemy_attack_hit(obj, carried, 0xFF);
            sprite_show(obj->child->sprite);
            if (obj->work.sister.look == 0)
            {
                sprite_set_action(obj, 0, 0x4112, 0);
                SISTER_ACTION(obj, 0xE);
            }
            else
            {
                sprite_set_action(obj, 0, 0x4114, 0);
                SISTER_ACTION(obj, 0xE);
            }
            obj->sprite->rotation = 0;
            obj->posX = 0x12C00;
            obj->posY = obj->part->homeY;
            obj->posZ = obj->part->homeZ;
            obj->child->posX = 0x12C00;
            obj->child->posY = obj->posY;
            obj->child->posZ = obj->posZ;
            obj->child->flags.bits.attached = 1;
            obj->drawGroup = obj->target->drawGroup;
            obj->child->drawGroup = obj->target->drawGroup;
            obj->drawDepth = obj->target->drawDepth;
            obj->child->drawDepth = obj->target->drawDepth + 1;
            WALK_TO(obj, obj->part->homeX, obj->part->homeY, obj->part->homeZ, 0x180);
            obj->state = sister_roll_walk_home;
        }
    }
}

void sister_roll_fly_back(struct Actor *obj)
{
    s32 h;
    s32 peakH;

    obj->posX = (obj->work.arc.dx * obj->timer) / obj->work.arc.frames + (obj->u.dx << 8);
    obj->posY = (obj->work.arc.dy * obj->timer) / obj->work.arc.frames + (obj->dy << 8);
    h = ((obj->timer - obj->work.arc.frames / 2) * (obj->timer - obj->work.arc.frames / 2)) *
        obj->work.arc.curve;
    peakH = (obj->dh << 8) + 0x2800;
    h += peakH;
    obj->posZ = h;
    obj->child->posX = obj->posX;
    obj->child->posY = obj->posY;
    obj->child->posZ = obj->posZ;
    obj->timer++;
    if (obj->timer >= obj->work.arc.frames / 2 && obj->posZ <= 0)
    {
        obj->state = enemy_go_home_when_there;
    }
}

void sister_roll_knocked_back(struct Actor *obj)
{
    struct ActorPart *part;
    s32 *targetX;

    effect_spawn_at(0x1FCF, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100 - 0x30, obj);
    sprite_show(obj->child->sprite);
    obj->child->flags.bits.attached = 1;
    if (obj->work.sister.look == 0)
    {
        sprite_set_action(obj, 0, 0x4112, 0);
        SISTER_ACTION(obj, 1);
    }
    else
    {
        sprite_set_action(obj, 0, 0x4114, 0);
        SISTER_ACTION(obj, 1);
    }
    obj->sprite->rotation = 0;
    obj->drawGroup = obj->target->drawGroup;
    obj->child->drawGroup = obj->target->drawGroup;
    obj->drawDepth = obj->target->drawDepth;
    obj->child->drawDepth = obj->target->drawDepth + 1;
    obj->posZ -= 0x3000;
    if (obj->posZ < 0)
    {
        obj->posZ = 0;
    }

    targetX = &obj->targetX;
    part = obj->part;
    *targetX = part->homeX;
    obj->targetY = part->homeY;
    obj->targetZ = part->homeZ;

    ARC_FROM_POS(obj);
    START_ARC(obj, 0x2800, 0x280);
    obj->timer = 0;
    obj->state = sister_roll_fly_back;
}

void jojora_freeze_approach(struct Actor *obj)
{
    obj->drawGroup = obj->target->drawGroup;
    obj->drawDepth = obj->target->drawDepth - 5;
    sprite_set_action(obj, 3, 0, 0);
    WALK_TO(obj, obj->target->part->homeX + 0x1800, obj->target->part->homeY, obj->baseZ, 0x199);
    play_sound(0x99, -1);
    obj->state = jojora_freeze_arrive;
}

void jojora_freeze_strike(struct Actor *obj)
{
    struct Actor *companion;

    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer > 0)
        {
            return;
        }
        contact_list_remove(obj);
        if (obj->target->onEnd != NULL)
        {
            obj->target->onEnd(obj->target);
        }
        obj->target->state = hero_held_wait;
        sprite_set_action(obj, 6, 0, 0);
        effect_spawn_at(0x1EC0, HOME_PX(obj->target->part), obj);
        companion =
            actor_spawn(obj->part, 0x4111, HOME_PX(obj->target->part), obj->sprite->oam.bits.flipX, 1);
        obj->child = companion;
        companion->drawGroup = obj->drawGroup;
        companion->drawDepth = obj->drawDepth;
        companion->flags.bits.noShadow = 1;
        companion->state = jojora_ice_end;
        pass_hit_flags(companion, obj);
        companion->onEnd = actor_end_attack;
        share_attack(companion, obj);
        gEffectFollower = actor_spawn_hitbox(companion, 0x173E);
        companion->handlers[2] = NULL;
        WALK_TO(obj, obj->target->part->homeX + 0x4000, obj->target->part->homeY, obj->baseZ, 0x199);
        play_sound(0x98, -1);
        obj->state = jojora_freeze_end;
    }
}

void jojora_ice_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        actor_release(obj);
    }
}

void jojora_freeze_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->target->state = NULL;
        sprite_set_action(obj, 7, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

void jojora_freeze_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x99);
        sprite_set_action(obj, 4, 0, 0);
        contact_list_add_enemy(obj);
        play_sound(0x118, -1);
        obj->state = jojora_freeze_wind_up;
    }
}

s32 sister_roll_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 found = hammer_contact_check(obj, partner, kind);

    if (found != 0)
    {
        return found;
    }
    obj->state = sister_roll_knocked_back;
    sound_stop_song(0x6C);
    play_sound(0x40, -1);
    return 0;
}

s32 sister_roll_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    void (*callback)(struct Actor *) = obj->target->onEnd;

    if (callback != NULL)
    {
        callback(obj->target);
    }
    obj->target->state = hero_held_wait;
    obj->state = sister_roll_run;
    return 0;
}

void sister_roll_walk_off(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        SISTER_ACTION(obj, 0xC);
        WALK_TO(obj, obj->baseX + 0x8000, obj->baseY, obj->baseZ, 0x200);
        play_sound(0x6C, -1);
        obj->state = sister_roll_curl_up;
    }
}

s32 sister_hug_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    obj->work.sister.caught = 1;
    obj->motionLeft = 0;
    obj->state = sister_hug_reach;
    return 0;
}

void sister_roll_walk_home(struct Actor *obj)
{
    struct Actor *child = obj->child;

    child->posX = obj->posX;
    child->posY = obj->posY;
    child->posZ = obj->posZ;
    if (obj->motionLeft == 0)
    {
        obj->state = NULL;
        child->state = NULL;
    }
}

void sister_hug_home(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->state = NULL;
        obj->child->state = NULL;
    }
}

/* State of a hero whose picture the enemy has taken over. */
void hero_held_wait(struct Actor *obj)
{
}

void sister_hug_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x6C);
        SISTER_ACTION(obj, 5);
        obj->state = sister_hug_wind_up;
    }
}

void sister_hug_wait(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        obj->timer = 0x1E;
        obj->state = sister_hug_approach;
    }
}

/* No script starts this one. */
u32 jojora_taunt(struct Actor *obj)
{
    obj->state = jojora_taunt_walk;
    return 1;
}

u32 jojora_freeze(struct Actor *obj)
{
    obj->state = jojora_freeze_approach;
    return 1;
}

u32 sister_roll(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.sister.hero, obj);
    obj->state = sister_roll_start;
    return 1;
}

u32 sister_hug(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.sister.hero, obj);
    obj->state = sister_hug_step_back;
    return 1;
}

void sister_init_look_1(struct Actor *obj)
{
    obj->onHit = sister_add_half_1;
}

void sister_init_look_0(struct Actor *obj)
{
    obj->onHit = sister_add_half_0;
}

void jojora_taunt_walk(struct Actor *obj)
{
    sprite_set_action(obj, 8, 0, 0);
    WALK_TO(obj, obj->target->part->homeX + 0x3800, obj->target->part->homeY, obj->baseZ, 0x180);
    obj->state = jojora_taunt_arrive;
}

void jojora_freeze_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->timer = 0xA;
        obj->state = jojora_freeze_strike;
    }
}

void sister_roll_curl_up(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        SISTER_ACTION(obj, 0xD);
        sound_stop_song(0x6C);
        play_sound(0x8C, -1);
        effect_spawn_at(0x1FA6, BASE_PX(obj), obj);
        obj->state = sister_roll_launch;
    }
}

void sister_hug_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        SISTER_ACTION(obj, 6);
        obj->timer = 4;
        obj->state = sister_hug_leap;
    }
}

static inline void sister_add_half(struct Actor *obj, u32 sprite)
{
    struct Actor *child;

    child = actor_spawn_child(obj, sprite, NULL);
    child->flags.bits.noShadow = 1;
    child->flags.bits.attached = 1;
    child->drawDepth = obj->drawDepth + 1;
    sprite_set_action(obj, 0, 0, 0);
    obj->state = NULL;
}

void sister_add_half_1(struct Actor *obj)
{
    sister_add_half(obj, 0x4115);
}

/* A sister consists of two pictures, so that she can hold a hero between them. */
void sister_add_half_0(struct Actor *obj)
{
    sister_add_half(obj, 0x4113);
}

void jojora_taunt_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 9, 0, 0);
        effect_spawn_at(0x1E8A, BASE_PX(obj), obj);
        obj->state = jojora_taunt_wait;
    }
}

void jojora_taunt_wait(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        obj->timer = 0x3C;
        obj->state = jojora_taunt_end;
    }
}

void jojora_taunt_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone && --obj->timer <= 0)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}
