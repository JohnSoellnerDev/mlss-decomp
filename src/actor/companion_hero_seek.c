/* Attacks of Cackletta in her first battle: lightning on one hero after the other or on both, bats that fly in
 * rows, and dark holes that wander about until a hero falls in. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/battle_sound.h"
#include "system/ram_routines.h"
#include "actor/actor_candidates.h"
#include "actor/companion_hero_seek.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_parts.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "hero/hero_inline.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "globals.h"
#include "actor/actor_inline.h"

/* A sprite's depth: SPRITE_ORDER_DEFAULT unless placed against another. */
#define SPRITE_ORDER_DEFAULT 0x400

/* `progress` at the end of a motion */
#define PROGRESS_FULL 0x4000

/* Counts progress up to PROGRESS_FULL in the given number of frames (path_advance_flagged). */
#define START_WAIT(obj, frames)                        \
    if ((obj)->part->hp != 0)                          \
    {                                                  \
        (obj)->motionStart = PROGRESS_FULL / (frames); \
        (obj)->progress = 0;                           \
        (obj)->flags.motion.done = 0;                  \
    }

/* Sends a bat to a place on the screen. */
#define BAT_FLY_TO(obj, map, x, y, z, speed)                                                      \
    if ((obj)->part->hp != 0)                                                                     \
    {                                                                                             \
        path_set_end(obj, battle_map_camera_x(map) + (x), battle_map_camera_y(map) + (y), z, -1); \
        path_set_speed(obj, speed);                                                               \
    }

/* The state of a bat that is on its way: once there it flies on, and that is the state `next`. */
#define BAT_FLY_ON(obj, x, y, z, speed, next)                     \
    {                                                             \
        struct World **world = &gWorld;                           \
                                                                  \
        path_step(obj);                                           \
        if ((obj)->flags.motion.done)                             \
        {                                                         \
            BAT_FLY_TO(obj, world_focus(*world), x, y, z, speed); \
            (obj)->state = next;                                  \
        }                                                         \
    }

/* The bytes of a spot a hole flies to; at the end the indices of the spots it can go to from there and 0xFF */
enum HoleSpotByte
{
    HOLE_SPEED, /* 1/64 pixel per frame */
    HOLE_X, /* on the screen */
    HOLE_Y,
    HOLE_NEXT,
};

extern const u8 *gHoleSpots[2][18];

void cackletta_holes_create(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(obj, 5, 0x40BE);

        child = actor_spawn_child(obj, 0x40C0, NULL);
        child->flags.bits.noShadow = 1;
        child->flags.bits.ownDepth = 1;
        child->state = hole_open;
        hole_open(child);
        child->link.holeSpot = gHoleSpots[0][0];
        child->vz = 0;

        child = actor_spawn_child(obj, 0x40C0, NULL);
        child->flags.bits.noShadow = 1;
        child->flags.bits.ownDepth = 1;
        child->state = hole_open;
        hole_open(child);
        child->link.holeSpot = gHoleSpots[1][0];
        child->vz = 1;

        play_sound(0x15D, -1);
        effect_spawn_at(0x2C7D, POS_PX(obj), obj);
        obj->state = cackletta_holes_laugh;
    }
}

/* A hole with a hero in it is drawn in two halves, one behind and one in front of them; the other hole keeps
 * out of the way. */
