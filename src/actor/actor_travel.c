/* Attacks of the early bosses: Bowser's fire in the first battle, Fawful, Tolstar, Hoohooros and the pillars
 * that copy it, Dragohoho and the Hoho Stones. */

#include "global.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "struct/sprite_node.h"
#include "struct/actor_touch_flags.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "actor/actor_travel.h"
#include "gfx/sprite_objects.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "system/ram_routines.h"
#include "effect/particle_points.h"
#include "battle/partner_contact.h"
#include "globals.h"
#include "actor/actor_inline.h"

/* How Tolstar throws; the actor's field ground keeps it. */
enum TolstarThrow
{
    THROW_LOW_MARIO,
    THROW_LOW_LUIGI,
    THROW_HIGH_MARIO,
    THROW_HIGH_LUIGI,
};

/* Lets the ball hop: factor / 4 of the way to the hero, overshoot included. */
#define SPIKE_BALL_AIM(obj, factor)                                                                  \
    (obj)->targetX = (obj)->baseX + DIV(dx * (dist + (throw_overshoot(obj) << 6)), dist) * (factor); \
    (obj)->targetY = (obj)->baseY + DIV(dy * (dist + (throw_overshoot(obj) << 6)), dist) * (factor);

/* Creates the beam of a Hoohooros or a Pillar at its eyes. */
static inline struct Actor *beam_create(struct Actor *obj)
{
    struct Actor *beam;
    struct SpriteNode *link;
    s32 i;

    beam = actor_spawn(obj->part, 0x4066, obj->posX / 0x100 - 0xA, obj->posY / 0x100,
                       obj->posZ / 0x100 + 0x18, obj->sprite->oam.bits.flipX, 1);
    obj->child = beam;
    beam->u.dx = 0;
    beam->flags.bits.noShadow = 1;
    beam->targetX = beam->baseX;
    beam->targetY = beam->baseY;
    beam->targetZ = beam->baseZ;
    beam->drawGroup = 0;
    beam->mode.bits.side = SIDE_OUT;
    beam->target = obj->target;
    pass_work(beam, obj);
    draw_node_take_for_actor(beam);
    beam->node->layer = gWorld->affine.bits.affineNext--;
    link = ACTOR_NODE(beam);
    for (i = 0; i < 11; i++)
    {
        link->next = sprite_node_alloc(beam->posX, beam->posY, beam->posZ);
        link = link->next;
    }
    link->next = NULL;
    return beam;
}

/* Turns and stretches the beam's sprite to scale / 256 of its thickness. */
static inline void beam_set_affine(struct Actor *obj, s32 dirCos, s32 dirSin)
{
    struct OamAffineParams *affine = OAM_AFFINE(obj->node->layer);

    affine->pa = dirCos;
    affine->pb = dirSin;
    affine->pc = -dirSin;
    affine->pd = dirCos;
}

/* Dragohoho spits: the picture, the place of its mouth, and where the shot goes (8.8, from the hero). */
#define SPIT_AT(obj, action, endState, mouthX, mouthZ, effect, ofsX, ofsY, ofsZ, speed)                     \
    sprite_set_action(obj, action, 0, 0);                                                                   \
    (obj)->state = endState;                                                                                \
    play_sound(0x85, -1);                                                                                   \
                                                                                                            \
    x = (obj)->posX / 0x100;                                                                                \
    y = (obj)->posY / 0x100;                                                                                \
    z = (obj)->posZ / 0x100;                                                                                \
    target = (obj)->target;                                                                                 \
    shot = actor_spawn((obj)->part, 0x4068, x + (mouthX), y, z + (mouthZ), 1, 1);                           \
    effect_spawn_at(effect, x, y, z, obj);                                                                  \
    (obj)->child = shot;                                                                                    \
    shot->drawGroup = 0xFF;                                                                                 \
    shot->showFlags.bits.shadow = 1;                                                                        \
    pass_work(shot, obj);                                                                                   \
    shot->timer = 0;                                                                                        \
    MOVE_TO(shot, target->part->homeX + (ofsX), target->part->homeY + (ofsY), target->part->homeZ + (ofsZ), \
            speed);                                                                                         \
    shot->attack = (obj)->attack;                                                                           \
    contact_list_add(shot, NULL);

void bowser_fire_start(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        set_cur_flags_both(0x40000000);
        sprite_set_action(obj, 6, 0, 0);
        play_sound(0x9D, -1);
        obj->sprite->flags.bits.mode = ANIM_LOOP;
        obj->child = actor_spawn(obj->part, 0x405A, POS_PX(obj), obj->sprite->oam.bits.flipX, 1);
        sprite_set_action(obj->child, 0, 0, 0);
        obj->child->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->child->drawGroup = 0xFF;
        obj->state = bowser_fire_grow;
    }
}

void bowser_fire_go_home(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        actor_release(obj->child);
        play_sound(0x6C, -1);
        MOVE_HOME(obj, 0x200);
        PLAY_LOOP(obj, 2);
        obj->sprite->oam.bits.flipX = 0;
        obj->state = bowser_fire_end;
    }
}

