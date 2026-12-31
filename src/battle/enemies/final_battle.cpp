/* The two attacks of the final battle in which something circles, both by a script: Cackletta's soul swings
 * its two fists round on long arms, and its left arm makes two flames circle around the heroes. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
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
#include "struct/battle_sound.h"
#include "struct/map_units.h"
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
extern s8 gSoulFistScript[];

extern s8 gSoulFlameScript[];

static void soul_fists_rise(struct Actor *obj);
static void soul_fists_swing(struct Actor *obj);
static void soul_fists_draw_in(struct Actor *obj);
static void chain_links_place(struct Actor *obj);
static void soul_flames_start(struct Actor *obj);
static void soul_flames_circle(struct Actor *obj);
static void soul_flames_fly_off(struct Actor *obj);
static void soul_flames_follow(struct Actor *obj);
static void soul_fists_charge(struct Actor *obj);
static void soul_flames_charge(struct Actor *obj);
static void soul_fists_arrive(struct Actor *obj);
static void soul_fists_end(struct Actor *obj);
static void soul_flames_end(struct Actor *obj);
static s32 soul_flames_touch(struct Actor *obj, struct Actor *hero, s32 face);

/* The two fists, and one more actor for the lumps both arms are made of, the links: a list of nine points and
 * its child for the tenth. */
