/* Attacks of Cackletta in her first battle: lightning on one hero after the other or on both, bats that fly in
 * rows, and dark holes that wander about until a hero falls in. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/actor_part.h"
#include "struct/world.h"
#include "struct/actor.h"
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
#define START_WAIT(body, frames)                        \
    if ((body)->part->hp != 0)                          \
    {                                                   \
        (body)->motionStart = PROGRESS_FULL / (frames); \
        (body)->progress = 0;                           \
        (body)->flags.motion.done = 0;                  \
    }

/* Sends a bat to a place on the screen. */
#define BAT_FLY_TO(body, map, x, y, z, speed)                                                      \
    if ((body)->part->hp != 0)                                                                     \
    {                                                                                              \
        path_set_end(body, battle_map_camera_x(map) + (x), battle_map_camera_y(map) + (y), z, -1); \
        path_set_speed(body, speed);                                                               \
    }

/* The state of a bat that is on its way: once there it flies on, and that is the state `next`. */
#define BAT_FLY_ON(body, x, y, z, speed, next)                     \
    {                                                              \
        struct World **world = &gWorld;                            \
                                                                   \
        path_step(body);                                           \
        if ((body)->flags.motion.done)                             \
        {                                                          \
            BAT_FLY_TO(body, world_focus(*world), x, y, z, speed); \
            (body)->state = next;                                  \
        }                                                          \
    }

/* One of the spots a hole flies to, and those it can go to from there. */
struct HoleSpot
{
    u8 speed; /* 1/64 pixel per frame */
    u8 x; /* on the screen */
    u8 y;
    u8 next[1]; /* indices, ended by 0xFF */
};

extern const struct HoleSpot *gHoleSpots[2][18];

void cackletta_holes_create(struct Actor *body)
{
    struct Actor *child;

    if (body->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(body, 5, 0x40BE);

        child = actor_spawn_child(body, 0x40C0, NULL);
        child->flags.bits.noShadow = 1;
        child->flags.bits.ownDepth = 1;
        child->state = hole_open;
        hole_open(child);
        child->link.holeSpot = gHoleSpots[0][0];
        child->vz = 0;

        child = actor_spawn_child(body, 0x40C0, NULL);
        child->flags.bits.noShadow = 1;
        child->flags.bits.ownDepth = 1;
        child->state = hole_open;
        hole_open(child);
        child->link.holeSpot = gHoleSpots[1][0];
        child->vz = 1;

        play_sound(0x15D, -1);
        effect_spawn_at(0x2C7D, POS_PX(body), body);
        body->state = cackletta_holes_laugh;
    }
}

/* A hole with a hero in it is drawn in two halves, one behind and one in front of them; the other hole keeps
 * out of the way. */
void cackletta_holes_watch(struct Actor *body)
{
    struct Actor *child;
    struct Actor *grand;
    struct Sprite *attached;
    s32 soundTimer;
    s32 placed;

    if (body->child == NULL)
    {
        body->state = NULL;
        return;
    }
    soundTimer = body->u.timing - 1;
    body->u.timing = soundTimer;
    if ((soundTimer << 16) < 0)
    {
        play_sound(0x15D, -1);
        body->u.timing = RANDOM(40) + 30;
    }
    if (--body->work.holes.effectTimer < 0)
    {
        effect_spawn_at(0x2C7D, POS_PX(body), body);
        body->work.holes.effectTimer = RANDOM(10) + 50;
    }
    /* bit 0: the child was placed by its attached sprite, bit 1: the grandchild */
    placed = 0;
    child = body->child;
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
    grand = body->child->child;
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
        body->child->sprite->depth = SPRITE_ORDER_DEFAULT;
        if (body->child->child != NULL)
            body->child->child->sprite->depth = SPRITE_ORDER_DEFAULT;
        break;
    case 1:
        if (body->child->child != NULL)
        {
            if (body->child->posY < body->child->child->posY)
                body->child->child->sprite->depth = body->child->sprite->depth - 3;
            else
                body->child->child->sprite->depth = body->child->sprite->depth + 1;
        }
        break;
    case 2:
        if (body->child->child->posY < body->child->posY)
            body->child->sprite->depth = body->child->child->sprite->depth - 3;
        else
            body->child->sprite->depth = body->child->child->sprite->depth + 1;
        break;
    }
}

