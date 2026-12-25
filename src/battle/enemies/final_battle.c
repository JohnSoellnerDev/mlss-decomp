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
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/map_units.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "system/ram_routines.h"
#include "system/sound.h"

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
#define FIRST_FIST_ANGLE  0xD8
#define SECOND_FIST_ANGLE 0x28

/* A point of the ellipse from its centre, in pixels */
#define ELLIPSE_OFFSET_X(angle) ((COSINE(angle) * ELLIPSE_RADIUS) / 256)
#define ELLIPSE_OFFSET_Y(angle) (((SINE(angle) * ELLIPSE_RADIUS) / 256) * ELLIPSE_HEIGHT / 256)

/* Swings as pairs of speed (its sign is the direction) and, for the fists, how high they are; 0 ends
 * a row. */
extern s8 gSoulFistScript[];
extern s8 gSoulFlameScript[];

/* The head (the main part) looks down for a low fist and up for a high one. */
#define LOOK_AT_FIST(part, fist)                          \
    if ((fist)->dh < 30)                                  \
    {                                                     \
        if ((part)->body.sprite->anim != SOUL_LOOKS_DOWN) \
            PLAY(&(part)->body, SOUL_LOOKS_DOWN);         \
    }                                                     \
    else if ((part)->body.sprite->anim != SOUL_LOOKS_UP)  \
    {                                                     \
        PLAY(&(part)->body, SOUL_LOOKS_UP);               \
    }

/* ==========================================================================
 * The fists
 * ========================================================================== */

/* The two fists, and one more actor for the lumps both arms are made of, the links: a list of nine points and
 * its child for the tenth. */
void soul_fists_create(struct Actor *obj)
{
    struct Actor *child;
    struct SpriteNode *node;
    struct SpriteNode *link;
    s32 i;

    if (obj->sprite->flags.animDone)
    {
        PLAY_LOOP(obj, SOUL_WITHOUT_ARMS);

        child = actor_spawn_child(obj, SPRITE_SOUL_LEFT_HAND, NULL);
        child->showFlags.shadow = 2;
        child->flags.flatShadow = 1;
        child->state = soul_fists_rise;
        child = actor_spawn_child(child, SPRITE_SOUL_RIGHT_HAND, NULL);
        child->showFlags.shadow = 2;
        child->flags.flatShadow = 1;
        child = actor_spawn_child(child, SPRITE_SOUL_ARM_PART, NULL);
        child->showFlags.shadow = 2;
        child->flags.flatShadow = 1;
        contact_list_add_enemy(child);

        link = ACTOR_NODE(child);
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
        child->showFlags.shadow = 2;
        child->flags.flatShadow = 1;
        contact_list_add_enemy(child);
        play_sound(SE_APPARITION, -1);

        obj->state = NULL;
    }
}

void soul_fists_rise(struct Actor *obj)
{
    path_set_end(obj, TO_PIXELS(obj->part->body.baseX) - ELLIPSE_OFFSET_X(FIRST_FIST_ANGLE),
                 TO_PIXELS(obj->part->body.baseY) - ELLIPSE_OFFSET_Y(FIRST_FIST_ANGLE), 60, FIXED(1));
    path_set_end(obj->child, TO_PIXELS(obj->part->body.baseX) - ELLIPSE_OFFSET_X(SECOND_FIST_ANGLE),
                 TO_PIXELS(obj->part->body.baseY) - ELLIPSE_OFFSET_Y(SECOND_FIST_ANGLE), 60, FIXED(1));
    path_set_speed(obj, FIXED(2));
    path_set_speed(obj->child, FIXED(2));

    obj->state = soul_fists_arrive;
}

/* How high the first fist flies */
static inline s32 first_fist_height(struct Actor *obj)
{
    s32 height;

    switch (gSoulFistScript[obj->work.script.pos + 1])
    {
    case FISTS_LOW:
        height = 0;
        break;
    case FISTS_SECOND_HIGH:
        height = 0;
        break;
    case FISTS_FIRST_HIGH:
        height = 80;
        break;
    case FISTS_HIGH:
        height = 80;
        break;
    }

    return height;
}

/* The same for the second fist */
static inline s32 second_fist_height(struct Actor *obj)
{
    s32 height;

    switch (gSoulFistScript[obj->work.script.pos + 1])
    {
    case FISTS_LOW:
        height = 0;
        break;
    case FISTS_SECOND_HIGH:
        height = 80;
        break;
    case FISTS_FIRST_HIGH:
        height = 0;
        break;
    case FISTS_HIGH:
        height = 80;
        break;
    }

    return height;
}

