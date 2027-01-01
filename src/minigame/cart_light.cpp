/* The mine cart game: the circle of light around Mario, a window that the HBlank interrupt sets for every
 * line. */

#include "global.h"
#include "gfx/sprite_alloc.h"
#include "struct/cart_obj.h"
#include "struct/sys.h"
#include "struct/vec.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/ram_routines.h"

CartLines *gCartLines;

/* Makes the light: full size, 100 pixels above Mario, still off. */
CartLight::CartLight()
{
    scroll.x = 0;
    scroll.y = 0;
    offset.x = 0;
    offset.y = -100 * ONE_PIXEL;

    wobbleX = 0;
    wobbleY = 0;
    wobblePhase = 0;
    lastWobbleY = 0;
    unused = 0;
    sprite = NULL;
    flags = 0;

    radius = 80;
    scale = CART_LIGHT_FULL_SCALE;
    unused2 = 0;
    targetScale = CART_LIGHT_FULL_SCALE;
    rows = new (HEAP_EWRAM, "LINE", false) u16[CART_LINES];

    for (s32 row = 0; row < SCREEN_HEIGHT; row++)
        rows[row] = SCREEN_WIDTH - 1;
}

/* Destructor. flags bit 0: free its memory too (so in the others below). */
CartLight::~CartLight()
{
    if (sprite != NULL)
        sprite_delete(sprite);

    delete[] rows;
}

/* Only moves the light with the D-pad. */
void CartLight::move_by_keys()
{
    /* 4 pixels a frame */
    if (gSys.keys[KEY_SLOT_PAD].held & DPAD_RIGHT)
        offset.x += 4 * ONE_PIXEL;
    if (gSys.keys[KEY_SLOT_PAD].held & DPAD_LEFT)
        offset.x -= 4 * ONE_PIXEL;
    if (gSys.keys[KEY_SLOT_PAD].held & DPAD_DOWN)
        offset.y += 4 * ONE_PIXEL;
    if (gSys.keys[KEY_SLOT_PAD].held & DPAD_UP)
        offset.y -= 4 * ONE_PIXEL;
}

/* Moves the light with the D-pad. While it may change, it grows to its target size or else shrinks a little
 * every frame, and the darkness inside it follows its size. */
void CartLight::update(u32 unused)
{
    /* 4 pixels a frame */
    move_by_keys();

    if ((flags & CART_LIGHT_ON) && (flags & CART_LIGHT_CHANGING))
    {
        if (flags & CART_LIGHT_GROWING)
        {
            scale += scaleStep;
            if (scale >= targetScale)
            {
                scale = targetScale;
                flags &= ~CART_LIGHT_GROWING;
            }
        }
        else
        {
            scale -= 32;
            if (scale < 0)
                scale = 0;
        }

        s32 evb = scale / 4096 + 1;
        REG_BUF_BLDALPHA = BLDALPHA_BLEND(8, evb);
    }
}

/* Keeps the light on the screen and around Mario, runs its wobble, and hands its edges to the HBlank
 * interrupt. */
void CartLight::follow_mario(Vec2 *mario)
{
    s32 x = offset.x + mario->x;
    s32 y = offset.y + mario->y;

    if (x > SCREEN_WIDTH * ONE_PIXEL)
        offset.x = SCREEN_WIDTH * ONE_PIXEL - mario->x;
    else if (x < 0)
        offset.x = -mario->x;

    if (y > SCREEN_HEIGHT * ONE_PIXEL)
        offset.y = SCREEN_HEIGHT * ONE_PIXEL - mario->y;
    else if (y < 0)
        offset.y = -mario->y;

    if (!(flags & CART_LIGHT_NO_WOBBLE) && wobblePhase > 0)
    {
        wobblePhase += 12;
        if (wobblePhase >= 256)
            wobblePhase = 0;

        wobbleY = lastWobbleY = gCosineTable[wobblePhase & 0xFF] / 64 * 3;
        offset.x += wobbleX;
        offset.y += wobbleY;
    }

    scroll.x = -(mario->x + offset.x);
    scroll.y = -(mario->y + offset.y);
    build_rows(mario);
    dma_copy_or_queue(rows, gCartLines->win0h, sizeof(gCartLines->win0h), 16, DMA_EVERY_VBLANK);
}

