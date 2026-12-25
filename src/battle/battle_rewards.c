/* When a battle is over: the bros' sprites, the icons of what they got, and the texts of the hints. */

#include "global.h"
#include "battle/battle_rewards.h"
#include "battle/game_over.h"
#include "gfx/palette_fader.h"
#include "script/battle_values.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_work.h"
#include "struct/items.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/world.h"
#include "system/gbplayer.h"
#include "system/sound.h"

extern void *const gHintControls[];
extern void *const gHintControlsOneBlock[];
extern void *const *gHintTexts[][3];

/* The bro takes over his stats from the party data. */
#define BRO_LOAD_STATS(bro)                                                             \
    {                                                                                   \
        struct BroStats *stats = gParty->bros - (bro)->id - 1;                          \
                                                                                        \
        (bro)->body.mode.side = SIDE_HERO;                                              \
        (bro)->level = stats->level;                                                    \
        (bro)->hp = stats->hp != 0 ? stats->hp : 1;                                     \
        (bro)->maxHp = stats->maxHp;                                                    \
        (bro)->speed = stats->speed;                                                    \
        (bro)->pow = stats->pow;                                                        \
        (bro)->def = stats->def;                                                        \
        (bro)->stache = stats->stache;                                                  \
        (bro)->bp = stats->bp;                                                          \
        (bro)->maxBp = stats->maxBp;                                                    \
        (bro)->gearEffect[WORN_BADGE] = stats->gearStat[WORN_BADGE_EFFECT] + 1;         \
        (bro)->gearEffect[WORN_PANTS] = stats->gearStat[WORN_PANTS_EFFECT] + 1;         \
        (bro)->gearEffect[WORN_ACCESSORY] = stats->gearStat[WORN_ACCESSORY_EFFECT] + 1; \
    }

/* The battle bros take over the stats from the party data, which the level-up screen may have changed. */
void battle_end_load_bros(struct TaskNode *owner)
{
    struct ActorPart *bro;

    bro = gWorld->heroes[0];
    BRO_LOAD_STATS(bro)
    bro = gWorld->heroes[1];
    if (bro != NULL)
        BRO_LOAD_STATS(bro)

    battle_raise_events_and_pause(BATTLE_EVENT_CLOSED);
    owner->timer = 1;
    owner->fn = battle_end_finish;
}

/* The bro's HP (at least 1) and BP go back to the party data. */
#define BRO_SAVE_POINTS(bro)                           \
    index = ~(bro)->id;                                \
    stats = &gParty->bros[index];                      \
    stats->hp = gWorld->slots[index + SLOT_MARIO]->hp; \
    stats->bp = gWorld->slots[index + SLOT_MARIO]->bp; \
    if (stats->hp == 0)                                \
        stats->hp = 1;

/* Waits until the battle's script is over and the screen dark. A lost battle shows the game over scene first;
 * then HP and BP are written back and the battle ends. */
void battle_end_finish(struct TaskNode *owner)
{
    s32 index;
    struct BroStats *stats;

    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else if (gWorld->turnFlags.scriptOver && palette_fade_state(gWorld->fader) == PALETTE_FADE_NONE)
    {
        if (gWorld->heroesLeft == 0 && !gWorld->ko.gameOver)
        {
            game_over_start();
            return;
        }

        if (!gWorld->turnFlags.menuOpen)
        {
            music_stop(1);
            BRO_SAVE_POINTS(gWorld->heroes[0])
            if (gWorld->heroes[1] != NULL)
            {
                BRO_SAVE_POINTS(gWorld->heroes[1])
            }

            gbplayer_link_close();
            owner->fn = NULL;
        }
    }
}

/* Sets the texts the hint window shows in turn: an entry of gHintTexts, in the language. */
void hint_texts_set(u32 entry)
{
    if (gWorld->hintWindow != NULL)
        gWorld->hintTextIndex = 0;

    gWorld->hintTexts[0] = gHintTexts[entry][0] != NULL ? gHintTexts[entry][0][gSys.lang] : NULL;
    gWorld->hintTexts[1] = gHintTexts[entry][1] != NULL ? gHintTexts[entry][1][gSys.lang] : NULL;
    gWorld->hintTexts[2] = gHintTexts[entry][2] != NULL ? gHintTexts[entry][2][gSys.lang] : NULL;
}

