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
#include "gba/oam.h"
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
#define LABEL_LIT TILEMAP_PALETTE(8)
#define LABEL_DIM 0x9000

/* The label with a bro's name (0: Mario, 1: Luigi) and "EXP", and the one of the coins */
#define DRAW_BRO_LABEL(bro, y, palette) \
    tile_window_copy_rect(gWorld->tileWindow, 1, 7, y, 7, 6, LANG_LABELS((bro) * 6, 0), palette)
#define DRAW_COIN_LABEL(palette) \
    tile_window_copy_rect(gWorld->tileWindow, 1, 21, 13, 7, 4, LANG_LABELS(8, 14), palette)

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
        if (bro != NULL && bro->body.mode.side == SIDE_HERO)
        {
            bro->body.posX += -PIXELS(3);
            if (bro->body.posX < PIXELS(battle_map_camera_x(gWorld->battleMap)) + PIXELS(32))
                bro->homeX = bro->body.posX = PIXELS(battle_map_camera_x(gWorld->battleMap)) + PIXELS(32);
            else
                walking = 1;
        }
    }

    if (walking)
        return;

    if (gWorld->heroes[1] != NULL)
    {
        if (gWorld->heroes[0]->body.mode.side == SIDE_HERO)
            DRAW_BRO_LABEL(0, 5, LABEL_DIM);
        if (gWorld->heroes[1]->body.mode.side == SIDE_HERO)
            DRAW_BRO_LABEL(1, 11, LABEL_DIM);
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
    if (gWorld->status.count != 0)
        n = (gWorld->status.count * 11 + 1) / 8 + 2;

    tile_window_copy_rect(gWorld->tileWindow, 1, 14, 5, 16, n - 1, LANG_LABELS(0, 6) + 1, TILEMAP_PALETTE(8));
    tile_window_copy_rect(gWorld->tileWindow, 1, 14, n + 4, 16, 1, LANG_LABELS(6, 7), TILEMAP_PALETTE(8));
    tile_window_copy_rect(gWorld->tileWindow, 1, 14, n + 5, 16, 1, LANG_LABELS(7, 7), TILEMAP_PALETTE(8));
    tile_window_copy_rect(gWorld->tileWindow, 1, 14, 13, 7, 4, LANG_LABELS(8, 7), TILEMAP_PALETTE(8));

    DRAW_COIN_LABEL(LABEL_DIM);
    tile_slot_set(gWorld->tileWindow, 2, 0, 15, 6, 15, 11);
    tile_slot_fill(gWorld->tileWindow, 2, SLOT_COLOR(9, 0));

    bro = gWorld->heroes[0];
    bro_pose(bro, WIN_SPIN);
    bro = gWorld->heroes[1];
    bro_pose(bro, WIN_SPIN);
    owner->timer = 0;

    owner->fn = result_draw_rewards;
}

extern u8 **gNoRewardTexts[];

/* Draws the names and amounts of the rewards, or "nothing", 11 pixels a row, as many per frame as the time
 * until scanline 140 allows; owner->timer is the next row. */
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
    firstTile = (row * 11 + 1) / 8;
    rowCount = 1;

    if (gWorld->status.count != 0)
        rowCount = gWorld->status.count;

    if (row == 0)
    {
        MEM_FILL(0, tiles, 135 * TILE_SIZE_4BPP);
        gWorld->levelNumber = draw_task_add(reward_icons_draw, NULL);
    }

    for (;;)
    {
        icon = 0;

        if (gWorld->status.count != 0)
        {
            icon = gWorkBuf->rewards[row];
            draw_text_number(tiles, 15, 104, row * 11 + 1, gWorkBuf->rewardCounts[row], 1, 0, NULL);
        }

        switch (GOODS_KIND(icon))
        {
        case GOODS_BADGE:
            text = *gBadgeTable[GOODS_NUMBER(icon)].names[gSysLang];
            break;
        case GOODS_PANTS:
            text = *gPantsTable[GOODS_NUMBER(icon)].names[gSysLang];
            break;
        case GOODS_BEAN:
            text = *gBeanTable[GOODS_NUMBER(icon)].names[gSysLang];
            break;
        case GOODS_ITEM:
            text = *gItemTable[GOODS_NUMBER(icon)].names[gSysLang];
            break;
        default:
            text = *gNoRewardTexts[gSysLang];
            break;
        }

        draw_text(tiles, 15, 8, row * 11 + 1, text, 1);
        row++;
        if (rowCount <= row || (vcount_store((u8 *)&vcount) & 0xFF) > 140)
        {
            tile_slot_queue_tiles(gWorld->tileWindow, 2, tiles + firstTile * 15 * 32, firstTile * 15,
                                  ((row * 11 + 8) / 8 - firstTile) * 15);
            if (row < rowCount)
                owner->timer = row;
            else
                owner->fn = result_counts_start;

            return;
        }
    }
}

