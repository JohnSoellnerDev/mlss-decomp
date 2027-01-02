#ifndef GUARD_STRUCT_CREDITS_H
#define GUARD_STRUCT_CREDITS_H

#include "global.h"
#include "struct/spline_path.h"
#include "struct/task.h"

class CreditsDrawTask;
class MenuMap;
class PaletteFader;
struct Sprite;
struct TextPrinter;

/* The sprites of the credits that the code treats in a way of their own (places in gCreditsSprites) */
enum CreditsSprite
{
    CREDITS_THE_END,
    CREDITS_STAR, /* the Beanstar flies along a path and leaves sparks */
    CREDITS_AIRPLANE,
    CREDITS_BOWSER, /* packed as a present; the airplane takes him along on a chain */
    CREDITS_CASTLE,
    CREDITS_SUN,        /* half of it is over the sea */
    CREDITS_SUN_IN_SEA, /* half transparent, like the beams */
    CREDITS_MOON,
    CREDITS_CLOUDS_TOP, /* clouds that come in from the edges */
    CREDITS_CLOUDS_LEFT1,
    CREDITS_CLOUDS_LEFT2,
    CREDITS_CLOUDS_RIGHT1,
    CREDITS_CLOUDS_RIGHT2,

    CREDITS_BIRD,
    CREDITS_PEASLEY, /* on his cushion */
    CREDITS_TOAD,
    CREDITS_TOADS,
    CREDITS_HERMIE, /* comes out of the water, with his star or without it */
    CREDITS_SURFER1,
    CREDITS_SURFER2,
    CREDITS_SURFER3,

    CREDITS_FISH_FIRST, /* they jump out of the water, one behind the other */
    CREDITS_FISH_LAST = 25,
    CREDITS_WALKERS1,
    CREDITS_WALKERS2,
    CREDITS_BOO,   /* scares the walkers */
    CREDITS_LAMP1, /* the lamps cross the picture at twice the speed, each with its beam */
    CREDITS_BEAM1,
    CREDITS_LAMP2,
    CREDITS_BEAM2,
    CREDITS_LAMP3,
    CREDITS_BEAM3,

    CREDITS_FIREWORK_FIRST, /* they rise and burst */
    CREDITS_FIREWORK_LAST = 38,
    CREDITS_YOSHI_FIRST, /* the audience */
    CREDITS_YOSHI_LAST = 54,
    CREDITS_THE_END2,
    CREDITS_SPRITES
};

/* Credits.blend: the blend that is running */
enum CreditsBlend
{
    CREDITS_NO_BLEND,
    CREDITS_BLEND_FADE_IN,
    CREDITS_BLEND_BG1_OUT, /* BG2 shows instead */
    CREDITS_BLEND_BG2_OUT, /* BG1 shows instead */
    CREDITS_BLEND_FADE_OUT,
    CREDITS_BLEND_END, /* to white, then the game restarts */
    CREDITS_BLEND_BG0_OUT,
    CREDITS_BLEND_SPRITE_IN,
    CREDITS_BLEND_SPRITE_OUT
};

/* Credits.state */
enum CreditsState
{
    CREDITS_LOADING, /* the first picture */
    CREDITS_RUNNING,
    CREDITS_WAITING, /* for a key */
    CREDITS_LEAVING
};

/* What gCreditsSprites holds of each sprite */
enum CreditsSpritePart
{
    CREDITS_DEF_ID,
    CREDITS_DEF_WITH_SIZE,
    CREDITS_DEF_ANIM,
    CREDITS_DEF_PRIO,
    CREDITS_DEF_DEPTH,
    CREDITS_DEF_PALETTE_SHIFT, /* its palettes are moved up by so many rows */
    CREDITS_DEF_SIZE
};

/* A spark of the trail behind the star */
struct CreditsSpark
{
    u8 x;
    u8 y;
    u8 frames; /* left */
};

/* Four bands of the picture that scroll at their own speed: BG1's and BG2's offsets of each scanline, which
 * HBlank DMA feeds to the registers */
struct CreditsBands
{
    u8 on    : 1; /* the bands scroll each frame */
    u8 fast  : 1;
    u8 onBg1 : 1; /* they are on this layer */
    u8 onBg2 : 2;
    u8 rest  : 3;
    u16 top;                     /* how far the picture has scrolled up */
    s32 scroll[4];               /* per band, 24.8 */
    u16 lines[SCREEN_HEIGHT][4]; /* BG1HOFS, BG1VOFS, BG2HOFS, BG2VOFS */
};

#define CREDITS_SPARKS          48
#define CREDITS_SPARK_FRAMES    24
#define CREDITS_SPARK_LAST_TILE 0x16 /* they show the tiles 0x13-0x16, one for 6 frames */

/* The names: lines of 30 tiles. Four rows of tiles are ready in the buffer, the first of them is copied to
 * BG0. */
