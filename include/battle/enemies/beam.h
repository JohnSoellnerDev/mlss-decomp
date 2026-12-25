#ifndef GUARD_BATTLE_ENEMIES_BEAM_H
#define GUARD_BATTLE_ENEMIES_BEAM_H

#include "global.h"
#include "struct/actor.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/actor_part.h"
#include "struct/sprite_node.h"
#include "struct/world.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "system/ram_routines.h"
#include "battle/actor_inline.h"

/* The beams of the Hoohooros, the Pillars and the Anuboo: an actor whose nodes lie on the line from
 * (targetX, targetY, targetZ) to its front */

static inline void pass_part_hit_flags(struct Actor *part, struct ActorPart *data)
{
    part->touchFlags.hitOnce = data->body.touchFlags.hitOnce;
    part->touchFlags.skipHurt = data->body.touchFlags.skipHurt;
}

/* Actions of a beam's sprite; the first one is the beam itself. */
enum BeamAction
{
    BEAM_HITS_GROUND = 1 /* light where it ends */
};

/* Makes a new object the beam of obj, still without length (u.dx) */
#define BEAM_START(obj, beam)            \
    {                                    \
        (obj)->child = beam;             \
        (beam)->u.dx = 0;                \
        (beam)->flags.noShadow = 1;      \
        (beam)->targetX = (beam)->baseX; \
        (beam)->targetY = (beam)->baseY; \
        (beam)->targetZ = (beam)->baseZ; \
        (beam)->drawGroup = 0;           \
        (beam)->mode.side = SIDE_OUT;    \
        (beam)->target = (obj)->target;  \
        pass_work(beam, obj);            \
    }

/* The beam has arrived: what burns the hero stands at its front for a while. */
#define BEAM_ARRIVE(obj, set, burnState)                                                         \
    {                                                                                            \
        struct ActorPart *part = (obj)->part;                                                    \
        struct Actor *owner = &part->body;                                                       \
        struct Actor *flame =                                                                    \
            actor_spawn(part, set, TO_PIXELS(part->body.targetX), TO_PIXELS(part->body.targetY), \
                        TO_PIXELS(part->body.targetZ), 0, 1);                                    \
                                                                                                 \
        PLAY(flame, BEAM_HITS_GROUND);                                                           \
        flame->drawGroup = -1;                                                                   \
        flame->flags.noShadow = 1;                                                               \
        flame->mode.side = SIDE_OUT;                                                             \
        flame->target = owner->target;                                                           \
        flame->attack = owner->attack;                                                           \
        contact_list_add(flame, NULL);                                                           \
        pass_part_hit_flags(flame, part);                                                        \
        flame->sprite->flags.mode = ANIM_LOOP;                                                   \
        flame->state = burnState;                                                                \
        flame->timer = 6;                                                                        \
        (obj)->child = flame;                                                                    \
        (obj)->timer = 16;                                                                       \
    }