static void soul_fists_create(struct Actor *obj)
{
    struct Actor *child;
    struct SpriteNode *node;
    struct SpriteNode *link;
    s32 i;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SOUL_WITHOUT_ARMS, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;

        child = actor_spawn_child(obj, SPRITE_SOUL_LEFT_HAND, NULL);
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

        link = (struct SpriteNode *)&child->nodes;
        child->node = draw_node_take();
        child->node->sprite = child->sprite;
        child->node->chain = link;

        for (i = 0; i < 8; i++)
        {
            node = sprite_node_alloc(child->posX, child->posY, child->posZ);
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

static void soul_fists_rise(struct Actor *obj)
{
    path_set_end(obj,
                 obj->part->body.baseX / ONE_PIXEL -
                     (gCosineTable[FIRST_FIST_ANGLE & 0xFF] / 64 * ELLIPSE_RADIUS) / 256,
                 obj->part->body.baseY / ONE_PIXEL -
                     ((gSineTable[FIRST_FIST_ANGLE & 0xFF] / 64 * ELLIPSE_RADIUS) / 256) * ELLIPSE_HEIGHT /
                         256,
                 60, 0x100);
    path_set_end(obj->child,
                 obj->part->body.baseX / ONE_PIXEL -
                     (gCosineTable[SECOND_FIST_ANGLE & 0xFF] / 64 * ELLIPSE_RADIUS) / 256,
                 obj->part->body.baseY / ONE_PIXEL -
                     ((gSineTable[SECOND_FIST_ANGLE & 0xFF] / 64 * ELLIPSE_RADIUS) / 256) * ELLIPSE_HEIGHT /
                         256,
                 60, 0x100);
    path_set_speed(obj, 0x200);
    path_set_speed(obj->child, 0x200);

    obj->state = soul_fists_arrive;
}

/* How high a fist is in this step of the script. `second` and `first`: the height if only that one is up. */
static s32 soul_fist_height(struct Actor *obj, s32 second, s32 first)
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
static void soul_fists_wind_up(struct Actor *obj)
{
    struct Actor *owner = &obj->part->body;
    struct Actor *child;
    s32 pos;
    s32 count;

    obj->targetX = (obj->targetX * 204 + 0xC000 * 52) / 256;

    obj->posX = owner->baseX - gCosineTable[(obj->targetX / 256) & 0xFF] / 64 * ELLIPSE_RADIUS;
    obj->posY = owner->baseY -
                (gSineTable[(obj->targetX / 256) & 0xFF] / 64 * (ELLIPSE_RADIUS * ELLIPSE_HEIGHT)) / 256;

    child = obj->child;
    child->targetX = (child->targetX * 204 + 0x4000 * 52) / 256;

    child->posX = owner->baseX - gCosineTable[(child->targetX / 256) & 0xFF] / 64 * ELLIPSE_RADIUS;
    child->posY = owner->baseY -
                  (gSineTable[(child->targetX / 256) & 0xFF] / 64 * (ELLIPSE_RADIUS * ELLIPSE_HEIGHT)) / 256;

    if (path_advance(obj))
        return;

    pos = 0;
    for (count = obj->work[SCRIPT_SKIP]; count > 0; count--)
    {
        while (gSoulFistScript[pos++] != 0)
            ;
    }

    obj->work[SCRIPT_POS] = pos;
    obj->targetY = 0;

    /* How high the first fist flies */
    obj->dh = soul_fist_height(obj, 0, 80);
    obj->child->dh = soul_fist_height(obj, 80, 0);

    obj->dy = gSoulFistScript[obj->work[SCRIPT_POS]] << 4;
    obj->work[SCRIPT_POS] += 2;

    if (obj->dy < 0)
        obj->dx = (u8)(obj->targetX / 256) <= 192 ? -64 : 192;
    else
        obj->dx = (u8)(obj->targetX / 256) >= 192 ? 448 : 192;

    obj->state = soul_fists_swing;
}

/* A swing goes half or all the way round, and each fist low enough to hit or high enough to miss. The head
 * looks up or down as a warning. */
static void soul_fists_swing(struct Actor *obj)
{
    struct Actor *owner = &obj->part->body;
    s32 speed = obj->targetY * 31;
    struct ActorPart *head;
    u16 angle;
    s16 offset;
    s16 oldOffset;

    speed = (obj->dy + speed) * 8;
    obj->targetY = speed / 256;

    angle = obj->targetX;
    obj->targetX += obj->targetY;
    offset = obj->targetX - 0x2000;
    oldOffset = angle - 0x2000;
    if ((offset < 0 && oldOffset > 0) || (offset > 0 && oldOffset < 0))
        play_sound(SE_KNOCK, -1);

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

    obj->posX = owner->baseX - gCosineTable[(obj->targetX / 256) & 0xFF] / 64 * ELLIPSE_RADIUS;
    obj->posY = owner->baseY -
                (gSineTable[(obj->targetX / 256) & 0xFF] / 64 * (ELLIPSE_RADIUS * ELLIPSE_HEIGHT)) / 256;

    obj->posZ = (obj->posZ * 243 + obj->dh * (13 * ONE_PIXEL)) / 256;

    obj->child->targetX = (obj->child->targetX * 204 + (obj->targetX - 0x8000) * 52) / 256;

    obj->child->posX = owner->baseX - gCosineTable[(obj->child->targetX / 256) & 0xFF] / 64 * ELLIPSE_RADIUS;
    obj->child->posY =
        owner->baseY -
        (gSineTable[(obj->child->targetX / 256) & 0xFF] / 64 * (ELLIPSE_RADIUS * ELLIPSE_HEIGHT)) / 256;

    obj->child->posZ = (obj->child->posZ * 243 + obj->child->dh * (13 * ONE_PIXEL)) / 256;

    if (obj->dy < 0)
    {
        if (obj->dx * 0x100 < obj->targetX)
            return;
    }
    else if (obj->targetX < obj->dx * 0x100)
    {
        return;
    }

    obj->dy = *(gSoulFistScript + obj->work[SCRIPT_POS]) << 4;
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
        path_set_end(obj, obj->part->body.baseX / ONE_PIXEL, obj->part->body.baseY / ONE_PIXEL, 32, 0x100);
        path_set_end(obj->child, obj->part->body.baseX / ONE_PIXEL, obj->part->body.baseY / ONE_PIXEL, 32,
                     0x100);
        path_set_speed(obj, 0x400);
        path_set_speed(obj->child, 0x400);

        obj->state = soul_fists_draw_in;
    }
}

static void soul_fists_draw_in(struct Actor *obj)
{
    /* Both fists go on along their paths; false once neither moves any more. */
    s32 bodyMoving = ((s32 (*)(struct Actor *))path_step)(obj);
    s32 childMoving = path_step(obj->child);
    s32 negBody = -(u8)bodyMoving;
    if (!((-(u8)childMoving | negBody) < 0))
    {
        actor_release(obj->child->child->child);
        actor_release(obj->child->child);
        actor_release(obj->child);
        actor_release(obj);
        obj = &obj->part->body;
        sprite_set_action(obj, SOUL_DRAWS_ARMS_IN, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_LOOP;

        effect_spawn_at(EFFECT_SOUL_ARMS_BACK, obj->posX / ONE_PIXEL, obj->posY / ONE_PIXEL,
                        obj->posZ / ONE_PIXEL, obj);

        obj->state = soul_fists_end;
    }
}

/* Five links to each fist. They start 36 pixels from the owner; vx of the first fist: how much of that has
 * come already (0x100: all). */
static void chain_links_place(struct Actor *obj)
{
    struct SpriteNode *node = (struct SpriteNode *)&obj->nodes;
    struct Actor *owner = &obj->part->body;
    struct Actor *other = owner->child;
    s32 progress;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 len;
    s32 ofsX;
    s32 ofsY;
    s32 i;

    other->vx += 6;
    if (other->vx > 0x100)
        other->vx = 0x100;
    progress = other->vx;

    dx = other->posX - owner->posX;
    dy = other->posY - owner->posY;
    dz = other->posZ - (owner->posZ + 32 * ONE_PIXEL);
    len = gSqrt((dx / 16 * dx) / 16 + (dy * (dy / 16)) / 16) * 16;
    if (len < 36)
        len = 36;
    ofsX = DIV(dx * 36 * progress, len);
    ofsY = DIV(dy * (36 * ONE_PIXEL), len) * ELLIPSE_HEIGHT / 256;

    i = 4;
    while (true)
    {
        node->x = DIV((dx - ofsX) * i, 5) + ofsX + owner->posX;
        node->y = DIV((dy - ofsY) * i, 5) + ofsY + owner->posY;
        node->z = DIV(dz * i, 5) + owner->posZ + 32 * ONE_PIXEL;
        node = node->next;

        if (--i < 0)
            break;
    }

    other = other->child;

    dx = other->posX - owner->posX;
    dy = other->posY - owner->posY;
    dz = other->posZ - (owner->posZ + 32 * ONE_PIXEL);
    len = gSqrt((dx / 16 * dx) / 16 + (dy * (dy / 16)) / 16) * 16;
    if (len < 36)
        len = 36;
    ofsX = DIV(dx * 36 * progress, len);
    ofsY = DIV(dy * (36 * ONE_PIXEL), len) * ELLIPSE_HEIGHT / 256;

    obj->child->posX = DIV((dx - ofsX) * 4, 5) + ofsX + owner->posX;
    obj->child->posY = DIV((dy - ofsY) * 4, 5) + ofsY + owner->posY;
    obj->child->posZ = DIV(dz * 4, 5) + owner->posZ + 32 * ONE_PIXEL;

    i = 3;
    while (true)
    {
        node->x = DIV((dx - ofsX) * i, 5) + ofsX + owner->posX;
        node->y = DIV((dy - ofsY) * i, 5) + ofsY + owner->posY;
        node->z = DIV(dz * i, 5) + owner->posZ + 32 * ONE_PIXEL;
        node = node->next;

        if (--i < 0)
            break;
    }
}

/* Two flames opposite each other and a trail of ten sprites behind each. targetZ is the radius of the
 * ellipse. */
static void soul_flames_create(struct Actor *obj)
{
    struct Actor *flame;
    struct Actor *other;
    struct Actor *trail;
    struct Sprite *sprite;
    struct SpriteNode *node;
    s32 i;

    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SOUL_LOWERS_ARM, SAME_SPRITE, 0);
        obj->sprite->endMode = ANIM_HOLD_LAST;

        play_sound(SE_CAST, -1);

        flame = actor_spawn_child(obj, SPRITE_SOUL_FLAME, NULL);
        flame->noShadow = 1;
        flame->targetX = 0x4000;
        flame->targetZ = 80 * ONE_PIXEL;
        flame->posX =
            47 * ONE_PIXEL - (flame->targetZ * (gCosineTable[(flame->targetX / 256) & 0xFF] / 64)) / 256;
        flame->posY =
            108 * ONE_PIXEL - (flame->targetZ * (gSineTable[(flame->targetX / 256) & 0xFF] / 64)) / 256;
        flame->posZ = 0;

        sprite = flame->sprite;
        sprite->scaleY = 4;
        sprite->scaleX = 4;
        flame->state = soul_flames_start;

        other = actor_spawn_child(flame, SPRITE_SOUL_FLAME, NULL);
        other->noShadow = 1;
        other->posX = 47 * ONE_PIXEL -
                      (flame->targetZ * (gCosineTable[(flame->targetX / 256 + 128) & 0xFF] / 64)) / 256;
        other->posY =
            108 * ONE_PIXEL - (flame->targetZ * (gSineTable[(flame->targetX / 256 + 128) & 0xFF] / 64)) / 256;
        other->posZ = 0;
        sprite = other->sprite;
        sprite->scaleY = 4;
        sprite->scaleX = 4;
        other->state = soul_flames_follow;

        trail = actor_spawn_child(other, SPRITE_SOUL_FLAME, NULL);
        trail->noShadow = 1;
        sprite = trail->sprite;
        sprite->scaleY = 4;
        sprite->scaleX = 4;
        node = (struct SpriteNode *)&trail->nodes;

        trail->node = draw_node_take();
        trail->node->sprite = trail->sprite;
        trail->node->chain = (struct SpriteNode *)&trail->nodes;

        for (i = 1; i < 20; i++)
        {
            if (MOD(i - 1, 10) != 0)
                node->hidden = 1;

            if (i < 10)
                node->next = sprite_node_alloc(flame->posX, flame->posY, flame->posZ);
            else
                node->next = sprite_node_alloc(other->posX, other->posY, other->posZ);

            node = node->next;
        }

        if (MOD(19, 10) != 0)
            node->next->hidden = 1;
        node->next = NULL;
        obj->state = soul_flames_end;
    }
}