/* Puts a fist at its angle (targetX, FULL_SPIN once around) on the ellipse around the owner. */
static inline void soul_fist_place(struct Actor *fist, const struct Actor *owner)
{
    fist->posX = owner->baseX - COSINE(SPIN_TO_ANGLE(fist->targetX)) * ELLIPSE_RADIUS;
    fist->posY =
        owner->baseY - (SINE(SPIN_TO_ANGLE(fist->targetX)) * (ELLIPSE_RADIUS * ELLIPSE_HEIGHT)) / 256;
}

/* The fists come to the angles at which the swings start, a fifth of the way each frame. Then u.dx is the
 * angle where a swing ends, dy its speed, targetY the speed right now. */
void soul_fists_wind_up(struct Actor *obj)
{
    struct Actor *owner = &obj->part->body;
    struct Actor *child;
    s32 pos;
    s32 count;

    obj->targetX = A_FIFTH_NEARER(obj->targetX, ANGLE_TO_SPIN(192));
    soul_fist_place(obj, owner);
    child = obj->child;
    child->targetX = A_FIFTH_NEARER(child->targetX, ANGLE_TO_SPIN(64));
    soul_fist_place(child, owner);

    if (path_advance(obj))
        return;

    pos = 0;
    for (count = obj->work.script.skip; count > 0; count--)
    {
        while (gSoulFistScript[pos++] != 0)
            ;
    }

    obj->work.script.pos = pos;
    obj->targetY = 0;
    obj->dh = first_fist_height(obj);
    obj->child->dh = second_fist_height(obj);
    obj->dy = gSoulFistScript[obj->work.script.pos] << 4;
    obj->work.script.pos += 2;

    if (obj->dy < 0)
        obj->u.dx = (u8)(SPIN_TO_ANGLE(obj->targetX)) <= 192 ? -64 : 192;
    else
        obj->u.dx = (u8)(SPIN_TO_ANGLE(obj->targetX)) >= 192 ? 448 : 192;

    obj->state = soul_fists_swing;
}

static inline struct Actor *swing_owner(struct Actor *obj)
{
    return &obj->part->body;
}

/* A swing goes half or all the way round, and each fist low enough to hit or high enough to miss. The head
 * looks up or down as a warning. */
void soul_fists_swing(struct Actor *obj)
{
    struct Actor *owner = swing_owner(obj);
    s32 speed = obj->targetY * 31;
    struct ActorPart *head;
    u16 angle;
    s16 offset;
    s16 oldOffset;

    speed = (obj->dy + speed) * 8;
    obj->targetY = speed / 256;

    angle = obj->targetX;
    obj->targetX += obj->targetY;
    offset = obj->targetX - ANGLE_TO_SPIN(32);
    oldOffset = angle - ANGLE_TO_SPIN(32);
    if ((offset < 0 && oldOffset > 0) || (offset > 0 && oldOffset < 0))
        play_sound(SE_KNOCK, -1);

    for (head = obj->part; !(head->template->status & IS_MAIN_PART); head = head->link)
        ;

    angle = obj->targetX;
    if (angle > 0 && angle < ANGLE_TO_SPIN(88) && obj->dy < 0)
    {
        LOOK_AT_FIST(head, obj);
    }

    if (angle > ANGLE_TO_SPIN(40) && angle < ANGLE_TO_SPIN(128) && obj->dy > 0)
    {
        LOOK_AT_FIST(head, obj->child);
    }

    if (angle > ANGLE_TO_SPIN(168) && obj->dy > 0)
    {
        LOOK_AT_FIST(head, obj);
    }

    if (angle > ANGLE_TO_SPIN(128) && angle < ANGLE_TO_SPIN(232) && obj->dy < 0)
    {
        LOOK_AT_FIST(head, obj->child);
    }

    soul_fist_place(obj, owner);
    obj->posZ = (obj->posZ * 243 + obj->dh * PIXELS(13)) / 256;

    obj->child->targetX = A_FIFTH_NEARER(obj->child->targetX, obj->targetX - ANGLE_TO_SPIN(128));
    soul_fist_place(obj->child, owner);
    obj->child->posZ = (obj->child->posZ * 243 + obj->child->dh * PIXELS(13)) / 256;

    if (obj->dy < 0)
    {
        if (ANGLE_TO_SPIN(obj->u.dx) < obj->targetX)
            return;
    }
    else if (obj->targetX < ANGLE_TO_SPIN(obj->u.dx))
    {
        return;
    }

    obj->dy = *(gSoulFistScript + obj->work.script.pos) << 4;
    if (obj->dy != 0)
    {
        if (obj->dy > 0)
            obj->u.dx += FIXED(1);
        else
            obj->u.dx -= FIXED(1);

        obj->dh = first_fist_height(obj);
        obj->child->dh = second_fist_height(obj);
        obj->work.script.pos += 2;
    }
    else
    {
        path_set_end(obj, TO_PIXELS(obj->part->body.baseX), TO_PIXELS(obj->part->body.baseY), 32, FIXED(1));
        path_set_end(obj->child, TO_PIXELS(obj->part->body.baseX), TO_PIXELS(obj->part->body.baseY), 32,
                     FIXED(1));
        path_set_speed(obj, FIXED(4));
        path_set_speed(obj->child, FIXED(4));

        obj->state = soul_fists_draw_in;
    }
}