#define CREDITS_TEXT_ROW    (30 * 32)
#define CREDITS_TEXT_LINES  540
#define CREDITS_LINE_HEIGHT 14

enum CreditsBgSetupId
{
    CREDITS_BG_SKY,      /* scrolls by itself */
    CREDITS_BG_END = 3,  /* shows in the two windows only */
    CREDITS_BG_LAST_TEXT /* in the lower third, in the language */
};

/* Credits.spriteAction: what a sprite does until the next cue. The numbers count for each kind of sprite. */
enum CreditsAction
{
    /* the airplane and Bowser's flying machine */
    FLYER_LEFT = 0,
    FLYER_STOPS_ACTING = 1,
    FLYER_ACTS = 2,
    FLYER_LEFT_DOWN = 3,
    FLYER_RIGHT_UP = 4,
    AIRPLANE_STAYS = 5,
    AIRPLANE_FALLS = 6,
    BOWSER_FALLS = 5,

    BOO_FLIES = 0,
    BOO_TURNS = 1,
    BOO_VANISHES = 2,

    TOAD_FASTER = 1,

    HERMIE_ACTS = 1,

    SURFER_AHEAD = 0,
    SURFER_FALLS = 1,

    BIRD_LEFT = 0,
    BIRD_STAYS = 1,
    BIRD_TURNS_BACK = 2,

    PEASLEY_FLIES = 0,
    PEASLEY_POSES = 1,
    PEASLEY_POSE_ENDS = 2,
    PEASLEY_LEAVES = 3
};

/* The animations of the airplane (1 and 2 are not used) ... */
enum CreditsAirplaneAnim
{
    AIRPLANE_ANIM_FLY = 0,
    AIRPLANE_ANIM_ACT = 3,
    AIRPLANE_ANIM_CRASH = 4
};

/* ... and of Bowser; BOWSER_FALLS plays the last three one after the other */
enum CreditsBowserAnim
{
    BOWSER_ANIM_FLY = 0,
    BOWSER_ANIM_ACT = 3,
    BOWSER_ANIM_FALL_STARTS = 4,
    BOWSER_ANIM_FALL = 5,
    BOWSER_ANIM_LEAVE = 6 /* off to the right */
};

/* The credits after the end of the game: pictures with moving sprites, run by a script (gCreditsScript), and
 * the names that scroll over them */
class Credits : public Task
{
public:
    u16 scrolls            : 1; /* the picture moves up */
    u16 printsText         : 1;
    u16 secondFlight       : 1; /* the star has flown its first path */
    u16 windowFollowsX     : 1; /* window 0 opens behind the star */
    u16 windowsFollowY     : 1; /* the windows' edges follow the star */
    u16 trailPaletteLoaded : 1;
    u16 nextSpark          : 6;
    u16 rest12             : 4;
    u16 picture; /* its map */

    u8 filler20[0x22 - 0x20]; /* unknown */
    u8 pictureCount;          /* odd: the picture is on BG1 */
    u8 blend;                 /* enum CreditsBlend */
    s16 blendLeft;            /* frames */
    u16 blendFrames;

    u16 trailPalette;                  /* code of the moving palette of the star (PaletteFader::anim_find) */
    u16 spriteAction[CREDITS_SPRITES]; /* what it does now: enum CreditsAction */

    s32 spriteX[CREDITS_SPRITES]; /* 24.8 */
    s32 spriteY[CREDITS_SPRITES];
    s32 scrollY; /* 24.8 */
    s32 skyX;    /* BG3's scroll, 24.8 */

    u16 textLine; /* the next one to print */
    u16 textWait; /* frames until then */
    u16 tilesSize;

    u8 *tiles;    /* of the last picture's text, in the language */
    u8 *banks[4]; /* graphics that the script copies to VRAM */
    u16 *langMap; /* a fifth one: the text's tilemap */
    void *textDriver;
    u8 *textBuf;
    u8 *textTiles; /* textBuf, aligned to 32 bytes */
    TextPrinter *printer;

    /* two palettes that fade to other colors */
    u8 fadeRow[2];   /* two palettes at once; 0-15: of the BGs, 16-31: of the sprites */
    u16 fadeLeft[2]; /* frames, 0: not in use */
    u16 fadeFrames[2];
    u16 *fadeTo[2];

    SplinePath path; /* the flight of the star */
    PaletteFader *fader;
    MenuMap *map;
    CreditsDrawTask *drawTask;
    u16 fadeFrom[2][16];
    u16 tick;

    const u16 *cue; /* the next command of gCreditsScript */
    CreditsSpark sparks[CREDITS_SPARKS];
    Sprite *sprites[CREDITS_SPRITES];

    Credits(u8 prio, const char *tag);
    ~Credits();
    virtual void run();
};

#endif /* GUARD_STRUCT_CREDITS_H */
