/* The water splashes up where somebody has fallen out of the field, and a coin comes out of a pipe for an
 * enemy. */

#include "mario_bros/splash.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/main.h"

#define SPLASH_COINS_MAX 4 /* in a battle */

#include "data/mario_bros/splash/gSplashSprites_refs.inc"

/* upwards; from the upper edge downwards */
const struct MbOam *const gSplashSprites[2 * SPLASH_PICTURES] = {
#include "data/mario_bros/splash/gSplashSprites.inc"
};

/* how long each picture stays */
const u8 gSplashFrames[10] = {
#include "data/mario_bros/splash/gSplashFrames.inc"
};

/* MbEffect.phase */
MbEffectFn *const gSplashHandlers[2] = {
#include "data/mario_bros/splash/gSplashHandlers.inc"
};

void mb_splash_start(struct MbEffect *effect)
{
    effect->y = 480 << 8;
    effect->palette = 12;
    effect->priority = 2;
    effect->phase++;
}

/* A splash: it plays its pictures, then a coin comes out, unless the effect has noCoin. Then the splash is
 * removed. */
void mb_splash_spray(struct MbEffect *effect)
{
    u8 picture = effect->picture;
    u8 frame = effect->frame;
    u8 frames[10];
    struct MbOam *oam;

    memcpy(frames, gSplashFrames, sizeof(frames));

    /* the pictures move on only while the game is not frozen */
    if (!gMb.game->frozen)
    {
        frame++;
        if (frame >= frames[picture])
        {
            frame = 0;

            picture++;
            if (picture >= SPLASH_PICTURES)
            {
                if (!effect->noCoin)
                {
                    /* the coin comes out of the splash */
                    u16 index = mb_actor_spawn(ACTOR_COIN, 0, 0);

                    /* the classic game takes the direction from the splash, the others from the frame
                     * counter */
                    if (gMbGameKind == GAME_CLASSIC)
                        gMb.actors[index]->goesRight = effect->fromRight ^ 1;
                    else
                        gMb.actors[index]->goesRight = gMb.frameCounter & 1;

                    /* in the battle game only a few coins may be out; an extra one is removed */
                    if (gMbGameKind == GAME_BATTLE)
                    {
                        if (gMb.actorsOut >= SPLASH_COINS_MAX)
                            mb_actor_remove(gMb.actors[index]);
                        else
                            gMb.actorsOut++;
                    }
                }

                /* the splash is done */
                mb_effect_remove(effect);
                return;
            }

            /* the next picture of the splash */
            effect->picture = picture;
        }

        effect->frame = frame;
    }

    /* the picture is drawn, moved with the scrolling */
    mb_sprite_add_list(gSplashSprites[picture + effect->tile], (effect->x >> 8) - gMb.scroll[1].x,
                       (effect->y >> 8) - gMb.scroll[1].y);

    /* Matrix 31, with which the sprites are drawn */
    oam = &gMb.oam[124];
    oam->affineParam = 0x80;
    oam = &gMb.oam[127];
    oam->affineParam = 0x80;
}

/* EFFECT_SPLASH */
void mb_splash_update(struct MbEffect *effect)
{
    gSplashHandlers[effect->phase](effect);
}
