/* Leaper that sways and then leaps at hero A, and the object that keeps hopping on its home spot. */

#include "global.h"
#include "struct/sub_obj.h"
#include "struct/sprite.h"
#include "struct/game_state.h"
#include "structs.h"
#include "ram_routines.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "actor/leaper.h"

struct InitRecord;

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

extern const u8 gTransitionClassE080[];
struct SubObj *obj_get_sprite(void *obj);

struct SubFlagBits {
    u8 f0 : 2;
    u8 f2 : 2;
    u8 f4 : 2;
    u8 f6 : 2;
};
void obj_init_from_record(void *obj, struct InitRecord *arg);
void obj_create_sprite(void *obj, u32 zero);
void obj_set_sprite_kind(void *obj, u32 kind);

/* Messages an object's behavior gets besides the per-frame update (0). */
enum {
    OBJ_MSG_START = 3,
    OBJ_MSG_FREE = 4,
    OBJ_MSG_JUMP_TO_HERO_A = 6, // jump so it comes down where hero A will be in 90 frames
    OBJ_MSG_JUMP_AWAY = 0x12,   // jump and fall out of the screen
};

// What a behavior function returns.
enum {
    OBJ_KEEP = 0,
    OBJ_DONE = 1,     // remove it
    OBJ_MISSED = 2,   // left behind by the bros
};

extern s16 gCosineTable[];

struct E0E0Char {
    u8 filler0[4];
    s32 unk04;
    s32 unk08;
    u8 filler0C[0x18];
    u8 unk24;
    u8 filler25[0xB];
    struct E0E0Table *unk30;
    struct SubObj *unk34;
    u16 unk38;
};

struct SpriteMode11 {
    u8 low2 : 2;
    u8 mode : 2;
    u8 high : 4;
};

/* Class E080 object (made by obj_init_e080): a sprite with a hidden overlay sprite at the
   screen centre. */
struct E080Obj {
    struct SubObj *sprite;
    u8 filler04[0x2C];
    const void *klass;
    struct SubObj *overlay;
    u16 kind;
};

/* Sets up a class E080 object of the given kind: its sprite (unk11 mode 1) and an overlay
   sprite (record 2 of 0x500A), hidden, at the screen centre (120, 80), with the sprite's
   2-bit fields at +0x1F copied one by one. */
struct E080Obj *obj_init_e080(struct E080Obj *obj, u32 initArg, u16 kind)
{
    struct SubObj *sprite;

    obj_init_from_record(obj, (struct InitRecord *)initArg);
    obj->klass = gTransitionClassE080;
    obj->kind = kind;
    obj_create_sprite(obj, 0);
    ((struct SpriteMode11 *)&obj->sprite->unk11)->mode = 1;
    obj->overlay = (struct SubObj *)create_obj_de4(4, 0x500A, 0, -1, -1, -1, -1);
    obj_load_record((struct RecObj *)obj->overlay, 2, -1, (void (*)(void *, s32))0, 0);
    sprite_update_cd0((struct ObjNode *)obj->overlay);
    ((struct FlagBit5 *)&obj->overlay->unk12)->bit5 = 1; /* hidden */
    obj->overlay->unk00 = 0x78;
    obj->overlay->unk02 = 0x50;
    obj->overlay->unkE = 0x13;

    sprite = obj_get_sprite(obj);
    ((struct SubFlagBits *)&obj->overlay->unk1F)->f0 = (u32)(sprite->unk1F << 30) >> 30;
    sprite = obj_get_sprite(obj);
    ((struct SubFlagBits *)&obj->overlay->unk1F)->f2 = (sprite->unk1F & 0xC) >> 2;
    sprite = obj_get_sprite(obj);
    ((struct SubFlagBits *)&obj->overlay->unk1F)->f4 = (sprite->unk1F & 0x30) >> 4;
    sprite = obj_get_sprite(obj);
    ((struct SubFlagBits *)&obj->overlay->unk1F)->f6 = sprite->unk1F >> 6;
    return obj;
}

