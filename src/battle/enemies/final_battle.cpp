/* The two attacks of the final battle in which something circles, both by a script: Cackletta's soul swings
 * its two fists round on long arms, and its left arm makes two flames circle around the heroes. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/cackletta_soul.h"
#include "battle/enemies/final_battle.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/map_units.h"
#include "struct/sound_ids.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "system/ram_routines.h"
#include "system/sound.h"

enum ScriptWork
{
    SCRIPT_SKIP,
    SCRIPT_POS = 3
};

enum FinalBattleSprite
{
    SPRITE_SOUL_FLAME = 0x4034 /* a flame */
};

enum FinalBattleEffect
{
    EFFECT_SOUL_ARMS_BACK = 0x2AB7,     /* the map shakes */
    EFFECT_SOUL_FLAMES_CHARGE = 0x2AC7, /* dark, with a circle of light; the map shakes */
    EFFECT_SOUL_FLAME_HITS = 0x2ADB
};

/* How high the two fists of a swing are (gSoulFistScript) */
enum SoulFistHeights
{
    FISTS_LOW = 1,
    FISTS_SECOND_HIGH = 2,
    FISTS_FIRST_HIGH = 3,
    FISTS_HIGH = 4
};

/* The ellipse the fists swing on: half its width in pixels, and its height in 256ths of the width */
#define ELLIPSE_RADIUS 160

#define ELLIPSE_HEIGHT 0x8C

/* The angles at which the two fists come to it */
#define FIRST_FIST_ANGLE 0xD8

#define SECOND_FIST_ANGLE 0x28

/* Swings as pairs of speed (its sign is the direction) and, for the fists, how high they are; 0 ends
 * a row. */
s8 gSoulFistScript[] = {
#include "data/battle/enemies/final_battle/gSoulFistScript.inc"
};

s8 gSoulFlameScript[] = {
#include "data/battle/enemies/final_battle/gSoulFlameScript.inc"
};

static void soul_fists_rise(Actor *obj);
static void soul_fists_swing(Actor *obj);
static void soul_fists_draw_in(Actor *obj);
static void chain_links_place(Actor *obj);

static void soul_flames_start(Actor *obj);
static void soul_flames_circle(Actor *obj);
static void soul_flames_fly_off(Actor *obj);
static void soul_flames_follow(Actor *obj);
static void soul_fists_charge(Actor *obj);
static void soul_flames_charge(Actor *obj);
static void soul_fists_arrive(Actor *obj);
static void soul_fists_end(Actor *obj);
static void soul_flames_end(Actor *obj);
static s32 soul_flames_touch(Actor *obj, Actor *hero, s32 face);

/* The two fists, and one more actor for the lumps both arms are made of, the links: a list of nine points and
 * its child for the tenth. */
static void soul_fists_create(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        SpriteNode *node;

        sprite_set_action(obj, SOUL_WITHOUT_ARMS, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;
        Actor *child = actor_spawn_child(obj, SPRITE_SOUL_LEFT_HAND, NULL);
        child->shadow = 2;
        child->flatShadow = 1;
        child->state = soul_fists_rise;

        child = actor_spawn_child(child, SPRITE_SOUL_RIGHT_HAND, NULL);
        child->shadow = 2;
        child->flatShadow = 1;

        child = actor_spawn_child(child, SPRITE_SOUL_ARM_PART, NULL);
        child->shadow = 2;
        child->flatShadow = 1;
        contact_list_add_enemy(child);

        SpriteNode *link = &child->pos;
        child->node = draw_node_take();
        child->node->sprite = child->sprite;
        child->node->chain = link;

        for (s32 i = 0; i < 8; i++)
        {
            node = sprite_node_alloc(child->pos.x, child->pos.y, child->pos.z);
            link->next = node;
            link = node;
        }

        node->next = NULL;
        child->state = chain_links_place;

        child = actor_spawn_child(child, SPRITE_SOUL_ARM_PART, NULL);
        child->shadow = 2;
        child->flatShadow = 1;
        contact_list_add_enemy(child);
        play_sound(SE_APPARITION, -1);
        obj->state = NULL;
    }
}

