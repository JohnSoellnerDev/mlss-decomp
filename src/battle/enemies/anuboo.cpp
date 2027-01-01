/* Attacks of the Anuboo: a beam from its eyes. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/anuboo.h"
#include "battle/enemies/beam.h"
#include "battle/enemies/unpacking.h"
#include "effect/battle_effects.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/party.h"
#include "struct/sprite_node.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

Actor *gEffectFollower; /* of the enemies whose attack has a hitbox of its own */

enum BeamWork
{
    BEAM_HERO, /* PARTY_* of the hero it attacks */
    BEAM_SHOTS /* still to come */
};

#define SPRITE_ANUBOO_BEAM 0x40D9

/* A circle of light that shrinks around it, before each beam */
#define EFFECT_ANUBOO_GATHERS_LIGHT 0x105D

/* Black as a shadow, it can take the shape of the hero it aims at. */
enum AnubooAction
{
    ANUBOO_BOBS = 2,
    ANUBOO_GLIDES = 3,
    ANUBOO_BECOMES_MARIO = 4,
    ANUBOO_IS_MARIO = 5,
    ANUBOO_MARIO_ENDS = 6, /* turns into itself again */

    ANUBOO_BECOMES_LUIGI = 7,
    ANUBOO_IS_LUIGI = 8,
    ANUBOO_LUIGI_ENDS = 9,

    ANUBOO_AIMS = 10,
    ANUBOO_EYES_FLASH = 11,
    ANUBOO_SHOOTS = 12,
    ANUBOO_STOPS_SHOOTING = 13,
    ANUBOO_STANDS_AFTER_BEAM = 14
};

static void anuboo_beam_grow(Actor *obj);
static void anuboo_beam_shrink(Actor *obj);
static void anuboo_beam_series_start(Actor *obj);
static void anuboo_beam_series_walk(Actor *obj);
static void anuboo_beam_series_arrive(Actor *obj);
static void anuboo_beam_series_point(Actor *obj);
static void anuboo_beam_series_ready(Actor *obj);

static void anuboo_beam_start(Actor *obj);
static void anuboo_beam_charge(Actor *obj);
static void anuboo_beam_wait(Actor *obj);
static void anuboo_beam_again(Actor *obj);
static void anuboo_beam_end(Actor *obj);
static void anuboo_beam_hit(Actor *obj);

/* The beam: a head and 12 pictures on the line from the Anuboo to the hero. */
static void anuboo_beam_shoot(Actor *obj)
{
    SpriteNode *nextLink;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, ANUBOO_SHOOTS, SAME_SPRITE, 0);
        Actor *child =
            actor_spawn(obj->part, SPRITE_ANUBOO_BEAM, obj->pos.x / ONE_PIXEL - 8, obj->pos.y / ONE_PIXEL,
                        obj->pos.z / ONE_PIXEL + 24, obj->sprite->flipX, 1);
        obj->child = child;

        child->dx = 0;
        child->noShadow = 1;
        child->targetX = child->baseX;
        child->targetY = child->baseY;
        child->targetZ = child->baseZ;
        child->drawGroup = 0;
        child->side = SIDE_OUT;
        child->target = obj->target;

        /* the attack's own values go on with it (Actor.work) */
        child->work[0] = obj->work[0];
        child->work[1] = obj->work[1];
        child->work[2] = obj->work[2];
        child->work[3] = obj->work[3];

        nextLink = &child->pos;
        child->node = draw_node_take();
        child->node->sprite = child->sprite;
        child->node->chain = nextLink;
        child->node->layer = gWorld->affineNext--;

        SpriteNode *nextLink = &child->pos;
        s32 i;

        for (i = 0; i < 11; i++)
        {
            nextLink->next = sprite_node_alloc(child->pos.x, child->pos.y, child->pos.z);
            nextLink = nextLink->next;
        }

        nextLink->next = NULL;
        child->state = anuboo_beam_grow;

        ActorPart *heroPart = obj->target->part;
        obj->targetX = heroPart->homeX;
        obj->targetY = heroPart->homeY;
        obj->targetZ = heroPart->homeZ;
        play_sound(SE_ENERGY_SHOT, -1);
        obj->state = anuboo_beam_wait;
    }
}

/* Places the pictures between the hero and the front of the beam and turns them into its direction. Returns
 * the length of the whole way; once the beam has arrived (child is the hit actor) the value means nothing. */