/* path_step returns a u8, but soul_fists_step narrows its two results only once it has both, as if it
 * returned an int. */
#define PATH_STEP_INT(obj) (((s32 (*)(struct Actor *))path_step)(obj))

/* Both fists go on along their paths; false once neither moves any more. */
static inline bool soul_fists_step(struct Actor *obj)
{
    s32 bodyMoving = PATH_STEP_INT(obj);
    s32 childMoving = PATH_STEP_INT(obj->child);
    s32 negBody = -(u8)bodyMoving;

    return (-(u8)childMoving | negBody) < 0;
}

void soul_fists_draw_in(struct Actor *obj)
{
    if (!soul_fists_step(obj))
    {
        actor_release(obj->child->child->child);
        actor_release(obj->child->child);
        actor_release(obj->child);
        actor_release(obj);
        obj = &obj->part->body;
        PLAY_LOOP(obj, SOUL_DRAWS_ARMS_IN);
        effect_spawn_at(EFFECT_SOUL_ARMS_BACK, POS_PX(obj), obj);

        obj->state = soul_fists_end;
    }
}

/* The way from the owner to a fist (dx, dy, dz), and how far from the owner the links start: 36 pixels (ofsX,
 * ofsY) */
#define CHAIN_SPAN(owner, fist, progress)                             \
    {                                                                 \
        dx = (fist)->posX - (owner)->posX;                            \
        dy = (fist)->posY - (owner)->posY;                            \
        dz = (fist)->posZ - ((owner)->posZ + PIXELS(32));             \
        len = SQRT((dx / 16 * dx) / 16 + (dy * (dy / 16)) / 16) * 16; \
        if (len < 36)                                                 \
            len = 36;                                                 \
        ofsX = DIV(dx * 36 * (progress), len);                        \
        ofsY = DIV(dy * PIXELS(36), len) * ELLIPSE_HEIGHT / 256;      \
    }

/* Links on that way, from place `last` of 5 (the fist) down to 0 */
#define CHAIN_LINKS(owner, last)                                      \
    {                                                                 \
        i = last;                                                     \
        while (true)                                                  \
        {                                                             \
            node->x = DIV((dx - ofsX) * i, 5) + ofsX + (owner)->posX; \
            node->y = DIV((dy - ofsY) * i, 5) + ofsY + (owner)->posY; \
            node->z = DIV(dz * i, 5) + (owner)->posZ + PIXELS(32);    \
            node = node->next;                                        \
                                                                      \
            if (--i < 0)                                              \
                break;                                                \
        }                                                             \
    }

/* Five links to each fist. They start 36 pixels from the owner; vx of the first fist: how much of that has
 * come already (0x100: all). */
void chain_links_place(struct Actor *obj)
{
    struct SpriteNode *node = ACTOR_NODE(obj);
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
    if (other->vx > FIXED(1))
        other->vx = FIXED(1);
    progress = other->vx;

    CHAIN_SPAN(owner, other, progress);
    CHAIN_LINKS(owner, 4);

    other = other->child;
    CHAIN_SPAN(owner, other, progress);
    obj->child->posX = DIV((dx - ofsX) * 4, 5) + ofsX + owner->posX;
    obj->child->posY = DIV((dy - ofsY) * 4, 5) + ofsY + owner->posY;
    obj->child->posZ = DIV(dz * 4, 5) + owner->posZ + PIXELS(32);
    CHAIN_LINKS(owner, 3);
}

/* ==========================================================================
 * The flames
 * ========================================================================== */

/* Two flames opposite each other and a trail of ten sprites behind each. targetZ is the radius of the
 * ellipse. */
