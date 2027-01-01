/* The begin and the end of a game, the way to the next stage, and the parts of the playing field that move */

#include "agb/libagbsyscall.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/classic.h"
#include "mario_bros/enemy.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/player_setup.h"
#include "mario_bros/field_setup.h"
#include "mario_bros/screen_util.h"
#include "mario_bros/bonus_result.h"

#define LAVA_GLOW_TILES ((void *)(VRAM + 0x5A00)) /* changes on its own in the stages with lava */

#define LAST_SCENE           23
#define FIRST_REPEATED_SCENE 17 /* follows the last one */

/* MbMain.phase in the classic game: enum MbClassicPhase */
MbFn *const gClassicPhaseTable[] = {
#include "data/mario_bros/game/gClassicPhaseTable.inc"
};

/* steps of the animation for every MbFieldStyle */
const u8 gFieldAnimCounts[4] = {
#include "data/mario_bros/game/gFieldAnimCounts.inc"
};

/* frames */
const u8 gFieldAnimDurations[4][6] = {
#include "data/mario_bros/game/gFieldAnimDurations.inc"
};

/* of every picture in gFieldAnimTiles */
const u16 gFieldAnimPlaces[11] = {
#include "data/mario_bros/game/gFieldAnimPlaces.inc"
};

/* bytes */
const u16 gFieldAnimSizes[11] = {
#include "data/mario_bros/game/gFieldAnimSizes.inc"
};

const u8 gFieldAnimPictures[4][6] = {
#include "data/mario_bros/game/gFieldAnimPictures.inc"
};

/* where the tiles go, for every MbFieldStyle */
const u16 gFieldAnimVram[4] = {
#include "data/mario_bros/game/gFieldAnimVram.inc"
};

const u16 gLavaAnimPlaces[4] = {
#include "data/mario_bros/game/gLavaAnimPlaces.inc"
};

/* The game is over: the screen fades out, then the title screen follows. */
void mb_classic_end(void)
{
    mb_fade_to_stage(STAGE_TITLE);

    if (gMb.stage == STAGE_TITLE)
    {
        gMb.game->hasCoins = false;
        gMb.phase = 0;
        mb_game_free();

        if (gMb.topScore < gMb.highScore)
            gMb.topScore = gMb.highScore;
        if (gMb.topLevel < gMb.level)
            gMb.topLevel = gMb.level;
    }
    else if (gMb.bldy > 30)
    {
        gMb.soundPending = true;
        m4a_mplay_all_stop();
    }
}

void mb_classic_next_stage(void)
{
    u8 sceneNumber = gMb.game->sceneNumber;

    mb_fade_to_stage(gMb.stage);

    if (gMb.phase == CLASSIC_LOAD)
    {
        sceneNumber = gMb.game->sceneNumber + 1;
        if (sceneNumber > LAST_SCENE)
            sceneNumber = FIRST_REPEATED_SCENE;
        gMb.game->sceneNumber = sceneNumber;
        mb_actors_remove_all();
    }
    else
    {
        if (gMb.bldy == 30)
            m4a_mplay_all_stop();
        if (gMb.bldy == 31)
            gMb.soundPending = true;
    }
}

/* One frame of the classic game */
void mb_classic_step(void)
{
    gClassicPhaseTable[gMb.phase]();
}

/* The moving parts of the picture behind the field: new tiles for every step */
void mb_field_anim_step(void)
{
    u8 style = gMb.game->fieldStyle;

    /* the pipe style has no moving parts */
    if (style != FIELD_STYLE_PIPES)
    {
        u8 picture;
        u8 timer;
        u8 step;

        step = gMb.game->fieldAnimStep;

        timer = gMb.game->fieldAnimTimer;
        timer++;
        if (timer >= gFieldAnimDurations[style][step])
        {
            /* the step is over: the next picture is copied into VRAM, and the steps start again at the end */
            timer = 0;
            step++;
            if (step >= gFieldAnimCounts[style])
                step = 0;

            picture = gFieldAnimPictures[style][step];
            CpuFastCopy(&gFieldAnimTiles[gFieldAnimPlaces[picture]], (void *)(VRAM + gFieldAnimVram[style]),
                        gFieldAnimSizes[picture]);
        }

        gMb.game->fieldAnimTimer = timer;
        gMb.game->fieldAnimStep = step;

        /* the lava glows: every eighth frame the next of four glow pictures */
        if (style == FIELD_STYLE_LAVA && !(gMb.frameCounter & 7))
        {
            picture = (gMb.frameCounter & 0x18) >> 3;
            CpuFastCopy(&gFieldAnimTiles[gLavaAnimPlaces[picture]], LAVA_GLOW_TILES, 12 * TILE_SIZE_4BPP);
        }
    }
}