void cackletta_holes_watch(struct Actor *obj)
{
    struct Actor *child;
    struct Actor *grand;
    struct Sprite *attached;
    s32 soundTimer;
    s32 placed;

    if (obj->child == NULL)
    {
        obj->state = NULL;
        return;
    }
    soundTimer = obj->u.timing - 1;
    obj->u.timing = soundTimer;
    if ((soundTimer << 16) < 0)
    {
        play_sound(0x15D, -1);
        obj->u.timing = RANDOM(40) + 30;
    }
    if (--obj->work.holes.effectTimer < 0)
    {
        effect_spawn_at(0x2C7D, POS_PX(obj), obj);
        obj->work.holes.effectTimer = RANDOM(10) + 50;
    }
    /* bit 0: the child was placed by its attached sprite, bit 1: the grandchild */
    placed = 0;
    child = obj->child;
    attached = child->work.hole.back;
    if (attached != NULL)
    {
        u16 partnerOrder = child->target->sprite->depth;

        child->sprite->depth = partnerOrder + 1;
        attached->depth = partnerOrder - 1;
        attached->x = child->sprite->x;
        attached->y = child->sprite->y;
        placed = 1;
    }
    grand = obj->child->child;
    if (grand != NULL && grand->work.hole.back != NULL)
    {
        struct Sprite *grandAttached = grand->work.hole.back;
        u16 grandPartnerOrder = grand->target->sprite->depth;

        grand->sprite->depth = grandPartnerOrder + 1;
        grandAttached->depth = grandPartnerOrder - 1;
        grandAttached->x = grand->sprite->x;
        grandAttached->y = grand->sprite->y;
        placed |= 2;
    }
    switch (placed)
    {
    case 0:
        obj->child->sprite->depth = SPRITE_ORDER_DEFAULT;
        if (obj->child->child != NULL)
            obj->child->child->sprite->depth = SPRITE_ORDER_DEFAULT;
        break;
    case 1:
        if (obj->child->child != NULL)
        {
            if (obj->child->posY < obj->child->child->posY)
                obj->child->child->sprite->depth = obj->child->sprite->depth - 3;
            else
                obj->child->child->sprite->depth = obj->child->sprite->depth + 1;
        }
        break;
    case 2:
        if (obj->child->child->posY < obj->child->posY)
            obj->child->sprite->depth = obj->child->child->sprite->depth - 3;
        else
            obj->child->sprite->depth = obj->child->child->sprite->depth + 1;
        break;
    }
}

void hole_open(struct Actor *obj)
{
    obj->target = NULL;
    obj->work.hole.back = NULL;
    PLAY_SET_ONCE(obj, 0, 0x40C0);
    obj->vx = RANDOM(0) + 0x14;
    obj->vy = 0;
    obj->drawGroup = 0x7F;
    obj->state = hole_ready;
}

/* Takes the first hero on the ground who is close enough; else it goes on to one of the spots the last one
 * leads to, 20 times. */
void hole_wander(struct Actor *obj)
{
    s32 i;
    struct Sprite *link;
    u32 frame;

    if (obj->target != NULL)
        return;
    path_step(obj);
    for (i = 0; i < 2; i++)
    {
        s32 dx16;
        s32 dy8;
        struct Actor *heroBody = &gWorld->slots[SLOT_MARIO + i]->body;

        if (heroBody->mode.bits.side != SIDE_HERO)
            continue;
        if (heroBody->baseZ < 0)
            continue;
        dx16 = (obj->baseX - heroBody->baseX) / 0x10;
        dy8 = (obj->baseY - heroBody->baseY) / 8;
        if ((dx16 * dx16 + dy8 * dy8) > 0x6400 || heroBody->baseZ != 0)
            continue;
        if (heroBody->state == NULL || heroBody->dh > 0)
            heroBody->dh = 0;
        link = sprite_create(0x40C1, 0, 2, 1);
        sprite_show(link);
        frame = obj->sprite->frame + 1;
        if (frame == obj->sprite->frameCount)
            frame = 0;
        sprite_set_anim(link, 0, frame, NULL, 0);
        obj->work.hole.back = link;
        link->oam.bits.objMode = 1;
        link->x = obj->sprite->x;
        link->y = obj->sprite->y;
        link->depth = heroBody->sprite->depth - 1;
        REG_BUF_BLDALPHA = BLDALPHA_BLEND(0, 16);
        obj->target = heroBody;
        heroBody->target = obj;
        heroBody->motionSpeed = obj->motionSpeed;
        if (ACTOR_ACTIVE(heroBody))
            heroBody->state = hero_fall_into_hole;
        break;
    }
    if (obj->flags.motion.done)
    {
        if (obj->vx != 0)
        {
            const u8 *spot = obj->link.holeSpot;
            s32 i;
            u32 count;

            for (i = HOLE_NEXT, count = 1; spot[i] != 0xFF; i++, count++)
            {
                if (RANDOM(count) == 0)
                    obj->link.holeSpot = gHoleSpots[obj->vz][spot[i]];
            }
            obj->vx--;
            obj->vy = 0;
            if (ACTOR_ACTIVE(obj))
                obj->state = hole_next_spot;
        }
        else
        {
            PLAY_SET_ONCE(obj, 2, 0x40C0);
            obj->state = hole_close;
        }
    }
}

