#ifndef GUARD_STRUCT_IO_SHADOW_H
#define GUARD_STRUCT_IO_SHADOW_H

#include "global.h"

/* The buffered copy of the I/O registers (gBgRequestPtr), offsets as in the I/O area. */
struct IoShadow
{
    u8 filler0;
    u8 bg0On    : 1; /* DISPCNT, high byte */
    u8 bg1On    : 1;
    u8 bg2On    : 1;
    u8 bg3On    : 1;
    u8 objOn    : 1;
    u8 win0On   : 1; /* DISPCNT_WIN0_ON */
    u8 win1On   : 1; /* DISPCNT_WIN1_ON */
    u8 objWinOn : 1;
    u8 filler2[0x8 - 0x2];

    u16 bg0Prio : 2; /* BG0CNT */
    u16 bg0Rest : 14;
    u16 bg1Prio : 2; /* BG1CNT */
    u16 bg1Rest : 14;
    u16 bg2Prio : 2; /* BG2CNT */
    u16 bg2Rest : 14;
    u16 bg3Prio : 2; /* BG3CNT */
    u16 bg3Rest : 14;

    u16 bg0Hofs     : 9; /* BG0HOFS */
    u16 bg0HofsRest : 7;
    u16 bg0Vofs     : 9; /* BG0VOFS */
    u16 bg0VofsRest : 7;
    u8 filler14[0x40 - 0x14];

    u8 win0Right; /* WIN0H */
    u8 win0Left;
    u8 win1Right; /* WIN1H */
    u8 win1Left;
    u8 win0Bottom; /* WIN0V */
    u8 win0Top;
    u8 win1Bottom; /* WIN1V */
    u8 win1Top;

    u8 in0Bg0  : 1; /* WININ, window 0 */
    u8 in0Bg1  : 1;
    u8 in0Bg2  : 1;
    u8 in0Bg3  : 1;
    u8 in0Obj  : 1;
    u8 in0Eff  : 1;
    u8 in0Rest : 2;
    u8 in1Bg0  : 1; /* WININ, window 1 */
    u8 in1Bg1  : 1;
    u8 in1Bg2  : 1;
    u8 in1Bg3  : 1;
    u8 in1Obj  : 1;
    u8 in1Eff  : 1;
    u8 in1Rest : 2;
    u8 outBg0  : 1; /* WINOUT */
    u8 outBg1  : 1;
    u8 outBg2  : 1;
    u8 outBg3  : 1;
    u8 outObj  : 1;
    u8 outEff  : 1;
    u8 outRest : 2;
    u8 filler4B[0x50 - 0x4B];

    u8 aBg0   : 1; /* BLDCNT, first target */
    u8 aBg1   : 1;
    u8 aBg2   : 1;
    u8 aBg3   : 1;
    u8 aObj   : 1;
    u8 aBd    : 1;
    u8 effect : 2;
    u8 bBg0   : 1; /* BLDCNT, second target */
    u8 bBg1   : 1;
    u8 bBg2   : 1;
    u8 bBg3   : 1;
    u8 bObj   : 1;
    u8 bBd    : 1;
    u8 bRest  : 2;

    u8 eva     : 5; /* BLDALPHA */
    u8 evaRest : 3;
    u8 evb     : 5;
    u8 evbRest : 3;
    u8 evy     : 5; /* BLDY */
    u8 evyRest : 3;
};

/* The layers of the first target (BLEND_FROM) and of the second one (BLEND_WITH), 1 or 0 each */
#define BLEND_FROM(bg0, bg1, bg2, bg3, obj, backdrop) \
    gBgRequestPtr->aBg0 = bg0;                        \
    gBgRequestPtr->aBg1 = bg1;                        \
    gBgRequestPtr->aBg2 = bg2;                        \
    gBgRequestPtr->aBg3 = bg3;                        \
    gBgRequestPtr->aObj = obj;                        \
    gBgRequestPtr->aBd = backdrop;

#define BLEND_WITH(bg0, bg1, bg2, bg3, obj, backdrop) \
    gBgRequestPtr->bBg0 = bg0;                        \
    gBgRequestPtr->bBg1 = bg1;                        \
    gBgRequestPtr->bBg2 = bg2;                        \
    gBgRequestPtr->bBg3 = bg3;                        \
    gBgRequestPtr->bObj = obj;                        \
    gBgRequestPtr->bBd = backdrop;

/* IoShadow.effect */
enum BlendEffect
{
    BLEND_NONE,
    BLEND_ALPHA,
    BLEND_LIGHTEN,
    BLEND_DARKEN
};

/* What can be seen in the windows and outside of them, 1 or 0 each */
#define WINDOW0_SHOWS(bg0, bg1, bg2, bg3, obj, effects) \
    gBgRequestPtr->in0Bg0 = bg0;                        \
    gBgRequestPtr->in0Bg1 = bg1;                        \
    gBgRequestPtr->in0Bg2 = bg2;                        \
    gBgRequestPtr->in0Bg3 = bg3;                        \
    gBgRequestPtr->in0Obj = obj;                        \
    gBgRequestPtr->in0Eff = effects;

#define WINDOW1_SHOWS(bg0, bg1, bg2, bg3, obj, effects) \
    gBgRequestPtr->in1Bg0 = bg0;                        \
    gBgRequestPtr->in1Bg1 = bg1;                        \
    gBgRequestPtr->in1Bg2 = bg2;                        \
    gBgRequestPtr->in1Bg3 = bg3;                        \
    gBgRequestPtr->in1Obj = obj;                        \
    gBgRequestPtr->in1Eff = effects;

#define OUTSIDE_SHOWS(bg0, bg1, bg2, bg3, obj, effects) \
    gBgRequestPtr->outBg0 = bg0;                        \
    gBgRequestPtr->outBg1 = bg1;                        \
    gBgRequestPtr->outBg2 = bg2;                        \
    gBgRequestPtr->outBg3 = bg3;                        \
    gBgRequestPtr->outObj = obj;                        \
    gBgRequestPtr->outEff = effects;

#define WINDOW0_EDGES(left, top, right, bottom) \
    gBgRequestPtr->win0Right = right;           \
    gBgRequestPtr->win0Left = left;             \
    gBgRequestPtr->win0Bottom = bottom;         \
    gBgRequestPtr->win0Top = top;

#define WINDOW1_EDGES(left, top, right, bottom) \
    gBgRequestPtr->win1Right = right;           \
    gBgRequestPtr->win1Left = left;             \
    gBgRequestPtr->win1Bottom = bottom;         \
    gBgRequestPtr->win1Top = top;

extern struct IoShadow *gBgRequestPtr; /* points at the I/O register shadows at 0x02000000 */

#endif /* GUARD_STRUCT_IO_SHADOW_H */