void fawful_shoot_mario_fire(struct Actor *obj)
{
    struct Actor *owner;
    struct Actor *shot;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 6, 0, 0);
        play_sound(0x85, -1);
        obj->state = fawful_shoot_mario_end;
        owner = obj->target;
        shot = actor_spawn(obj->part, 0x4059, obj->posX / 0x100 - 12, obj->posY / 0x100,
                           obj->posZ / 0x100 + 50, 1, 1);
        obj->child = shot;
        shot->drawGroup = 0xFF;
        shot->showFlags.bits.shadow = 1;
        pass_work(shot, obj);
        MOVE_TO(shot, owner->part->homeX, owner->part->homeY, owner->part->homeZ, 0x300);
        shot->attack = obj->attack;
        contact_list_add(shot, NULL);
        shot->state = fawful_shot_land;
    }
}

void fawful_shoot_luigi_fire(struct Actor *obj)
{
    struct Actor *target;
    struct Actor *child;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        obj->state = fawful_shoot_luigi_end;
        play_sound(0x85, -1);
        target = obj->target;
        child = actor_spawn(obj->part, 0x4059, obj->posX / 0x100 - 0xC, obj->posY / 0x100,
                            obj->posZ / 0x100 + 0x32, 1, 1);
        obj->child = child;
        child->drawGroup = 0xFF;
        child->showFlags.bits.shadow = 1;
        pass_work(child, obj);
        MOVE_TO(child, target->part->homeX, target->part->homeY, target->part->homeZ, 0x300);
        child->attack = obj->attack;
        contact_list_add(child, NULL);
        child->state = fawful_shot_land;
    }
}

void fawful_ram_back_off(struct Actor *obj)
{
    if (obj->motionLeft == 0 && --obj->timer <= 0)
    {
        contact_list_remove(obj);
        MOVE_TO(obj, obj->baseX + 0x3000, obj->baseY, obj->baseZ, 0x600);
        PLAY_LOOP(obj, 2);
        obj->state = enemy_go_home_when_there;
    }
}

static inline void pass_part_hit_flags(struct Actor *part, struct ActorPart *data)
{
    part->touchFlags.bits.hitOnce = data->body.touchFlags.bits.hitOnce;
    part->touchFlags.bits.skipHurt = data->body.touchFlags.bits.skipHurt;
}

/* How far behind the hero a ball would land without its first hop, in pixels. */
static inline s32 throw_overshoot(struct Actor *obj)
{
    s32 off;

    switch (obj->ground)
    {
    case THROW_LOW_MARIO:
        off = 0;
        break;
    case THROW_LOW_LUIGI:
        off = 0;
        break;
    case THROW_HIGH_MARIO:
        off = 0x1A;
        break;
    case THROW_HIGH_LUIGI:
        off = 0x1E;
        break;
    }
    return off;
}

void dragohoho_spit_mario_fire(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *target;
    s32 x;
    s32 y;
    s32 z;

    if (obj->sprite->flags.bits.animDone)
    {
        SPIT_AT(obj, 5, dragohoho_spit_mario_end, -12, 50, 0xC52, -0x2000, -0x400, 0x1000, 0x400);
        shot->state = dragohoho_shot_land;
    }
}

void dragohoho_spit_luigi_fire(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *target;
    s32 x;
    s32 y;
    s32 z;

    if (obj->sprite->flags.bits.animDone)
    {
        SPIT_AT(obj, 9, dragohoho_spit_luigi_end, -10, 40, 0xC52, -0x2000, 0x400, 0x1200, 0x400);
        shot->state = dragohoho_shot_land;
    }
}

void dragohoho_stone_mario_fire(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *target;
    s32 x;
    s32 y;
    s32 z;

    if (obj->sprite->flags.bits.animDone)
    {
        SPIT_AT(obj, 5, dragohoho_stone_mario_end, -12, 50, 0xC59, (obj->work.place.x << 8),
                (obj->work.place.y << 8), (obj->work.place.z << 8), 0x300);
        shot->state = dragohoho_shot_land;
    }
}

void dragohoho_stone_luigi_fire(struct Actor *obj)
{
    struct Actor *shot;
    struct Actor *target;
    s32 x;
    s32 y;
    s32 z;

    if (obj->sprite->flags.bits.animDone)
    {
        SPIT_AT(obj, 9, dragohoho_stone_luigi_end, -10, 22, 0xC59, (obj->work.place.x << 8),
                (obj->work.place.y << 8), (obj->work.place.z << 8), 0x300);
        pass_hit_flags(shot, obj);
        shot->state = dragohoho_shot_land;
    }
}

/* Lays the chain between the eyes and the beam's end and turns its sprite that way. Returns the whole length
 * while the beam still grows. */
