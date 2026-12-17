#ifndef GUARD_EFFECT_POINT_MODEL_SUM_REM_H
#define GUARD_EFFECT_POINT_MODEL_SUM_REM_H

#include "global.h"

struct Point1Obj;

/* Sum-type single points and six- and eight-piece zoom models. */

void obj_point1_rem140(struct Point1Obj *obj);
void obj_point1_rem168_3644(struct Point1Obj *obj);
void obj_point1_rem168_3764(struct Point1Obj *obj);
void obj_point1_rem190_3884(struct Point1Obj *obj);
void obj_point1_rem190_39a4(struct Point1Obj *obj);
void obj_zoom_model6(struct Point1Obj *obj);
void obj_zoom_model8(struct Point1Obj *obj);
void obj_point1_sum_3f2c(struct Point1Obj *obj);
void obj_point1_sum_403c(struct Point1Obj *obj);
void obj_zoom_model6_rem140(struct Point1Obj *obj);
void obj_zoom_model6_rem168(struct Point1Obj *obj);
void obj_zoom_model6_rem190(struct Point1Obj *obj);
void obj_point1_sum_46f8(struct Point1Obj *obj);
void obj_point1_sum_4808(struct Point1Obj *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_SUM_REM_H */
