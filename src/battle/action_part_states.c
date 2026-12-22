/* The attacks of Limbo Bro (limbo_bro_*) and of the Boos in the battles (boo_*). */

#include "global.h"
#include "struct/sprite.h"
#include "struct/actor.h"
#include "battle/action_part_states.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "actor/actor_inline.h"
#include "system/ram_routines.h"
#include "struct/actor_part.h"

/* The Boo with what it has taken from a bro, and its afterimage */
#define SPRITE_BOO_CARRYING 0x4136
#define SPRITE_BOO_AFTERIMAGE 0x4137
#define AFTERIMAGE_INTERVAL 3 /* frames */

/* The spotlight of Limbo Bro; the one for the second Limbo Bro has the next number */
#define SPRITE_LIMBO_LIGHT 0x40E0

/* Where he falls over, his height is divided by 0x1000 instead of 0x100; it is 0 anyway. */
void limbo_bro_light_limbo(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        struct ActorPart *ownerPart = obj->target->part;

        obj->drawDepth = obj->target->drawDepth - 1;
        if (obj->work.vars[0] != 0)
        {
            path_set_end(obj, ownerPart->homeX / 0x100 + 0x2A, ownerPart->homeY / 0x100,
                         ownerPart->homeZ / 0x1000, 0x100);
            obj->state = limbo_bro_light_fall;
        }
        else
        {
            path_set_end(obj, ownerPart->homeX / 0x100 + 0x22, ownerPart->homeY / 0x100,
                         ownerPart->homeZ / 0x100, 0x100);
            obj->state = limbo_bro_light_arrive;
        }
        path_set_speed(obj, obj->work.entrance.start);
        sprite_set_action(obj, 5, 0, 0);
        obj->sprite->animSpeed = obj->work.entrance.animSpeed;
        play_sound(0x112, -1);
    }
}

void limbo_bro_light_limbo_on(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        struct ActorPart *part = obj->target->part;

        path_set_end(obj, part->homeX / 0x100 + 0x22, part->homeY / 0x100, part->homeZ / 0x100, 0x100);
        path_set_speed(obj, obj->work.entrance.start);
        sprite_set_action(obj, 5, 0, 0);
        obj->sprite->animSpeed = obj->work.entrance.animSpeed;
        play_sound(0x112, -1);
        obj->state = limbo_bro_light_arrive;
    }
}

/* The light shows on the ground under the bro before it burns. */
void limbo_bro_light_appear(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        struct Actor *target;
        struct Actor *child;
        s32 partKind;
        u32 childKind;

        PLAY_ONCE(obj, 0x11);
        target = obj->target;
        partKind = obj->part->id;
        childKind = 0x40E1;
        if (partKind == 0x3C)
            childKind--;
        /* the target's position in pixels (8.8 fixed point, rounded toward zero) */
        child = actor_spawn(obj->part, childKind, target->posX / 0x100, target->posY / 0x100, 0,
                            obj->sprite->oam.bits.flipX, 1);
        obj->child = child;
        sprite_set_action(child, 2, 0, 0);
        child->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        child->flags.bits.noShadow = 1;
        child->drawDepth = target->drawDepth - 1;
        obj->state = limbo_bro_light_ignite;
    }
}

/* While the light burns it hurts the bro whenever he is on the ground. */
void limbo_bro_light_burn(struct Actor *obj)
{
    struct Actor *target = obj->target;
    if (!target->mode.bits.hurt && target->posZ == 0)
        enemy_attack_hit(obj, target, 0xFF);
    if (path_advance(obj) == 0)
    {
        struct Actor *child = obj->child;
        struct ActorPart *part;
        u32 effectId;
        s32 kind;

        kind = obj->part->id;
        effectId = 0x216E;
        if (kind == 0x3C)
            effectId -= 9;
        /* child base in pixels (8.8 fixed point, rounded toward zero) */
        effect_spawn_at(effectId, child->baseX / 0x100, child->baseY / 0x100, child->baseZ / 0x100, child);
        actor_release(child);
        sound_stop_song(0x10F);
        part = obj->part;
        path_set_end(obj, HOME_PX(part), 0x100);
        path_set_speed(obj, 0x300);
        play_sound(0x11B, -1);
        obj->state = limbo_bro_light_end;
    }
}