void hole_open(struct Actor *body)
{
    body->target = NULL;
    body->work.hole.back = NULL;
    PLAY_SET_ONCE(body, 0, 0x40C0);
    body->vx = RANDOM(0) + 0x14;
    body->vy = 0;
    body->drawGroup = 0x7F;
    body->state = hole_ready;
}

/* Takes the first hero on the ground who is close enough; else it goes on to one of the spots the last one
 * leads to, 20 times. */
void hole_wander(struct Actor *body)
{
    s32 i;
    struct Actor *heroBody;
    struct Sprite *link;
    u32 frame;

    if (body->target != NULL)
        return;
    path_step(body);
    for (i = 0; i < 2; i++)
    {
        s32 dx16;
        s32 dy8;

        heroBody = &gWorld->slots[SLOT_MARIO + i]->body;
        if (heroBody->mode.bits.side != SIDE_HERO)
            continue;
        if (heroBody->baseZ < 0)
            continue;
        dx16 = (body->baseX - heroBody->baseX) / 0x10;
        dy8 = (body->baseY - heroBody->baseY) / 8;
        if ((dx16 * dx16 + dy8 * dy8) > 0x6400 || heroBody->baseZ != 0)
            continue;
        if (heroBody->state == NULL || heroBody->dh > 0)
            heroBody->dh = 0;
        link = sprite_create(0x40C1, 0, 2, 1);
        sprite_show(link);
        frame = body->sprite->frame + 1;
        if (frame == body->sprite->frameCount)
            frame = 0;
        sprite_set_anim(link, 0, frame, NULL, 0);
        body->work.hole.back = link;
        link->oam.bits.objMode = 1;
        link->x = body->sprite->x;
        link->y = body->sprite->y;
        link->depth = heroBody->sprite->depth - 1;
        REG_BUF_BLDALPHA = BLDALPHA_BLEND(0, 16);
        body->target = heroBody;
        heroBody->target = body;
        heroBody->motionSpeed = body->motionSpeed;
        if (ACTOR_ACTIVE(heroBody))
            heroBody->state = hero_fall_into_hole;
        break;
    }
    if (body->flags.motion.done)
    {
        if (body->vx != 0)
        {
            u8 *poseList = (u8 *)body->link.heroNode;
            u32 count = 1;

            if (poseList[3] != 0xFF)
            {
                u32 poseTable = (u32)gHoleSpots;
                u8 *entry = poseList + 3;

                do
                {
                    if (RANDOM(count) == 0)
                    {
                        u32 poseOff = (*entry << 2) + body->vz * 0x48;
                        body->link.heroNode = (struct Sprite *)*(u32 *)(poseOff + poseTable);
                    }
                    entry++;
                    count++;
                } while (*entry != 0xFF);
            }
            body->vx--;
            body->vy = 0;
            if (ACTOR_ACTIVE(body))
                body->state = hole_next_spot;
        }
        else
        {
            PLAY_SET_ONCE(body, 2, 0x40C0);
            body->state = hole_close;
        }
    }
}

void hero_fall_into_hole(struct Actor *body)
{
    struct Actor *heroA = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *heroB = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *partner = body->target;

    body->posZ += body->dh;
    body->dh -= 0x33;
    if (body->sprite->y >= partner->sprite->y + 0x20)
    {
        sprite_hide(body->sprite);
        if (gWorld->brosFlags.bits.carrying)
        {
            struct Actor *otherHero = heroB;

            if (body != heroA)
                otherHero = heroA;
            sprite_hide(otherHero->sprite);
        }
        hidden_sprite_release(partner->work.hole.back);
        partner->work.hole.back = NULL;
        body->target = &partner->part->body;
        partner->target = NULL;
        body->state = hero_drop_from_hole;
    }
}

