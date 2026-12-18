#ifndef GUARD_STRUCT_MODEL_POINT_H
#define GUARD_STRUCT_MODEL_POINT_H

#include "global.h"

struct OamNode;

/* A point of a point model being placed: its position (then screen position) and the OAM node
 * cursor that oam_place_points advances. */
struct ModelPoint
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
};

#endif // GUARD_STRUCT_MODEL_POINT_H
