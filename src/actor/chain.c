/* Attacks of the Anuboo (a beam), the Starkiss (blows a kiss along a curved path) and the two fish that hide in
 * the sand ("????": the Sand Cheep leaps, the Sharkbone bites). */

#include "global.h"
#include "struct/actor.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "struct/actor_part.h"
#include "struct/sprite.h"
#include "struct/spline_path.h"
#include "system/ram_routines.h"
#include "actor/chain.h"
#include "system/agb_main.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "actor/actor_candidates.h"
#include "actor/actor_motion.h"
#include "battle/partner_contact.h"
#include "effect/particle_points.h"
#include "actor/actor_inline.h"
#include "system/link_window.h"
#include "system/mt19937.h"
#include "globals.h"

static inline void copy_part_flags(struct Actor *child, struct ActorPart *part)
{
    child->touchFlags.bits.hitOnce = part->body.touchFlags.bits.hitOnce;
    child->touchFlags.bits.skipHurt = part->body.touchFlags.bits.skipHurt;
}

/* The beam: a head and 12 pictures on the line from the Anuboo to the hero. */
void anuboo_beam_shoot(struct Actor *obj)
{
    struct Actor *child;
    struct SpriteNode *node;
    struct SpriteNode *nextLink;
    struct ActorPart *ownerPart;
    s32 i;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xC, 0, 0);
        child = obj_spawn(obj->part, 0x40D9, obj->posX / 0x100 - 8, obj->posY / 0x100,
                          obj->posZ / 0x100 + 0x18, obj->sprite->oam.bits.flipX, 1);
        obj->child = child;
        child->u.dx = 0;
        child->flags.bits.noShadow = 1;
        child->targetX = child->baseX;
        child->targetY = child->baseY;
        child->targetZ = child->baseZ;
        child->drawGroup = 0;
        child->mode.bits.side = SIDE_OUT;
        child->target = obj->target;
        pass_work(child, obj);
        nextLink = ACTOR_NODE(child);
        child->node = sprite_node_take();
        child->node->sprite = child->sprite;
        child->node->chain = nextLink;
        child->node->layer = gWorld->affine.bits.affineNext--;
        for (i = 0; i < 11; i++)
        {
            node = sprite_node_alloc(child->posX, child->posY, child->posZ);
            nextLink->next = node;
            nextLink = node;
        }
        nextLink->next = NULL;
        child->state = anuboo_beam_grow;
        ownerPart = obj->target->part;
        obj->targetX = ownerPart->homeX;
        obj->targetY = ownerPart->homeY;
        obj->targetZ = ownerPart->homeZ;
        play_sound(0x10B, -1);
        obj->state = anuboo_beam_wait;
    }
}

/* Places the pictures between the hero and the front of the beam and turns them into its direction. Returns the
 * length of the whole way; once the beam has arrived (child is the hit actor) the value means nothing. */
s32 anuboo_beam_place(struct Actor *obj)
{
    struct Actor *partObj;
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
    struct OamAffineParams *matrix;
    s32 metric;
    s32 startX;
    s32 startY;
    s32 startH;
    s32 weight;

    partObj = &obj->part->body;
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
    offset_three_words_camera(&fromX, &fromY, &fromH, 0);
    offset_three_words_camera(&toX, &toY, &toH, 0);
    dx = fromX - toX;
    dy = fromY - toY;
    len = SQRT(dx * dx + dy * dy);
    cosScaled = DIV(dx << 8, len);
    sinScaled = DIV(dy << 8, len);
    partObj->u.dx = cosScaled;
    partObj->dy = sinScaled;
    matrix = OAM_AFFINE(obj->node->layer);
    matrix->pa = cosScaled;
    matrix->pb = sinScaled;
    matrix->pc = -sinScaled;
    matrix->pd = cosScaled;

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

        for (node = ACTOR_NODE(obj), weight = 1; node != NULL; node = node->next, weight += 2)
        {
            node->x = startX + DIV(ofsX * weight, 0x1A);
            node->y = startY + DIV(ofsY * weight, 0x1A);
            node->z = startH + DIV(ofsH * weight, 0x1A);
        }
    }
    else
    {
        s32 endX = partObj->targetX;
        s32 endY = partObj->targetY;
        s32 endH = partObj->targetZ;
        s32 stepX = (endX - startX) / 8;
        s32 stepY = (endY - startY) / 8;
        s32 stepH = (endH - startH) / 8;
        s32 chainLen;
        s32 grow;

        chainLen = SQRT(stepX * stepX + stepY * stepY + stepH * stepH);
        metric = chainLen << 3;
        grow = obj->u.dx;
        stepX *= grow;
        stepY *= grow;
        stepH *= grow;
        chainLen *= 13;
        for (node = ACTOR_NODE(obj), weight = 1; node != NULL; node = node->next, weight += 2)
        {
            node->x = startX + DIV(stepX * weight, chainLen);
            node->y = startY + DIV(stepY * weight, chainLen);
            node->z = startH + DIV(stepH * weight, chainLen);
        }
    }
    return metric;
}

