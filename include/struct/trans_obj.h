#ifndef GUARD_STRUCT_TRANS_OBJ_H
#define GUARD_STRUCT_TRANS_OBJ_H

#include "global.h"
#include "struct/vtable.h"
#include "struct/vec.h"

/* What the scenes' HBlank interrupts and DMA read per screen line (gIrisHblankBuf) */
struct IrisBuf
{
    s16 surfaceY; /* the surface's world y in pixels; below it BG2 is wavy (waveScroll) */
    s16 barLines; /* lines blacked out at the top and at the bottom */
    u16 win0h[0xE4]; /* REG_WIN0H */
    u16 color[0xE4]; /* backdrop colour */
    s16 waveScroll[0xE4]; /* BG2's horizontal scroll */
    u16 wavePhase;
};

struct Sprite;
struct TileRing;

/* What a TransObj is: the kind of its TransSpawn. A and B are the heroes' ground levels. */
enum TransObjKind
{
    TRANS_KIND_HERO_A = 0,
    TRANS_KIND_HERO_B = 1,
    TRANS_KIND_LIGHT_CHASER = 2, /* floats towards hero A, vanishes in the light */
    TRANS_KIND_CLOUD = 4,
    TRANS_KIND_DROPPER_A = 5,    /* falls when its hero comes near */
    TRANS_KIND_DROPPER_B = 6,
    TRANS_KIND_WALKER = 7,       /* bobs in place, then goes for hero A */
    TRANS_KIND_COIN = 8,
    TRANS_KIND_FLYER = 9,        /* bobs in place, then flies at hero A */
    TRANS_KIND_COIN_GOAL = 11,
    TRANS_KIND_SIGN_A = 12,      /* the end of the level */
    TRANS_KIND_SIGN_B = 13,
    TRANS_KIND_LEAPER = 14,      /* leaps out of the water */
    TRANS_KIND_LAMP = 15,
    TRANS_KIND_COIN_16 = 16,     /* a coin of another class */
    TRANS_KIND_BATTERY = 17,     /* makes the light full size again */
    TRANS_KIND_FLAME = 18,
    TRANS_KIND_FOCUS = 19,       /* the tutorial's texts appear at it */
};

/* What a class's update gets as msg. */
enum TransObjMsg
{
    TRANS_MSG_FRAME = 0,
    TRANS_MSG_CREATED = 1,        /* heroes only */
    TRANS_MSG_ENTER = 3,          /* it came near the screen */
    TRANS_MSG_LEAVE = 4,
    TRANS_MSG_HURT = 5,           /* heroes only */
    TRANS_MSG_JUMP_TO_HERO_A = 6, /* jump so it comes down where hero A will be in 90 frames */
    TRANS_MSG_LIT = 7,            /* it is in the light */
    TRANS_MSG_LEVEL_END = 0xC,
    TRANS_MSG_PAST_SIGN = 0xD,    /* heroes only */
    TRANS_MSG_JUMP_AWAY = 0x12,   /* jump and fall out of the screen */
};

/* What the update of the objects that can be collected or beaten returns. */
enum TransObjResult
{
    TRANS_KEEP,
    TRANS_DONE,   /* remove it */
    TRANS_MISSED, /* left behind by the heroes */
};

/* TransObj.flags: on the screen or at most 32 pixels beside it */
#define TRANS_OBJ_NEAR_SCREEN 1

/* TransHeroData.flags */
#define CHAR_FLAG_HURT 1
#define CHAR_FLAG_NO_JUMP 4
#define CHAR_FLAG_JUMP_HELD 0x100 /* the jump key is down: a hero on the ground jumps */
#define CHAR_FLAG_FIXED 0x800     /* its sprite stays where it is on screen */

/* TransObj.state of the heroes */
enum HeroState
{
    HERO_STATE_GROUND = 2, /* on the floor: follows the slope, waits for a jump */
    HERO_STATE_AIR = 3,    /* jumping or falling until it reaches the floor */
    HERO_STATE_SLOPE = 4,  /* landed on a slope too steep to stand on: slides */
};

/* What the classes keep behind the common part of a TransObj. */
struct TransHeroData
{
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    u16 flags; /* CHAR_FLAG_* */
    u16 hurtTimer;
    u8 filler6[2];
    struct TransObj *child; /* moves with the hero while he is hurt */
    u16 unkC;
    u8 savedAnim; /* the sprite's record before he was hurt */
    u8 fillerF;
    s32 floorY;
};

struct TransMoverData
{
    s16 param;
    u16 timer; /* frames left in the current state */
    u16 phase; /* gCosineTable index of the up-and-down bob */
};

struct TransDropData
{
    s16 param;
    u16 timer;
    s32 groundY;           /* ground height under the object, refreshed every frame */
    struct Sprite *shadow; /* on the ground until it falls (first scene only) */
    struct Sprite *dust;   /* shown for 20 frames where it lands */
};