/* Prepares a new game. The game record is made if needed, and the scores, wins and the stage are reset. */
void mb_game_init(void)
{
    u8 i;

    if (gMb.game == NULL)
        gMb.game = mb_heap_alloc(&gMb.heap, sizeof(struct MbGame));

    /* nothing is shaken and the game is not paused */
    gMb.game->powShake = 0;
    gMb.palRequest = 0;
    gMb.pause = PAUSE_OFF;
    gMb.game->redrawPanel = false;
    gMb.game->unused28_7 = 0;
    gMb.game->unused29 = 0;

    /* the stage counters start at zero */
    gMb.game->targetsLeft = 0;
    gMb.game->sceneNumber = 0;
    gMb.game->timer = 0;
    gMb.level = 0;
    gMb.game->playerMax = 0;
    gMb.game->localPlayer = 0;

    /* the field tiles must be unpacked again */
    gMb.game->tilesLoaded = false;
    gMb.game->wins[0] = 0;
    gMb.game->wins[1] = 0;
    gMb.game->wins[2] = 0;
    gMb.game->wins[3] = 0;
    gMb.game->hasCoins = gMb.game->coinFrame = gMb.game->coinTimer = 0;
    gMb.game->waterFrame = gMb.game->waterTimer = 0;
    gMb.game->bonusCoins = 0;

    /* the routines are copied again for the next stage */
    gMb.game->findOverlap = NULL;
    gMb.game->tileKindAt = NULL;
    gMb.game->findHitActor = NULL;
    gMb.game->drawSprite = NULL;
    gMb.game->drawPlayer = NULL;
    gMb.game->stageTitle = NULL;
    gMb.game->result = NULL;

    /* each player starts with no score, and the first extra life at a set score */
    for (i = 0; i < PLAYER_COUNT; i++)
    {
        gMb.game->scores[i] = 0;
        gMb.game->scoreToLife[i] = EXTRA_LIFE_SCORE;
    }

    gMb.vblankCallback = 1;
}

/* Frees everything that lives in the heap. The routines of the game are copies of Thumb code: bit 0 of their
 * addresses is not part of the block. */
void mb_game_free(void)
{
    /* the parts of the stage go first, then the game record */
    mb_effects_free();
    mb_actors_free();
    mb_players_free();
    mb_free_cell_grid();

    /* the field's memory goes back to the heap */
    if (gMb.scene != NULL)
    {
        mb_heap_free(&gMb.heap, gMb.scene);
        gMb.scene = NULL;
    }

    if (gMb.game != NULL)
    {
        /* the copied routines go back to the heap from their real addresses */
        if (gMb.game->drawPlayer != NULL)
        {
            gMb.game->drawPlayer = (void *)((u32)gMb.game->drawPlayer - 1);
            mb_heap_free(&gMb.heap, gMb.game->drawPlayer);
            gMb.game->drawPlayer = NULL;
        }

        if (gMb.game->drawSprite != NULL)
        {
            gMb.game->drawSprite = (void *)((u32)gMb.game->drawSprite - 1);
            mb_heap_free(&gMb.heap, gMb.game->drawSprite);
            gMb.game->drawSprite = NULL;
        }

        if (gMb.game->findHitActor != NULL)
        {
            gMb.game->findHitActor = (void *)((u32)gMb.game->findHitActor - 1);
            mb_heap_free(&gMb.heap, gMb.game->findHitActor);
            gMb.game->findHitActor = NULL;
        }

        if (gMb.game->tileKindAt != NULL)
        {
            gMb.game->tileKindAt = (void *)((u32)gMb.game->tileKindAt - 1);
            mb_heap_free(&gMb.heap, gMb.game->tileKindAt);
            gMb.game->tileKindAt = NULL;
        }

        if (gMb.game->findOverlap != NULL)
        {
            gMb.game->findOverlap = (void *)((u32)gMb.game->findOverlap - 1);
            mb_heap_free(&gMb.heap, gMb.game->findOverlap);
            gMb.game->findOverlap = NULL;
        }

        /* the title and the result records are freed too */
        if (gMb.game->stageTitle != NULL)
        {
            mb_heap_free(&gMb.heap, gMb.game->stageTitle);
            gMb.game->stageTitle = NULL;
        }

        if (gMb.game->result != NULL)
        {
            mb_heap_free(&gMb.heap, gMb.game->result);
            gMb.game->result = NULL;
        }

        /* the game record itself goes last */
        mb_heap_free(&gMb.heap, gMb.game);
        gMb.game = NULL;
    }

    gMb.vblankCallback = 1;
    mb_heap_coalesce(&gMb.heap);
}

void mb_floors_show(void)
{
    const struct MbSceneRecord *scene = gSceneRecords[gMb.game->sceneNumber];

    CpuFastCopy((void *)(FIELD_TILES_COPY + gFieldFirstTiles[scene->style]), BG_TILES(0, 1), TILE_SIZE_4BPP);
    CpuFastCopy((void *)(FIELD_TILES_COPY + gFieldSecondTiles[scene->style]), BG_TILES(0, 16),
                18 * TILE_SIZE_4BPP);
}

void mb_floors_hide(void)
{
    CpuFastFill(0, BG_TILES(0, 1), TILE_SIZE_4BPP);
    CpuFastFill(0, BG_TILES(0, 16), 18 * TILE_SIZE_4BPP);
}

/* In two stages nobody sees the floors: they blink before the start, faster and faster, and are gone after
 * two seconds. */
void mb_floors_blink_step(void)
{
    /* only in stages 15 and 22 the floors blink */
    if (gMb.game->sceneNumber == 15 || gMb.game->sceneNumber == 22)
    {
        u8 timer;

        timer = gMb.game->floorTimer;
        timer++;

        /* the counter stops at 128 instead of wrapping */
        if ((s8)timer < 0)
            timer = 0x80;

        /* the blink speeds up in four stages */
        if (timer < 32)
        {
            if ((timer & 15) != 15)
                mb_floors_show();
            else
                mb_floors_hide();
        }
        else if (timer < 64)
        {
            if ((timer & 7) != 7)
                mb_floors_show();
            else
                mb_floors_hide();
        }
        else if (timer < 96)
        {
            if ((timer & 3) != 3)
                mb_floors_show();
            else
                mb_floors_hide();
        }
        else if ((s8)timer >= 0)
        {
            if (!(timer & 1))
                mb_floors_show();
            else
                mb_floors_hide();
        }
        else
        {
            /* from now on the floors stay hidden */
            mb_floors_hide();
        }

        gMb.game->floorTimer = timer;
    }
}
