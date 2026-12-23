/* The two attacks of the final battle in which something circles: two chained balls that Cackletta's soul, or
 * what is left of her, swings round by a script, and the pair of rings of the Left Arm. */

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

/* Ellipse radii in 1/256 pixel units, and the table index of each orbit slot. */
#define ELLIPSE_RADIUS_X 0xA0
#define ELLIPSE_RADIUS_Y 0x8C
#define ELLIPSE_SLOT_A 216
#define ELLIPSE_SLOT_B 40
/* Offset of an ellipse point from the centre, scaled by the table's 0x4000 unit. */
#define ELLIPSE_OFFSET_X(slot) (((gCosineTable[slot] / 0x40) * ELLIPSE_RADIUS_X) / 0x100)
#define ELLIPSE_OFFSET_Y(slot) \
    ((((gSineTable[slot] / 0x40) * ELLIPSE_RADIUS_X) / 0x100) * ELLIPSE_RADIUS_Y / 0x100)

/* Swings as pairs of speed (its sign is the direction) and, for the chained balls, how high they are; 0 ends
 * a row. */
extern s8 gChainBallScript[];
extern s8 gTwinOrbScript[];

/* The main part looks down for a low ball and up for a high one. */
#define LOOK_AT_BALL(part, ball)                          \
    if ((ball)->dh < 30)                                  \
    {                                                     \
        if ((part)->body.sprite->anim != 0x28)            \
            sprite_set_action(&(part)->body, 0x28, 0, 0); \
    }                                                     \
    else if ((part)->body.sprite->anim != 0x27)           \
        sprite_set_action(&(part)->body, 0x27, 0, 0);

/* Two balls, and one more actor for the links of both chains: a list of nine points and its child for the
 * tenth. */
void chain_balls_create(struct Actor *obj)
{
    struct Actor *part;
    struct SpriteNode *node;
    struct SpriteNode *link;
    s32 i;

    if (obj->sprite->flags.animDone)
    {
        PLAY_LOOP(obj, 0x19);
        part = actor_spawn_child(obj, 0x4032, NULL);
        part->showFlags.shadow = 2;
        part->flags.flatShadow = 1;
        part->state = chain_balls_rise;
        part = actor_spawn_child(part, 0x4031, NULL);
        part->showFlags.shadow = 2;
        part->flags.flatShadow = 1;
        part = actor_spawn_child(part, SPRITE_SOUL_ARM_PART, NULL);
        part->showFlags.shadow = 2;
        part->flags.flatShadow = 1;
        contact_list_add_enemy(part);
        link = ACTOR_NODE(part);
        part->node = draw_node_take();
        part->node->sprite = part->sprite;
        part->node->chain = link;
        for (i = 0; i < 8; i++)
        {
            node = sprite_node_alloc(part->posX, part->posY, part->posZ);
            link->next = node;
            link = node;
        }
        node->next = NULL;
        part->state = chain_links_place;
        part = actor_spawn_child(part, SPRITE_SOUL_ARM_PART, NULL);
        part->showFlags.shadow = 2;
        part->flags.flatShadow = 1;
        contact_list_add_enemy(part);
        play_sound(SE_APPARITION, -1);
        obj->state = NULL;
    }
}

void chain_balls_rise(struct Actor *obj)
{
    path_set_end(obj, TO_PIXELS(obj->part->body.baseX) - ELLIPSE_OFFSET_X(ELLIPSE_SLOT_A),
                 TO_PIXELS(obj->part->body.baseY) - ELLIPSE_OFFSET_Y(ELLIPSE_SLOT_A), 0x3C, 0x100);
    path_set_end(obj->child, TO_PIXELS(obj->part->body.baseX) - ELLIPSE_OFFSET_X(ELLIPSE_SLOT_B),
                 TO_PIXELS(obj->part->body.baseY) - ELLIPSE_OFFSET_Y(ELLIPSE_SLOT_B), 0x3C, 0x100);
    path_set_speed(obj, 0x200);
    path_set_speed(obj->child, 0x200);
    obj->state = chain_balls_arrive;
}

/* How high the first ball flies; heights 1: both low, 2: the second high, 3: the first high, 4: both high */
static inline s32 first_ball_height(struct Actor *obj)
{
    s32 height;

    switch (gChainBallScript[obj->work.script.pos + 1])
    {
    case 1:
        height = 0;
        break;
    case 2:
        height = 0;
        break;
    case 3:
        height = 0x50;
        break;
    case 4:
        height = 0x50;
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
    case 1:
        height = 0;
        break;
    case 2:
        height = 0x50;
        break;
    case 3:
        height = 0;
        break;
    case 4:
        height = 0x50;
        break;
    }
    return height;
}

