#ifndef GUARD_MINIGAME_OLD_CART_GAME_H
#define GUARD_MINIGAME_OLD_CART_GAME_H

#include "global.h"
#include "minigame/old_cart_steps.h"
#include "struct/cart_obj.h"
#include "struct/dialog_window.h"
#include "struct/sprite.h"
#include "struct/task.h"
#include "minigame/tile_ring.h"
#include "struct/vec.h"

struct OldCartDrawTask;

/* The counter of the diamonds at the top right */
class OldCartCounter
{
public:
    struct Sprite *digits[3]; /* hundreds, tens and ones */
    struct Sprite *marker;    /* the diamond that swings beside it, at SPRITE_OFFSCREEN when unused */
    s32 markerX;              /* 8.8, the middle of its swing */
    s32 markerY;
    s16 value;
    u8 effect;      /* enum OldCartCounterEffect */
    u8 effectTimer; /* frames left of it */
    u8 shake;       /* SCORE_EFFECT_SHAKE: 0 or 4, the digits move by it - 2 each frame */
    u8 swingPhase;  /* SCORE_EFFECT_SWING: gCosineTable index */

    OldCartCounter();
    ~OldCartCounter();
    void update();
    void set(s16 value);
    s16 get();
    void add(s16 delta);
    void stop_effect();
};

/* The banner at the end of a level: two words of nine letters that turn into view one after the other */
class OldCartEndBanner
{
public:
    u16 timer; /* frames left, from 1000 */
    u8 filler02[2];
    struct Sprite *parts[9]; /* left to right */
    s16 shown[9];            /* it has turned */
    s16 delay[9];            /* frames before it starts to turn */
    s16 phase[9];            /* of its turn: gCosineTable index, +4 a frame */

    OldCartEndBanner();
    ~OldCartEndBanner();
    s32 update();
    void show();
};

struct OldCartLine
{
    u16 scrollX; /* BG2HOFS */
    u16 scrollY; /* BG2VOFS */
    u16 blend;   /* BLDALPHA: EVA | EVB << 8 */
    u16 unused;
};

/* The circle of light around Mario. BG2 is a picture of it, which the HBlank interrupt scrolls and blends
 * line by line. Positions are 24.8. */
class OldCartLight
{
public:
    struct OldCartLine lines[0xA0];
    struct Vec2 scroll; /* minus the centre */
    struct Vec2 offset; /* the centre, seen from Mario; the D-pad moves it */

    s16 wobbleX; /* added to the offset each frame of the wobble */
    u8 filler512[2];
    s16 wobbleY;
    u8 filler516[2];
    s16 wobblePhase; /* gCosineTable index, +12 a frame from 1 until it passes 0xFF; 0: no wobble */
    u8 filler51A[2];
    s16 lastWobbleY; /* copy of wobbleY */
    u8 filler51E[2];
    u16 unused;
    u8 filler522[2];
    struct Sprite *sprite;

    s16 flags; /* OLD_CART_LIGHT_* */
    u8 filler52E[2];

    s32 radius; /* pixels */
    s32 scale;  /* 16.16 */
    s32 targetScale;
    s32 scaleStep;
    s32 unused2;

    OldCartLight();
    ~OldCartLight();
    void move_by_keys();
    void update(u8 enable);
    void follow_mario(struct Vec2 *target);
    void build_rows(struct Vec2 *pos);
    void set(struct Vec2 *target, struct Vec2 *anchor, s32 zoom);
    s32 hits(struct Vec2 *target, struct Vec2 *origin);
    void start_wobble(s32 step);
    void turn_on();
    void turn_off();
    void build_rows_at_origin();
    void grow_to(s32 scale);
    void set_radius(s32 radius);
};

/* The title at the start of a level: five letters that slide in from the left, wait and leave on the right */
class OldCartTitle
{
public:
    s16 timer; /* frames it has waited on screen */
    u8 filler02[2];
    struct Sprite *parts[5]; /* left to right */
    u16 delay[5];
    s16 shown[5];
    s16 phase[5];