static void soul_flames_start(struct Actor *obj)
{
    s32 pos = 0;
    s32 rows;

    for (rows = obj->work[SCRIPT_SKIP]; rows > 0; rows--)
    {
        while (gSoulFlameScript[pos++] != 0)
            ;
    }

    obj->work[SCRIPT_POS] = pos;
    obj->dy = gSoulFlameScript[pos];
    obj->work[SCRIPT_POS] = pos + 1;
    obj->dh = gSqrt(1220) / 2; /* 17: the radius in the end */

    if (obj->dy < 0)
    {
        u8 angle = obj->targetX / 256;

        obj->dx = angle <= 128 ? -128 : 128;
    }
    else
    {
        obj->dx = ((s8)(obj->targetX / 256)) < 0 ? 0x180 : 0x80;
    }

    obj->targetY = obj->dy << 3;
    obj->state = soul_flames_circle;
}

/* The first flame leads. The circle around the heroes gets smaller, and once it has its final size, the
 * flames hurt and follow the script. */
static void soul_flames_circle(struct Actor *obj)
{
    obj->targetY = (obj->targetY * 248 + obj->dy * 128) / 256;

    if (obj->targetZ != obj->dh * ONE_PIXEL)
    {
        obj->targetZ = (obj->targetZ * 248 + obj->dh * (8 * ONE_PIXEL)) / 256;
        if (obj->targetZ - obj->dh * ONE_PIXEL < ONE_PIXEL)
            obj->targetZ = obj->dh * ONE_PIXEL;
        if (obj->targetZ == obj->dh * ONE_PIXEL)
        {
            contact_list_add_enemy(obj);
            contact_list_add_enemy(obj->child);
            obj->child->handlers[CONTACT_BODY] = soul_flames_touch;
            obj->handlers[CONTACT_BODY] = soul_flames_touch;
            play_sound(SE_WHIRR, -1);
        }
    }

    s32 scale = DIV(80 * ONE_PIXEL - obj->targetZ, 80 - obj->dh);
    struct Sprite *sprite = obj->sprite;
    scale = (scale < 4) ? 4 : scale;
    sprite->scaleX = sprite->scaleY = scale;
    obj->targetX += obj->targetY;

    obj->posX = 47 * ONE_PIXEL -
                (obj->targetZ * (gCosineTable[(obj->targetX / 256) & 0xFF] / 64)) / 256 * 0x280 / 256;
    obj->posY = 108 * ONE_PIXEL - (obj->targetZ * (gSineTable[(obj->targetX / 256) & 0xFF] / 64)) / 256;

    if (obj->dy < 0)
    {
        if (obj->dx * 0x100 < obj->targetX)
            return;
    }
    else if (obj->targetX < obj->dx * 0x100)
    {
        return;
    }

    if (obj->targetZ == obj->dh * ONE_PIXEL)
        obj->dy = gSoulFlameScript[obj->work[SCRIPT_POS]++];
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
        sound_stop_song(SE_WHIRR);
        obj->dx = 0;
        obj->state = soul_flames_fly_off;
    }
}

