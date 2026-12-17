#ifndef GUARD_EFFECT_POINT_MODEL_QUARTER_TURN_H
#define GUARD_EFFECT_POINT_MODEL_QUARTER_TURN_H

#include "global.h"

struct FallObj;
struct PtObj;

/* Zoom bursts turned by a quarter turn, and rings of sprites that spin and shrink. */

void obj_zoom_fall6_0a80(struct FallObj *obj);
void obj_zoom_quarter_spin8_0d14(struct FallObj *obj);
void obj_zoom_quarter_spin8_0f78(struct FallObj *obj);
void obj_zoom_tilt_rise8_11dc(struct FallObj *obj);
void obj_zoom_quarter10_1440(struct FallObj *obj);
void obj_zoom_tilt10_1620(struct PtObj *self);
void obj_zoom_quarter_spin8_1804(struct PtObj *obj);
void obj_zoom_tilt_rise8_1a5c(struct PtObj *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_QUARTER_TURN_H */