/* ==========================================================================
 * The soul fists: rising, swinging and drawing in
 * ========================================================================== */

static void soul_fists_rise(Actor *obj)
{
    path_set_end(obj,
                 obj->part->body.baseX / ONE_PIXEL -
                     (gCosineTable[FIRST_FIST_ANGLE & 0xFF] / 64 * ELLIPSE_RADIUS) / 256,
                 obj->part->body.baseY / ONE_PIXEL -
                     ((gSineTable[FIRST_FIST_ANGLE & 0xFF] / 64 * ELLIPSE_RADIUS) / 256) * ELLIPSE_HEIGHT /
                         256,
                 60, Q8(1.0));

    path_set_end(obj->child,
                 obj->part->body.baseX / ONE_PIXEL -
                     (gCosineTable[SECOND_FIST_ANGLE & 0xFF] / 64 * ELLIPSE_RADIUS) / 256,
                 obj->part->body.baseY / ONE_PIXEL -
                     ((gSineTable[SECOND_FIST_ANGLE & 0xFF] / 64 * ELLIPSE_RADIUS) / 256) * ELLIPSE_HEIGHT /
                         256,
                 60, Q8(1.0));

    path_set_speed(obj, Q8(2.0));
    path_set_speed(obj->child, Q8(2.0));
    obj->state = soul_fists_arrive;
}

/* How high a fist is in this step of the script. `second` and `first`: the height if only that one is up. */
static s32 soul_fist_height(Actor *obj, s32 second, s32 first)
{
    s32 height;

    switch (gSoulFistScript[obj->work[SCRIPT_POS] + 1])
    {
    case FISTS_LOW:
        height = 0;
        break;
    case FISTS_SECOND_HIGH:
        height = second;
        break;
    case FISTS_FIRST_HIGH:
        height = first;
        break;
    case FISTS_HIGH:
        height = 80;
        break;
    }

    return height;
}

/* The fists come to the angles at which the swings start, a fifth of the way each frame. Then u.dx is the
 * angle where a swing ends, dy its speed, targetY the speed right now. */
static void soul_fists_wind_up(Actor *obj)
{
    Actor *owner = &obj->part->body;

    obj->targetX = (obj->targetX * 204 + 0xC000 * 52) / 256;
    obj->pos.x = owner->baseX - gCosineTable[(obj->targetX / 256) & 0xFF] / 64 * ELLIPSE_RADIUS;
    obj->pos.y = owner->baseY -
                 (gSineTable[(obj->targetX / 256) & 0xFF] / 64 * (ELLIPSE_RADIUS * ELLIPSE_HEIGHT)) / 256;

    /* the second fist goes to its own angle, on the other side */
    obj->child->targetX = (obj->child->targetX * 204 + 0x4000 * 52) / 256;
    obj->child->pos.x = owner->baseX - gCosineTable[(obj->child->targetX / 256) & 0xFF] / 64 * ELLIPSE_RADIUS;
    obj->child->pos.y =
        owner->baseY -
        (gSineTable[(obj->child->targetX / 256) & 0xFF] / 64 * (ELLIPSE_RADIUS * ELLIPSE_HEIGHT)) / 256;

    /* the fists keep moving until their path is done */
    if (path_advance(obj))
        return;

    s32 pos = 0;

    /* the script skips the rows that were played before */
    for (s32 count = obj->work[SCRIPT_SKIP]; count > 0; count--)
    {
        while (gSoulFistScript[pos++] != 0)
            ;
    }

    /* the fists take the next row of the script */
    obj->work[SCRIPT_POS] = pos;
    obj->targetY = 0;

    /* How high the first fist flies */
    obj->dh = soul_fist_height(obj, 0, 80);
    obj->child->dh = soul_fist_height(obj, 80, 0);
    obj->dy = gSoulFistScript[obj->work[SCRIPT_POS]] << 4;
    obj->work[SCRIPT_POS] += 2;

    /* the direction of the swing decides where it ends */
    if (obj->dy < 0)
    {
        u8 angle = obj->targetX / 256;

        obj->dx = angle <= 192 ? -64 : 192;
    }
    else
    {
        u8 angle = obj->targetX / 256;

        obj->dx = angle >= 192 ? 448 : 192;
    }

    obj->state = soul_fists_swing;
}