static void soul_flames_fly_off(struct Actor *obj)
{
    obj->dx += 0x33;
    obj->targetZ += obj->dx;
    if (obj->targetZ < 80 * ONE_PIXEL)
    {
        s32 scale = DIV(80 * ONE_PIXEL - obj->targetZ, 80 - obj->dh);
        struct Sprite *sprite = obj->sprite;
        scale = (scale < 4) ? 4 : scale;
        sprite->scaleX = sprite->scaleY = scale;
        obj->targetX += obj->targetY;

        obj->posX = 47 * ONE_PIXEL -
                    (obj->targetZ * (gCosineTable[(obj->targetX / 256) & 0xFF] / 64)) / 256 * 0x280 / 256;
        obj->posY = 108 * ONE_PIXEL - (obj->targetZ * (gSineTable[(obj->targetX / 256) & 0xFF] / 64)) / 256;
    }
    else
    {
        actor_release(obj->child->child);
        actor_release(obj->child);
        actor_release(obj);
    }
}

/* The other flame: half a turn behind. It also moves the trails, of which every fifth sprite blinks. */
static void soul_flames_follow(struct Actor *obj)
{
    struct Actor *leader = obj->part->body.child;
    u32 n = 0;
    struct SpriteNode *node = (struct SpriteNode *)&obj->child->nodes;

    while (node != NULL)
    {
        if (MOD(n, 5) == 0)
            node->hidden ^= 1;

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
            node->x = node->next->x;
            node->y = node->next->y;
        }

        node = node->next;
        n++;
    }

    obj->posX =
        47 * ONE_PIXEL -
        (leader->targetZ * (gCosineTable[(leader->targetX / 256 + 128) & 0xFF] / 64)) / 256 * 0x280 / 256;
    obj->posY =
        108 * ONE_PIXEL - (leader->targetZ * (gSineTable[(leader->targetX / 256 + 128) & 0xFF] / 64)) / 256;

    obj->posZ = leader->posZ;
    obj->sprite->scaleX = obj->child->sprite->scaleX = leader->sprite->scaleX;
    obj->sprite->scaleY = obj->child->sprite->scaleY = leader->sprite->scaleY;
}

