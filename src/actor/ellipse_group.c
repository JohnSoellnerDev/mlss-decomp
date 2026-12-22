/* The two attacks of the final battle in which something circles: two chained balls that Cackletta's soul, or
 * what is left of her, swings round by a script, and the pair of rings of the Left Arm. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "system/ram_routines.h"
#include "actor/ellipse_group.h"
#include "effect/particle_points.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "battle/partner_contact.h"
#include "actor/actor_inline.h"

/* These return u8; only with s32 does the code match, which tests the two results of path_step together. */
extern s32 path_step(struct Actor *body);
void path_set_end(struct Actor *obj, s32 toX, s32 toY, s32 toH, s32 speed);
extern s32 path_advance(struct Actor *body);
void path_set_frames(struct Actor *body, u32 value);
extern void path_set_speed(struct Actor *body, u32 speed);

/* Ellipse radii in 1/256 pixel units, and the table index of each orbit slot. */
#define ELLIPSE_RADIUS_X 0xA0
#define ELLIPSE_RADIUS_Y 0x8C
#define ELLIPSE_SLOT_A 216
#define ELLIPSE_SLOT_B 40
/* Offset of an ellipse point from the centre, scaled by the table's 0x4000 unit. */
#define ELLIPSE_OFFSET_X(slot) (((gCosineTable[slot] / 0x40) * ELLIPSE_RADIUS_X) / 0x100)
#define ELLIPSE_OFFSET_Y(slot) \
    ((((gSineTable[slot] / 0x40) * ELLIPSE_RADIUS_X) / 0x100) * ELLIPSE_RADIUS_Y / 0x100)

/* Swings as pairs of speed (its sign is the direction) and, for the chained balls, how high they are; 0 ends a row. */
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

/* One frame of an orb on its ellipse: the smaller its circle, the bigger its sprite. */
#define ORB_MOVE(body)                                            \
    scale = DIV(0x5000 - (body)->targetZ, 0x50 - (body)->dh);     \
    sprite = (body)->sprite;                                      \
    scale = (scale < 4) ? 4 : scale;                              \
    sprite->scaleY = scale;                                       \
    sprite->scaleX = scale;                                       \
    (body)->targetX += (body)->targetY;                           \
    trig = gCosineTable[((body)->targetX / 0x100) & 0xFF] / 0x40; \
    offsetX = ((body)->targetZ * trig) / 0x100;                   \
    (body)->posX = 0x2F00 - (offsetX * 0x280) / 0x100;            \
    trig = gSineTable[((body)->targetX / 0x100) & 0xFF] / 0x40;   \
    (body)->posY = 0x6C00 - (((body)->targetZ * trig) / 0x100);

/* Two balls, and one more actor for the links of both chains: a list of nine points and its child for the
 * tenth. */
void chain_balls_create(struct Actor *body)
{
    struct Actor *part;
    struct SpriteNode *node;
    struct SpriteNode *link;
    s32 i;

    if (body->sprite->flags.bits.animDone)
    {
        PLAY_LOOP(body, 0x19);
        part = actor_spawn_child(body, 0x4032, NULL);
        part->showFlags.bits.shadow = 2;
        part->flags.bits.flatShadow = 1;
        part->state = chain_balls_rise;
        part = actor_spawn_child(part, 0x4031, NULL);
        part->showFlags.bits.shadow = 2;
        part->flags.bits.flatShadow = 1;
        part = actor_spawn_child(part, 0x4033, NULL);
        part->showFlags.bits.shadow = 2;
        part->flags.bits.flatShadow = 1;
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
        part = actor_spawn_child(part, 0x4033, NULL);
        part->showFlags.bits.shadow = 2;
        part->flags.bits.flatShadow = 1;
        contact_list_add_enemy(part);
        play_sound(0xD5, -1);
        body->state = NULL;
    }
}