/* result_count_add: no x for the arrow */
#define ARROW_LEFT_OF_GAIN -1234

/* Makes a task of gWorld->drawTasks that shows `gain` and `total` and counts the one down and the other up,
 * from owner->timer == start for `frames` frames. The limit of the total is -1 (999999), -2 (9999) or the
 * number itself. Both numbers are drawn in palette 12 until their "until" time and in palette 11 from then
 * on; with ARROW_LEFT_OF_GAIN the arrow between them goes left of the gain's digits. */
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

    info->x = OAM_X(gainX);
    info->y = gainY & 0xFF;
    count->x = OAM_X(totalX);
    count->y = totalY & 0xFF;

    if (arrowX == ARROW_LEFT_OF_GAIN)
    {
        arrowX = gainX - 8;
        do
        {
            gainBcd = gainBcd >> 4;
            arrowX -= 8;
        } while (gainBcd != 0);
    }

    count->arrowX = OAM_X(arrowX);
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
    gainUntil = info->until & RESULT_UNTIL_MASK;
    totalUntil = count->until & RESULT_UNTIL_MASK;

    if (count->limit > 0)
        limit = count->limit;
    else if (count->limit == LIMIT_IS_4_DIGITS)
        limit = LIMIT_4_DIGITS;
    else
        limit = LIMIT_6_DIGITS;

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

            y = OAM_Y(gainY + 6);
            sys = &gSys;
            oam = sys->oamCur;
            oam[0] = y;
            oam[1] = arrowX;
            oam[2] = OAM_PALETTE(12) | 0xD4;
            sys->oamCur = oam + 4;
        }
        else
        {
            u16 *oam;

            y = OAM_Y(gainY + 6);

            sys = &gSys;
            oam = sys->oamCur;
            oam[0] = y;
            oam[1] = arrowX;
            oam[2] = OAM_PALETTE(11) | 0xD4;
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

/* The experience of Mario or Luigi */
static inline u32 bro_exp(struct ActorPart *bro)
{
    if (bro->id == PART_ID_MARIO)
        return gParty->bros[PARTY_MARIO].exp;
    else
        return gParty->bros[PARTY_LUIGI].exp;
}

/* Starts the counts of the EXP of each bro who is up and of the coins. */
void result_counts_start(struct TaskNode *owner)
{
    s32 n;

    n = 0;

    if (gWorld->heroes[1] != NULL && gWorld->heroes[0]->body.mode.side == SIDE_HERO &&
        gWorld->heroes[1]->body.mode.side == SIDE_HERO)
    {
        gWorld->resultCounts[n] =
            result_count_add(owner, gWorld->expGain, bro_exp(gWorld->heroes[0]), LIMIT_IS_6_DIGITS, 0, 90, 90,
                             20, 108, 42, 108, 64, ARROW_LEFT_OF_GAIN);
        n++;
        gWorld->resultCounts[n] =
            result_count_add(owner, gWorld->expGain, bro_exp(gWorld->heroes[1]), LIMIT_IS_6_DIGITS, 0, 90, 90,
                             20, 108, 90, 108, 112, ARROW_LEFT_OF_GAIN);
        n++;
        gWorld->resultCounts[n] = result_count_add(owner, gWorld->coinGain, gParty->coins, LIMIT_IS_4_DIGITS,
                                                   0, 90, 90, 20, 164, 110, 204, 112, ARROW_LEFT_OF_GAIN);
    }
    else
    {
        if (gWorld->heroes[1] == NULL)
        {
            gWorld->resultCounts[n] =
                result_count_add(owner, gWorld->expGain, bro_exp(gWorld->heroes[0]), LIMIT_IS_6_DIGITS, 0, 40,
                                 40, 20, 108, 42, 108, 64, ARROW_LEFT_OF_GAIN);
            n++;
        }
        else if (gWorld->heroes[0]->body.mode.side == SIDE_HERO)
        {
            gWorld->resultCounts[n] =
                result_count_add(owner, gWorld->expGain, bro_exp(gWorld->heroes[0]), LIMIT_IS_6_DIGITS, 0, 90,
                                 90, 20, 108, 42, 108, 64, ARROW_LEFT_OF_GAIN);
            n++;
        }
        else
        {
            gWorld->resultCounts[n] =
                result_count_add(owner, gWorld->expGain, bro_exp(gWorld->heroes[1]), LIMIT_IS_6_DIGITS, 0, 90,
                                 90, 20, 108, 90, 108, 112, ARROW_LEFT_OF_GAIN);
            n++;
        }

        gWorld->resultCounts[n] = result_count_add(owner, gWorld->coinGain, gParty->coins, LIMIT_IS_4_DIGITS,
                                                   0, 60, 60, 20, 164, 110, 204, 112, ARROW_LEFT_OF_GAIN);
    }

    owner->timer = 0;
    owner->fn = result_count_up;
}

/* The bro shows the victory pose of his last attack (World.attackKinds). */
void result_bro_pose(struct ActorPart *bro)
{
    u32 action;

    if (bro == NULL)
        return;
    if (bro->body.mode.side != SIDE_HERO)
        return;

    action = ATTACK_KIND_OF_MARIO(gWorld->attackKinds);
    if (action == 0)
    {
        action = ATTACK_KIND_OF_LUIGI(gWorld->attackKinds);
        if (action == 0)
            action = ATTACK_KIND_JUMP;
    }

    bro_pose(bro, action);
    bro->body.sprite->flags.mode = ANIM_HOLD_LAST;
}

static inline void bro_add_exp(struct ActorPart *bro)
{
    struct BroStats *m;

    m = &gParty->bros[~bro->id];
    m->exp += gWorld->expGain;
    if (m->exp > MAX_EXP)
        m->exp = MAX_EXP;
}

/* The numbers count up for up to 90 frames; each label lights up and the bros show their poses when they
 * are done. A skips to the end. Another A adds the coins and the EXP to the party data and goes on with the
 * level ups. */
void result_count_up(struct TaskNode *owner)
{
    void *banner_tiles;
    struct ActorPart *bro;
    s32 i;

    if (gWorld->heroes[1] != NULL)
    {
        if (gWorld->heroes[0]->body.mode.side == SIDE_HERO && owner->timer == 90)
        {
            play_sound(SE_COUNT, -1);
            result_bro_pose(gWorld->heroes[0]);
            DRAW_BRO_LABEL(0, 5, LABEL_LIT);
        }

        if (gWorld->heroes[1]->body.mode.side == SIDE_HERO && owner->timer == 90)
        {
            result_bro_pose(gWorld->heroes[1]);
            DRAW_BRO_LABEL(1, 11, LABEL_LIT);
        }

        if (owner->timer == 90)
            DRAW_COIN_LABEL(LABEL_LIT);
    }
    else
    {
        if (owner->timer == 40)
        {
            play_sound(SE_COUNT, -1);

            result_bro_pose(gWorld->heroes[0]);
            if (gWorld->heroes[0]->id == PART_ID_MARIO)
                banner_tiles = LANG_LABELS(0, 0);
            else
                banner_tiles = LANG_LABELS(6, 0);

            tile_window_copy_rect(gWorld->tileWindow, 1, 7, 5, 7, 6, banner_tiles, TILEMAP_PALETTE(8));
        }

        if (owner->timer == 60)
            DRAW_COIN_LABEL(LABEL_LIT);
    }

    if (owner->timer <= 109)
    {
        if (gSys.keys[1].pressed & A_BUTTON)
        {
            if (gWorld->heroes[1] != NULL)
            {
                if (gWorld->heroes[0]->body.mode.side == SIDE_HERO && owner->timer <= 89)
                {
                    result_bro_pose(gWorld->heroes[0]);
                    DRAW_BRO_LABEL(0, 5, LABEL_LIT);
                }

                if (gWorld->heroes[1]->body.mode.side == SIDE_HERO && owner->timer <= 89)
                {
                    result_bro_pose(gWorld->heroes[1]);
                    DRAW_BRO_LABEL(1, 11, LABEL_LIT);
                }

                if (owner->timer <= 89)
                    DRAW_COIN_LABEL(LABEL_LIT);
            }
            else
            {
                if (owner->timer < 40)
                {
                    result_bro_pose(gWorld->heroes[0]);
                    if (gWorld->heroes[0]->id == PART_ID_MARIO)
                        banner_tiles = LANG_LABELS(0, 0);
                    else
                        banner_tiles = LANG_LABELS(6, 0);

                    tile_window_copy_rect(gWorld->tileWindow, 1, 7, 5, 7, 6, banner_tiles,
                                          TILEMAP_PALETTE(8));
                }

                if (owner->timer <= 59)
                    DRAW_COIN_LABEL(LABEL_LIT);
            }

            owner->timer = 110;
        }
        else
        {
            owner->timer++;
        }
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
                if (bro != NULL && bro->body.mode.side == SIDE_HERO)
                    bro_add_exp(bro);
            }

            owner->timer = 0;
            owner->fn = level_up_find_bro;
        }
    }
}