/* He stops for a fall 0x2A px before the bro, or right before him (0x22 px). */
void limbo_bro_ram_limbo(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        struct ActorPart *ownerPart = obj->target->part;

        obj->drawDepth = obj->target->drawDepth - 1;
        if (obj->work.vars[0] != 0)
        {
            path_set_end(obj, ownerPart->homeX / 0x100 + 0x2A, ownerPart->homeY / 0x100,
                         ownerPart->homeZ / 0x100, 0x100);
            obj->state = limbo_bro_ram_fall;
        }
        else
        {
            path_set_end(obj, ownerPart->homeX / 0x100 + 0x22, ownerPart->homeY / 0x100,
                         ownerPart->homeZ / 0x100, 0x100);
            obj->state = limbo_bro_ram_arrive;
        }
        path_set_speed(obj, obj->work.entrance.start);
        sprite_set_action(obj, 5, 0, 0);
        obj->sprite->animSpeed = obj->work.entrance.animSpeed;
        play_sound(0x112, -1);
        contact_list_add_enemy(obj);
        obj->handlers[2] = limbo_bro_ram_on_hammer;
    }
}

void limbo_bro_ram_limbo_on(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        struct ActorPart *ownerPart = obj->target->part;

        path_set_end(obj, ownerPart->homeX / 0x100 + 0x22, ownerPart->homeY / 0x100, ownerPart->homeZ / 0x100,
                     0x100);
        path_set_speed(obj, obj->work.entrance.start);
        sprite_set_action(obj, 5, 0, 0);
        obj->sprite->animSpeed = obj->work.entrance.animSpeed;
        play_sound(0x112, -1);
        obj->state = limbo_bro_ram_arrive;
    }
}

static inline void place_left_targets(struct Actor *obj, s32 y, s32 z)
{
    path_set_end(obj, -0x20, y, z, 0x100);
}

void limbo_bro_ram_dash(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        struct ActorPart *part = obj->target->part;

        place_left_targets(obj, part->homeY / 0x100, part->homeZ / 0x100);
        path_set_speed(obj, 0x300);
        sprite_set_action(obj, 0xC, 0, 0);
        obj->drawDepth = obj->target->drawDepth - 1;
        actor_spawn_hitbox(obj, 0x1830);
        obj->handlers[2] = contact_no_reaction;
        play_sound(0x86, -1);
        obj->state = limbo_bro_ram_come_back;
    }
}

/* He has left the screen on the left and comes back from the right. */
void limbo_bro_ram_come_back(struct Actor *obj)
{
    if (!path_step(obj))
    {
        struct ActorPart *part;
        s32 fixed;
        s32 x;
        s32 y;

        contact_list_remove(obj);
        sound_stop_song(0x86);
        part = obj->part;
        obj->posX = 256 << 8;
        obj->baseX = 256 << 8;
        fixed = part->homeY;
        obj->posY = fixed;
        obj->baseY = fixed;
        fixed = part->homeZ;
        obj->posZ = fixed;
        obj->baseZ = fixed;
        /* the part's target in pixels (8.8 fixed point, rounded toward zero) */
        fixed = part->homeX;
        if (fixed < 0)
            fixed += 0xFF;
        x = fixed >> 8;
        fixed = part->homeY;
        if (fixed < 0)
            fixed += 0xFF;
        y = fixed >> 8;
        fixed = part->homeZ;
        if (fixed < 0)
            fixed += 0xFF;
        path_set_end(obj, x, y, fixed >> 8, 0x100);
        path_set_speed(obj, 0x200);
        sprite_set_action(obj, 5, 0, 0);
        obj->sprite->animSpeed = obj->work.entrance.animSpeed;
        obj->state = limbo_bro_ram_straighten;
    }
}

/* A contact handler for attacks that a hammer can't stop. */
s32 contact_no_reaction(struct Actor *obj, struct Actor *partner, s32 kind)
{
    return -1;
}