/* The next text of the hint window. The second one is a table of the controls, 8 (enum HintMode) for each
 * bro; there is another table for a ring with only one block. */
u8 *hint_text_next(void)
{
    void *text;
    u8 index;

    do
    {
        index = gWorld->hintTextIndex;
        text = gWorld->hintTexts[index];

        if (index == 2)
            gWorld->hintTextIndex = 0;
        else
            gWorld->hintTextIndex = index + 1;
    } while (text == NULL);

    /* the text just taken was the second one */
    if (gWorld->hintTextIndex == 2)
    {
        if (gWorld->commandCount <= 1 && text == gHintControls[gSys.lang])
            text = gHintControlsOneBlock[gSys.lang];

        if (gWorld->active->id == ~1)
            text = ((void **)text)[gWorld->hintMode + 8];
        else
            text = ((void **)text)[gWorld->hintMode];
    }

    return text;
}

/* 1 when nothing is going on in the battle, so its next state may start: no task that blocks it, nobody who
 * falls or is held. A popup that is still busy costs one more frame. */
bool battle_is_idle(void)
{
    s32 i;

    if (gWorld->blockingTasks != NULL)
        return false;
    if (gWorld->modelTasks != NULL)
        return false;
    if (gWorld->displayFlags.popupBusy)
    {
        gWorld->displayFlags.popupBusy = 0;
        return false;
    }

    for (i = 0; i < 8; i++)
    {
        if (gWorld->slots[i]->battleFlags.goingDown)
            return false;
        if (gWorld->slots[i]->body.mode.hold)
            return false;
    }

    return true;
}

/* Adds `amount` (up to 9) of a reward to the list of the result screen. The list is sorted and holds four. */
void reward_add(s32 icon, s32 amount)
{
    s32 i;
    s32 j;

    for (i = 0; i < gWorld->status.count; i++)
    {
        if (gWorkBuf->rewards[i] > icon)
        {
            break;
        }

        if (gWorkBuf->rewards[i] == icon)
        {
            gWorkBuf->rewardCounts[i] += amount;
            if (gWorkBuf->rewardCounts[i] > 9)
            {
                gWorkBuf->rewardCounts[i] = 9;
            }

            return;
        }
    }

    if (gWorld->status.count > 3)
    {
        return;
    }

    for (j = gWorld->status.count; j > i; j--)
    {
        gWorkBuf->rewardCounts[j] = gWorkBuf->rewardCounts[j - 1];
        gWorkBuf->rewards[j] = gWorkBuf->rewards[j - 1];
    }

    gWorkBuf->rewardCounts[j] = amount;
    gWorkBuf->rewards[j] = icon;
    gWorld->status.count++;
}

/* Draws the icons of the rewards. */
void reward_icons_draw(void)
{
    struct Sys *sys2;
    u16 *dst;
    s32 i;
    s32 count;
    u32 icon;

    dst = gSys.oamCur;
    count = gWorld->status.count;
    for (i = 0, sys2 = &gSys; i < count; i++)
    {
        switch (GOODS_KIND(gWorkBuf->rewards[i]))
        {
        case GOODS_BADGE:
            icon = 12;
            break;
        case GOODS_PANTS:
            icon = (gPantsTable + GOODS_NUMBER(gWorkBuf->rewards[i]))->wearers + 12;
            break;
        case GOODS_BEAN:
            icon = GOODS_NUMBER(gWorkBuf->rewards[i]) + 8;
            break;
        case GOODS_ITEM:
            icon = (gItemTable + GOODS_NUMBER(gWorkBuf->rewards[i]))->icon;
            break;
        }

        *dst++ = OAM_Y(i * 11 + 50);
        *dst++ = OAM_X(119);
        *dst = (icon + 168) | (((icon == 5 || icon == 7 || icon == 8 || icon == 9) + 11) << 12);
        dst += 2;
    }

    sys2->oamCur = dst;
}
