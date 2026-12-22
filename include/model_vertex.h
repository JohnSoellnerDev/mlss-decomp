#ifndef GUARD_MODEL_VERTEX_H
#define GUARD_MODEL_VERTEX_H

#include "struct/vec.h"

/* The index of v in a model's list of distinct vertices (it is in it). */
static inline s32 model_find_vertex(const struct Vec3 **verts, const struct Vec3 *v)
{
    s32 i;

    for (i = 0;; i++)
    {
        if (verts[i] == v)
            return i;
    }
}

#endif // GUARD_MODEL_VERTEX_H
