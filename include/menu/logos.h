#ifndef GUARD_MENU_LOGOS_H
#define GUARD_MENU_LOGOS_H

#include "global.h"
#include "gfx/sprite_alloc.h"
#include "struct/sprite.h"
#include "struct/task.h"
#include "system/task.h"

#define FADE_FRAMES 16
#define SOUND_CURSOR 0x5F
#define RGB_WHITE 0x7FFF

extern void (*gRamDecompressRoutine)(const void *src, void *dst);

/* The logos at the start: Mario and Luigi run into Nintendo's logo, which falls down to them, and fly off,
 * then the developer's logo shows. */
struct Logos
{
    struct Task task;
    s8 timer;
    u8 brosMove : 1;
    u8 rest1D : 7;
    u8 filler1E[0x20 - 0x1E];
    s32 logoY; /* these are 24.8 */
    s32 marioX;
    s32 luigiX;
    s32 marioY;
    s32 luigiY;
    s32 gravity;
    s32 speedY;
    struct Task *drawTask; /* logos_draw_task_update */
    struct Sprite *mario;
    struct Sprite *luigi;
    struct Sprite *developer; /* its logo */
};

extern u8 gHeapTagTitleRecord[];
extern u8 gHeapTagTitleUnpack[];

extern u8 gLogosClass[];
extern u8 gLogosDrawTaskClass[];

/* logos_destroy, inlined where the logos end. */
static inline void logos_tear_down(struct Logos *logos, u32 flags)
{
    logos->task.vtable = gLogosClass;
    sprites_free();
    if (logos->drawTask != NULL)
        task_remove(logos->drawTask, 3);
    task_remove(&logos->task, flags);
}

extern const u8 gHeapTagOptionsMenu[];

struct Logos *logos_init(struct Logos *logos, u32 prio, const u8 *tag);
void logos_update(struct Logos *logos);

#endif /* GUARD_MENU_LOGOS_H */