static s32 anuboo_beam_place(Actor *obj)
{
    s32 length;

    /* Lays the nodes between the start and the front of the beam and turns the sprite that way. length
     * becomes the whole length while the beam still grows; once it has arrived (child is the hit actor) it is
     * not set. */
    SpriteNode *node;
    s32 toX, toY;
    s32 toH;
    s32 odd;

    Actor *tmpl = &obj->part->body;
    s32 fromX = obj->targetX / ONE_PIXEL;
    s32 fromY = obj->targetY / ONE_PIXEL;
    s32 fromH = obj->targetZ / ONE_PIXEL;

    /* the beam ends at the hit actor, or else at the aim point */
    if (obj->child != NULL)
    {
        toX = obj->child->baseX / ONE_PIXEL;
        toY = obj->child->baseY / ONE_PIXEL;
        toH = obj->child->baseZ / ONE_PIXEL;
    }
    else
    {
        toX = tmpl->targetX / ONE_PIXEL;
        toY = tmpl->targetY / ONE_PIXEL;
        toH = tmpl->targetZ / ONE_PIXEL;
    }

    /* the direction is worked out on the screen */
    world_to_screen(&fromX, &fromY, &fromH, 0);
    world_to_screen(&toX, &toY, &toH, 0);
    s32 dx = fromX - toX;
    s32 dy = fromY - toY;
    s32 len = gSqrt(dx * dx + dy * dy);
    s32 cosScaled = DIV(dx << 8, len);
    s32 sinScaled = DIV(dy << 8, len);

    /* the direction is kept as cosine and sine */
    tmpl->dx = cosScaled;
    tmpl->dy = sinScaled;

    /* the sprite turns to that direction */
    OamAffineParams *affine = &gSys.affine[gSys.oamBank][obj->node->layer];
    affine->pa = cosScaled;
    affine->pb = sinScaled;
    affine->pc = -sinScaled;
    affine->pd = cosScaled;

    /* the beam starts at the anuboo's target point */
    s32 startX = obj->targetX;
    s32 startY = obj->targetY;
    s32 startH = obj->targetZ;

    /* with a hit actor, the pictures are spread evenly to it */
    if (obj->child != NULL)
    {
        s32 endX = obj->child->baseX;
        s32 endY = obj->child->baseY;
        s32 endH = obj->child->baseZ;
        s32 ofsX = endX - startX;
        s32 ofsY = endY - startY;
        s32 ofsH = endH - startH;

        for (node = &obj->pos, odd = 1; node != NULL; node = node->next, odd += 2)
        {
            node->x = startX + DIV(ofsX * odd, 26);
            node->y = startY + DIV(ofsY * odd, 26);
            node->z = startH + DIV(ofsH * odd, 26);
        }
    }
    else
    {
        /* no hit: the beam grows toward the end point */
        s32 endX = tmpl->targetX;
        s32 endY = tmpl->targetY;
        s32 endH = tmpl->targetZ;
        s32 stepX = (endX - startX) / 8;
        s32 stepY = (endY - startY) / 8;
        s32 stepH = (endH - startH) / 8;

        s32 dist = gSqrt(stepX * stepX + stepY * stepY + stepH * stepH);
        length = dist << 3;
        s32 speed = obj->dx;
        stepX *= speed;
        stepY *= speed;
        stepH *= speed;
        dist *= 13;

        /* the pictures spread out along the way, as far as the beam has grown */
        for (node = &obj->pos, odd = 1; node != NULL; node = node->next, odd += 2)
        {
            node->x = startX + DIV(stepX * odd, dist);
            node->y = startY + DIV(stepY * odd, dist);
            node->z = startH + DIV(stepH * odd, dist);
        }
    }

    return length;
}

/* On arrival, a second actor at the hero does the damage. */
static void anuboo_beam_grow(Actor *obj)
{
    obj->dx += 0x280;

    s32 length = anuboo_beam_place(obj);
    if ((obj->dx << 1) >= length)
    {
        /* The beam has arrived: what burns the hero stands at its front for a while. */
        ActorPart *part = obj->part;
        Actor *owner = &part->body;
        Actor *flame = actor_spawn(part, SPRITE_ANUBOO_BEAM, owner->targetX / ONE_PIXEL,
                                   owner->targetY / ONE_PIXEL, owner->targetZ / ONE_PIXEL, 0, 1);

        sprite_set_action(flame, BEAM_HITS_GROUND, SAME_SPRITE, 0);
        flame->drawGroup = -1;
        flame->noShadow = 1;
        flame->side = SIDE_OUT;
        flame->target = owner->target;
        flame->attack = owner->attack;

        contact_list_add(flame, NULL);
        flame->hitOnce = owner->hitOnce;
        flame->skipHurt = owner->skipHurt;
        flame->sprite->endMode = ANIM_LOOP;
        flame->state = anuboo_beam_hit;
        flame->timer = 6;

        obj->child = flame;
        obj->timer = 16;
        obj->state = anuboo_beam_shrink;
    }
}

static void anuboo_beam_shrink(Actor *obj)
{
    anuboo_beam_place(obj);

    if (--obj->timer <= 18)
    {
        s32 cosScaled = DIV(obj->part->body.dx * 18, obj->timer);
        s32 sinScaled = DIV(obj->part->body.dy * 18, obj->timer);
        OamAffineParams *affine = &gSys.affine[gSys.oamBank][obj->node->layer];

        affine->pa = cosScaled;
        affine->pb = sinScaled;
        affine->pc = -sinScaled;
        affine->pd = cosScaled;

        if (obj->timer == 1)
        {
            obj->part->body.timer = 0;
            actor_release(obj);
        }
    }
}

