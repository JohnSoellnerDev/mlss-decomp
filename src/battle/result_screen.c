/* agbcc: -fno-builtin */
/* After a battle is won: the bros walk up, and the experience and the coins are counted. */

#include "global.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_hud.h"
#include "battle/battle_map.h"
#include "battle/battle_rewards.h"
#include "battle/battle_steps.h"
#include "battle/level_up.h"
#include "battle/result_screen.h"
#include "battle/tile_window.h"
#include "gfx/archive.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_work.h"
#include "struct/items.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/stack_arg.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/world.h"
#include "system/ram_routines.h"
#include "system/sound.h"

#define MAX_EXP 999999U

/* Cell of the tilemap with the labels in the current language (32 cells a row) */
#define LANG_LABELS(row, col)                                                                     \
    ((u16 *)BATTLE_PICTURE(gBattlePictureIds[gSys.lang == LANG_GERMAN    ? PICTURE_LABELS_GERMAN  \
                                             : gSys.lang == LANG_ITALIAN ? PICTURE_LABELS_ITALIAN \
                                             : gSys.lang == LANG_SPANISH ? PICTURE_LABELS_SPANISH \
                                                                         : PICTURE_LABELS]) +     \
     (row) * 32 + (col))

/* The palettes of the labels: a number that still counts is dim */
#define LABEL_LIT 0x8000
#define LABEL_DIM 0x9000

/* The label with a bro's name (0: Mario, 1: Luigi) and "EXP", and the one of the coins */
#define DRAW_BRO_LABEL(bro, y, palette) \
    tile_window_copy_rect(gWorld->tileWindow, 1, 7, y, 7, 6, LANG_LABELS((bro) * 6, 0), palette)
#define DRAW_COIN_LABEL(palette) \
    tile_window_copy_rect(gWorld->tileWindow, 1, 0x15, 0xD, 7, 4, LANG_LABELS(8, 14), palette)

/* The bros walk to the left edge of the screen. When both are there, the labels appear, dim as long as the
 * numbers count, and the list of the rewards is drawn. */
void result_bros_walk_up(struct TaskNode *owner)
{
    struct ActorPart *bro;
    s32 walking;
    s32 i;
    s32 n;
    s16 anim;

    walking = 0;
    for (i = 0; i < 2; i++)
    {
        bro = gWorld->heroes[i];
        if (bro != NULL && bro->body.mode.bits.side == SIDE_HERO)
        {
            bro->body.posX += -0x300;
            if (bro->body.posX < (battle_map_camera_x(gWorld->battleMap) << 8) + 0x2000)
                bro->homeX = bro->body.posX = (battle_map_camera_x(gWorld->battleMap) << 8) + 0x2000;
            else
                walking = 1;
        }
    }
    if (walking)
        return;

    if (gWorld->heroes[1] != NULL)
    {
        if (gWorld->heroes[0]->body.mode.bits.side == SIDE_HERO)
            DRAW_BRO_LABEL(0, 5, LABEL_DIM);
        if (gWorld->heroes[1]->body.mode.bits.side == SIDE_HERO)
            DRAW_BRO_LABEL(1, 0xB, LABEL_DIM);
    }
    else
    {
        anim = gWorld->heroes[0]->id;
        if (anim == -1)
            DRAW_BRO_LABEL(0, 5, LABEL_DIM);
        else if (anim == -2)
            DRAW_BRO_LABEL(1, 5, LABEL_DIM);
    }

    /* the frame around the list of rewards, n tile rows high */
    n = 3;
    if (gWorld->status.bits.count != 0)
        n = (gWorld->status.bits.count * 11 + 1) / 8 + 2;
    tile_window_copy_rect(gWorld->tileWindow, 1, 0xE, 5, 0x10, n - 1, LANG_LABELS(0, 6) + 1, 0x8000);
    tile_window_copy_rect(gWorld->tileWindow, 1, 0xE, n + 4, 0x10, 1, LANG_LABELS(6, 7), 0x8000);
    tile_window_copy_rect(gWorld->tileWindow, 1, 0xE, n + 5, 0x10, 1, LANG_LABELS(7, 7), 0x8000);
    tile_window_copy_rect(gWorld->tileWindow, 1, 0xE, 0xD, 7, 4, LANG_LABELS(8, 7), 0x8000);
    DRAW_COIN_LABEL(LABEL_DIM);
    tile_slot_set(gWorld->tileWindow, 2, 0, 0xF, 6, 0xF, 0xB);
    tile_slot_fill(gWorld->tileWindow, 2, 0x90);

    bro = gWorld->heroes[0];
    bro_stand(bro, 0);
    bro = gWorld->heroes[1];
    bro_stand(bro, 0);
    owner->timer = 0;
    owner->fn = result_draw_rewards;
}