/* On arrival, a second actor at the hero does the damage. */
void anuboo_beam_grow(struct Actor *obj)
{
    struct ActorPart *part;
    struct Actor *partObj;
    struct Actor *child;
    s32 metric;

    obj->u.dx += 0x280;
    metric = anuboo_beam_place(obj);
    if ((obj->u.dx << 1) < metric)
        return;
    part = obj->part;
    partObj = &part->body;
    child = obj_spawn(part, 0x40D9, part->body.targetX / 0x100, part->body.targetY / 0x100,
                      part->body.targetZ / 0x100, 0, 1);
    sprite_set_action(child, 1, 0, 0);
    child->drawGroup = 0xFF;
    child->flags.bits.noShadow = 1;
    child->mode.bits.side = SIDE_OUT;
    child->target = partObj->target;
    child->attack = partObj->attack;
    obj_list_push_arg(child, NULL);
    copy_part_flags(child, part);
    child->sprite->flags.bits.mode = ANIM_LOOP;
    child->state = anuboo_beam_hit;
    child->timer = 6;
    obj->child = child;
    obj->timer = 0x10;
    obj->state = anuboo_beam_shrink;
}

void anuboo_beam_shrink(struct Actor *obj)
{
    struct OamAffineParams *matrix;
    s32 cosScaled;
    s32 sinScaled;

    anuboo_beam_place(obj);
    if (--obj->timer <= 0x12)
    {
        cosScaled = DIV(obj->part->body.u.dx * 18, obj->timer);
        sinScaled = DIV(obj->part->body.dy * 18, obj->timer);
        matrix = OAM_AFFINE(obj->node->layer);
        matrix->pa = cosScaled;
        matrix->pb = sinScaled;
        matrix->pc = -sinScaled;
        matrix->pd = cosScaled;
        if (obj->timer == 1)
        {
            obj->part->body.timer = 0;
            obj_release(obj);
        }
    }
}

/* Jumping keeps the hero out of the beam. */
void anuboo_beam_hit(struct Actor *obj)
{
    if ((!obj->target->mode.bits.hurt) && obj->target->posZ == 0)
    {
        partner_link_update(obj, obj->target, 0xFF);
    }
    if (obj->timer-- <= 0)
    {
        if (obj->part->body.child == NULL)
        {
            obj->part->body.timer = 0;
        }
        obj_release(obj);
    }
}

/* Waits for the beam to end, then shoots again or stops. */
void anuboo_beam_wait(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        sound_stop_song(0x10B);
        sprite_set_action(obj, 0xD, 0, 0);
        if (--obj->work.beam.shots > 0)
        {
            obj->timer = 0xC;
            obj->state = anuboo_beam_again;
        }
        else
        {
            obj->state = anuboo_beam_end;
        }
    }
}

u32 anuboo_beam(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.beam.hero, obj);
    obj->work.beam.shots = 1;
    obj->state = anuboo_beam_start;
    return 1;
}

/* No Anuboo uses this one: walks to the middle, shows which hero it aims at and shoots two or three times. */
u32 anuboo_beam_series(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.beam.hero, obj);
    obj->work.beam.shots = (mt19937_next() & 1) + 2;
    obj->state = anuboo_beam_series_start;
    return 1;
}

void anuboo_beam_end(struct Actor *obj)
{
    sprite_set_action(obj, 0xE, 0, 0);
    obj->state = enemy_go_home_when_there;
}

void anuboo_beam_again(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        effect_spawn_at(0x105D, BASE_PX(obj), obj);
        obj->state = anuboo_beam_charge;
    }
}

void anuboo_beam_charge(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xB, 0, 0);
        obj->state = anuboo_beam_shoot;
    }
}

void anuboo_beam_start(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        effect_spawn_at(0x105D, BASE_PX(obj), obj);
        play_sound(0x10A, -1);
        obj->state = anuboo_beam_charge;
    }
}

void anuboo_beam_series_start(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        obj->state = anuboo_beam_series_walk;
    }
}