/* No Anuboo uses this one: glides to the middle, shows which hero it aims at and shoots two or three
 * times. */
u32 anuboo_beam_series(Actor *obj)
{
    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[BEAM_HERO] = PARTY_MARIO;
    else
        obj->work[BEAM_HERO] = PARTY_LUIGI;

    obj->work[BEAM_SHOTS] = (mt19937_next() & 1) + 2;
    obj->state = anuboo_beam_series_start;
    return 1;
}

static void anuboo_beam_series_start(Actor *obj)
{
    if (is_unpacking() == 0)
    {
        sprite_set_action(obj, ANUBOO_BOBS, SAME_SPRITE, 0);
        obj->state = anuboo_beam_series_walk;
    }
}

static void anuboo_beam_series_walk(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        obj->targetX = 112 * ONE_PIXEL;
        obj->targetY = 104 * ONE_PIXEL;
        obj->targetZ = obj->baseZ;
        obj->arrived = 1;
        obj->motionSpeed = 0x100;
        obj->motionStart = 0;
        start_motion(obj);
        sprite_set_action(obj, ANUBOO_GLIDES, SAME_SPRITE, 0);
        obj->state = anuboo_beam_series_arrive;
    }
}

static void anuboo_beam_series_arrive(Actor *obj)
{
    if (obj->motionLeft == 0)
    {
        if (obj->work[BEAM_HERO] == PARTY_MARIO)
            sprite_set_action(obj, ANUBOO_BECOMES_MARIO, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, ANUBOO_BECOMES_LUIGI, SAME_SPRITE, 0);

        obj->state = anuboo_beam_series_point;
    }
}

static void anuboo_beam_series_point(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        if (obj->work[BEAM_HERO] == PARTY_MARIO)
            sprite_set_action(obj, ANUBOO_IS_MARIO, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, ANUBOO_IS_LUIGI, SAME_SPRITE, 0);

        obj->timer = 30;
        obj->state = anuboo_beam_series_ready;
    }
}

static void anuboo_beam_series_ready(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        if (obj->work[BEAM_HERO] == PARTY_MARIO)
            sprite_set_action(obj, ANUBOO_MARIO_ENDS, SAME_SPRITE, 0);
        else
            sprite_set_action(obj, ANUBOO_LUIGI_ENDS, SAME_SPRITE, 0);

        obj->state = anuboo_beam_start;
    }
}

bool anuboo_beam(Actor *obj)
{
    if (obj->target->part->id == PART_ID_MARIO)
        obj->work[BEAM_HERO] = PARTY_MARIO;
    else
        obj->work[BEAM_HERO] = PARTY_LUIGI;

    obj->work[BEAM_SHOTS] = 1;
    obj->state = anuboo_beam_start;
    return true;
}

static void anuboo_beam_start(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, ANUBOO_AIMS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_ANUBOO_GATHERS_LIGHT, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        play_sound(SE_COUNT_DOWN, -1);
        obj->state = anuboo_beam_charge;
    }
}

static void anuboo_beam_charge(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, ANUBOO_EYES_FLASH, SAME_SPRITE, 0);
        obj->state = anuboo_beam_shoot;
    }
}

/* Waits for the beam to end, then shoots again or stops. */
static void anuboo_beam_wait(Actor *obj)
{
    if (obj->child == NULL)
    {
        sound_stop_song(SE_ENERGY_SHOT);
        sprite_set_action(obj, ANUBOO_STOPS_SHOOTING, SAME_SPRITE, 0);

        if (--obj->work[BEAM_SHOTS] > 0)
        {
            obj->timer = 12;
            obj->state = anuboo_beam_again;
        }
        else
        {
            obj->state = anuboo_beam_end;
        }
    }
}

static void anuboo_beam_again(Actor *obj)
{
    if (--obj->timer <= 0)
    {
        sprite_set_action(obj, ANUBOO_AIMS, SAME_SPRITE, 0);
        effect_spawn_at(EFFECT_ANUBOO_GATHERS_LIGHT, obj->baseX / ONE_PIXEL, obj->baseY / ONE_PIXEL,
                        obj->baseZ / ONE_PIXEL, obj);
        obj->state = anuboo_beam_charge;
    }
}

static void anuboo_beam_end(Actor *obj)
{
    sprite_set_action(obj, ANUBOO_STANDS_AFTER_BEAM, SAME_SPRITE, 0);
    obj->state = enemy_go_home_when_there;
}

/* Jumping keeps the hero out of the beam. */
static void anuboo_beam_hit(Actor *obj)
{
    if (!obj->target->hurt && obj->target->pos.z == 0)
        enemy_attack_hit(obj, obj->target, FACE_UNKNOWN);

    if (obj->timer-- <= 0)
    {
        if (obj->part->body.child == NULL)
            obj->part->body.timer = 0;

        actor_release(obj);
    }
}
