#ifndef GUARD_STRUCT_CART_OBJ_H
#define GUARD_STRUCT_CART_OBJ_H

#include "global.h"
#include "struct/vtable.h"
#include "struct/vec.h"

#define CART_LINES 228 /* the lines of the VBlank too */

/* What the HBlank interrupts and the DMA read for every line of the screen (gCartLines) */
struct CartLines
{
    s16 surfaceY; /* the surface's world y in pixels; below it BG2 is wavy (waveScroll) */
    s16 barLines; /* lines blacked out at the top and at the bottom */
    u16 win0h[CART_LINES]; /* REG_WIN0H */
    u16 color[CART_LINES]; /* backdrop colour */
    s16 waveScroll[CART_LINES]; /* BG2's horizontal scroll */
    u16 wavePhase;
};

struct Sprite;
struct TileRing;

/* What a CartObj is: the kind of its CartSpawn. */
enum CartObjKind
{
    CART_OBJ_MARIO = 0,
    CART_OBJ_LUIGI = 1,
    CART_OBJ_BOO = 2, /* floats towards Mario, vanishes in the light */
    CART_OBJ_POLE = 4,
    CART_OBJ_MARIO_DROPPER = 5,    /* falls when its hero comes near */
    CART_OBJ_LUIGI_DROPPER = 6,
    CART_OBJ_GROUND_BAT = 7,       /* bobs in place, then goes for Mario */
    CART_OBJ_DIAMOND = 8,
    CART_OBJ_HOMING_BAT = 9,        /* bobs in place, then flies at Mario */
    CART_OBJ_DIAMOND_GOAL = 11,
    CART_OBJ_MARIO_SIGN = 12,      /* the end of the level */
    CART_OBJ_LUIGI_SIGN = 13,
    CART_OBJ_CHEEP = 14,      /* leaps out of the water */
    CART_OBJ_LAMP = 15,
    CART_OBJ_LATE_DIAMOND = 16,     /* its sprite only exists near the screen; in no level */
    CART_OBJ_BATTERY = 17,     /* makes the light full size again */
    CART_OBJ_FLAME = 18,
    CART_OBJ_GUIDE = 19,       /* the tutorial's texts appear at it */
};

/* The sprites of the cart game */
#define SPRITE_CART_BANNERS 0x5005
#define SPRITE_CART_OBJS 0x5008
#define SPRITE_CART_WATER 0x500A
#define SPRITE_CART_DIGITS 0x500C

#define CART_SPRITE_NONE 0xFF

/* Animations of SPRITE_CART_OBJS */
enum CartAnim
{
    CART_ANIM_AIM_FAR_RIGHT = 0, /* Mario turns with his light */
    CART_ANIM_AIM_RIGHT = 4,
    CART_ANIM_AIM_UP = 5,
    CART_ANIM_AIM_LEFT = 6,
    CART_ANIM_MARIO_WON = 0xB,
    CART_ANIM_LUIGI_WON = 0xC,
    CART_ANIM_MARIO_LOST = 0xD,
    CART_ANIM_LUIGI_LOST = 0xE,
    CART_ANIM_DROPPER_SHAKE = 0x19,
    CART_ANIM_DROPPER_FALL = 0x1A,
    CART_ANIM_DROPPER_DUST = 0x1B,
    CART_ANIM_DIAMOND_TAKEN = 0x26,
    CART_ANIM_PUFF = 0x27,
    CART_ANIM_MARIO_HURT = 0x28,
    CART_ANIM_LUIGI_HURT = 0x29,
};

/* What a class's update gets as msg. */
enum CartObjMsg
{
    CART_MSG_FRAME = 0,
    CART_MSG_CREATED = 1,        /* heroes only */
    CART_MSG_ENTER = 3,          /* it came near the screen */
    CART_MSG_LEAVE = 4,
    CART_MSG_HURT = 5,           /* heroes only */
    CART_MSG_JUMP_TO_MARIO = 6, /* jump so it comes down where Mario will be in 90 frames */
    CART_MSG_LIT = 7,            /* it is in the light */
    CART_MSG_LEVEL_END = 0xC,
    CART_MSG_PAST_SIGN = 0xD,    /* heroes only */
    CART_MSG_JUMP_AWAY = 0x12,   /* jump and fall out of the screen */
};

/* What the update of the objects that can be collected or beaten returns. */
enum CartObjResult
{
    CART_OBJ_KEEP,
    CART_OBJ_DONE,   /* remove it */
    CART_OBJ_MISSED, /* left behind by the heroes */
};