void anuboo_beam_series_walk(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        MOVE_TO(obj, 0x7000, 0x6800, obj->baseZ, 0x100);
        sprite_set_action(obj, 3, 0, 0);
        obj->state = anuboo_beam_series_arrive;
    }
}

void anuboo_beam_series_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work.beam.hero == 0)
        {
            sprite_set_action(obj, 4, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 7, 0, 0);
        }
        obj->state = anuboo_beam_series_point;
    }
}

void anuboo_beam_series_point(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.beam.hero == 0)
        {
            sprite_set_action(obj, 5, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 8, 0, 0);
        }
        obj->timer = 0x1E;
        obj->state = anuboo_beam_series_ready;
    }
}

void anuboo_beam_series_ready(struct Actor *obj)
{
    if (--obj->timer <= 0)
    {
        if (obj->work.beam.hero == 0)
        {
            sprite_set_action(obj, 6, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 9, 0, 0);
        }
        obj->state = anuboo_beam_start;
    }
}

void starkiss_kiss_blow(struct Actor *obj)
{
    struct Actor *child;

    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 7, 0, 0);
        effect_spawn_at(0x12AB, BASE_PX(obj), obj);
        child = obj_spawn(obj->part, 0x40F4, obj->baseX / 0x100 - 12, obj->baseY / 0x100 + 2,
                          obj->baseZ / 0x100 + 16, obj->sprite->oam.bits.flipX, 1);
        obj->child = child;
        obj_child_flags(obj, child, 1);
        child->handler68 = actor_end_attack;
        share_attack(child, obj);
        obj_list_push_default(child);
        child->handlers[0] = kiss_touch;
        child->handlers[1] = kiss_hit_by_jump;
        child->drawGroup = obj->drawGroup;
        child->timer = 0;
        child->work.curve.path = obj->work.curve.path;
        child->state = kiss_start;
        play_sound(0x11C, -1);
        obj->state = starkiss_kiss_end;
    }
}

extern s16 gKissPathPoints[][2];
extern const s16 gKissPathOffsets[][4][2];
extern const s16 gKissPathSpeeds[];
extern const u8 gHeapTagKissPath[];

/* From the Starkiss through four points around the hero. */
void kiss_start(struct Actor *obj)
{
    s32 i;

    gActorSplinePath = clear_anim_record(heap_alloc2(sizeof(struct SplinePath), 0, gHeapTagKissPath, 0));
    gKissPathPoints[0][0] = obj->baseX / 0x100;
    gKissPathPoints[0][1] = obj->baseY / 0x100;
    for (i = 1; i <= 4; i++)
    {
        gKissPathPoints[i][0] =
            obj->target->part->homeX / 0x100 + gKissPathOffsets[obj->work.curve.path][i - 1][0];
        gKissPathPoints[i][1] =
            obj->target->part->homeY / 0x100 + gKissPathOffsets[obj->work.curve.path][i - 1][1];
    }
    init_anim_record(gActorSplinePath, gKissPathPoints, 5, gKissPathSpeeds[obj->work.curve.path]);
    obj->state = kiss_fly;
}

extern s32 gKissPathX;
extern s32 gKissPathY;

void kiss_fly(struct Actor *obj)
{
    s32 screen[3];

    if (poll_spline_path(gActorSplinePath, &gKissPathX, &gKissPathY) == 1)
    {
        obj->posX = gKissPathX;
        obj->posY = gKissPathY;
        screen[0] = gKissPathX / 0x100;
        screen[1] = gKissPathY / 0x100;
        screen[2] = obj->posZ / 0x100;
        offset_three_words_camera(&screen[0], &screen[1], &screen[2], 0);
    }
    else
    {
        heap_free_b(gActorSplinePath);
        obj_release(obj);
    }
}

s32 kiss_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 contact = jump_contact_check(obj);

    if (contact != 0)
    {
        return contact;
    }
    obj->state = kiss_burst;
    sound_stop_song(0x11C);
    return 0;
}

s32 kiss_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    partner_link_update(obj, obj->target, 0xFF);
    obj->state = kiss_burst_on_hero;
    sound_stop_song(0x11C);
    return 0;
}

void starkiss_kiss_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        play_sound(0xD8, -1);
        sprite_set_action(obj, 8, 0, 0);
        obj->state = enemy_go_home_when_there;
    }
}

u32 starkiss_kiss(struct Actor *obj)
{
    SET_ATTACKED_HERO(obj->work.curve.hero, obj);
    obj->work.curve.path = mt19937_next() % 3;
    obj->state = starkiss_kiss_start;
    return 1;
}

