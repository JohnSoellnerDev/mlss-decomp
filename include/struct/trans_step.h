#ifndef GUARD_STRUCT_TRANS_STEP_H
#define GUARD_STRUCT_TRANS_STEP_H

#include "global.h"
#include "struct/obj_method.h"

struct TransObj;
struct TransStep;

/* The class of a TransStep. */
struct TransStepClass
{
    u32 unused0[2];
    OBJ_METHOD(void, destroy, struct TransStep *self, u32 flags); /* flags bit 0: free its memory too */
    /* One frame. scene is the struct TransScene or GameState; returns 0 when the scene is over. */
    OBJ_METHOD(s32, run, struct TransStep *self, void *scene);
    OBJ_METHOD(void, unused18, struct TransStep *self);
};

/* What a transition scene does now (its member step): set the level up, close the light in on the
 * heroes, play, end the level... A step replaces itself with the next one. */
struct TransStep
{
    s32 state;
    const struct TransStepClass *klass;
};

/* The start of a level: once the banner has dropped in, both heroes start running and the light
 * closes in on them. */
struct TransIrisStep
{
    struct TransStep base;
    s32 unk08;
    s32 timer;
    s32 radius;      /* 8.8 */
    s32 unk14;
    s32 stepX;       /* added to the light's offset each frame */
    s32 stepY;
    s32 shrink;      /* taken off the radius each frame */
    s32 bg2Priority; /* BG2CNT priority before */
};

/* The end of a level: the goal's two objects react, then the screen fades out. */
struct TransLevelEndStep
{
    struct TransStep base;
    struct TransObj *signA; /* the objects of the kinds 0xC and 0xD */
    struct TransObj *signB;
    s32 timer;
    s32 unk14;
    s32 fade;               /* 8.8 */
};

/* first scene */
extern const struct TransStepClass gClassE440;
extern const struct TransStepClass gClassE460;
extern const struct TransStepClass gClassE480;
extern const struct TransStepClass gClassE4a0;
extern const struct TransStepClass gClassE4c0;
extern const struct TransStepClass gReleaseVtableE920;
/* second scene */
extern const struct TransStepClass gTransitionClassDea0;
extern const struct TransStepClass gTransitionClassDec0;
extern const struct TransStepClass gTransitionClassDee0;
extern const struct TransStepClass gTransitionClassDf00;
extern const struct TransStepClass gTransitionClassDf20;
extern const struct TransStepClass gTransitionClassDf40;
extern const struct TransStepClass gTransitionClassDf60;
extern const struct TransStepClass gClassE400;

#endif // GUARD_STRUCT_TRANS_STEP_H