/* Table records that start with (or hold) a per-language list of text pointers. */
extern u8 **gNoRewardTexts[];

/* Draws the names and amounts of the rewards, or "nothing", 11 pixels a row, as many per frame as the time
 * until scanline 0x8C allows; owner->timer is the next row. */
void result_draw_rewards(struct TaskNode *owner)
{
    u8 *tiles;
    s32 row;
    s32 firstTile;
    s32 rowCount;
    s32 icon;
    u8 *text;
    u32 vcount;

    tiles = gWorld->tileBank;
    row = owner->timer;
    firstTile = (row * 0xB + 1) / 8;
    rowCount = 1;
    if (gWorld->status.bits.count != 0)
        rowCount = gWorld->status.bits.count;
    if (row == 0)
    {
        MEM_FILL(0, tiles, 0x10E0);
        gWorld->levelNumber = draw_task_add(reward_icons_draw, NULL);
    }
    for (;;)
    {
        icon = 0;
        if (gWorld->status.bits.count != 0)
        {
            icon = gWorkBuf->rewards[row];
            draw_text_number(tiles, 0xF, 0x68, row * 0xB + 1, gWorkBuf->rewardCounts[row], 1, 0, NULL);
        }
        switch (icon >> 7)
        {
        case GOODS_BADGE:
            text = *gBadgeTable[0x7F & icon].names[gSysLang];
            break;
        case GOODS_PANTS:
            text = *gPantsTable[0x7F & icon].names[gSysLang];
            break;
        case GOODS_BEAN:
            text = *gBeanTable[0x7F & icon].names[gSysLang];
            break;
        case GOODS_ITEM:
            text = *gItemTable[0x7F & icon].names[gSysLang];
            break;
        default:
            text = *gNoRewardTexts[gSysLang];
            break;
        }
        draw_text(tiles, 0xF, 8, row * 0xB + 1, text, 1);
        row++;
        if (rowCount <= row || (vcount_store((u8 *)&vcount) & 0xFF) > 0x8C)
        {
            tile_slot_queue_tiles(gWorld->tileWindow, 2, tiles + firstTile * 0xF * 0x20, firstTile * 0xF,
                                  ((row * 0xB + 8) / 8 - firstTile) * 0xF);
            if (row < rowCount)
                owner->timer = row;
            else
                owner->fn = result_counts_start;
            return;
        }
    }
}

/* Makes a task of gWorld->drawTasks that shows `gain` and `total` and counts the one down and the other up,
 * from owner->timer == start for `frames` frames. The limit of the total is -1 (999999), -2 (9999) or the
 * number itself. Both numbers are drawn in palette 12 until their "until" time and in palette 11 from then
 * on; width -1234 puts the arrow between them left of the gain's digits. */