s32 beam_stretch(struct Actor *obj)
{
    struct Actor *tmpl;
    struct SpriteNode *node;
    s32 fromX;
    s32 fromY;
    s32 fromH;
    s32 toX;
    s32 toY;
    s32 toH;
    s32 dx;
    s32 dy;
    s32 len;
    s32 cosScaled;
    s32 sinScaled;
    s32 pathLength;
    s32 startX;
    s32 startY;
    s32 startH;
    s32 odd;

    tmpl = &obj->part->body;
    fromX = obj->targetX / 0x100;
    fromY = obj->targetY / 0x100;
    fromH = obj->targetZ / 0x100;
    if (obj->child != NULL)
    {
        toX = obj->child->baseX / 0x100;
        toY = obj->child->baseY / 0x100;
        toH = obj->child->baseZ / 0x100;
    }
    else
    {
        toX = obj->part->body.targetX / 0x100;
        toY = obj->part->body.targetY / 0x100;
        toH = obj->part->body.targetZ / 0x100;
    }
    world_to_screen(&fromX, &fromY, &fromH, 0);
    world_to_screen(&toX, &toY, &toH, 0);
    dx = fromX - toX;
    dy = fromY - toY;
    len = SQRT(dx * dx + dy * dy);
    cosScaled = DIV(dx << 8, len);
    sinScaled = DIV(dy << 8, len);
    tmpl->u.dx = cosScaled;
    tmpl->dy = sinScaled;
    beam_set_affine(obj, cosScaled, sinScaled);

    startX = obj->targetX;
    startY = obj->targetY;
    startH = obj->targetZ;
    if (obj->child != NULL)
    {
        s32 endX = obj->child->baseX;
        s32 endY = obj->child->baseY;
        s32 endH = obj->child->baseZ;
        s32 ofsX = endX - startX;
        s32 ofsY = endY - startY;
        s32 ofsH = endH - startH;

        for (node = ACTOR_NODE(obj), odd = 1; node != NULL; node = node->next, odd += 2)
        {
            node->x = startX + DIV(ofsX * odd, 0x1A);
            node->y = startY + DIV(ofsY * odd, 0x1A);
            node->z = startH + DIV(ofsH * odd, 0x1A);
        }
    }
    else
    {
        s32 endX = tmpl->targetX;
        s32 endY = tmpl->targetY;
        s32 endH = tmpl->targetZ;
        s32 stepX = (endX - startX) / 8;
        s32 stepY = (endY - startY) / 8;
        s32 stepH = (endH - startH) / 8;
        s32 dist;
        s32 speed;

        dist = SQRT(stepX * stepX + stepY * stepY + stepH * stepH);
        pathLength = dist << 3;
        speed = obj->u.dx;
        stepX *= speed;
        stepY *= speed;
        stepH *= speed;
        dist *= 13;
        for (node = ACTOR_NODE(obj), odd = 1; node != NULL; node = node->next, odd += 2)
        {
            node->x = startX + DIV(stepX * odd, dist);
            node->y = startY + DIV(stepY * odd, dist);
            node->z = startH + DIV(stepH * odd, dist);
        }
    }
    return pathLength;
}

void pillar_beam_shoot(struct Actor *obj)
{
    struct ActorPart *ownerData;

    if (obj->timer-- <= 0)
    {
        beam_create(obj)->state = pillar_beam_reach;

        ownerData = obj->target->part;
        obj->targetX = ownerData->homeX;
        obj->targetY = ownerData->homeY;
        obj->targetZ = ownerData->homeZ;
        sprite_set_action(obj, 6, 0, 0);
        obj->state = pillar_beam_end;
        obj->timer = 6;
        play_sound(0x5C, -1);
        play_sound(0x5E, -1);
    }
}

void pillar_beam_reach(struct Actor *obj)
{
    struct ActorPart *data;
    struct Actor *template;
    struct Actor *spawned;
    s32 pathLength;

    obj->u.dx += obj->work.beamShot.speed << 7;
    pathLength = beam_stretch(obj);
    if ((obj->u.dx << 1) >= pathLength)
    {
        data = obj->part;
        template = &data->body;
        spawned = actor_spawn(data, 0x4066, data->body.targetX / 0x100, data->body.targetY / 0x100,
                              data->body.targetZ / 0x100, 0, 1);
        sprite_set_action(spawned, 1, 0, 0);
        spawned->drawGroup = 0xFF;
        spawned->flags.bits.noShadow = 1;
        spawned->mode.bits.side = SIDE_OUT;
        spawned->target = template->target;
        spawned->attack = template->attack;
        contact_list_add(spawned, NULL);
        pass_part_hit_flags(spawned, data);
        spawned->sprite->flags.bits.mode = ANIM_LOOP;
        spawned->state = pillar_beam_burn;
        spawned->timer = 6;
        obj->child = spawned;
        obj->timer = 0x10;
        obj->state = pillar_beam_fade;
    }
}

/* In the last 18 frames the beam gets thinner. */
void pillar_beam_fade(struct Actor *obj)
{
    s32 cosScaled;
    s32 sinScaled;

    beam_stretch(obj);
    obj->timer--;
    if (obj->timer <= 0x12)
    {
        cosScaled = DIV(obj->part->body.u.dx * 18, obj->timer);
        sinScaled = DIV(obj->part->body.dy * 18, obj->timer);
        beam_set_affine(obj, cosScaled, sinScaled);
        if (obj->timer == 1)
        {
            obj->part->body.timer = 0;
            sound_stop_song(0x5E);
            actor_release(obj);
        }
    }
}