/* An enemy (class E060) that sways from side to side under the surface until hero A comes
   near, then leaps out with a splash and falls back. Positions are 8.8 pixels. */
struct Leaper {
    struct SubObj *sprite;  /* unk11 bit 6: mirror, unk1F: the parts' priorities */
    s32 posX;
    s32 posY;
    u8 filler0C[8];
    s16 velX;
    u8 filler16[2];
    u16 velY;
    u8 filler1A[2];
    u16 phase;              /* LEAPER_SWAY: gCosineTable index; LEAPER_LEAP: x acceleration */
    u8 filler1E[2];
    u16 fallAccel;          /* added to the frame's gravity */
    u8 filler22[2];
    u8 state;               /* LEAPER_* */
    u8 filler25[0xB];
    struct E0E0Table *klass;
    struct SubObj *splash;  /* shown once where it breaks the surface */
    u16 flags;              /* bit 0: the splash has been shown */
};

enum {
    LEAPER_IDLE = 0,
    LEAPER_SWAY = 1,
    LEAPER_LEAP = 2,
};

/* Upward speed (-0x320 in velY's 8.8 fixed point) a leaper jumps with. */
#define LEAPER_JUMP_SPEED 0xFCE0
/* How close (8.8 pixels) hero A comes from the left before it leaps. */
#define LEAPER_TRIGGER_DIST 0x2800

/* Shared per-line buffer (see hblank_iris_window); its first s16 is the surface's world y in pixels. */
extern u8 *gUnk_03001014;

/* Behavior of the leaper: it sways from side to side (mirrored to face its way) until hero A is
   within LEAPER_TRIGGER_DIST, then leaps up. Rising past the surface line it shows its splash
   once and hides it when the splash's animation ends; falling, its parts go to priority 2.
   While leaping it faces hero A. `gravity` is the frame's fall speed step. */
u32 obj_behavior_e060(struct Leaper *obj, u32 ctx, u16 gravity, u32 unused3, u8 msg)
{
    u16 phase;
    s32 dv;

    switch (msg) {
    case OBJ_MSG_START:
        obj->klass->unk34((u8 *)obj + obj->klass->unk30);
        obj->state = LEAPER_SWAY;
        break;
    case OBJ_MSG_FREE:
        obj->klass->unk3C((u8 *)obj + obj->klass->unk38);
        ((struct FlagBit5 *)&obj->splash->unk12)->bit5 = 1;
        break;
    default:
        switch (obj->state) {
        case LEAPER_IDLE:
            break;
        case LEAPER_SWAY:
            obj->posX += (s16)obj->velX;
            phase = obj->phase;
            obj->velX = gCosineTable[(u8)phase] / 64 * 2 / 3;
            obj->phase = (phase + 1) & 0xFF;
            if ((s16)obj->velX > 0)
                ((struct Bits8 *)&obj_get_sprite(obj)->unk11)->b6 = 1;
            else
                ((struct Bits8 *)&obj_get_sprite(obj)->unk11)->b6 = 0;
            if (((struct E0E0Char *)gGamePtr->charA)->unk04 - obj->posX > -LEAPER_TRIGGER_DIST) {
                obj_set_sprite_kind(obj, 0x35);
                obj->phase = 0;
                obj->fallAccel = 0;
                obj->velY = LEAPER_JUMP_SPEED;
                obj->velX = 0;
                obj->state = LEAPER_LEAP;
            }
            break;
        case LEAPER_LEAP:
            obj->velX += obj->phase;
            dv = (s16)gravity + obj->fallAccel;
            obj->velY = obj->velY + dv;
            obj->posX += (s16)obj->velX;
            obj->posY += (s16)obj->velY;
            if ((s16)obj->velY > 0) {
                ((struct SubFlagBits *)&obj_get_sprite(obj)->unk1F)->f0 = 2;
                ((struct SubFlagBits *)&obj_get_sprite(obj)->unk1F)->f2 = 2;
                ((struct SubFlagBits *)&obj_get_sprite(obj)->unk1F)->f4 = 2;
                ((struct SubFlagBits *)&obj_get_sprite(obj)->unk1F)->f6 = 2;
            } else if ((s32)(obj->posY >> 8) < *(s16 *)gUnk_03001014) {
                if ((((u8)obj->flags ^ 1) & 1) != 0) {
                    /* first time above the surface: show the splash */
                    ((struct FlagBit5 *)&obj->splash->unk12)->bit5 = 0;
                    ((struct SubFlagBits *)&obj->sprite->unk11)->f2 = 0;
                    obj->flags |= 1;
                } else if (obj->splash->unk12 & 8) {
                    obj->splash->unk12 |= 0x20;
                }
            }
            if (((struct E0E0Char *)gGamePtr->charA)->unk04 - obj->posX > 0)
                ((struct Bits8 *)&obj_get_sprite(obj)->unk11)->b6 = 1;
            else
                ((struct Bits8 *)&obj_get_sprite(obj)->unk11)->b6 = 0;
            break;
        }
        break;
    }
    return OBJ_KEEP;
}
// Upward speed (-0x1F4 in velY's 8.8 fixed point) a hopper jumps with.
#define HOPPER_JUMP_SPEED 0xFE0C

