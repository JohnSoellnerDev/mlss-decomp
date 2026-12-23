/* The two attacks of the final battle in which something circles, both by a script: Cackletta's soul swings its
 * two fists round on long arms (the chained balls), and its left arm makes two flames circle around the heroes
 * (the twin orbs). */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/enemies/final_battle.h"
#include "battle/enemies/shot.h"
#include "effect/battle_effects.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/actor_touch_flags.h"
#include "struct/battle_sound.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "system/ram_routines.h"
#include "system/sound.h"

/* All parts of the soul play the action together. */
enum SoulAction
{
    SOUL_STANDS = 0,
    SOUL_DRAWS_ARMS_IN = 24,
    SOUL_WITHOUT_ARMS = 25,
    SOUL_POINTS_UP = 32, /* with the left arm */
    SOUL_LOWERS_ARM = 33,
    SOUL_LOOKS_UP = 39, /* without arms; its eyes flash */
    SOUL_LOOKS_DOWN = 40
};

enum FinalBattleSprite
{
    SPRITE_TWIN_ORB = 0x4034 /* a flame */
};

enum FinalBattleEffect
{
    EFFECT_SOUL_ARMS_BACK = 0x2AB7, /* the map shakes */
    EFFECT_TWIN_ORBS_CHARGE = 0x2AC7, /* dark, with a circle of light; the map shakes */
    EFFECT_TWIN_ORB_HITS = 0x2ADB
};

/* How high the two balls of a swing are (gChainBallScript) */
enum ChainBallHeights
{
    BALLS_LOW = 1,
    BALLS_SECOND_HIGH = 2,
    BALLS_FIRST_HIGH = 3,
    BALLS_HIGH = 4
};

/* The ellipse the balls swing on: half its width in pixels, and its height in 256ths of the width */
#define ELLIPSE_RADIUS 160
#define ELLIPSE_HEIGHT 0x8C
/* The angles at which the two balls come to it */
#define FIRST_BALL_ANGLE 0xD8
#define SECOND_BALL_ANGLE 0x28
/* A point of the ellipse from its centre, in pixels */
#define ELLIPSE_OFFSET_X(angle) (((gCosineTable[angle] / 0x40) * ELLIPSE_RADIUS) / 0x100)
#define ELLIPSE_OFFSET_Y(angle) \
    ((((gSineTable[angle] / 0x40) * ELLIPSE_RADIUS) / 0x100) * ELLIPSE_HEIGHT / 0x100)

/* Swings as pairs of speed (its sign is the direction) and, for the chained balls, how high they are; 0 ends
 * a row. */
extern s8 gChainBallScript[];
extern s8 gTwinOrbScript[];

/* The head (the main part) looks down for a low ball and up for a high one. */
#define LOOK_AT_BALL(part, ball)                                     \
    if ((ball)->dh < 30)                                             \
    {                                                                \
        if ((part)->body.sprite->anim != SOUL_LOOKS_DOWN)            \
            sprite_set_action(&(part)->body, SOUL_LOOKS_DOWN, 0, 0); \
    }                                                                \
    else if ((part)->body.sprite->anim != SOUL_LOOKS_UP)             \
        sprite_set_action(&(part)->body, SOUL_LOOKS_UP, 0, 0);

/* The two balls, and one more actor for the lumps both arms are made of, the links: a list of nine points and
 * its child for the tenth. */
void chain_balls_create(struct Actor *obj)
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
        child->state = chain_balls_rise;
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

void chain_balls_rise(struct Actor *obj)
{
    path_set_end(obj, TO_PIXELS(obj->part->body.baseX) - ELLIPSE_OFFSET_X(FIRST_BALL_ANGLE),
                 TO_PIXELS(obj->part->body.baseY) - ELLIPSE_OFFSET_Y(FIRST_BALL_ANGLE), 60, 0x100);
    path_set_end(obj->child, TO_PIXELS(obj->part->body.baseX) - ELLIPSE_OFFSET_X(SECOND_BALL_ANGLE),
                 TO_PIXELS(obj->part->body.baseY) - ELLIPSE_OFFSET_Y(SECOND_BALL_ANGLE), 60, 0x100);
    path_set_speed(obj, 0x200);
    path_set_speed(obj->child, 0x200);
    obj->state = chain_balls_arrive;
}

/* How high the first ball flies */
static inline s32 first_ball_height(struct Actor *obj)
{
    s32 height;

    switch (gChainBallScript[obj->work.script.pos + 1])
    {
    case BALLS_LOW:
        height = 0;
        break;
    case BALLS_SECOND_HIGH:
        height = 0;
        break;
    case BALLS_FIRST_HIGH:
        height = 80;
        break;
    case BALLS_HIGH:
        height = 80;
        break;
    }
    return height;
}

