/* The icicles below the upper pipes: they grow, get loose and fall. A player who touches one in time breaks
 * it. */

#include "mario_bros/icicle.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/enemy.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/song.h"
#include "mario_bros/sprite_list.h"

#define ICICLE_LIST_END 7

/* how long the pictures of ICICLE_GROW stay */
const u8 gIcicleGrowFrames[6] = {
#include "data/mario_bros/icicle/gIcicleGrowFrames.inc"
};

#include "data/mario_bros/icicle/gIcicleSprites_refs.inc"

/* enum MbIciclePicture */
const struct MbIcicleSprite *const gIcicleSprites[9] = {
#include "data/mario_bros/icicle/gIcicleSprites.inc"
};

/* enum MbIcicleState */
MbActorFn *const gIcicleHandlers[6] = {
#include "data/mario_bros/icicle/gIcicleHandlers.inc"
};

/* The place is free for a time that depends on the last icicle; then the next one grows. */
void mb_icicle_rest(struct MbActor *actor)
{
    u8 random = gMb.frameCounter + (actor->x >> 8);
    u8 low = random >> 2;

    random <<= 6;
    actor->timer = random | low;
    actor->frame = ICICLE_HIDDEN;
    actor->state = ICICLE_REST;
}

/* ICICLE_START */
void mb_icicle_start(struct MbActor *actor)
{
    struct MbField *field = &gMb.scene->field;

    if (gMbGameKind == GAME_CLASSIC && gMb.game->targetsLeft == 0)
    {
        mb_actor_remove(actor);
    }
    else
    {
        u8 count;
        u8 place;

        /* the icicles take their places in turn; the count wraps at 32 */
        actor->vy = 0;
        count = field->icicleCount;
        place = gIciclePlaces[count];
        actor->x = gIcicleX[place] << 8;
        actor->y = gIcicleY[place] << 8;

        count++;
        count %= 32;
        field->icicleCount = count;

        /* the touch box of the icicle; it stays hidden until it grows */
        actor->boxX = 8;
        actor->boxY = 6;
        actor->boxW = 4;
        actor->boxH = 6;
        actor->untouchable = true;
        actor->onBack = false;
        actor->frame = ICICLE_HIDDEN;
        actor->frameTimer = 0;
        actor->palette = 13;
        actor->priority = 2;

        /* a caught player or a kick breaks it; a bump or a POW hit does nothing */
        actor->tauntState = ICICLE_BREAK;
        actor->kickedState = ICICLE_BREAK;
        actor->onBump = mb_actor_no_step;
        actor->onPow = mb_actor_no_step;
        actor->onLastOne = mb_actor_no_step;
        actor->state = ICICLE_GROW;
    }
}

/* ICICLE_GROW */
void mb_icicle_grow(struct MbActor *actor)
{
    u8 picture = actor->frame;
    u8 timer = actor->frameTimer;

    if (gMbGameKind == GAME_CLASSIC && gMb.game->targetsLeft == 0)
    {
        actor->state = ICICLE_BREAK;
        return;
    }

    timer++;
    if (timer >= gIcicleGrowFrames[picture])
    {
        timer = 0;
        picture++;
        if (picture > ICICLE_FALLS_1)
            actor->state = ICICLE_FALL;

        actor->frame = picture;
    }

    actor->frameTimer = timer;
    if (picture >= ICICLE_SMALL)
        actor->untouchable = false;

    if (picture == ICICLE_SMALL)
        actor->isThing = true;
    else
        actor->isThing = false;
}

/* ICICLE_FALL */
void mb_icicle_fall(struct MbActor *actor)
{
    s32 y = actor->y;
    s32 vy = actor->vy;
    u8 picture = actor->frame;
    u8 timer = actor->frameTimer;

    /* in a classic stage with no coins left, it breaks instead of falling */
    if (gMbGameKind == GAME_CLASSIC && gMb.game->targetsLeft == 0)
    {
        actor->state = ICICLE_BREAK;
        return;
    }

    /* it falls faster each step */
    vy += ENEMY_GRAVITY;
    y += vy;
    actor->y = y;
    actor->vy = vy;

    timer++;
    if (timer > 3)
    {
        timer = 0;
        picture++;
        if (picture > ICICLE_FALLS_2)
            picture = ICICLE_FALLS_1;
        actor->frame = picture;
    }

    actor->frameTimer = timer;

    /* at the bottom: a splash, then it breaks; the splash gives no coin */
    if (y > 496 << 8)
    {
        u16 index = mb_effect_spawn(EFFECT_SPLASH, actor->x, 0);

        if (index != NO_EFFECT)
            gMb.effects[index]->noCoin = true;

        mb_icicle_rest(actor);
        m4a_song_start(SONG_SPLASH);
    }
}

/* ICICLE_BREAK */
void mb_icicle_break(struct MbActor *actor)
{
    actor->untouchable = true;
    actor->frame = ICICLE_PIECES;
    actor->frameTimer = 0;
    actor->state = ICICLE_CRUMBLE;

    if (actor->isThing && (gMb.game->targetsLeft != 0 || gMbGameKind == GAME_BATTLE))
        m4a_song_start(SONG_ICICLE);
}

/* ICICLE_CRUMBLE */
void mb_icicle_crumble(struct MbActor *actor)
{
    u8 picture = actor->frame;
    u8 timer = actor->frameTimer;

    timer++;
    if (timer > 5)
    {
        timer = 0;

        picture++;
        if (picture > ICICLE_SPLINTERS)
        {
            mb_icicle_rest(actor);
            return;
        }

        actor->frame = picture;
    }

    actor->frameTimer = timer;
}

/* It trembles before it falls. */
void mb_icicle_draw(struct MbActor *actor)
{
    s32 y = (actor->y >> 8) - gMb.scroll[1].y;
    u8 picture = actor->frame;
    const struct MbIcicleSprite *list;
    s8 tremble;

    /* off the screen: nothing to draw */
    if (y < -16 || y > 160)
        return;

    tremble = 0;

    /* it shakes only while it grows and is loose */
    if (actor->state == ICICLE_GROW && picture >= ICICLE_LOOSE)
    {
        if (gMb.frameCounter & 8)
            tremble = 1;
        else
            tremble = -1;
    }

    /* each sprite of the picture, until the end mark */
    for (list = gIcicleSprites[picture]; list->end != ICICLE_LIST_END; list++)
    {
        s32 x = actor->x + (list->x << 8);

        /* the position on the screen */
        x = mb_screen_x(x);
        if (x >= -16 && x <= 240)
        {
            struct MbOam *oam = &gMb.oam[gMb.oamCount++];

            oam->y = list->y + y;
            oam->shape = list->shape;
            oam->bpp = 0;
            oam->mosaic = 0;
            oam->objMode = 0;
            oam->affineMode = 0;

            oam->x = x + tremble;
            oam->size = list->size;
            oam->vFlip = false;
            oam->hFlip = list->hFlip;
            oam->matrixNum = 0;
            oam->tile = list->tile;
            oam->palette = actor->palette;
            oam->priority = actor->priority;
        }
    }
}

/* ACTOR_ICICLE */
void mb_icicle_update(struct MbActor *actor)
{
    if (!gMb.game->frozen)
        gIcicleHandlers[actor->state](actor);
    if (actor->frame != ICICLE_HIDDEN)
        mb_icicle_draw(actor);
}