struct TransChaserData
{
    struct TransObj *child;
    struct Sprite *puff; /* shown where it vanishes */
    u16 param;
    u16 phase;           /* gSineTable index of the up-and-down bob */
    u8 lightTimer;       /* frames spent in the light */
    u8 shake;            /* 0 or 4: x jitter while in the light */
};

struct TransOverlayData
{
    struct Sprite *sprite; /* a second sprite: a sign's caption, the splash of a leaper */
    u16 value;             /* sign: heroes past it this frame; leaper: 1 once the splash was shown */
};

struct TransHopperData
{
    s16 param;
    u8 filler2[2];
    struct Vec2 home; /* the spot it hops on */
};

struct TransCloudData
{
    s16 drift; /* x speed against the camera */
    u8 filler2[2];
    u16 unk4;
    u8 filler6[2];
    u16 param;
};

union TransObjData
{
    s16 param;
    struct TransHeroData hero;
    struct TransMoverData mover;
    struct TransDropData drop;
    struct TransChaserData chaser;
    struct TransOverlayData overlay;
    struct TransHopperData hopper;
    struct TransCloudData cloud;
};

struct TransObj;

/* The class of a TransObj. The classes of both scenes derive from gClassE940. */
struct TransObjClass
{
    u32 unused0[2];
    OBJ_METHOD(void, destroy, struct TransObj *self, u32 flags); /* flags bit 0: free its memory too */
    /* one frame (msg 0), or a enum TransObjMsg; what a result other than 0 means depends on the kind */
    OBJ_METHOD(u32, update, struct TransObj *self, struct TileRing *ground, s16 gravity, struct Vec2 *scroll,
               u32 msg);
    OBJ_METHOD(void, placeSprite, struct TransObj *self, struct Vec2 *scroll);
    OBJ_METHOD(void, moveBySpeed, struct TransObj *self, s32 extraY);
    OBJ_METHOD(void, updateSpeed, struct TransObj *self);
    OBJ_METHOD(void, showSprite, struct TransObj *self);
    OBJ_METHOD(void, hideSprite, struct TransObj *self);
};

/* An object of the transition scenes (transition_scene.c, transition_states.c, scene_setup.c): a
 * sprite moving with speed and acceleration, stepped by its class. Positions are 24.8 fixed point,
 * speeds 8.8. */
struct TransObj
{
    struct Sprite *sprite;
    struct Vec2 pos;
    struct Vec2 prev;
    s16 speedX;
    u8 filler16[2];
    s16 speedY;
    u8 filler1A[2];
    u16 accelX; /* some classes keep an angle here */
    u8 filler1E[2];
    u16 accelY; /* on top of the scene's gravity */
    u8 filler22[2];
    u8 state;
    /* copied from the TransSpawn record */
    u8 kind; /* enum TransObjKind */
    u8 variant;
    u8 spriteBank;
    u8 width;
    u8 height;
    u8 spriteId;
    u8 anim;
    u8 depth;
    u8 priority;
    u8 flags; /* TRANS_OBJ_NEAR_SCREEN */
    u8 filler2F;
    const struct TransObjClass *klass;
    union TransObjData u;
};

/* first scene */
extern const struct TransObjClass gClassE4e0;
extern const struct TransObjClass gClassE520;
extern const struct TransObjClass gClassE560;
extern const struct TransObjClass gClassE5a0;
extern const struct TransObjClass gClassE5e0;
extern const struct TransObjClass gClassE620;
extern const struct TransObjClass gClassE660;
extern const struct TransObjClass gTransitionChildVtableE6a0;
extern const struct TransObjClass gTransitionChildVtableE6e0;
extern const struct TransObjClass gTransitionChildVtableE720;
extern const struct TransObjClass gTransitionChildVtableE760;
extern const struct TransObjClass gClassE7a0;
extern const struct TransObjClass gClassE7e0;
extern const struct TransObjClass gTransitionChildVtableE820;
extern const struct TransObjClass gTransitionChildVtableE860;
extern const struct TransObjClass gClassE8a0;
extern const struct TransObjClass gTransitionChildVtableE8e0;
extern const struct TransObjClass gClassE940;
/* second scene */
extern const struct TransObjClass gTransitionClassDf80;
extern const struct TransObjClass gTransitionClassDfc0;
extern const struct TransObjClass gTransitionClassE000;
extern const struct TransObjClass gTransitionClassE040;
extern const struct TransObjClass gTransitionClassE080;
extern const struct TransObjClass gTransitionClassE0c0;
extern const struct TransObjClass gClassE100;
extern const struct TransObjClass gClassE140;
extern const struct TransObjClass gClassE180;
extern const struct TransObjClass gClassE1c0;
extern const struct TransObjClass gClassE200;
extern const struct TransObjClass gClassE240;
extern const struct TransObjClass gClassE280;
extern const struct TransObjClass gClassE2c0;
extern const struct TransObjClass gClassE300;
extern const struct TransObjClass gClassE340;
extern const struct TransObjClass gClassE380;
extern const struct TransObjClass gClassE3c0;