void hero_drop_from_hole(struct Actor *body)
{
    struct World *world = gWorld;

    if (body->target->child == NULL)
    {
        REG_BUF_BLDALPHA = BLDALPHA_BLEND(8, 8);
        sprite_set_action(body, 0, gHeroPoseSprites[world->brosFlags.bits.carrying][0][0] + ~body->part->id,
                          0);
        body->sprite->flags.bits.hold = 1;
        body->baseZ = body->posZ = (battle_map_camera_y(gWorld->battleMap) << 8) + body->part->homeY;
        if (body->part->hp != 0)
        {
            path_set_end(body, body->baseX / 0x100, body->baseY / 0x100, 0, -1);
            path_set_accel(body, 0, 0x66);
        }
        body->state = hero_land_from_hole;
    }
}

void hero_land_from_hole(struct Actor *body)
{
    struct Actor *partner = body->target;

    path_accel_step(body);
    if (body->flags.motion.done)
    {
        enemy_attack_hit(partner, body, 0xFF);
        body->state = hero_out_of_hole;
    }
}

void hole_close(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
        actor_release(body);
}

void hole_next_spot(struct Actor *body)
{
    struct World *world = gWorld;
    const struct HoleSpot *spot = body->link.holeSpot;

    if (body->part->hp != 0)
    {
        u8 offX = spot->x;
        u8 offY = spot->y;

        path_set_end(body, battle_map_camera_x(world->battleMap) + offX,
                     battle_map_camera_y(battle_map()) + offY, 0, -1);
        path_set_speed(body, 0);
    }
    path_set_speed(body, spot->speed << 2);
    body->state = hole_wander;
}

void hole_ready(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        PLAY_SET_LOOP(body, 1, 0x40C0);
        play_sound(0x8C, -1);
        REG_BUF_WINOUT = 0xC0FF;
        body->state = hole_next_spot;
    }
}

void cackletta_holes_laugh(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        PLAY_SET_LOOP(body, 0, 0x40BE);
        body->u.timing = RANDOM(0x28) + 0x1E;
        body->work.holes.effectTimer = RANDOM(0xA) + 0x32;
        body->state = cackletta_holes_watch;
    }
}

u32 cackletta_holes(struct Actor *body)
{
    body->savedState = NULL;
    body->state = cackletta_holes_start;
    body->motionSpeed = 0x100;
    return 1;
}

void hero_out_of_hole(struct Actor *body)
{
    body->state = NULL;
}

void cackletta_holes_start(struct Actor *body)
{
    PLAY_SET_ONCE(body, 2, 0x40BE);
    body->state = cackletta_holes_charge;
}

void cackletta_holes_charge(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(body, 3, 0x40BE);
        body->state = cackletta_holes_throw;
    }
}

void cackletta_holes_throw(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(body, 4, 0x40BE);
        effect_spawn_at(0x11B8, POS_PX(body), body);
        body->state = cackletta_holes_create;
    }
}

void cackletta_thunder_start(struct Actor *body)
{
    struct Actor *heroA = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *partner = body->target;

    if (body->work.thunder.windUp != 0)
    {
        if (partner == heroA)
        {
            PLAY_SET_ONCE(body, 2, 0x40BF);
        }
        else
        {
            PLAY_SET_ONCE(body, 5, 0x40BF);
        }
    }
    effect_spawn_at(0x11E6, POS_PX(body), body);
    body->state = cackletta_thunder_point;
}

void cackletta_thunder_lower(struct Actor *body)
{
    struct Actor *heroA = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *partner = body->target;

    if (body->sprite->flags.bits.animDone)
    {
        if (partner == heroA)
        {
            PLAY_SET_ONCE(body, 4, 0x40BF);
        }
        else
        {
            PLAY_SET_ONCE(body, 7, 0x40BF);
        }
        START_WAIT(body, 1);
        body->state = cackletta_thunder_flash;
    }
}

void cackletta_thunder_flash(struct Actor *body)
{
    path_advance_flagged(body);
    if (body->flags.motion.done)
    {
        effect_spawn_at(0x11F0, POS_PX(body), body);
        if (body->part->hp != 0)
        {
            body->motionStart = UDIV(PROGRESS_FULL, 40);
            body->progress = 0;
            body->flags.motion.done = 0;
        }
        body->state = cackletta_thunder_strike;
    }
}

