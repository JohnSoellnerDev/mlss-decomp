/* Leaper that sways and then leaps at hero A, and the object that keeps hopping on its home spot. */

#include "global.h"
#include "struct/iris_buf.h"
#include "struct/sprite.h"
#include "struct/game_state.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "actor/leaper.h"
#include "scene/transition_scene.h"
#include "globals.h"
#include "struct/trans_obj.h"

/* Makes a leaper (class E080): its sprite, whose animation holds its last frame, and a hidden splash
 * sprite (record 2 of 0x500A) at the screen centre with the same priorities. */
struct TransObj *obj_init_e080(struct TransObj *obj, const struct TransSpawn *spawn, u16 kind)
{
    struct Sprite *sprite;

    obj_init_from_record(obj, spawn);
    obj->klass = &gTransitionClassE080;
    obj->u.overlay.value = kind;
    obj_create_sprite(obj, 0);
    obj->sprite->oam.bits.objMode = 1;
    obj->u.overlay.sprite = create_obj_de4(4, 0x500A, 0, -1, -1, -1, -1);
    obj_load_record(obj->u.overlay.sprite, 2, -1, NULL, 0);
    sprite_update_cd0(obj->u.overlay.sprite);
    obj->u.overlay.sprite->flags.bits.refresh = 1; /* hidden */
    obj->u.overlay.sprite->x = 0x78;
    obj->u.overlay.sprite->y = 0x50;
    obj->u.overlay.sprite->depth = 0x13;

    sprite = obj_get_sprite(obj);
    obj->u.overlay.sprite->priority.bits.prio0 = sprite->priority.bits.prio0;
    sprite = obj_get_sprite(obj);
    obj->u.overlay.sprite->priority.bits.prio1 = (sprite->priority.byte & 0xC) >> 2;
    sprite = obj_get_sprite(obj);
    obj->u.overlay.sprite->priority.bits.prio2 = (sprite->priority.byte & 0x30) >> 4;
    sprite = obj_get_sprite(obj);
    obj->u.overlay.sprite->priority.bits.prio3 = sprite->priority.byte >> 6;
    return obj;
}

enum
{
    LEAPER_IDLE = 0,
    LEAPER_SWAY = 1,
    LEAPER_LEAP = 2,
};

/* Upward speed (-0x320 in velY's 8.8 fixed point) a leaper jumps with. */
#define LEAPER_JUMP_SPEED 0xFCE0
/* How close (8.8 pixels) hero A comes from the left before it leaps. */
#define LEAPER_TRIGGER_DIST 0x2800

/* Shared per-line buffer (see hblank_iris_window); its first s16 is the surface's world y in pixels. */

/* Behavior of the leaper: it sways from side to side (mirrored to face its way) until hero A is
   within LEAPER_TRIGGER_DIST, then leaps up. Rising past the surface line it shows its splash
   once and hides it when the splash's animation ends; falling, its parts go to priority 2.
   While leaping it faces hero A. `gravity` is the frame's fall speed step. */
u32 obj_behavior_e060(struct TransObj *obj, u32 ctx, u16 gravity, u32 unused3, u8 msg)
{
    u16 phase;
    s32 dv;

    switch (msg)
    {
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->state = LEAPER_SWAY;
        break;
    case TRANS_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->u.overlay.sprite->flags.bits.refresh = 1;
        break;
    default:
        switch (obj->state)
        {
        case LEAPER_IDLE:
            break;
        case LEAPER_SWAY:
            obj->pos.x += obj->speedX;
            phase = obj->accelX;
            obj->speedX = gCosineTable[(u8)phase] / 64 * 2 / 3;
            obj->accelX = (phase + 1) & 0xFF;
            if (obj->speedX > 0)
                obj_get_sprite(obj)->oam.flip.x = 1;
            else
                obj_get_sprite(obj)->oam.flip.x = 0;
            if (gGamePtr->heroA->pos.x - obj->pos.x > -LEAPER_TRIGGER_DIST)
            {
                obj_set_sprite_kind(obj, 0x35);
                obj->accelX = 0;
                obj->accelY = 0;
                obj->speedY = LEAPER_JUMP_SPEED;
                obj->speedX = 0;
                obj->state = LEAPER_LEAP;
            }
            break;
        case LEAPER_LEAP:
            obj->speedX += obj->accelX;
            dv = (s16)gravity + obj->accelY;
            obj->speedY += dv;
            obj->pos.x += obj->speedX;
            obj->pos.y += (s16)obj->speedY;
            if ((s16)obj->speedY > 0)
            {
                obj_get_sprite(obj)->priority.bits.prio0 = 2;
                obj_get_sprite(obj)->priority.bits.prio1 = 2;
                obj_get_sprite(obj)->priority.bits.prio2 = 2;
                obj_get_sprite(obj)->priority.bits.prio3 = 2;
            }
            else if ((obj->pos.y >> 8) < gIrisHblankBuf->surfaceY)
            {
                if ((((u8)obj->u.overlay.value ^ 1) & 1) != 0)
                {
                    /* first time above the surface: show the splash */
                    obj->u.overlay.sprite->flags.bits.refresh = 0;
                    obj->sprite->oam.bits.objMode = 0;
                    obj->u.overlay.value |= 1;
                }
                else if (obj->u.overlay.sprite->flags.byte & 8)
                {
                    obj->u.overlay.sprite->flags.bits.refresh = 1;
                }
            }
            if (gGamePtr->heroA->pos.x - obj->pos.x > 0)
                obj_get_sprite(obj)->oam.flip.x = 1;
            else
                obj_get_sprite(obj)->oam.flip.x = 0;
            break;
        }
        break;
    }
    return TRANS_KEEP;
}

// Upward speed (-0x1F4 in velY's 8.8 fixed point) a hopper jumps with.
#define HOPPER_JUMP_SPEED 0xFE0C

enum
{
    HOPPER_IDLE = 0,
    HOPPER_HOPPING = 1,
    HOPPER_FREED = 2,
};

/* Behavior of an object that keeps hopping on its home spot. TRANS_MSG_ENTER runs its class's start
   hook and sets it hopping; TRANS_MSG_LEAVE runs the class's free hook. Each frame (msg 0) while
   hopping, velX grows by accelX and velY by the frame's `gravity` plus weight; once y passes the
   ground (homeY) it is put back on its home spot and jumps again. Always returns TRANS_KEEP. */
u32 obj_behavior_dfe0(struct TransObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg)
{
    s32 dv;
    s32 y;
    switch (msg)
    {
    case TRANS_MSG_ENTER:
        OBJ_CALL(obj, showSprite);
        obj->speedY = HOPPER_JUMP_SPEED;
        obj->state = HOPPER_HOPPING;
        break;
    case TRANS_MSG_LEAVE:
        OBJ_CALL(obj, hideSprite);
        obj->state = HOPPER_FREED;
        break;
    case TRANS_MSG_HURT:
        break;
    default:
        if (obj->state == HOPPER_HOPPING)
        {
            obj->speedX += obj->accelX;
            dv = (s16)gravity + obj->accelY;
            obj->speedY += dv;
            obj->pos.x += (s16)obj->speedX;
            y = obj->pos.y + (s16)obj->speedY;
            obj->pos.y = y;
            if (y > obj->u.hopper.home.y)
            {
                s32 homeX = obj->u.hopper.home.x;
                s32 homeY = *(volatile s32 *)&obj->u.hopper.home.y;
                obj->pos.x = homeX;
                obj->pos.y = homeY;
                obj->speedY = HOPPER_JUMP_SPEED;
            }
        }
        break;
    }
    return TRANS_KEEP;
}
