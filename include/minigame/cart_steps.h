#ifndef GUARD_MINIGAME_CART_STEPS_H
#define GUARD_MINIGAME_CART_STEPS_H

#include "global.h"
#include "minigame/cart_banner.h"
#include "minigame/cart_banners.h"
#include "minigame/cart_classes.h"
#include "minigame/cart_heroes.h"
#include "minigame/cart_light.h"
#include "minigame/cart_objects.h"
#include "struct/cart_game.h"
#include "struct/cart_obj.h"
#include "struct/vec.h"

struct CartGameOverStep;
struct CartTutorialStep;

/* What the game does now (CartGame.step): explain it, set the level up, play, end the level... A step
 * replaces itself with the next one. */
class CartStep
{
public:
    s32 state;

    CartStep();

    virtual ~CartStep() {}

    virtual s32 run(struct CartGame *game) {}

    virtual void nop() {}
};

/* Sets up the level */
class CartSetupStep : public CartStep
{
public:
    CartSetupStep() {}

    virtual ~CartSetupStep() {}

    virtual s32 run(struct CartGame *game);

    virtual void nop() {}
};

/* The start of a level: when the banner leaves, the light closes in; once the banner is gone the game
 * starts. */
class CartReadyStep : public CartStep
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

    CartReadyStep();

    virtual ~CartReadyStep() {}

    virtual s32 run(struct CartGame *game);

    virtual void nop() {}
};

/* The level is played. */
class CartPlayStep : public CartStep
{
public:
    s32 bars; /* 8.8: height of the black bars that close the picture (so in the others) */

    CartPlayStep()
    {
        bars = 0;
    }

    virtual ~CartPlayStep() {}

    virtual s32 run(struct CartGame *game);

    virtual void nop() {}
};

/* The exercises before the first level */
class CartTutorialStep : public CartStep
{
public:
    s32 timer;

    struct Vec2 savedMario;
    struct Vec2 savedLuigi;
    s32 savedCounter;
    struct Vec2 savedMarioDropper;
    struct Vec2 savedLuigiDropper;

    struct DialogWindow *window;
    u8 filler34[4];
    struct CartObj *mark; /* what to take; the exercise fails 48 pixels behind it */
    s32 savedScale;       /* the light's */
    s32 bars;

    struct Vec2 savedGuide;
    struct CartGuide *guide; /* explains; the texts appear at it */

    CartTutorialStep();

    virtual ~CartTutorialStep() {}

    virtual s32 run(struct CartGame *game);

    virtual void nop() {}

    s32 text_running();
    void show_text(u8 *text);
};

/* The end of a level: the goal's two objects react, then the screen fades out. */
class CartNextStep : public CartStep
{
public:
    struct CartObj *marioSign; /* CART_OBJ_MARIO_SIGN and CART_OBJ_LUIGI_SIGN */
    struct CartObj *luigiSign;
    s32 timer;
    s32 unused;
    s32 bars; /* 8.8 */

    CartNextStep(struct CartGame *game);

    virtual ~CartNextStep() {}

    virtual s32 run(struct CartGame *game);

    virtual void nop() {}
};

/* The end of the last level */
class CartClearStep : public CartStep
{
public:
    u32 unused;
    s32 bars;
    s32 timer;
    struct ZoomBanner *banner; /* in level 1 and the endless mode; else NULL */

    CartClearStep()
    {
        banner = NULL;
    }

    virtual ~CartClearStep() {}

    virtual s32 run(struct CartGame *game);

    virtual void nop() {}
};

/* The game is lost: the banner falls down. */
class CartGameOverStep : public CartStep
{
public:
    struct EndlessOverBanner *endlessBanner; /* in the endless mode, else NULL */
    struct GameOverBanner *banner;           /* in the levels 1-5, else NULL */
    s32 bars;
    s32 timer;

    CartGameOverStep();
    virtual ~CartGameOverStep();
    virtual s32 run(struct CartGame *game);

    virtual void nop() {}
};

extern const struct CartLevel gCartLevels[];

/* The texts of the mine cart game, in each language */
extern u8 *const gTextCartLuigiJump[];
extern u8 *const gTextCartWrongBrother[];
extern u8 *const gTextCartNowDiamonds[];
extern u8 *const gTextCartMarioDiamond[];
extern u8 *const gTextCartLuigiDiamond[];
extern u8 *const gTextCartDangers[];
extern u8 *const gTextCartDodge[];
extern u8 *const gTextCartPractice[];
extern u8 *const gTextCartMoveLight[];
extern u8 *const gTextCartLightLuigi[];
extern u8 *const gTextCartBattery[];
extern u8 *const gTextCartQuit[];

extern u8 *const gTextCartPracticeOver[];
extern u8 *const gTextCartNowJumps[];
extern u8 *const gTextCartMarioJump[];
extern u8 *const gTextCartJumpsDone[];
extern u8 *const gTextCartFailed[];
extern u8 *const gTextCartDiamondsDone[];
extern u8 *const gTextCartLightDone[];
extern u8 *const gTextCartLightFirst[];
#define SOUND_CART_LIGHT_ON 0x54

#endif /* GUARD_MINIGAME_CART_STEPS_H */
