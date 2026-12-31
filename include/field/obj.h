#ifndef GUARD_FIELD_OBJ_H
#define GUARD_FIELD_OBJ_H

#include "global.h"
#include "struct/field_obj.h"
#include "struct/map_units.h"

struct FieldObj;
struct PaletteFader;
struct OamNode;

/* The sizes of a sprite in pixels, SIZE_ROW_LENGTH bytes of packed fields: 5 bits for a width (half of it,
 * less one), 6 for a height or depth (less one). The box is the one for other objects, the tile box the one
 * for the map. */
#define SIZE_ROW_LENGTH 7

/* A jump 30 pixels high, as the bros do it */
#define DEFAULT_GRAVITY    FIXED(0.46)
#define DEFAULT_JUMP_SPEED 0x52C

enum ObjBox /* for FieldObj::set_box_size */
{
    BOX_FOR_OBJS,
    BOX_FOR_TILES,
};

/* Starts a jump: the launch speed that reaches `height` pixels under `gravity` (-1: the object's
 * defaults). */

#endif /* GUARD_FIELD_OBJ_H */