void hero_fall_into_hole(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *partner = obj->target;

    obj->posZ += obj->dh;
    obj->dh -= 0x33;
    if (obj->sprite->y >= partner->sprite->y + 0x20)
    {
        sprite_hide(obj->sprite);
        if (gWorld->brosFlags.bits.carrying)
        {
            struct Actor *otherHero = luigi;

            if (obj != mario)
                otherHero = mario;
            sprite_hide(otherHero->sprite);
        }
        hidden_sprite_release(partner->work.hole.back);
        partner->work.hole.back = NULL;
        obj->target = &partner->part->body;
        partner->target = NULL;
        obj->state = hero_drop_from_hole;
    }
}

void hero_drop_from_hole(struct Actor *obj)
{
    struct World *world = gWorld;

    if (obj->target->child == NULL)
    {
        REG_BUF_BLDALPHA = BLDALPHA_BLEND(8, 8);
        sprite_set_action(obj, 0, gHeroPoseSprites[world->brosFlags.bits.carrying][0][0] + ~obj->part->id, 0);
        obj->sprite->flags.bits.hold = 1;
        obj->baseZ = obj->posZ = (battle_map_camera_y(gWorld->battleMap) << 8) + obj->part->homeY;
        if (obj->part->hp != 0)
        {
            path_set_end(obj, obj->baseX / 0x100, obj->baseY / 0x100, 0, -1);
            path_set_accel(obj, 0, 0x66);
        }
        obj->state = hero_land_from_hole;
    }
}

void hero_land_from_hole(struct Actor *obj)
{
    struct Actor *partner = obj->target;

    path_accel_step(obj);
    if (obj->flags.motion.done)
    {
        enemy_attack_hit(partner, obj, 0xFF);
        obj->state = hero_out_of_hole;
    }
}

void hole_close(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
        actor_release(obj);
}

void hole_next_spot(struct Actor *obj)
{
    struct World *world = gWorld;
    const u8 *spot = obj->link.holeSpot;

    if (obj->part->hp != 0)
    {
        u8 offX = spot[HOLE_X];
        u8 offY = spot[HOLE_Y];

        path_set_end(obj, battle_map_camera_x(world->battleMap) + offX,
                     battle_map_camera_y(battle_map()) + offY, 0, -1);
        path_set_speed(obj, 0);
    }
    path_set_speed(obj, spot[HOLE_SPEED] << 2);
    obj->state = hole_wander;
}

void hole_ready(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_SET_LOOP(obj, 1, 0x40C0);
        play_sound(0x8C, -1);
        REG_BUF_WINOUT = 0xC0FF;
        obj->state = hole_next_spot;
    }
}

void cackletta_holes_laugh(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_SET_LOOP(obj, 0, 0x40BE);
        obj->u.timing = RANDOM(0x28) + 0x1E;
        obj->work.holes.effectTimer = RANDOM(0xA) + 0x32;
        obj->state = cackletta_holes_watch;
    }
}

u32 cackletta_holes(struct Actor *obj)
{
    obj->savedState = NULL;
    obj->state = cackletta_holes_start;
    obj->motionSpeed = 0x100;
    return 1;
}

void hero_out_of_hole(struct Actor *obj)
{
    obj->state = NULL;
}

void cackletta_holes_start(struct Actor *obj)
{
    PLAY_SET_ONCE(obj, 2, 0x40BE);
    obj->state = cackletta_holes_charge;
}

void cackletta_holes_charge(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(obj, 3, 0x40BE);
        obj->state = cackletta_holes_throw;
    }
}

void cackletta_holes_throw(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(obj, 4, 0x40BE);
        effect_spawn_at(0x11B8, POS_PX(obj), obj);
        obj->state = cackletta_holes_create;
    }
}

void cackletta_thunder_start(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *partner = obj->target;

    if (obj->work.thunder.windUp != 0)
    {
        if (partner == mario)
        {
            PLAY_SET_ONCE(obj, 2, 0x40BF);
        }
        else
        {
            PLAY_SET_ONCE(obj, 5, 0x40BF);
        }
    }
    effect_spawn_at(0x11E6, POS_PX(obj), obj);
    obj->state = cackletta_thunder_point;
}

void cackletta_thunder_lower(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *partner = obj->target;

    if (obj->sprite->flags.bits.animDone)
    {
        if (partner == mario)
        {
            PLAY_SET_ONCE(obj, 4, 0x40BF);
        }
        else
        {
            PLAY_SET_ONCE(obj, 7, 0x40BF);
        }
        START_WAIT(obj, 1);
        obj->state = cackletta_thunder_flash;
    }
}

