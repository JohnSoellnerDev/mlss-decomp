#ifndef GUARD_BATTLE_SCREEN_FADE_H
#define GUARD_BATTLE_SCREEN_FADE_H

#include "global.h"

/* Fades the screen to or from black or white */
class ScreenFade
{
public:
    u16 mode;     /* 0-3: the BLDCNT effect, see gScreenFadeBlendModes */
    u16 elapsed;  /* frames of the fade done */
    u16 duration; /* frames it takes */
    u8 filler6[0x8 - 0x6];

    ScreenFade();
    ScreenFade(u16 mode, u16 frames);
    virtual ~ScreenFade();
    void reset();
    void start(u16 mode, u16 frames);
    bool is_done();
    s8 step();
};

s32 smoothstep_steps(s32 from, s32 to, s32 steps, s32 step);

#endif /* GUARD_BATTLE_SCREEN_FADE_H */