/* A hammer hits him: he goes on in his hurt pose, faster. */
s32 limbo_bro_ram_on_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    s32 slot = enemy_hit_by_hammer(obj, partner, kind);
    if (slot != 0)
        return slot;
    path_set_speed(obj, 0x300);
    sprite_set_action(obj, 1, 0, 0);
    obj->motionLeft = slot;
    return 0;
}

void limbo_bro_ram_straighten(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, 8);
        obj->state = limbo_bro_ram_end;
    }
}

void limbo_bro_ram_arrive(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        path_set_frames(obj, 0x28);
        sound_stop_song(0x112);
        obj->state = limbo_bro_ram_wind_up;
    }
}

void limbo_bro_ram_fall(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, 6);
        sound_stop_song(0x112);
        effect_spawn_at(0x215C, BASE_PX(obj), obj);
        obj->state = limbo_bro_ram_lie;
    }
}

void limbo_bro_light_end(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, -1, -1, 0);
        sound_stop_song(0x11B);
        obj->state = NULL;
    }
}

void limbo_bro_light_ignite(struct Actor *obj)
{
    if (obj->child->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj->child, 0, 0, 0);
        path_set_frames(obj, 0xC);
        play_sound(0x10F, -1);
        obj->state = limbo_bro_light_burn;
    }
}

void limbo_bro_light_arrive(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, 0xF);
        sound_stop_song(0x112);
        obj->state = limbo_bro_light_reach_up;
    }
}

void limbo_bro_light_fall(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, 6);
        sound_stop_song(0x112);
        effect_spawn_at(0x215C, BASE_PX(obj), obj);
        obj->state = limbo_bro_light_lie;
    }
}

/* Limbo Bro limbos up to the bro and rams him: in his way to the left he can be hit with the hammer. With an
 * argument he falls over once on the way, which spoils the timing. */
u32 limbo_bro_ram_start(struct Actor *obj)
{
    obj->state = limbo_bro_ram_prepare;
    return 1;
}

/* Limbo Bro limbos up to the bro and pulls a spotlight on him, which hurts who stands in it: the bro has to
 * jump. The way there is the one of limbo_bro_ram_*. */
u32 limbo_bro_light_start(struct Actor *obj)
{
    obj->state = limbo_bro_light_prepare;
    return 1;
}

void limbo_bro_ram_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, -1, -1, 0);
        obj->state = NULL;
    }
}

void limbo_bro_ram_wind_up(struct Actor *obj)
{
    if (obj->sprite->frame == 1)
    {
        obj->sprite->flags.bits.hold = 1;
    }
    if (path_advance(obj) == 0)
    {
        PLAY_ONCE(obj, 0xB);
        obj->state = limbo_bro_ram_dash;
    }
}

void limbo_bro_ram_lie(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xE, 0, 0);
        path_set_frames(obj, 0x1E);
        obj->state = limbo_bro_ram_get_up;
    }
}

void limbo_bro_ram_prepare(struct Actor *obj)
{
    PLAY_ONCE(obj, 2);
    obj->state = limbo_bro_ram_approach;
}

void limbo_bro_light_reach_up(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        obj->timer = 0xC;
        obj->state = limbo_bro_light_pull;
    }
}

void limbo_bro_light_lie(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xE, 0, 0);
        path_set_frames(obj, 0x1E);
        obj->state = limbo_bro_light_get_up;
    }
}

void limbo_bro_light_prepare(struct Actor *obj)
{
    PLAY_ONCE(obj, 2);
    obj->state = limbo_bro_light_approach;
}

void limbo_bro_ram_get_up(struct Actor *obj)
{
    if (path_advance(obj) == 0)
    {
        PLAY_ONCE(obj, 7);
        obj->state = limbo_bro_ram_limbo_on;
    }
}

void limbo_bro_ram_approach(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        struct ActorPart *part = obj->target->part;

        path_set_end(obj, part->homeX / 0x100 + 0x44, part->homeY / 0x100, part->homeZ / 0x100, 0x100);
        path_set_speed(obj, 0x280);
        sprite_set_action(obj, 3, 0, 0);
        play_sound(0x11B, -1);
        obj->state = limbo_bro_ram_bend;
    }
}