void cackletta_thunder_flash(struct Actor *obj)
{
    path_advance_flagged(obj);
    if (obj->flags.motion.done)
    {
        effect_spawn_at(0x11F0, POS_PX(obj), obj);
        if (obj->part->hp != 0)
        {
            obj->motionStart = UDIV(PROGRESS_FULL, 40);
            obj->progress = 0;
            obj->flags.motion.done = 0;
        }
        obj->state = cackletta_thunder_strike;
    }
}

void cackletta_thunder_other_hero(struct Actor *obj)
{
    u8 unused[4];
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = obj->target;

    path_advance_flagged(obj);
    if (obj->sprite->anim != 0 && obj->sprite->flags.bits.animDone)
        sprite_set_action(obj, 0, 0, 0);
    if (obj->flags.motion.done)
    {
        if (target == mario && luigi->mode.bits.side == SIDE_HERO)
            target = luigi;
        else if (target == luigi && mario->mode.bits.side == SIDE_HERO)
            target = mario;
        else
            target = NULL;
        if (target != NULL)
        {
            struct Actor *child;

            obj->target = target;
            child = actor_spawn_child(obj, 0x40C2, target);
            child->state = thunder_second_start;
            thunder_second_start(child);
        }
        obj->state = cackletta_thunder_end;
    }
}

void thunder_second_start(struct Actor *obj)
{
    obj->posY += 0x100;
    obj->posZ = 0x2600;
    if (obj->part->hp != 0)
    {
        obj->motionStart = UDIV(PROGRESS_FULL, 24);
        obj->progress = 0;
        obj->flags.motion.done = 0;
    }
    obj->state = thunder_second_appear;
}

void cackletta_thunder_end(struct Actor *obj)
{
    if (obj->sprite->anim != 0)
    {
        if (!obj->sprite->flags.bits.animDone)
            return;
        sprite_set_action(obj, 0, 0, 0);
    }
    if (obj->child == NULL)
        obj->state = NULL;
}

void cackletta_thunder_strike(struct Actor *obj)
{
    struct Actor *partner = obj->target;

    path_advance_flagged(obj);
    if (obj->flags.motion.done)
    {
        struct Actor *child = actor_spawn_child(obj, 0x40C2, partner);

        child->state = thunder_first_appear;
        child->state(child);
        START_WAIT(obj, 1);
        obj->state = cackletta_thunder_other_hero;
    }
}

void cackletta_thunder_point(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *partner = obj->target;

    if (obj->work.thunder.windUp == 0 || obj->sprite->flags.bits.animDone)
    {
        play_sound(0x65, -1);
        if (partner == mario)
        {
            PLAY_SET_ONCE(obj, 3, 0x40BF);
            obj->state = cackletta_thunder_lower;
        }
        else
        {
            PLAY_SET_ONCE(obj, 6, 0x40BF);
            obj->state = cackletta_thunder_lower;
        }
    }
}

/* the art (sprite set) of the strike cackletta_thunder_both_strike drops on each hero */
#define ART_HERO_STRIKE 0x40C2

/* The argument: whether she raises her arm first. */
u32 cackletta_thunder(struct Actor *obj)
{
    obj->savedState = NULL;
    obj->state = cackletta_thunder_start;
    obj->motionSpeed = 0x100;
    return 1;
}

void thunder_second_appear(struct Actor *obj)
{
    path_advance_flagged(obj);
    if (obj->flags.motion.done)
    {
        PLAY_SET_ONCE(obj, 1, 0x40C2);
        play_sound(0x15D, -1);
        obj->state = thunder_second_strike;
    }
}

void thunder_first_appear(struct Actor *obj)
{
    obj->posY += 0x100;
    obj->posZ = 0x2600;
    PLAY_SET_ONCE(obj, 1, 0x40C2);
    play_sound(0x15D, -1);
    obj->state = thunder_first_strike;
}

void thunder_second_strike(struct Actor *obj)
{
    struct Actor *partner = obj->target;

    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(obj, 2, 0x40C2);
        effect_spawn_at(0x1202, partner->posX / 0x100, partner->posY / 0x100, 0, partner);
        obj->state = thunder_second_burn;
    }
}

