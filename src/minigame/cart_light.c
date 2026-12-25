/* The mine cart game: the circle of light around Mario, a window that the HBlank interrupt sets for every
 * line. */

#include "global.h"
#include "gfx/sprite_alloc.h"
#include "minigame/cart_light.h"
#include "struct/cart_obj.h"
#include "struct/sys.h"
#include "struct/vec.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/ram_routines.h"

extern const u8 gHeapTagCartLightRows[];

/* Makes the light: full size, 100 pixels above Mario, still off. */
struct CartLight *cart_light_init(struct CartLight *light)
{
    s32 row;

    light->scroll.x = 0;
    light->scroll.y = 0;
    light->offset.x = 0;
    light->offset.y = -PIXELS(100);

    light->wobbleX = 0;
    light->wobbleY = 0;
    light->wobblePhase = 0;
    light->lastWobbleY = 0;
    light->unused = 0;
    light->sprite = NULL;
    light->flags = 0;

    light->radius = 80;
    light->scale = CART_LIGHT_FULL_SCALE;
    light->unused2 = 0;
    light->targetScale = CART_LIGHT_FULL_SCALE;
    light->rows = NEW(heap_new_array(CART_LINES * sizeof(u16), 1, gHeapTagCartLightRows, 0));

    for (row = 0; row < SCREEN_HEIGHT; row++)
        light->rows[row] = SCREEN_WIDTH - 1;

    return light;
}

/* Moves the light 4 pixels a frame with the held D-pad. */
static inline void light_move_by_keys(struct CartLight *light)
{
    if (gSys.keys[0].held & DPAD_RIGHT)
        light->offset.x += PIXELS(4);
    if (gSys.keys[0].held & DPAD_LEFT)
        light->offset.x -= PIXELS(4);
    if (gSys.keys[0].held & DPAD_DOWN)
        light->offset.y += PIXELS(4);
    if (gSys.keys[0].held & DPAD_UP)
        light->offset.y -= PIXELS(4);
}

/* Moves the light with the D-pad. While it may change, it grows to its target size or else shrinks a little
 * every frame, and the darkness inside it follows its size. */
void cart_light_update(struct CartLight *light, u32 unused)
{
    s32 evb;

    light_move_by_keys(light);
    if ((light->flags & CART_LIGHT_ON) && (light->flags & CART_LIGHT_CHANGING))
    {
        if (light->flags & CART_LIGHT_GROWING)
        {
            light->scale += light->scaleStep;
            if (light->scale >= light->targetScale)
            {
                light->scale = light->targetScale;
                light->flags &= ~CART_LIGHT_GROWING;
            }
        }
        else
        {
            light->scale -= 32;
            if (light->scale < 0)
                light->scale = 0;
        }

        evb = light->scale / 4096 + 1;
        REG_BUF_BLDALPHA = BLDALPHA_BLEND(8, evb);
    }
}

/* Keeps the light on the screen and around Mario, runs its wobble, and hands its edges to the HBlank
 * interrupt. */
void cart_light_follow_mario(struct CartLight *light, struct Vec2 *mario)
{
    s32 x = light->offset.x + mario->x;
    s32 y = light->offset.y + mario->y;
    s32 wobble;

    if (x > PIXELS(SCREEN_WIDTH))
        light->offset.x = PIXELS(SCREEN_WIDTH) - mario->x;
    else if (x < 0)
        light->offset.x = -mario->x;

    if (y > PIXELS(SCREEN_HEIGHT))
        light->offset.y = PIXELS(SCREEN_HEIGHT) - mario->y;
    else if (y < 0)
        light->offset.y = -mario->y;

    if (!(light->flags & CART_LIGHT_NO_WOBBLE) && light->wobblePhase > 0)
    {
        light->wobblePhase += 12;
        if (light->wobblePhase >= 256)
            light->wobblePhase = 0;
        wobble = COSINE((u8)light->wobblePhase) * 3;
        light->lastWobbleY = wobble;
        light->wobbleY = wobble;
        light->offset.x += light->wobbleX;
        light->offset.y += light->wobbleY;
    }

    light->scroll.x = -(mario->x + light->offset.x);
    light->scroll.y = -(mario->y + light->offset.y);
    cart_light_build_rows(light, mario);
    dma_copy_or_queue(light->rows, gCartLines->win0h, sizeof(gCartLines->win0h), 16, DMA_EVERY_VBLANK);
}