/* CartObj.flags: on the screen or at most 32 pixels beside it */
#define CART_OBJ_NEAR_SCREEN 1

/* CartHeroData.flags */
#define HERO_FLAG_HURT 1
#define HERO_FLAG_NO_JUMP 4
#define HERO_FLAG_JUMP_HELD 0x100 /* the jump key is down: a hero on the ground jumps */
#define HERO_FLAG_FIXED 0x800     /* its sprite stays where it is on screen */

#define HERO_NOT_HURT(bro) ((((bro)->u.hero.flags ^ HERO_FLAG_HURT) & HERO_FLAG_HURT) != 0)

/* CartObj.state of the invisible goal line */
enum CartGoalState
{
    GOAL_OFF,
    GOAL_WATCH_BROS,
    GOAL_PASSED /* by both */
};

/* CartObj.state of the heroes */
enum CartHeroState
{
    HERO_STATE_NONE = 0,
    HERO_STATE_GROUND = 2, /* on the floor: follows the slope, waits for a jump */
    HERO_STATE_AIR = 3,    /* jumping or falling until it reaches the floor */
    HERO_STATE_SLOPE = 4,  /* landed on a slope too steep to stand on: slides */
    HERO_STATE_FELL = 5,   /* below the screen */
    HERO_STATE_GONE = 6,
    HERO_STATE_PAST_SIGN = 8, /* stands at the end of the level */
    HERO_STATE_WAIT = 9,      /* before the start */
};

/* What the classes keep behind the common part of a CartObj. */
struct CartPlainData
{
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
};

struct CartHeroData
{
    s16 param;
    u16 flags; /* HERO_FLAG_* */
    s16 hurtTimer;
    u8 filler6[2];
    struct CartObj *child; /* moves with the hero while he is hurt */
    u16 unused;
    u8 savedAnim; /* the sprite's record before he was hurt */
    u8 fillerF;
    s32 floorY;
};

struct CartMoverData
{
    s16 param;
    s16 timer; /* frames left in the current state */
    u16 phase; /* gCosineTable index of the up-and-down bob */
};

struct CartDropperData
{
    s16 param;
    s16 timer;
    s32 groundY;           /* ground height under the object, refreshed every frame */
    struct Sprite *shadow; /* on the ground until it falls (older version only) */
    struct Sprite *dust;   /* shown for 20 frames where it lands */
};

struct CartBooData
{
    struct CartObj *child;
    struct Sprite *puff; /* shown where it vanishes */
    u16 param;
    u16 phase;           /* gSineTable index of the up-and-down bob */
    u8 lightTimer;       /* frames spent in the light */
    s8 shake;            /* 0 or 4: x jitter while in the light */
};

struct CartOverlayData
{
    struct Sprite *sprite; /* a second sprite: the caption */
    u16 value; /* heroes past it this frame */
};

struct CartBatteryData
{
    s16 param;
    u8 filler2[2];
    struct Vec2 home; /* the spot it hops on */
};

struct CartPoleData
{
    s16 drift; /* x speed against the camera */
    u8 filler2[2];
    u16 unused;
    u8 filler6[2];
    u16 param;
};

struct CartLampData
{
    s16 param;
    u32 unused4;
};

struct CartCheepData
{
    struct Sprite *splash;
    u16 splashed; /* 1 once the splash was shown */
    u32 unused8;
};

union CartObjData
{
    struct CartPlainData plain;
    struct CartHeroData hero;
    struct CartMoverData mover;
    struct CartDropperData dropper;
    struct CartBooData boo;
    struct CartOverlayData overlay;
    struct CartBatteryData battery;
    struct CartPoleData pole;
    struct CartLampData lamp;
    struct CartCheepData cheep;
};

struct CartObj;

/* The class of a CartObj. All derive from gCartObjClass. */
struct CartObjClass
{
    struct ClassInfo info;
    OBJ_METHOD(void, destroy, struct CartObj *self, u32 flags); /* flags bit 0: free its memory too */
    /* one frame (msg 0), or a enum CartObjMsg; what a result other than 0 means depends on the kind */
    OBJ_METHOD(u32, update, struct CartObj *self, struct TileRing *ground, s16 gravity, struct Vec2 *scroll,
               u32 msg);
    OBJ_METHOD(void, placeSprite, struct CartObj *self, struct Vec2 *scroll);
    OBJ_METHOD(void, moveBySpeed, struct CartObj *self, s32 extraY);
    OBJ_METHOD(void, updateSpeed, struct CartObj *self);
    OBJ_METHOD(void, showSprite, struct CartObj *self);
    OBJ_METHOD(void, hideSprite, struct CartObj *self);
};