struct ResultCount *result_count_add(struct TaskNode *owner, u32 gain, u32 total, u32 limit,
                                     HalfArg gainUntil, HalfArg totalUntil, HalfArg start, HalfArg frames,
                                     u32 gainX, u32 gainY, u32 totalX, u32 totalY, s32 arrowX)
{
    struct ResultCount *count;
    struct ResultGain *info;
    s32 gainBcd;
    u32 totalBcd;

    count = task_list_add(&gWorld->drawTasks, result_count_draw);
    info = (struct ResultGain *)sprite_node_alloc_empty();
    gainBcd = to_bcd(gain);
    totalBcd = to_bcd(total);
    count->owner = owner;
    count->u.gain = info;
    count->limit = limit;
    info->gain = gain;
    info->gainBcd = gainBcd;
    info->total = total;
    info->totalBcd = totalBcd;
    info->until = gainUntil.value;
    count->until = totalUntil.value;
    info->start = start.value;
    info->frames = frames.value;
    info->x = gainX & 0x1FF;
    info->y = gainY & 0xFF;
    count->x = totalX & 0x1FF;
    count->y = totalY & 0xFF;
    if (arrowX == -1234)
    {
        arrowX = gainX - 8;
        do
        {
            gainBcd = gainBcd >> 4;
            arrowX -= 8;
        } while (gainBcd != 0);
    }
    count->arrowX = arrowX & 0x1FF;
    gWorld->tally = 0;
    return count;
}

/* Draws a gain, an arrow and the total. Once all of the gain has been added, only the total stays
 * (result_count_draw_total). */
void result_count_draw(struct ResultCount *count)
{
    struct ResultGain *info;
    struct TaskNode *owner;
    s32 gain;
    s32 limit;
    s32 start;
    s32 frames;
    s32 now;
    s32 totalBcd;
    s32 added;
    u32 gainBcd;
    u32 total;
    s32 gainUntil;
    s32 totalUntil;
    u32 gainX;
    u32 gainY;
    u32 totalX;
    u32 totalY;
    u32 arrowX;
    struct Sys *sys;
    s32 y;

    owner = count->owner;
    info = count->u.gain;
    gain = info->gain;
    gainBcd = info->gainBcd;
    total = info->total;
    totalBcd = info->totalBcd;
    gainUntil = info->until & 0xFFF;
    totalUntil = count->until & 0xFFF;
    if (count->limit > 0)
        limit = count->limit;
    else if (count->limit == -2)
        limit = 0x9999;
    else
        limit = 0x999999;
    start = info->start;
    frames = info->frames;
    gainX = info->x;
    gainY = info->y;
    totalX = count->x;
    totalY = count->y;
    arrowX = count->arrowX;
    now = owner->timer;
    if (now < start + frames)
    {
        if (start < now)
        {
            added = DIV((now - start) * gain, frames);
            gainBcd = to_bcd(gain - added);
            totalBcd = to_bcd(total + added);
            if (totalBcd > limit)
                totalBcd = limit;
            if (gWorld->tally != added)
                gWorld->tally = added;
        }
        if (now < gainUntil)
            draw_big_digits_luigi(gainBcd, gainX, gainY, (info->until >> 12) & 1);
        else
            draw_big_digits_mario(gainBcd, gainX, gainY, (info->until >> 12) & 1);
        if (now < totalUntil)
            draw_digits_luigi(totalBcd, totalX, totalY, (count->until >> 12) & 1);
        else
            draw_digits_mario(totalBcd, totalX, totalY, (count->until >> 12) & 1);
        if (now < gainUntil)
        {
            u16 *oam;

            y = (gainY + 6) & 0xFF;
            sys = &gSys;
            oam = sys->oamCur;
            oam[0] = y;
            oam[1] = arrowX;
            oam[2] = 0xC0D4;
            sys->oamCur = oam + 4;
        }
        else
        {
            u16 *oam;

            y = (gainY + 6) & 0xFF;
            sys = &gSys;
            oam = sys->oamCur;
            oam[0] = y;
            oam[1] = arrowX;
            oam[2] = 0xB0D4;
            sys->oamCur = oam + 4;
        }
    }
    else
    {
        sprite_node_release((struct SpriteNode *)info);
        totalBcd = to_bcd(total + gain);
        if (totalBcd > limit)
            totalBcd = limit;
        count->u.total = totalBcd;
        count->fn = result_count_draw_total;
        count->fn(count);
    }
}

