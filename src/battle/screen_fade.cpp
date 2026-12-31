/* Fades and interpolation; nothing in the game uses them. */

#include "global.h"
#include "battle/actor.h"
#include "battle/screen_fade.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/obj_list.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "system/heap.h"
#include "system/ram_routines.h"

extern const u16 gScreenFadeBlendModes[];

static s32 lerp_steps(s32 from, s32 to, s32 steps, s32 step);

/* Returns 1 once the fade is over. */
s8 ScreenFade::step()
{
    u16 level = 16;

    if (is_done())
        return 1;

    elapsed++;

    switch (mode)
    {
    case 0:
    case 2:
        level = lerp_steps(16, 0, duration, elapsed);
        break;
    case 1:
    case 3:
        level = lerp_steps(0, 16, duration, elapsed);
        break;
    }

    REG_BLDCNT = gScreenFadeBlendModes[mode];
    REG_BLDY = level;
    s8 done = is_done();
    return done;
}

/* from + (to - from) * (3t^2 - 2t^3) with t = step / steps */
s32 smoothstep_steps(s32 from, s32 to, s32 steps, s32 step)
{
    s32 (*divide)(s32, s32);
    s32 (*divide2)(s32, s32);
    s32 from3;
    s32 first;
    s32 second;

    if (steps <= 0)
        steps = 1;
    if (step < 0)
        step = 0;
    if (step >= steps)
        step = steps;

    divide = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    from3 = from * 3;
    first = divide(divide((to * 3 - from3) * step, steps) * step, steps);
    divide2 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    second = divide2(divide2(divide2((from - to) * (step << 1), steps) * step, steps) * step, steps);
    return first + from + second;
}

static s32 lerp_steps(s32 from, s32 to, s32 steps, s32 step)
{
    if (steps <= 0)
        steps = 1;
    if (step < 0)
        step = 0;
    if (step >= steps)
        step = steps;

    return from + DIV((to - from) * step, steps);
}

ScreenFade::ScreenFade()
{
    reset();
}

ScreenFade::ScreenFade(u16 mode, u16 frames)
{
    start(mode, frames);
}

ScreenFade::~ScreenFade() {}

void ScreenFade::reset()
{
    mode = 0;
    elapsed = 0;
    duration = 16;
}

void ScreenFade::start(u16 mode, u16 frames)
{
    if (mode > 3)
        mode = 3;
    this->mode = mode;
    elapsed = 0;
    duration = frames;

    if (frames == 0)
    {
        duration = 1;
        step();
    }
}

bool ScreenFade::is_done()
{
    if (elapsed >= duration)
        return true;
    return false;
}