void cackletta_thunder_other_hero(struct Actor *body)
{
    u8 unused[4];
    struct Actor *heroA = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *heroB = &gWorld->slots[SLOT_LUIGI]->body;
    struct Actor *target = body->target;

    path_advance_flagged(body);
    if (body->sprite->anim != 0 && body->sprite->flags.bits.animDone)
        sprite_set_action(body, 0, 0, 0);
    if (body->flags.motion.done)
    {
        if (target == heroA && heroB->mode.bits.side == SIDE_HERO)
            target = heroB;
        else if (target == heroB && heroA->mode.bits.side == SIDE_HERO)
            target = heroA;
        else
            target = NULL;
        if (target != NULL)
        {
            struct Actor *child;

            body->target = target;
            child = actor_spawn_child(body, 0x40C2, target);
            child->state = thunder_second_start;
            thunder_second_start(child);
        }
        body->state = cackletta_thunder_end;
    }
}

void thunder_second_start(struct Actor *body)
{
    body->posY += 0x100;
    body->posZ = 0x2600;
    if (body->part->hp != 0)
    {
        body->motionStart = UDIV(PROGRESS_FULL, 24);
        body->progress = 0;
        body->flags.motion.done = 0;
    }
    body->state = thunder_second_appear;
}

void cackletta_thunder_end(struct Actor *body)
{
    if (body->sprite->anim != 0)
    {
        if (!body->sprite->flags.bits.animDone)
            return;
        sprite_set_action(body, 0, 0, 0);
    }
    if (body->child == NULL)
        body->state = NULL;
}

void cackletta_thunder_strike(struct Actor *body)
{
    struct Actor *partner = body->target;
    struct Actor *child;

    path_advance_flagged(body);
    if (body->flags.motion.done)
    {
        child = actor_spawn_child(body, 0x40C2, partner);
        child->state = thunder_first_appear;
        child->state(child);
        START_WAIT(body, 1);
        body->state = cackletta_thunder_other_hero;
    }
}

void cackletta_thunder_point(struct Actor *body)
{
    struct Actor *hero_a = &gWorld->slots[SLOT_MARIO]->body;
    struct Actor *partner = body->target;

    if (body->work.thunder.windUp == 0 || body->sprite->flags.bits.animDone)
    {
        play_sound(0x65, -1);
        if (partner == hero_a)
        {
            PLAY_SET_ONCE(body, 3, 0x40BF);
            body->state = cackletta_thunder_lower;
        }
        else
        {
            PLAY_SET_ONCE(body, 6, 0x40BF);
            body->state = cackletta_thunder_lower;
        }
    }
}

/* the art (sprite set) of the strike cackletta_thunder_both_strike drops on each hero */
#define ART_HERO_STRIKE 0x40C2

/* The argument: whether she raises her arm first. */
u32 cackletta_thunder(struct Actor *body)
{
    body->savedState = NULL;
    body->state = cackletta_thunder_start;
    body->motionSpeed = 0x100;
    return 1;
}

void thunder_second_appear(struct Actor *body)
{
    path_advance_flagged(body);
    if (body->flags.motion.done)
    {
        PLAY_SET_ONCE(body, 1, 0x40C2);
        play_sound(0x15D, -1);
        body->state = thunder_second_strike;
    }
}

void thunder_first_appear(struct Actor *body)
{
    body->posY += 0x100;
    body->posZ = 0x2600;
    PLAY_SET_ONCE(body, 1, 0x40C2);
    play_sound(0x15D, -1);
    body->state = thunder_first_strike;
}

void thunder_second_strike(struct Actor *body)
{
    struct Actor *partner = body->target;

    if (body->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(body, 2, 0x40C2);
        effect_spawn_at(0x1202, partner->posX / 0x100, partner->posY / 0x100, 0, partner);
        body->state = thunder_second_burn;
    }
}

void thunder_first_strike(struct Actor *body)
{
    struct Actor *partner = body->target;

    if (body->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(body, 2, ART_HERO_STRIKE);
        effect_spawn_at(0x1202, partner->posX / 0x100, partner->posY / 0x100, 0, partner);
        body->state = thunder_first_burn;
    }
}

void thunder_second_burn(struct Actor *body)
{
    struct Actor *partner = body->target;

    if (partner->baseZ == 0 && (partner->mode.bits.side == SIDE_HERO && partner->mode.bits.hold == 0))
    {
        enemy_attack_hit(body, partner, 0xFF);
    }
    if (body->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(body, 3, ART_HERO_STRIKE);
        body->state = thunder_second_vanish;
    }
}

