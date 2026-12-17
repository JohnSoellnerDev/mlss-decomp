#include "global.h"
#include "structs.h"
#include "ram_routines.h"
#include "struct/sub_obj.h"
#include "struct/pickup.h"
#include "struct/homing_obj.h"
#include "struct/homing_sprite.h"
#include "struct/step_vt.h"
#include "struct/sprite.h"
#include "struct/sprite_mode12.h"
#include "struct/game_state.h"
#include "actor/hero_chasers.h"
#include "actor/leaper.h"
#include "actor/light_chaser.h"
#include "actor/pickup_collect.h"
#include "effect/effect_scene.h"
#include "gfx/sprite_parts.h"
#include "scene/char_walker.h"
#include "scene/digit_counter.h"
#include "scene/obj_blocks.h"
#include "scene/scene_setup.h"
#include "system/agb_main.h"

struct InitRecord;

struct Char {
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

struct CharSpeedS {
    u8 filler0[0x14];
    s16 unk14;
};

extern struct GameState *gGamePtr;

/* A three-digit counter on screen (obj_create_digits, obj_add_value, obj_update_digits). */
struct DigitObj {
    struct Sprite *unk00; /* hundreds digit */
    struct Sprite *unk04; /* tens digit */
    struct Sprite *unk08; /* ones digit */
    u32 unk0C;
    u32 unk10;
    u32 unk14;
    u32 unk18;
    u32 unk1C; /* the value shown */
    u32 unk20; /* 0 still, 1 shaking (value went down), 2 blinking (value went up) */
    u32 unk24; /* frames left of the shake or blink */
    u32 unk28; /* shake: x offset, 0 or 4 */
    u32 unk2C;
    u32 unk30; /* first digit record: 0, or 10 for the other colour while blinking */
    u32 unk34; /* blink: frames until the colour flips */
};

struct TrackObj {
    u8 filler0[4];
    u32 unk04;
    u8 filler8[0xC];
    u16 unk14;
    u8 filler16[0x22];
    s16 unk38;
};

extern const u8 gTransitionClassE080[];
struct SubObj *obj_get_sprite(void *obj);

struct SubFlagBits {
    u8 f0 : 2;
    u8 f2 : 2;
    u8 f4 : 2;
    u8 f6 : 2;
};

extern const u8 gClassE380[];
u32 mt19937_next(void);
s32 rand_below(s32 n, u32 seed);
void obj_init_from_record(void *obj, struct InitRecord *arg);
void obj_create_sprite(void *obj, u32 zero);

void obj_update_digits(struct DigitObj *obj);
void obj_set_sprite_kind(void *obj, u32 kind);
void obj_release_sprite(void *obj);
void obj_add_value(void *a, s32 b);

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

enum {
    PICKUP_IDLE = 0,
    PICKUP_COLLECTED = 1, // pops up out of the hero that took it
    PICKUP_WAITING = 2,   // lies on the ground until its hero touches it
    PICKUP_LANDING = 3,   // falls until it reaches the ground
    PICKUP_LEAVING = 4,   // falls out of the screen
};

// Sound a pickup plays when it is collected.
#define SE_PICKUP 0x3B
// Upward speed (-0x190 in velY's 8.8 fixed point) a pickup jumps with.
#define PICKUP_JUMP_SPEED 0xFE70

enum HomingState {
    HOMING_GONE,
    HOMING_CHASE,
    HOMING_WAIT,
    HOMING_KNOCKED,
    HOMING_STUNNED,
    HOMING_DONE,
};

/* the hero it chases */
#define HOMING_TARGET ((struct HomingObj *)gGamePtr->charA)

extern s16 gCosineTable[];
extern s16 gSineTable[];
s32 atan2_angle(s32 x, s32 y);
void obj_enter_state4(void *obj);

/* Behaviour of a homing object (the thing that chases hero A): waits near the hero, then chases it, is
 * knocked away when hit, and is done once it leaves the view. Returns 1 when the object is finished. */
u32 obj_behavior_e1e0(struct HomingObj *obj, u32 ctx, u16 gravity, s32 *view, u8 msg)
{
    s32 y;
    s32 angle;
    s32 fall;

    switch (msg)
    {
    case OBJ_MSG_START:
        obj->klass->unk34((u8 *)obj + obj->klass->unk30);
        break;
    case OBJ_MSG_FREE:
        obj->klass->unk3C((u8 *)obj + obj->klass->unk38);
        obj->state = HOMING_DONE;
        break;
    case 7:
        break;
    default:
        switch (obj->state)
        {
        case HOMING_GONE:
            break;
        case HOMING_WAIT:
            if (obj->waitBehind == 0)
            {
                if (obj->x - HOMING_TARGET->x < -0x3200)
                {
                    obj->heading = 0x4000;
                    obj_set_sprite_kind(obj, 4);
                    ((struct HomingSprite *)obj_get_sprite(obj))->offsetY = 0;
                    obj->state = HOMING_CHASE;
                }
                else
                {
                    obj->bobPhase += 4;
                    ((struct HomingSprite *)obj_get_sprite(obj))->offsetY = (gCosineTable[obj->bobPhase & 0xFF] / 512) << 8;
                }
            }
            else
            {
                if (obj->x - HOMING_TARGET->x < 0x6400)
                {
                    obj->heading = 0x4000;
                    obj_set_sprite_kind(obj, 4);
                    ((struct HomingSprite *)obj_get_sprite(obj))->offsetY = 0;
                    obj->state = HOMING_CHASE;
                }
                else
                {
                    obj->bobPhase += 4;
                    ((struct HomingSprite *)obj_get_sprite(obj))->offsetY = (gCosineTable[obj->bobPhase & 0xFF] / 512) << 8;
                }
            }
            break;
        case HOMING_CHASE:
        {
            s32 dx;
            s32 bobY;

            obj->x += (s16)obj->vx;
            obj->y += (s16)obj->vy;
            obj->bobPhase += 2;
            bobY = obj->y + ((gCosineTable[obj->bobPhase & 0xFF] / 64) >> 1);
            obj->y = bobY;
            /* turn towards a point 32 px below hero A, both angles wrapped to -127..127 */
            dx = HOMING_TARGET->x - obj->x;
            bobY += 0x2000;
            angle = atan2_angle(dx, HOMING_TARGET->y - bobY);
            if (angle > 0x7F)
                angle -= 0x100;
            else if (angle < -0x7F)
                angle = 0x100 - angle;
            angle = ((s16)obj->heading >> 8) - angle;
            if (angle > 0x7F)
                angle -= 0x100;
            else if (angle < -0x7F)
                angle = 0x100 - angle;
            if (angle < 0)
                obj->heading += 0x96;
            else
                obj->heading -= 0x96;
            obj->vx = gCosineTable[obj->heading >> 8] / 64;
            obj->vy = gSineTable[obj->heading >> 8] / 64;
            /* face hero A */
            if (obj->x - HOMING_TARGET->x > 0)
                ((struct HomingSprite *)obj_get_sprite(obj))->flipX = 0;
            else
                ((struct HomingSprite *)obj_get_sprite(obj))->flipX = 1;
            if (obj_point_in_iris((struct Obj *)gGamePtr->camTarget, &obj->x, &HOMING_TARGET->x) != 0)
                obj_enter_state4(obj);
            if ((obj->unk2E & 1) == 0)
            {
                obj->x = 0;
                obj->state = HOMING_DONE;
            }
            break;
        }
        case HOMING_STUNNED:
            if ((s16)--obj->stunTimer <= 0)
            {
                /* 2 px a frame away from hero A */
                if (obj->x > HOMING_TARGET->x)
                    obj->vx = 0x200;
                else
                    obj->vx = 0xFE00;
                obj->heading = 0;
                obj->vy = 0;
                if (obj_get_sprite(obj) != 0)
                {
                    obj_set_sprite_kind(obj, 1);
                    ((struct HomingSprite *)obj_get_sprite(obj))->offsetY = 0;
                }
                obj->state = HOMING_KNOCKED;
            }
            break;
        case HOMING_KNOCKED:
            obj->vx = obj->vx + obj->heading;
            fall = (s16)gravity;
            fall += obj->extraGravity;
            obj->vy = obj->vy + fall;
            obj->x += (s16)obj->vx;
            y = obj->y + (s16)obj->vy;
            obj->y = y;
            /* gone once it is more than 256 px left of the view or 300 px right of it */
            if (obj->x - *view < -0x10000 || obj->x - *view > 0x12C00)
            {
                obj->x = 0;
                obj->state = HOMING_GONE;
                return 1;
            }
            obj->bobPhase += 4;
            obj->y = y + ((gCosineTable[obj->bobPhase & 0xFF] / 64) >> 1);
            break;
        case HOMING_DONE:
            obj->x = 0;
            return 1;
        }
        break;
    }
    return 0;
}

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

/* An enemy (class E380, made by obj_init_e380) that floats towards hero A and vanishes
   when it stays in the light circle around hero A. Positions are 8.8 pixels. 0x44 bytes. */
struct LightChaser {
    struct SubObj *sprite;  /* unk04/unk06: scale (0x100 = full size), unk11 bit 6: mirror */
    s32 posX;
    s32 posY;
    u8 filler0C[8];
    s16 velX;
    u8 filler16[2];
    u16 velY;
    u8 filler1A[6];
    u16 fallAccel;          /* added to the frame's gravity while falling */
    u8 filler22[2];
    u8 state;               /* LIGHT_CHASER_* */
    u8 filler25[7];
    u8 unk2C;               /* unk2C/unk2D: bytes 0xA/0xB of the init record */
    u8 unk2D;
    u8 filler2E[2];
    struct E0E0Table *klass;
    u32 unk34;
    struct SubObj *poof;    /* puff shown where it vanishes */
    u16 kind;
    u16 bobPhase;           /* gSineTable index of the up-and-down bob */
    u8 lightTimer;          /* frames spent in the light */
    u8 shake;               /* 0 or 4: x jitter while in the light */
};

enum {
    LIGHT_CHASER_GONE = 0,
    LIGHT_CHASER_CHASE = 2,
    LIGHT_CHASER_FALL = 4,
    LIGHT_CHASER_POOF = 5,
    LIGHT_CHASER_IN_LIGHT = 6,
};
struct ModeBits {
    s8 mode : 5;
};

extern const u8 gClassE100[];
extern u8 gGameMode;

/* Class E100 object (made by obj_init_e100): a sprite with an overlay sprite that the scene
   state picks. */
struct E100Obj {
    struct SubObj *sprite;
    u8 filler04[0x2C];
    const void *klass;
    struct SubObj *overlay; /* 0 in game modes above 5 */
    u16 kind;
};

struct SpriteMode11 {
    u8 low2 : 2;
    u8 mode : 2;
    u8 high : 4;
};

/* obj_behavior_e0e0's states (E0E0Char.unk24) */
enum {
    E0E0_IDLE = 0,
    E0E0_WATCH_HEROES = 1, // tells each hero past it (OBJ_MSG_HERO_PASSED), counts them
    E0E0_WAIT_HEROES = 2,  // both are past: done once both heroes are in state 8
    E0E0_TRIGGERED = 3,    // shows its triggered sprite
};

#define OBJ_MSG_E0E0_TRIGGER 0xC // what obj_behavior_e0e0 gets to switch to E0E0_TRIGGERED
#define OBJ_MSG_HERO_PASSED 0xD  // what obj_behavior_e0e0 sends a hero that is past it
#define SE_E0E0_TRIGGER 0xAC

/* Class E080 object (made by obj_init_e080): a sprite with a hidden overlay sprite at the
   screen centre. */
struct E080Obj {
    struct SubObj *sprite;
    u8 filler04[0x2C];
    const void *klass;
    struct SubObj *overlay;
    u16 kind;
};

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

/* A sprite that slides in from the left, holds, then slides out to the right (obj_anim_fall_step). */
struct FallObj {
    u16 unk00;            /* hold timer, frames */
    u8 filler02[2];
    struct Sprite *unk04; /* its sprite */
    u16 unk08;            /* 1: slide in, 2: hold, 3: slide out */
    u8 filler0A[2];
    u32 unk0C;            /* x (8.8) */
    u8 filler10[4];
    u32 unk14;            /* x speed (8.8) */
    u8 filler18[4];
    u32 unk1C;            /* x acceleration (8.8) */
};

/* The same object as FallObj, seen from obj_create_sprite_record. */
struct RecObj {
    u8 filler0[4];
    struct Sprite *unk04; /* its sprite */
    u16 unk08;            /* state of obj_anim_fall_step, 1: moving */
    u8 filler0A[2];
    u32 unk0C;            /* x (8.8) */
    u32 unk10;            /* y (8.8) */
};

extern u8 gSys[];
#define SYS_LANGUAGE 0x8C0 /* gSys[SYS_LANGUAGE]: the game's language, 0-4 */

struct SceneStep {
    u8 filler0[4];
    const struct StepVt *klass;
};

/* An x, y pair (8.8), as Char keeps its position at unk04 */
struct CharXY {
    s32 x;
    s32 y;
};

extern vu16 gUnk_02000004;
extern u16 gUnk_02000040;
extern u8 gUnk_02000048[];
extern u8 gUnk_02000050[];
extern const u8 gHeapTagTransitionSprite[];
extern const u8 gHeapTagTransitionBasic[];
void *obj_init_find_type13(void *obj);
void *obj_init_basic(void *obj);
void irq_copy_tilemaps(void);
void irq_hblank_line(void);
