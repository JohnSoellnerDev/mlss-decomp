/* Bowser in the battle and the flame that he breathes. He walks to and fro on his floor and breathes fire at
 * both ends. A hit from below or the POW block only throws him up, and a player with a star stops him. */

#include "mario_bros/bowser.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/enemy.h"
#include "mario_bros/game.h"
#include "mario_bros/heap.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/song.h"
#include "mario_bros/sprite.h"
#include "mario_bros/sprite_list.h"

#define BOWSER_GRAVITY 0x18
#define BOWSER_MIN_X   (68 << 8)
#define BOWSER_MAX_X   (172 << 8)

/* ==========================================================================
 * Bowser: hops, bumps and the POW block
 * ========================================================================== */

/* to the left and to the right */
const s32 gBowserVx[2] = {
#include "data/mario_bros/bowser/gBowserVx.inc"
};

const u16 gBowserStepTimes[4] = {
#include "data/mario_bros/bowser/gBowserStepTimes.inc"
};

#include "data/mario_bros/bowser/gBowserFrames_refs.inc"

const struct MbSpritePart *const gBowserFrames[BOWSER_FRAME_COUNT] = {
#include "data/mario_bros/bowser/gBowserFrames.inc"
};

MbActorFn *const gBowserStateTable[6] = {
#include "data/mario_bros/bowser/gBowserStateTable.inc"
};

/* enum MbBowserState */
MbActorFn *const gBowserAnimTable[6] = {
#include "data/mario_bros/bowser/gBowserAnimTable.inc"
};

#include "data/mario_bros/bowser/gFlameFrames_refs.inc"

const struct MbSpritePart *const gFlameFrames[2 * FLAME_FRAMES + 1] = {
#include "data/mario_bros/bowser/gFlameFrames.inc"
};

/* boxX, boxW, boxY, boxH */
const u8 gFlameBoxes[2 * FLAME_FRAMES + 1][4] = {
#include "data/mario_bros/bowser/gFlameBoxes.inc"
};

MbActorFn *const gFlameStateTable[2] = {
#include "data/mario_bros/bowser/gFlameStateTable.inc"
};

void mb_bowser_set_speed(struct MbActor *actor)
{
    u8 goesRight = actor->goesRight;

    actor->vx = gBowserVx[goesRight];
}

/* A hit from below throws him up. When it was not in the middle below him, it also pushes him to the side. */
void mb_bowser_hop(struct MbActor *actor, u8 cell)
{
    if (cell >= CELL_BUMP_LEFT && cell <= CELL_BUMP_LEFT + 1)
    {
        actor->vx = -0x40;
        actor->tile = BOWSER_FRAME_THROWN + 1;
    }
    else if (cell >= CELL_BUMP_RIGHT && cell <= CELL_BUMP_RIGHT + 1)
    {
        actor->vx = 0x40;
        actor->tile = BOWSER_FRAME_THROWN;
    }
    else
    {
        actor->vx = 0;
        actor->tile = actor->hFlip + BOWSER_FRAME_THROWN;
    }

    actor->vy = -0x200;
    actor->inAir = true;
    actor->timer = 0;
    actor->frame = 0;
    actor->frameTimer = 0;
    actor->state = BOWSER_THROWN;
    m4a_song_start(SONG_BOWSER);
}

void mb_bowser_on_bump(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;

    y = (y >> 8) + 32;
    x = (x >> 8) + 19 - actor->hFlip * 6;
    mb_bowser_hop(actor, gMb.game->tileKindAt(x, y));
}

void mb_bowser_on_pow(struct MbActor *actor)
{
    if (actor->state == BOWSER_BREATHE_FIRE)
    {
        u16 flame = actor->work.bowser->flame;

        if (flame != NO_ACTOR && gMb.actorKinds[flame] == ACTOR_FLAME)
            mb_actor_remove(gMb.actors[flame]);
    }

    actor->vx = 0;
    actor->vy = -0x200;
    actor->inAir = true;
    actor->timer = 0;
    actor->tile = actor->hFlip + BOWSER_FRAME_THROWN;
    actor->frame = 0;
    actor->frameTimer = 0;
    actor->state = BOWSER_THROWN;
    m4a_song_start(SONG_BUMP);
}

/* ==========================================================================
 * Bowser on the ground: landing and falling
 * ========================================================================== */

/* What is below him: air, a floor that is just hit from below, or a floor on which he stands. After a throw
 * he bounces. */
