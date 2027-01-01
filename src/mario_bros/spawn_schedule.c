/* What appears on the playing field and when: the enemies of the stage out of the pipes, fireballs, icicles
 * and Freezies */

#include "mario_bros/spawn_schedule.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/fireball.h"
#include "mario_bros/freezie.h"
#include "mario_bros/main.h"
#include "mario_bros/player.h"

/* For every stage (MbGame.sceneNumber) */
const u8 gSceneNoFreezie[24] = {
#include "data/mario_bros/spawn_schedule/gSceneNoFreezie.inc"
};

const u8 gSceneFrozenFloors[24] = {
#include "data/mario_bros/spawn_schedule/gSceneFrozenFloors.inc"
};

/* A Spiny, a Sidestepper, a Fighter Fly and a Freezie; nobody reads it. */
const u32 gUnusedEnemyKinds[4] = {
#include "data/mario_bros/spawn_schedule/gUnusedEnemyKinds.inc"
};

/* Frames until the first fireball; 0: none */
const u16 gRedFireballTimes[5] = {
#include "data/mario_bros/spawn_schedule/gRedFireballTimes.inc"
};

const u16 gGreenFireballTimes[5] = {
#include "data/mario_bros/spawn_schedule/gGreenFireballTimes.inc"
};

/* indices into gRedFireballTimes and gGreenFireballTimes */
const u8 gSceneRedFireballs[24] = {
#include "data/mario_bros/spawn_schedule/gSceneRedFireballs.inc"
};

const u8 gSceneGreenFireballs[24] = {
#include "data/mario_bros/spawn_schedule/gSceneGreenFireballs.inc"
};

/* both */
const u8 gBattleSceneFireballs[12] = {
#include "data/mario_bros/spawn_schedule/gBattleSceneFireballs.inc"
};

/* the places below the upper pipes, pixels */
const u8 gIcicleX[8] = {
#include "data/mario_bros/spawn_schedule/gIcicleX.inc"
};

const u16 gIcicleY[8] = {
#include "data/mario_bros/spawn_schedule/gIcicleY.inc"
};

/* in which order they are used */
const u8 gIciclePlaces[32] = {
#include "data/mario_bros/spawn_schedule/gIciclePlaces.inc"
};

void mb_spawn_init(const struct MbSpawnList *spawns)
{
    struct MbField *field = &gMb.scene->field;
    u8 scene = gMb.game->sceneNumber;

    field->time = 0;
    field->nextRight = spawns->right[0];
    field->nextLeft = spawns->left[0];
    field->rightCount = 0;
    field->leftCount = 0;
    field->spawns = spawns;

    if (gMbGameKind == GAME_CLASSIC)
    {
        field->freezieOut = gSceneNoFreezie[scene];
        field->frozenFloors = gSceneFrozenFloors[scene];
    }
    else
    {
        field->freezieOut = 1;
        field->frozenFloors = ALL_FLOORS_FROZEN;
    }
}

/* Every frame: lets the next enemy come out of each pipe when its time has come. */
void mb_spawn_enemies(void)
{
    struct MbField *field = &gMb.scene->field;
    u16 time = field->time;
    const struct MbSpawnList *spawns;
    u16 index;
    u8 count;

    if (time == field->nextRight.time && field->nextRight.kind != ACTOR_NONE)
    {
        /* the next enemy of the right pipe comes out */
        index = mb_actor_spawn(field->nextRight.kind, 0, 0);
        if (index == NO_ACTOR)
            return;

        gMb.actors[index]->goesRight = true;
        gMb.actors[index]->fromRight = 0;
        spawns = field->spawns;

        /* the list of this pipe: the next entry, the count stops at 3 */
        count = field->rightCount;
        if (count < 3)
        {
            count++;
            if (count >= 20)
                count = 0;
            field->rightCount = count;
            field->nextRight = spawns->right[count];
        }
    }

    /* the left pipe: the same, for its next enemy */
    if (time == field->nextLeft.time && field->nextLeft.kind != ACTOR_NONE)
    {
        index = mb_actor_spawn(field->nextLeft.kind, 0, 0);
        if (index == NO_ACTOR)
            return;

        gMb.actors[index]->goesRight = false;
        gMb.actors[index]->fromRight = 1;
        spawns = field->spawns;

        count = field->leftCount;
        if (count < 3)
        {
            count++;
            if (count >= 20)
                count = 0;
            field->leftCount = count;
            field->nextLeft = spawns->left[count];
        }
    }

    /* the clock runs on, but it stops at the top value */
    if (time < 0xFFFF)
        field->time = time + 1;
}

