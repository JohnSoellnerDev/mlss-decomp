/* Walker object that follows hero A through its walk and jump states, and a tracker that matches
 * the hero's speed. */

#include "global.h"
#include "struct/sprite.h"
#include "struct/game_state.h"
#include "gfx/sprite_parts.h"
#include "scene/char_walker.h"

struct CharObj {
    u8 filler0[4];
    u32 unk04;
    s32 unk08;
    u8 filler0C[8];
    u16 unk14;
    u8 filler16[0x24 - 0x16];
    u8 unk24;
    u8 filler25[0x44 - 0x25];
    s32 unk44;
};

extern struct GameState *gGamePtr;

struct TrackObj {
    u8 filler0[4];
    u32 unk04;
    u8 filler8[0xC];
    u16 unk14;
    u8 filler16[0x22];
    s16 unk38;
};

/* An object that walks after char A and hops once it passes WALKER_JUMP_X. */
struct StateObj {
    void *sprite;
    s32 x; /* 24.8 fixed point */
    u8 filler08[0xC];
    s16 vx;
    u8 filler16[2];
    u16 vy;
    u8 filler1A[0xA];
    u8 state; /* enum WalkerState */
    u8 filler25[0x11];
    u16 timer; /* frames left in the current jump phase */
};

enum WalkerState {
    WALKER_STAND = 0,
    WALKER_WALK = 1,
    WALKER_JUMP_START = 2,
    WALKER_JUMP_AIR = 3,
    WALKER_JUMP_LAND = 4,
    WALKER_WALK_PAST = 10 /* walking on after the jump, won't jump again */
};

/* Sprite animations used by the walker. */
enum WalkerAnim {
    WALKER_ANIM_WALK = 0,
    WALKER_ANIM_STAND = 1,
    WALKER_ANIM_JUMP_START = 2,
    WALKER_ANIM_JUMP_AIR = 3,
    WALKER_ANIM_JUMP_LAND = 4
};

#define WALKER_JUMP_X 0x37F00 /* x (24.8) past which the walker jumps */

/*
 * Per-frame animation state machine of a walker that follows char A: it walks
 * while it moves, stands when it stops, and once past WALKER_JUMP_X it jumps
 * (start, air and land phases, each on a timer) and then walks on.
 */
void obj_state_load_step(struct StateObj *obj)
{
    s32 vx;
    s32 timer;

    switch (obj->state) {
    case WALKER_STAND:
        if (obj->vx == 0)
            break;
        obj_load_record(obj->sprite, WALKER_ANIM_WALK, 0, 0, 0);
        if (obj->x >= WALKER_JUMP_X)
            obj->state = WALKER_WALK_PAST;
        else
            obj->state = WALKER_WALK;
        break;
    case WALKER_WALK:
        if (obj->x >= WALKER_JUMP_X) {
            obj->vy = -gGamePtr->jumpSpeed;
            obj_load_record(obj->sprite, WALKER_ANIM_JUMP_START, 0, 0, 0);
            obj->timer = 10;
            obj->state = WALKER_JUMP_START;
            break;
        }
        vx = obj->vx;
        goto check_stopped;
    case WALKER_WALK_PAST:
        vx = obj->vx;
check_stopped:
        if (vx != 0)
            break;
        obj_load_record(obj->sprite, WALKER_ANIM_STAND, 0, 0, 0);
        obj->state = vx; /* WALKER_STAND */
        break;
    case WALKER_JUMP_START:
        timer = obj->timer;
        timer -= 1;
        obj->timer = timer;
        if ((s16)timer > 0)
            break;
        obj_load_record(obj->sprite, WALKER_ANIM_JUMP_AIR, 0, 0, 0);
        obj->timer = 60;
        obj->state += 1;
        break;
    case WALKER_JUMP_AIR:
        timer = obj->timer;
        timer -= 1;
        obj->timer = timer;
        if ((s16)timer > 0)
            break;
        obj_load_record(obj->sprite, WALKER_ANIM_JUMP_LAND, 0, 0, 0);
        obj->timer = 10;
        obj->state += 1;
        break;
    case WALKER_JUMP_LAND:
        timer = obj->timer;
        timer -= 1;
        obj->timer = timer;
        if ((s16)timer > 0)
            break;
        obj_load_record(obj->sprite, WALKER_ANIM_WALK, 0, 0, 0);
        obj->state = WALKER_WALK_PAST;
        break;
    default:
        break;
    }
}

/* Follows hero A for a TrackObj. State 0 waits until the hero starts moving; state 1 speeds the
   object up by 2 a frame toward the hero's speed, and once the hero stops and the object is close
   enough behind it goes to state 2, which resets the speed and waits again. */
void obj_track_char_a(struct TrackObj *obj)
{
    struct CharObj *hero;
    u16 heroSpeed;
    s16 speedNow;

    hero = gGamePtr->charA;
    switch (obj->unk38)
    {
    case 0:
        if ((s16)hero->unk14 > 0)
            obj->unk38 = 1;
        break;
    case 1:
        heroSpeed = hero->unk14;
        speedNow = heroSpeed;
        if (speedNow == 0)
        {
            if ((s32)(hero->unk04 - obj->unk04) <= 0x3BFF)
                obj->unk38 = 2;
        }
        else if ((s16)obj->unk14 >= speedNow)
            obj->unk14 = heroSpeed;
        else
            obj->unk14 += 2;
        break;
    case 2:
        obj->unk14 = 0;
        obj->unk38 = 0;
        break;
    }
}

/* The same object as FallObj, seen from obj_create_sprite_record. */
struct RecObj {
    u8 filler0[4];
    struct Sprite *unk04; /* its sprite */
    u16 unk08;            /* state of obj_anim_fall_step, 1: moving */
    u8 filler0A[2];
    u32 unk0C;            /* x (8.8) */
    u32 unk10;            /* y (8.8) */
};
