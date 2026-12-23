/* An earlier version of the mine cart game that nothing starts: its light, a picture on BG2. */

#include "global.h"
#include "gfx/sprite_alloc.h"
#include "minigame/old_cart_game.h"
#include "minigame/old_cart_light.h"
#include "struct/cart_mode.h"
#include "struct/cart_obj.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/vec.h"
#include "system/heap.h"
#include "system/ram_routines.h"

struct Sprite;

#define OLD_CART_LIGHT_GROWING 4 /* scale grows towards targetScale, else it shrinks */

/* The light is on and full size; the picture is blended by the shade of the game mode. */
struct OldCartLight *old_cart_light_init(struct OldCartLight *light)
{
    struct OldCartLine *lines;
    s32 i;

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
    light->targetScale = light->scale;

    lines = light->lines;
    for (i = 0; i < SCREEN_HEIGHT; i++)
    {
        lines[i].scrollX = 0;
        lines[i].scrollY = i;
        if (gCartMode.shade > 1)
        {
            /* darker away from the middle line */
            s32 dist = i - SCREEN_HEIGHT / 2;

            if (dist < 0)
                dist = -dist;
            lines[i].blend = BLDALPHA_BLEND(16, 16 - dist / 5);
        }
        else if (gCartMode.shade == 1)
        {
            s32 fade = gCartMode.alpha;

            lines[i].blend = BLDALPHA_BLEND(fade, 16 - fade);
        }
        else
        {
            lines[i].blend = 0;
        }
    }
    return light;
}

/* The light moves 4 pixels a frame with the D-pad. */
void old_cart_light_move_by_keys(struct OldCartLight *light)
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

/* The light gets weaker all the time unless a battery is filling it up. */
void old_cart_light_update(struct OldCartLight *light, u8 enable)
{
    old_cart_light_move_by_keys(light);
    if (light->flags & OLD_CART_LIGHT_ON && enable)
    {
        if (light->flags & OLD_CART_LIGHT_GROWING)
        {
            light->scale += light->scaleStep;
            if (light->scale >= light->targetScale)
            {
                light->scale = light->targetScale;
                light->flags &= ~OLD_CART_LIGHT_GROWING;
            }
        }
        else
        {
            light->scale -= 0x20;
            if (light->scale < 0)
                light->scale = 0;
        }
    }
}

/* Keeps the light on the screen, wobbles it for a while after a landing, and places it at its offset from
 * Mario. */
void old_cart_light_follow_mario(struct OldCartLight *light, struct Vec2 *target)
{
    s32 x = light->offset.x + target->x;
    s32 y = light->offset.y + target->y;
    s32 wobble;

    if (x > PIXELS(SCREEN_WIDTH))
        light->offset.x = PIXELS(SCREEN_WIDTH) - target->x;
    else if (x < 0)
        light->offset.x = -target->x;
    if (y > PIXELS(SCREEN_HEIGHT))
        light->offset.y = PIXELS(SCREEN_HEIGHT) - target->y;
    else if (y < 0)
        light->offset.y = -target->y;
    if (light->wobblePhase > 0)
    {
        light->wobblePhase += 12;
        if (light->wobblePhase > 0xFF)
            light->wobblePhase = 0;
        wobble = gCosineTable[(u8)light->wobblePhase] / 64 * 3;
        light->lastWobbleY = wobble;
        light->wobbleY = wobble;
        light->offset.x += light->wobbleX;
        light->offset.y += light->wobbleY;
    }
    light->scroll.x = -(target->x + light->offset.x);
    light->scroll.y = -(target->y + light->offset.y);
    if (REG_VCOUNT >= SCREEN_HEIGHT)
        old_cart_light_build_rows(light, target);
}

/* Scrolls every line of BG2 so that the round picture gets the radius of the light and lies at its centre. */
void old_cart_light_build_rows(struct OldCartLight *light, struct Vec2 *pos)
{
    s32 cx = (pos->x + light->offset.x) >> 8;
    s32 cy = (pos->y + light->offset.y) >> 8;
    s32 r = (light->radius * (light->scale / 256)) / 256;
    s32 i;
    struct OldCartLine *lines = light->lines;

    for (i = 0; i < SCREEN_HEIGHT; i++)
    {
        if (i < cy - r || i > cy + r)
        {
            lines[i].scrollX = 0;
            lines[i].scrollY = 128 - i;
        }
        else
        {
            s32 dy = i - cy;
            s32 halfWidth = SQRT(r * r - dy * dy);

            lines[i].scrollX = 128 - cx;
            lines[i].scrollY = halfWidth - i;
        }
    }
}

void old_cart_light_set_radius(struct OldCartLight *light, s32 radius)
{
    light->radius = radius;
}

/* Lets the light grow for ten frames. */
void old_cart_light_grow_to(struct OldCartLight *light, s32 scale)
{
    light->flags |= OLD_CART_LIGHT_GROWING;
    light->targetScale = scale;
    light->scaleStep = (scale - light->scale) / 10;
}

void old_cart_light_build_rows_at_origin(struct OldCartLight *light)
{
    struct Vec2 origin;

    origin.x = origin.y = 0;
    old_cart_light_build_rows(light, &origin);
}

void old_cart_light_turn_off(struct OldCartLight *light)
{
    light->flags &= ~OLD_CART_LIGHT_ON;
}

void old_cart_light_turn_on(struct OldCartLight *light)
{
    light->flags |= OLD_CART_LIGHT_ON;
}

void old_cart_light_start_wobble(struct OldCartLight *light, s32 step)
{
    light->wobblePhase = 1;
    light->wobbleY = step;
}

/* Whether something is in the light: at most three quarters of its radius from its centre. */
s32 old_cart_light_hits(struct OldCartLight *light, struct Vec2 *target, struct Vec2 *origin)
{
    s32 originX;
    s32 originY;
    s32 dx;
    s32 dy;
    s32 radius;
    s32 dist;
    s32 *factor;

    originX = origin->x + light->offset.x;
    originY = origin->y + light->offset.y;
    dx = target->x - originX;
    dy = target->y - originY;
    dist = SQRT(dx * dx + dy * dy);
    factor = &light->radius;
    radius = light->scale / 256 * *factor;
    radius = (radius * 3) / 4;
    if (dist < radius)
        return 1;
    return 0;
}

/* Puts the light on `target`, with Mario at `anchor`. */
void old_cart_light_set(struct OldCartLight *light, struct Vec2 *target, struct Vec2 *anchor, s32 zoom)
{
    light->radius = zoom;
    light->offset = *anchor;
    light->offset.x = target->x - light->offset.x;
    light->offset.y = target->y - light->offset.y;
    old_cart_light_build_rows(light, anchor);
    old_cart_light_turn_on(light);
}

void old_cart_light_nop(void)
{
}

void old_cart_light_destroy(struct OldCartLight *light, u32 flags)
{
    if (light->sprite != NULL)
        sprite_delete(light->sprite);
    if (flags & 1)
        heap_delete(light);
}