void chain_balls_rise(struct Actor *body)
{
    path_set_end(body, body->part->body.baseX / 0x100 - ELLIPSE_OFFSET_X(ELLIPSE_SLOT_A),
                 body->part->body.baseY / 0x100 - ELLIPSE_OFFSET_Y(ELLIPSE_SLOT_A), 0x3C, 0x100);
    path_set_end(body->child, body->part->body.baseX / 0x100 - ELLIPSE_OFFSET_X(ELLIPSE_SLOT_B),
                 body->part->body.baseY / 0x100 - ELLIPSE_OFFSET_Y(ELLIPSE_SLOT_B), 0x3C, 0x100);
    path_set_speed(body, 0x200);
    path_set_speed(body->child, 0x200);
    body->state = chain_balls_arrive;
}

/* The angles settle at the start of the swing. */
void chain_balls_wind_up(struct Actor *body)
{
    struct Actor *group;
    struct Actor *child;
    s32 modeA;
    s32 modeB;
    s32 pos;
    s32 count;
    s16 byte;
    s32 cmd;

    group = &body->part->body;
    body->targetX = (body->targetX * 0xCC + 0x270000) / 0x100;
    body->posX = group->baseX - (gCosineTable[(body->targetX / 0x100) & 0xFF] / 0x40) * 0xA0;
    body->posY = group->baseY - ((gSineTable[(body->targetX / 0x100) & 0xFF] / 0x40) * 0x5780) / 0x100;
    child = body->child;
    child->targetX = (child->targetX * 0xCC + 0xD0000) / 0x100;
    child->posX = group->baseX - (gCosineTable[(child->targetX / 0x100) & 0xFF] / 0x40) * 0xA0;
    child->posY = group->baseY - ((gSineTable[(child->targetX / 0x100) & 0xFF] / 0x40) * 0x5780) / 0x100;
    if ((path_advance(body) << 24) != 0)
        return;
    pos = 0;
    for (count = body->work.script.skip; count > 0; count--)
    {
        while ((byte = gChainBallScript[pos++]) != 0)
            ;
    }
    body->work.script.pos = pos;
    body->targetY = 0;
    cmd = gChainBallScript[body->work.script.pos + 1];
    switch (cmd)
    {
    case 1:
        modeA = 0;
        break;
    case 2:
        modeA = 0;
        break;
    case 3:
        modeA = 0x50;
        break;
    case 4:
        modeA = 0x50;
        break;
    }
    body->dh = modeA;
    cmd = gChainBallScript[body->work.script.pos + 1];
    switch (cmd)
    {
    case 1:
        modeB = 0;
        break;
    case 2:
        modeB = 0x50;
        break;
    case 3:
        modeB = 0;
        break;
    case 4:
        modeB = 0x50;
        break;
    }
    body->child->dh = modeB;
    body->dy = gChainBallScript[body->work.script.pos] << 4;
    body->work.script.pos += 2;
    if (body->dy < 0)
        body->u.dx = (u8)(body->targetX / 0x100) <= 0xC0 ? -0x40 : 0xC0;
    else
        body->u.dx = (u8)(body->targetX / 0x100) > 0xBF ? 0x1C0 : 0xC0;
    body->state = chain_balls_swing;
}

static inline struct Actor *sway_group(struct Actor *body)
{
    return &body->part->body;
}

/* A swing goes half or all the way round, and each ball low enough to hit or high enough to miss. The main part
 * looks up or down as a warning. */