/* The beam is a chain of 13 points. It starts 32 pixels outside the attacked hero and sweeps to the other one. */
void hoohooros_beam_shoot(struct Actor *obj)
{
    struct Actor *walker;
    struct SpriteNode *node;
    struct SpriteNode *link;
    struct ActorPart *firstData;
    struct ActorPart *secondData;
    struct ActorPart *ownerData;
    s16 offsetX;
    s16 offsetY;
    s16 offsetH;
    s32 dy;
    s32 i;

    if (obj->timer-- <= 0)
    {
        walker = actor_spawn(obj->part, 0x4066, (obj->posX / 0x100) - 0xA, obj->posY / 0x100,
                             (obj->posZ / 0x100) + 0x18, obj->sprite->oam.flip.x, 1);
        obj->child = walker;
        walker->u.dx = 0;
        walker->flags.bits.noShadow = 1;
        walker->targetX = walker->baseX;
        walker->targetY = walker->baseY;
        walker->targetZ = walker->baseZ;
        walker->drawGroup = 0;
        walker->mode.bits.side = SIDE_OUT;
        walker->target = obj->target;
        pass_work(walker, obj);
        link = ACTOR_NODE(walker);
        walker->node = draw_node_take();
        walker->node->sprite = walker->sprite;
        walker->node->chain = link;
        walker->node->layer = gWorld->affine.bits.affineNext--;

        link = ACTOR_NODE(walker);
        for (i = 0; i < 11; i++)
        {
            link->next = sprite_node_alloc(walker->posX, walker->posY, walker->posZ);
            link = link->next;
        }
        link->next = NULL;
        walker->state = sweep_beam_reach;

        firstData = obj->target->part;
        if (firstData->id == PART_ID_LUIGI)
            firstData--;
        secondData = firstData + 1;
        dy = -0x20;
        set_velocity_3d(&offsetX, &offsetY, &offsetH, 0xE, dy, 0, 0x2000);
        if (obj->target->part == secondData)
        {
            offsetX = -offsetX;
            offsetY = -offsetY;
            offsetH = -offsetH;
        }
        ownerData = obj->target->part;
        obj->targetX = ownerData->homeX + offsetX;
        obj->targetY = ownerData->homeY + offsetY;
        obj->targetZ = ownerData->homeZ + offsetH;
        sprite_set_action(obj, 4, 0, 0);
        obj->timer = 1;
        obj->state = hoohooros_beam_close_eyes;
        play_sound(0x5C, -1);
        play_sound(0x5E, -1);
    }
}

void sweep_beam_reach(struct Actor *obj)
{
    struct ActorPart *data;
    struct Actor *template;
    struct Actor *spawned;
    s32 pathLength;

    obj->u.dx += 0x300;
    pathLength = beam_stretch(obj);
    if ((obj->u.dx << 1) < pathLength)
        return;
    data = obj->part;
    template = &data->body;
    spawned = actor_spawn(data, 0x4066, data->body.targetX / 0x100, data->body.targetY / 0x100,
                          data->body.targetZ / 0x100, 0, 1);
    PLAY_LOOP(spawned, 1);
    spawned->drawGroup = 0xFF;
    spawned->target = template->target;
    spawned->flags.bits.noShadow = 1;
    spawned->attack = template->attack;
    contact_list_add(spawned, NULL);
    pass_part_hit_flags(spawned, data);
    spawned->timer = 60;
    spawned->state = sweep_beam_wait;
    obj->child = spawned;
    obj->timer = 0;
    obj->state = sweep_beam_fade;
}

void sweep_beam_fade(struct Actor *obj)
{
    s32 cosScaled;
    s32 sinScaled;

    beam_stretch(obj);
    if (obj->timer != 0)
    {
        obj->timer--;
        cosScaled = DIV(obj->part->body.u.dx << 4, obj->timer);
        sinScaled = DIV(obj->part->body.dy << 4, obj->timer);
        beam_set_affine(obj, cosScaled, sinScaled);
        if (obj->timer <= 1)
        {
            sound_stop_song(0x5E);
            obj->part->body.timer = 0;
            actor_release(obj->child);
            actor_release(obj);
        }
    }
}

void sweep_beam_wait(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        struct ActorPart *entry;
        if (obj->target->part->id == PART_ID_LUIGI)
            entry = obj->target->part - 1;
        else
            entry = obj->target->part + 1;
        MOVE_TO(obj, entry->homeX, entry->homeY, entry->homeZ, 0x100);
        obj->state = sweep_beam_sweep;
    }
}

void tolstar_throw_swing(struct Actor *obj)
{
    u16 wait;

    play_sound(0xAF, -1);
    switch (obj->ground)
    {
    case THROW_LOW_LUIGI:
        sprite_set_action(obj, 7, 0, 0);
        break;
    case THROW_LOW_MARIO:
    case THROW_HIGH_MARIO:
        sprite_set_action(obj, 3, 0, 0);
        break;
    case THROW_HIGH_LUIGI:
        sprite_set_action(obj, 7, 0, 0);
        break;
    }
    obj->sprite->flags.bits.mode = ANIM_LOOP;
    switch (obj->ground)
    {
    case THROW_LOW_LUIGI:
        wait = 0x18;
        break;
    case THROW_LOW_MARIO:
    case THROW_HIGH_MARIO:
        wait = 0x18;
        break;
    case THROW_HIGH_LUIGI:
        wait = 0x18;
        break;
    }
    obj->timer = wait;
    obj->state = tolstar_throw_lean;
}

