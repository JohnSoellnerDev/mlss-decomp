#ifndef GUARD_MATH_MOTION_H
#define GUARD_MATH_MOTION_H

#include "global.h"
#include "script/script_vars.h"
#include "system/ram_routines.h"

/* vector_angle turned into one of the eight directions (0-7, clockwise from up) is (angle + 0x1000) >> 13, and
 * into a heading, 256ths of a turn, (angle + 16) >> 8. A zero vector has no direction (-1) and no heading. */
#define NO_HEADING 0xFF

#endif /* GUARD_MATH_MOTION_H */