/* An object of the mine cart game: a sprite that moves with speed and acceleration, updated by its class.
 * Positions are 24.8 fixed point, speeds 8.8. */
struct CartObj
{
    struct Sprite *sprite;
    struct Vec2 pos;
    struct Vec2 prev;
    s16 speedX;
    u8 filler16[2];
    s16 speedY;
    u8 filler1A[2];
    s16 accelX; /* some classes keep an angle here */
    u8 filler1E[2];
    u16 accelY; /* on top of the game's gravity */
    u8 filler22[2];
    u8 state;
    /* copied from the CartSpawn record */
    u8 kind; /* enum CartObjKind */
    u8 variant;
    u8 spriteBank;
    u8 width;
    u8 height;
    u8 spriteId;
    u8 anim;
    u8 depth;
    u8 priority;
    u8 flags; /* CART_OBJ_NEAR_SCREEN */
    u8 filler2F;
    const struct CartObjClass *klass;
    union CartObjData u;
};

/* The memory for an object whose class keeps `data` */
#define CART_OBJ_NEW(data, tag) heap_new(OFFSET_OF(struct CartObj, u) + sizeof(struct data), 1, tag, 0)

/* the older version of the game */
extern const struct CartObjClass gOldCartFlameClass;
extern const struct CartObjClass gOldCartBatteryClass;
extern const struct CartObjClass gOldCartLampClass;
extern const struct CartObjClass gOldCartCheepClass;
extern const struct CartObjClass gOldCartLuigiSignClass;
extern const struct CartObjClass gOldCartMarioSignClass;
extern const struct CartObjClass gOldCartDiamondGoalClass;
extern const struct CartObjClass gOldCartLateDiamondClass;
extern const struct CartObjClass gOldCartDiamondClass;
extern const struct CartObjClass gOldCartHomingBatClass;
extern const struct CartObjClass gOldCartGroundBatClass;
extern const struct CartObjClass gOldCartLuigiDropperClass;
extern const struct CartObjClass gOldCartMarioDropperClass;
extern const struct CartObjClass gOldCartPoleClass;
extern const struct CartObjClass gOldCartEmptyObjClass;
extern const struct CartObjClass gOldCartBooClass;
extern const struct CartObjClass gOldCartHeroClass;
extern const struct CartObjClass gCartObjClass;
/* the mine cart game */
extern const struct CartObjClass gCartGuideClass;
extern const struct CartObjClass gCartFlameClass;
extern const struct CartObjClass gCartBatteryClass;
extern const struct CartObjClass gCartLampClass;
extern const struct CartObjClass gCartCheepClass;
extern const struct CartObjClass gCartLuigiSignClass;
extern const struct CartObjClass gCartMarioSignClass;
extern const struct CartObjClass gCartDiamondGoalClass;
extern const struct CartObjClass gCartLateDiamondClass;
extern const struct CartObjClass gCartDiamondClass;
extern const struct CartObjClass gCartHomingBatClass;
extern const struct CartObjClass gCartGroundBatClass;
extern const struct CartObjClass gCartLuigiDropperClass;
extern const struct CartObjClass gCartMarioDropperClass;
extern const struct CartObjClass gCartPoleClass;
extern const struct CartObjClass gCartEmptyObjClass;
extern const struct CartObjClass gCartBooClass;
extern const struct CartObjClass gCartHeroClass;

#define CART_LIGHT_FULL_SCALE 0x10000

enum CartLightFlags
{
    CART_LIGHT_ON = 1,
    CART_LIGHT_GROWING = 4,   /* scale grows towards targetScale (cart_light_grow_to) */
    CART_LIGHT_CHANGING = 8,  /* the scale changes: it grows, or else shrinks */
    CART_LIGHT_NO_WOBBLE = 0x20,
};

/* Mario's light: a circle around him whose edges the HBlank interrupt sets for every line. 24.8 fixed
 * point. */
struct CartLight
{
    u16 *rows;          /* REG_WIN0H for each scanline */
    struct Vec2 scroll; /* minus the centre */
    struct Vec2 offset; /* the centre, from the hero */
    s16 wobbleX;        /* added to the offset each frame of the wobble */
    u8 filler16[2];
    s16 wobbleY;
    u8 filler1A[2];
    s16 wobblePhase; /* gCosineTable index, +12 a frame from 1 until it passes 0xFF; 0: no wobble */
    u8 filler1E[2];
    s16 lastWobbleY;
    u8 filler22[2];
    s16 unused;
    u8 filler26[2];
    struct Sprite *sprite;
    s16 flags; /* enum CartLightFlags */
    u8 filler2E[2];
    s32 radius; /* pixels */
    s32 scale;  /* 16.16: the part of the radius that counts as lit (cart_light_hits) */
    s32 targetScale;
    s32 scaleStep;
    s32 unused2;
};