void kiss_burst(struct Actor *obj)
{
    effect_spawn_at(0x12CD, BASE_PX(obj), obj);
    heap_free_b(gActorSplinePath);
    obj_release(obj);
}

void kiss_burst_on_hero(struct Actor *obj)
{
    effect_spawn_at(0x12CD, BASE_PX(obj), obj);
    obj->state = NULL;
    heap_free_b(gActorSplinePath);
    obj_release(obj);
}

void starkiss_kiss_start(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 2, 0, 0);
        effect_spawn_at(0x12A3, BASE_PX(obj), obj);
        obj->state = starkiss_kiss_walk;
    }
}

void starkiss_kiss_walk(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 3, 0, 0);
        MOVE_TO(obj, 0x6000, 0x6800, obj->baseZ, 0x200);
        obj->state = starkiss_kiss_show_hero;
    }
}

void starkiss_kiss_show_hero(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work.curve.hero == 0)
        {
            sprite_set_action(obj, 4, 0, 0);
        }
        else
        {
            sprite_set_action(obj, 5, 0, 0);
        }
        obj->timer = 1;
        obj->state = starkiss_kiss_pucker;
    }
}

void starkiss_kiss_pucker(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer <= 0)
        {
            sprite_set_action(obj, 6, 0, 0);
            play_sound(0xAE, -1);
            obj->state = starkiss_kiss_blow;
        }
    }
}

void sand_fish_approach(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        struct Actor *target = obj->target;

        MOVE_TO(obj, target->part->homeX + 0x2000, target->part->homeY + 0x100, obj->baseZ, 0x100);
        sprite_set_action(obj, 4, 0, 0);
        if (obj->work.pick.variant == 0)
        {
            play_sound(0x58, -1);
        }
        else
        {
            play_sound(0x58, -1);
        }
        obj->state = sand_fish_arrive;
    }
}

/* The leaping fish is an actor of its own; until it lands, the ripple waits off the screen. */
void sand_fish_emerge(struct Actor *obj)
{
    struct Actor *child;
    s32 deltaX;
    s32 deltaY;
    s32 frames;
    s32 curve;

    if (obj->sprite->flags.bits.animDone)
    {
        if (obj->work.pick.variant == 0)
        {
            effect_spawn_at(0x1296, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100, obj);
            child = obj_spawn(obj->part, 0x40F8, BASE_PX(obj), obj->sprite->oam.bits.flipX, 1);
            obj->child = child;
            obj_child_flags(obj, child, 1);
            child->handler68 = actor_end_attack;
            share_attack(child, obj);
            obj_list_push_default(child);
            child->handlers[2] = sand_cheep_hit_by_hammer;
            child->drawGroup = obj->drawGroup;
            child->posZ = obj->posZ + 0x800;
            child->baseZ = child->posZ;
            /* fly 64 px to the left, starting from its whole-pixel position */
            child->targetX = child->baseX - 0x4000;
            child->targetY = child->baseY;
            child->targetZ = child->baseZ;
            ARC_FROM_BASE(child);
            deltaX = child->targetX - (child->u.dx << 8);
            deltaY = child->targetY - (child->dy << 8);
            frames = SQRT(deltaX * deltaX + deltaY * deltaY) / 0x133;
            /* height = 0x3000 - curve * (t - frames / 2)^2 (sand_cheep_leap_fly) */
            curve = 0x3000 / ((frames / 2) * (frames / 2));
            if (curve == 1)
                curve = 2;
            child->work.arc.curve = -curve;
            child->work.arc.frames = frames;
            child->work.arc.dx = deltaX;
            child->work.arc.dy = deltaY;
            child->timer = 0;
            child->state = sand_cheep_leap_fly;
            /* spin speed: a quarter turn over the flight */
            child->targetZ = 0x4000 / frames;
            /* hide off the map until the child has landed */
            obj->targetX = obj->posX - 0x4000;
            obj->targetY = obj->posY;
            obj->posX = 0x10000;
            obj->baseX = 0x10000;
            obj->posY = 0x10000;
            obj->baseY = 0x10000;
            obj->state = sand_cheep_leap_land;
            play_sound(0x57, -1);
        }
        else
        {
            effect_spawn_at(0x129B, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100, obj);
            sprite_set_action(obj, 8, 0, 0);
            obj->state = sharkbone_bite_open;
            play_sound(0x38, -1);
        }
    }
}

