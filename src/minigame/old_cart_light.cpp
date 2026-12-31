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
OldCartLight::OldCartLight()
{
    struct OldCartLine *lines;
    s32 i;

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
    targetScale = scale;

    lines = this->lines;
    for (i = 0; i < SCREEN_HEIGHT; i++)
    {
        lines[i].scrollX = 0;
        lines[i].scrollY = i;

        if (gCartMode.shade > 1)
        {
            /* darker away from the middle line */
            s32 dist = i - SCREEN_HEIGHT / 2;

            dist = abs(dist);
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
}

/* The light moves 4 pixels a frame with the D-pad. */
void OldCartLight::move_by_keys()
{
    if (gSys.keys[0].held & DPAD_RIGHT)
        offset.x += 4 * ONE_PIXEL;
    if (gSys.keys[0].held & DPAD_LEFT)
        offset.x -= 4 * ONE_PIXEL;
    if (gSys.keys[0].held & DPAD_DOWN)
        offset.y += 4 * ONE_PIXEL;
    if (gSys.keys[0].held & DPAD_UP)
        offset.y -= 4 * ONE_PIXEL;
}

/* The light gets weaker all the time unless a battery is filling it up. */
void OldCartLight::update(u8 enable)
{
    move_by_keys();
    if (flags & OLD_CART_LIGHT_ON && enable)
    {
        if (flags & OLD_CART_LIGHT_GROWING)
        {
            scale += scaleStep;
            if (scale >= targetScale)
            {
                scale = targetScale;
                flags &= ~OLD_CART_LIGHT_GROWING;
            }
        }
        else
        {
            scale -= 32;
            if (scale < 0)
                scale = 0;
        }
    }
}

/* Keeps the light on the screen, wobbles it for a while after a landing, and places it at its offset from
 * Mario. */
void OldCartLight::follow_mario(struct Vec2 *target)
{
    s32 x = offset.x + target->x;
    s32 y = offset.y + target->y;

    if (x > SCREEN_WIDTH * ONE_PIXEL)
        offset.x = SCREEN_WIDTH * ONE_PIXEL - target->x;
    else if (x < 0)
        offset.x = -target->x;

    if (y > SCREEN_HEIGHT * ONE_PIXEL)
        offset.y = SCREEN_HEIGHT * ONE_PIXEL - target->y;
    else if (y < 0)
        offset.y = -target->y;

    if (wobblePhase > 0)
    {
        wobblePhase += 12;
        if (wobblePhase >= 256)
            wobblePhase = 0;
        wobbleY = lastWobbleY = gCosineTable[wobblePhase & 0xFF] / 64 * 3;
        offset.x += wobbleX;
        offset.y += wobbleY;
    }

    scroll.x = -(target->x + offset.x);
    scroll.y = -(target->y + offset.y);
    if (REG_VCOUNT >= SCREEN_HEIGHT)
        build_rows(target);
}

/* Scrolls every line of BG2 so that the round picture gets the radius of the light and lies at its centre. */
void OldCartLight::build_rows(struct Vec2 *pos)
{
    s32 cx = (pos->x + offset.x) >> 8;
    s32 cy = (pos->y + offset.y) >> 8;
    s32 r = (radius * (scale / 256)) / 256;
    s32 i;
    struct OldCartLine *lines = this->lines;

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
            s32 halfWidth = gSqrt(r * r - dy * dy);

            lines[i].scrollX = 128 - cx;
            lines[i].scrollY = halfWidth - i;
        }
    }
}

OldCartLight::~OldCartLight()
{
    if (sprite != NULL)
        sprite_delete(sprite);
}

void old_cart_light_nop(void) {}

/* Puts the light on `target`, with Mario at `anchor`. */
void OldCartLight::set(struct Vec2 *target, struct Vec2 *anchor, s32 zoom)
{
    radius = zoom;
    offset = *anchor;
    offset.x = target->x - offset.x;
    offset.y = target->y - offset.y;
    build_rows(anchor);
    turn_on();
}

/* Whether something is in the light: at most three quarters of its radius from its centre. */
s32 OldCartLight::hits(struct Vec2 *target, struct Vec2 *origin)
{
    s32 x = origin->x + offset.x;
    s32 y = origin->y + offset.y;
    s32 dx = target->x - x;
    s32 dy = target->y - y;
    s32 dist = gSqrt(dx * dx + dy * dy);

    s32 radius = this->radius * (scale / 256);
    radius = radius * 3 / 4;

    if (dist < radius)
        return 1;
    return 0;
}

void OldCartLight::start_wobble(s32 step)
{
    wobblePhase = 1;
    wobbleY = step;
}

void OldCartLight::turn_on()
{
    flags |= OLD_CART_LIGHT_ON;
}

void OldCartLight::turn_off()
{
    flags &= ~OLD_CART_LIGHT_ON;
}

void OldCartLight::build_rows_at_origin()
{
    struct Vec2 origin;

    origin.x = origin.y = 0;
    build_rows(&origin);
}

/* Lets the light grow for ten frames. */
void OldCartLight::grow_to(s32 scale)
{
    flags |= OLD_CART_LIGHT_GROWING;
    targetScale = scale;
    scaleStep = (scale - this->scale) / 10;
}

void OldCartLight::set_radius(s32 radius)
{
    this->radius = radius;
}