void chain_balls_swing(struct Actor *body)
{
    s32 poseA;
    s32 poseB;
    struct Actor *group;
    struct ActorPart *member;
    u16 angle;
    s32 velocity;
    s16 offset;
    s16 oldOffset;

    group = sway_group(body);
    velocity = body->targetY * 31;
    velocity = (body->dy + velocity) * 8;
    body->targetY = velocity / 0x100;

    angle = body->targetX;
    body->targetX += body->targetY;
    offset = body->targetX - 0x2000;
    oldOffset = angle - 0x2000;
    if ((offset < 0 && oldOffset > 0) || (offset > 0 && oldOffset < 0))
        play_sound(0x47, -1);

    member = body->part;
    while (!member->template->status.bits.mainPart)
    {
        member = member->link;
    }

    angle = body->targetX;
    if ((u16)(angle - 1) <= 0x57FE && body->dy < 0)
    {
        LOOK_AT_BALL(member, body);
    }

    if ((u16)(angle - 0x2801) <= 0x57FE && body->dy > 0)
    {
        LOOK_AT_BALL(member, body->child);
    }

    if (angle > 0xA800 && body->dy > 0)
    {
        LOOK_AT_BALL(member, body);
    }

    if ((u16)(angle + 0x7FFF) <= 0x67FE && body->dy < 0)
    {
        LOOK_AT_BALL(member, body->child);
    }

    body->posX = group->baseX - gCosineTable[(body->targetX / 0x100) & 0xFF] / 0x40 * 160;
    body->posY = group->baseY - gSineTable[(body->targetX / 0x100) & 0xFF] / 0x40 * 0x5780 / 0x100;
    body->posZ = (body->posZ * 0xF3 + body->dh * 0xD00) / 0x100;

    body->child->targetX = (body->child->targetX * 0xCC + (body->targetX - 0x8000) * 0x34) / 0x100;
    body->child->posX = group->baseX - gCosineTable[(body->child->targetX / 0x100) & 0xFF] / 0x40 * 160;
    body->child->posY =
        group->baseY - gSineTable[(body->child->targetX / 0x100) & 0xFF] / 0x40 * 0x5780 / 0x100;
    body->child->posZ = (body->child->posZ * 0xF3 + body->child->dh * 0xD00) / 0x100;

    if (body->dy < 0)
    {
        if ((body->u.dx << 8) < body->targetX)
            return;
    }
    else if (body->targetX < (body->u.dx << 8))
        return;

    body->dy = *(gChainBallScript + body->work.script.pos) << 4;
    if (body->dy != 0)
    {
        if (body->dy > 0)
            body->u.dx += 0x100;
        else
            body->u.dx -= 0x100;

        switch (gChainBallScript[body->work.script.pos + 1])
        {
        case 1:
            poseA = 0;
            break;
        case 2:
            poseA = 0;
            break;
        case 3:
            poseA = 0x50;
            break;
        case 4:
            poseA = 0x50;
            break;
        }
        body->dh = poseA;
        switch (gChainBallScript[body->work.script.pos + 1])
        {
        case 1:
            poseB = 0;
            break;
        case 2:
            poseB = 0x50;
            break;
        case 3:
            poseB = 0;
            break;
        case 4:
            poseB = 0x50;
            break;
        }
        body->child->dh = poseB;
        body->work.script.pos += 2;
    }
    else
    {
        path_set_end(body, body->part->body.baseX / 0x100, body->part->body.baseY / 0x100, 0x20, 0x100);
        path_set_end(body->child, body->part->body.baseX / 0x100, body->part->body.baseY / 0x100, 0x20,
                     0x100);
        path_set_speed(body, 0x400);
        path_set_speed(body->child, 0x400);
        body->state = chain_balls_draw_in;
    }
}

void chain_balls_draw_in(struct Actor *body)
{
    s32 bodyMoving = path_step(body);
    s32 childMoving = path_step(body->child);
    s32 negBody;

    negBody = -(u8)bodyMoving;
    if ((-(u8)childMoving | negBody) >= 0)
    {
        actor_release(body->child->child->child);
        actor_release(body->child->child);
        actor_release(body->child);
        actor_release(body);
        body = &body->part->body;
        sprite_set_action(body, 0x18, 0, 0);
        body->sprite->flags.bits.mode = ANIM_LOOP;
        effect_spawn_at(0x2AB7, POS_PX(body), body);
        body->state = chain_balls_end;
    }
}