void mb_bowser_land(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    u8 cell;

    /* the point under his feet: 31 pixels below his position */
    y += 31 << 8;

    /* the point under his feet: 19 pixels from his left side, 6 less when he is flipped */
    x = (x >> 8) + 19 - actor->hFlip * 6;
    cell = gMb.game->tileKindAt(x, y >> 8);

    /* air or background: nothing under him, so he is in the air */
    if (cell >= CELL_BACKGROUND && cell <= CELL_BACKGROUND_LAST)
    {
        actor->inAir = true;
        return;
    }

    if (cell == CELL_AIR)
    {
        actor->inAir = true;
        return;
    }

    /* a floor that was just hit from below throws him up */
    if (cell >= CELL_BUMP_LEFT && cell <= CELL_BUMP_RIGHT + 1)
    {
        /* bumped while breathing fire: his flame goes out */
        if (actor->state == BOWSER_BREATHE_FIRE)
        {
            u16 flame = actor->work.bowser->flame;

            if (flame != NO_ACTOR && gMb.actorKinds[flame] == ACTOR_FLAME)
                mb_actor_remove(gMb.actors[flame]);
        }

        mb_bowser_hop(actor, cell);
        return;
    }

    /* on a floor he is lifted out of it, so that he stands on top */
    mb_actor_lift_out(actor, x, y, cell);

    /* thrown: he bounces, with half the speed each time */
    if (actor->state == BOWSER_THROWN)
    {
        s32 vy;

        vy = actor->vy >> 1;

        /* the bounce is too small: he lands and stops */
        if (vy < BOWSER_GRAVITY)
        {
            actor->inAir = false;
            actor->vy = 0;
        }
        else
        {
            actor->vy = -vy;
        }
    }
    else
    {
        /* on the ground again he rests for 30 frames */
        if (actor->inAir)
        {
            actor->frameTimer = 0;
            actor->state = BOWSER_REST;
            actor->timer = 30;
        }

        actor->inAir = false;
        actor->vy = 0;
    }
}

/* ==========================================================================
 * Bowser's states: walking, resting and breathing fire
 * ========================================================================== */

/* BOWSER_SETUP */
void mb_bowser_setup(struct MbActor *actor)
{
    u8 goesRight;

    /* his work area is made once and kept */
    if (!actor->work.bowser)
        actor->work.bowser = mb_heap_alloc(&gMb.heap, sizeof(struct MbBowserWork));

    actor->anger = 0;
    goesRight = gMb.frameCounter;
    goesRight &= 1;
    actor->goesRight = goesRight;
    actor->hFlip = goesRight;

    /* he starts near the middle of the field */
    actor->x = 120 << 8;
    actor->y = (361 << 8) - 1;
    mb_bowser_set_speed(actor);
    actor->vy = 0;

    actor->boxX = 16;
    actor->boxY = 16;
    actor->boxW = 8;
    actor->boxH = 12;
    actor->untouchable = false;
    actor->work.bowser->unused0 = 1;
    actor->work.bowser->unused2 = 3;
    actor->tile = actor->hFlip * 4 + BOWSER_FRAME_WALK + 1;
    actor->frame = 0;

    actor->palette = 10;
    actor->priority = 2;
    actor->tauntState = BOWSER_WALK;
    actor->kickedState = BOWSER_KICKED;
    actor->onBump = mb_bowser_on_bump;
    actor->onPow = mb_bowser_on_pow;
    actor->onLastOne = mb_actor_no_step;
    actor->work.bowser->flame = NO_ACTOR;
    actor->state++;
}

/* BOWSER_WALK: mb_bowser_animate_walk moves him. At the end of his way he turns round and breathes fire. */
void mb_bowser_walk(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    s32 vx = actor->vx;
    s32 vy = actor->vy;
    u8 goesRight;

    vy += BOWSER_GRAVITY;
    y += vy;

    goesRight = actor->goesRight;
    if ((x <= BOWSER_MIN_X && !goesRight) || (x >= BOWSER_MAX_X && goesRight))
    {
        vx = -vx;
        goesRight ^= 1;
        actor->goesRight = goesRight;
        actor->hFlip = goesRight;
        actor->tile = actor->hFlip * 4 + BOWSER_FRAME_WALK + 3;
        actor->timer = 180;
        actor->state = BOWSER_BREATHE_FIRE;
    }

    actor->x = x;
    actor->y = y;
    actor->vx = vx;
    actor->vy = vy;
    mb_bowser_land(actor);
}

/* BOWSER_THROWN */
void mb_bowser_thrown(struct MbActor *actor)
{
    s32 x = actor->x;
    s32 y = actor->y;
    s32 vx = actor->vx;
    s32 vy = actor->vy;

    vy += BOWSER_GRAVITY;
    x = mb_wrap_x(x, vx);
    y += vy;
    actor->x = x;
    actor->y = y;
    actor->vx = vx;
    actor->vy = vy;
    mb_bowser_land(actor);

    if (!actor->inAir)
    {
        actor->timer = 30;
        actor->state++;
    }
}