    s16 state; /* enum OldCartTitleState */
    s32 x;     /* of the leftmost part, 8.8 */
    s32 y;
    s32 speed; /* 8.8 px a frame */
    s32 speedY;
    s32 accel;

    OldCartTitle();
    ~OldCartTitle();
    s32 update();
    void show();
};

/* The game. In a level with water the interrupts use darker colours below the water line and shift BG1 there
 * by the waves. Positions and scrolls are 24.8. */
class OldCartGame : public Task
{
public:
    struct TileRing marioGround; /* BG1 */
    struct TileRing luigiGround; /* BG3 */
    struct TileRing back;        /* BG0 */
    s32 bg1OffsetX;              /* added to the camera's scroll */
    s32 bg1OffsetY;
    s32 bg3OffsetX; /* BG0 scrolls at a quarter of it */
    s32 bg3OffsetY;

    struct CartObj *objects[256];
    struct OldCartHero *mario; /* the first two objects again */
    struct OldCartHero *luigi;
    s16 gravity; /* passed to every object's update */
    u8 filler1CA2[2];
    union ScrollPos scroll; /* BG1's */
    u8 filler1CAC[4];
    u16 unused;
    u8 unused2;
    u8 unused3;
    u16 flags; /* CART_FLAG_JUMP_KEYS: Mario's light moves */
    u8 filler1CB6[2];
    struct OldCartCounter *counter;
    struct OldCartLight *light;
    u16 unused4;

    s16 waterLine;          /* scanline; 0: no water */
    u16 waterPalette[0x40]; /* used below the water line: the level's palette at half brightness */
    u16 waveOffsets[0xA0];  /* added to BG1's horizontal scroll, per scanline */
    u16 wavePhase;          /* +2 each frame */
    u8 filler1E86[2];

    struct OldCartTitle *title;
    struct OldCartEndBanner *endBanner;
    struct DialogWindow *window;
    struct OldCartStep *step; /* the step running now */

    u16 heroSpeed;     /* the level's walkSpeed */
    u16 heroSlowSpeed; /* the same less 100 */
    u16 startGravity;
    u16 jumpSpeed; /* upward speed a jump starts with */
    u8 filler1EA0[2];
    u8 level; /* index into gOldCartLevels (gCartMode & 0x1F) */
    u8 filler1EA3;
    struct OldCartDrawTask *drawTask;

    OldCartGame(u8 prio, const char *tag);
    ~OldCartGame();
    virtual void run();
    void load_level();
    void free_level();
    s32 update_objects();
    void center_camera();
    s32 find_free_slot();
    struct CartObj *spawn(const struct CartSpawn *spawn);
    struct CartObj *find_obj(s32 kind);
    void set_step(struct OldCartStep *step);
    void next_level();
    struct CartObj *create_obj(const struct CartSpawn *spawn);
};

extern struct OldCartGame *gOldCartGame;

#define OLD_CART_LIGHT_ON 1 /* the lines give BG2's scroll and blend */

/* What the interrupts read (gOldCartLines) */
struct OldCartLines
{
    s16 waterLine; /* first line of the water, with the waves */
    s16 barLines;  /* height of the black bars at the top and bottom of the screen, scanlines */
    struct OldCartLine lines[0xA0]; /* per scanline: BG2HOFS, BG2VOFS, BLDALPHA */
};

/* Animations of SPRITE_CART_OBJS that only this version has */
#define OLD_ANIM_BAT_FLY 0x16

enum OldCartCounterEffect
{
    SCORE_EFFECT_NONE = 0,
    SCORE_EFFECT_SHAKE = 1, /* the digits jitter 2 px left and right */
    SCORE_EFFECT_SWING = 2, /* the marker swings left and right around its base x */
};

/* What the updates of the banners return */
enum BannerResult
{
    BANNER_BUSY = 0,
    BANNER_GONE = 2,    /* it has left the screen and its parts are released */
    BANNER_LEAVING = 3, /* the wait is over, it starts to slide out (returned once) */
};

