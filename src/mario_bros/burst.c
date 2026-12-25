/* A flash and four little stars that fly apart: two players have run into each other, or one has kicked
 * something. */

#include "mario_bros/burst.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/main.h"
#include "mario_bros/screen_util.h"

#define BURSTS_MAX  8
#define STAR_TILE   0x24F
#define STAR_BRAKE  0x60
#define STAR_FRAMES 10

/* Two things have touched each other: the burst begins near the left and the upper one of the two points. */
void mb_burst_spawn(s32 x, s32 y, s32 otherX, s32 otherY)
{
    s32 burstX;
    s32 burstY;
    u16 index;
    struct MbBurstWork *work;
    s32 *starX;
    s32 *starY;
    s32 *starVx;
    s32 *starVy;

    burstX = x - otherX;
    if (burstX >= 0)
        burstX = x - burstX + 0x400;
    else
        burstX = otherX + burstX - 0x200;

    burstY = y - otherY;
    if (burstY >= 0)
        burstY = y - burstY;
    else
        burstY = burstY + otherY;

    burstY -= 0x800;
    index = mb_effect_spawn(EFFECT_BURST, burstX, burstY);
    if (index == NO_EFFECT)
        return;

    if (gMb.game->burstCount >= BURSTS_MAX)
    {
        mb_effect_remove(gMb.effects[index]);
        return;
    }

    /* Counted only on a console without the cartridge, but mb_burst_fly subtracts always. */
    if (gMbNoCartridge == true)
        gMb.game->burstCount++;

    work = mb_heap_alloc(&gMb.heap, sizeof(struct MbBurstWork));
    gMb.effects[index]->work.burst = work;
    starX = work->x;

    starY = work->y;
    starVx = work->vx;
    starVy = work->vy;
    for (index = 0; index < BURST_STARS; index++)
    {
        starX[index] = 0;
        starY[index] = 0;
        starVx[index] = gBurstVelocity[index][gMb.random[1] & 3].x;
        starVy[index] = gBurstVelocity[index][gMb.random[2] & 3].y;
        mb_rand_step();
    }

    work->count = BURST_STARS;
}

void mb_burst_flash(struct MbEffect *effect)
{
    u8 frame = effect->frame;
    u8 picture = effect->picture;
    struct MbSprite sprite;

    frame++;
    if (frame > 3)
    {
        frame = 0;
        picture++;
    }

    effect->frame = frame;
    effect->picture = picture;

    sprite.x = (effect->x >> 8) - gMb.scroll[1].x;
    sprite.y = (effect->y >> 8) - gMb.scroll[1].y;
    sprite.hFlip = false;
    sprite.vFlip = false;
    sprite.palette = 8;
    sprite.tile = gBurstFlashTiles[picture];
    sprite.priority = 0;
    sprite.objMode = 1;
    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.size = 1;

    gMb.game->drawSprite(&sprite);

    if (picture > 1)
        effect->phase++;
}

void mb_burst_draw_star(s32 x, s32 y)
{
    struct MbSprite sprite;

    sprite.x = x;
    sprite.y = y;
    sprite.hFlip = false;
    sprite.vFlip = false;

    sprite.palette = 10;
    sprite.tile = STAR_TILE;
    sprite.priority = 10; /* only two bits of it count: 2 */
    sprite.objMode = 1;
    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.size = 0;

    gMb.game->drawSprite(&sprite);
}

/* The stars become slower and disappear. */
void mb_burst_fly(struct MbEffect *effect)
{
    struct MbBurstWork *work = effect->work.burst;
    s32 x = (effect->x >> 8) - gMb.scroll[1].x;
    s32 y = (effect->y >> 8) - gMb.scroll[1].y;
    u16 timer = effect->timer;
    u8 count = work->count;
    s32 *starX = work->x;
    s32 *starY = work->y;
    s32 *starVx = work->vx;
    s32 *starVy = work->vy;
    u8 i;

    for (i = 0; i < count; i++)
    {
        if (!gMb.game->frozen)
        {
            starX[i] += starVx[i];
            starY[i] += starVy[i];
        }

        mb_burst_draw_star((starX[i] >> 8) + x, (starY[i] >> 8) + y);

        if (!gMb.game->frozen)
        {
            if (starVx[i] != 0)
            {
                if (starVx[i] > 0)
                {
                    starVx[i] -= STAR_BRAKE;
                    if (starVx[i] < 0)
                        starVx[i] = 0;
                }
                else
                {
                    starVx[i] += STAR_BRAKE;
                    if (starVx[i] > 0)
                        starVx[i] = 0;
                }
            }

            if (starVy[i] != 0)
            {
                if (starVy[i] > 0)
                {
                    starVy[i] -= STAR_BRAKE;
                    if (starVy[i] < 0)
                        starVy[i] = 0;
                }
                else
                {
                    starVy[i] += STAR_BRAKE;
                    if (starVy[i] > 0)
                        starVy[i] = 0;
                }
            }
        }
    }

    if (!gMb.game->frozen)
    {
        timer++;
        effect->timer = timer;
        if (timer >= STAR_FRAMES)
        {
            mb_effect_remove(effect);
            gMb.game->burstCount--;
            if (gMb.game->burstCount < 0)
                gMb.game->burstCount = 0;
        }
    }
}

/* EFFECT_BURST */
void mb_burst_update(struct MbEffect *effect)
{
    gBurstHandlers[effect->phase](effect);
}