void limbo_bro_light_pull(struct Actor *obj)
{
    if (obj->timer != 0)
    {
        obj->timer--;
    }
    else
    {
        PLAY_ONCE(obj, 0x10);
        obj->state = limbo_bro_light_appear;
    }
}

void limbo_bro_light_get_up(struct Actor *obj)
{
    if (path_advance(obj) == 0)
    {
        PLAY_ONCE(obj, 7);
        obj->state = limbo_bro_light_limbo_on;
    }
}

void limbo_bro_light_approach(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        struct ActorPart *part = obj->target->part;

        path_set_end(obj, part->homeX / 0x100 + 0x44, part->homeY / 0x100, part->homeZ / 0x100, 0x100);
        path_set_speed(obj, 0x280);
        sprite_set_action(obj, 3, 0, 0);
        play_sound(0x11B, -1);
        obj->state = limbo_bro_light_bend;
    }
}

void limbo_bro_ram_bend(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, 4);
        sound_stop_song(0x11B);
        obj->state = limbo_bro_ram_limbo;
    }
}

void limbo_bro_light_bend(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        PLAY_ONCE(obj, 4);
        sound_stop_song(0x11B);
        obj->state = limbo_bro_light_limbo;
    }
}

/* Sets how fast the height grows on a parabola: made positive, at least 2 */
#define SET_ARC_CURVE(obj, value)                    \
    {                                                \
        s32 curve = value;                           \
        s32 *arcCurve = &(obj)->work.entrance.curve; \
                                                     \
        if (curve <= 1)                              \
        {                                            \
            if (curve < 0)                           \
                curve = -curve;                      \
            else                                     \
                curve = 2;                           \
        }                                            \
        *arcCurve = curve;                           \
    }

/* Works the flight to (120, 108) at height 64 out: work.entrance.curve is the curve of its height, dh the
 * frames it takes. */
void boo_swoop_fly_up(struct Actor *obj)
{
    s32 dx;
    s32 dy;
    s32 dz;
    s32 steps;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->targetX = 0x7800;
        obj->targetY = 0x6C00;
        obj->targetZ = 0x4000;
        dx = obj->targetX - obj->baseX;
        dy = obj->targetY - obj->baseY;
        dz = obj->targetZ - obj->baseZ;
        steps = SQRT(dx * dx + dy * dy + dz * dz) / 0x200;
        SET_ARC_CURVE(obj, dz / (steps * steps))
        obj->u.dx = dx / 0x100;
        obj->dy = dy / 0x100;
        obj->dh = steps;
        obj->timer = 0;
        play_sound(0x8A, -1);
        obj->state = boo_swoop_rise;
    }
}

void boo_swoop_rise(struct Actor *obj)
{
    s32 ownerKind;
    s32 action;

    obj->posX = ((obj->u.dx * obj->timer) << 8) / obj->dh + obj->part->homeX;
    obj->posY = ((obj->dy * obj->timer) << 8) / obj->dh + obj->part->homeY;
    obj->posZ = (obj->timer * obj->timer) * obj->work.entrance.curve + obj->part->homeZ;
    if (++obj->timer > obj->dh)
    {
        ownerKind = -obj->target->part->id;
        action = 4;
        if (ownerKind != 1)
        {
            action = 0x15;
        }
        sprite_set_action(obj, action, 0, 0);
        obj->posX = obj->targetX;
        obj->posY = obj->targetY;
        obj->posZ = obj->targetZ;
        obj->timer = 0x40; /* hover frames */
        sound_stop_song(0x8A);
        play_sound(0x88, -1);
        obj->state = boo_swoop_hover;
    }
}