/* The experience of the hero `bro` shows: party stats 0 for anim -1, else stats 1. */
static inline u32 bro_exp(struct ActorPart *bro)
{
    if (bro->id == PART_ID_MARIO)
        return gParty->bros[0].exp;
    else
        return gParty->bros[1].exp;
}

/* Starts the counts of the EXP of each bro who is up and of the coins. */
void result_counts_start(struct TaskNode *owner)
{
    s32 n;

    n = 0;
    if (gWorld->heroes[1] != NULL && gWorld->heroes[0]->body.mode.bits.side == SIDE_HERO &&
        gWorld->heroes[1]->body.mode.bits.side == SIDE_HERO)
    {
        gWorld->resultCounts[n] = result_count_add(owner, gWorld->expGain, bro_exp(gWorld->heroes[0]), -1, 0,
                                                   0x5A, 0x5A, 0x14, 0x6C, 0x2A, 0x6C, 0x40, -1234);
        n++;
        gWorld->resultCounts[n] = result_count_add(owner, gWorld->expGain, bro_exp(gWorld->heroes[1]), -1, 0,
                                                   0x5A, 0x5A, 0x14, 0x6C, 0x5A, 0x6C, 0x70, -1234);
        n++;
        gWorld->resultCounts[n] = result_count_add(owner, gWorld->coinGain, gParty->coins, -2, 0, 0x5A, 0x5A,
                                                   0x14, 0xA4, 0x6E, 0xCC, 0x70, -1234);
    }
    else
    {
        if (gWorld->heroes[1] == NULL)
        {
            gWorld->resultCounts[n] = result_count_add(owner, gWorld->expGain, bro_exp(gWorld->heroes[0]), -1,
                                                       0, 0x28, 0x28, 0x14, 0x6C, 0x2A, 0x6C, 0x40, -1234);
            n++;
        }
        else if (gWorld->heroes[0]->body.mode.bits.side == SIDE_HERO)
        {
            gWorld->resultCounts[n] = result_count_add(owner, gWorld->expGain, bro_exp(gWorld->heroes[0]), -1,
                                                       0, 0x5A, 0x5A, 0x14, 0x6C, 0x2A, 0x6C, 0x40, -1234);
            n++;
        }
        else
        {
            gWorld->resultCounts[n] = result_count_add(owner, gWorld->expGain, bro_exp(gWorld->heroes[1]), -1,
                                                       0, 0x5A, 0x5A, 0x14, 0x6C, 0x5A, 0x6C, 0x70, -1234);
            n++;
        }
        gWorld->resultCounts[n] = result_count_add(owner, gWorld->coinGain, gParty->coins, -2, 0, 0x3C, 0x3C,
                                                   0x14, 0xA4, 0x6E, 0xCC, 0x70, -1234);
    }
    owner->timer = 0;
    owner->fn = result_count_up;
}

/* The bro shows the victory pose of his last attack: 1 jump, 2 hammer, 3 hand (World.attackKinds). */
void result_bro_pose(struct ActorPart *bro)
{
    u32 action;

    if (bro == NULL)
        return;
    if (bro->body.mode.bits.side != SIDE_HERO)
        return;
    action = gWorld->attackKinds & 3;
    if (action == 0)
    {
        action = (gWorld->attackKinds >> 2) & 3;
        if (action == 0)
            action = 1;
    }
    bro_stand(bro, action);
    bro->body.sprite->flags.bits.mode = ANIM_HOLD_LAST;
}

static inline void bro_add_exp(struct ActorPart *bro)
{
    struct BroStats *m;

    m = &gParty->bros[~bro->id];
    m->exp += gWorld->expGain;
    if (m->exp > MAX_EXP)
        m->exp = MAX_EXP;
}