/* Computes the left and right edge of the light for every line, 0 where it does not reach. */
void cart_light_build_rows(struct CartLight *light, struct Vec2 *mario)
{
    s32 centerX;
    s32 centerY;
    s32 radius;
    s32 line;
    s32 dy;
    s32 halfWidth;
    s32 left;
    s32 right;
    s32 i;

    centerX = (mario->x + light->offset.x) >> 8;
    centerY = (mario->y + light->offset.y) >> 8;

    if (light->flags & CART_LIGHT_ON)
    {
        radius = light->radius;
        for (line = 0; line < CART_LINES; line++)
        {
            if (line <= centerY - radius || line >= centerY + radius)
            {
                light->rows[line] = 0;
            }
            else
            {
                dy = line - centerY;
                halfWidth = SQRT(radius * radius - dy * dy);

                left = centerX - halfWidth;
                if (left <= 0)
                    left = 1;
                else if (left > SCREEN_WIDTH - 1)
                    left = SCREEN_WIDTH - 1;

                right = centerX + halfWidth;
                if (right <= 0)
                    right = 1;
                else if (right > SCREEN_WIDTH - 1)
                    right = SCREEN_WIDTH - 1;

                light->rows[line] = (left << 8) | right;
            }
        }
    }
    else
    {
        for (i = 0; i < CART_LINES; i++)
            light->rows[i] = 0;
    }
}

/* Lets the light shrink and grow, or keeps its size. */
void cart_light_allow_change(struct CartLight *light, s32 on)
{
    if (on == 0)
        light->flags &= ~CART_LIGHT_CHANGING;
    else
        light->flags |= CART_LIGHT_CHANGING;
}

void cart_light_set_radius(struct CartLight *light, s32 radius)
{
    light->radius = radius;
}

s32 cart_light_get_scale(struct CartLight *light)
{
    return light->scale;
}

/* Lets the light grow to a size within ten frames. */
void cart_light_grow_to(struct CartLight *light, s32 scale)
{
    light->flags |= CART_LIGHT_GROWING;
    light->targetScale = scale;
    light->scaleStep = (scale - light->scale) / 10;
}

/* The edges for a Mario at the corner of the screen. */
void cart_light_build_rows_at_origin(struct CartLight *light)
{
    struct Vec2 origin;

    origin.x = origin.y = 0;
    cart_light_build_rows(light, &origin);
}

void cart_light_turn_off(struct CartLight *light)
{
    light->flags &= ~CART_LIGHT_ON;
}

void cart_light_turn_on(struct CartLight *light)
{
    light->flags |= CART_LIGHT_ON;
}

/* Makes the light wobble, when something heavy lands or Mario does. */
void cart_light_start_wobble(struct CartLight *light, s32 speedY)
{
    if (!(light->flags & CART_LIGHT_NO_WOBBLE))
    {
        light->wobblePhase = 1;
        light->wobbleY = speedY;
    }
}

/* 1 when a point is in the inner three quarters of the light. */
u32 cart_light_hits(struct CartLight *light, struct Vec2 *point, struct Vec2 *mario)
{
    s32 centreX = mario->x + light->offset.x;
    s32 centreY = mario->y + light->offset.y;
    s32 dx = point->x - centreX;
    s32 dy = point->y - centreY;
    s32 radius;
    s32 dist;

    dist = SQRT(dx * dx + dy * dy);
    radius = light->scale / 256 * light->radius;
    radius = radius * 3 / 4;
    if (dist < radius)
        return 1;
    return 0;
}

/* Puts the light with a radius around a point of the screen, seen from Mario. */
void cart_light_set(struct CartLight *light, struct Vec2 *centre, struct Vec2 *mario, s32 radius)
{
    light->radius = radius;
    light->offset = *mario;
    light->offset.x = centre->x - light->offset.x;
    light->offset.y = centre->y - light->offset.y;
    cart_light_build_rows(light, mario);
    cart_light_turn_on(light);
    cart_light_allow_change(light, 1);
}

struct Vec2 *cart_light_get_offset(struct CartLight *light)
{
    return &light->offset;
}

/* Only moves the light with the D-pad. */
void cart_light_move_by_keys(struct CartLight *light)
{
    light_move_by_keys(light);
}

/* Destructor. flags bit 0: free its memory too (so in the others below). */
void cart_light_destroy(struct CartLight *light, u32 flags)
{
    if (light->sprite != NULL)
        sprite_delete(light->sprite);
    if (light->rows != NULL)
        heap_delete_array(light->rows);
    if (flags & 1)
        heap_delete(light);
}
