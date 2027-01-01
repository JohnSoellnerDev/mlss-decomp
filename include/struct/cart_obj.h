#ifndef GUARD_STRUCT_CART_OBJ_H
#define GUARD_STRUCT_CART_OBJ_H

#include "global.h"
#include "struct/vec.h"

#define CART_LINES 228 /* the lines of the VBlank too */

/* What the HBlank interrupts and the DMA read for every line of the screen (gCartLines) */
struct CartLines
{
    s16 surfaceY;               /* the surface's world y in pixels; below it BG2 is wavy (waveScroll) */
    s16 barLines;               /* lines blacked out at the top and at the bottom */
    u16 win0h[CART_LINES];      /* REG_WIN0H */
    u16 color[CART_LINES];      /* backdrop colour */
    s16 waveScroll[CART_LINES]; /* BG2's horizontal scroll */
    u16 wavePhase;
};

struct CartSpawn;
struct Sprite;
struct Surface;
class TileRing;

/* What a CartObj is: the kind of its CartSpawn. */
enum CartObjKind
{
    CART_OBJ_MARIO = 0,
    CART_OBJ_LUIGI = 1,
    CART_OBJ_BOO = 2, /* floats towards Mario, vanishes in the light */
    CART_OBJ_POLE = 4,
    CART_OBJ_MARIO_DROPPER = 5, /* falls when its hero comes near */
    CART_OBJ_LUIGI_DROPPER = 6,

    CART_OBJ_GROUND_BAT = 7, /* bobs in place, then goes for Mario */
    CART_OBJ_DIAMOND = 8,
    CART_OBJ_HOMING_BAT = 9, /* bobs in place, then flies at Mario */
    CART_OBJ_DIAMOND_GOAL = 11,
    CART_OBJ_MARIO_SIGN = 12, /* the end of the level */

    CART_OBJ_LUIGI_SIGN = 13,
    CART_OBJ_CHEEP = 14, /* leaps out of the water */
    CART_OBJ_LAMP = 15,
    CART_OBJ_LATE_DIAMOND = 16, /* its sprite only exists near the screen; in no level */
    CART_OBJ_BATTERY = 17,      /* makes the light full size again */
    CART_OBJ_FLAME = 18,
    CART_OBJ_GUIDE = 19, /* the tutorial's texts appear at it */
};

/* The sprites of the cart game */
#define SPRITE_CART_BANNERS 0x5005
#define SPRITE_CART_OBJS    0x5008
#define SPRITE_CART_WATER   0x500A
#define SPRITE_CART_DIGITS  0x500C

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
    CART_MSG_CREATED = 1, /* heroes only */
    CART_MSG_ENTER = 3,   /* it came near the screen */
    CART_MSG_LEAVE = 4,
    CART_MSG_HURT = 5,          /* heroes only */
    CART_MSG_JUMP_TO_MARIO = 6, /* jump so it comes down where Mario will be in 90 frames */
    CART_MSG_LIT = 7,           /* it is in the light */

    CART_MSG_LEVEL_END = 0xC,
    CART_MSG_PAST_SIGN = 0xD,  /* heroes only */
    CART_MSG_JUMP_AWAY = 0x12, /* jump and fall out of the screen */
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

/* CartHero.flags */
#define HERO_FLAG_HURT      1
#define HERO_FLAG_NO_JUMP   4
#define HERO_FLAG_JUMP_HELD 0x100 /* the jump key is down: a hero on the ground jumps */
#define HERO_FLAG_FIXED     0x800 /* its sprite stays where it is on screen */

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

/* An object of the mine cart game: a sprite that moves with speed and acceleration, updated by its class.
 * Positions are 24.8 fixed point, speeds 8.8. */
class CartObj
{
public:
    /* Its sprite and where it is */
    Sprite *sprite;

    Vec2 pos;
    Vec2 prev;

    /* Each with its bytes: [0] the fraction, [1] the whole pixels. */
    union
    {
        s16 speedX;
        s8 speedXBytes[2];
    };

    union
    {
        s16 speedY;
        s8 speedYBytes[2];
    };

    union
    {
        s16 accelX; /* some classes keep an angle here */
        s8 accelXBytes[2];
    };

    union
    {
        u16 accelY; /* on top of the game's gravity */
        s8 accelYBytes[2];
    };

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

    CartObj(const CartSpawn *spawn);
    CartObj();
    virtual ~CartObj();
    virtual u32 update(TileRing *ground, s16 gravity, Vec2 *scroll, u8 msg) = 0;
    virtual void place_sprite(Vec2 *cam);
    virtual void move_by_speed(s32 extraY);
    virtual void update_speed();
    virtual void show_sprite();
    virtual void hide_sprite();