/* The same for the second ball */
static inline s32 second_ball_height(struct Actor *obj)
{
    s32 height;

    switch (gChainBallScript[obj->work.script.pos + 1])
    {
    case BALLS_LOW:
        height = 0;
        break;
    case BALLS_SECOND_HIGH:
        height = 80;
        break;
    case BALLS_FIRST_HIGH:
        height = 0;
        break;
    case BALLS_HIGH:
        height = 80;
        break;
    }
    return height;
}

/* Puts a ball at its angle (targetX, FULL_SPIN once around) on the ellipse around the owner. */
static inline void chain_ball_place(struct Actor *ball, const struct Actor *owner)
{
    ball->posX = owner->baseX - (gCosineTable[SPIN_TO_ANGLE(ball->targetX) & 0xFF] / 0x40) * ELLIPSE_RADIUS;
    ball->posY = owner->baseY - ((gSineTable[SPIN_TO_ANGLE(ball->targetX) & 0xFF] / 0x40) *
                                 (ELLIPSE_RADIUS * ELLIPSE_HEIGHT)) /
                                    0x100;
}

/* The balls come to the angles at which the swings start, a fifth of the way each frame. Then u.dx is the angle
 * where a swing ends, dy its speed, targetY the speed right now. */
void chain_balls_wind_up(struct Actor *obj)
{
    struct Actor *owner = &obj->part->body;
    struct Actor *child;
    s32 pos;
    s32 count;

    obj->targetX = (obj->targetX * 0xCC + ANGLE_TO_SPIN(0xC0) * 0x34) / 0x100;
    chain_ball_place(obj, owner);
    child = obj->child;
    child->targetX = (child->targetX * 0xCC + ANGLE_TO_SPIN(0x40) * 0x34) / 0x100;
    chain_ball_place(child, owner);
    if (path_advance(obj))
        return;
    pos = 0;
    for (count = obj->work.script.skip; count > 0; count--)
    {
        while (gChainBallScript[pos++] != 0)
            ;
    }
    obj->work.script.pos = pos;
    obj->targetY = 0;
    obj->dh = first_ball_height(obj);
    obj->child->dh = second_ball_height(obj);
    obj->dy = gChainBallScript[obj->work.script.pos] << 4;
    obj->work.script.pos += 2;
    if (obj->dy < 0)
        obj->u.dx = (u8)(SPIN_TO_ANGLE(obj->targetX)) <= 0xC0 ? -0x40 : 0xC0;
    else
        obj->u.dx = (u8)(SPIN_TO_ANGLE(obj->targetX)) > 0xBF ? 0x1C0 : 0xC0;
    obj->state = chain_balls_swing;
}

static inline struct Actor *swing_owner(struct Actor *obj)
{
    return &obj->part->body;
}

/* A swing goes half or all the way round, and each ball low enough to hit or high enough to miss. The head looks
 * up or down as a warning. */