/* Five links to each ball. They start 36 pixels from the owner. */
void chain_links_place(struct Actor *body)
{
    struct SpriteNode *node;
    struct Actor *owner;
    struct Actor *other;
    s32 progress;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 len;
    s32 ofsX;
    s32 ofsY;
    s32 stepX;
    s32 step;
    register s32 i asm("r5");

    node = ACTOR_NODE(body);
    owner = &body->part->body;
    other = owner->child;
    other->vx += 6;
    if (other->vx > 0x100)
        other->vx = 0x100;
    progress = other->vx;

    dx = other->posX - owner->posX;
    dy = other->posY - owner->posY;
    dz = other->posZ - (owner->posZ + 0x2000);
    len = SQRT((dx / 16 * dx) / 16 + (dy * (dy / 16)) / 16) * 16;
    if (len < 0x24)
        len = 0x24;
    ofsX = DIV(dx * 36 * progress, len);
    ofsY = DIV(dy * 0x2400, len) * 0x8C / 0x100;
    i = 4;
    stepX = dx - ofsX;
    step = 4;
    do
    {
        node->x = DIV(stepX * step, 5) + ofsX + owner->posX;
        node->y = DIV((dy - ofsY) * i, 5) + ofsY + owner->posY;
        node->z = DIV(dz * step, 5) + owner->posZ + 0x2000;
        node = node->next;
        step--;
    } while (--i >= 0);

    other = other->child;
    dx = other->posX - owner->posX;
    dy = other->posY - owner->posY;
    dz = other->posZ - (owner->posZ + 0x2000);
    len = SQRT((dx / 16 * dx) / 16 + (dy * (dy / 16)) / 16) * 16;
    if (len < 0x24)
        len = 0x24;
    ofsX = DIV(dx * 36 * progress, len);
    ofsY = DIV(dy * 0x2400, len) * 0x8C / 0x100;
    body->child->posX = DIV((dx - ofsX) * 4, 5) + ofsX + owner->posX;
    body->child->posY = DIV((dy - ofsY) * 4, 5) + ofsY + owner->posY;
    body->child->posZ = DIV(dz * 4, 5) + owner->posZ + 0x2000;
    i = 3;
    stepX = dx - ofsX;
    step = 3;
    do
    {
        node->x = DIV(stepX * step, 5) + ofsX + owner->posX;
        node->y = DIV((dy - ofsY) * i, 5) + ofsY + owner->posY;
        node->z = DIV(dz * step, 5) + owner->posZ + 0x2000;
        node = node->next;
        step--;
    } while (--i >= 0);
}

/* Two orbs opposite each other and a trail of ten sprites behind each. */
void twin_orbs_create(struct Actor *body)
{
    struct Actor *partA;
    struct Actor *partB;
    struct Actor *trail;
    struct Sprite *sprite;
    struct DrawNode *list;
    struct SpriteNode *node;
    s32 i;

    if (body->sprite->flags.bits.animDone)
    {
        PLAY_ONCE(body, 0x21);
        play_sound(0x118, -1);

        partA = actor_spawn_child(body, 0x4034, NULL);
        partA->flags.bits.noShadow = 1;
        partA->targetX = 0x4000;
        partA->targetZ = 0x5000;
        partA->posX =
            0x2F00 - (partA->targetZ * (gCosineTable[(partA->targetX / 0x100) & 0xFF] / 0x40)) / 0x100;
        partA->posY =
            0x6C00 - (partA->targetZ * (gSineTable[(partA->targetX / 0x100) & 0xFF] / 0x40)) / 0x100;
        partA->posZ = 0;
        sprite = partA->sprite;
        sprite->scaleY = 4;
        sprite->scaleX = 4;
        partA->state = twin_orbs_start;

        partB = actor_spawn_child(partA, 0x4034, NULL);
        partB->flags.bits.noShadow = 1;
        partB->posX =
            0x2F00 -
            (partA->targetZ * (gCosineTable[((partA->targetX / 0x100) + 0x80) & 0xFF] / 0x40)) / 0x100;
        partB->posY =
            0x6C00 - (partA->targetZ * (gSineTable[((partA->targetX / 0x100) + 0x80) & 0xFF] / 0x40)) / 0x100;
        partB->posZ = 0;
        sprite = partB->sprite;
        sprite->scaleY = 4;
        sprite->scaleX = 4;
        partB->state = twin_orbs_follow;

        trail = actor_spawn_child(partB, 0x4034, NULL);
        trail->flags.bits.noShadow = 1;
        sprite = trail->sprite;
        sprite->scaleY = 4;
        sprite->scaleX = 4;
        node = ACTOR_NODE(trail);
        trail->node = draw_node_take();
        trail->node->sprite = trail->sprite;
        trail->node->chain = ACTOR_NODE(trail);
        for (i = 1; i < 20; i++)
        {
            if (MOD(i - 1, 10) != 0)
                node->flags.bits.hidden = 1;
            if (i < 10)
                node->next = sprite_node_alloc(partA->posX, partA->posY, partA->posZ);
            else
                node->next = sprite_node_alloc(partB->posX, partB->posY, partB->posZ);
            node = node->next;
        }
        if (MOD(19, 10) != 0)
            node->next->flags.bits.hidden = 1;
        node->next = NULL;
        body->state = twin_orbs_end;
    }
}

