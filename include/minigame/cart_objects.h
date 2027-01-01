#ifndef GUARD_MINIGAME_CART_OBJECTS_H
#define GUARD_MINIGAME_CART_OBJECTS_H

#include "global.h"
#include "struct/cart_obj.h"

struct CartSpawn;
class TileRing;
struct Vec2;

enum SignState
{
    SIGN_IDLE = 0,
    SIGN_WATCH_BROS = 1,
    SIGN_WAIT_BROS = 2, /* both are past it, but still move */
    SIGN_LEVEL_END = 3,
};

#define SIGN_ANIM_ENDLESS      0x3B
#define SIGN_ANIM_DONE         0x2F
#define SIGN_ANIM_ENDLESS_DONE 0x3C

#define BOO_ANIM_CHASE 2
#define BOO_ANIM_LIT   7

enum BooState
{
    BOO_GONE = 0,
    BOO_CHASE = 2,
    BOO_FALL = 4,
    BOO_POOF = 5,
    BOO_IN_LIGHT = 6,
};

enum CheepState
{
    CHEEP_IDLE = 0,
    CHEEP_SWAY = 1,
    CHEEP_LEAP = 2,
};

#define CHEEP_ANIM_LEAP 0x35

enum BatteryState
{
    BATTERY_IDLE = 0,
    BATTERY_HOP = 1,
    BATTERY_LEFT = 2,
};

#define BATTERY_JUMP_SPEED -500

enum GuideState
{
    GUIDE_STAND = 0,
    GUIDE_WALK = 1,
    GUIDE_JUMP_START = 2,
    GUIDE_JUMP_AIR = 3,
    GUIDE_JUMP_LAND = 4,
    GUIDE_WALK_PAST = 10 /* walking on after the jump, won't jump again */
};

class CartHero : public CartObj
{
public:
    s16 param;
    u16 heroFlags; /* HERO_FLAG_* */
    s16 hurtTimer;
    u8 filler6[2];
    CartObj *child; /* moves with the hero while he is hurt */
    u16 unused;
    u8 savedAnim; /* the sprite's record before he was hurt */
    u8 fillerF;
    s32 floorY;
    CartHero(const CartSpawn *spawn, u16 flags);
    virtual ~CartHero();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
    virtual void place_sprite(Vec2 *scroll);

    /* Walking over the ground */
    void clamp_y(s32 limit);
    u32 move(TileRing *ground, s16 gravity, Vec2 *scroll);
    void move_by_speed(TileRing *unused, s32 extraY);
    void keep_above_ground(TileRing *ground);
    void put_on_ground(TileRing *ground);
    bool in_air();

    /* Running, stopping and starting over */
    void start_run();
    void stop();
    void reset();

    /* The camera and the end of the level */
    void follow_camera(u32 enable);
    void show_won();
    void show_lost();
};

class CartBoo : public CartObj
{
public:
    CartObj *child;
    Sprite *puff; /* shown where it vanishes */
    u16 param;
    u16 phase;     /* gSineTable index of the up-and-down bob */
    u8 lightTimer; /* frames spent in the light */
    s8 shake;      /* 0 or 4: x jitter while in the light */
    CartBoo(const CartSpawn *spawn, u16 kind);
    virtual ~CartBoo();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
};

class CartEmptyObj : public CartObj
{
public:
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    CartEmptyObj(const CartSpawn *spawn, u16 param);
    virtual ~CartEmptyObj();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
};

class CartPole : public CartObj
{
public:
    s16 drift; /* x speed against the camera */
    u8 filler2[2];
    u16 unused;
    u8 filler6[2];
    u16 param;
    CartPole(const CartSpawn *spawn, u16 param);
    virtual ~CartPole();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
    void create_sprite();
};

