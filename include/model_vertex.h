#ifndef GUARD_MODEL_VERTEX_H
#define GUARD_MODEL_VERTEX_H

/* The index of v in a model's list of distinct vertices (it is in it). */
static inline s32 model_find_vertex(s32 **verts, s32 *v)
{
    s32 i;

    for (i = 0;; i++)
    {
        if (verts[i] == v)
            return i;
    }
}

#endif // GUARD_MODEL_VERTEX_H
