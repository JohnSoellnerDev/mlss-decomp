#ifndef GUARD_MINIGAME_RING_TEST_H
#define GUARD_MINIGAME_RING_TEST_H

#include "global.h"

#include "minigame/tile_ring.h"
#include "struct/sprite.h"
#include "struct/task.h"
#include "struct/vec.h"

/* Where the object starts and what it shows */
struct RingTestObjInit
{
    s16 x; /* px */
    s16 y;
    s16 unused;
    s16 spriteId;
    s8 anim;
    u8 filler9[3];
};

/* An object that falls. Positions are 24.8. */
class RingTestObj
{
public:
    RingTestObjInit init;
    Sprite *sprite;
    s32 gravity;
    Vec2 pos;
    Vec2 prev; /* the position one frame ago */
    s32 speedX;
    s32 speedY;

    RingTestObj(const RingTestObjInit *init, s32 gravity);
    virtual ~RingTestObj();
    virtual s32 update(Vec2 *camera);
    virtual void createSprite(u32 withSize);
    virtual void removeSprite();
    virtual void refreshSprite(u32 show);
    virtual void placeSprite(Vec2 *camera);
    virtual void moveBySpeed();
    virtual void updateSpeed();
    void setPos(Vec2 *pos);
};

/* One that stops on the ground of BG1 */
class RingTestGroundObj : public RingTestObj
{
public:
    TileRing *ground;

    RingTestGroundObj(const RingTestObjInit *init, TileRing *ground, s32 gravity);
    virtual s32 update(Vec2 *camera);
    virtual void moveBySpeed();
};

class RingTest;

/* What the test does each frame. */
class RingTestState
{
public:
    s32 state;

    RingTestState();
    virtual ~RingTestState();
    virtual s32 step(RingTest *scene); /* nonzero: the scene is over */
};

class RingTestIdleState : public RingTestState
{
public:
    RingTestIdleState();
    virtual ~RingTestIdleState();
    virtual s32 step(RingTest *scene);
};

class RingTestMainState : public RingTestState
{
public:
    RingTestMainState();
    virtual ~RingTestMainState();
    virtual s32 step(RingTest *scene);
};

/* The test: a task with two scrolling backgrounds and one object */
class RingTest : public Task
{
public:
    Task *frameTask; /* runs RingTestDrawTask::run */
    RingTestState *state;

    Vec2 camera;      /* 24.8 fixed point */
    TileRing *tilesA; /* BG1 */
    TileRing *tilesB; /* BG3 */
    u8 filler34[8];

    RingTestObj *child;
    u32 unused;
    u32 unused2;

    RingTest(u8 prio, const char *tag);
    ~RingTest();
    void load_bg();
    bool in_view(RingTestObj *child);
    virtual void run();
};

/* Draws the sprites of the test */
class RingTestDrawTask : public Task
{
public:
    RingTestDrawTask(u8 prio, const char *tag);
    virtual void run();
};

#endif /* GUARD_MINIGAME_RING_TEST_H */