/* The nodes of a beam, all at its start */
static inline void beam_add_nodes(struct Actor *beam)
{
    struct SpriteNode *link = ACTOR_NODE(beam);
    s32 i;

    for (i = 0; i < 11; i++)
    {
        link->next = sprite_node_alloc(beam->posX, beam->posY, beam->posZ);
        link = link->next;
    }

    link->next = NULL;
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

/* Lays the nodes between the start and the front of the beam and turns the sprite that way. length becomes
 * the whole length while the beam still grows; once it has arrived (child is the hit actor) it is not set. */
#define BEAM_PLACE(obj, length)                                                              \
    {                                                                                        \
        struct Actor *tmpl;                                                                  \
        struct SpriteNode *node;                                                             \
        s32 fromX;                                                                           \
        s32 fromY;                                                                           \
        s32 fromH;                                                                           \
        s32 toX;                                                                             \
        s32 toY;                                                                             \
        s32 toH;                                                                             \
        s32 dx;                                                                              \
        s32 dy;                                                                              \
        s32 len;                                                                             \
        s32 cosScaled;                                                                       \
        s32 sinScaled;                                                                       \
        s32 startX;                                                                          \
        s32 startY;                                                                          \
        s32 startH;                                                                          \
        s32 odd;                                                                             \
                                                                                             \
        tmpl = &obj->part->body;                                                             \
        fromX = TO_PIXELS(obj->targetX);                                                     \
        fromY = TO_PIXELS(obj->targetY);                                                     \
        fromH = TO_PIXELS(obj->targetZ);                                                     \
                                                                                             \
        if (obj->child != NULL)                                                              \
        {                                                                                    \
            toX = TO_PIXELS(obj->child->baseX);                                              \
            toY = TO_PIXELS(obj->child->baseY);                                              \
            toH = TO_PIXELS(obj->child->baseZ);                                              \
        }                                                                                    \
        else                                                                                 \
        {                                                                                    \
            toX = TO_PIXELS(obj->part->body.targetX);                                        \
            toY = TO_PIXELS(obj->part->body.targetY);                                        \
            toH = TO_PIXELS(obj->part->body.targetZ);                                        \
        }                                                                                    \
                                                                                             \
        world_to_screen(&fromX, &fromY, &fromH, 0);                                          \
        world_to_screen(&toX, &toY, &toH, 0);                                                \
        dx = fromX - toX;                                                                    \
        dy = fromY - toY;                                                                    \
        len = SQRT(dx * dx + dy * dy);                                                       \
        cosScaled = DIV(dx << 8, len);                                                       \
        sinScaled = DIV(dy << 8, len);                                                       \
        tmpl->u.dx = cosScaled;                                                              \
        tmpl->dy = sinScaled;                                                                \
        beam_set_affine(obj, cosScaled, sinScaled);                                          \
                                                                                             \
        startX = obj->targetX;                                                               \
        startY = obj->targetY;                                                               \
        startH = obj->targetZ;                                                               \
                                                                                             \
        if (obj->child != NULL)                                                              \
        {                                                                                    \
            s32 endX = obj->child->baseX;                                                    \
            s32 endY = obj->child->baseY;                                                    \
            s32 endH = obj->child->baseZ;                                                    \
            s32 ofsX = endX - startX;                                                        \
            s32 ofsY = endY - startY;                                                        \
            s32 ofsH = endH - startH;                                                        \
                                                                                             \
            for (node = ACTOR_NODE(obj), odd = 1; node != NULL; node = node->next, odd += 2) \
            {                                                                                \
                node->x = startX + DIV(ofsX * odd, 26);                                      \
                node->y = startY + DIV(ofsY * odd, 26);                                      \
                node->z = startH + DIV(ofsH * odd, 26);                                      \
            }                                                                                \
        }                                                                                    \
        else                                                                                 \
        {                                                                                    \
            s32 endX = tmpl->targetX;                                                        \
            s32 endY = tmpl->targetY;                                                        \
            s32 endH = tmpl->targetZ;                                                        \
            s32 stepX = (endX - startX) / 8;                                                 \
            s32 stepY = (endY - startY) / 8;                                                 \
            s32 stepH = (endH - startH) / 8;                                                 \
            s32 dist;                                                                        \
            s32 speed;                                                                       \
                                                                                             \
            dist = SQRT(stepX * stepX + stepY * stepY + stepH * stepH);                      \
            length = dist << 3;                                                              \
            speed = obj->u.dx;                                                               \
            stepX *= speed;                                                                  \
                                                                                             \
            stepY *= speed;                                                                  \
            stepH *= speed;                                                                  \
            dist *= 13;                                                                      \
            for (node = ACTOR_NODE(obj), odd = 1; node != NULL; node = node->next, odd += 2) \
            {                                                                                \
                node->x = startX + DIV(stepX * odd, dist);                                   \
                node->y = startY + DIV(stepY * odd, dist);                                   \
                node->z = startH + DIV(stepH * odd, dist);                                   \
            }                                                                                \
        }                                                                                    \
    }

#endif /* GUARD_BATTLE_ENEMIES_BEAM_H */