/* BOWSER_REST */
void mb_bowser_rest(struct MbActor *actor)
{
    actor->timer--;

    if (actor->timer == 0)
    {
        mb_bowser_set_speed(actor);
        actor->tile = actor->hFlip * 4 + BOWSER_FRAME_WALK;
        actor->frame = 0;
        actor->frameTimer = 0;
        actor->state = BOWSER_WALK;
    }
}

/* BOWSER_BREATHE_FIRE: the flame comes after one second and has gone when he walks on. */
void mb_bowser_breathe_fire(struct MbActor *actor)
{
    s32 vy = actor->vy;
    u16 timer = actor->timer;

    timer--;
    actor->timer = timer;

    if (timer == 120)
    {
        u16 index;
        struct MbActor *flame;

        /* the flame starts in front of him, to the right or to the left */
        if (actor->goesRight)
            index = mb_actor_spawn(ACTOR_FLAME, actor->x + (32 << 8), actor->y);
        else
            index = mb_actor_spawn(ACTOR_FLAME, actor->x - (48 << 8), actor->y);

        flame = gMb.actors[index];
        flame->goesRight = actor->goesRight;
        actor->work.bowser->flame = index;
    }

    /* the breath is over: he walks on, with one step first */
    if (timer == 0)
    {
        actor->work.bowser->flame = NO_ACTOR;
        actor->tile = actor->hFlip * 4 + BOWSER_FRAME_WALK;
        actor->frame = 0;
        actor->frameTimer = 0;
        actor->state = BOWSER_WALK;
        actor->x += actor->vx;
    }

    /* while he breathes he still falls and lands on the floor */
    vy += BOWSER_GRAVITY;
    actor->y += vy;
    actor->vy = vy;
    mb_bowser_land(actor);
}

/* BOWSER_KICKED: nobody sets the timer before. He walks when the star meets him, then it is 0 and runs
 * through all of its 65536 values first. */
void mb_bowser_kicked(struct MbActor *actor)
{
    actor->timer--;

    if (actor->timer == 0)
    {
        mb_bowser_set_speed(actor);
        actor->untouchable = false;
        actor->tile = actor->hFlip * 4 + BOWSER_FRAME_WALK;
        actor->frame = 0;
        actor->frameTimer = 0;
        actor->state = BOWSER_WALK;
    }
}

/* With every second frame he takes a step of six pixels. */
void mb_bowser_animate_walk(struct MbActor *actor)
{
    u8 frame = actor->frame;
    u8 frameTimer = actor->frameTimer;

    if (actor->inAir)
    {
        actor->tile = BOWSER_FRAME_THROWN + 1 - actor->goesRight;
        return;
    }

    frameTimer++;
    if (frameTimer >= gBowserStepTimes[frame])
    {
        frameTimer = 0;
        frame++;
        frame &= 3;
        actor->tile = frame + (actor->hFlip * 4 + BOWSER_FRAME_WALK);

        if (!(frame & 1))
            actor->x += actor->vx;
    }

    actor->frame = frame;
    actor->frameTimer = frameTimer;
}

void mb_bowser_animate_kicked(struct MbActor *actor)
{
    u8 frame = actor->frame;
    u8 frameTimer = actor->frameTimer;

    frameTimer++;
    if (frameTimer >= 20)
    {
        frameTimer = 0;
        frame ^= 1;
    }

    actor->tile = frame + BOWSER_FRAME_THROWN;
    actor->frame = frame;
    actor->frameTimer = frameTimer;
}

/* ==========================================================================
 * Drawing Bowser and his touch box
 * ========================================================================== */

/* Puts the parts of Bowser's picture into the OAM. Nothing is drawn while he is far above or below the
 * screen, and a part beyond the sides is skipped. */
void mb_bowser_draw(struct MbActor *actor)
{
    s32 y = (actor->y >> 8) - gMb.scroll[1].y;
    const struct MbSpritePart *part;

    if (y < -32 || y > 160)
        return;

    /* each part of his frame, until the end marker */
    for (part = gBowserFrames[actor->tile]; part->end != SPRITE_PART_END; part++)
    {
        s32 x = actor->x + (part->x << 8);

        x = mb_screen_x(x);

        /* a part beyond the sides of the screen takes no entry */
        if (x >= -32 && x <= 240)
        {
            /* the next free OAM entry is used for this part */
            struct MbOam *oam = &gMb.oam[gMb.oamCount++];

            /* the part's place, shape, picture and flips are copied from the frame */
            oam->y = part->y + y;
            oam->shape = part->shape;
            oam->bpp = 0;
            oam->mosaic = 0;
            oam->objMode = actor->objMode;
            oam->affineMode = 0;

            oam->x = x;
            oam->size = part->size;
            oam->vFlip = actor->vFlip;
            oam->hFlip = part->hFlip;
            oam->matrixNum = 0;
            oam->tile = part->tile;
            oam->palette = actor->palette;
            oam->priority = actor->priority;
        }
    }
}