/* An object of a level; cart_obj_init copies it into the CartObj. */
struct CartSpawn
{
    s16 x;         /* pixels; x and y are both 0 at the end of the list */
    s16 y;
    u8 width;      /* the collision box */
    u8 height;
    u8 variant;    /* read by the object's class */
    u8 spriteBank;
    u8 spriteId;   /* CART_SPRITE_NONE: it has none */
    u8 anim;
    u8 depth;      /* the sprite's draw order */
    u8 priority;   /* 0-3, the BG priority of all the sprite's parts */
    u8 kind;       /* picks the class (old_cart_obj_create, cart_obj_create) */
    u8 fillerD[3];
};

/* A level of the mine cart game (gCartLevels) */
struct CartLevel
{
    const void *marioMap;     /* packed map of BG1, and its surface table (not used) */
    struct Surface *marioSurfaces;
    const void *luigiMap;     /* BG3 */
    struct Surface *luigiSurfaces;
    struct CartSpawn *spawns;
    const void *mapBack;  /* BG0 */
    u16 width;            /* 256 px units */
    u8 diamondGoal;          /* diamonds needed at the end of the level */
    u8 waterLine;         /* scanline, 0: none */
    u16 walkSpeed;
    u8 filler1E[0x2];
};

struct CartStep;

/* The class of a CartStep. */
struct CartStepClass
{
    struct ClassInfo info;
    OBJ_METHOD(void, destroy, struct CartStep *self, u32 flags); /* flags bit 0: free its memory too */
    /* One frame. game is a CartGame or an OldCartGame; returns 0 when the game is over. */
    OBJ_METHOD(s32, run, struct CartStep *self, void *game);
    OBJ_METHOD(void, unused18, struct CartStep *self);
};

/* What the game does now (CartGame.step): explain it, set the level up, play, end the level... A step
 * replaces itself with the next one. */
struct CartStep
{
    s32 state;
    const struct CartStepClass *klass;
};

/* The start of a level: when the banner leaves, the light closes in; once the banner is gone the game starts. */
struct CartReadyStep
{
    struct CartStep base;
    s32 unused;
    s32 timer;
    s32 radius;      /* 8.8 */
    s32 unused2;
    s32 stepX;       /* added to the light's offset each frame */
    s32 stepY;
    s32 shrink;      /* taken off the radius each frame */
    s32 bg2Priority; /* BG2CNT priority before */
};

/* The end of a level: the goal's two objects react, then the screen fades out. */
struct CartNextStep
{
    struct CartStep base;
    struct CartObj *marioSign; /* CART_OBJ_MARIO_SIGN and CART_OBJ_LUIGI_SIGN */
    struct CartObj *luigiSign;
    s32 timer;
    s32 unused;
    s32 bars;               /* 8.8 */
};

/* the older version of the game */
extern const struct CartStepClass gOldCartEndStepClass;
extern const struct CartStepClass gOldCartNextStepClass;
extern const struct CartStepClass gOldCartPlayStepClass;
extern const struct CartStepClass gOldCartReadyStepClass;
extern const struct CartStepClass gOldCartSetupStepClass;
extern const struct CartStepClass gOldCartStepClass;
/* the mine cart game */
extern const struct CartStepClass gCartGameOverStepClass;
extern const struct CartStepClass gCartClearStepClass;
extern const struct CartStepClass gCartNextStepClass;
extern const struct CartStepClass gCartTutorialStepClass;
extern const struct CartStepClass gCartPlayStepClass;
extern const struct CartStepClass gCartReadyStepClass;
extern const struct CartStepClass gCartSetupStepClass;
extern const struct CartStepClass gCartStepClass;

/* How far apart two coordinates are */
#define CART_DISTANCE(a, b) ((a) > (b) ? (a) - (b) : (a) < (b) ? (b) - (a) : 0)

/* One step of an object that is thrown or falls; `gravity` is the game's, accelY comes on top. */
static inline void cart_obj_fall(struct CartObj *obj, s16 gravity)
{
    s32 fall;

    obj->speedX += obj->accelX;
    fall = gravity + obj->accelY;
    obj->speedY += fall;
    obj->pos.x += obj->speedX;
    obj->pos.y += obj->speedY;
}

extern struct CartLines *gCartLines;

#endif /* GUARD_STRUCT_CART_OBJ_H */