void chain_balls_swing(struct Actor *obj)
{
    struct Actor *owner = swing_owner(obj);
    s32 speed = obj->targetY * 31;
    struct ActorPart *head;
    u16 angle;
    s16 offset;
    s16 oldOffset;

    speed = (obj->dy + speed) * 8;
    obj->targetY = speed / 0x100;

    angle = obj->targetX;
    obj->targetX += obj->targetY;
    offset = obj->targetX - ANGLE_TO_SPIN(0x20);
    oldOffset = angle - ANGLE_TO_SPIN(0x20);
    if ((offset < 0 && oldOffset > 0) || (offset > 0 && oldOffset < 0))
        play_sound(SE_KNOCK, -1);

    for (head = obj->part; !(head->template->status & IS_MAIN_PART); head = head->link)
        ;

    angle = obj->targetX;
    if (angle > 0 && angle < ANGLE_TO_SPIN(0x58) && obj->dy < 0)
    {
        LOOK_AT_BALL(head, obj);
    }

    if (angle > ANGLE_TO_SPIN(0x28) && angle < ANGLE_TO_SPIN(0x80) && obj->dy > 0)
    {
        LOOK_AT_BALL(head, obj->child);
    }

    if (angle > ANGLE_TO_SPIN(0xA8) && obj->dy > 0)
    {
        LOOK_AT_BALL(head, obj);
    }

    if (angle > ANGLE_TO_SPIN(0x80) && angle < ANGLE_TO_SPIN(0xE8) && obj->dy < 0)
    {
        LOOK_AT_BALL(head, obj->child);
    }

    chain_ball_place(obj, owner);
    obj->posZ = (obj->posZ * 0xF3 + obj->dh * PIXELS(0xD)) / 0x100;

    obj->child->targetX = (obj->child->targetX * 0xCC + (obj->targetX - ANGLE_TO_SPIN(0x80)) * 0x34) / 0x100;
    chain_ball_place(obj->child, owner);
    obj->child->posZ = (obj->child->posZ * 0xF3 + obj->child->dh * PIXELS(0xD)) / 0x100;

    if (obj->dy < 0)
    {
        if (ANGLE_TO_SPIN(obj->u.dx) < obj->targetX)
            return;
    }
    else if (obj->targetX < ANGLE_TO_SPIN(obj->u.dx))
        return;

    obj->dy = *(gChainBallScript + obj->work.script.pos) << 4;
    if (obj->dy != 0)
    {
        if (obj->dy > 0)
            obj->u.dx += 0x100;
        else
            obj->u.dx -= 0x100;

        obj->dh = first_ball_height(obj);
        obj->child->dh = second_ball_height(obj);
        obj->work.script.pos += 2;
    }
    else
    {
        path_set_end(obj, TO_PIXELS(obj->part->body.baseX), TO_PIXELS(obj->part->body.baseY), 32, 0x100);
        path_set_end(obj->child, TO_PIXELS(obj->part->body.baseX), TO_PIXELS(obj->part->body.baseY), 32,
                     0x100);
        path_set_speed(obj, 0x400);
        path_set_speed(obj->child, 0x400);
        obj->state = chain_balls_draw_in;
    }
}

/* path_step returns a u8, but chain_balls_step narrows its two results only once it has both, as if it
 * returned an int. */
#define PATH_STEP_INT(obj) (((s32 (*)(struct Actor *))path_step)(obj))

/* Both balls go on along their paths; false once neither moves any more. */
static inline bool chain_balls_step(struct Actor *obj)
{
    s32 bodyMoving = PATH_STEP_INT(obj);
    s32 childMoving = PATH_STEP_INT(obj->child);
    s32 negBody = -(u8)bodyMoving;

    return (-(u8)childMoving | negBody) < 0;
}

void chain_balls_draw_in(struct Actor *obj)
{
    if (!chain_balls_step(obj))
    {
        actor_release(obj->child->child->child);
        actor_release(obj->child->child);
        actor_release(obj->child);
        actor_release(obj);
        obj = &obj->part->body;
        sprite_set_action(obj, SOUL_DRAWS_ARMS_IN, 0, 0);
        obj->sprite->flags.mode = ANIM_LOOP;
        effect_spawn_at(EFFECT_SOUL_ARMS_BACK, POS_PX(obj), obj);
        obj->state = chain_balls_end;
    }
}

/* The way from the owner to a ball (dx, dy, dz), and how far from the owner the links start: 36 pixels (ofsX,
 * ofsY) */
#define CHAIN_SPAN(owner, ball, progress)                             \
    {                                                                 \
        dx = (ball)->posX - (owner)->posX;                            \
        dy = (ball)->posY - (owner)->posY;                            \
        dz = (ball)->posZ - ((owner)->posZ + PIXELS(32));             \
        len = SQRT((dx / 16 * dx) / 16 + (dy * (dy / 16)) / 16) * 16; \
        if (len < 36)                                                 \
            len = 36;                                                 \
        ofsX = DIV(dx * 36 * (progress), len);                        \
        ofsY = DIV(dy * PIXELS(36), len) * ELLIPSE_HEIGHT / 0x100;    \
    }

/* Links on that way, from place `last` of 5 (the ball) down to 0 */
#define CHAIN_LINKS(owner, last)                                      \
    {                                                                 \
        i = last;                                                     \
        while (true)                                                  \
        {                                                             \
            node->x = DIV((dx - ofsX) * i, 5) + ofsX + (owner)->posX; \
            node->y = DIV((dy - ofsY) * i, 5) + ofsY + (owner)->posY; \
            node->z = DIV(dz * i, 5) + (owner)->posZ + PIXELS(32);    \
            node = node->next;                                        \
            if (--i < 0)                                              \
                break;                                                \
        }                                                             \
    }

/* Five links to each ball. They start 36 pixels from the owner; vx of the first ball: how much of that has come
 * already (0x100: all). */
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
    if (other->vx > 0x100)
        other->vx = 0x100;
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