void tolstar_throw_release(struct Actor *obj)
{
    s32 nearXOff = 0x1B;
    s32 xOff;
    s32 yOff;
    s32 x;
    s32 y;
    struct Actor *part;
    struct Actor *target;

    if (obj->sprite->flags.bits.animDone)
    {
        switch (obj->ground)
        {
        case THROW_LOW_LUIGI:
            sprite_set_action(obj, 9, 0, 0);
            break;
        case THROW_LOW_MARIO:
        case THROW_HIGH_MARIO:
            sprite_set_action(obj, 5, 0, 0);
            break;
        case THROW_HIGH_LUIGI:
            sprite_set_action(obj, 9, 0, 0);
            break;
        }
        obj->state = tolstar_throw_end;
        play_sound(0x11A, -1);
        target = obj->target;
        switch (obj->ground)
        {
        case THROW_LOW_LUIGI:
            xOff = nearXOff;
            break;
        case THROW_LOW_MARIO:
        case THROW_HIGH_MARIO:
            xOff = 0x35;
            break;
        case THROW_HIGH_LUIGI:
            xOff = 0x1B;
            break;
        }
        x = (obj->posX / 0x100) - xOff;
        switch (obj->ground)
        {
        case THROW_LOW_LUIGI:
            yOff = -5;
            break;
        case THROW_LOW_MARIO:
        case THROW_HIGH_MARIO:
            yOff = -9;
            break;
        case THROW_HIGH_LUIGI:
            yOff = -5;
            break;
        }
        y = (obj->posY / 0x100) + yOff;
        part = actor_spawn(obj->part, 0x405D, x, y, obj->posZ / 0x100, 1, 1);
        obj->child = part;
        part->drawGroup = 0xFF;
        part->showFlags.bits.shadow = 1;
        pass_work(part, obj);
        part->attack = obj->attack;
        part->ground = obj->ground;
        part->target = target;
        spike_ball_start(part);
    }
}

void spike_ball_start(struct Actor *obj)
{
    struct Actor *target = obj->target;
    struct ActorPart *data = target->part;
    s32 dx = (data->homeX - obj->baseX) / 4;
    s32 dy = (data->homeY - obj->baseY) / 4;
    s32 dist = SQRT(dx * dx + dy * dy);
    s32 apexH;
    s32 riseH;
    s32 baseGravity;
    s32 gravityScale;
    s32 gravity;

    SPIKE_BALL_AIM(obj, 2);
    obj->targetZ = target->part->homeZ;
    switch (obj->ground)
    {
    case THROW_LOW_MARIO:
        apexH = 0x14;
        break;
    case THROW_LOW_LUIGI:
        apexH = 0x14;
        break;
    case THROW_HIGH_MARIO:
        apexH = 0x37;
        break;
    case THROW_HIGH_LUIGI:
        apexH = 0x37;
        break;
    }
    riseH = (apexH << 8) - obj->baseZ;
    if (riseH <= 0)
        riseH = 1;
    switch (obj->ground)
    {
    case THROW_LOW_MARIO:
        baseGravity = 0x400;
        break;
    case THROW_LOW_LUIGI:
        baseGravity = 0x400;
        break;
    case THROW_HIGH_MARIO:
        baseGravity = 0x600;
        break;
    case THROW_HIGH_LUIGI:
        baseGravity = 0x600;
        break;
    }
    switch (obj->ground)
    {
    case THROW_LOW_MARIO:
        gravityScale = 0x100;
        break;
    case THROW_LOW_LUIGI:
        gravityScale = 0x100;
        break;
    case THROW_HIGH_MARIO:
        gravityScale = 0x100;
        break;
    case THROW_HIGH_LUIGI:
        gravityScale = 0x100;
        break;
    }
    gravity = baseGravity * gravityScale / 0x100;
    obj->dhStep =
        jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX, obj->targetY - obj->baseY,
                      obj->targetZ - obj->baseZ, riseH, gravity, 0x100, NULL);
    contact_list_add(obj, NULL);
    obj->state = spike_ball_first_hop;
}

