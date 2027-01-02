#ifndef GUARD_STRUCT_IO_SHADOW_H
#define GUARD_STRUCT_IO_SHADOW_H

#include "global.h"

/* The buffered copy of the I/O registers (gBgRequestPtr), offsets as in the I/O area. */
struct IoShadow
{
    u8 filler0;      /* DISPCNT, low byte: not buffered */
    u8 bg0On    : 1; /* DISPCNT, high byte */
    u8 bg1On    : 1;
    u8 bg2On    : 1;
    u8 bg3On    : 1;
    u8 objOn    : 1;
    u8 win0On   : 1; /* DISPCNT_WIN0_ON */
    u8 win1On   : 1; /* DISPCNT_WIN1_ON */
    u8 objWinOn : 1;
    u8 filler2[0x8 - 0x2]; /* the rest before BG0CNT: not buffered */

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
    u8 filler14[0x40 - 0x14]; /* scrolling of BG1-BG3 and the affine registers: not buffered */

    u8 win0Right; /* WIN0H */
    u8 win0Left;
    u8 win1Right; /* WIN1H */
    u8 win1Left;
    u8 win0Bottom; /* WIN0V */
    u8 win0Top;
    u8 win1Bottom; /* WIN1V */
    u8 win1Top;

    u16 in0Bg0  : 1; /* WININ, window 0 */
    u16 in0Bg1  : 1;
    u16 in0Bg2  : 1;
    u16 in0Bg3  : 1;
    u16 in0Obj  : 1;
    u16 in0Eff  : 1;
    u16 in0Rest : 2;
    u16 in1Bg0  : 1; /* WININ, window 1 */
    u16 in1Bg1  : 1;
    u16 in1Bg2  : 1;
    u16 in1Bg3  : 1;
    u16 in1Obj  : 1;
    u16 in1Eff  : 1;
    u16 in1Rest : 2;
    u16 outBg0  : 1; /* WINOUT */
    u16 outBg1  : 1;
    u16 outBg2  : 1;
    u16 outBg3  : 1;
    u16 outObj  : 1;
    u16 outEff  : 1;
    u16 outRest : 2;
    u8 filler4B[0x50 - 0x4B]; /* the rest before BLDCNT (WINOUT's high byte, MOSAIC): not buffered */

    u16 aBg0   : 1; /* BLDCNT, first target */
    u16 aBg1   : 1;
    u16 aBg2   : 1;
    u16 aBg3   : 1;
    u16 aObj   : 1;
    u16 aBd    : 1;
    u16 effect : 2;
    u16 bBg0   : 1; /* BLDCNT, second target */
    u16 bBg1   : 1;
    u16 bBg2   : 1;
    u16 bBg3   : 1;
    u16 bObj   : 1;
    u16 bBd    : 1;
    u16 bRest  : 2;

    u16 eva     : 5; /* BLDALPHA */
    u16 evaRest : 3;
    u16 evb     : 5;
    u16 evbRest : 3;
    u8 evy      : 5; /* BLDY */
    u8 evyRest  : 3;
};

/* IoShadow.effect */
enum BlendEffect
{
    BLEND_NONE,
    BLEND_ALPHA,
    BLEND_LIGHTEN,
    BLEND_DARKEN
};

extern IoShadow *gBgRequestPtr; /* points at the I/O register shadows at 0x02000000 */

#endif /* GUARD_STRUCT_IO_SHADOW_H */