/* Five letters that turn into view the same way. Nothing shows it. */
class OldCartPopBanner
{
public:
    s16 timer;
    u8 filler02[2];
    struct Sprite *parts[5];
    s16 delay[5];
    s16 shown[5];
    s16 phase[5];
    s16 unused;

    OldCartPopBanner();
    ~OldCartPopBanner();
    s32 update();
    void show();
};

/* The banner after the last level: its five letters turn into view after a wait. */
class OldCartFinalBanner
{
public:
    struct Sprite *parts[5];
    s16 shown[5];
    s16 phase[5];
    s16 delay[5];
    u8 filler32[0x3A - 0x32];
    s16 state; /* enum OldCartFinalBannerState */
    s16 timer;

    OldCartFinalBanner();
    ~OldCartFinalBanner();
    s32 update();
};

extern struct OldCartLines *gOldCartLines;

extern const struct CartLevel gOldCartLevels[];

enum OldGroundBatState
{
    OLD_GROUND_BAT_GONE,
    OLD_GROUND_BAT_KNOCKED,
    OLD_GROUND_BAT_HANG,
    OLD_GROUND_BAT_FALL,
    OLD_GROUND_BAT_GLIDE,
    OLD_GROUND_BAT_DONE,
};

/* Draws the sprites of the old cart game */
class OldCartDrawTask : public Task
{
public:
    OldCartDrawTask(u8 prio, const char *tag);
    virtual void run();
};

/* What the game does now (OldCartGame.step): explain it, set the level up, play, end the level... A step
 * replaces itself with the next one. */
class OldCartStep
{
public:
    s32 state;

    OldCartStep();

    virtual ~OldCartStep() {}

    virtual s32 run(struct OldCartGame *game) {}

    virtual void nop() {}
};

/* Sets up the level */
class OldCartSetupStep : public OldCartStep
{
public:
    OldCartSetupStep() {}

    virtual ~OldCartSetupStep() {}

    virtual s32 run(struct OldCartGame *game);

    virtual void nop() {}
};

/* The start of a level: when the banner leaves, the light closes in; once the banner is gone the game
 * starts. */
class OldCartReadyStep : public OldCartStep
{
public:
    s32 unused;
    s32 timer;
    s32 radius; /* 8.8 */
    s32 unused2;

    s32 stepX; /* added to the light's offset each frame */
    s32 stepY;
    s32 shrink;      /* taken off the radius each frame */
    s32 bg2Priority; /* BG2CNT priority before */

    OldCartReadyStep();

    virtual ~OldCartReadyStep() {}

    virtual s32 run(struct OldCartGame *game);

    virtual void nop() {}
};

/* The level is played. */
class OldCartPlayStep : public OldCartStep
{
public:
    OldCartPlayStep() {}

    virtual ~OldCartPlayStep() {}

    virtual s32 run(struct OldCartGame *game);

    virtual void nop() {}
};

/* The end of a level: the goal's two objects react, then the screen fades out. */
class OldCartNextStep : public OldCartStep
{
public:
    struct CartObj *marioSign; /* CART_OBJ_MARIO_SIGN and CART_OBJ_LUIGI_SIGN */
    struct CartObj *luigiSign;
    s32 timer;
    s32 unused;
    s32 bars; /* 8.8 */

    OldCartNextStep(struct OldCartGame *game);

    virtual ~OldCartNextStep() {}

    virtual s32 run(struct OldCartGame *game);

    virtual void nop() {}
};

/* The end of the game */
class OldCartEndStep : public OldCartStep
{
public:
    s32 unused;
    s32 fade; /* 8.8 */
    s32 timer;
    struct OldCartFinalBanner *banner;

    OldCartEndStep() {}

    virtual ~OldCartEndStep() {}

    virtual s32 run(struct OldCartGame *game);

    virtual void nop() {}
};

#endif /* GUARD_MINIGAME_OLD_CART_GAME_H */