void thunder_first_strike(struct Actor *obj)
{
    struct Actor *partner = obj->target;

    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(obj, 2, ART_HERO_STRIKE);
        effect_spawn_at(0x1202, partner->posX / 0x100, partner->posY / 0x100, 0, partner);
        obj->state = thunder_first_burn;
    }
}

void thunder_second_burn(struct Actor *obj)
{
    struct Actor *partner = obj->target;

    if (partner->baseZ == 0 && (partner->mode.bits.side == SIDE_HERO && partner->mode.bits.hold == 0))
    {
        enemy_attack_hit(obj, partner, 0xFF);
    }
    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(obj, 3, ART_HERO_STRIKE);
        obj->state = thunder_second_vanish;
    }
}

void thunder_first_burn(struct Actor *obj)
{
    struct Actor *partner = obj->target;

    if (partner->baseZ == 0 && (partner->mode.bits.side == SIDE_HERO && partner->mode.bits.hold == 0))
    {
        enemy_attack_hit(obj, partner, 0xFF);
    }
    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(obj, 3, 0x40C2);
        obj->state = thunder_first_vanish;
    }
}

void thunder_second_vanish(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        actor_release(obj);
    }
}

void thunder_first_vanish(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        actor_release(obj);
    }
}

void cackletta_thunder_both_lower(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(obj, 0xA, 0x40BF);
        START_WAIT(obj, 1);
        obj->state = cackletta_thunder_both_strike;
    }
}

void cackletta_thunder_both_strike(struct Actor *obj)
{
    struct ActorPart *marioPart = gWorld->slots[SLOT_MARIO];
    struct Actor *bodyA = &marioPart->body;
    struct ActorPart *luigiPart = gWorld->slots[SLOT_LUIGI];
    struct Actor *bodyB = &luigiPart->body;
    struct Actor *strike;

    path_advance_flagged(obj);
    if (obj->flags.motion.done)
    {
        effect_spawn_at(0x11F0, POS_PX(obj), obj);
        if (marioPart->body.mode.bits.side == SIDE_HERO)
        {
            obj->target = bodyA;
            strike = actor_spawn_child(obj, ART_HERO_STRIKE, bodyA);
            strike->state = thunder_both_start;
            strike->state(strike);
        }
        if (luigiPart->body.mode.bits.side == SIDE_HERO)
        {
            obj->target = bodyB;
            strike = actor_spawn_child(obj, ART_HERO_STRIKE, bodyB);
            strike->state = thunder_both_start;
            strike->state(strike);
        }
        obj->state = cackletta_thunder_both_end;
    }
}

void thunder_both_strike(struct Actor *obj)
{
    struct Actor *partner = obj->target;

    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(obj, 2, ART_HERO_STRIKE);
        effect_spawn_at(0x1202, partner->posX / 0x100, partner->posY / 0x100, 0, partner);
        if (partner->baseZ == 0 && (partner->mode.bits.side == SIDE_HERO && partner->mode.bits.hold == 0))
        {
            enemy_attack_hit(obj, partner, 0xFF);
        }
        obj->state = thunder_both_burn;
    }
}

void thunder_both_burn(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(obj, 3, ART_HERO_STRIKE);
        obj->state = thunder_both_vanish;
    }
}

void thunder_both_start(struct Actor *obj)
{
    obj->posY += 0x100;
    obj->posZ = 0x2600;
    if (obj->part->hp != 0)
    {
        obj->motionStart = UDIV(0x4000, 0x28);
        obj->progress = 0;
        obj->flags.motion.done = 0;
    }
    obj->state = thunder_both_appear;
}

void cackletta_thunder_both_end(struct Actor *obj)
{
    if (obj->sprite->anim != 0)
    {
        if (!obj->sprite->flags.bits.animDone)
        {
            return;
        }
        PLAY_SET_LOOP(obj, 0, 0x40BF);
    }
    if (obj->child == NULL)
    {
        obj->state = NULL;
    }
}

/* The argument: whether she raises her arms first. */
u32 cackletta_thunder_both(struct Actor *obj)
{
    obj->savedState = NULL;
    obj->state = cackletta_thunder_both_start;
    obj->motionSpeed = 0x100;
    return 1;
}

void thunder_both_vanish(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        actor_release(obj);
    }
}

void thunder_both_appear(struct Actor *obj)
{
    path_advance_flagged(obj);
    if (obj->flags.motion.done)
    {
        PLAY_SET_ONCE(obj, 1, 0x40C2);
        play_sound(0x15D, -1);
        obj->state = thunder_both_strike;
    }
}

