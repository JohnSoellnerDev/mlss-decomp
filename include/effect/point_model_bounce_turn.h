#ifndef GUARD_EFFECT_POINT_MODEL_BOUNCE_TURN_H
#define GUARD_EFFECT_POINT_MODEL_BOUNCE_TURN_H

#include "global.h"

struct PointModel;

/* Bouncing zoom models and spinning scroll, offset and zoom-turn point models. */

void zoom_bounce_94fc(struct PointModel *obj);
void zoom_bounce_97bc(struct PointModel *obj);
void spin_scroll_9a7c(struct PointModel *obj);
void spin_scroll_9c94(struct PointModel *obj);
void spin_offset_9ea4(struct PointModel *obj);
void spin_offset_a0cc(struct PointModel *obj);
void zoom_turn_a2f8(struct PointModel *obj);
void zoom_turn_a534(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_BOUNCE_TURN_H */