/* Two flames opposite each other and a trail of ten sprites behind each. targetZ is the radius of the ellipse. */
void twin_orbs_create(struct Actor *obj)
{
    struct Actor *orbA;
    struct Actor *orbB;
    struct Actor *trail;
    struct Sprite *sprite;
    struct DrawNode *list;
    struct SpriteNode *node;
    s32 i;

    if (obj->sprite->flags.animDone)
    {
        PLAY_ONCE(obj, SOUL_LOWERS_ARM);
        play_sound(SE_CAST, -1);

        orbA = actor_spawn_child(obj, SPRITE_TWIN_ORB, NULL);
        orbA->flags.noShadow = 1;
        orbA->targetX = ANGLE_TO_SPIN(0x40);
        orbA->targetZ = PIXELS(80);
        orbA->posX =
            PIXELS(47) - (orbA->targetZ * (gCosineTable[SPIN_TO_ANGLE(orbA->targetX) & 0xFF] / 0x40)) / 0x100;
        orbA->posY =
            PIXELS(108) - (orbA->targetZ * (gSineTable[SPIN_TO_ANGLE(orbA->targetX) & 0xFF] / 0x40)) / 0x100;
        orbA->posZ = 0;
        sprite = orbA->sprite;
        sprite->scaleY = 4;
        sprite->scaleX = 4;
        orbA->state = twin_orbs_start;

        orbB = actor_spawn_child(orbA, SPRITE_TWIN_ORB, NULL);
        orbB->flags.noShadow = 1;
        orbB->posX =
            PIXELS(47) -
            (orbA->targetZ * (gCosineTable[(SPIN_TO_ANGLE(orbA->targetX) + 0x80) & 0xFF] / 0x40)) / 0x100;
        orbB->posY =
            PIXELS(108) -
            (orbA->targetZ * (gSineTable[(SPIN_TO_ANGLE(orbA->targetX) + 0x80) & 0xFF] / 0x40)) / 0x100;
        orbB->posZ = 0;
        sprite = orbB->sprite;
        sprite->scaleY = 4;
        sprite->scaleX = 4;
        orbB->state = twin_orbs_follow;

        trail = actor_spawn_child(orbB, SPRITE_TWIN_ORB, NULL);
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
                node->next = sprite_node_alloc(orbA->posX, orbA->posY, orbA->posZ);
            else
                node->next = sprite_node_alloc(orbB->posX, orbB->posY, orbB->posZ);
            node = node->next;
        }
        if (MOD(19, 10) != 0)
            node->next->flags.hidden = 1;
        node->next = NULL;
        obj->state = twin_orbs_end;
    }
}

void twin_orbs_start(struct Actor *obj)
{
    s32 pos = 0;
    s32 rows;

    for (rows = obj->work.script.skip; rows > 0; rows--)
    {
        while (gTwinOrbScript[pos++] != 0)
            ;
    }
    obj->work.script.pos = pos;
    obj->dy = gTwinOrbScript[pos];
    obj->work.script.pos = pos + 1;
    obj->dh = SQRT(0x4C4) / 2; /* 17: the radius in the end */
    if (obj->dy < 0)
    {
        u8 angle = SPIN_TO_ANGLE(obj->targetX);

        obj->u.dx = angle <= 0x80 ? -0x80 : 0x80;
    }
    else
    {
        obj->u.dx = ((s8)(SPIN_TO_ANGLE(obj->targetX))) < 0 ? 0x180 : 0x80;
    }
    obj->targetY = obj->dy << 3;
    obj->state = twin_orbs_circle;
}

/* Puts an orb on the ellipse around the heroes, `turn` / 256 of a turn before the leader; the ellipse has the
 * leader's radius (targetZ). */
static inline void orb_place(struct Actor *orb, const struct Actor *leader, s32 turn)
{
    orb->posX = PIXELS(47) -
                (leader->targetZ * (gCosineTable[(SPIN_TO_ANGLE(leader->targetX) + turn) & 0xFF] / 0x40)) /
                    0x100 * 0x280 / 0x100;
    orb->posY =
        PIXELS(108) -
        (leader->targetZ * (gSineTable[(SPIN_TO_ANGLE(leader->targetX) + turn) & 0xFF] / 0x40)) / 0x100;
}

/* One frame of the leading orb: the smaller the ellipse, the bigger the sprite. */
static inline void orb_move(struct Actor *orb)
{
    s32 scale = DIV(PIXELS(80) - orb->targetZ, 80 - orb->dh);
    struct Sprite *sprite = orb->sprite;

    scale = (scale < 4) ? 4 : scale;
    sprite->scaleX = sprite->scaleY = scale;
    orb->targetX += orb->targetY;
    orb_place(orb, orb, 0);
}

