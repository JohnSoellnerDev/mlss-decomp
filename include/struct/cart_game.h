#ifndef GUARD_STRUCT_CART_GAME_H
#define GUARD_STRUCT_CART_GAME_H

#include "global.h"
#include "struct/task.h"
#include "minigame/tile_ring.h"
#include "struct/vec.h"

struct CartCounter;
struct CartDrawTask;
struct CartLight;
struct CartTitle;
struct SlideBanner;
struct CartObj;
struct CartStep;

enum CartGameFlags
{
    CART_FLAG_JUMP_KEYS = 1,  /* A and B make the heroes jump */
    CART_FLAG_BLEND = 2,      /* BG2, the darkness, is blended over the picture */
    CART_FLAG_BG0 = 4,        /* BG0 is a third layer; without it the backdrop has a colour per line */
    CART_FLAG_LIGHT_KEYS = 8, /* the D-pad moves the light */
    CART_FLAG_STOPPED = 0x10, /* the heroes stand still and nothing hurts them */
    CART_FLAG_ENDLESS = 0x20, /* game modes above 5: all levels in a row */
};

/* What a frame of the level came to (CartGame::update_objects) */
enum CartResult
{
    CART_PLAYING,
    CART_NEXT_LEVEL, /* only in CART_LEVEL_ENDLESS */
    CART_CLEARED,
    CART_LOST,
};

#define CART_OBJS 256

/* The mine cart game. Positions and scrolls are 24.8 fixed point. */
class CartGame : public Task
{
public:
    struct TileRing marioGround; /* BG1 */
    struct TileRing luigiGround; /* BG3 */
    struct TileRing back;        /* BG0 */
    s32 bg1OffsetX;              /* added to the camera's scroll */
    s32 bg1OffsetY;
    s32 bg3OffsetX; /* BG0 scrolls at a quarter of it */
    s32 bg3OffsetY;

    struct CartObj *objects[CART_OBJS]; /* NULL where free; the heroes are the first two */
    struct CartHero *mario;
    struct CartHero *luigi;
    struct CartTitle *title;
    struct SlideBanner *clearBanner;
    struct DialogWindow *window;
    struct CartStep *step; /* the step running now */
    struct CartCounter *counter;
    struct CartLight *light;
    union ScrollPos scroll;

    u8 filler1CC0[4];
    u16 flags; /* enum CartGameFlags */
    u16 unused;
    s16 waterLine;        /* scanline; 0: no water */
    u16 dimPalette[0x40]; /* the first 4 palette rows, recoloured */
    u8 filler1D4A[0x1F12 - 0x1D4A];

    s16 gravity; /* passed to every object's update */
    u16 unused2;
    u16 heroSpeed;     /* the level's walkSpeed */
    u16 heroSlowSpeed; /* the same less 100 */
    u16 startGravity;
    u16 jumpSpeed; /* upward speed a jump starts with */
    u8 filler1F1E[2];
    u8 level; /* index into gCartLevels */
    u8 unused3;
    u8 unused4;
    u8 filler1F23;
    s16 levelRecord; /* the records read at setup (script vars 0x1CDF / 0x1CE0) */
    s16 diamondRecord;

    s16 cooldownSound;  /* sound id last started by CartGame::play_sound_once; 0 once its cooldown ends */
    s16 cooldownFrames; /* frames left on that sound's cooldown (CartGame::play_sound_once sets 0x5A) */
    s16 diamonds;       /* the counter's value at the end of the last level */
    u8 filler1F2E[2];
    struct CartDrawTask *drawTask;

    CartGame(u8 prio, const char *tag);
    ~CartGame();
    virtual void run();
    void load_level();
    void free_level();
    s32 update_objects();
    void light_mario();
    void move_light();
    void center_camera();
    s32 find_free_slot();
    struct CartObj *spawn(const struct CartSpawn *spawn);
    struct CartObj *find_obj(s32 kind);
    struct CartObj *find_variant(s32 kind, s32 variant);
    void set_step(struct CartStep *step);
    void play_sound_once(s32 sound);
    void update_sound();
    struct CartObj *create_obj(const struct CartSpawn *spawn);
    void set_stopped(u32 stopped);
};

extern struct CartGame *gCartGame;

#endif /* GUARD_STRUCT_CART_GAME_H */