/* A swing goes half or all the way round, and each fist low enough to hit or high enough to miss. The head
 * looks up or down as a warning. */
static void soul_fists_swing(Actor *obj)
{
    Actor *owner = &obj->part->body;
    s32 speed = obj->targetY * 31;
    ActorPart *head;

    /* the speed of the swing changes each frame */
    speed = (obj->dy + speed) * 8;
    obj->targetY = speed / 256;
    u16 angle = obj->targetX;
    obj->targetX += obj->targetY;

    /* the fist crosses the middle of the circle: a knock */
    s16 offset = obj->targetX - 0x2000;
    s16 oldOffset = angle - 0x2000;
    if ((offset < 0 && oldOffset > 0) || (offset > 0 && oldOffset < 0))
        play_sound(SE_KNOCK, -1);

    /* the head is the main part of the boss */
    for (head = obj->part; !(head->tmpl->status & IS_MAIN_PART); head = head->link)
        ;

    angle = obj->targetX;
    if (angle > 0 && angle < 0x5800 && obj->dy < 0)
    {
        if (obj->dh < 30)
        {
            if (head->body.sprite->anim != SOUL_LOOKS_DOWN)
                sprite_set_action(&head->body, SOUL_LOOKS_DOWN, SAME_SPRITE, 0);
        }
        else if (head->body.sprite->anim != SOUL_LOOKS_UP)
        {
            sprite_set_action(&head->body, SOUL_LOOKS_UP, SAME_SPRITE, 0);
        }
    }

    if (angle > 0x2800 && angle < 0x8000 && obj->dy > 0)
    {
        if (obj->child->dh < 30)
        {
            if (head->body.sprite->anim != SOUL_LOOKS_DOWN)
                sprite_set_action(&head->body, SOUL_LOOKS_DOWN, SAME_SPRITE, 0);
        }
        else if (head->body.sprite->anim != SOUL_LOOKS_UP)
        {
            sprite_set_action(&head->body, SOUL_LOOKS_UP, SAME_SPRITE, 0);
        }
    }

    if (angle > 0xA800 && obj->dy > 0)
    {
        if (obj->dh < 30)
        {
            if (head->body.sprite->anim != SOUL_LOOKS_DOWN)
                sprite_set_action(&head->body, SOUL_LOOKS_DOWN, SAME_SPRITE, 0);
        }
        else if (head->body.sprite->anim != SOUL_LOOKS_UP)
        {
            sprite_set_action(&head->body, SOUL_LOOKS_UP, SAME_SPRITE, 0);
        }
    }

    if (angle > 0x8000 && angle < 0xE800 && obj->dy < 0)
    {
        if (obj->child->dh < 30)
        {
            if (head->body.sprite->anim != SOUL_LOOKS_DOWN)
                sprite_set_action(&head->body, SOUL_LOOKS_DOWN, SAME_SPRITE, 0);
        }
        else if (head->body.sprite->anim != SOUL_LOOKS_UP)
        {
            sprite_set_action(&head->body, SOUL_LOOKS_UP, SAME_SPRITE, 0);
        }
    }

    /* the fist is placed on its ellipse around the owner */
    obj->pos.x = owner->baseX - gCosineTable[(obj->targetX / 256) & 0xFF] / 64 * ELLIPSE_RADIUS;
    obj->pos.y = owner->baseY -
                 (gSineTable[(obj->targetX / 256) & 0xFF] / 64 * (ELLIPSE_RADIUS * ELLIPSE_HEIGHT)) / 256;
    obj->pos.z = (obj->pos.z * 243 + obj->dh * (13 * ONE_PIXEL)) / 256;

    /* the second fist follows on the other half of the circle */
    obj->child->targetX = (obj->child->targetX * 204 + (obj->targetX - 0x8000) * 52) / 256;
    obj->child->pos.x = owner->baseX - gCosineTable[(obj->child->targetX / 256) & 0xFF] / 64 * ELLIPSE_RADIUS;
    obj->child->pos.y =
        owner->baseY -
        (gSineTable[(obj->child->targetX / 256) & 0xFF] / 64 * (ELLIPSE_RADIUS * ELLIPSE_HEIGHT)) / 256;
    obj->child->pos.z = (obj->child->pos.z * 243 + obj->child->dh * (13 * ONE_PIXEL)) / 256;

    /* the fist has not reached the end of its swing yet */
    if (obj->dy < 0)
    {
        if (obj->dx * 0x100 < obj->targetX)
            return;
    }
    else if (obj->targetX < obj->dx * 0x100)
    {
        return;
    }

    /* the next row of the script gives the next swing */
    obj->dy = *(gSoulFistScript + obj->work[SCRIPT_POS]) << 4;

    /* another swing follows in the script */
    if (obj->dy != 0)
    {
        if (obj->dy > 0)
            obj->dx += 0x100;
        else
            obj->dx -= 0x100;

        obj->dh = soul_fist_height(obj, 0, 80);
        obj->child->dh = soul_fist_height(obj, 80, 0);
        obj->work[SCRIPT_POS] += 2;
    }
    else
    {
        /* the script has ended: the fists are drawn back to the body */
        path_set_end(obj, obj->part->body.baseX / ONE_PIXEL, obj->part->body.baseY / ONE_PIXEL, 32, Q8(1.0));
        path_set_end(obj->child, obj->part->body.baseX / ONE_PIXEL, obj->part->body.baseY / ONE_PIXEL, 32,
                     Q8(1.0));
        path_set_speed(obj, Q8(4.0));
        path_set_speed(obj->child, Q8(4.0));
        obj->state = soul_fists_draw_in;
    }
}

