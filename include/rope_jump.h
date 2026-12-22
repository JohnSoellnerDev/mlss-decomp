#ifndef GUARD_ROPE_JUMP_H
#define GUARD_ROPE_JUMP_H

#include "struct/mini_obj.h"
#include "struct/task.h"
#include "struct/dialog_window.h"
#include "struct/tile_canvas.h"

// The jump-rope minigame (minigame/jump_rope.c, minigame/jump_rope.c).

#define ROPE_POINTS 15

// The rope: a chain of points between the hands of the two turners, stepped by a routine that runs
// from RAM. Positions are in 1/256 px.
struct Rope
{
    struct Triple points[ROPE_POINTS];
    struct Triple velocities[ROPE_POINTS];
    struct Triple prevPoints[ROPE_POINTS];
    u32 gravity; // added to y each frame
    u32 damping; // the part of the speed that stays, 1/256
    u32 segmentLength;
    u8 filler228[0x230 - 0x228];
    void *codeBlock;
    u8 *code; // codeBlock aligned to 4 bytes: the RAM copy of path_step_main and path_step_loop
};

// Mario or Luigi in the jump-rope minigame
struct RopeBrother
{
    struct MiniObj base;
    u16 hitTime; // frames until the rope can hit the brother again
    u16 misses;
};

// Draws the sprites and the rope each frame, whatever the phase is.
struct RopeDrawTask
{
    struct Task task;
    s32 scrollX;
    s32 scrollY;
};

/* An object made of four sprite children (art 0x5002); obj_create_four_children makes them in
 * the order A, B, C, D. */
struct FourChildObj
{
    struct MiniObj *childB;
    struct MiniObj *childA; // moves while the rope swings
    struct MiniObj *childC; // these two come with a level's score
    struct MiniObj *childD;
    const struct MiniObjClass *vtable;
};

// The jump-rope minigame: two turners swing a rope between them, A makes Mario jump it and
// B Luigi. Three misses for either brother end the try. obj_state_machine runs it by phase.
struct RopeJump
{
    struct Task task;
    struct MiniObjList *objs;
    struct RopeBrother *brothers[2]; // Mario jumps with A, Luigi with B
    struct MiniObj *turners[2]; // hold the rope's first and last point; text bubbles show above them
    struct FourChildObj *children;
    struct MissMarks *missMarks;
    struct Banner *banner;
    struct Scroller *view;
    struct Rope *rope;
    struct TileCanvas *canvas; // the rope and its shadow are drawn on it
    struct DialogWindow *window;
    struct RopeDrawTask *drawTask;
    struct Timer wait; // counted up in the two fade phases
    u32 phase; // ROPE_JUMP_PHASE_*
    u32 step; // within the phase
    s32 openLevels; // goes up by one, within 1..5, each time a level 1-4 is cleared
    s32 level; // 1..5; level 5 plays ROPE_JUMP_FINAL_PATTERNS patterns in a row
    s32 pattern; // the pattern being played in level 5
    s32 score; // 6 minus both brothers' misses
    u32 flags; // ROPE_JUMP_*
};

// RopeJump.phase
#define ROPE_JUMP_PHASE_START 0 // reload the palettes, start the music
#define ROPE_JUMP_PHASE_FADE_IN 1 // wait for the timer
#define ROPE_JUMP_PHASE_MENU 2 // obj_panel_sequence
#define ROPE_JUMP_PHASE_TUTORIAL 3 // obj_key_state_update
#define ROPE_JUMP_PHASE_PLAY 4 // playing a level: obj_phase4_step
#define ROPE_JUMP_PHASE_PAUSED 5 // START goes back to playing: obj_set_mode_if_flag8
#define ROPE_JUMP_PHASE_FADE_OUT 6 // wait for the timer
#define ROPE_JUMP_PHASE_EXIT 7 // black screen, stop the music, destroy the minigame

// RopeJump.flags
#define ROPE_JUMP_ROPE_FOLLOWS 0x01 // the rope's ends follow the turners' hands
#define ROPE_JUMP_NO_MISS_MARKS 0x02 // a miss isn't shown on the miss marks
#define ROPE_JUMP_JUMP_INPUT 0x04 // A and B make the brothers jump
#define ROPE_JUMP_FACE_ROPE 0x08 // everyone turns towards the rope's middle
#define ROPE_JUMP_NO_HITS 0x10 // the rope can't hit the brothers
#define ROPE_JUMP_ALT_ENDING 0x20 // after the result: the other scripts and one more text

#define ROPE_JUMP_MAX_MISSES 2 // one more ends the try
#define ROPE_JUMP_LEVELS 5
#define ROPE_JUMP_FINAL_PATTERNS 4 // patterns of level 5 (gPhase4ChildCTable[0..3])

#endif // GUARD_ROPE_JUMP_H