enum {
    HOPPER_IDLE = 0,
    HOPPER_HOPPING = 1,
    HOPPER_FREED = 2,
};

// An object that keeps hopping on its home spot (obj_behavior_dfe0).
struct DfeObj {
    u8 filler0[4];
    s32 x;              // 24.8 fixed point
    s32 y;
    u8 filler0C[8];
    u16 velX;           // read as s16
    u8 filler16[2];
    u16 velY;
    u8 filler1A[2];
    u16 accelX;
    u8 filler1E[2];
    u16 weight;         // added to the frame's gravity
    u8 filler22[2];
    u8 state;           // HOPPER_*
    u8 filler25[0xB];
    struct E0E0Table *klass;
    u8 filler34[4];
    s32 homeX;
    s32 homeY;          // the ground: a hop ends once y passes it
};

/* Behavior of an object that keeps hopping on its home spot. OBJ_MSG_START runs its class's start
   hook and sets it hopping; OBJ_MSG_FREE runs the class's free hook. Each frame (msg 0) while
   hopping, velX grows by accelX and velY by the frame's `gravity` plus weight; once y passes the
   ground (homeY) it is put back on its home spot and jumps again. Always returns OBJ_KEEP. */
u32 obj_behavior_dfe0(struct DfeObj *obj, u32 unused1, u16 gravity, u32 unused3, u8 msg)
{
    struct E0E0Table *klass;
    s32 dv;
    s32 y;
    switch (msg)
    {
    case OBJ_MSG_START:
        klass = obj->klass;
        klass->unk34((u8 *)obj + klass->unk30);
        obj->velY = HOPPER_JUMP_SPEED;
        obj->state = HOPPER_HOPPING;
        break;
    case OBJ_MSG_FREE:
        klass = obj->klass;
        klass->unk3C((u8 *)obj + klass->unk38);
        obj->state = HOPPER_FREED;
        break;
    case 5:
        break;
    default:
        if (obj->state == HOPPER_HOPPING)
        {
            obj->velX += obj->accelX;
            dv = (s16)gravity + obj->weight;
            obj->velY = obj->velY + dv;
            obj->x += (s16)obj->velX;
            y = obj->y + (s16)obj->velY;
            obj->y = y;
            if (y > obj->homeY)
            {
                s32 homeX = obj->homeX;
                s32 homeY = *(volatile s32 *)&obj->homeY;
                obj->x = homeX;
                obj->y = homeY;
                obj->velY = HOPPER_JUMP_SPEED;
            }
        }
        break;
    }
    return OBJ_KEEP;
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
