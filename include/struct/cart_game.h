#ifndef GUARD_STRUCT_CART_GAME_H
#define GUARD_STRUCT_CART_GAME_H

#include "global.h"
#include "struct/task.h"
#include "minigame/tile_ring.h"
#include "struct/vec.h"

class CartCounter;
class CartDrawTask;
class CartHero;
class CartLight;
class CartObj;
struct CartSpawn;
class CartStep;
class CartTitle;
class DialogWindow;
class SlideBanner;

enum CartGameFlags
{
    CART_FLAG_JUMP_KEYS = 1,  /* A and B make the heroes jump */
    CART_FLAG_BLEND = 2,      /* BG2, the darkness, is blended over the picture */
    CART_FLAG_BG0 = 4,        /* BG0 is a third layer; without it the backdrop has a color per line */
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
    /* The three background layers and the camera */
    TileRing marioGround; /* BG1 */
    TileRing luigiGround; /* BG3 */
    TileRing back;        /* BG0 */
    s32 bg1OffsetX;       /* added to the camera's scroll */
    s32 bg1OffsetY;
    s32 bg3OffsetX; /* BG0 scrolls at a quarter of it */
    s32 bg3OffsetY;

    /* The objects, the heroes and what is on the screen */
    CartObj *objects[CART_OBJS]; /* NULL where free; the heroes are the first two */
    CartHero *mario;
    CartHero *luigi;
    CartTitle *title;
    SlideBanner *clearBanner;
    DialogWindow *window;
    CartStep *step; /* the step running now */
    CartCounter *counter;
    CartLight *light;
    ScrollPos scroll;

    /* The flags and the water */
    u8 filler1CC0[4]; /* unknown */
    u16 flags;        /* enum CartGameFlags */
    u16 unused;
    s16 waterLine;                  /* scanline; 0: no water */
    u16 dimPalette[0x40];           /* the first 4 palette rows, recolored */
    u8 filler1D4A[0x1F12 - 0x1D4A]; /* unknown */

    /* How the heroes move and the level */
    s16 gravity; /* passed to every object's update */
    u16 unused2;
    u16 heroSpeed;     /* the level's walkSpeed */
    u16 heroSlowSpeed; /* the same less 100 */
    u16 startGravity;
    u16 jumpSpeed;    /* upward speed a jump starts with */
    u8 filler1F1E[2]; /* unknown */
    u8 level;         /* index into gCartLevels */
    u8 unused3;
    u8 unused4;

    /* The records and the sound */
    s16 levelRecord; /* the records read at setup (script vars 0x1CDF / 0x1CE0) */
    s16 diamondRecord;
    s16 cooldownSound;  /* sound id last started by CartGame::play_sound_once; 0 once its cooldown ends */
    s16 cooldownFrames; /* frames left on that sound's cooldown (CartGame::play_sound_once sets 0x5A) */
    s16 diamonds;       /* the counter's value at the end of the last level */
    CartDrawTask *drawTask;

    CartGame(u8 prio, const char *tag);
    ~CartGame();
    virtual void run();

    /* Loading the level */
    void load_level();
    void free_level();

    /* The objects */
    s32 find_free_slot();
    CartObj *create_obj(const CartSpawn *spawn);
    CartObj *spawn(const CartSpawn *spawn);
    CartObj *find_obj(s32 kind);
    CartObj *find_variant(s32 kind, s32 variant);
    s32 update_objects();

    /* The light and the camera */
    void light_mario();
    void move_light();
    void center_camera();

    /* Sound */
    void play_sound_once(s32 sound);
    void update_sound();

    /* The step it is in, and whether the heroes may move */
    void set_step(CartStep *step);
    void set_stopped(u32 stopped);
};

extern CartGame *gCartGame;

#endif /* GUARD_STRUCT_CART_GAME_H */
