#ifndef GUARD_TRANSITION_H
#define GUARD_TRANSITION_H

// The scene transition objects of scene/transition_states.c.

#define DISPCNT_SHADOW (*(u16 *)0x02000000)
#define GAME_1CAC 0x1CAC
#define GAME_FLAGS 0x1CC4
#define GAME_STATE 0x1F20

// A transition object's class: its entry at 0xC is the destructor; offset8 is added to the
// object before the call.
struct TransSub
{
    u8 filler0[8];
    s16 offset8;
    u16 filler0A;
    void (*fn0C)(void *pos, s32 mode);
};

struct TransStep
{
    s32 state;
    struct TransSub *sub;
    s32 counter;
};

// transition_step_a's object: the iris that closes in on the player.
struct TransIris
{
    s32 state;
    struct TransSub *sub;
    u8 filler8[4];
    s32 unkC;
    s32 size;  // 8.8, shrinks by speed each frame down to 0x3200
    u8 filler14[4];
    s32 stepX; // added to the iris sprite's x and y each frame
    s32 stepY;
    s32 speed;
    s32 unk24;
};

struct ClassVt;
struct TransChar;

/* A transition step record: its state, the class table it runs, the two characters and its timers. */
struct TransRec
{
    u32 state;
    const struct ClassVt *table;
    struct TransChar *objA;
    struct TransChar *objB;
    s32 timer;
    s32 unk14;
    s32 fade;
};

#endif // GUARD_TRANSITION_H
