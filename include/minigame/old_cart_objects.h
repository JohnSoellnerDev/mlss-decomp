#ifndef GUARD_MINIGAME_OLD_CART_OBJECTS_H
#define GUARD_MINIGAME_OLD_CART_OBJECTS_H

#include "global.h"
#include "minigame/cart_obj.h"
#include "struct/cart_obj.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"

class TileRing;
struct Vec2;

class OldCartHero : public CartObj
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
    OldCartHero(const CartSpawn *spawn, u16 flags);
    virtual ~OldCartHero();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);

    /* Walking over the ground */
    void clamp_y(s32 limit);
    u32 move(TileRing *ground, s16 gravity, Vec2 *scroll);
    void move_by_speed(TileRing *unused, s32 extraY);
    void keep_above_ground(TileRing *ground);
    void put_on_ground(TileRing *ground);

    /* Running and starting over */
    void start_run();
    void reset();
};

class OldCartBoo : public CartObj
{
public:
    CartObj *child;
    Sprite *puff; /* shown where it vanishes */
    u16 param;
    u16 phase;     /* gSineTable index of the up-and-down bob */
    u8 lightTimer; /* frames spent in the light */
    s8 shake;      /* 0 or 4: x jitter while in the light */
    OldCartBoo(const CartSpawn *spawn, u16 param);
    virtual ~OldCartBoo();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
};

class OldCartEmptyObj : public CartObj
{
public:
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    OldCartEmptyObj(const CartSpawn *spawn, u16 param);
    virtual ~OldCartEmptyObj();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
};

class OldCartPole : public CartObj
{
public:
    s16 drift; /* x speed against the camera */
    u8 filler2[2];
    u16 unused;
    u8 filler6[2];
    u16 param;
    OldCartPole(const CartSpawn *spawn, u16 kind);
    virtual ~OldCartPole();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
    void create_sprite();
};

class OldCartMarioDropper : public CartObj
{
public:
    s16 param;
    s16 timer;
    s32 groundY;    /* ground height under the object, refreshed every frame */
    Sprite *shadow; /* on the ground until it falls (older version only) */
    Sprite *dust;   /* shown for 20 frames where it lands */
    OldCartMarioDropper(const CartSpawn *spawn, u16 kind);
    virtual ~OldCartMarioDropper();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
    virtual void place_sprite(Vec2 *scroll);
};

class OldCartLuigiDropper : public CartObj
{
public:
    s16 param;
    s16 timer;
    s32 groundY;    /* ground height under the object, refreshed every frame */
    Sprite *shadow; /* on the ground until it falls (older version only) */
    Sprite *dust;   /* shown for 20 frames where it lands */
    OldCartLuigiDropper(const CartSpawn *spawn, u16 kind);
    virtual ~OldCartLuigiDropper();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
    virtual void place_sprite(Vec2 *scroll);
    void create_sprite();
};

class OldCartGroundBat : public CartObj
{
public:
    s16 param;
    s16 timer; /* frames left in the current state */
    u16 phase; /* gCosineTable index of the up-and-down bob */
    OldCartGroundBat(const CartSpawn *spawn, u16 kind);
    virtual ~OldCartGroundBat();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
    void walk_to_mario();
    void knock_away(s32 gravity);
};

class OldCartHomingBat : public CartObj
{
public:
    s16 param;
    s16 timer; /* frames left in the current state */
    u16 phase; /* gCosineTable index of the up-and-down bob */
    OldCartHomingBat(const CartSpawn *spawn, u16 param);
    virtual ~OldCartHomingBat();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
};

class OldCartDiamond : public CartObj
{
public:
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    OldCartDiamond(const CartSpawn *spawn, u16 kind);
    virtual ~OldCartDiamond();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
    virtual void place_sprite(Vec2 *scroll);
};

class OldCartLateDiamond : public CartObj
{
public:
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    OldCartLateDiamond(const CartSpawn *spawn, u16 param);
    virtual ~OldCartLateDiamond();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
    virtual void place_sprite(Vec2 *scroll);
};

class OldCartDiamondGoal : public CartObj
{
public:
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    OldCartDiamondGoal(const CartSpawn *spawn, u16 param);
    virtual ~OldCartDiamondGoal();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
};

class OldCartMarioSign : public CartObj
{
public:
    Sprite *caption; /* a second sprite: the caption */
    u16 value;       /* heroes past it this frame */
    OldCartMarioSign(const CartSpawn *spawn, u16 param);
    virtual ~OldCartMarioSign();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
    virtual void place_sprite(Vec2 *scroll);
};

class OldCartLuigiSign : public CartObj
{
public:
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    OldCartLuigiSign(const CartSpawn *spawn, u16 param);
    virtual ~OldCartLuigiSign();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
};

class OldCartCheep : public CartObj
{
public:
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    OldCartCheep(const CartSpawn *spawn, u16 kind);
    virtual ~OldCartCheep();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
};

class OldCartLamp : public CartObj
{
public:
    s16 param;
    u32 unused4;
    OldCartLamp(const CartSpawn *spawn, u16 param);
    virtual ~OldCartLamp();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
    virtual void place_sprite(Vec2 *scroll);
};

class OldCartBattery : public CartObj
{
public:
    s16 param;
    u8 filler2[2];
    Vec2 home; /* the spot it hops on */
    OldCartBattery(const CartSpawn *spawn, u16 param);
    virtual ~OldCartBattery();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
};

class OldCartFlame : public CartObj
{
public:
    s16 param; /* the constructor's last argument, always 0 (so in the others) */
    OldCartFlame(const CartSpawn *spawn, u16 param);
    virtual ~OldCartFlame();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg);
};

#endif /* GUARD_MINIGAME_OLD_CART_OBJECTS_H */