void thunder_first_burn(struct Actor *body)
{
    struct Actor *partner = body->target;

    if (partner->baseZ == 0 && (partner->mode.bits.side == SIDE_HERO && partner->mode.bits.hold == 0))
    {
        enemy_attack_hit(body, partner, 0xFF);
    }
    if (body->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(body, 3, 0x40C2);
        body->state = thunder_first_vanish;
    }
}

void thunder_second_vanish(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        actor_release(body);
    }
}

void thunder_first_vanish(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        actor_release(body);
    }
}

void cackletta_thunder_both_lower(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(body, 0xA, 0x40BF);
        START_WAIT(body, 1);
        body->state = cackletta_thunder_both_strike;
    }
}

void cackletta_thunder_both_strike(struct Actor *body)
{
    struct ActorPart *heroA = gWorld->slots[SLOT_MARIO];
    struct Actor *bodyA = &heroA->body;
    struct ActorPart *heroB = gWorld->slots[SLOT_LUIGI];
    struct Actor *bodyB = &heroB->body;
    struct Actor *strike;

    path_advance_flagged(body);
    if (body->flags.motion.done)
    {
        effect_spawn_at(0x11F0, POS_PX(body), body);
        if (heroA->body.mode.bits.side == SIDE_HERO)
        {
            body->target = bodyA;
            strike = actor_spawn_child(body, ART_HERO_STRIKE, bodyA);
            strike->state = thunder_both_start;
            strike->state(strike);
        }
        if (heroB->body.mode.bits.side == SIDE_HERO)
        {
            body->target = bodyB;
            strike = actor_spawn_child(body, ART_HERO_STRIKE, bodyB);
            strike->state = thunder_both_start;
            strike->state(strike);
        }
        body->state = cackletta_thunder_both_end;
    }
}

void thunder_both_strike(struct Actor *body)
{
    struct Actor *partner = body->target;

    if (body->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(body, 2, ART_HERO_STRIKE);
        effect_spawn_at(0x1202, partner->posX / 0x100, partner->posY / 0x100, 0, partner);
        if (partner->baseZ == 0 && (partner->mode.bits.side == SIDE_HERO && partner->mode.bits.hold == 0))
        {
            enemy_attack_hit(body, partner, 0xFF);
        }
        body->state = thunder_both_burn;
    }
}

void thunder_both_burn(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(body, 3, ART_HERO_STRIKE);
        body->state = thunder_both_vanish;
    }
}

void thunder_both_start(struct Actor *body)
{
    body->posY += 0x100;
    body->posZ = 0x2600;
    if (body->part->hp != 0)
    {
        body->motionStart = UDIV(0x4000, 0x28);
        body->progress = 0;
        body->flags.motion.done = 0;
    }
    body->state = thunder_both_appear;
}

void cackletta_thunder_both_end(struct Actor *body)
{
    if (body->sprite->anim != 0)
    {
        if (!body->sprite->flags.bits.animDone)
        {
            return;
        }
        PLAY_SET_LOOP(body, 0, 0x40BF);
    }
    if (body->child == NULL)
    {
        body->state = NULL;
    }
}

/* The argument: whether she raises her arms first. */
u32 cackletta_thunder_both(struct Actor *body)
{
    body->savedState = NULL;
    body->state = cackletta_thunder_both_start;
    body->motionSpeed = 0x100;
    return 1;
}

void thunder_both_vanish(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        actor_release(body);
    }
}

void thunder_both_appear(struct Actor *body)
{
    path_advance_flagged(body);
    if (body->flags.motion.done)
    {
        PLAY_SET_ONCE(body, 1, 0x40C2);
        play_sound(0x15D, -1);
        body->state = thunder_both_strike;
    }
}

void cackletta_thunder_both_start(struct Actor *body)
{
    if (body->work.thunder.windUp != 0)
    {
        PLAY_SET_ONCE(body, 8, 0x40BF);
    }
    effect_spawn_at(0x11E6, POS_PX(body), body);
    body->state = cackletta_thunder_both_point;
}