void soul_flames_create(struct Actor *obj)
{
    struct Actor *flame;
    struct Actor *other;
    struct Actor *trail;
    struct Sprite *sprite;
    struct SpriteNode *node;
    s32 i;

    if (obj->sprite->flags.animDone)
    {
        PLAY_ONCE(obj, SOUL_LOWERS_ARM);
        play_sound(SE_CAST, -1);

        flame = actor_spawn_child(obj, SPRITE_SOUL_FLAME, NULL);
        flame->flags.noShadow = 1;
        flame->targetX = ANGLE_TO_SPIN(64);
        flame->targetZ = PIXELS(80);
        flame->posX = PIXELS(47) - (flame->targetZ * COSINE(SPIN_TO_ANGLE(flame->targetX))) / 256;
        flame->posY = PIXELS(108) - (flame->targetZ * SINE(SPIN_TO_ANGLE(flame->targetX))) / 256;
        flame->posZ = 0;

        sprite = flame->sprite;
        sprite->scaleY = 4;
        sprite->scaleX = 4;
        flame->state = soul_flames_start;

        other = actor_spawn_child(flame, SPRITE_SOUL_FLAME, NULL);
        other->flags.noShadow = 1;
        other->posX = PIXELS(47) - (flame->targetZ * COSINE(SPIN_TO_ANGLE(flame->targetX) + 128)) / 256;
        other->posY = PIXELS(108) - (flame->targetZ * SINE(SPIN_TO_ANGLE(flame->targetX) + 128)) / 256;
        other->posZ = 0;
        sprite = other->sprite;
        sprite->scaleY = 4;
        sprite->scaleX = 4;
        other->state = soul_flames_follow;

        trail = actor_spawn_child(other, SPRITE_SOUL_FLAME, NULL);
        trail->flags.noShadow = 1;
        sprite = trail->sprite;
        sprite->scaleY = 4;
        sprite->scaleX = 4;
        node = ACTOR_NODE(trail);
        DRAW_AT_NODES(trail);

        for (i = 1; i < 20; i++)
        {
            if (MOD(i - 1, 10) != 0)
                node->flags.hidden = 1;

            if (i < 10)
                node->next = sprite_node_alloc(flame->posX, flame->posY, flame->posZ);
            else
                node->next = sprite_node_alloc(other->posX, other->posY, other->posZ);

            node = node->next;
        }

        if (MOD(19, 10) != 0)
            node->next->flags.hidden = 1;
        node->next = NULL;
        obj->state = soul_flames_end;
    }
}

void soul_flames_start(struct Actor *obj)
{
    s32 pos = 0;
    s32 rows;

    for (rows = obj->work.script.skip; rows > 0; rows--)
    {
        while (gSoulFlameScript[pos++] != 0)
            ;
    }

    obj->work.script.pos = pos;
    obj->dy = gSoulFlameScript[pos];
    obj->work.script.pos = pos + 1;
    obj->dh = SQRT(1220) / 2; /* 17: the radius in the end */

    if (obj->dy < 0)
    {
        u8 angle = SPIN_TO_ANGLE(obj->targetX);

        obj->u.dx = angle <= 128 ? -128 : 128;
    }
    else
    {
        obj->u.dx = ((s8)(SPIN_TO_ANGLE(obj->targetX))) < 0 ? FIXED(1.5) : FIXED(0.5);
    }

    obj->targetY = obj->dy << 3;
    obj->state = soul_flames_circle;
}

/* Puts a flame on the ellipse around the heroes, `turn` / 256 of a turn before the leader; the ellipse has
 * the leader's radius (targetZ). */
static inline void flame_place(struct Actor *flame, const struct Actor *leader, s32 turn)
{
    flame->posX = PIXELS(47) -
                  (leader->targetZ * COSINE(SPIN_TO_ANGLE(leader->targetX) + turn)) / 256 * FIXED(2.5) / 256;
    flame->posY = PIXELS(108) - (leader->targetZ * SINE(SPIN_TO_ANGLE(leader->targetX) + turn)) / 256;
}

/* One frame of the leading flame: the smaller the ellipse, the bigger the sprite. */
static inline void flame_move(struct Actor *flame)
{
    s32 scale = DIV(PIXELS(80) - flame->targetZ, 80 - flame->dh);
    struct Sprite *sprite = flame->sprite;

    scale = (scale < 4) ? 4 : scale;
    sprite->scaleX = sprite->scaleY = scale;
    flame->targetX += flame->targetY;
    flame_place(flame, flame, 0);
}

/* The first flame leads. The circle around the heroes gets smaller, and once it has its final size, the
 * flames hurt and follow the script. */
