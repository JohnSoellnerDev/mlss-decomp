#ifndef GUARD_ROPE_JUMP_H
#define GUARD_ROPE_JUMP_H

#include "struct/mini_obj.h"
#include "struct/task.h"
#include "struct/dialog_window.h"

// The jump-rope minigame (minigame/jump_rope.c, minigame/jump_rope.c).

#define ROPE_POINTS 15

// The rope: a chain of points between the hands of the two turners, stepped by a routine that runs
// from RAM. Positions are in 1/256 px.
struct Rope
{
    struct Vec3 points[ROPE_POINTS];
    struct Vec3 velocities[ROPE_POINTS];
    struct Vec3 prevPoints[ROPE_POINTS];
    u32 gravity; // added to y each frame
    u32 damping; // the part of the speed that stays, 1/256
    u32 segmentLength;
    u8 filler228[0x230 - 0x228];
    void *codeBlock;
    u8 *code; // codeBlock aligned to 4 bytes: the RAM copy of path_step_main and path_step_loop
};

// Mario or Luigi in the jump-rope minigame
struct BorderBro
{
    struct MiniObj base;
    u16 hitTime; // frames until the rope can hit the brother again
    u16 misses;
};

/* An object made of four sprite children (art 0x5002); border_flagpole_init makes them in
 * the order A, B, C, D. */
struct BorderFlagpole
{
    struct MiniObj *pole;
    struct MiniObj *flag; // moves while the rope swings
    struct MiniObj *fireworks; // these two come with a level's score
    struct MiniObj *score;
    const struct MiniObjClass *vtable;
};

// The jump-rope minigame: two turners swing a rope between them, A makes Mario jump it and
// B Luigi. Three misses for either brother end the try. border_jump_step runs it by phase.
struct BorderJump
{
    struct Task task;
    struct MiniObjList *objs;
    struct BorderBro *bros[2]; // Mario jumps with A, Luigi with B
    struct MiniObj *turners[2]; // hold the rope's first and last point; text bubbles show above them
    struct BorderFlagpole *flagpole;
    struct MissMarks *missMarks;
    struct Banner *banner;
    struct Scroller *view;
    struct Rope *rope;
    struct TileCanvas *canvas; // the rope and its shadow are drawn on it
    struct DialogWindow *window;
    struct MiniDrawTask *drawTask;
    struct Timer wait; // counted up in the two fade phases
    u32 phase; // ROPE_JUMP_PHASE_*
    u32 step; // within the phase
    s32 openLevels; // goes up by one, within 1..5, each time a level 1-4 is cleared
    s32 level; // 1..5; level 5 plays BORDER_JUMP_FINAL_PATTERNS patterns in a row
    s32 pattern; // the pattern being played in level 5
    s32 score; // 6 minus both brothers' misses
    u32 flags; // ROPE_JUMP_*
};

// BorderJump.phase
#define BORDER_JUMP_START 0 // reload the palettes, start the music
#define BORDER_JUMP_FADE_IN 1 // wait for the timer
#define BORDER_JUMP_MENU 2 // border_jump_menu
#define BORDER_JUMP_TUTORIAL 3 // border_jump_tutorial
#define BORDER_JUMP_PLAY 4 // playing a level: border_jump_play
#define BORDER_JUMP_PAUSED 5 // START goes back to playing: border_jump_paused
#define BORDER_JUMP_FADE_OUT 6 // wait for the timer
#define BORDER_JUMP_EXIT 7 // black screen, stop the music, destroy the minigame

// BorderJump.flags
#define BORDER_JUMP_ROPE_FOLLOWS 0x01 // the rope's ends follow the turners' hands
#define BORDER_JUMP_NO_MISS_MARKS 0x02 // a miss isn't shown on the miss marks
#define BORDER_JUMP_JUMP_INPUT 0x04 // A and B make the brothers jump
#define BORDER_JUMP_FACE_ROPE 0x08 // everyone turns towards the rope's middle
#define BORDER_JUMP_NO_HITS 0x10 // the rope can't hit the brothers
#define BORDER_JUMP_ALT_ENDING 0x20 // after the result: the other scripts and one more text

#define BORDER_JUMP_MAX_MISSES 2 // one more ends the try
#define BORDER_JUMP_LEVELS 5
#define BORDER_JUMP_FINAL_PATTERNS 4 // patterns of level 5 (gBorderTurner0Patterns[0..3])

/* What is said in the game: offsets for LANG_TEXT */
#define TEXT_BORDER_SURPRISE 0x11C040 /* "Talk about a nice surprise!" */
#define TEXT_BORDER_MEMORIES 0x11C054
#define TEXT_BORDER_LET_YOU_PASS 0x11C07C
#define TEXT_BORDER_CANT_LET_YOU_IN 0x11C090
#define TEXT_BORDER_RULES 0x11C0A4 /* "Just jump to avoid touching the royal Border Line!" */
#define TEXT_BORDER_RULES_FLAG 0x11C0B8 /* "until that flag reaches the top of the flagpole" */
#define TEXT_BORDER_PRACTICE_FIRST 0x11C0CC
#define TEXT_BORDER_MARIO_JUMP 0x11C0E0 /* "OK, Mario, you go first." */
#define TEXT_BORDER_OK 0x11C0F4
#define TEXT_BORDER_NOT_YOUR_TURN 0x11C108
#define TEXT_BORDER_LUIGI_JUMP 0x11C11C /* "Next it's your turn" */
#define TEXT_BORDER_TAKE_A_BREAK 0x11C130 /* to Mario */
#define TEXT_BORDER_MARIO_ROPE 0x11C144 /* "try to jump the royal Border Line" */
#define TEXT_BORDER_LUIGI_ROPE 0x11C158
#define TEXT_BORDER_INCREDIBLE 0x11C16C
#define TEXT_BORDER_FAILURE 0x11C180
#define TEXT_BORDER_BOTH_ROPE 0x11C194
#define TEXT_BORDER_PRACTICE_OVER 0x11C1A8
#define TEXT_BORDER_LATER 0x11C1E4
#define TEXT_BORDER_ASK_LEVEL1 0x11C8B0 /* "Want to do the Border Jump?" */
#define TEXT_BORDER_ASK_LEVEL2 0x11C8C4 /* "Border Jump 2" */
#define TEXT_BORDER_ASK_LEVEL3 0x11C8D8 /* "Super Border Jump" */
#define TEXT_BORDER_ASK_LEVEL4 0x11C8EC /* "Super Border Jump Sunshine" */
#define TEXT_BORDER_ASK_WHICH 0x11C900 /* "Want to play?" */
#define TEXT_BORDER_ASK_LEVEL5 0x11C914 /* "Complete Border Jump" */

#endif // GUARD_ROPE_JUMP_H