void spike_ball_first_hop(struct Actor *obj)
{
    struct Actor *target;
    s32 dx;
    s32 dy;
    s32 dist;

    obj->dh += obj->dhStep;
    add_velocity(obj);
    if (obj->targetZ >= obj->posZ)
    {
        obj->posX = obj->targetX;
        obj->posY = obj->targetY;
        obj->posZ = obj->targetZ;
        target = obj->target;
        dx = (target->part->homeX - obj->baseX) / 4;
        dy = (target->part->homeY - obj->baseY) / 4;
        dist = SQRT(dx * dx + dy * dy);
        SPIKE_BALL_AIM(obj, 4);
        obj->targetZ = target->part->homeZ;
        {
            s32 apexPx;
            s32 apexH;
            s32 gravityAccel;
            s32 gravityScale;
            s32 gravity;

            switch (obj->ground)
            {
            case THROW_LOW_MARIO:
                apexPx = 0x14;
                break;
            case THROW_LOW_LUIGI:
                apexPx = 0x14;
                break;
            case THROW_HIGH_MARIO:
                apexPx = 0x37;
                break;
            case THROW_HIGH_LUIGI:
                apexPx = 0x37;
                break;
            }
            apexH = apexPx << 8;
            switch (obj->ground)
            {
            case THROW_LOW_MARIO:
                gravityAccel = 0x400;
                break;
            case THROW_LOW_LUIGI:
                gravityAccel = 0x400;
                break;
            case THROW_HIGH_MARIO:
                gravityAccel = 0x600;
                break;
            case THROW_HIGH_LUIGI:
                gravityAccel = 0x600;
                break;
            }
            switch (obj->ground)
            {
            case THROW_LOW_MARIO:
                gravityScale = 0x100;
                break;
            case THROW_LOW_LUIGI:
                gravityScale = 0x100;
                break;
            case THROW_HIGH_MARIO:
                gravityScale = 0x100;
                break;
            case THROW_HIGH_LUIGI:
                gravityScale = 0x100;
                break;
            }
            gravity = gravityAccel * gravityScale / 0x100;
            obj->dhStep = jump_velocity(&obj->u.dx, &obj->dy, &obj->dh, obj->targetX - obj->baseX,
                                        obj->targetY - obj->baseY, obj->targetZ - obj->baseZ, apexH, gravity,
                                        0x100, NULL);
        }
        obj->state = spike_ball_second_hop;
    }
}

void spike_ball_second_hop(struct Actor *obj)
{
    obj->dh += obj->dhStep;
    obj->posX += obj->u.dx;
    obj->posY += obj->dy;
    obj->posZ += obj->dh;
    if (obj->targetZ >= obj->posZ)
    {
        effect_spawn_at(0xC67, obj->posX / 256, obj->posY / 256, obj->posZ / 256, obj);
        sound_stop_song(0x11A);
        play_sound(0xAD, -1);
        actor_release(obj);
    }
}

void tolstar_throw_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        actor_end_attack(obj);
    }
}

void tolstar_throw_lean(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        play_sound(0x128, -1);
        switch (obj->ground)
        {
        case THROW_LOW_LUIGI:
            sprite_set_action(obj, 8, 0, 0);
            break;
        case THROW_LOW_MARIO:
        case THROW_HIGH_MARIO:
            sprite_set_action(obj, 4, 0, 0);
            break;
        case THROW_HIGH_LUIGI:
            sprite_set_action(obj, 8, 0, 0);
            break;
        }
        obj->state = tolstar_throw_release;
    }
}

s32 tolstar_throw_high_luigi(struct Actor *obj)
{
    obj->state = tolstar_throw_turn;
    obj->ground = THROW_HIGH_LUIGI;
    return 1;
}

s32 tolstar_throw_high_mario(struct Actor *obj)
{
    obj->state = tolstar_throw_turn;
    obj->ground = THROW_HIGH_MARIO;
    return 1;
}

s32 tolstar_throw_low_luigi(struct Actor *obj)
{
    s32 mode;

    obj->state = tolstar_throw_turn;
    mode = 1;
    obj->ground = mode;
    return mode;
}

s32 tolstar_throw_low_mario(struct Actor *obj)
{
    obj->state = tolstar_throw_turn;
    obj->ground = THROW_LOW_MARIO;
    return 1;
}

/* Keeps the whole way as its velocity. */
void sweep_beam_sweep(struct Actor *obj)
{
    obj->u.dx = obj->posX - obj->baseX;
    obj->dy = obj->posY - obj->baseY;
    obj->dh = obj->posZ - obj->baseZ;
    obj->state = sweep_beam_past;
}

void hoohooros_beam_close_eyes(struct Actor *obj)
{
    if (obj->timer == 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->child->timer = 0x10;
        obj->state = hoohooros_beam_end;
    }
}

s32 hoohooros_beam(struct Actor *obj)
{
    obj->state = hoohooros_beam_charge;
    return 1;
}

void pillar_beam_burn(struct Actor *obj)
{
    struct Actor *target = obj->target;

    if (!target->mode.bits.hurt && target->posZ == 0)
        partner_link_update(obj, target, 0xFF);
    if (obj->timer-- <= 0)
    {
        if (obj->part->body.child == NULL)
            obj->part->body.timer = 0;
        sound_stop_song(0x5E);
        actor_release(obj);
    }
}

void pillar_beam_end(struct Actor *obj)
{
    if (obj->timer == 0)
        actor_end_attack(obj);
}

s32 pillar_beam(struct Actor *obj)
{
    obj->state = pillar_beam_charge;
    return 1;
}

void dragohoho_stone_luigi_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
        actor_end_attack(obj);
}

s32 dragohoho_stone_luigi(struct Actor *obj)
{
    obj->state = dragohoho_stone_luigi_turn;
    return 1;
}

