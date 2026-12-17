#ifndef GUARD_SCENE_DIGIT_COUNTER_H
#define GUARD_SCENE_DIGIT_COUNTER_H

#include "global.h"

struct DigitObj;

/* Three-digit counter sprites that shake or count down. */

struct DigitObj *obj_create_digits(struct DigitObj *obj);
void obj_shake_or_countdown(struct DigitObj *obj);

#endif /* GUARD_SCENE_DIGIT_COUNTER_H */
