#ifndef GUARD_MINIGAME_OLD_CART_OBJECTS_H
#define GUARD_MINIGAME_OLD_CART_OBJECTS_H

#include "global.h"
#include "minigame/cart_obj.h"
#include "struct/cart_obj.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"

struct TileRing;
struct Vec2;

class OldCartHero : public CartObj
{
public:
    s16 param;
    u16 heroFlags; /* HERO_FLAG_* */
    s16 hurtTimer;
    u8 filler6[2];
    struct CartObj *child; /* moves with the hero while he is hurt */
    u16 unused;
    u8 savedAnim; /* the sprite's record before he was hurt */
    u8 fillerF;
    s32 floorY;
    OldCartHero(const struct CartSpawn *spawn, u16 flags);
    virtual ~OldCartHero();
    virtual u32 update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg);
    void clamp_y(s32 limit);
    u32 move(struct TileRing *ground, s16 gravity, struct Vec2 *scroll);
    void move_by_speed(struct TileRing *unused, s32 extraY);
    void keep_above_ground(struct TileRing *ground);
    void put_on_ground(struct TileRing *ground);
    void start_run();
    void reset();
};

class OldCartBoo : public CartObj
{
public:
    struct CartObj *child;
    struct Sprite *puff; /* shown where it vanishes */
    u16 param;
    u16 phase;     /* gSineTable index of the up-and-down bob */
    u8 lightTimer; /* frames spent in the light */
    s8 shake;      /* 0 or 4: x jitter while in the light */
    OldCartBoo(const struct CartSpawn *spawn, u16 param);
    virtual ~OldCartBoo();
    virtual u32 update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg);
};

class OldCartEmptyObj : public CartObj
{
public:
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    OldCartEmptyObj(const struct CartSpawn *spawn, u16 param);
    virtual ~OldCartEmptyObj();
    virtual u32 update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg);
};

class OldCartPole : public CartObj
{
public:
    s16 drift; /* x speed against the camera */
    u8 filler2[2];
    u16 unused;
    u8 filler6[2];
    u16 param;
    OldCartPole(const struct CartSpawn *spawn, u16 kind);
    virtual ~OldCartPole();
    virtual u32 update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg);
    void create_sprite();
};

class OldCartMarioDropper : public CartObj
{
public:
    s16 param;
    s16 timer;
    s32 groundY;           /* ground height under the object, refreshed every frame */
    struct Sprite *shadow; /* on the ground until it falls (older version only) */
    struct Sprite *dust;   /* shown for 20 frames where it lands */
    OldCartMarioDropper(const struct CartSpawn *spawn, u16 kind);
    virtual ~OldCartMarioDropper();
    virtual u32 update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg);
    virtual void place_sprite(struct Vec2 *scroll);
};

class OldCartLuigiDropper : public CartObj
{
public:
    s16 param;
    s16 timer;
    s32 groundY;           /* ground height under the object, refreshed every frame */
    struct Sprite *shadow; /* on the ground until it falls (older version only) */
    struct Sprite *dust;   /* shown for 20 frames where it lands */
    OldCartLuigiDropper(const struct CartSpawn *spawn, u16 kind);
    virtual ~OldCartLuigiDropper();
    virtual u32 update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg);
    virtual void place_sprite(struct Vec2 *scroll);
    void create_sprite();
};

class OldCartGroundBat : public CartObj
{
public:
    s16 param;
    s16 timer; /* frames left in the current state */
    u16 phase; /* gCosineTable index of the up-and-down bob */
    OldCartGroundBat(const struct CartSpawn *spawn, u16 kind);
    virtual ~OldCartGroundBat();
    virtual u32 update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg);
    void walk_to_mario();
    void knock_away(s32 gravity);
};

class OldCartHomingBat : public CartObj
{
public:
    s16 param;
    s16 timer; /* frames left in the current state */
    u16 phase; /* gCosineTable index of the up-and-down bob */
    OldCartHomingBat(const struct CartSpawn *spawn, u16 param);
    virtual ~OldCartHomingBat();
    virtual u32 update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg);
};

class OldCartDiamond : public CartObj
{
public:
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    OldCartDiamond(const struct CartSpawn *spawn, u16 kind);
    virtual ~OldCartDiamond();
    virtual u32 update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg);
    virtual void place_sprite(struct Vec2 *scroll);
};

class OldCartLateDiamond : public CartObj
{
public:
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    OldCartLateDiamond(const struct CartSpawn *spawn, u16 param);
    virtual ~OldCartLateDiamond();
    virtual u32 update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg);
    virtual void place_sprite(struct Vec2 *scroll);
};

class OldCartDiamondGoal : public CartObj
{
public:
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    OldCartDiamondGoal(const struct CartSpawn *spawn, u16 param);
    virtual ~OldCartDiamondGoal();
    virtual u32 update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg);
};

class OldCartMarioSign : public CartObj
{
public:
    struct Sprite *caption; /* a second sprite: the caption */
    u16 value;              /* heroes past it this frame */
    OldCartMarioSign(const struct CartSpawn *spawn, u16 param);
    virtual ~OldCartMarioSign();
    virtual u32 update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg);
    virtual void place_sprite(struct Vec2 *scroll);
};

class OldCartLuigiSign : public CartObj
{
public:
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    OldCartLuigiSign(const struct CartSpawn *spawn, u16 param);
    virtual ~OldCartLuigiSign();
    virtual u32 update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg);
};

class OldCartCheep : public CartObj
{
public:
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    OldCartCheep(const struct CartSpawn *spawn, u16 kind);
    virtual ~OldCartCheep();
    virtual u32 update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg);
};

class OldCartLamp : public CartObj
{
public:
    s16 param;
    u32 unused4;
    OldCartLamp(const struct CartSpawn *spawn, u16 param);
    virtual ~OldCartLamp();
    virtual u32 update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg);
    virtual void place_sprite(struct Vec2 *scroll);
};

class OldCartBattery : public CartObj
{
public:
    s16 param;
    u8 filler2[2];
    struct Vec2 home; /* the spot it hops on */
    OldCartBattery(const struct CartSpawn *spawn, u16 param);
    virtual ~OldCartBattery();
    virtual u32 update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg);
};

class OldCartFlame : public CartObj
{
public:
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    OldCartFlame(const struct CartSpawn *spawn, u16 param);
    virtual ~OldCartFlame();
    virtual u32 update(struct TileRing *ground, s16 gravity, struct Vec2 *scroll, u8 msg);
};

#endif /* GUARD_MINIGAME_OLD_CART_OBJECTS_H */