void twin_orbs_start(struct Actor *body)
{
    s32 rows;
    s32 pos;
    u8 angle;

    pos = 0;
    for (rows = body->work.script.skip; rows > 0; rows--)
    {
        while (gTwinOrbScript[pos++] != 0)
            ;
    }
    body->work.script.pos = pos;
    body->dy = gTwinOrbScript[pos];
    body->work.script.pos = pos + 1;
    body->dh = SQRT(0x4C4) / 2;
    if (body->dy < 0)
    {
        angle = body->targetX / 0x100;
        body->u.dx = angle <= 0x80 ? -0x80 : 0x80;
    }
    else
    {
        body->u.dx = ((s8)(body->targetX / 0x100)) < 0 ? 0x180 : 0x80;
    }
    body->targetY = body->dy << 3;
    body->state = twin_orbs_circle;
}

/* The first orb leads. The circle around the heroes gets smaller, and once it has its final size, the orbs hurt
 * and follow the script. */
void twin_orbs_circle(struct Actor *body)
{
    s32 scale;
    s32 trig;
    s32 offsetX;
    struct Sprite *sprite;

    body->targetY = (body->targetY * 0xF8 + body->dy * 0x80) / 0x100;
    if (body->targetZ != body->dh << 8)
    {
        body->targetZ = (body->targetZ * 0xF8 + body->dh * 0x800) / 0x100;
        if (body->targetZ - (body->dh << 8) < 0x100)
        {
            body->targetZ = body->dh << 8;
        }
        if (body->targetZ == body->dh << 8)
        {
            contact_list_add_enemy(body);
            contact_list_add_enemy(body->child);
            body->child->handlers[0] = twin_orbs_touch;
            body->handlers[0] = twin_orbs_touch;
            play_sound(0x10F, -1);
        }
    }
    ORB_MOVE(body);
    if (body->dy < 0)
    {
        if (body->u.dx << 8 < body->targetX)
            return;
    }
    else if (body->targetX < body->u.dx << 8)
        return;
    if (body->targetZ == body->dh << 8)
    {
        body->dy = gTwinOrbScript[body->work.script.pos++];
    }
    if (body->dy > 0)
    {
        body->u.dx += 0x100;
    }
    else if (body->dy < 0)
    {
        body->u.dx -= 0x100;
    }
    else
    {
        sound_stop_song(0x10F);
        body->u.dx = 0;
        body->state = twin_orbs_fly_off;
    }
}

void twin_orbs_fly_off(struct Actor *body)
{
    s32 scale;
    s32 trig;
    s32 offsetX;
    struct Sprite *sprite;

    body->u.dx += 0x33;
    body->targetZ += body->u.dx;
    if (body->targetZ <= 0x4FFF)
    {
        ORB_MOVE(body);
    }
    else
    {
        actor_release(body->child->child);
        actor_release(body->child);
        actor_release(body);
    }
}