/* Bobs for 0x40 frames, then aims at the bro and swoops. */
void boo_swoop_hover(struct Actor *obj)
{
    struct ActorPart *dest;
    s32 height;
    s32 dx;
    s32 dy;
    s32 steps;

    height = obj->baseZ + gSineTable[(obj->timer * 4) & 0xFF] / 0x100;
    obj->baseZ = height;
    obj->posZ = height;
    if (--obj->timer == 0)
    {
        dest = obj->target->part;
        obj->targetX = dest->homeX;
        obj->targetY = dest->homeY;
        obj->targetZ = dest->homeZ;
        obj->vx = obj->baseX;
        obj->vy = obj->baseY;
        dx = obj->targetX - obj->baseX;
        dy = obj->targetY - obj->baseY;
        steps = SQRT(dx * dx + dy * dy) / 0x100;
        SET_ARC_CURVE(obj, obj->baseZ / (steps * steps))
        obj->u.dx = dx / 0x100;
        obj->dy = dy / 0x100;
        obj->dh = steps;
        obj->dhStep = 0;
        obj->timer = 0x100;
        sprite_set_action(obj, 5, 0, 0);
        contact_list_add_enemy(obj);
        obj->handlers[0] = boo_swoop_on_bro;
        obj->handlers[1] = boo_swoop_on_jump;
        obj->arcHeight = 3;
        obj->ground = 4;
        obj->state = boo_swoop_fly;
        sound_stop_song(0x88);
        play_sound(0x10F, -1);
    }
}

/* Flies past the bro and up again, faster and faster, and leaves afterimages behind. From twice the way to the
 * bro on it comes back over the right edge. */
void boo_swoop_fly(struct Actor *obj)
{
    struct Actor *trail;
    struct Sprite *rec;
    s32 dist;
    s32 fromApex;
    s32 anim;
    s32 *progress;
    s16 *apex;

    if (obj->ground != 0)
    {
        if (--obj->arcHeight == 0)
        {
            trail = actor_spawn_child(obj, SPRITE_BOO_AFTERIMAGE, NULL);
            trail->flags.bits.noShadow = 1;
            trail->work.vars[3] = 0;
            trail->drawDepth = obj->drawDepth + 1;
            /* the afterimage copies the pose the flyer is showing */
            rec = obj->sprite;
            if (SPRITE_ID(rec) == SPRITE_BOO_CARRYING)
            {
                anim = rec->anim + 2;
            }
            else
            {
                anim = 0;
            }
            sprite_set_action(trail, anim, 0, 0);
            trail->sprite->frame = obj->sprite->frame;
            trail->sprite->flags.bits.hold = 1;
            trail->state = boo_afterimage_step;
            path_set_frames(trail, 0xC);
            obj->arcHeight = AFTERIMAGE_INTERVAL;
            obj->ground--;
        }
    }

    /* x, y move linearly with progress; height is level * (progress - apex)^2 */
    obj->posX = (obj->u.dx * *(progress = &obj->dhStep)) / *(apex = &obj->dh) + obj->vx;
    obj->posY = (obj->dy * *progress) / *apex + obj->vy;
    fromApex = *progress / 0x100 - *apex;
    dist = fromApex * fromApex;
    obj->posZ = obj->work.entrance.curve * dist;
    obj->timer += 20;
    *progress += obj->timer;
    dist = *progress / 0x100;
    if (dist > *apex * 2)
    {
        obj->posX = obj->targetX = 256 << 8;
        obj->posY = obj->targetY = obj->part->homeY;
        obj->posZ = 300 << 8;
        sound_stop_song(0x10F);
        obj->state = boo_swoop_return;
    }
}

/* Waits until the last afterimage is gone. */
void boo_swoop_return(struct Actor *obj)
{
    struct ActorPart *part;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 steps;

    if (obj->child == NULL)
    {
        part = obj->part;
        dx = part->homeX - obj->posX;
        dy = part->homeY - obj->posY;
        dz = part->homeZ - obj->posZ;
        steps = SQRT(dx * dx + dy * dy) / 0x300;
        SET_ARC_CURVE(obj, dz / (steps * steps))
        obj->u.dx = dx / 0x100;
        obj->dy = dy / 0x100;
        obj->dh = steps;
        obj->timer = 0;
        contact_list_remove(obj);
        obj->state = boo_swoop_fly_home;
    }
}