void sand_cheep_leap_fly(struct Actor *obj)
{
    obj->sprite->rotation += obj->targetZ;
    FLY_ARC(obj, 0x3000);
    if (obj->timer > obj->work.arc.frames)
    {
        play_sound(0x45, -1);
        obj_list_remove(obj);
        obj_release(obj);
    }
}

s32 sand_cheep_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 status = hammer_contact_check(obj, partner, kind);

    if (status != 0)
    {
        return status;
    }
    resolve_contact_action(partner, obj, obj->posX / 0x100, obj->posZ / 0x100,
                           HIT_BY(partner) | HIT_HAMMER | HIT_COUNTER);
    sprite_set_action(obj, 1, 0, 0);
    obj->targetX = 0x1E;
    obj->state = sand_cheep_hit_wait;
    return 0;
}

void sharkbone_bite_open(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xA, 0, 0);
        obj->timer = 3;
        obj->state = sharkbone_bite_snap;
    }
}

void sand_cheep_leap_land(struct Actor *obj)
{
    if (obj->child == NULL)
    {
        obj->baseX = obj->posX = obj->targetX;
        obj->baseY = obj->posY = obj->targetY;
        effect_spawn_at(0x1296, obj->baseX / 0x100, obj->baseY / 0x100 + 2, obj->baseZ / 0x100, obj);
        sprite_set_action(obj, 6, 0, 0);
        obj->state = sand_cheep_leap_sink;
    }
}

void sand_fish_arrive(struct Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        sprite_set_action(obj, 5, 0, 0);
        obj->state = sand_fish_emerge;
    }
}

u32 sharkbone_bite(struct Actor *obj)
{
    obj->work.pick.variant = 1;
    obj->state = sand_fish_start;
    return 1;
}

u32 sand_cheep_leap(struct Actor *obj)
{
    obj->work.pick.variant = 0;
    obj->state = sand_fish_start;
    return 1;
}

/* Defeated, or it falls on along its arc. */
void sand_cheep_hit_wait(struct Actor *obj)
{
    if (--obj->targetX <= 0)
    {
        struct Actor *sub = &obj->part->body;

        sub->handler68 = actor_end_attack;
        sub->attack = obj->attack;
        obj->attack = NULL;
        if (sub->part->hp != 0)
        {
            sprite_set_action(obj, 0, 0, 0);
            obj->state = sand_cheep_leap_fly;
        }
        else
        {
            enemy_defeat(sub);
            obj_release(obj);
        }
    }
}

void sharkbone_bite_snap(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer <= 0)
        {
            sprite_set_action(obj, 0xB, 0, 0);
            actor_spawn_hitbox(obj, 0x1471);
            obj->handlers[1] = sharkbone_hit_by_jump;
            play_sound(0x83, -1);
            obj->state = sharkbone_bite_hold;
        }
    }
}

void sand_cheep_leap_sink(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 7, 0, 0);
        obj->state = sand_cheep_leap_swim_off;
    }
}

void sand_fish_start(struct Actor *obj)
{
    if (is_state_busy() == 0)
    {
        sprite_set_action(obj, 3, 0, 0);
        obj->state = sand_fish_approach;
    }
}

s32 sharkbone_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 kind)
{
    u32 result = enemy_hit_by_jump(obj, partner, kind);

    if (result == 0)
    {
        obj->state = sharkbone_hit_wait;
        obj->targetX = 0x10;
    }
    return result;
}

void sharkbone_bite_hold(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0xC, 0, 0);
        actor_spawn_hitbox(obj, 0x1485);
        obj->handlers[1] = sharkbone_hit_by_jump;
        obj->timer = 3;
        obj->state = sharkbone_bite_close;
    }
}

void sand_cheep_leap_swim_off(struct Actor *obj)
{
    obj->posX -= 0x200;
    if (obj->posX / 0x100 < -0x20)
    {
        obj->posX = 0x10000;
        obj->state = enemy_go_home_when_there;
    }
}

void sharkbone_hit_wait(struct Actor *obj)
{
    if (--obj->targetX <= 0)
    {
        PLAY_ONCE(obj, 1);
        obj->state = sharkbone_bite_end;
    }
}

void sharkbone_bite_end(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = enemy_go_home;
    }
}

void sharkbone_bite_close(struct Actor *obj)
{
    if (obj->sprite->flags.bits.animDone)
    {
        if (--obj->timer <= 0)
        {
            sprite_set_action(obj, 0xD, 0, 0);
            obj->state = sharkbone_bite_end;
        }
    }
}
