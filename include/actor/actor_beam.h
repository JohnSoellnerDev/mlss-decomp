#ifndef GUARD_ACTOR_ACTOR_BEAM_H
#define GUARD_ACTOR_ACTOR_BEAM_H

#include "global.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/sprite_node.h"
#include "struct/world.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_list.h"
#include "system/ram_routines.h"
#include "globals.h"

/* The beams of the Hoohooros, the Pillars and the Anuboo: an actor whose nodes lie on the line from
 * (targetX, targetY, targetZ) to its front */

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

/* Lays the nodes between the start and the front of the beam and turns the sprite that way. length becomes the
 * whole length while the beam still grows; once it has arrived (child is the hit actor) it is not set. */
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
        fromX = obj->targetX / 0x100;                                                        \
        fromY = obj->targetY / 0x100;                                                        \
        fromH = obj->targetZ / 0x100;                                                        \
        if (obj->child != NULL)                                                              \
        {                                                                                    \
            toX = obj->child->baseX / 0x100;                                                 \
            toY = obj->child->baseY / 0x100;                                                 \
            toH = obj->child->baseZ / 0x100;                                                 \
        }                                                                                    \
        else                                                                                 \
        {                                                                                    \
            toX = obj->part->body.targetX / 0x100;                                           \
            toY = obj->part->body.targetY / 0x100;                                           \
            toH = obj->part->body.targetZ / 0x100;                                           \
        }                                                                                    \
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
                node->x = startX + DIV(ofsX * odd, 0x1A);                                    \
                node->y = startY + DIV(ofsY * odd, 0x1A);                                    \
                node->z = startH + DIV(ofsH * odd, 0x1A);                                    \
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

#endif // GUARD_ACTOR_ACTOR_BEAM_H