void dragohoho_stone_mario_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
        actor_end_attack(obj);
}

/* The arguments: where the stone lands, in pixels from the hero. The Hoho Stones use this too. */
s32 dragohoho_stone_mario(struct Actor *obj)
{
    obj->state = dragohoho_stone_mario_turn;
    return 1;
}

void dragohoho_spit_luigi_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
        actor_end_attack(obj);
}

s32 dragohoho_spit_luigi(struct Actor *obj)
{
    obj->state = dragohoho_spit_luigi_turn;
    return 1;
}

void dragohoho_spit_mario_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        actor_end_attack(obj);
    }
}

s32 dragohoho_spit_mario(struct Actor *obj)
{
    obj->state = dragohoho_spit_mario_turn;
    return 1;
}

void dragohoho_shot_land(struct Actor *shot)
{
    if (shot->motionLeft == 0)
    {
        play_sound(0xAD, -1);
        effect_spawn_at(0xC4B, POS_PX(shot), shot);
        actor_release(shot);
    }
}

s32 fawful_ram(struct Actor *obj)
{
    obj->state = fawful_ram_approach;
    obj->handler54 = fawful_ram_stop;
    return 1;
}

void fawful_shoot_luigi_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
        actor_end_attack(obj);
}

s32 fawful_shoot_luigi(struct Actor *obj)
{
    obj->state = fawful_shoot_luigi_turn;
    return 1;
}

void fawful_shoot_mario_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
        actor_end_attack(obj);
}

s32 fawful_shoot_mario(struct Actor *obj)
{
    obj->state = fawful_shoot_mario_turn;
    return 1;
}

void fawful_shot_land(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        play_sound(0xAD, -1);
        sprite_set_action(obj, 1, 0, 0);
        contact_list_remove(obj);
        obj->state = fawful_shot_burst;
    }
}

void bowser_fire_end(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x6C);
        obj->sprite->oam.bits.flipX = 1;
        actor_end_attack(obj);
    }
}

void bowser_fire_grow(struct Actor *obj)
{
    struct Actor *child = obj->child;

    if (child->sprite->flags.bits.animDone)
    {
        sprite_set_action(child, 1, 0, 0);
        obj->child->sprite->flags.bits.mode = ANIM_LOOP;
        obj->timer = 8;
        obj->state = bowser_fire_burn;
    }
}

s32 bowser_fire(struct Actor *obj)
{
    obj->state = bowser_fire_approach;
    return 1;
}

void tolstar_throw_turn(struct Actor *obj)
{
    struct Actor *target = obj->target;
    u32 frames;

    switch (obj->ground)
    {
    case THROW_LOW_MARIO:
        frames = 8;
        break;
    case THROW_LOW_LUIGI:
        frames = 8;
        break;
    case THROW_HIGH_MARIO:
        frames = 8;
        break;
    case THROW_HIGH_LUIGI:
        frames = 8;
        break;
    }
    obj->timer = frames;
    if (target->part->id == PART_ID_MARIO)
        actor_play_timed(obj, 2, 8);
    if (target->part->id == PART_ID_LUIGI)
        actor_play_timed(obj, 6, 8);
    obj->savedState = tolstar_throw_swing;
}

void sweep_beam_past(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x5E);
        obj->part->body.timer = 0;
        obj->state = sweep_beam_move_on;
    }
}

void hoohooros_beam_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
        actor_end_attack(obj);
}

void hoohooros_beam_charge(struct Actor *obj)
{
    obj->timer = 12;
    actor_play_timed(obj, 2, 12);
    obj->savedState = hoohooros_beam_shoot;
}

void pillar_beam_charge(struct Actor *obj)
{
    obj->timer = 0x18;
    if (obj->target->part->id == PART_ID_MARIO)
        actor_play_timed(obj, 4, 0);
    if (obj->target->part->id == PART_ID_LUIGI)
        actor_play_timed(obj, 6, 0);
    obj->savedState = pillar_beam_shoot;
}

void dragohoho_stone_luigi_turn(struct Actor *obj)
{
    obj->timer = 5;
    actor_play_timed(obj, 6, 5);
    obj->savedState = dragohoho_stone_luigi_inhale;
}

void dragohoho_stone_mario_turn(struct Actor *obj)
{
    obj->timer = 5;
    actor_play_timed(obj, 2, 5);
    obj->savedState = dragohoho_stone_mario_inhale;
}

void dragohoho_spit_luigi_turn(struct Actor *obj)
{
    obj->timer = 5;
    actor_play_timed(obj, 6, 5);
    obj->savedState = dragohoho_spit_luigi_inhale;
}

void dragohoho_spit_mario_turn(struct Actor *obj)
{
    obj->timer = 5;
    actor_play_timed(obj, 2, 5);
    obj->savedState = dragohoho_spit_mario_inhale;
}

/* The hit ends the run. */
void fawful_ram_stop(struct Actor *obj)
{
    obj->motionLeft = 0;
    obj->timer = 0;
    sprite_set_action(obj, 2, 0, 0);
    obj->state = fawful_ram_back_off;
}

