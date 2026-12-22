#ifndef GUARD_STRUCT_TRANS_LEVEL_H
#define GUARD_STRUCT_TRANS_LEVEL_H

#include "global.h"

/* An object of a level; obj_init_from_record copies it into the TransObj. */
struct TransSpawn
{
    s16 x;         /* pixels; x and y are both 0 at the end of the list */
    s16 y;
    u8 width;      /* the collision box */
    u8 height;
    u8 variant;    /* read by the object's class */
    u8 spriteBank;
    u8 spriteId;   /* 0xFF: no sprite */
    u8 anim;
    u8 depth;      /* the sprite's draw order */
    u8 priority;   /* 0-3, the BG priority of all the sprite's parts */
    u8 kind;       /* picks the class (obj_spawn_by_kind, obj_create) */
    u8 fillerD[3];
};

/* A level of the transition scenes. */
struct TransLevel
{
    const void *mapA;     /* packed map of BG1, and its surface table (not used) */
    u32 *surfacesA;
    const void *mapB;     /* BG3 */
    u32 *surfacesB;
    struct TransSpawn *spawns;
    const void *mapBack;  /* BG0 */
    u16 width;            /* 256 px units */
    u8 coinGoal;          /* coins the heroes need before obj_cmd_follow lets them on */
    u8 waterLine;         /* scanline, 0: none (the heat haze in the second scene) */
    u16 walkSpeed;
    u8 filler1E[0x2];
};

#endif // GUARD_STRUCT_TRANS_LEVEL_H