/* The argument: the row of gSoulFistScript. */
s32 soul_fists(struct Actor *obj)
{
    obj->state = soul_fists_charge;
    return 1;
}

static void soul_fists_charge(struct Actor *obj)
{
    sprite_set_action(obj, SOUL_DRAWS_ARMS_IN, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_LOOP;

    effect_spawn_at(EFFECT_SOUL_QUAKE, obj->posX / ONE_PIXEL, obj->posY / ONE_PIXEL, obj->posZ / ONE_PIXEL,
                    obj);
    obj->state = soul_fists_create;
}

/* The argument: the row of gSoulFlameScript. */
s32 soul_flames(struct Actor *obj)
{
    obj->state = soul_flames_charge;
    return 1;
}

static void soul_flames_charge(struct Actor *obj)
{
    sprite_set_action(obj, SOUL_POINTS_UP, SAME_SPRITE, 0);
    obj->sprite->endMode = ANIM_HOLD_LAST;

    effect_spawn_at(EFFECT_SOUL_FLAMES_CHARGE, obj->posX / ONE_PIXEL, obj->posY / ONE_PIXEL,
                    obj->posZ / ONE_PIXEL, obj);
    play_sound(SE_APPARITION, -1);
    obj->state = soul_flames_create;
}

static void soul_fists_arrive(struct Actor *obj)
{
    obj->vx = 0;

    /* Both fists go on along their paths; false once neither moves any more. */
    s32 bodyMoving = ((s32 (*)(struct Actor *))path_step)(obj);
    s32 childMoving = ((s32 (*)(struct Actor *))path_step)(obj->child);
    s32 negBody = -(u8)bodyMoving;
    if (!((-(u8)childMoving | negBody) < 0))
    {
        obj->targetX = FIRST_FIST_ANGLE * 0x100;
        obj->child->targetX = SECOND_FIST_ANGLE * 0x100;
        path_set_frames(obj, 60);
        obj->state = soul_fists_wind_up;
    }
}

static void soul_fists_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SOUL_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static void soul_flames_end(struct Actor *obj)
{
    if (obj->sprite->animDone)
    {
        sprite_set_action(obj, SOUL_STANDS, SAME_SPRITE, 0);
        obj->state = NULL;
    }
}

static s32 soul_flames_touch(struct Actor *obj, struct Actor *hero, s32 face)
{
    effect_spawn_at(EFFECT_SOUL_FLAME_HITS, obj->posX / ONE_PIXEL, obj->posY / ONE_PIXEL,
                    obj->posZ / ONE_PIXEL, hero);
    return enemy_attack_hit(obj, hero, face);
}