/* Computes the left and right edge of the light for every line, 0 where it does not reach. */
void CartLight::build_rows(Vec2 *mario)
{
    /* the center of the light: Mario's place plus the offset, in pixels */
    s32 centerX = (mario->x + offset.x) >> 8;
    s32 centerY = (mario->y + offset.y) >> 8;

    if (flags & CART_LIGHT_ON)
    {
        s32 radius = this->radius;

        for (s32 line = 0; line < CART_LINES; line++)
        {
            /* lines above or below the circle of light stay at 0 */
            if (line <= centerY - radius || line >= centerY + radius)
            {
                rows[line] = 0;
            }
            else
            {
                s32 dy = line - centerY;
                s32 halfWidth = gSqrt(radius * radius - dy * dy);
                s32 left = centerX - halfWidth;

                /* the left edge is kept on the screen, from column 1 */
                if (left <= 0)
                    left = 1;
                else if (left > SCREEN_WIDTH - 1)
                    left = SCREEN_WIDTH - 1;

                s32 right = centerX + halfWidth;
                if (right <= 0)
                    right = 1;
                else if (right > SCREEN_WIDTH - 1)
                    right = SCREEN_WIDTH - 1;

                /* each line keeps its left and right edge in one value */
                rows[line] = (left << 8) | right;
            }
        }
    }
    else
    {
        for (s32 i = 0; i < CART_LINES; i++)
            rows[i] = 0;
    }
}

Vec2 *CartLight::get_offset()
{
    return &offset;
}

/* Puts the light with a radius around a point of the screen, seen from Mario. */
void CartLight::set(Vec2 *center, Vec2 *mario, s32 radius)
{
    this->radius = radius;
    offset = *mario;
    offset.x = center->x - offset.x;
    offset.y = center->y - offset.y;

    build_rows(mario);
    turn_on();
    allow_change(1);
}

/* 1 when a point is in the inner three quarters of the light. */
u32 CartLight::hits(Vec2 *point, Vec2 *mario)
{
    s32 centerX = mario->x + offset.x;
    s32 centerY = mario->y + offset.y;
    s32 dx = point->x - centerX;
    s32 dy = point->y - centerY;
    s32 dist = gSqrt(dx * dx + dy * dy);
    s32 radius = scale / 256 * this->radius;
    radius = radius * 3 / 4;
    if (dist < radius)
        return 1;

    return 0;
}

/* Makes the light wobble, when something heavy lands or Mario does. */
void CartLight::start_wobble(s32 speedY)
{
    if (!(flags & CART_LIGHT_NO_WOBBLE))
    {
        wobblePhase = 1;
        wobbleY = speedY;
    }
}

void CartLight::turn_on()
{
    flags |= CART_LIGHT_ON;
}

void CartLight::turn_off()
{
    flags &= ~CART_LIGHT_ON;
}

/* The edges for a Mario at the corner of the screen. */
void CartLight::build_rows_at_origin()
{
    Vec2 origin;

    origin.x = origin.y = 0;
    build_rows(&origin);
}

/* Lets the light grow to a size within ten frames. */
void CartLight::grow_to(s32 scale)
{
    flags |= CART_LIGHT_GROWING;
    targetScale = scale;
    scaleStep = (scale - this->scale) / 10;
}

s32 CartLight::get_scale()
{
    return scale;
}

void CartLight::set_radius(s32 radius)
{
    this->radius = radius;
}

/* Lets the light shrink and grow, or keeps its size. */
void CartLight::allow_change(s32 on)
{
    if (on == 0)
        flags &= ~CART_LIGHT_CHANGING;
    else
        flags |= CART_LIGHT_CHANGING;
}