    /* Its sprite and position */
    void create_sprite(u32 unused);
    void free_sprite();
    Sprite *get_sprite();
    void set_anim(s16 kind);
    void set_pos(Vec2 *pos);

    /* Its flags */
    u32 is_near()
    {
        return flags & CART_OBJ_NEAR_SCREEN;
    }

    void set_near()
    {
        flags |= CART_OBJ_NEAR_SCREEN;
    }

    void clear_near()
    {
        flags &= ~CART_OBJ_NEAR_SCREEN;
    }

    u8 test_flag_2()
    {
        return flags & 2;
    }

    void set_flag_2()
    {
        flags |= 2;
    }

    /* Nothing uses the second flag. */
    void clear_flag_2()
    {
        flags &= 0xFD;
    }
};

#define CART_LIGHT_FULL_SCALE 0x10000

enum CartLightFlags
{
    CART_LIGHT_ON = 1,
    CART_LIGHT_GROWING = 4,  /* scale grows towards targetScale (CartLight::grow_to) */
    CART_LIGHT_CHANGING = 8, /* the scale changes: it grows, or else shrinks */
    CART_LIGHT_NO_WOBBLE = 0x20,
};

/* Mario's light: a circle around him whose edges the HBlank interrupt sets for every line. 24.8 fixed
 * point. */
class CartLight
{
public:
    /* The rows the interrupt reads, and where the light is */
    u16 *rows;   /* REG_WIN0H for each scanline */
    Vec2 scroll; /* minus the centre */
    Vec2 offset; /* the centre, from the hero */

    /* The wobble */
    s16 wobbleX; /* added to the offset each frame of the wobble */
    u8 filler16[2];
    s16 wobbleY;
    u8 filler1A[2];
    s16 wobblePhase; /* gCosineTable index, +12 a frame from 1 until it passes 0xFF; 0: no wobble */
    u8 filler1E[2];
    s16 lastWobbleY;
    u8 filler22[2];
    s16 unused;
    u8 filler26[2];

    /* Whether it is on */
    Sprite *sprite;
    s16 flags; /* enum CartLightFlags */
    u8 filler2E[2];

    /* Its size */
    s32 radius; /* pixels */
    s32 scale;  /* 16.16: the part of the radius that counts as lit (CartLight::hits) */
    s32 targetScale;
    s32 scaleStep;
    s32 unused2;

    CartLight();
    ~CartLight();

    /* Where the light is */
    void move_by_keys();
    void follow_mario(Vec2 *mario);
    Vec2 *get_offset();
    void set(Vec2 *centre, Vec2 *mario, s32 radius);
    u32 hits(Vec2 *point, Vec2 *mario);

    /* Its rows and its size */
    void build_rows(Vec2 *mario);
    void build_rows_at_origin();
    void grow_to(s32 scale);
    s32 get_scale();
    void set_radius(s32 radius);

    /* Turning it on and off, and wobbling */
    void turn_on();
    void turn_off();
    void start_wobble(s32 speedY);
    void allow_change(s32 on);
    void update(u32 unused);
};

/* An object of a level; CartObj() copies it into the CartObj. */
struct CartSpawn
{
    s16 x; /* pixels; x and y are both 0 at the end of the list */
    s16 y;

    u8 width; /* the collision box */
    u8 height;
    u8 variant; /* read by the object's class */
    u8 spriteBank;
    u8 spriteId; /* CART_SPRITE_NONE: it has none */

    u8 anim;
    u8 depth;    /* the sprite's draw order */
    u8 priority; /* 0-3, the BG priority of all the sprite's parts */
    u8 kind;     /* picks the class (CartGame::create_obj, OldCartGame::create_obj) */
    u8 fillerD[3];
};

/* A level of the mine cart game (gCartLevels) */
struct CartLevel
{
    const void *marioMap; /* packed map of BG1, and its surface table (not used) */
    Surface *marioSurfaces;
    const void *luigiMap; /* BG3 */
    Surface *luigiSurfaces;
    CartSpawn *spawns;

    const void *mapBack; /* BG0 */
    u16 width;           /* 256 px units */
    u8 diamondGoal;      /* diamonds needed at the end of the level */
    u8 waterLine;        /* scanline, 0: none */
    u16 walkSpeed;
    u8 filler1E[0x2];
};

class CartStep;

extern CartLines *gCartLines;

#endif /* GUARD_STRUCT_CART_OBJ_H */