void mb_spawn_set_fireball_timers(void)
{
    struct MbField *field = &gMb.scene->field;
    u8 scene = gMb.game->sceneNumber;
    u8 red;
    u8 green;

    if (gMbGameKind == GAME_CLASSIC)
    {
        red = gSceneRedFireballs[scene];
        green = gSceneGreenFireballs[scene];
    }
    else if (gMb.game->battleFireballs)
    {
        green = gBattleSceneFireballs[scene];
        red = green;
    }
    else
    {
        green = 0;
        red = 0;
    }

    field->redTimer = gRedFireballTimes[red];
    field->greenTimer = gGreenFireballTimes[green];
}

/* Every frame: a fireball of each colour comes when its timer has run out. It goes for the next player who is
 * on the field; when nobody is there the timer stays at its last frame. */
void mb_spawn_fireballs(void)
{
    struct MbField *field = &gMb.scene->field;
    u16 timer = field->redTimer;
    u8 target;
    u8 i;

    /* red fireball: its timer counts down */
    if (timer != 0)
    {
        timer--;
        if (timer == 0)
        {
            target = field->redTarget;

            /* the next player on the field gets the fireball */
            for (i = 0; i < gMbPlayerCount; i++)
            {
                struct MbPlayer *player = gMb.players[target];

                if (player->state <= PLAYER_LIFT_PLAYER)
                {
                    if (mb_fireball_spawn_at(FIREBALL_RED, player))
                    {
                        /* the fireball is out: the next one goes to the next player */
                        field->redTimer = timer;
                        target++;
                        if (target >= gMbPlayerCount)
                            target = 0;
                        field->redTarget = target;
                    }

                    break;
                }

                target++;
                if (target >= gMbPlayerCount)
                    target = 0;
            }
        }
        else
        {
            /* the timer is not out yet: its count is saved */
            field->redTimer = timer;
        }
    }

    /* green fireball: the same, with its own timer and target */
    timer = field->greenTimer;
    if (timer != 0)
    {
        timer--;
        if (timer == 0)
        {
            target = field->greenTarget;

            for (i = 0; i < gMbPlayerCount; i++)
            {
                struct MbPlayer *player = gMb.players[target];

                if (player->state <= PLAYER_LIFT_PLAYER)
                {
                    if (mb_fireball_spawn_at(FIREBALL_GREEN, player))
                    {
                        field->greenTimer = timer;
                        target++;
                        if (target >= gMbPlayerCount)
                            target = 0;
                        field->greenTarget = target;
                    }

                    break;
                }

                target++;
                if (target >= gMbPlayerCount)
                    target = 0;
            }
        }
        else
        {
            field->greenTimer = timer;
        }
    }
}

/* From level 16 on up to four icicles hang below the upper pipes, except in a bonus stage. */
void mb_spawn_icicles(void)
{
    u8 count = gMb.level;
    u8 scene = gMb.game->sceneNumber;

    if (gSceneRedFireballs[scene] != 0 && gMbGameKind == GAME_CLASSIC && count > 15)
    {
        u8 i;

        count /= 10;
        if (count > 4)
            count = 4;
        for (i = 0; i < count; i++)
            mb_actor_spawn(ACTOR_ICICLE, 0, 0);
    }
}

/* The next Freezie, from a pipe by chance */
void mb_spawn_freezie(void)
{
    struct MbField *field = &gMb.scene->field;
    u16 index = mb_actor_spawn(ACTOR_FREEZIE, 0, 0);

    if (index != NO_ACTOR)
    {
        if (gMb.frameCounter & 1)
        {
            gMb.actors[index]->goesRight = true;
            gMb.actors[index]->fromRight = 0;
        }
        else
        {
            gMb.actors[index]->goesRight = false;
            gMb.actors[index]->fromRight = 1;
        }

        gMb.actors[index]->timer = 255;
        gMb.actors[index]->state = FREEZIE_GONE;
        field->freezieOut = 1;
    }
}