class CartMarioDropper : public CartObj
{
public:
    s16 param;
    s16 timer;
    s32 groundY;    /* ground height under the object, refreshed every frame */
    Sprite *shadow; /* on the ground until it falls (older version only) */
    Sprite *dust;   /* shown for 20 frames where it lands */
    CartMarioDropper(const CartSpawn *spawn, u16 param);
    virtual ~CartMarioDropper();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
    virtual void place_sprite(Vec2 *scroll);
    void set_pos(Vec2 *pos);
};

class CartLuigiDropper : public CartObj
{
public:
    s16 param;
    s16 timer;
    s32 groundY;    /* ground height under the object, refreshed every frame */
    Sprite *shadow; /* on the ground until it falls (older version only) */
    Sprite *dust;   /* shown for 20 frames where it lands */
    CartLuigiDropper(const CartSpawn *spawn, u16 param);
    virtual ~CartLuigiDropper();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
    virtual void place_sprite(Vec2 *scroll);
    void create_sprite();
    void set_pos(Vec2 *pos);
};

class CartGroundBat : public CartObj
{
public:
    s16 param;
    s16 timer; /* frames left in the current state */
    u16 phase; /* gCosineTable index of the up-and-down bob */
    CartGroundBat(const CartSpawn *spawn, u16 param);
    virtual ~CartGroundBat();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
    void stun();
    void dive(s32 speed);
};

class CartHomingBat : public CartObj
{
public:
    s16 param;
    s16 timer; /* frames left in the current state */
    u16 phase; /* gCosineTable index of the up-and-down bob */
    CartHomingBat(const CartSpawn *spawn, u16 param);
    virtual ~CartHomingBat();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
    void stun();
};

class CartDiamond : public CartObj
{
public:
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    CartDiamond(const CartSpawn *spawn, u16 param);
    virtual ~CartDiamond();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
    virtual void place_sprite(Vec2 *scroll);
};

class CartLateDiamond : public CartObj
{
public:
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    CartLateDiamond(const CartSpawn *spawn, u16 param);
    virtual ~CartLateDiamond();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
    virtual void place_sprite(Vec2 *scroll);
};

class CartDiamondGoal : public CartObj
{
public:
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    CartDiamondGoal(const CartSpawn *spawn, u16 param);
    virtual ~CartDiamondGoal();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
};

class CartMarioSign : public CartObj
{
public:
    Sprite *caption; /* a second sprite: the caption */
    u16 value;       /* heroes past it this frame */
    CartMarioSign(const CartSpawn *spawn, u16 kind);
    virtual ~CartMarioSign();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
    virtual void place_sprite(Vec2 *scroll);
};

class CartLuigiSign : public CartObj
{
public:
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    CartLuigiSign(const CartSpawn *spawn, u16 param);
    virtual ~CartLuigiSign();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
};

class CartCheep : public CartObj
{
public:
    Sprite *splash;
    u16 splashed; /* 1 once the splash was shown */
    u32 unused8;
    CartCheep(const CartSpawn *spawn, u16 kind);
    virtual ~CartCheep();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
    virtual void place_sprite(Vec2 *scroll);
};

class CartLamp : public CartObj
{
public:
    s16 param;
    u32 unused4;
    CartLamp(const CartSpawn *spawn, u16 param);
    virtual ~CartLamp();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
    virtual void place_sprite(Vec2 *scroll);
};

class CartBattery : public CartObj
{
public:
    s16 param;
    u8 filler2[2];
    Vec2 home; /* the spot it hops on */
    CartBattery(const CartSpawn *spawn, u16 param);
    virtual ~CartBattery();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
};

class CartFlame : public CartObj
{
public:
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    CartFlame(const CartSpawn *spawn, u16 param);
    virtual ~CartFlame();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
};

class CartGuide : public CartObj
{
public:
    s16 param;
    s16 timer; /* frames left in the current state */
    s16 phase; /* gCosineTable index of the up-and-down bob */
    CartGuide(const CartSpawn *spawn, u16 param);
    virtual ~CartGuide();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
    void animate();
    void follow_mario();
    void jump();
    bool stands();
};

#endif /* GUARD_MINIGAME_CART_OBJECTS_H */