/* The first orb leads. The circle around the heroes gets smaller, and once it has its final size, the orbs
 * hurt and follow the script. */
void twin_orbs_circle(struct Actor *obj)
{
    obj->targetY = (obj->targetY * 0xF8 + obj->dy * 0x80) / 0x100;
    if (obj->targetZ != PIXELS(obj->dh))
    {
        obj->targetZ = (obj->targetZ * 0xF8 + obj->dh * PIXELS(8)) / 0x100;
        if (obj->targetZ - PIXELS(obj->dh) < ONE_PIXEL)
            obj->targetZ = PIXELS(obj->dh);
        if (obj->targetZ == PIXELS(obj->dh))
        {
            contact_list_add_enemy(obj);
            contact_list_add_enemy(obj->child);
            obj->child->handlers[CONTACT_BODY] = twin_orbs_touch;
            obj->handlers[CONTACT_BODY] = twin_orbs_touch;
            play_sound(SE_WHIRR, -1);
        }
    }
    orb_move(obj);
    if (obj->dy < 0)
    {
        if (ANGLE_TO_SPIN(obj->u.dx) < obj->targetX)
            return;
    }
    else if (obj->targetX < ANGLE_TO_SPIN(obj->u.dx))
        return;
    if (obj->targetZ == PIXELS(obj->dh))
        obj->dy = gTwinOrbScript[obj->work.script.pos++];
    if (obj->dy > 0)
    {
        obj->u.dx += 0x100;
    }
    else if (obj->dy < 0)
    {
        obj->u.dx -= 0x100;
    }
    else
    {
        sound_stop_song(SE_WHIRR);
        obj->u.dx = 0;
        obj->state = twin_orbs_fly_off;
    }
}

void twin_orbs_fly_off(struct Actor *obj)
{
    obj->u.dx += 0x33;
    obj->targetZ += obj->u.dx;
    if (obj->targetZ < PIXELS(80))
    {
        orb_move(obj);
    }
    else
    {
        actor_release(obj->child->child);
        actor_release(obj->child);
        actor_release(obj);
    }
}

/* The other orb: half a turn behind. It also moves the trails, of which every fifth sprite blinks. */
void twin_orbs_follow(struct Actor *obj)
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

    orb_place(obj, leader, 0x80);
    obj->posZ = leader->posZ;
    obj->sprite->scaleX = obj->child->sprite->scaleX = leader->sprite->scaleX;
    obj->sprite->scaleY = obj->child->sprite->scaleY = leader->sprite->scaleY;
}

s32 twin_orbs_touch(struct Actor *obj, struct Actor *hero, s32 kind)
{
    effect_spawn_at(EFFECT_TWIN_ORB_HITS, POS_PX(obj), hero);
    return enemy_attack_hit(obj, hero, kind);
}

void twin_orbs_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, SOUL_STANDS, 0, 0);
        obj->state = NULL;
    }
}

void chain_balls_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, SOUL_STANDS, 0, 0);
        obj->state = NULL;
    }
}

void chain_balls_arrive(struct Actor *obj)
{
    obj->vx = 0;
    if (!chain_balls_step(obj))
    {
        obj->targetX = ANGLE_TO_SPIN(FIRST_BALL_ANGLE);
        obj->child->targetX = ANGLE_TO_SPIN(SECOND_BALL_ANGLE);
        path_set_frames(obj, 60);
        obj->state = chain_balls_wind_up;
    }
}

/* The argument: the row of gTwinOrbScript. */
s32 twin_orbs(struct Actor *obj)
{
    obj->state = twin_orbs_charge;
    return 1;
}

/* The argument: the row of gChainBallScript. */
s32 chain_balls(struct Actor *obj)
{
    obj->state = chain_balls_charge;
    return 1;
}

void twin_orbs_charge(struct Actor *obj)
{
    PLAY_ONCE(obj, SOUL_POINTS_UP);
    effect_spawn_at(EFFECT_TWIN_ORBS_CHARGE, POS_PX(obj), obj);
    play_sound(SE_APPARITION, -1);
    obj->state = twin_orbs_create;
}

void chain_balls_charge(struct Actor *obj)
{
    PLAY_LOOP(obj, SOUL_DRAWS_ARMS_IN);
    effect_spawn_at(EFFECT_SOUL_QUAKE, POS_PX(obj), obj);
    obj->state = chain_balls_create;
}