void cackletta_thunder_both_start(struct Actor *obj)
{
    if (obj->work.thunder.windUp != 0)
    {
        PLAY_SET_ONCE(obj, 8, 0x40BF);
    }
    effect_spawn_at(0x11E6, POS_PX(obj), obj);
    obj->state = cackletta_thunder_both_point;
}

void cackletta_thunder_both_point(struct Actor *obj)
{
    if (obj->work.thunder.windUp == 0 || obj->sprite->flags.bits.animDone)
    {
        play_sound(0x65, -1);
        PLAY_SET_ONCE(obj, 9, 0x40BF);
        obj->state = cackletta_thunder_both_lower;
    }
}

/* vx counts for the bats that fly at Mario, vy for those at Luigi: bats left << 8 | frames to the next. vz is
 * the time to the next bat that flies between them. */
void cackletta_bats_prepare(struct Actor *obj)
{
    s32 period;
    s32 phase;
    s32 half;
    s32 phaseB;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_hide(obj->sprite);
        if (obj->part->hp != 0)
        {
            obj->motionStart = UDIV(0x4000, 0x20);
            obj->progress = 0;
            obj->flags.motion.done = 0;
        }
        period = RANDOM(20) + 70;
        phase = RANDOM(period);
        obj->vx = ((RANDOM(1) + 3) << 8) | (period - phase);
        half = period / 2;
        phaseB = phase - half;
        if (phase < half)
        {
            phaseB = phase + half;
        }
        phase = phaseB;
        obj->vy = ((RANDOM(1) + 3) << 8) | (period - phase);
        obj->vz = RANDOM(15) + 35;
        obj->state = cackletta_bats_send;
    }
}

void cackletta_bats_send(struct Actor *obj)
{
    struct Actor *mario = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *luigi = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *shot;
    s32 delay;

    path_advance_flagged(obj);
    if (obj->flags.motion.done)
    {
        if ((u8)obj->vx != 0)
        {
            obj->vx--;
        }
        else if (obj->vx & 0xFF00)
        {
            obj->vx -= 0x100;
            delay = RANDOM(20) + 70;
            obj->vx = delay + obj->vx;
            delay = RANDOM(15) + 35;
            obj->vz = delay + obj->vz;
            obj->target = mario;
            shot = actor_spawn_child(obj, 0x40C4, NULL);
            shot->state = bat_mario_start;
            shot->state(shot);
        }
        if ((u8)obj->vy != 0)
        {
            obj->vy--;
        }
        else if (obj->vy & 0xFF00)
        {
            obj->vy -= 0x100;
            delay = RANDOM(20) + 70;
            obj->vy = delay + obj->vy;
            delay = RANDOM(15) + 35;
            obj->vz = delay + obj->vz;
            obj->target = luigi;
            shot = actor_spawn_child(obj, 0x40C4, NULL);
            shot->state = bat_luigi_start;
            shot->state(shot);
        }
        if (obj->vz != 0)
        {
            obj->vz -= 1;
        }
        else if (obj->vx != 0 && obj->vy != 0)
        {
            delay = RANDOM(15) + 35;
            obj->vz = delay + obj->vz;
            obj->target = NULL;
            shot = actor_spawn_child(obj, 0x40C4, NULL);
            shot->state = bat_middle_start;
            shot->state(shot);
        }
        if ((obj->vx | obj->vy | obj->vz) == 0)
        {
            obj->state = cackletta_bats_end;
        }
    }
}

void bat_mario_start(struct Actor *obj)
{
    obj->posX = battle_map_camera_x(gWorld->battleMap) * 0x100 + 0x10000;
    obj->baseX = obj->posX;
    obj->posZ = 0x7800;
    obj->baseZ = 0x7800;
    obj->showFlags.bits.shadow = 1;
    BAT_FLY_TO(obj, gWorld->battleMap, 0xE0, 0x5C, 0x3C, 0x140);
    play_sound(0x88, -1);
    play_sound(SE_ENEMY_FLAP, -1);
    obj->state = bat_mario_hover;
}

static inline void *world_focus(struct World *world)
{
    return world->battleMap;
}

