#ifndef GUARD_STRUCT_RING_WIPE_H
#define GUARD_STRUCT_RING_WIPE_H

#include "global.h"
#include "struct/task.h"

/* A wipe drawn on BG0: rings of 8x8 tiles from the screen's edge to its middle, each tile filled or emptied
 * step by step (RingWipe::start, RingWipe::update). */
class RingWipe
{
public:
    u16 *map;  /* 32x20 tiles */
    u8 *tiles; /* one for each ring */
    u16 step;  /* the ring that starts next */
    u8 active;
    u8 mode; /* the wipe in gRingWipes */

    RingWipe();
    ~RingWipe();
    bool start(u8 mode);
    void end();
    bool update();
};

/* A task with a wipe of its own; nothing uses it. */
class RingWipeTask : public Task
{
public:
    u8 filler1C[4];
    struct RingWipe wipe;

    RingWipeTask(u8 prio, const char *tag);
    ~RingWipeTask();
    virtual void run();
};

/* The gradient behind some maps: BG palette colour 0 changes on every line (GradientTask()). */
class GradientTask : public Task
{
public:
    u8 active; /* the map has one */
    u8 filler1D[3];

    GradientTask(u8 prio, const char *tag, u16 mapId);
    ~GradientTask();
    virtual void run();
};

#endif /* GUARD_STRUCT_RING_WIPE_H */