/* Both fists go on along their paths. */
static void soul_fists_draw_in(Actor *obj)
{
    if (path_step(obj) | path_step(obj->child))
        return;

    actor_release(obj->child->child->child);
    actor_release(obj->child->child);
    actor_release(obj->child);
    actor_release(obj);
    obj = &obj->part->body;
    sprite_set_action(obj, SOUL_DRAWS_ARMS_IN, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;

    effect_spawn_at(EFFECT_SOUL_ARMS_BACK, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL,
                    obj->pos.z / ONE_PIXEL, obj);
    obj->state = soul_fists_end;
}

/* Five links to each fist. They start 36 pixels from the owner; vx of the first fist: how much of that has
 * come already (0x100: all). */
static void chain_links_place(Actor *obj)
{
    SpriteNode *node = &obj->pos;
    Actor *owner = &obj->part->body;
    Actor *other = owner->child;

    /* the chain stretches a little more each frame */
    other->pos.vx += 6;
    if (other->pos.vx > 0x100)
        other->pos.vx = 0x100;

    s32 progress = other->pos.vx;
    s32 dx = other->pos.x - owner->pos.x;
    s32 dy = other->pos.y - owner->pos.y;
    s32 dz = other->pos.z - (owner->pos.z + 32 * ONE_PIXEL);
    s32 len = gSqrt((dx / 16 * dx) / 16 + (dy * (dy / 16)) / 16) * 16;
    if (len < 36)
        len = 36;

    s32 ofsX = DIV(dx * 36 * progress, len);
    s32 ofsY = DIV(dy * (36 * ONE_PIXEL), len) * ELLIPSE_HEIGHT / 256;
    s32 i = 4;

    /* the links lie between the fist and the owner, spread evenly */
    while (true)
    {
        node->x = DIV((dx - ofsX) * i, 5) + ofsX + owner->pos.x;
        node->y = DIV((dy - ofsY) * i, 5) + ofsY + owner->pos.y;
        node->z = DIV(dz * i, 5) + owner->pos.z + 32 * ONE_PIXEL;
        node = node->next;

        if (--i < 0)
            break;
    }

    /* the other fist's links: the same, for its own position */
    other = other->child;
    dx = other->pos.x - owner->pos.x;
    dy = other->pos.y - owner->pos.y;
    dz = other->pos.z - (owner->pos.z + 32 * ONE_PIXEL);

    len = gSqrt((dx / 16 * dx) / 16 + (dy * (dy / 16)) / 16) * 16;
    if (len < 36)
        len = 36;

    ofsX = DIV(dx * 36 * progress, len);
    ofsY = DIV(dy * (36 * ONE_PIXEL), len) * ELLIPSE_HEIGHT / 256;
    obj->child->pos.x = DIV((dx - ofsX) * 4, 5) + ofsX + owner->pos.x;
    obj->child->pos.y = DIV((dy - ofsY) * 4, 5) + ofsY + owner->pos.y;
    obj->child->pos.z = DIV(dz * 4, 5) + owner->pos.z + 32 * ONE_PIXEL;
    i = 3;

    while (true)
    {
        node->x = DIV((dx - ofsX) * i, 5) + ofsX + owner->pos.x;
        node->y = DIV((dy - ofsY) * i, 5) + ofsY + owner->pos.y;
        node->z = DIV(dz * i, 5) + owner->pos.z + 32 * ONE_PIXEL;
        node = node->next;

        if (--i < 0)
            break;
    }
}

/* ==========================================================================
 * Soul flames: circling and flying off
 * ========================================================================== */

/* Two flames opposite each other and a trail of ten sprites behind each. targetZ is the radius of the
 * ellipse. */
static void soul_flames_create(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        /* the arm is lowered as the flames start */
        sprite_set_action(obj, SOUL_LOWERS_ARM, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;
        play_sound(SE_CAST, -1);

        /* the first flame is a child of this actor */
        Actor *flame = actor_spawn_child(obj, SPRITE_SOUL_FLAME, NULL);
        flame->noShadow = 1;
        flame->targetX = 0x4000;
        flame->targetZ = 80 * ONE_PIXEL;
        flame->pos.x =
            47 * ONE_PIXEL - (flame->targetZ * (gCosineTable[(flame->targetX / 256) & 0xFF] / 64)) / 256;
        flame->pos.y =
            108 * ONE_PIXEL - (flame->targetZ * (gSineTable[(flame->targetX / 256) & 0xFF] / 64)) / 256;
        flame->pos.z = 0;

        Sprite *sprite = flame->sprite;
        sprite->scaleY = 4;
        sprite->scaleX = 4;
        flame->state = soul_flames_start;

        /* the second flame sits opposite the first, half a turn away */
        Actor *other = actor_spawn_child(flame, SPRITE_SOUL_FLAME, NULL);
        other->noShadow = 1;
        other->pos.x = 47 * ONE_PIXEL -
                       (flame->targetZ * (gCosineTable[(flame->targetX / 256 + 128) & 0xFF] / 64)) / 256;
        other->pos.y =
            108 * ONE_PIXEL - (flame->targetZ * (gSineTable[(flame->targetX / 256 + 128) & 0xFF] / 64)) / 256;
        other->pos.z = 0;

        sprite = other->sprite;
        sprite->scaleY = 4;
        sprite->scaleX = 4;
        other->state = soul_flames_follow;

        /* a trail of sprites behind the flames */
        Actor *trail = actor_spawn_child(other, SPRITE_SOUL_FLAME, NULL);
        trail->noShadow = 1;
        sprite = trail->sprite;
        sprite->scaleY = 4;
        sprite->scaleX = 4;

        SpriteNode *node = &trail->pos;
        trail->node = draw_node_take();
        trail->node->sprite = trail->sprite;
        trail->node->chain = node;

        /* the nodes of the trail: the first ten follow the first flame, the rest the other */
        for (s32 i = 1; i < 20; i++)
        {
            if (MOD(i - 1, 10) != 0)
                node->hidden = 1;

            if (i < 10)
                node->next = sprite_node_alloc(flame->pos.x, flame->pos.y, flame->pos.z);
            else
                node->next = sprite_node_alloc(other->pos.x, other->pos.y, other->pos.z);

            node = node->next;
        }

        if (MOD(19, 10) != 0)
            node->next->hidden = 1;

        node->next = NULL;
        obj->state = soul_flames_end;
    }
}

/* A soul flame starts its path: the script row says which way it turns, and then it circles the heroes. */
static void soul_flames_start(Actor *obj)
{
    s32 pos = 0;

    for (s32 rows = obj->work[SCRIPT_SKIP]; rows > 0; rows--)
    {
        while (gSoulFlameScript[pos++] != 0)
            ;
    }

    /* the flame takes its row of the script */
    obj->work[SCRIPT_POS] = pos;
    obj->dy = gSoulFlameScript[pos];
    obj->work[SCRIPT_POS] = pos + 1;
    obj->dh = gSqrt(1220) / 2; /* 17: the radius in the end */

    /* the direction of the turn depends on the flame's angle */
    if (obj->dy < 0)
    {
        u8 angle = obj->targetX / 256;

        obj->dx = angle <= 128 ? -128 : 128;
    }
    else
    {
        u8 angle = obj->targetX / 256;

        obj->dx = angle >= 128 ? 0x180 : 0x80;
    }

    /* the speed of the flame's circle */
    obj->targetY = obj->dy << 3;
    obj->state = soul_flames_circle;
}

/* The first flame leads. The circle around the heroes gets smaller, and once it has its final size, the
 * flames hurt and follow the script. */
static void soul_flames_circle(Actor *obj)
{
    obj->targetY = (obj->targetY * 248 + obj->dy * 128) / 256;

    if (obj->targetZ != obj->dh * ONE_PIXEL)
    {
        obj->targetZ = (obj->targetZ * 248 + obj->dh * (8 * ONE_PIXEL)) / 256;
        if (obj->targetZ - obj->dh * ONE_PIXEL < ONE_PIXEL)
            obj->targetZ = obj->dh * ONE_PIXEL;

        if (obj->targetZ == obj->dh * ONE_PIXEL)
        {
            /* the final size is reached: the flames hurt from now on */
            contact_list_add_enemy(obj);
            contact_list_add_enemy(obj->child);
            obj->child->handlers[CONTACT_BODY] = soul_flames_touch;
            obj->handlers[CONTACT_BODY] = soul_flames_touch;
            play_sound(SE_WHIRR, -1);
        }
    }

    /* the flame grows as the circle shrinks */
    s32 scale = DIV(80 * ONE_PIXEL - obj->targetZ, 80 - obj->dh);
    Sprite *sprite = obj->sprite;
    scale = (scale < 4) ? 4 : scale;
    sprite->scaleX = sprite->scaleY = scale;

    /* the flame moves on around the circle */
    obj->targetX += obj->targetY;
    obj->pos.x = 47 * ONE_PIXEL -
                 (obj->targetZ * (gCosineTable[(obj->targetX / 256) & 0xFF] / 64)) / 256 * Q8(2.5) / 256;
    obj->pos.y = 108 * ONE_PIXEL - (obj->targetZ * (gSineTable[(obj->targetX / 256) & 0xFF] / 64)) / 256;

    /* the flame has gone far enough round: the script gives the next turn */
    if (obj->dy < 0)
    {
        if (obj->dx * 0x100 < obj->targetX)
            return;
    }
    else if (obj->targetX < obj->dx * 0x100)
    {
        return;
    }

    /* when the circle has its final size, the next row of the script is read */
    if (obj->targetZ == obj->dh * ONE_PIXEL)
        obj->dy = gSoulFlameScript[obj->work[SCRIPT_POS]++];

    /* a script row turns the flame on, or stops it */
    if (obj->dy > 0)
    {
        obj->dx += 0x100;
    }
    else if (obj->dy < 0)
    {
        obj->dx -= 0x100;
    }
    else
    {
        /* the script says stop: the flame flies off */
        sound_stop_song(SE_WHIRR);
        obj->dx = 0;
        obj->state = soul_flames_fly_off;
    }
}

static void soul_flames_fly_off(Actor *obj)
{
    obj->dx += 0x33;
    obj->targetZ += obj->dx;

    if (obj->targetZ < 80 * ONE_PIXEL)
    {
        s32 scale = DIV(80 * ONE_PIXEL - obj->targetZ, 80 - obj->dh);
        Sprite *sprite = obj->sprite;

        scale = (scale < 4) ? 4 : scale;
        sprite->scaleX = sprite->scaleY = scale;
        obj->targetX += obj->targetY;
        obj->pos.x = 47 * ONE_PIXEL -
                     (obj->targetZ * (gCosineTable[(obj->targetX / 256) & 0xFF] / 64)) / 256 * Q8(2.5) / 256;
        obj->pos.y = 108 * ONE_PIXEL - (obj->targetZ * (gSineTable[(obj->targetX / 256) & 0xFF] / 64)) / 256;
    }
    else
    {
        actor_release(obj->child->child);
        actor_release(obj->child);
        actor_release(obj);
    }
}

/* The other flame: half a turn behind. It also moves the trails, of which every fifth sprite blinks. */
static void soul_flames_follow(Actor *obj)
{
    Actor *leader = obj->part->body.child;
    u32 n = 0;
    SpriteNode *node = &obj->child->pos;

    while (node != NULL)
    {
        if (MOD(n, 5) == 0)
            node->hidden ^= 1;

        /* the ninth sprite sits on the leader, the nineteenth on this flame */
        if (n == 9)
        {
            node->x = leader->baseX;
            node->y = leader->baseY;
        }
        else if (n == 19)
        {
            node->x = obj->baseX;
            node->y = obj->baseY;
        }
        else
        {
            /* the others follow the sprite in front of them */
            node->x = node->next->x;
            node->y = node->next->y;
        }

        node = node->next;
        n++;
    }

    /* the flame's place: the leader's place, turned half a turn */
    obj->pos.x =
        47 * ONE_PIXEL -
        (leader->targetZ * (gCosineTable[(leader->targetX / 256 + 128) & 0xFF] / 64)) / 256 * Q8(2.5) / 256;
    obj->pos.y =
        108 * ONE_PIXEL - (leader->targetZ * (gSineTable[(leader->targetX / 256 + 128) & 0xFF] / 64)) / 256;
    obj->pos.z = leader->pos.z;
    obj->sprite->scaleX = obj->child->sprite->scaleX = leader->sprite->scaleX;
    obj->sprite->scaleY = obj->child->sprite->scaleY = leader->sprite->scaleY;
}

/* ==========================================================================
 * The fists and flames: their scripts
 * ========================================================================== */

/* The argument: the row of gSoulFistScript. */
bool soul_fists(Actor *obj)
{
    obj->state = soul_fists_charge;
    return true;
}

static void soul_fists_charge(Actor *obj)
{
    sprite_set_action(obj, SOUL_DRAWS_ARMS_IN, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;
    effect_spawn_at(EFFECT_SOUL_QUAKE, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL, obj->pos.z / ONE_PIXEL,
                    obj);
    obj->state = soul_fists_create;
}

/* The argument: the row of gSoulFlameScript. */
bool soul_flames(Actor *obj)
{
    obj->state = soul_flames_charge;
    return true;
}

static void soul_flames_charge(Actor *obj)
{
    sprite_set_action(obj, SOUL_POINTS_UP, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;
    effect_spawn_at(EFFECT_SOUL_FLAMES_CHARGE, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL,
                    obj->pos.z / ONE_PIXEL, obj);
    play_sound(SE_APPARITION, -1);
    obj->state = soul_flames_create;
}

static void soul_fists_arrive(Actor *obj)
{
    obj->pos.vx = 0;

    /* Both fists go on along their paths. */
    if (path_step(obj) | path_step(obj->child))
        return;

    obj->targetX = FIRST_FIST_ANGLE * 0x100;
    obj->child->targetX = SECOND_FIST_ANGLE * 0x100;
    path_set_frames(obj, 60);
    obj->state = soul_fists_wind_up;
}

static void soul_fists_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SOUL_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static void soul_flames_end(Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SOUL_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static s32 soul_flames_touch(Actor *obj, Actor *hero, s32 face)
{
    effect_spawn_at(EFFECT_SOUL_FLAME_HITS, obj->pos.x / ONE_PIXEL, obj->pos.y / ONE_PIXEL,
                    obj->pos.z / ONE_PIXEL, hero);
    return enemy_attack_hit(obj, hero, face);
}