void soul_flames_circle(struct Actor *obj)
{
    obj->targetY = (obj->targetY * 248 + obj->dy * 128) / 256;

    if (obj->targetZ != PIXELS(obj->dh))
    {
        obj->targetZ = (obj->targetZ * 248 + obj->dh * PIXELS(8)) / 256;
        if (obj->targetZ - PIXELS(obj->dh) < ONE_PIXEL)
            obj->targetZ = PIXELS(obj->dh);
        if (obj->targetZ == PIXELS(obj->dh))
        {
            contact_list_add_enemy(obj);
            contact_list_add_enemy(obj->child);
            obj->child->handlers[CONTACT_BODY] = soul_flames_touch;
            obj->handlers[CONTACT_BODY] = soul_flames_touch;
            play_sound(SE_WHIRR, -1);
        }
    }

    flame_move(obj);
    if (obj->dy < 0)
    {
        if (ANGLE_TO_SPIN(obj->u.dx) < obj->targetX)
            return;
    }
    else if (obj->targetX < ANGLE_TO_SPIN(obj->u.dx))
    {
        return;
    }

    if (obj->targetZ == PIXELS(obj->dh))
        obj->dy = gSoulFlameScript[obj->work.script.pos++];
    if (obj->dy > 0)
    {
        obj->u.dx += FIXED(1);
    }
    else if (obj->dy < 0)
    {
        obj->u.dx -= FIXED(1);
    }
    else
    {
        sound_stop_song(SE_WHIRR);
        obj->u.dx = 0;
        obj->state = soul_flames_fly_off;
    }
}

void soul_flames_fly_off(struct Actor *obj)
{
    obj->u.dx += FIXED(0.2);
    obj->targetZ += obj->u.dx;
    if (obj->targetZ < PIXELS(80))
    {
        flame_move(obj);
    }
    else
    {
        actor_release(obj->child->child);
        actor_release(obj->child);
        actor_release(obj);
    }
}

/* The other flame: half a turn behind. It also moves the trails, of which every fifth sprite blinks. */
void soul_flames_follow(struct Actor *obj)
{
    struct Actor *leader = obj->part->body.child;
    u32 n = 0;
    struct SpriteNode *node = ACTOR_NODE(obj->child);

    while (node != NULL)
    {
        if (MOD(n, 5) == 0)
            node->flags.hidden ^= 1;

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

    flame_place(obj, leader, 128);
    obj->posZ = leader->posZ;
    obj->sprite->scaleX = obj->child->sprite->scaleX = leader->sprite->scaleX;
    obj->sprite->scaleY = obj->child->sprite->scaleY = leader->sprite->scaleY;
}

s32 soul_flames_touch(struct Actor *obj, struct Actor *hero, s32 face)
{
    effect_spawn_at(EFFECT_SOUL_FLAME_HITS, POS_PX(obj), hero);
    return enemy_attack_hit(obj, hero, face);
}

void soul_flames_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY(obj, SOUL_STANDS);
        obj->state = NULL;
    }
}

/* ==========================================================================
 * Short steps of both attacks
 * ========================================================================== */

void soul_fists_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        PLAY(obj, SOUL_STANDS);
        obj->state = NULL;
    }
}

void soul_fists_arrive(struct Actor *obj)
{
    obj->vx = 0;

    if (!soul_fists_step(obj))
    {
        obj->targetX = ANGLE_TO_SPIN(FIRST_FIST_ANGLE);
        obj->child->targetX = ANGLE_TO_SPIN(SECOND_FIST_ANGLE);
        path_set_frames(obj, 60);
        obj->state = soul_fists_wind_up;
    }
}

/* The argument: the row of gSoulFlameScript. */
s32 soul_flames(struct Actor *obj)
{
    obj->state = soul_flames_charge;
    return 1;
}

/* The argument: the row of gSoulFistScript. */
s32 soul_fists(struct Actor *obj)
{
    obj->state = soul_fists_charge;
    return 1;
}

void soul_flames_charge(struct Actor *obj)
{
    PLAY_ONCE(obj, SOUL_POINTS_UP);
    effect_spawn_at(EFFECT_SOUL_FLAMES_CHARGE, POS_PX(obj), obj);
    play_sound(SE_APPARITION, -1);
    obj->state = soul_flames_create;
}

void soul_fists_charge(struct Actor *obj)
{
    PLAY_LOOP(obj, SOUL_DRAWS_ARMS_IN);
    effect_spawn_at(EFFECT_SOUL_QUAKE, POS_PX(obj), obj);
    obj->state = soul_fists_create;
}