static inline void copy_sprite_unk4(struct Actor *body, struct Actor *head)
{
    struct Sprite *bodySpr;
    struct Sprite *childSpr;
    struct Sprite *headSpr;

    bodySpr = body->sprite;
    childSpr = body->child->sprite;
    headSpr = head->sprite;
    childSpr->scaleX = headSpr->scaleX;
    bodySpr->scaleX = headSpr->scaleX;
}

static inline void copy_sprite_unk6(struct Actor *body, struct Actor *head)
{
    struct Sprite *bodySpr;
    struct Sprite *childSpr;
    struct Sprite *headSpr;

    bodySpr = body->sprite;
    childSpr = body->child->sprite;
    headSpr = head->sprite;
    childSpr->scaleY = headSpr->scaleY;
    bodySpr->scaleY = headSpr->scaleY;
}

/* The other orb: half a turn behind. It also moves the trails, of which every fifth sprite blinks. */
void twin_orbs_follow(struct Actor *body)
{
    u32 n;
    struct Actor *leader;
    struct SpriteNode *node;
    s32 *radius;
    s32 trig;
    s32 offsetX;

    leader = body->part->body.child;
    n = 0;
    node = ACTOR_NODE(body->child);
    while (node != NULL)
    {
        if (MOD(n, 5) == 0)
        {
            node->flags.bits.hidden ^= 1;
        }
        if (n == 9)
        {
            node->x = leader->baseX;
            node->y = leader->baseY;
        }
        else if (n == 19)
        {
            node->x = body->baseX;
            node->y = body->baseY;
        }
        else
        {
            node->x = node->next->x;
            node->y = node->next->y;
        }
        node = node->next;
        n++;
    }

    radius = &leader->targetZ;
    trig = gCosineTable[(leader->targetX / 0x100 + 0x80) & 0xFF] / 0x40;
    offsetX = (*radius * trig) / 0x100;
    body->posX = 0x2F00 - (offsetX * 0x280) / 0x100;
    trig = gSineTable[((leader->targetX / 0x100) + 0x80) & 0xFF] / 0x40;
    body->posY = 0x6C00 - ((*radius * trig) / 0x100);
    body->posZ = leader->posZ;
    copy_sprite_unk4(body, leader);
    copy_sprite_unk6(body, leader);
}

s32 twin_orbs_touch(struct Actor *body, struct Actor *partner, s32 kind)
{
    effect_spawn_at(0x2ADB, POS_PX(body), partner);
    return partner_link_update(body, partner, kind);
}

void twin_orbs_end(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        sprite_set_action(body, 0, 0, 0);
        body->state = NULL;
    }
}

void chain_balls_end(struct Actor *body)
{
    if (body->sprite->flags.bits.animDone)
    {
        sprite_set_action(body, 0, 0, 0);
        body->state = NULL;
    }
}

void chain_balls_arrive(struct Actor *body)
{
    u32 bodyMoved;
    u32 childMoved;
    s32 bodyBusy;

    body->vx = 0;
    bodyMoved = path_step(body);
    childMoved = path_step(body->child);
    bodyBusy = -(u8)bodyMoved;
    if ((-(u8)childMoved | bodyBusy) >= 0)
    {
        body->targetX = 0xD800;
        body->child->targetX = 0x2800;
        path_set_frames(body, 0x3C);
        body->state = chain_balls_wind_up;
    }
}

/* The argument: the row of gTwinOrbScript. */
s32 twin_orbs(struct Actor *body)
{
    body->state = twin_orbs_charge;
    return 1;
}

/* The argument: the row of gChainBallScript. */
s32 chain_balls(struct Actor *body)
{
    body->state = chain_balls_charge;
    return 1;
}

void twin_orbs_charge(struct Actor *body)
{
    PLAY_ONCE(body, 0x20);
    effect_spawn_at(0x2AC7, POS_PX(body), body);
    play_sound(0xD5, -1);
    body->state = twin_orbs_create;
}

void chain_balls_charge(struct Actor *body)
{
    PLAY_LOOP(body, 0x18);
    effect_spawn_at(0x2AAF, POS_PX(body), body);
    body->state = chain_balls_create;
}