void cackletta_thunder_both_point(struct Actor *body)
{
    if (body->work.thunder.windUp == 0 || body->sprite->flags.bits.animDone)
    {
        play_sound(0x65, -1);
        PLAY_SET_ONCE(body, 9, 0x40BF);
        body->state = cackletta_thunder_both_lower;
    }
}

/* vx counts for the bats that fly at Mario, vy for those at Luigi: bats left << 8 | frames to the next. vz is
 * the time to the next bat that flies between them. */
void cackletta_bats_prepare(struct Actor *body)
{
    s32 period;
    s32 phase;
    s32 half;
    s32 phaseB;

    if (body->sprite->flags.bits.animDone)
    {
        sprite_hide(body->sprite);
        if (body->part->hp != 0)
        {
            body->motionStart = UDIV(0x4000, 0x20);
            body->progress = 0;
            body->flags.motion.done = 0;
        }
        period = RANDOM(20) + 70;
        phase = RANDOM(period);
        body->vx = ((RANDOM(1) + 3) << 8) | (period - phase);
        half = period / 2;
        phaseB = phase - half;
        if (phase < half)
        {
            phaseB = phase + half;
        }
        phase = phaseB;
        body->vy = ((RANDOM(1) + 3) << 8) | (period - phase);
        body->vz = RANDOM(15) + 35;
        body->state = cackletta_bats_send;
    }
}

void cackletta_bats_send(struct Actor *body)
{
    struct Actor *heroA;
    struct Actor *heroB;
    struct Actor *shot;
    s32 delay;

    heroA = &gWorld->slots[SLOT_MARIO]->body;
    heroB = &gWorld->slots[SLOT_LUIGI]->body;
    path_advance_flagged(body);
    if (body->flags.motion.done)
    {
        if ((u8)body->vx != 0)
        {
            body->vx--;
        }
        else if (body->vx & 0xFF00)
        {
            body->vx -= 0x100;
            delay = RANDOM(20) + 70;
            body->vx = delay + body->vx;
            delay = RANDOM(15) + 35;
            body->vz = delay + body->vz;
            body->target = heroA;
            shot = actor_spawn_child(body, 0x40C4, NULL);
            shot->state = bat_mario_start;
            shot->state(shot);
        }
        if ((u8)body->vy != 0)
        {
            body->vy--;
        }
        else if (body->vy & 0xFF00)
        {
            body->vy -= 0x100;
            delay = RANDOM(20) + 70;
            body->vy = delay + body->vy;
            delay = RANDOM(15) + 35;
            body->vz = delay + body->vz;
            body->target = heroB;
            shot = actor_spawn_child(body, 0x40C4, NULL);
            shot->state = bat_luigi_start;
            shot->state(shot);
        }
        if (body->vz != 0)
        {
            body->vz = body->vz - 1;
        }
        else if (body->vx != 0 && body->vy != 0)
        {
            delay = RANDOM(15) + 35;
            body->vz = delay + body->vz;
            body->target = NULL;
            shot = actor_spawn_child(body, 0x40C4, NULL);
            shot->state = bat_middle_start;
            shot->state(shot);
        }
        if ((body->vx | body->vy | body->vz) == 0)
        {
            body->state = cackletta_bats_end;
        }
    }
}

void bat_mario_start(struct Actor *body)
{
    body->posX = battle_map_camera_x(gWorld->battleMap) * 0x100 + 0x10000;
    body->baseX = body->posX;
    body->posZ = 0x7800;
    body->baseZ = 0x7800;
    body->showFlags.bits.shadow = 1;
    BAT_FLY_TO(body, gWorld->battleMap, 0xE0, 0x5C, 0x3C, 0x140);
    play_sound(0x88, -1);
    play_sound(0x8D, -1);
    body->state = bat_mario_hover;
}

static inline void *world_focus(struct World *world)
{
    return world->battleMap;
}