/* Down at the hero it is meant for; without one it only passes. */
#define BAT_DIVE(obj, toX, toY, nextState)                             \
    {                                                                  \
        struct World **world = &gWorld;                                \
        struct Actor *partner = obj->target;                           \
                                                                       \
        path_step(obj);                                                \
        if (obj->flags.motion.done)                                    \
        {                                                              \
            if (partner != NULL)                                       \
            {                                                          \
                contact_list_add(obj, NULL);                           \
            }                                                          \
            BAT_FLY_TO(obj, world_focus(*world), toX, toY, 10, 0x2c0); \
            obj->state = nextState;                                    \
        }                                                              \
    }

void bat_mario_dive(struct Actor *obj)
{
    BAT_DIVE(obj, 0x36, 0x5C, bat_mario_leave);
}

void bat_luigi_start(struct Actor *obj)
{
    obj->posX = battle_map_camera_x(gWorld->battleMap) * 0x100 + 0x10000;
    obj->baseX = obj->posX;
    obj->posZ = 0x7800;
    obj->baseZ = 0x7800;
    BAT_FLY_TO(obj, gWorld->battleMap, 0xD2, 0x7C, 0x3C, 0x140);
    play_sound(0x88, -1);
    play_sound(SE_ENEMY_FLAP, -1);
    obj->state = bat_luigi_hover;
}

void bat_luigi_dive(struct Actor *obj)
{
    BAT_DIVE(obj, 0x28, 0x7C, bat_luigi_leave);
}

void bat_middle_start(struct Actor *obj)
{
    obj->posX = battle_map_camera_x(gWorld->battleMap) * 0x100 + 0x10000;
    obj->baseX = obj->posX;
    obj->posZ = 0x7800;
    obj->baseZ = 0x7800;
    BAT_FLY_TO(obj, gWorld->battleMap, 0xD9, 0x6C, 0x3C, 0xC0);
    play_sound(0x88, -1);
    play_sound(SE_ENEMY_FLAP, -1);
    obj->state = bat_middle_hover;
}

void bat_middle_hover(struct Actor *obj)
{
    BAT_FLY_ON(obj, 0xb1, 0x6c, 0x18, 0x100, bat_middle_near);
}

void bat_luigi_leave(struct Actor *obj)
{
    path_coarse_step(obj);
    if (obj->sprite->x + obj->boxMaxX <= 0)
    {
        actor_release(obj);
    }
}

void bat_luigi_hover(struct Actor *obj)
{
    BAT_FLY_ON(obj, 0xaa, 0x7c, 0x18, 0x180, bat_luigi_near);
}

void bat_mario_leave(struct Actor *obj)
{
    path_coarse_step(obj);
    if (obj->sprite->x + obj->boxMaxX <= 0)
    {
        actor_release(obj);
    }
}

void bat_mario_hover(struct Actor *obj)
{
    BAT_FLY_ON(obj, 0xb8, 0x5c, 0x18, 0x180, bat_mario_near);
}

/* She does not come back. */
void cackletta_bats_end(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        part_release(obj->part);
        part_leave_ring(obj->part);
    }
}

u32 cackletta_bats(struct Actor *obj)
{
    obj->savedState = NULL;
    obj->state = cackletta_bats_start;
    obj->motionSpeed = 0x100;
    return 1;
}

void bat_middle_near(struct Actor *obj)
{
    BAT_FLY_ON(obj, 0x89, 0x6c, 10, 0x140, bat_middle_dive);
}

void bat_luigi_near(struct Actor *obj)
{
    BAT_FLY_ON(obj, 0x82, 0x7c, 10, 0x200, bat_luigi_dive);
}

void bat_mario_near(struct Actor *obj)
{
    BAT_FLY_ON(obj, 0x90, 0x5c, 10, 0x200, bat_mario_dive);
}

void cackletta_bats_start(struct Actor *obj)
{
    PLAY_SET_ONCE(obj, 0xB, 0x40BF);
    obj->state = cackletta_bats_dissolve;
}

void bat_middle_dive(struct Actor *obj)
{
    BAT_FLY_ON(obj, 0x2F, 0x6C, 10, 0x14C, bat_middle_leave);
}

void cackletta_bats_dissolve(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(obj, 0xC, 0x40BF);
        play_sound(0xD5, -1);
        effect_spawn_at(0x1B78, POS_PX(obj), obj);
        obj->state = cackletta_bats_prepare;
    }
}

void bat_middle_leave(struct Actor *obj)
{
    path_coarse_step(obj);
    if (obj->sprite->x + obj->boxMaxX <= 0)
    {
        actor_release(obj);
    }
}