/* On a console without a cartridge his touch box depends on what he does. */
void mb_bowser_update(struct MbActor *actor)
{
    if (!gMb.game->frozen)
    {
        if (gMbNoCartridge == true)
        {
            if (actor->state == BOWSER_WALK)
            {
                actor->boxX = 16;
                actor->boxW = 15;
            }
            else if (actor->state == BOWSER_BREATHE_FIRE)
            {
                actor->boxX = 20;
                actor->boxW = 15;
            }
            else
            {
                actor->boxX = 12;
                actor->boxW = 11;
            }
        }

        /* his state does its step */
        gBowserStateTable[actor->state](actor);

        /* he stays between the left and right limits of the field */
        if (actor->x < BOWSER_MIN_X)
            actor->x = BOWSER_MIN_X;
        else if (actor->x > BOWSER_MAX_X)
            actor->x = BOWSER_MAX_X;

        /* then the picture of his state */
        gBowserAnimTable[actor->state](actor);
    }

    if (actor->tile != BOWSER_FRAME_NONE)
        mb_bowser_draw(actor);
}

/* ==========================================================================
 * The flame that Bowser breathes
 * ========================================================================== */

/* FLAME_SETUP */
void mb_flame_setup(struct MbActor *actor)
{
    actor->y += 8 << 8;
    actor->boxX = 24;
    actor->boxY = 16;
    actor->boxW = 20;
    actor->boxH = 4;
    actor->untouchable = true;

    actor->tile = actor->goesRight * FLAME_FRAMES + 1;
    actor->frame = 0;
    actor->frameTimer = 0;
    actor->palette = 4;
    actor->priority = 2;
    actor->hFlip = actor->goesRight;
    actor->tauntState = FLAME_BURN;
    actor->kickedState = FLAME_BURN;

    actor->onBump = mb_actor_no_step;
    actor->onPow = mb_actor_no_step;
    actor->onLastOne = mb_actor_no_step;
    actor->timer = 0;
    actor->state++;
    m4a_song_start(SONG_FLAME);
}

/* FLAME_BURN: it hurts only while it is large. */
void mb_flame_burn(struct MbActor *actor)
{
    u32 frameTimer = actor->frameTimer;

    frameTimer++;
    if ((frameTimer & 3) == 0)
        actor->tile++;

    if (frameTimer == 8)
        actor->untouchable = false;
    else if (frameTimer == 48)
        actor->untouchable = true;

    if (frameTimer >= 4 * FLAME_FRAMES)
        mb_actor_remove(actor);
    else
        actor->frameTimer = frameTimer;
}

/* Unlike with Bowser, a sprite beyond the left or right border still takes an entry of gMb.oam. */
void mb_flame_draw(struct MbActor *actor)
{
    s32 y = (actor->y >> 8) - gMb.scroll[1].y;
    const struct MbSpritePart *part;

    /* without the cartridge the flame's touch box comes from its picture */
    if (gMbNoCartridge == true)
    {
        actor->boxX = gFlameBoxes[actor->tile][0];
        actor->boxW = gFlameBoxes[actor->tile][1];
        actor->boxY = gFlameBoxes[actor->tile][2];
        actor->boxH = gFlameBoxes[actor->tile][3];
    }

    /* a flame above or below the screen is not drawn */
    if (y < -32 || y > 160)
        return;

    for (part = gFlameFrames[actor->tile]; part->end != SPRITE_PART_END; part++)
    {
        /* each part of the picture takes the next OAM entry */
        struct MbOam *oam = &gMb.oam[gMb.oamCount++];
        s32 x = actor->x + (part->x << 8);

        x = mb_screen_x(x);
        if (x >= -32 && x <= 240)
        {
            oam->y = part->y + y;
            oam->shape = part->shape;
            oam->bpp = 0;
            oam->mosaic = 0;
            oam->objMode = actor->objMode;
            oam->affineMode = 0;

            oam->x = x;
            oam->size = part->size;
            oam->vFlip = actor->vFlip;
            oam->hFlip = part->hFlip;
            oam->matrixNum = 0;
            oam->tile = part->tile;
            oam->palette = actor->palette;
            oam->priority = actor->priority;
        }
    }
}

void mb_flame_update(struct MbActor *actor)
{
    if (!gMb.game->frozen)
        gFlameStateTable[actor->state](actor);
    if (actor->tile != 0)
        mb_flame_draw(actor);
}
