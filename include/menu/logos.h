#ifndef GUARD_MENU_LOGOS_H
#define GUARD_MENU_LOGOS_H

#include "global.h"
#include "gfx/sprite_alloc.h"
#include "struct/sprite.h"
#include "struct/task.h"
#include "system/task.h"

struct LogosDrawTask;

#define FADE_FRAMES 16

/* The logos at the start: Mario and Luigi run into Nintendo's logo, which falls down to them, and fly off,
 * then the developer's logo shows. */
class Logos : public Task
{
public:
    s8 timer;
    u8 brosMove : 1;
    u8 rest1D   : 7;
    u8 filler1E[0x20 - 0x1E];

    s32 logoY; /* these are 24.8 */
    s32 marioX;
    s32 luigiX;
    s32 marioY;
    s32 luigiY;
    s32 gravity;
    s32 speedY;

    struct LogosDrawTask *drawTask;
    struct Sprite *mario;
    struct Sprite *luigi;
    struct Sprite *developer; /* its logo */

    Logos(u32 prio, const char *tag);
    ~Logos();
    virtual void run();
};

#endif /* GUARD_MENU_LOGOS_H */
