#ifndef GUARD_STRUCT_TRANS_OBJ_H
#define GUARD_STRUCT_TRANS_OBJ_H

#include "global.h"
#include "struct/obj_method.h"
#include "struct/vec2.h"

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
    u8 flags; /* bit 0: near the screen */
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

#endif // GUARD_STRUCT_TRANS_OBJ_H