void boo_swoop_fly_home(struct Actor *obj)
{
    struct ActorPart *part;
    s32 x;
    s32 y;
    s32 z;

    obj->posX = ((obj->u.dx * obj->timer) << 8) / obj->dh + obj->targetX;
    obj->posY = ((obj->dy * obj->timer) << 8) / obj->dh + obj->targetY;
    obj->posZ =
        ((obj->timer - obj->dh) * (obj->timer - obj->dh)) * obj->work.entrance.curve + obj->part->homeZ;
    if (++obj->timer > obj->dh)
    {
        part = obj->part;
        x = part->homeX;
        obj->baseX = x;
        obj->posX = x;
        y = part->homeY;
        obj->baseY = y;
        obj->posY = y;
        z = part->homeZ;
        obj->baseZ = z;
        obj->posZ = z;
        if (part->enemyState != 0)
        {
            PLAY_ONCE(obj, obj->sprite->anim + 4);
            obj->state = boo_swoop_end;
            sound_stop_song(0xA3);
        }
        else
        {
            sprite_set_action(obj, -1, -1, 0);
            obj->state = NULL;
        }
    }
}

/* An afterimage jumps back to the Boo when its time is up, until the Boo is past its own place or has been
 * jumped on. */
void boo_afterimage_step(struct Actor *obj)
{
    struct Actor *flyer;
    s32 x;
    s32 y;
    s32 z;
    s32 anim;

    if (path_advance(obj) == 0)
    {
        flyer = &obj->part->body;
        if (obj->work.vars[3] == 0 && flyer->posX < flyer->part->homeX)
        {
            x = flyer->posX;
            obj->baseX = x;
            obj->posX = x;
            y = flyer->posY;
            obj->baseY = y;
            obj->posY = y;
            z = flyer->posZ;
            obj->baseZ = z;
            obj->posZ = z;
            obj->drawDepth = obj->part->body.drawDepth + 1; /* the flyer's timer + 1 */
            /* copy the pose the flyer is showing */
            if (SPRITE_ID(flyer->sprite) == SPRITE_BOO_CARRYING)
            {
                anim = flyer->sprite->anim + 2;
            }
            else
            {
                anim = 0;
            }
            sprite_set_action(obj, anim, 0, 0);
            obj->sprite->frame = flyer->sprite->frame;
            obj->sprite->flags.bits.hold = 1;
            path_set_frames(obj, 0xC);
        }
        else
        {
            actor_release(obj);
        }
    }
}

/* Contact with the bro: when the hit has sealed something that was free before, the Boo carries it (action 0-3:
 * jump, hammer, hand, items). */
s32 boo_swoop_on_bro(struct Actor *obj, struct Actor *partner, s32 kind)
{
    struct Actor *target = obj->target;
    u16 *partFlags = &target->part->status;
    s32 newBits = (*partFlags & 0xF000) ^ 0xFFFF;
    u32 hit;
    s16 action;

    enemy_attack_hit(obj, target, 0xFF);
    obj->state = boo_swoop_fly;
    newBits &= *partFlags & 0xF000;
    hit = newBits << 16;
    if (hit != 0)
    {
        newBits = hit >> 28;
        action = 0;
        while (((s16)(1 ^ (newBits >> action))) & 1)
            action++;
        sprite_set_action(obj, action, SPRITE_BOO_CARRYING, 0);
        obj->part->enemyState = 1;
        play_sound(0xA3, -1);
    }
    return 0;
}

/* A bro has jumped on it: the afterimages end and it falls. */
s32 boo_swoop_on_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    struct Actor *node;
    u32 result;

    result = enemy_hit_by_jump(obj, partner, kind);
    if (result == 0)
    {
        for (node = obj->child; node != NULL; node = node->child)
        {
            node->work.vars[3] = 1;
        }
        obj->state = boo_fall;
        sound_stop_song(0x10F);
        result = 0;
    }
    return result;
}

void boo_swoop_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, -1, -1, 0);
        obj->state = NULL;
    }
}

/* The Boo vanishes, appears behind the bro and rams him from there; it can be hit with the hammer. */
u32 boo_ambush_start(struct Actor *obj)
{
    obj->state = boo_ambush_vanish;
    return 1;
}

