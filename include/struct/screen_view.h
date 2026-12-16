#ifndef GUARD_STRUCT_SCREEN_VIEW_H
#define GUARD_STRUCT_SCREEN_VIEW_H

#include "global.h"

struct ScreenView
{
    u8 state;
    u8 filler1[0x28 - 0x1];
    struct ScreenVramRef *ref;
    u8 filler2C[0x30 - 0x2C];
    struct SpriteObj *cursor;
    struct SpriteObj *slider;
    u8 *waveSrc;
    void *item;
    u8 filler40[0x44 - 0x40];
    struct SpriteObj *sideL;
    struct SpriteObj *sideR;
    void *texts[2];
    void *objE;
    void *four[4];
    void *seven[7];
    u8 filler84[0x88 - 0x84];
    struct SlideObj *slide;
    u8 filler8C[0x14A - 0x8C];
    u8 slideMax;
    u8 slideStep;
    s8 slideMin;
    u8 blendLo;
    u8 blendHi;
    u8 mode;
    u8 filler150;
    u8 entryMark;
    u8 transPending;
    u8 filler153;
    u8 transActive;
    u8 filler155;
    u8 waveActive;
    u8 filler157;
    struct TweenEntry *tweens;
    u8 filler15C[0x168 - 0x15C];
    u8 waveTimer;
    u8 filler169[0x188 - 0x169];
    u8 waveFlag;
    u8 cursorIdx;
    u8 count;
    u8 filler18B[0x18E - 0x18B];
    u8 values[3];
    u8 flagsTbl[3];
    u8 index;
    u8 filler195[0x19E - 0x195];
    u8 category;
    u8 page;
    u8 filler1A0[0x1BC - 0x1A0];
    u8 member;
    u8 filler1BD;
    u8 pick;
    u8 filler1BF;
};

#endif // GUARD_STRUCT_SCREEN_VIEW_H