/* The numbers count up for up to 0x5A frames; each label lights up and the bros show their poses when they
 * are done. A skips to the end. Another A adds the coins and the EXP to the party data and goes on with the
 * level ups. */
void result_count_up(struct TaskNode *owner)
{
    void *banner_tiles;
    struct ActorPart *bro;
    s32 i;

    if (gWorld->heroes[1] != NULL)
    {
        if (gWorld->heroes[0]->body.mode.bits.side == SIDE_HERO && owner->timer == 0x5A)
        {
            play_sound(SE_COUNT, -1);
            result_bro_pose(gWorld->heroes[0]);
            DRAW_BRO_LABEL(0, 5, LABEL_LIT);
        }
        if (gWorld->heroes[1]->body.mode.bits.side == SIDE_HERO && owner->timer == 0x5A)
        {
            result_bro_pose(gWorld->heroes[1]);
            DRAW_BRO_LABEL(1, 0xB, LABEL_LIT);
        }
        if (owner->timer == 0x5A)
            DRAW_COIN_LABEL(LABEL_LIT);
    }
    else
    {
        if (owner->timer == 0x28)
        {
            play_sound(SE_COUNT, -1);
            result_bro_pose(gWorld->heroes[0]);
            if (gWorld->heroes[0]->id == PART_ID_MARIO)
                banner_tiles = LANG_LABELS(0, 0);
            else
                banner_tiles = LANG_LABELS(6, 0);
            tile_window_copy_rect(gWorld->tileWindow, 1, 7, 5, 7, 6, banner_tiles, 0x8000);
        }
        if (owner->timer == 0x3C)
            DRAW_COIN_LABEL(LABEL_LIT);
    }

    if (owner->timer <= 0x6D)
    {
        if (gSys.keys[1].pressed & A_BUTTON)
        {
            if (gWorld->heroes[1] != NULL)
            {
                if (gWorld->heroes[0]->body.mode.bits.side == SIDE_HERO && owner->timer <= 0x59)
                {
                    result_bro_pose(gWorld->heroes[0]);
                    DRAW_BRO_LABEL(0, 5, LABEL_LIT);
                }
                if (gWorld->heroes[1]->body.mode.bits.side == SIDE_HERO && owner->timer <= 0x59)
                {
                    result_bro_pose(gWorld->heroes[1]);
                    DRAW_BRO_LABEL(1, 0xB, LABEL_LIT);
                }
                if (owner->timer <= 0x59)
                    DRAW_COIN_LABEL(LABEL_LIT);
            }
            else
            {
                if (owner->timer <= 0x27)
                {
                    result_bro_pose(gWorld->heroes[0]);
                    if (gWorld->heroes[0]->id == PART_ID_MARIO)
                        banner_tiles = LANG_LABELS(0, 0);
                    else
                        banner_tiles = LANG_LABELS(6, 0);
                    tile_window_copy_rect(gWorld->tileWindow, 1, 7, 5, 7, 6, banner_tiles, 0x8000);
                }
                if (owner->timer <= 0x3B)
                    DRAW_COIN_LABEL(LABEL_LIT);
            }
            owner->timer = 0x6E;
        }
        else
            owner->timer++;
    }
    else
    {
        sound_stop_song(SE_COUNT);
        if (!((gSys.keys[1].pressed ^ A_BUTTON) & A_BUTTON))
        {
            gParty->coins += gWorld->coinGain;
            if (gParty->coins > MAX_COINS)
                gParty->coins = MAX_COINS;
            for (i = 0; i < 2; i++)
            {
                bro = gWorld->heroes[i];
                if (bro != NULL && bro->body.mode.bits.side == SIDE_HERO)
                    bro_add_exp(bro);
            }
            owner->timer = 0;
            owner->fn = level_up_find_bro;
        }
    }
}