/* Puts a chained ball at its angle (targetX) on the ellipse around the owner. */
static inline void chain_ball_place(struct Actor *ball, const struct Actor *owner)
{
    ball->posX = owner->baseX - (gCosineTable[SPIN_TO_ANGLE(ball->targetX) & 0xFF] / 0x40) * 0xA0;
    ball->posY = owner->baseY - ((gSineTable[SPIN_TO_ANGLE(ball->targetX) & 0xFF] / 0x40) * 0x5780) / 0x100;
}

/* The angles settle at the start of the swing. */
void chain_balls_wind_up(struct Actor *obj)
{
    struct Actor *group = &obj->part->body;
    struct Actor *child;
    s32 pos;
    s32 count;

    obj->targetX = (obj->targetX * 0xCC + 0x270000) / 0x100;
    chain_ball_place(obj, group);
    child = obj->child;
    child->targetX = (child->targetX * 0xCC + 0xD0000) / 0x100;
    chain_ball_place(child, group);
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

static inline struct Actor *sway_group(struct Actor *obj)
{
    return &obj->part->body;
}

/* A swing goes half or all the way round, and each ball low enough to hit or high enough to miss. The main
 * part looks up or down as a warning. */
void chain_balls_swing(struct Actor *obj)
{
    struct Actor *group = sway_group(obj);
    s32 velocity = obj->targetY * 31;
    struct ActorPart *member;
    u16 angle;
    s16 offset;
    s16 oldOffset;

    velocity = (obj->dy + velocity) * 8;
    obj->targetY = velocity / 0x100;

    angle = obj->targetX;
    obj->targetX += obj->targetY;
    offset = obj->targetX - PIXELS(32);
    oldOffset = angle - 0x2000;
    if ((offset < 0 && oldOffset > 0) || (offset > 0 && oldOffset < 0))
        play_sound(SE_KNOCK, -1);

    for (member = obj->part; !(member->template->status & IS_MAIN_PART); member = member->link)
        ;

    angle = obj->targetX;
    if (angle > 0 && angle < 0x5800 && obj->dy < 0)
    {
        LOOK_AT_BALL(member, obj);
    }

    if (angle > 0x2800 && angle < 0x8000 && obj->dy > 0)
    {
        LOOK_AT_BALL(member, obj->child);
    }

    if (angle > 0xA800 && obj->dy > 0)
    {
        LOOK_AT_BALL(member, obj);
    }

    if (angle > 0x8000 && angle < 0xE800 && obj->dy < 0)
    {
        LOOK_AT_BALL(member, obj->child);
    }

    chain_ball_place(obj, group);
    obj->posZ = (obj->posZ * 0xF3 + obj->dh * 0xD00) / 0x100;

    obj->child->targetX = (obj->child->targetX * 0xCC + (obj->targetX - PIXELS(128)) * 0x34) / 0x100;
    chain_ball_place(obj->child, group);
    obj->child->posZ = (obj->child->posZ * 0xF3 + obj->child->dh * 0xD00) / 0x100;

    if (obj->dy < 0)
    {
        if (PIXELS(obj->u.dx) < obj->targetX)
            return;
    }
    else if (obj->targetX < PIXELS(obj->u.dx))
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
        path_set_end(obj, TO_PIXELS(obj->part->body.baseX), TO_PIXELS(obj->part->body.baseY), 0x20, 0x100);
        path_set_end(obj->child, TO_PIXELS(obj->part->body.baseX), TO_PIXELS(obj->part->body.baseY), 0x20,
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
        sprite_set_action(obj, 0x18, 0, 0);
        obj->sprite->flags.mode = ANIM_LOOP;
        effect_spawn_at(0x2AB7, POS_PX(obj), obj);
        obj->state = chain_balls_end;
    }
}

/* The way from the owner to a ball (dx, dy, dz), and how far from the owner the links start: 36 pixels (ofsX,
 * ofsY) */
#define CHAIN_SPAN(owner, ball, progress)                             \
    {                                                                 \
        dx = (ball)->posX - (owner)->posX;                            \
        dy = (ball)->posY - (owner)->posY;                            \
        dz = (ball)->posZ - ((owner)->posZ + 0x2000);                 \
        len = SQRT((dx / 16 * dx) / 16 + (dy * (dy / 16)) / 16) * 16; \
        if (len < 0x24)                                               \
            len = 0x24;                                               \
        ofsX = DIV(dx * 36 * (progress), len);                        \
        ofsY = DIV(dy * 0x2400, len) * 0x8C / 0x100;                  \
    }

/* Links on that way, from place `last` of 5 (the ball) down to 0 */
#define CHAIN_LINKS(owner, last)                                      \
    {                                                                 \
        i = last;                                                     \
        while (true)                                                  \
        {                                                             \
            node->x = DIV((dx - ofsX) * i, 5) + ofsX + (owner)->posX; \
            node->y = DIV((dy - ofsY) * i, 5) + ofsY + (owner)->posY; \
            node->z = DIV(dz * i, 5) + (owner)->posZ + 0x2000;        \
            node = node->next;                                        \
            if (--i < 0)                                              \
                break;                                                \
        }                                                             \
    }

/* Five links to each ball. They start 36 pixels from the owner. */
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

/* Two orbs opposite each other and a trail of ten sprites behind each. */
void twin_orbs_create(struct Actor *obj)
{
    struct Actor *partA;
    struct Actor *partB;
    struct Actor *trail;
    struct Sprite *sprite;
    struct DrawNode *list;
    struct SpriteNode *node;
    s32 i;

    if (obj->sprite->flags.animDone)
    {
        PLAY_ONCE(obj, 0x21);
        play_sound(SE_CAST, -1);

        partA = actor_spawn_child(obj, 0x4034, NULL);
        partA->flags.noShadow = 1;
        partA->targetX = ANGLE_TO_SPIN(0x40);
        partA->targetZ = PIXELS(80);
        partA->posX = PIXELS(47) -
                      (partA->targetZ * (gCosineTable[SPIN_TO_ANGLE(partA->targetX) & 0xFF] / 0x40)) / 0x100;
        partA->posY = PIXELS(108) -
                      (partA->targetZ * (gSineTable[SPIN_TO_ANGLE(partA->targetX) & 0xFF] / 0x40)) / 0x100;
        partA->posZ = 0;
        sprite = partA->sprite;
        sprite->scaleY = 4;
        sprite->scaleX = 4;
        partA->state = twin_orbs_start;

        partB = actor_spawn_child(partA, 0x4034, NULL);
        partB->flags.noShadow = 1;
        partB->posX =
            PIXELS(47) -
            (partA->targetZ * (gCosineTable[(SPIN_TO_ANGLE(partA->targetX) + 0x80) & 0xFF] / 0x40)) / 0x100;
        partB->posY =
            PIXELS(108) -
            (partA->targetZ * (gSineTable[(SPIN_TO_ANGLE(partA->targetX) + 0x80) & 0xFF] / 0x40)) / 0x100;
        partB->posZ = 0;
        sprite = partB->sprite;
        sprite->scaleY = 4;
        sprite->scaleX = 4;
        partB->state = twin_orbs_follow;

        trail = actor_spawn_child(partB, 0x4034, NULL);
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
                node->next = sprite_node_alloc(partA->posX, partA->posY, partA->posZ);
            else
                node->next = sprite_node_alloc(partB->posX, partB->posY, partB->posZ);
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
    obj->dh = SQRT(0x4C4) / 2;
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
    s32 scale = DIV(PIXELS(80) - orb->targetZ, 0x50 - orb->dh);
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
        obj->targetZ = (obj->targetZ * 0xF8 + obj->dh * 0x800) / 0x100;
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
        if (PIXELS(obj->u.dx) < obj->targetX)
            return;
    }
    else if (obj->targetX < PIXELS(obj->u.dx))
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
    if (obj->targetZ <= 0x4FFF)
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

s32 twin_orbs_touch(struct Actor *obj, struct Actor *partner, s32 kind)
{
    effect_spawn_at(0x2ADB, POS_PX(obj), partner);
    return enemy_attack_hit(obj, partner, kind);
}

void twin_orbs_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

void chain_balls_end(struct Actor *obj)
{
    if (obj->sprite->flags.animDone)
    {
        sprite_set_action(obj, 0, 0, 0);
        obj->state = NULL;
    }
}

void chain_balls_arrive(struct Actor *obj)
{
    obj->vx = 0;
    if (!chain_balls_step(obj))
    {
        obj->targetX = PIXELS(216);
        obj->child->targetX = PIXELS(40);
        path_set_frames(obj, 0x3C);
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
    PLAY_ONCE(obj, 0x20);
    effect_spawn_at(0x2AC7, POS_PX(obj), obj);
    play_sound(SE_APPARITION, -1);
    obj->state = twin_orbs_create;
}

void chain_balls_charge(struct Actor *obj)
{
    PLAY_LOOP(obj, 0x18);
    effect_spawn_at(EFFECT_SOUL_QUAKE, POS_PX(obj), obj);
    obj->state = chain_balls_create;
}