/* The Boo flies up to the middle of the screen, hovers and swoops down on the bro along a parabola; it can be
 * jumped on. A hit can seal one of the bro's attacks or his items, and then the Boo flies home with it. */
u32 boo_swoop_start(struct Actor *obj)
{
    obj->state = boo_swoop_prepare;
    return 1;
}

void boo_ambush_vanish(struct Actor *obj)
{
    PLAY_ONCE(obj, -obj->target->part->id + 0xD);
    play_sound(0x119, -1);
    obj->state = boo_ambush_hide;
}

void boo_fall(struct Actor *obj)
{
    s32 remaining = obj->posZ - 0x200;

    obj->posZ = remaining;
    if (remaining <= 0)
    {
        obj->posZ = 0;
        obj->state = enemy_go_home_when_there;
    }
}

void boo_swoop_prepare(struct Actor *obj)
{
    PLAY_ONCE(obj, 2);
    obj->part->enemyState = 0;
    obj->state = boo_swoop_fly_up;
}

void boo_ambush_hide(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        path_set_frames(obj, 0x20);
        obj->posX = obj->target->part->homeX + 0x2000;
        obj->baseX = obj->posX;
        obj->posY = obj->target->part->homeY;
        obj->baseY = obj->posY;
        obj->posZ = obj->target->part->homeZ + 0x800;
        obj->baseZ = obj->posZ;
        sprite_hide(obj->sprite);
        sound_stop_song(0x119);
        obj->state = boo_ambush_appear;
    }
}

void boo_ambush_appear(struct Actor *obj)
{
    u8 busy = path_advance(obj);

    if (busy == 0)
    {
        sprite_set_action(obj, 0x10, 0, 0);
        sprite_show(obj->sprite);
        obj->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        effect_spawn_at(0x219E, 0, 0, 0, (struct Actor *)(u32)busy);
        contact_list_add_enemy(obj);
        obj->handlers[2] = boo_ambush_on_hammer;
        play_sound(0xD5, -1);
        obj->state = boo_ambush_wind_up;
    }
}

s32 boo_ambush_on_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 slot = enemy_hit_by_hammer(obj, partner, kind);
    if (slot != 0)
        return slot;
    path_set_speed(obj, 0x300);
    sprite_set_action(obj, 1, 0, 0);
    obj->motionLeft = slot;
    return 0;
}

void boo_ambush_wind_up(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0x11, 0, 0);
        path_set_frames(obj, 0x10);
        obj->drawDepth = obj->target->drawDepth + 1;
        sound_stop_song(0xD5);
        obj->state = boo_ambush_dash;
    }
}

void boo_ambush_dash(struct Actor *obj)
{
    if (path_advance(obj) == 0)
    {
        path_set_end(obj, -0x20, obj->baseY / 0x100, obj->baseZ / 0x100, 0x100);
        path_set_speed(obj, 0x200);
        PLAY_ONCE(obj, 0x12);
        play_sound(0x83, -1);
        obj->state = boo_ambush_come_back;
    }
}

void boo_ambush_come_back(struct Actor *obj)
{
    struct ActorPart *part;
    s32 targetY;
    s32 targetZ;

    if (path_step(obj) == 0)
    {
        contact_list_remove(obj);
        part = obj->part;
        obj->posX = 0x10000;
        obj->baseX = 0x10000;
        targetY = part->homeY;
        obj->posY = targetY;
        obj->baseY = targetY;
        targetZ = part->homeZ;
        obj->posZ = targetZ;
        obj->baseZ = targetZ;
        sprite_set_action(obj, 3, 0, 0);
        path_set_end(obj, HOME_PX(part), 0x100);
        path_set_speed(obj, 0x300);
        sound_stop_song(0x83);
        obj->state = boo_ambush_end;
    }
}

void boo_ambush_end(struct Actor *obj)
{
    if (path_step(obj) == 0)
    {
        sprite_set_action(obj, -1, -1, 0);
        obj->state = NULL;
    }
}
