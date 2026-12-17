#ifndef GUARD_POINT1_OBJ_H
#define GUARD_POINT1_OBJ_H

#include "global.h"
#include "struct/point1_local.h"
#include "struct/point1_obj.h"
#include "struct/part_obj.h"
#include "struct/model_ctx.h"

/* Point1Obj.flags: the object faces left, so x offsets and angles are mirrored. */
#define POINT1_OBJ_MIRRORED 0x80

extern struct ModelCtx *gModelCtx;

#endif // GUARD_POINT1_OBJ_H
