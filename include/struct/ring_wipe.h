#ifndef GUARD_STRUCT_RING_WIPE_H
#define GUARD_STRUCT_RING_WIPE_H

#include "global.h"
#include "struct/task.h"

/* A wipe drawn on BG0: rings of 8x8 tiles from the screen's edge to its middle, each tile filled or emptied step
 * by step (init_bg_view, map_view_transition_step). */
struct RingWipe
{
    u16 *map; /* 32x20 tiles */
    u8 *tiles; /* one for each ring */
    u16 step; /* the ring that starts next */
    u8 active;
    u8 mode; /* the wipe in gBgViewTable */
};

/* A task with a wipe of its own; nothing uses it. */
struct RingWipeTask
{
    struct Task task;
    u8 filler1C[4];
    struct RingWipe wipe;
};

/* The gradient behind some maps: BG palette colour 0 changes on every line (init_bg3_scroll_obj). */
struct GradientTask
{
    struct Task task;
    u8 active; /* the map has one */
    u8 filler1D[3];
};

#endif // GUARD_STRUCT_RING_WIPE_H