void fawful_ram_approach(struct Actor *obj)
{
    struct Actor *target;

    target = obj->target;
    MOVE_TO(obj, target->baseX + 0x3000, target->baseY, target->baseZ, 0x200);
    sprite_set_action(obj, 2, 0, 0);
    play_sound(0x81, -1);
    obj->sprite->flags.bits.mode = ANIM_LOOP;
    obj->state = fawful_ram_charge;
}

void fawful_shoot_luigi_turn(struct Actor *obj)
{
    obj->timer = 3;
    actor_play_timed(obj, 7, 3);
    obj->savedState = fawful_shoot_luigi_charge;
}

void fawful_shoot_mario_turn(struct Actor *obj)
{
    obj->timer = 3;
    actor_play_timed(obj, 2, 3);
    obj->savedState = fawful_shoot_mario_charge;
}

void fawful_shot_burst(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        actor_release(obj);
    }
}

/* Hurts the hero in every one of 8 frames, unless they are up in the air or hurt already. */
void bowser_fire_burn(struct Actor *obj)
{
    struct Actor *target = obj->target;

    if (!target->mode.bits.hurt && target->posZ == 0)
        partner_link_update(obj, target, 0xFF);
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, 7, 0, 0);
        sprite_set_action(obj->child, 2, 0, 0);
        obj->child->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        obj->state = bowser_fire_go_home;
    }
}

void bowser_fire_approach(struct Actor *obj)
{
    struct Actor *target = obj->target;

    play_sound(0x6c, -1);
    obj->targetX = target->baseX + 0x4800;
    obj->targetY = target->baseY;
    obj->targetZ = target->baseZ;
    obj->flags.bits.absTarget = 1;
    obj->motionSpeed = 0x200;
    obj->motionStart = 0;
    start_motion(obj);
    sprite_set_action(obj, 2, 0, 0);
    obj->state = bowser_fire_arrive;
}

void sweep_beam_move_on(struct Actor *obj)
{
    add_velocity(obj);
}

void dragohoho_stone_luigi_inhale(struct Actor *obj)
{
    PLAY_LOOP(obj, 7);
    obj->timer = 0x2d;
    obj->state = dragohoho_stone_luigi_lean;
}

void dragohoho_stone_mario_inhale(struct Actor *obj)
{
    PLAY_LOOP(obj, 3);
    obj->timer = 0x2d;
    obj->state = dragohoho_stone_mario_lean;
}

void dragohoho_spit_luigi_inhale(struct Actor *obj)
{
    PLAY_LOOP(obj, 7);
    obj->timer = 0x2d;
    obj->state = dragohoho_spit_luigi_lean;
}

void dragohoho_spit_mario_inhale(struct Actor *obj)
{
    PLAY_LOOP(obj, 3);
    obj->timer = 0x2d;
    obj->state = dragohoho_spit_mario_lean;
}

void fawful_ram_charge(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x81);
        contact_list_add_enemy(obj);
        PLAY_THEN(obj, 3, 0x18, fawful_ram_run);
    }
}

void fawful_shoot_luigi_charge(struct Actor *obj)
{
    PLAY_LOOP(obj, 8);
    obj->timer = 0xc;
    obj->state = fawful_shoot_luigi_lean;
}

void fawful_shoot_mario_charge(struct Actor *obj)
{
    PLAY_LOOP(obj, 3);
    obj->timer = 0xc;
    obj->state = fawful_shoot_mario_lean;
}

void bowser_fire_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sound_stop_song(0x6C);
        obj->timer = 0x18;
        actor_play_timed(obj, 3, 0x20);
        obj->savedState = bowser_fire_inhale;
    }
}

void dragohoho_stone_luigi_lean(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, 8, 0, 0);
        obj->state = dragohoho_stone_luigi_fire;
    }
}

void dragohoho_stone_mario_lean(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->state = dragohoho_stone_mario_fire;
    }
}

void dragohoho_spit_luigi_lean(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, 8, 0, 0);
        obj->state = dragohoho_spit_luigi_fire;
    }
}

void dragohoho_spit_mario_lean(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, 4, 0, 0);
        obj->state = dragohoho_spit_mario_fire;
    }
}

void fawful_ram_run(struct Actor *obj)
{
    struct Actor *target;

    target = obj->target;
    MOVE_TO(obj, target->baseX, target->baseY, obj->baseZ, 0x200);
    obj->timer = 0xA;
    PLAY_LOOP(obj, 4);
    play_sound(0xD5, -1);
    obj->state = fawful_ram_back_off;
}

void fawful_shoot_luigi_lean(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, 9, 0, 0);
        obj->state = fawful_shoot_luigi_fire;
    }
}

void fawful_shoot_mario_lean(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->state = fawful_shoot_mario_fire;
    }
}

void bowser_fire_inhale(struct Actor *obj)
{
    PLAY_LOOP(obj, 4);
    obj->state = bowser_fire_open_mouth;
    obj->timer = 0x1E;
}

void bowser_fire_open_mouth(struct Actor *obj)
{
    if (obj->timer-- <= 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->state = bowser_fire_start;
    }
}