/* Down at the hero it is meant for; without one it only passes. */
#define BAT_DIVE(body, toX, toY, nextState)                             \
    {                                                                   \
        struct World **world = &gWorld;                                 \
        struct Actor *partner = body->target;                           \
                                                                        \
        path_step(body);                                                \
        if (body->flags.motion.done)                                    \
        {                                                               \
            if (partner != NULL)                                        \
            {                                                           \
                contact_list_add(body, NULL);                           \
            }                                                           \
            BAT_FLY_TO(body, world_focus(*world), toX, toY, 10, 0x2c0); \
            body->state = nextState;                                    \
        }                                                               \
    }

void bat_mario_dive(struct Actor *body)
{
    BAT_DIVE(body, 0x36, 0x5C, bat_mario_leave);
}

void bat_luigi_start(struct Actor *body)
{
    body->posX = battle_map_camera_x(gWorld->battleMap) * 0x100 + 0x10000;
    body->baseX = body->posX;
    body->posZ = 0x7800;
    body->baseZ = 0x7800;
    BAT_FLY_TO(body, gWorld->battleMap, 0xD2, 0x7C, 0x3C, 0x140);
    play_sound(0x88, -1);
    play_sound(0x8D, -1);
    body->state = bat_luigi_hover;
}

void bat_luigi_dive(struct Actor *body)
{
    BAT_DIVE(body, 0x28, 0x7C, bat_luigi_leave);
}

void bat_middle_start(struct Actor *body)
{
    body->posX = battle_map_camera_x(gWorld->battleMap) * 0x100 + 0x10000;
    body->baseX = body->posX;
    body->posZ = 0x7800;
    body->baseZ = 0x7800;
    BAT_FLY_TO(body, gWorld->battleMap, 0xD9, 0x6C, 0x3C, 0xC0);
    play_sound(0x88, -1);
    play_sound(0x8D, -1);
    body->state = bat_middle_hover;
}

void bat_middle_hover(struct Actor *body)
{
    BAT_FLY_ON(body, 0xb1, 0x6c, 0x18, 0x100, bat_middle_near);
}

void bat_luigi_leave(struct Actor *body)
{
    path_coarse_step(body);
    if (body->sprite->x + body->boxMaxX <= 0)
    {
        actor_release(body);
    }
}

void bat_luigi_hover(struct Actor *body)
{
    BAT_FLY_ON(body, 0xaa, 0x7c, 0x18, 0x180, bat_luigi_near);
}

void bat_mario_leave(struct Actor *body)
{
    path_coarse_step(body);
    if (body->sprite->x + body->boxMaxX <= 0)
    {
        actor_release(body);
    }
}

void bat_mario_hover(struct Actor *body)
{
    BAT_FLY_ON(body, 0xb8, 0x5c, 0x18, 0x180, bat_mario_near);
}

/* She does not come back. */
void cackletta_bats_end(struct Actor *body)
{
    if (body->child == NULL)
    {
        part_release(body->part);
        part_leave_ring(body->part);
    }
}

u32 cackletta_bats(struct Actor *body)
{
    body->savedState = NULL;
    body->state = cackletta_bats_start;
    body->motionSpeed = 0x100;
    return 1;
}

void bat_middle_near(struct Actor *body)
{
    BAT_FLY_ON(body, 0x89, 0x6c, 10, 0x140, bat_middle_dive);
}

void bat_luigi_near(struct Actor *body)
{
    BAT_FLY_ON(body, 0x82, 0x7c, 10, 0x200, bat_luigi_dive);
}

void bat_mario_near(struct Actor *body)
{
    BAT_FLY_ON(body, 0x90, 0x5c, 10, 0x200, bat_mario_dive);
}

void cackletta_bats_start(struct Actor *body)
{
    PLAY_SET_ONCE(body, 0xB, 0x40BF);
    body->state = cackletta_bats_dissolve;
}

void bat_middle_dive(struct Actor *body)
{
    BAT_FLY_ON(body, 0x2F, 0x6C, 10, 0x14C, bat_middle_leave);
}

void cackletta_bats_dissolve(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        PLAY_SET_ONCE(body, 0xC, 0x40BF);
        play_sound(0xD5, -1);
        effect_spawn_at(0x1B78, POS_PX(body), body);
        body->state = cackletta_bats_prepare;
    }
}

void bat_middle_leave(struct Actor *body)
{
    path_coarse_step(body);
    if (body->sprite->x + body->boxMaxX <= 0)
    {
        actor_release(body);
    }
}