enum IrisFlags
{
    IRIS_FLAG_ON = 1,
    IRIS_FLAG_GROWING = 4,   /* scale grows towards targetScale (obj_set_value_steps) */
    IRIS_FLAG_CHANGING = 8,  /* the scale changes: it grows, or else shrinks */
    IRIS_FLAG_NO_WOBBLE = 0x20,
};

/* The circle of light around hero A in the second transition scene: a window whose edges are set per
 * scanline (hblank_iris_window). 24.8 fixed point. */
struct IrisObj
{
    u16 *rows;          /* REG_WIN0H for each scanline */
    struct Vec2 scroll; /* minus the centre */
    struct Vec2 offset; /* the centre, from the hero */
    s16 wobbleX;        /* added to the offset each frame of the wobble */
    u8 filler16[2];
    u16 wobbleY;
    u8 filler1A[2];
    u16 wobblePhase; /* gCosineTable index, +12 a frame from 1 until it passes 0xFF; 0: no wobble */
    u8 filler1E[2];
    u16 unk20;
    u8 filler22[2];
    u16 unk24;
    u8 filler26[2];
    struct Sprite *sprite;
    u16 flags; /* enum IrisFlags */
    u8 filler2E[2];
    s32 radius; /* pixels */
    s32 scale;  /* 16.16: the part of the radius that counts as lit (obj_point_in_iris) */
    s32 targetScale;
    s32 scaleStep;
    s32 unk40;
};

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
    struct Surface *surfacesA;
    const void *mapB;     /* BG3 */
    struct Surface *surfacesB;
    struct TransSpawn *spawns;
    const void *mapBack;  /* BG0 */
    u16 width;            /* 256 px units */
    u8 coinGoal;          /* coins the heroes need before obj_cmd_follow lets them on */
    u8 waterLine;         /* scanline, 0: none (the heat haze in the second scene) */
    u16 walkSpeed;
    u8 filler1E[0x2];
};

struct TransStep;

/* The class of a TransStep. */
struct TransStepClass
{
    u32 unused0[2];
    OBJ_METHOD(void, destroy, struct TransStep *self, u32 flags); /* flags bit 0: free its memory too */
    /* One frame. scene is the struct TransScene or GameState; returns 0 when the scene is over. */
    OBJ_METHOD(s32, run, struct TransStep *self, void *scene);
    OBJ_METHOD(void, unused18, struct TransStep *self);
};

/* What a transition scene does now (its member step): set the level up, close the light in on the
 * heroes, play, end the level... A step replaces itself with the next one. */
struct TransStep
{
    s32 state;
    const struct TransStepClass *klass;
};

/* The start of a level: once the banner has dropped in, both heroes start running and the light
 * closes in on them. */
struct TransIrisStep
{
    struct TransStep base;
    s32 unk08;
    s32 timer;
    s32 radius;      /* 8.8 */
    s32 unk14;
    s32 stepX;       /* added to the light's offset each frame */
    s32 stepY;
    s32 shrink;      /* taken off the radius each frame */
    s32 bg2Priority; /* BG2CNT priority before */
};

/* The end of a level: the goal's two objects react, then the screen fades out. */
struct TransLevelEndStep
{
    struct TransStep base;
    struct TransObj *signA; /* the objects of the kinds 0xC and 0xD */
    struct TransObj *signB;
    s32 timer;
    s32 unk14;
    s32 fade;               /* 8.8 */
};

/* first scene */
extern const struct TransStepClass gClassE440;
extern const struct TransStepClass gClassE460;
extern const struct TransStepClass gClassE480;
extern const struct TransStepClass gClassE4a0;
extern const struct TransStepClass gClassE4c0;
extern const struct TransStepClass gReleaseVtableE920;
/* second scene */
extern const struct TransStepClass gTransitionClassDea0;
extern const struct TransStepClass gTransitionClassDec0;
extern const struct TransStepClass gTransitionClassDee0;
extern const struct TransStepClass gTransitionClassDf00;
extern const struct TransStepClass gTransitionClassDf20;
extern const struct TransStepClass gTransitionClassDf40;
extern const struct TransStepClass gTransitionClassDf60;
extern const struct TransStepClass gClassE400;

/* One step of an object that is thrown or falls; `gravity` is the scene's, accelY comes on top. */
static inline void trans_obj_fall(struct TransObj *obj, s16 gravity)
{
    s32 fall;

    obj->speedX += obj->accelX;
    fall = gravity + obj->accelY;
    obj->speedY += fall;
    obj->pos.x += obj->speedX;
    obj->pos.y += obj->speedY;
}

#endif // GUARD_STRUCT_TRANS_OBJ_H
