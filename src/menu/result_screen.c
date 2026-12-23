/* agbcc: -fno-builtin */
/* The result screen of a battle: EXP and coins, the level-up screen and the choice of the stat that gets the bonus.
 * Also states of a battle turn (turn_*, ko_*), the scene in which the bros find out about an advanced form
 * (hint_scene_*) and the game over scene (game_over_*). */

#include <string.h>
#include "global.h"
#include "struct/palette_fader.h"
#include "struct/battle_work.h"
#include "struct/script.h"
#include "struct/task.h"
#include "struct/sys.h"
#include "struct/battle_params.h"
#include "struct/world.h"
#include "struct/items.h"
#include "struct/songs.h"
#include "struct/sprite.h"
#include "struct/wipe_task.h"
#include "struct/actor_part.h"
#include "gfx/sprite_objects.h"
#include "gfx/tile_slots.h"
#include "menu/result_screen.h"
#include "struct/stack_arg.h"
#include "gfx/archive.h"
#include "system/ram_routines.h"
#include "actor/actor_motion.h"
#include "battle/battle_display.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "system/agb_main.h"
#include "actor/actor_candidates.h"
#include "battle/battle_end.h"
#include "gfx/sprite_parts.h"
#include "script/party_rewards.h"
#include "script/slot_values.h"
#include "gfx/screen_wipe.h"
#include "battle/turn_states.h"
#include "effect/particle_points.h"
#include "hero/partner_chase.h"
#include "script/part_cmds.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"
#include "struct/text_obj.h"
#include "struct/menu_sound.h"
#include "struct/actor.h"
#include "struct/sprite_node.h"
#include "menu/menu_objects.h"
#include "struct/party.h"
#include "actor/actor_inline.h"

/* The sprites of the result screen: the icons, the level up and the game over sign (an action per language) */
#define SPRITE_RESULT 0x7002
#define SPRITE_LEVEL_UP 0x7003
#define SPRITE_GAME_OVER 0x7009

/* Actions of SPRITE_LEVEL_UP */
enum LevelUpAction
{
    LEVEL_UP_MARIO = 0, /* the bro's name */
    LEVEL_UP_LUIGI = 1,
    LEVEL_UP_STAR = 2,
    LEVEL_UP_CURSOR_COMES = 3, /* the hand that picks the stat of the bonus */
    LEVEL_UP_CURSOR_TURNS = 4,
    LEVEL_UP_CURSOR_POINTS = 5,
    LEVEL_UP_CURSOR_GRABS = 6,
    LEVEL_UP_CURSOR_WAITS = 7,
    LEVEL_UP_BURST = 8
};

/* The sounds of the result screen */
enum ResultSound
{
    SE_LEVEL_UP_STARS = 0x3E,
    SE_STATS_COUNT = 0x36,
    SE_COUNT = 0x79,
    SE_MARIO_LEVEL_UP = 0x7A,
    SE_LUIGI_LEVEL_UP = 0x7B,
    SE_BONUS_ROULETTE = 0x123,
    SE_BONUS_CURSOR = 0x162
};

#define LIMIT_STAT(stat)   \
    if ((stat) > STAT_MAX) \
        (stat) = STAT_MAX;

/* Adds points to a stat, up to STAT_MAX. */
#define ADD_POINTS(stat, points) \
    (stat) += (points);          \
    LIMIT_STAT(stat)

/* The rows of the bonus (World.commandCursor) */
enum BonusStat
{
    BONUS_HP,
    BONUS_BP,
    BONUS_POW,
    BONUS_DEF,
    BONUS_SPEED,
    BONUS_STACHE
};

#define MAX_EXP 999999U
#define MAX_LEVEL 99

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

/* The bro shows an action of his standing sprite. */
static inline void bro_stand(struct ActorPart *bro, u32 action)
{
    if (bro != NULL && bro->body.mode.bits.side == SIDE_HERO)
    {
        if (bro->id == PART_ID_MARIO)
            sprite_set_action(&bro->body, action, SPRITE_MARIO_STAND, 0);
        else
            sprite_set_action(&bro->body, action, SPRITE_LUIGI_STAND, 0);
        bro->body.sprite->flags.bits.hold = 0;
        bro->body.sprite->flags.bits.mode = ANIM_LOOP;
    }
}

/* The bros walk to the left edge of the screen. When both are there, the labels appear, dim as long as the numbers
 * count, and the list of the rewards is drawn. */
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

/* Draws the names and amounts of the rewards, or "nothing", 11 pixels a row, as many per frame as the time until scanline
 * 0x8C allows; owner->timer is the next row. */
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
 * number itself. Both numbers are drawn in palette 12 until their "until" time and in palette 11 from then on;
 * width -1234 puts the arrow between them left of the gain's digits. */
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
    {
        limit = count->limit;
    }
    else if (count->limit == -2)
    {
        limit = 0x9999;
    }
    else
    {
        limit = 0x999999;
    }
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
            {
                totalBcd = limit;
            }
            if (gWorld->tally != added)
            {
                gWorld->tally = added;
            }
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
        {
            totalBcd = limit;
        }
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

/* The numbers count up for up to 0x5A frames; each label lights up and the bros show their poses when they are done. A
 * skips to the end. Another A adds the coins and the EXP to the party data and goes on with the level ups. */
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

/* Clears the screen and starts the level up of the first bro whose EXP are enough for the next level. When there is
 * none, the battle ends. */
void level_up_find_bro(struct TaskNode *owner)
{
    struct ActorPart *bro;
    struct BroStats *stats;
    s32 index;
    s32 level;
    const struct LevelExp *prevRec;
    s32 i;
    s32 j;

    for (i = 0; i < 2; i++)
    {
        bro = gWorld->heroes[i];
        if (bro == NULL)
            continue;
        index = ~bro->id;
        stats = &gParty->bros[index];
        level = stats->level;
        if (level >= MAX_LEVEL)
            continue;
        prevRec = &gLevelExpTable[index][level] - 1;
        if (stats->exp < (u32)prevRec->exp)
            continue;
        tile_window_clear_rect(gWorld->tileWindow, 0, 0, 0, 0x1E, 0x14);
        tile_window_clear_rect(gWorld->tileWindow, 1, 0, 0, 0x1E, 0x14);
        if (gWorld->nameSign != NULL)
        {
            hidden_sprite_release(gWorld->nameSign);
            gWorld->nameSign = NULL;
        }
        if (gWorld->levelUpSign != NULL)
        {
            hidden_sprite_release(gWorld->levelUpSign);
            gWorld->levelUpSign = NULL;
        }
        if (gWorld->levelNumber != NULL)
        {
            gWorld->levelNumber->fn = NULL;
            gWorld->levelNumber = NULL;
        }
        if (gWorld->arrowsObj != NULL)
        {
            actor_release(gWorld->arrowsObj);
            gWorld->arrowsObj = NULL;
        }
        if (gWorld->ringObj != NULL)
        {
            actor_release(gWorld->ringObj);
            gWorld->ringObj = NULL;
        }
        if (gWorld->levelUpBorder != NULL)
        {
            gWorld->levelUpBorder->fn = NULL;
            gWorld->levelUpBorder = NULL;
        }
        for (j = 0; j < 6; j++)
        {
            if (gWorld->resultCounts[j] != NULL)
            {
                gWorld->resultCounts[j]->fn = NULL;
                gWorld->resultCounts[j] = NULL;
            }
        }
        bro->body.sprite->flags.bits.hold = 0;
        owner->x = index;
        owner->data = bro;
        owner->fn = level_up_load_gfx;
        return;
    }
    owner->fn = battle_end_load_bros;
}

/* The "level up" sign of the language */
static inline u32 level_up_sign(void)
{
    switch (gSys.lang)
    {
    case LANG_ENGLISH:
        return 0x7004;
    case LANG_FRENCH:
        return 0x7005;
    case LANG_GERMAN:
        return 0x7006;
    case LANG_ITALIAN:
        return 0x7007;
    case LANG_SPANISH:
        return 0x7008;
    }
}

/* Loads the graphics of the level up: the sprites, the sign of the language and the tiles of BG0. */
void level_up_load_gfx(struct TaskNode *owner)
{
    u32 sign;

    load_sprite_tiles(SPRITE_LEVEL_UP);
    load_sprite_tile_map(SPRITE_LEVEL_UP);
    sign = level_up_sign();
    load_sprite_tiles(sign);
    load_sprite_tile_map(sign);

    queue_tile_upload(2, battle_picture(gBattlePictureIds[PICTURE_LEVEL_UP_TILES]), BG_TILES(2, 0), 0x920,
                      NULL, 0);
    queue_tile_upload(2, battle_picture(gBattlePictureIds[PICTURE_LEVEL_UP_LANG_TILES + gSys.lang]),
                      BG_TILES(2, 0x49), 0x520, NULL, 0);

    owner->timer = 0;
    owner->step = 3;
    owner->fn = level_up_wait_load;
}

/* The bro jumps to the middle of the screen. The gains so far (of all his levels) and his stats go to the work buffer. */
void level_up_bro_jumps(struct TaskNode *owner)
{
    struct ActorPart *bro;
    s32 index;
    s32 dx;
    s32 dy;
    s32 dh;
    s16 vx;
    s16 vy;
    s16 vh;
    struct BroStats *stats;
    s32 levelCount;
    s32 i;
    s32 hpGain;
    s32 bpGain;
    s32 powGain;
    s32 speedGain;
    s32 stacheGain;
    s32 defGain;

    bro = owner->data;
    index = owner->x;
    dx = (battle_map_camera_x(gWorld->battleMap) << 8) - (bro->body.posX - 0x7800);
    dy = (battle_map_camera_y(gWorld->battleMap) << 8) - (bro->body.posY - 0xA000);
    dh = 0x3800 - bro->body.posZ;
    bro->body.work.vars[0] = jump_velocity(&vx, &vy, &vh, dx, dy, dh, dh + 0x1E00, 0xA00, 0x100, NULL);
    bro->body.u.dx = vx;
    bro->body.dy = vy;
    bro->body.dh = vh;
    bro->body.targetX = dx + bro->body.posX;
    bro->body.targetY = dy + bro->body.posY;
    bro->body.targetZ = dh + bro->body.posZ;
    bro->body.flags.bits.noShadow = 1;
    SPRITE_SET_PRIORITIES(bro->body.sprite, 0);
    bro_stand(bro, 0);
    owner->fn = level_up_bro_lands;

    stats = &gParty->bros[index];
    levelCount = stats->level + 1;
    hpGain = 0;
    powGain = 0;
    defGain = 0;
    speedGain = 0;
    stacheGain = 0;
    bpGain = 0;
    for (i = 0; i < levelCount; i++)
    {
        hpGain += gLevelExpTable[index][i].inc[LEVEL_HP];
        bpGain += gLevelExpTable[index][i].inc[LEVEL_BP];
        powGain += gLevelExpTable[index][i].inc[LEVEL_POW];
        defGain += gLevelExpTable[index][i].inc[LEVEL_DEF];
        speedGain += gLevelExpTable[index][i].inc[LEVEL_SPEED];
        stacheGain += gLevelExpTable[index][i].inc[LEVEL_STACHE];
    }
    gWorkBuf->gains.stat.hp = hpGain;
    gWorkBuf->gains.stat.bp = bpGain;
    gWorkBuf->gains.stat.pow = powGain;
    gWorkBuf->gains.stat.def = defGain;
    gWorkBuf->gains.stat.speed = speedGain;
    gWorkBuf->gains.stat.stache = stacheGain;
    gWorkBuf->before.stats.stat.hp = stats->maxHpBase;
    gWorkBuf->before.stats.stat.bp = stats->maxBpBase;
    gWorkBuf->before.stats.stat.pow = stats->powBase;
    gWorkBuf->before.stats.stat.def = stats->defBase;
    gWorkBuf->before.stats.stat.speed = stats->speedBase;
    gWorkBuf->before.stats.stat.stache = stats->stacheBase;
    owner->step = index;
}

/* Draws the level. While the timer runs, the new number is also shown at four times its size (two affine sprites) in
 * the middle; then it shrinks into place. */
void level_number_draw_big(struct TaskNode *obj)
{
    s32 affineIndex;
    struct OamAffineParams *affine;
    u16 *oam;

    if (obj->timer == 0)
    {
        draw_digits_mario(obj->index, obj->x + 8, obj->y - 8, 0);
    }
    else if (--obj->timer != 0)
    {
        affineIndex = gWorld->affine.bits.affineNext--;
        affine = OAM_AFFINE(affineIndex);
        /* 4x zoom */
        affine->pa = 0x40;
        affine->pb = 0;
        affine->pc = 0;
        affine->pd = 0x40;
        /* two affine, double-size 32x32 objects sharing the affine slot */
        oam = gSys.oamCur;
        oam[4] = (0x44 - 0x20) | 0x300;
        oam[0] = (0x44 - 0x20) | 0x300;
        if (obj->index <= 8)
        {
            oam[5] = (affineIndex << 9) | (0x8000 | (0x68 - 0x20));
            oam[1] = (affineIndex << 9) | (0x8000 | (0x68 - 0x20));
        }
        else
        {
            oam[5] = (affineIndex << 9) | (0x8000 | (0x78 - 0x20));
            oam[1] = (affineIndex << 9) | (0x8000 | (0x78 - 0x20));
        }
        oam[2] = 0xB390;
        oam[6] = 0xB3A0;
        gSys.oamCur = oam + 8;
        draw_digits_mario(obj->index, obj->x + 8, obj->y - 8, 0);
    }
    else
    {
        obj->timer = 0xC0;
        enter_task_state(obj, level_number_shrink);
    }
}

/* The big number shrinks and moves to its place, where it replaces the old one. */
void level_number_shrink(struct TaskNode *obj)
{
    s32 affineIndex;
    struct OamAffineParams *affine;
    s32 x;
    s32 y;
    u16 *oam;

    obj->timer -= 0x13;
    if (obj->timer <= 0)
    {
        obj->index = (u32)obj->obj;
        if (obj->index == 0x10)
        {
            obj->x += 4;
        }
        obj->timer = 0;
        enter_task_state(obj, level_number_draw);
    }
    else
    {
        affineIndex = gWorld->affine.bits.affineNext--;
        affine = OAM_AFFINE(affineIndex);
        affine->pa = 0x100 - obj->timer;
        affine->pb = 0;
        affine->pc = 0;
        affine->pd = 0x100 - obj->timer;

        x = obj->x;
        if (obj->index <= 8)
        {
            x += DIV(((0x68 - x) * obj->timer) << 8, ((0x100 - obj->timer) * 3) << 8);
        }
        else
        {
            x += DIV(((0x78 - x) * obj->timer) << 8, ((0x100 - obj->timer) * 3) << 8);
            if (obj->index == 9)
            {
                x += 4;
            }
        }
        y = obj->y + DIV(((0x44 - obj->y) * obj->timer) << 8, ((0x100 - obj->timer) * 3) << 8);

        /* two affine, double-size 32x32 objects sharing the affine slot */
        oam = gSys.oamCur;
        oam[0] = oam[4] = ((y - 0x20) & 0xFF) | 0x300;
        oam[1] = oam[5] = ((x - 0x20) & 0x1FF) | (affineIndex << 9) | 0x8000;
        oam[2] = 0xB390;
        oam[6] = 0xB3A0;
        gSys.oamCur = oam + 8;
        draw_digits_mario(obj->index, obj->x + 8, obj->y - 8, 0);
    }
}

extern u16 gStatBarPictureId; /* gBattlePictureIds[PICTURE_STAT_BARS] */

/* timer of the digit roulette: frame within the current digit (low 11 bits), digit index above */
#define ROULETTE_FRAME_MASK 0x7FF
#define ROULETTE_DIGIT_SHIFT 11
extern const u8 gBonusDigitTable[];

/* The number of the level below the signs */
static inline struct TaskNode *level_number_add(s32 level)
{
    struct TaskNode *number = task_list_add(&gWorld->drawTasks, level_number_draw_big);

    number->x = 0x78;
    if (level <= 9)
        number->x = 0x74;
    number->y = 0x3A;
    number->index = to_bcd(level);
    number->timer = 0;
    return number;
}

/* The bro lands in the middle. The signs with his name and "level up" and the number of his level appear. */
void level_up_bro_lands(struct TaskNode *owner)
{
    struct ActorPart *bro;
    struct Sprite *sign;

    bro = owner->data;
    bro->body.dh += bro->body.work.vars[0];
    bro->body.posX += bro->body.u.dx;
    bro->body.posY += bro->body.dy;
    bro->body.posZ += bro->body.dh;
    if (bro->body.dh <= 0 && bro->body.targetZ >= bro->body.posZ)
    {
        bro->body.posX = bro->body.targetX;
        bro->body.posY = bro->body.targetY;
        bro->body.posZ = bro->body.targetZ;
        bro_stand(bro, 4);
        bro->body.sprite->flags.bits.mode = ANIM_HOLD_LAST;
        sign = sprite_create(SPRITE_LEVEL_UP, bro->id != PART_ID_MARIO, 0, 1);
        gWorld->nameSign = sign;
        sprite_show(sign);
        sign->x = 0x78;
        sign->y = 0x1C;
        sign = sprite_create(level_up_sign(), 0, 0, 1);
        gWorld->levelUpSign = sign;
        sprite_show(sign);
        sign->x = 0x78;
        sign->y = 0x40;
        sign->flags.bits.hold = 1;
        gWorld->levelNumber = level_number_add(bro->level);
        owner->fn = level_up_raise_level;
    }
}

/* After the pause the bro gets the next level and its gains (up to STAT_MAX), as long as it is not the last one and his
 * EXP are enough. Then tasks animate the "level up" sign and change the number. */
void level_up_raise_level(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        s32 index = owner->x;
        struct BroStats *hero = &gParty->bros[index];
        u8 level = hero->level;
        const struct LevelExp *levelRec = &gLevelExpTable[index][level];
        const struct LevelExp *prevRec = levelRec - 1;
        s32 newLevel = level;
        s32 hp = gWorkBuf->before.stats.stat.hp;
        s32 bp = gWorkBuf->before.stats.stat.bp;
        s32 pow = gWorkBuf->before.stats.stat.pow;
        s32 def = gWorkBuf->before.stats.stat.def;
        s32 speed = gWorkBuf->before.stats.stat.speed;
        s32 stache = gWorkBuf->before.stats.stat.stache;
        u32 threshold = prevRec->exp;
        struct TaskNode *task;

        if (threshold <= hero->exp && (newLevel == 1 || (levelRec - 2)->exp <= threshold))
        {
            prevRec = levelRec;
            newLevel++;
            hp += prevRec->inc[LEVEL_HP];
            bp += prevRec->inc[LEVEL_BP];
            pow += prevRec->inc[LEVEL_POW];
            def += prevRec->inc[LEVEL_DEF];
            speed += prevRec->inc[LEVEL_SPEED];
            stache += prevRec->inc[LEVEL_STACHE];
            LIMIT_STAT(hp)
            LIMIT_STAT(bp)
            LIMIT_STAT(pow)
            LIMIT_STAT(def)
            LIMIT_STAT(speed)
            LIMIT_STAT(stache)
        }
        hero->level = newLevel;
        gWorkBuf->after.stat.hp = hp;
        gWorkBuf->after.stat.bp = bp;
        gWorkBuf->after.stat.pow = pow;
        gWorkBuf->after.stat.def = def;
        gWorkBuf->after.stat.speed = speed;
        gWorkBuf->after.stat.stache = stache;
        task = late_task_add(level_up_banner_anim, gWorld->levelUpSign);
        task->timer = 0x46;
        if (index != 0)
            play_sound(SE_LUIGI_LEVEL_UP, -1);
        else
            play_sound(SE_MARIO_LEVEL_UP, -1);
        task = late_task_add(level_up_new_number, NULL);
        task->x = owner->x;
        task->data = owner->data;
        task->timer = 0x1E;
        owner->timer = 0x96;
        owner->fn = level_up_slide_start;
    }
}

/* After a pause everything starts to move to the left, 3 pixels a frame. */
void level_up_slide_start(struct TaskNode *owner)
{
    if (owner->timer > 0)
    {
        owner->timer--;
    }
    else
    {
        struct ActorPart *bro;

        owner->timer = 0x40;
        bro = owner->data;
        bro->body.posX -= 0x300;
        gWorld->nameSign->x -= 3;
        gWorld->levelNumber->x -= 3;
        gWorld->levelUpSign->x -= 3;
        owner->timer -= 3;
        owner->fn = level_up_slide_left;
    }
}

/* Moves the bro, the signs, the number and BG3 to the left. Once they are there, the six stats appear at the right,
 * which count up one after the other. */
void level_up_slide_left(struct TaskNode *owner)
{
    struct ActorPart *bro = owner->data;
    s32 overshoot;
    s32 i;
    s32 gain_x;
    s32 stat_x;
    s32 row_y;
    s32 row_y2;
    s32 width;

    bro->body.posX += -0x300;
    gWorld->nameSign->x -= 3;
    gWorld->levelNumber->x -= 3;
    gWorld->levelUpSign->x -= 3;
    REG_BUF_BG3HOFS += 3;
    owner->timer -= 3;
    overshoot = owner->timer - 0x18;
    if (overshoot > 0)
        return;
    if (overshoot != 0)
    {
        bro->body.posX -= overshoot << 8;
        gWorld->nameSign->x -= overshoot;
        gWorld->levelNumber->x -= overshoot;
        gWorld->levelUpSign->x -= overshoot;
        REG_BUF_BG3HOFS += overshoot;
        owner->timer -= overshoot;
    }
    owner->timer = 0;
    REG_BUF_BG3HOFS = 0;
    tile_window_clear_rect(gWorld->tileWindow, 1, 8, 4, 0xE, 0xD);
    if (bro->id == PART_ID_MARIO)
        tile_window_copy_rect(gWorld->tileWindow, 1, 3, 4, 0xE, 0xD,
                              BATTLE_PICTURE(gBattlePictureIds[PICTURE_MARIO]), 0x8000);
    else
        tile_window_copy_rect(gWorld->tileWindow, 1, 3, 4, 0xE, 0xD,
                              BATTLE_PICTURE(gBattlePictureIds[PICTURE_LUIGI]), 0x8000);
    width = 0xA8;
    i = 0;
    gain_x = 0x2A;
    stat_x = 0x28;
    row_y = 0x5D;
    row_y2 = 0x20;
    for (; i < 6; i++)
    {
        gWorld->resultCounts[i] = result_count_add(
            owner, gWorkBuf->after.list[i] - gWorkBuf->before.stats.list[i], gWorkBuf->before.stats.list[i],
            0x999, row_y2, row_y, row_y, 0xC, 0xC0, stat_x, width, gain_x, width);
        gain_x += 0x10;
        stat_x += 0x10;
        row_y += 0xC;
        row_y2 += 0xC;
    }
    owner->timer = 0;
    owner->fn = level_up_show_stats;
}

/* Draws the rope the bonus cursor hangs on: seven links between the top and the cursor. */
void bonus_cursor_draw_rope(struct TaskNode *owner)
{
    struct Sprite *sprite;
    u16 *oam;
    s32 x;
    s32 y;
    s32 rowLen;
    s32 i;

    if (gWorld->cursor == NULL)
    {
        owner->fn = NULL;
        return;
    }
    sprite = owner->obj;
    x = (sprite->x - 4) & 0x1FF;
    rowLen = sprite->y - owner->y - 0x12;
    if (sprite->anim == 4)
        rowLen = sprite->y - owner->y - 0xE;
    oam = gSys.oamCur;
    for (i = 0; i < 7; i++)
    {
        y = owner->y + DIV(i * rowLen, 6);
        oam[0] = (y & 0xFF) | 0x8000;
        oam[1] = x;
        oam[2] = 0xB0A5;
        oam += 4;
    }
    gSys.oamCur = oam;
}

/* The stats count up; the bar of each lights up when its number starts. A skips to the end of the count, another A
 * ends it. Then the bros's stats are stored and the cursor for the bonus comes in. */
void level_up_count_stats(struct TaskNode *owner)
{
    s32 i;
    u16 *cell;
    s32 layer;
    u32 row;
    u32 next;
    u16 timer;
    s16 signedTimer;

    i = 0;
    cell = &gStatBarPictureId;
    layer = 5;
    row = (u32)gBattlePictures;
    for (; i < 6; i++)
    {
        if (gWorld->resultCounts[i]->u.gain->until == owner->timer + 1)
            tile_window_copy_rect(gWorld->tileWindow, 0, 0xC, layer, 6, 2,
                                  (void *)(gBattlePictures[*cell] + row), 0x8200);
        layer += 2;
        next = row + 0x80;
        row = next;
    }
    timer = owner->timer;
    signedTimer = owner->timer;
    if (signedTimer <= 0x5B)
    {
        owner->timer = timer + 1;
        if (gSys.keys[1].pressed & A_BUTTON)
        {
            owner->timer = 0x5C;
            tile_window_copy_rect(gWorld->tileWindow, 0, 0xC, 5, 6, 0xC,
                                  BATTLE_PICTURE(gBattlePictureIds[PICTURE_STAT_BARS]), 0x8200);
        }
    }
    else if (signedTimer == 0x5C)
    {
        sound_stop_song(SE_STATS_COUNT);
        if (gSys.keys[1].pressed & A_BUTTON)
        {
            play_sound(SE_COUNT, -1);
            owner->timer++;
        }
    }
    else if (signedTimer <= 0xA4)
    {
        owner->timer = timer + 1;
        if (gSys.keys[1].pressed & A_BUTTON)
            owner->timer = 0xA5;
    }
    else
    {
        s32 index = owner->x;
        struct BroStats *hero = &gParty->bros[index];
        struct Actor *arrows;
        struct Actor *cursor;
        struct Sprite *sprite;
        s16 rowY;
        struct TaskNode *task;
        struct ActorPart *bro;

        hero->maxHpBase = gWorkBuf->after.stat.hp;
        hero->maxBpBase = gWorkBuf->after.stat.bp;
        hero->powBase = gWorkBuf->after.stat.pow;
        hero->defBase = gWorkBuf->after.stat.def;
        hero->speedBase = gWorkBuf->after.stat.speed;
        hero->stacheBase = gWorkBuf->after.stat.stache;
        arrows = actor_spawn(NULL, 0x401F, battle_map_camera_x(gWorld->battleMap) + 0x104,
                             battle_map_camera_y(gWorld->battleMap) + 0xA0, 0x84, 1, 1);
        gWorld->arrowsObj = arrows;
        SPRITE_SET_PRIORITIES(arrows->sprite, 0);
        arrows->mode.bits.noContact = 1;
        arrows->mode.bits.side = 3;
        gWorld->active = NULL;
        cursor_place(arrows->baseX / 0x100, arrows->baseY / 0x100,
                     0x70 - battle_map_camera_y(gWorld->battleMap), LEVEL_UP_CURSOR_COMES, SPRITE_LEVEL_UP);
        cursor = gWorld->cursor;
        rowY = 0x1C;
        sprite = cursor->sprite;
        task = task_list_add(&gWorld->drawTasks, bonus_cursor_draw_rope);
        task->y = rowY;
        task->obj = sprite;
        arrows->mode.bits.side = 3;
        bro = owner->data;
        sound_stop_song(SE_COUNT);
        bro_stand(bro, 5);
        owner->fn = bonus_cursor_slide_in;
        play_sound(SE_BONUS_CURSOR, -1);
    }
}

/* The bonus cursor and its arrows come in from the right, a pixel a frame, up to x 0xD0. */
void bonus_cursor_slide_in(struct TaskNode *owner)
{
    struct Actor *arrows = gWorld->arrowsObj;
    struct Actor *cursor = gWorld->cursor;
    s32 screenX;
    s32 screenY;
    s32 screenZ;
    s32 stopX;

    cursor->posX = arrows->posX -= 0x100;
    screenX = arrows->posX / 0x100;
    screenY = 0;
    screenZ = 0;
    battle_map_world_to_screen(gWorld->battleMap, &screenX, &screenY, &screenZ, 0);
    if (screenX <= 0xD0)
    {
        stopX = (battle_map_camera_x(gWorld->battleMap) << 8) + 0xD000;
        arrows->posX = stopX;
        cursor->posX = stopX;
        sprite_set_action(cursor, LEVEL_UP_CURSOR_TURNS, 0, 0);
        gWorld->commandCursor = 0;
        owner->fn = bonus_cursor_ready;
    }
}

/* Choosing the stat that gets the bonus: Up and Down move the cursor, which wraps around, A grabs the row. */
void bonus_choose_stat(struct TaskNode *owner)
{
    struct Actor *cursor = gWorld->cursor;
    struct Actor *arrows = gWorld->arrowsObj;
    s32 row = gWorld->commandCursor & CURSOR_ENTRY;

    if (gSys.keys[1].fired & DPAD_UP)
    {
        play_sound(SE_MENU_MOVE, -1);
        row--;
    }
    if (gSys.keys[1].fired & DPAD_DOWN)
    {
        play_sound(SE_MENU_MOVE, -1);
        row++;
    }
    if (row < 0)
    {
        row = 5;
        cursor_set_position(cursor->baseX / 0x100, cursor->baseY / 0x100,
                            0x20 - battle_map_camera_y(gWorld->battleMap));
    }
    if (row > 5)
    {
        row = 0;
        cursor_set_position(cursor->baseX / 0x100, cursor->baseY / 0x100,
                            0x70 - battle_map_camera_y(gWorld->battleMap));
    }
    if (row != gWorld->commandCursor)
    {
        s32 z;
        s32 x;
        s32 y;
        s32 cameraY;
        s32 rowY;

        /* the cursor slides to the new row, 16 pixels per row from y 0x30 */
        gWorld->commandCursor = row;
        cameraY = battle_map_camera_y(gWorld->battleMap);
        rowY = row << 4;
        rowY += 0x30;
        z = 0xA0 - (cameraY + rowY);
        x = cursor->baseX / 0x100;
        y = cursor->baseY / 0x100;
        cursor_place(x, y, z, 5, 0x7001);
    }
    if (gSys.keys[1].pressed & DPAD_UP)
        sprite_set_action(arrows, 1, 0, 0);
    else if (gSys.keys[1].pressed & DPAD_DOWN)
        sprite_set_action(arrows, 2, 0, 0);
    else if (gSys.keys[1].released & (DPAD_UP | DPAD_DOWN))
        sprite_set_action(arrows, 0, 0, 0);
    if (gSys.keys[1].pressed & A_BUTTON)
    {
        if (arrows->sprite->anim != 0)
            sprite_set_action(arrows, 0, 0, 0);
        sprite_set_action(cursor, LEVEL_UP_CURSOR_GRABS, 0, 0);
        play_sound(SE_MENU_CONFIRM, -1);
        owner->fn = bonus_roulette_start;
    }
}

/* 8.8 fixed point */
#define FACTOR_1_1 0x119
#define FACTOR_1_2 0x133
#define FACTOR_1_3 0x14C

/* Rolls the ten numbers (1-5) of the bonus roulette from two random rows of gBonusDigitTable. The table is chosen by how
 * far the stat is behind (or ahead of) what the bro should have at his level, so a neglected stat gets more, and the
 * numbers grow with the level. */
void bonus_digits_roll(u8 *digits, u32 level, u16 *statList, u16 *gains, u32 stat, s32 hero)
{
    s32 table[4][20];
    s32 stats[3];
    s32 value;
    s32 scale;
    double fGain;
    double fScale;
    s32 gain;
    s32 classScale;
    s32 adjusted;
    s32 acc;
    s32 j;
    s32 quotient;
    s32 pick;
    s32 prev;
    s32 i;
    s32 limit;
    s32 *st;

    value = statList[stat];
    gain = gains[stat];
    adjusted = 0;
    memcpy(table, gBonusDigitTable, sizeof table);

    if (hero == 0)
    {
        switch (stat)
        {
        case LEVEL_HP:
            classScale = FACTOR_1_3;
            scale = FACTOR_1_2;
            break;
        case LEVEL_BP:
            classScale = scale = FACTOR_1_2;
            break;
        case LEVEL_POW:
            classScale = scale = FACTOR_1_2;
            break;
        case LEVEL_SPEED:
            classScale = scale = FACTOR_1_2;
            break;
        case LEVEL_STACHE:
            classScale = scale = FACTOR_1_2;
            break;
        case LEVEL_DEF:
            classScale = scale = FACTOR_1_3;
            break;
        }
    }
    else
    {
        switch (stat)
        {
        case LEVEL_HP:
            classScale = FACTOR_1_1;
            scale = FACTOR_1_2;
            break;
        case LEVEL_BP:
            classScale = scale = FACTOR_1_2;
            break;
        case LEVEL_POW:
            classScale = scale = FACTOR_1_2;
            break;
        case LEVEL_SPEED:
            classScale = scale = FACTOR_1_1;
            break;
        case LEVEL_STACHE:
            classScale = scale = FACTOR_1_2;
            break;
        case LEVEL_DEF:
            classScale = scale = FACTOR_1_3;
            break;
        }
    }

    st = stats;
    fGain = gain;
    acc = fGain * 0.75 * 256.0;
    fScale = classScale * ((s32)level + gain);
    st[0] = acc + (s32)(fScale * 0.25);
    st[1] = (s32)(fGain * 0.5 * 256.0) + (s32)(fScale * 0.5);
    st[2] = (s32)(fGain * 0.25 * 256.0) + (s32)(fScale * 0.75);

    for (j = 0; j < 3; j++)
    {
        if ((value << 8) < stats[j])
            break;
    }

    quotient = (s32)(level << 8) / 5;
    if (quotient <= 0xFF)
        quotient = 0x100;
    scale = (scale * quotient) / 256;
    if (j == 1)
        scale = (((scale - 0x100) * 2) / 3) + 0x100;
    if (j == 2)
        scale = ((scale - 0x100) / 3) + 0x100;
    if (j == 3)
        scale = 0x100;

    pick = rand_below(4, mt19937_next()) * 5;
    for (i = 0; i < 5; i++)
    {
        digits[i] = (table[j][pick + i] * scale) / 1024 + 1;
        if (digits[i] > (s32)level / 10 + 3 || digits[i] > 5)
        {
            adjusted++;
            if (digits[i] > (s32)level / 10 + 3)
                digits[i] = (s32)level / 10 + 3;
            if (digits[i] > 5)
                digits[i] = 5;
        }
    }

    prev = pick;
    pick = rand_below(4, mt19937_next()) * 5;
    if (prev == pick)
        pick = rand_below(4, mt19937_next()) * 5;
    for (i = 0; i < 5; i++)
    {
        digits[5 + i] = (table[j][pick + i] * scale) / 1024 + 1;
        if (digits[5 + i] > (s32)level / 10 + 3 || digits[5 + i] > 5)
        {
            adjusted++;
            if (digits[5 + i] > (s32)level / 10 + 3)
                digits[5 + i] = (s32)level / 10 + 3;
            if (digits[5 + i] > 5)
                digits[5 + i] = 5;
        }
    }

    if (adjusted > 3)
    {
        adjusted /= 2;
        if (adjusted > 0)
        {
            limit = (s32)level / 10 + 3;
            do
            {
                j = 0;
                do
                {
                    j++;
                    i = rand_below(10, mt19937_next());
                    if (digits[i] == 5 || digits[i] == limit)
                    {
                        digits[i] /= 2;
                        j = 100;
                    }
                } while (j <= 31);
                adjusted--;
            } while (adjusted > 0);
        }
    }
}

/* Once the cursor has grabbed the row, the roulette with the ten numbers starts. */
void bonus_roulette_start(struct TaskNode *owner)
{
    struct Actor *cursor = gWorld->cursor;

    if (cursor->sprite->flags.bits.animDone)
    {
        s32 index = owner->x;
        struct BroStats *hero = &gParty->bros[index];

        bonus_digits_roll(gWorkBuf->bonusDigits, hero->level, gWorkBuf->after.list, gWorkBuf->gains.list,
                          gWorld->commandCursor, index);
        sprite_set_action(cursor, LEVEL_UP_CURSOR_WAITS, 0, 0);
        owner->timer = 0;
        owner->fn = bonus_roulette_run;
        play_sound(SE_BONUS_ROULETTE, -1);
    }
}

/* Draws a frame of the roulette and returns its new timer: the numbers follow each other every framesPerDigit frames and
 * roll in from above. The current one is in owner->index (decimal digits). */
u32 bonus_roulette_draw(struct TaskNode *owner, s32 framesPerDigit)
{
    u32 frame;
    s32 digit;
    u32 prevBcd;
    u32 angle;
    u32 rowY;

    frame = owner->timer & ROULETTE_FRAME_MASK;
    digit = owner->timer >> ROULETTE_DIGIT_SHIFT;
    if (frame == 0)
    {
        digit++;
        if (digit == BONUS_DIGIT_COUNT)
        {
            digit = 0;
        }
        owner->index = to_bcd(gWorkBuf->bonusDigits[digit]);
    }
    frame++;
    if (frame == framesPerDigit)
    {
        frame = 0;
    }
    if (digit != 0)
    {
        prevBcd = to_bcd(gWorkBuf->bonusDigits[digit - 1]);
    }
    else
    {
        prevBcd = to_bcd(gWorkBuf->bonusDigits[BONUS_DIGIT_COUNT - 1]);
    }
    rowY = gWorld->commandCursor * 0x10 + 0x28;
    /* roll progress: 0..63 is a quarter turn of the sine table */
    angle = UDIV(frame << 6, framesPerDigit);
    draw_big_number_rolling(owner->index, prevBcd, number_right_edge(owner->index, 0xB8), rowY, angle);
    return frame | digit << ROULETTE_DIGIT_SHIFT;
}

/* The roulette runs, 3 frames per number, until A stops it. B goes back to choosing the stat. */
void bonus_roulette_run(struct TaskNode *owner)
{
    struct Actor *cursor;

    owner->timer = bonus_roulette_draw(owner, 3);
    cursor = gWorld->cursor;
    if (gSys.keys[1].pressed & A_BUTTON)
    {
        owner->y = 1;
        play_sound(SE_MENU_CONFIRM, -1);
        owner->fn = bonus_roulette_slow_down;
    }
    else if (gSys.keys[1].pressed & B_BUTTON)
    {
        sprite_set_action(cursor, LEVEL_UP_CURSOR_GRABS, 0, 0xB);
        cursor->sprite->animSpeed = 0xF0;
        play_sound(SE_MENU_BACK, -1);
        owner->fn = bonus_cursor_ready;
        sound_stop_song(SE_BONUS_ROULETTE);
    }
}

/* The number that has come up stands still for ten frames, then a star bursts beside it. */
void bonus_roulette_stop(struct TaskNode *owner)
{
    s32 rowY = ((gWorld->commandCursor << 1) + 5) << 3;
    s32 value = owner->index;
    s32 rightEdge = number_right_edge(value, 0xB8);
    struct Sprite *sprite;

    draw_big_digits_mario(value, rightEdge, rowY, 0);
    if (++owner->timer > 9)
    {
        sprite = sprite_create(SPRITE_LEVEL_UP, LEVEL_UP_BURST, 0, 1);
        sprite_show(sprite);
        sprite->x = 0xB8;
        sprite->y = rowY + 0xA;
        sprite->depth = 0;
        owner->obj = sprite;
        owner->timer = 0;
        owner->fn = bonus_burst_wait;
        sound_stop_song(SE_BONUS_ROULETTE);
    }
}

/* The points of the bonus (decimal digits in owner->index) stand beside the row for ten frames, then they are added to the
 * bro's stat, and the row counts up. */
void bonus_add_points(struct TaskNode *owner)
{
    u8 statRow = gWorld->commandCursor;
    s32 rowY = (statRow * 2 + 5) * 8;
    s32 points = owner->index;
    s32 rightEdge = number_right_edge(points, 0xB8);

    draw_big_digits_mario(points, rightEdge, rowY, 0);
    if (++owner->timer > 9)
    {
        u16 bcd = owner->index;
        struct ResultCount *entry;
        struct BroStats *hero;

        owner->index = (bcd & 0xF) + ((s16)bcd >> 4) * 10;
        gWorld->resultCounts[statRow]->fn = NULL;
        entry = result_count_add(owner, owner->index, gWorkBuf->after.list[statRow], 0x999, 0, 0, 0x20, 0xC,
                                 (owner->index <= 9) ? 0xBC : 0xC0, rowY, 0xA8, (statRow << 4) + 0x2A, 0xA8);
        gWorld->resultCounts[statRow] = entry;
        hero = &gParty->bros[owner->x];
        switch (gWorld->commandCursor)
        {
        case BONUS_HP:
            ADD_POINTS(hero->maxHpBase, owner->index)
            break;
        case BONUS_BP:
            ADD_POINTS(hero->maxBpBase, owner->index)
            break;
        case BONUS_POW:
            ADD_POINTS(hero->powBase, owner->index)
            break;
        case BONUS_DEF:
            ADD_POINTS(hero->defBase, owner->index)
            break;
        case BONUS_SPEED:
            ADD_POINTS(hero->speedBase, owner->index)
            break;
        case BONUS_STACHE:
            ADD_POINTS(hero->stacheBase, owner->index)
            break;
        }
        owner->timer = 1;
        owner->fn = bonus_count_up;
    }
}

/* The stat counts up by the bonus; then the bro shows his pose again. */
void bonus_count_up(struct TaskNode *owner)
{
    struct ActorPart *bro;

    if (owner->timer <= 0x2B)
    {
        if (owner->timer == 0x20)
            play_sound(SE_COUNT, -1);
        owner->timer++;
    }
    else
    {
        sound_stop_song(SE_COUNT);
        bro = owner->data;
        bro_stand(bro, 6);
        bro->body.sprite->flags.bits.mode = ANIM_HOLD_LAST;
        owner->fn = level_up_wait_pose;
    }
}

extern void *const gHintControls[];
extern void *const gHintControlsOneBlock[];
extern void *const *gHintTexts[][3];

struct Actor;
extern u8 gHeapTagGameOverWipe[];
struct PaletteFader;

/* A ends the level up: the bro's stats are worked out anew, and the next level up starts, of the same bro at once, of the
 * other one after this one has gone back. Without another one the battle ends. */
void level_up_wait_key(struct TaskNode *owner)
{
    struct BroStats *stats;
    struct ActorPart *bro;
    struct TaskNode *task;
    s32 index;

    if ((gSys.keys[1].pressed ^ A_BUTTON) & A_BUTTON)
    {
        return;
    }
    index = owner->x;
    stats = &gParty->bros[index];
    party_update_stats(index);
    bro = owner->data;
    bro->level = stats->level;
    level_up_find_bro(owner);
    if (owner->fn != battle_end_load_bros)
    {
        if (owner->data != bro)
        {
            task = task_list_add(&gWorld->lateTasks, level_up_bro_returns);
            task->data = bro;
            battle_fade_resume(1, -1);
            gWorld->fader->fadeFrames = 0x20;
            gWorld->fader->fadeLevel = 0xC;
            owner->fn = level_up_wait_load;
        }
        else
        {
            owner->fn = level_up_bro_jumps;
        }
    }
}

/* Draws the border at the top and the bottom of the screen; level_up_border_anim moves it. */
void level_up_border_start(struct TaskNode *owner)
{
    tile_window_copy_rect(gWorld->tileWindow, 1, 0, 0, 0x1E, 2,
                          BATTLE_PICTURE(gBattlePictureIds[PICTURE_BORDER]), 0x8000);
    tile_window_copy_rect(gWorld->tileWindow, 1, 0, 0x12, 0x1E, 2,
                          BATTLE_PICTURE(gBattlePictureIds[PICTURE_BORDER]), 0x8000);
    owner->x = 0; /* border frame */
    owner->timer = 0;
    owner->fn = level_up_border_anim;
}

/* The border changes between its two frames every 13 frames. */
void level_up_border_anim(struct TaskNode *owner)
{
    u16 timer = owner->timer;
    s32 ticks = timer + 1;

    owner->timer = ticks;
    if ((s16)ticks > 12)
    {
        owner->timer = 0;
        owner->x = owner->x ^ 1;
        tile_window_copy_rect(gWorld->tileWindow, 1, 0, 0, 0x1E, 2,
                              (u16 *)BATTLE_PICTURE(gBattlePictureIds[PICTURE_BORDER]) + owner->x * 2,
                              0x8000);
        tile_window_copy_rect(gWorld->tileWindow, 1, 0, 0x12, 0x1E, 2,
                              (u16 *)BATTLE_PICTURE(gBattlePictureIds[PICTURE_BORDER]) + owner->x * 2,
                              0x8000);
    }
}

/* The bro goes back to his place, 4 pixels a frame. */
void level_up_bro_returns(struct TaskNode *owner)
{
    struct ActorPart *obj;
    s16 stepX;
    s16 stepY;
    s16 stepH;

    obj = owner->data;
    if (set_velocity_3d(&stepX, &stepY, &stepH, obj->homeX - obj->body.posX, obj->homeY - obj->body.posY,
                        obj->homeZ - obj->body.posZ, 0x400) > 0x480)
    {
        obj->body.posX += stepX;
        obj->body.posY += stepY;
        obj->body.posZ += stepH;
    }
    else
    {
        SPRITE_SET_PRIORITIES(obj->body.sprite, 2);
        obj->body.posX = obj->homeX;
        obj->body.posY = obj->homeY;
        obj->body.posZ = obj->homeZ;
        owner->fn = NULL;
    }
}

/* After a pause the digits of the new level are copied to the tiles of the big number, and the stars appear. */
void level_up_new_number(struct TaskNode *owner)
{
    u32 digits;
    u8 *vram;
    s32 index;
    struct BroStats *hero;

    if (owner->timer > 0)
    {
        owner->timer--;
    }
    else
    {
        index = owner->x;
        hero = &gParty->bros[index];
        digits = to_bcd(hero->level);
        gWorld->levelNumber->obj = (void *)digits;
        gWorld->levelNumber->timer = 0x1E;
        vram = (u8 *)OBJ_VRAM;
        MEM_FILL(0, vram + 0x7200, 0x400);
        MEM_COPY(vram + ((digits & 0xF) * 2 + 0x49) * 0x20, vram + 0x72C0, 0x20);
        MEM_COPY(vram + ((digits & 0xF) * 2 + 0x4A) * 0x20, vram + 0x7340, 0x20);
        digits >>= 4;
        if (digits != 0)
        {
            MEM_COPY(vram + ((digits & 0xF) * 2 + 0x49) * 0x20, vram + 0x74A0, 0x20);
            MEM_COPY(vram + ((digits & 0xF) * 2 + 0x4A) * 0x20, vram + 0x7520, 0x20);
        }
        owner->fn = level_up_ring_start;
    }
}

/* Shows the big picture of the bro and lets a ring of twelve stars burst from the middle. */
void level_up_ring_start(struct TaskNode *owner)
{
    struct ActorPart *bro;
    struct Actor *orbit;
    struct DrawNode *orbitLink;
    struct SpriteNode *node;
    s32 i;
    u32 angle;
    s32 x;
    s32 y;

    if (gWorld->levelNumber->timer > 0)
    {
        return;
    }
    bro = owner->data;
    if (bro->id == PART_ID_MARIO)
    {
        tile_window_copy_rect(gWorld->tileWindow, 1, 8, 4, 0xE, 0xD,
                              BATTLE_PICTURE(gBattlePictureIds[PICTURE_MARIO]), 0x8000);
    }
    else
    {
        tile_window_copy_rect(gWorld->tileWindow, 1, 8, 4, 0xE, 0xD,
                              BATTLE_PICTURE(gBattlePictureIds[PICTURE_LUIGI]), 0x8000);
    }
    x = battle_map_camera_x(gWorld->battleMap) + 0x78;
    y = battle_map_camera_y(gWorld->battleMap) + 0xA0;
    orbit = actor_spawn(NULL, SPRITE_LEVEL_UP, x, y, 0x50, 0, 1);
    sprite_set_action(orbit, LEVEL_UP_STAR, 0, 0);
    SPRITE_SET_PRIORITIES(orbit->sprite, 0);
    orbit->work.circle.radius = 0x30;
    orbit->posX += (gCosineTable[0] / 0x40) * orbit->work.circle.radius;
    orbit->posZ += (gSineTable[0] / 0x40) * orbit->work.circle.radius;
    orbitLink = draw_node_take();
    orbit->node = orbitLink;
    orbitLink->sprite = orbit->sprite;
    orbitLink->chain = ACTOR_NODE(orbit);
    for (i = 1; i < 12; i++)
    {
        angle = UDIV(i << 8, 0xC);
        node = sprite_node_alloc(
            orbit->baseX + (gCosineTable[angle & 0xFF] / 0x40) * orbit->work.circle.radius, orbit->baseY,
            orbit->baseZ + (gSineTable[angle & 0xFF] / 0x40) * orbit->work.circle.radius);
        node->next = orbit->nodes;
        orbit->nodes = node;
    }
    gWorld->ringObj = orbit;
    owner->fn = level_up_ring_grow;
    play_sound(SE_LEVEL_UP_STARS, -1);
}

/* The ring grows by 6 pixels a frame until it has left the screen. */
void level_up_ring_grow(struct TaskNode *owner)
{
    struct Actor *chain;
    struct SpriteNode *node;
    s32 *scale;
    s32 i;
    u32 angle;
    s32 centerX;

    chain = gWorld->ringObj;
    chain->work.circle.radius += 6;
    for (node = ACTOR_NODE(chain), i = 0; i < 12; i++)
    {
        angle = UDIV(i << 8, 0xC);
        scale = &chain->work.circle.radius;
        centerX = (battle_map_camera_x(gWorld->battleMap) << 8) + 0x7800;
        node->x = centerX + (gCosineTable[angle & 0xFF] / 0x40) * *scale;
        node->z = (gSineTable[angle & 0xFF] / 0x40) * *scale + 0x5000;
        node = node->next;
    }
    if (chain->work.circle.radius > 159)
    {
        actor_release(chain);
        gWorld->ringObj = NULL;
        owner->timer = 0x28;
        owner->fn = NULL;
    }
}

/* The bro takes over his stats from the party data. */
#define BRO_LOAD_STATS(bro)                                    \
    {                                                          \
        struct BroStats *stats = gParty->bros - (bro)->id - 1; \
                                                               \
        (bro)->body.mode.bits.side = SIDE_HERO;                \
        (bro)->level = stats->level;                           \
        (bro)->hp = stats->hp != 0 ? stats->hp : 1;            \
        (bro)->maxHp = stats->maxHp;                           \
        (bro)->speed = stats->speed;                           \
        (bro)->pow = stats->pow;                               \
        (bro)->def = stats->def;                               \
        (bro)->stache = stats->stache;                         \
        (bro)->bp = stats->bp;                                 \
        (bro)->maxBp = stats->maxBp;                           \
        (bro)->gearEffect[0] = stats->gearStat[1] + 1;         \
        (bro)->gearEffect[1] = stats->gearStat[3] + 1;         \
        (bro)->gearEffect[2] = stats->gearStat[4] + 1;         \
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
    else if (gWorld->turnFlags.bits.scriptOver && (u8)palette_fade_state(gWorld->fader) == 0)
    {
        if (gWorld->heroesLeft == 0 && !gWorld->ko.bits.gameOver)
        {
            game_over_start();
            return;
        }
        if (!gWorld->turnFlags.bits.menuOpen)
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
    {
        gWorld->hintTextIndex = 0;
    }
    gWorld->hintTexts[0] = gHintTexts[entry][0] != NULL ? gHintTexts[entry][0][gSys.lang] : NULL;
    gWorld->hintTexts[1] = gHintTexts[entry][1] != NULL ? gHintTexts[entry][1][gSys.lang] : NULL;
    gWorld->hintTexts[2] = gHintTexts[entry][2] != NULL ? gHintTexts[entry][2][gSys.lang] : NULL;
}

/* The next text of the hint window. The second one is a table of the controls, 8 (enum HintMode) for each bro; there is
 * another table for a ring with only one block. */
u8 *hint_text_next(void)
{
    void *text;
    u8 index;

    do
    {
        index = gWorld->hintTextIndex;
        text = gWorld->hintTexts[index];
        if (index == 2)
        {
            gWorld->hintTextIndex = 0;
        }
        else
        {
            gWorld->hintTextIndex = index + 1;
        }
    } while (text == NULL);
    /* the text just taken was the second one */
    if (gWorld->hintTextIndex == 2)
    {
        if (gWorld->commandCount <= 1 && text == gHintControls[gSys.lang])
        {
            text = gHintControlsOneBlock[gSys.lang];
        }
        if (gWorld->active->id == ~1)
        {
            text = ((void **)text)[gWorld->hintMode + 8];
        }
        else
        {
            text = ((void **)text)[gWorld->hintMode];
        }
    }
    return text;
}

/* 1 when nothing is going on in the battle, so its next state may start: no task that blocks it, nobody who falls or
 * is held. A popup that is still busy costs one more frame. */
u8 battle_is_idle(void)
{
    s32 i;

    if (gWorld->blockingTasks != NULL)
        return 0;
    if (gWorld->modelTasks != NULL)
        return 0;
    if (gWorld->displayFlags.bits.popupBusy)
    {
        gWorld->displayFlags.bits.popupBusy = 0;
        return 0;
    }
    for (i = 0; i < 8; i++)
    {
        if (gWorld->slots[i]->battleFlags.bits.goingDown)
            return 0;
        if (gWorld->slots[i]->body.mode.bits.hold)
            return 0;
    }
    return 1;
}

/* Adds `amount` (up to 9) of a reward to the list of the result screen. The list is sorted and holds four. */
void reward_add(s32 icon, s32 amount)
{
    s32 i;
    s32 j;

    for (i = 0; i < gWorld->status.bits.count; i++)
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
    if (gWorld->status.bits.count > 3)
    {
        return;
    }
    for (j = gWorld->status.bits.count; j > i; j--)
    {
        gWorkBuf->rewardCounts[j] = gWorkBuf->rewardCounts[j - 1];
        gWorkBuf->rewards[j] = gWorkBuf->rewards[j - 1];
    }
    gWorkBuf->rewardCounts[j] = amount;
    gWorkBuf->rewards[j] = icon;
    gWorld->status.bits.count++;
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
    count = gWorld->status.bits.count;
    for (i = 0, sys2 = &gSys; i < count; i++)
    {
        switch (gWorkBuf->rewards[i] >> 7)
        {
        case GOODS_BADGE:
            icon = 0xC;
            break;
        case GOODS_PANTS:
            icon = (gPantsTable + (gWorkBuf->rewards[i] & 0x7F))->wearers + 0xC;
            break;
        case GOODS_BEAN:
            icon = (gWorkBuf->rewards[i] & 0x7F) + 8;
            break;
        case GOODS_ITEM:
            icon = (gItemTable + (gWorkBuf->rewards[i] & 0x7F))->icon;
            break;
        }
        *dst++ = (i * 11 + 0x32) & 0xFF;
        *dst++ = 0x77;
        *dst = (icon + 0xA8) | (((icon == 5 || icon == 7 || icon == 8 || icon == 9) + 0xB) << 12);
        dst += 2;
    }
    sys2->oamCur = dst;
}

/* The scene in which one bro (number soloCount) has found out that their attack has an advanced form and tells the
 * other (brosCount) about it, with emotes and gestures */

/* Actions of SPRITE_EMOTE; gEmoteDurations has their times */
enum HintEmote
{
    EMOTE_NOTICES = 0,
    EMOTE_ASKS = 1,
    EMOTE_IDEA = 3
};

/* Puts an emote over a bro; it stops at its last picture. */
#define EMOTE_OVER_BRO(emote, bro)                                                  \
    (emote)->x = (bro)->baseX / 0x100;                                              \
    (emote)->y = ((bro)->baseY - (bro)->baseZ) / 0x100 + (bro)->ofsY - (bro)->ofsZ; \
    (emote)->flags.bits.mode = ANIM_HOLD_LAST;

/* The first bro has an idea. */
void hint_scene_notice(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else if (!(u8)is_unpacking())
    {
        struct ActorPart *hero = gWorld->slots[gWorld->soloCount + SLOT_MARIO];
        struct Actor *pose = &hero->body;
        struct Sprite *emote;

        sprite_set_action(&hero->body, 0, gWorld->soloCount ? SPRITE_LUIGI_HINT : SPRITE_MARIO_HINT, 0);
        emote = sprite_create(SPRITE_EMOTE, EMOTE_IDEA, 2, 0);
        owner->obj = emote;
        sprite_show(emote);
        EMOTE_OVER_BRO(emote, pose)
        owner->timer = gEmoteDurations[EMOTE_IDEA];
        owner->fn = hint_scene_other_turns;
        play_sound(gWorld->soloCount ? 0xFD : 0xEF, -1);
    }
}

/* The other bro turns to him. */
void hint_scene_other_turns(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        sprite_hide(owner->obj);
        sprite_set_action(&gWorld->slots[gWorld->brosCount + SLOT_MARIO]->body, gWorld->brosCount ? 1 : 4,
                          gWorld->brosCount ? SPRITE_LUIGI_LOOK : SPRITE_MARIO_LOOK, 0);
        owner->timer = 0x10;
        enter_task_state(owner, hint_scene_other_asks);
    }
}

/* The other bro asks. */
void hint_scene_other_asks(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        struct ActorPart *hero = gWorld->slots[gWorld->brosCount + SLOT_MARIO];
        struct Actor *pose = &hero->body;
        struct Sprite *emote = owner->obj;

        sprite_set_anim(emote, EMOTE_ASKS, -1, NULL, 0);
        sprite_show(emote);
        EMOTE_OVER_BRO(emote, pose)
        owner->timer = gEmoteDurations[EMOTE_ASKS];
        owner->fn = hint_scene_asked;
        play_sound(0x29, -1);
    }
}

/* The first bro says what he has found out, in a speech bubble of the language */
void hint_scene_tell(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        struct Actor *body = &gWorld->slots[gWorld->soloCount + SLOT_MARIO]->body;
        struct Sprite *emote = owner->obj;

        sprite_set_action(body, 1, 0, 0);
        body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        switch (gSys.lang)
        {
        case LANG_ENGLISH:
            hidden_sprite_set_id(emote, 0x2088);
            break;
        case LANG_FRENCH:
            hidden_sprite_set_id(emote, 0x20A2);
            break;
        case LANG_GERMAN:
            hidden_sprite_set_id(emote, 0x209E);
            break;
        case LANG_ITALIAN:
            hidden_sprite_set_id(emote, 0x209A);
            break;
        case LANG_SPANISH:
            hidden_sprite_set_id(emote, 0x20A6);
            break;
        }
        sprite_set_anim(emote, 6, -1, NULL, 0);
        sprite_show(emote);
        EMOTE_OVER_BRO(emote, body)
        play_sound(0x155, -1);
        owner->timer = 0x40;
        enter_task_state(owner, hint_scene_told);
    }
}

/* The other bro does not get it at once. */
void hint_scene_other_wonders(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        struct ActorPart *hero = gWorld->slots[gWorld->brosCount + SLOT_MARIO];
        struct Actor *pose = &hero->body;
        struct Sprite *emote = owner->obj;

        hidden_sprite_set_id(emote, SPRITE_EMOTE);
        sprite_set_anim(emote, EMOTE_NOTICES, -1, NULL, 0);
        sprite_show(emote);
        EMOTE_OVER_BRO(emote, pose)
        owner->timer = gEmoteDurations[EMOTE_NOTICES];
        owner->fn = hint_scene_other_gets_it;
        play_sound(0x28, -1);
    }
}

/* Now he has understood. */
void hint_scene_other_gets_it(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        struct Actor *hero;

        hidden_sprite_release(owner->obj);
        hero = &gWorld->slots[gWorld->brosCount + SLOT_MARIO]->body;
        sprite_set_action(hero, 3, gWorld->brosCount ? SPRITE_LUIGI_HINT : SPRITE_MARIO_HINT, 0);
        hero->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        owner->fn = hint_scene_cheer;
        play_sound(gWorld->brosCount ? 0x102 : 0xE9, -1);
    }
}

/* Both are happy. */
void hint_scene_cheer(struct TaskNode *owner)
{
    struct Actor *body;

    body = &gWorld->slots[gWorld->brosCount + SLOT_MARIO]->body;
    if (body->sprite->flags.bits.animDone)
    {
        sprite_set_action(body, gWorld->brosCount ? 1 : 4,
                          gWorld->brosCount ? SPRITE_LUIGI_LOOK : SPRITE_MARIO_LOOK, 0);
        body = &gWorld->slots[gWorld->soloCount + SLOT_MARIO]->body;
        sprite_set_action(body, 3, 0, 0);
        body->sprite->flags.bits.mode = ANIM_HOLD_LAST;
        owner->fn = hint_scene_cheer_end;
        play_sound(0x53, -1);
    }
}

/* They go back to their fighting stance, and the next turn starts. */
void hint_scene_end(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        sprite_set_action(&gWorld->slots[gWorld->soloCount + SLOT_MARIO]->body, -1, -1, 0);
        sprite_set_action(&gWorld->slots[gWorld->brosCount + SLOT_MARIO]->body, -1, -1, 0);
        gWorld->displayFlags.bits.perfect = 0;
        owner->fn = turn_check_sides;
    }
}

/* Game over, second step: once the timer has run out and nothing else is busy, shows the "game over" sprite of
 * the language (SPRITE_GAME_OVER) just above the screen and darkens every palette except its own and those of the fallen
 * heroes, whose panels go. */
void game_over_show_text(struct TaskNode *owner)
{
    s32 i;
    struct Sprite *menu;
    u32 heroMask;
    u32 menuMask;
    s32 objMask;
    u32 bgMask;

    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else if (!(u8)is_unpacking())
    {
        for (i = 0; i < 8; i++)
            palette_anim_stop(gWorld->fader, i, 0);

        menu = sprite_create(SPRITE_GAME_OVER, gSys.lang, 0, 1);
        gWorld->nameSign = menu;
        sprite_show(menu);
        menu->x = 0x78;
        menu->y = 0xFFF0; /* -16: just above the screen, game_over_text_falls brings it down */
        menu->depth = 0;
        menu->flags.bits.hold = 1;
        bgMask = 0xFFFF;
        heroMask = gWorld->heroes[0]->body.sprite->palMask;
        menuMask = menu->palMask;
        if (gWorld->heroes[1] != NULL)
        {
            objMask = ~(gWorld->heroes[1]->body.sprite->palMask | heroMask | menuMask);
        }
        else
        {
            objMask = ~(heroMask | menuMask);
        }
        battle_fade_start(4, 0, 0x40, bgMask, (u16)objMask);
        hp_panels_close();
        owner->timer = 0x10;
        owner->fn = game_over_wait_panels;
    }
}

/* Game over: the text comes down 16 pixels a frame until y 0x60, where its animation starts and a sound plays;
 * 0x60 frames later the screen closes. */
void game_over_text_falls(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        struct Sprite *menu = gWorld->nameSign;
        s32 newY;

        newY = (u16)menu->y + 0x10;
        menu->y = newY;
        if ((s16)newY > 0x5F)
        {
            menu->y = 0x60;
            menu->flags.bits.hold = 0;
            menu->flags.bits.mode = ANIM_HOLD_LAST;
            owner->timer = 0x60;
            owner->fn = game_over_wipe_start;
            play_sound(0x8B, -1);
        }
    }
}

/* Game over: a circle closes around the hero who fell last. It would take 360 frames, but the next states
 * change its time so that it closes ever faster, stands still for a moment and then closes for good. */
void game_over_wipe_start(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        struct World *world = gWorld;
        struct Actor *pose;
        void *task;

        pose = &world->heroes[world->heroes[1] != NULL && world->ko.bits.hero]->body;
        gWorkBuf->before.wipeCircle.x = pose->baseX / 0x100;
        gWorkBuf->before.wipeCircle.y = (pose->baseY - pose->baseZ) / 0x100 - 8;
        gWorkBuf->before.wipeCircle.radius = 0xF0;
        task = heap_new(0x44, 0, gHeapTagGameOverWipe, 0);
        world->screen.wipe = wipe_init(task, 7, gHeapTagGameOverWipe, WIPE_CIRCLE_CLOSE, 360,
                                       &gWorkBuf->before.wipeCircle, 0, 0x37, game_over_wipe_done);
        owner->fn = game_over_prepare_bg;
    }
}

/* Game over: the circle closes, each frame faster (step, 8.8 frames, grows by 0x19). When the timer runs out,
 * the fallen hero's voice is heard and the circle stops for a moment. */
void game_over_wipe_close(struct TaskNode *owner)
{
    s32 left = (u16)gWorld->screen.wipe->time.left - 1;

    gWorld->screen.wipe->time.left = left - owner->step / 256;
    owner->step += 0x19;
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        play_sound(gWorld->ko.bits.hero ? 0xFA : 0xE8, -1);
        owner->timer = 0x28;
        owner->fn = game_over_wipe_pause;
    }
}

/* The game over circle has closed: makes all palettes black and lets a task end the scene 0x20 frames later. */
void game_over_wipe_done(void *shape)
{
    gWorld->fader->savedFrames = 0;
    MEM_FILL(0, BG_PALETTE(0), 0x200);
    MEM_FILL(0, OBJ_PALETTE(0), 0x200);
    gSys.objPalDirty = 0xFFFF;
    gSys.bgPalDirty = 0xFFFF;
    ((struct TaskNode *)late_task_add(game_over_end, NULL))->timer = 0x20;
}

void game_over_end(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        gWorld->turnFlags.bits.menuOpen = 0;
        owner->fn = NULL;
    }
}

/* Game over: the circle closes for good, each frame faster (see game_over_wipe_close). */
void game_over_wipe_finish(struct TaskNode *owner)
{
    struct WipeTime *time = &gWorld->screen.wipe->time;
    s32 left = (u16)time->left - 1;

    time->left = left - owner->step / 256;
    owner->step += 0x19;
    time = &gWorld->screen.wipe->time;
    if (time->left <= 0)
    {
        time->left = 0;
        owner->fn = NULL;
    }
}

/* Game over: makes up for the frame the wipe takes itself, so it stands still while the timer runs. */
void game_over_wipe_pause(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        gWorld->screen.wipe->time.left++;
        owner->timer--;
    }
    else
    {
        owner->step = 0;
        owner->fn = game_over_wipe_finish;
    }
}

/* Game over: puts BG2 behind and fills the first tile with colour 1, then lets the circle close for 0x40
 * frames. */
void game_over_prepare_bg(struct TaskNode *owner)
{
    REG_BUF_BG2CNT |= 1;
    REG_BUF_BG3HOFS = REG_BUF_BG3VOFS = 0;
    MEM_FILL(0x11111111, BG_TILES(2, 0), 0x20);
    owner->timer = 0x40;
    owner->step = 0;
    owner->fn = game_over_wipe_close;
}

void game_over_wait_panels(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else if (((u32)gWorld->hpPanels[0] | (u32)gWorld->hpPanels[1]) == 0)
    {
        battle_fade_hold();
        owner->timer = 0x20;
        owner->fn = game_over_text_falls;
    }
}

/* The battle is lost: loads the "game over" sprite (SPRITE_GAME_OVER) and starts the scene as a task of its own. */
void game_over_start(void)
{
    struct World *world = gWorld;

    world->ko.bits.gameOver = 1;
    world->turnFlags.bits.menuOpen = 1;
    load_sprite_tiles(SPRITE_GAME_OVER);
    load_sprite_tile_map(SPRITE_GAME_OVER);
    MEM_FILL(0x80008000, BG_MAP(31), 0x500);
    ((struct TaskNode *)late_task_add(game_over_show_text, NULL))->timer = 0;
}

void hint_scene_cheer_end(struct TaskNode *owner)
{
    struct ActorPart *hero = gWorld->slots[gWorld->soloCount + SLOT_MARIO];

    if (hero->body.sprite->flags.bits.animDone)
    {
        owner->timer = 8;
        enter_task_state(owner, hint_scene_end);
    }
}

void hint_scene_gesture(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        sprite_set_action(&gWorld->slots[gWorld->soloCount + SLOT_MARIO]->body, 2, 0, 0);
        owner->timer = 0x20;
        enter_task_state(owner, hint_scene_other_wonders);
        play_sound(gWorld->soloCount ? 0x103 : 0xF3, -1);
    }
}

void hint_scene_told(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        sprite_hide(owner->obj);
        owner->timer = 0x20;
        enter_task_state(owner, hint_scene_gesture);
    }
}

void hint_scene_asked(struct TaskNode *owner)
{
    if (owner->timer != 0)
    {
        owner->timer--;
    }
    else
    {
        sprite_hide(owner->obj);
        owner->timer = 0x10;
        enter_task_state(owner, hint_scene_tell);
    }
}

/* The bros find out that their attack has an advanced form (hint_scene_*): the first bro (number soloCount)
 * tells the other (brosCount) about it. */
void hint_scene_start(struct TaskNode *owner)
{
    s32 standingCode;

    load_sprite_tiles(SPRITE_MARIO_HINT);
    load_sprite_tiles(SPRITE_LUIGI_HINT);
    standingCode = gWorld->brosCount ? SPRITE_LUIGI_LOOK : SPRITE_MARIO_LOOK;
    load_sprite_tiles(standingCode);
    load_sprite_tile_map(SPRITE_MARIO_HINT);
    load_sprite_tile_map(SPRITE_LUIGI_HINT);
    load_sprite_tile_map(gWorld->brosCount ? SPRITE_LUIGI_LOOK : SPRITE_MARIO_LOOK);
    owner->timer = 4;
    enter_task_state(owner, hint_scene_notice);
}

/* One Mushroom, in 6% of all cases two, in 2% three. */
void reward_add_mushrooms(void)
{
    s32 roll = rand_below(100, mt19937_next());
    s32 tier;

    tier = roll >= 0;
    if (roll > 0x5B)
    {
        tier++;
    }
    if (roll > 0x61)
    {
        tier++;
    }
    reward_add(0x200, tier);
}

/* Adds one of the two items an enemy may drop: the first for certain (sure != 0), else the second when a roll
 * of 0-30 is below its weight plus bonus. */
void reward_add_drop(const struct PartTemplate *template, s32 bonus, s32 sure)
{
    u32 item;

    if (template == NULL)
    {
        return;
    }
    if (sure == 0)
    {
        if (template->dropWeight1 + bonus <= rand_below(0x1F, mt19937_next()))
        {
            return;
        }
        item = template->dropItem1;
    }
    else
    {
        item = template->dropItem0;
    }
    if (item != 0)
    {
        reward_add(item, 1);
    }
}

/* Has the signs under the bros show how the attack that the actor starts is dodged. */
void dodge_signs_show_attack(struct Actor *obj)
{
    gWorld->dodge = obj->attack->dodge;
    dodge_signs_update();
}

/* Picks which text of the hint window is shown (its row in the table of the second text). */
void hint_window_set_mode(u8 mode)
{
    gWorld->hintMode = mode;
    gWorld->displayFlags.bits.textChanged = 1;
}

/* After a pause the "level up" sign, back in its place, plays its animation once. */
void level_up_banner_anim(struct TaskNode *owner)
{
    struct Sprite *sprite = owner->obj;

    if (owner->timer > 0)
    {
        owner->timer--;
    }
    else
    {
        sprite->flags.bits.hold = 0;
        sprite->x = 0x78;
        sprite->y = 0x40;
        sprite->flags.bits.mode = ANIM_HOLD_LAST;
        owner->fn = NULL;
    }
}

/* Waits for the end of the bro's pose. */
void level_up_wait_pose(struct TaskNode *owner)
{
    struct ActorPart *bro = owner->data;

    if (bro->body.sprite->flags.bits.animDone)
    {
        owner->fn = level_up_wait_key;
    }
}

/* Shows the number until the star has burst. */
void bonus_burst_wait(struct TaskNode *owner)
{
    s32 rowY = (gWorld->commandCursor << 4) + 0x28;
    s32 number = owner->index;
    s32 rightX = number_right_edge(number, 0xB8);
    struct Sprite *sprite;

    draw_big_digits_mario(number, rightX, rowY, 0);
    sprite = owner->obj;
    if (sprite->flags.bits.animDone)
    {
        hidden_sprite_release(sprite);
        owner->timer = 0;
        owner->fn = bonus_show_points;
    }
}

/* The roulette gets slower with every number (owner->y) and stops after the eighth. */
void bonus_roulette_slow_down(struct TaskNode *owner)
{
    u32 cycle = bonus_roulette_draw(owner, owner->y * 3);
    u32 masked;

    owner->timer = cycle;
    masked = cycle & 0x7FF;
    if (masked == 0)
    {
        if (owner->y++ > 7)
        {
            owner->timer = 0;
            owner->fn = bonus_roulette_stop;
        }
    }
}

/* Once the cursor has turned, it points at the row. */
void bonus_cursor_ready(struct TaskNode *owner)
{
    struct Actor *cursor = gWorld->cursor;

    if (cursor->sprite->flags.bits.animDone)
    {
        sprite_set_action(cursor, LEVEL_UP_CURSOR_POINTS, 0, 0);
        cursor->sprite->animSpeed = 0x10;
        owner->fn = bonus_choose_stat;
    }
}

/* Draws the bars behind the stats, still dark, and the border. */
void level_up_show_stats(struct TaskNode *owner)
{
    REG_BUF_BG3HOFS = 0;
    tile_window_copy_rect(gWorld->tileWindow, 0, 0xC, 5, 6, 0xC,
                          BATTLE_PICTURE(gBattlePictureIds[PICTURE_STAT_BARS]), 0x9200);
    gWorld->levelUpBorder = task_list_add(&gWorld->lateTasks, level_up_border_start);
    owner->fn = level_up_count_stats;
    play_sound(SE_STATS_COUNT, -1);
}

/* Draws the number of the level. */
void level_number_draw(struct TaskNode *owner)
{
    draw_digits_mario(owner->index, owner->x + 8, owner->y - 8, 0);
}

/* When the graphics are there, the screen gets darker and the bro jumps. */
void level_up_wait_load(struct TaskNode *owner)
{
    if (!(u8)is_unpacking())
    {
        struct TaskNode *entry = task_list_add(&gWorld->lateTasks, level_up_darken);

        s32 posX = owner->x;

        entry->x = posX;
        entry->data = owner->data;
        owner->fn = level_up_bro_jumps;
    }
}

/* Draws the total of a count that is done. */
void result_count_draw_total(struct ResultCount *count)
{
    draw_digits_mario(count->u.total, count->x, count->y, (count->until >> 12) & 1);
}

/* When the graphics are there, the bros walk up. */
void result_screen_wait_load(struct TaskNode *owner)
{
    if (owner->timer > 0)
    {
        owner->timer--;
    }
    else
    {
        u8 busy = is_unpacking();

        if (busy == 0)
        {
            void *obj = sprite_create(SPRITE_RESULT, 0, 0, 0);

            sprite_set_anim(obj, 0, -1, NULL, 0);
            battle_fade_hold();
            owner->fn = result_bros_walk_up;
        }
    }
}

void battle_end_fled(struct TaskNode *owner)
{
    s32 i;

    gWorld->params->result = BATTLE_FLED;
    for (i = 0; i < 8; i++)
    {
        gWorld->slots[i]->turns.b.flags.bits.poseCached = 0;
    }
    owner->fn = battle_fled_start;
    battle_raise_events_and_pause(BATTLE_EVENT_FLED);
    load_flee_sprites();
}

void battle_end_lost(struct TaskNode *owner)
{
    gWorld->params->result = BATTLE_LOST;
    owner->fn = battle_end_load_bros;
    battle_raise_events_and_pause(BATTLE_EVENT_LOST);
}

void battle_end_won(struct TaskNode *owner)
{
    gWorld->params->result = BATTLE_WON;
    hp_panels_close();
    dodge_signs_release();
    music_play(1, SONG_BATTLE_WON, -1);
    owner->fn = battle_end_count_rewards;
    battle_raise_events_and_pause(BATTLE_EVENT_WON);
}

/* The enemy's script does the rest of his turn; a script that attacks puts the turn into turn_resume_action
 * meanwhile. */
void turn_wait_enemy_script(struct TaskNode *owner)
{
    s32 i;

    if (battle_is_idle() && !gWorld->turnFlags.bits.scriptBusy)
    {
        if (gWorld->command == 2)
        {
            for (i = 0; i < 2; i++)
                hp_panel_set_mode(i, HP_PANEL_HP_AND_BP);
        }
        owner->fn = turn_end;
    }
}

/* A script has started an attack: after a short pause the turn runs it like any other. */
void turn_resume_action(struct TaskNode *owner)
{
    s32 timer = (u16)owner->timer - 1;

    owner->timer = timer;
    if ((s16)timer <= 0 && !(u8)is_unpacking())
    {
        dodge_signs_update();
        owner->fn = turn_run_action;
    }
}

void turn_load_attack(struct TaskNode *owner)
{
    if (gWorld->commandRing == NULL)
    {
        struct ActorPart *curObj = gWorld->active;

        load_attack_nop();
        load_actor_sprites(&curObj->body);
        owner->fn = turn_start_attack;
        battle_raise_events(BATTLE_EVENT_BRO_CHOSE);
    }
}

/* The item is taken away as soon as the bro starts to use it. */
void turn_start_item(struct TaskNode *owner)
{
    if (!(u8)is_unpacking() && !gWorld->displayFlags.bits.heroJumps)
    {
        item_use_start(&gWorld->active->body);
        battle_change_item_count(gWorld->item, -1);
        gWorld->item = 0xFF;
        owner->fn = turn_run_action;
        battle_set_events(BATTLE_EVENT_ACTION);
    }
}

void turn_load_item(struct TaskNode *owner)
{
    if (gWorld->commandRing == NULL)
    {
        load_item_sprites(gWorld->item);
        owner->fn = turn_start_item;
        battle_raise_events(BATTLE_EVENT_BRO_CHOSE);
    }
}

/* Removes the marks over the targets, then goes on with gWorkBuf->savedState. */
void target_marks_hide(struct TaskNode *owner)
{
    struct DrawNode **marks = &gWorld->targetMarks;
    struct SpriteNode *node = (*marks)->chain;

    while (node != NULL)
        node = sprite_node_release(node);
    hidden_sprite_release((*marks)->sprite);
    (*marks)->sprite = NULL;
    *marks = NULL;
    owner->fn = gWorkBuf->savedState;
}

void turn_start_enemy_script(struct TaskNode *owner)
{
    if (!(u8)is_unpacking())
    {
        owner->fn = turn_wait_enemy_script;
        battle_raise_events(BATTLE_EVENT_ENEMY_TURN);
        battle_script_start_part(gWorld->cur, gWorld->active->slot, gWorld->active->turnScript);
        gWorld->turnFlags.bits.scriptBusy = 1;
    }
}

void ko_pick_up_land(struct TaskNode *owner)
{
    u32 figSide = gWorld->ko.bits.hero;
    s32 movingIdx = 1;
    struct Actor *moving;

    movingIdx ^= figSide;
    moving = &gWorld->heroes[movingIdx]->body;
    if (path_step(moving) == 0)
    {
        struct Actor *selected = &gWorld->heroes[gWorld->ko.bits.hero]->body;

        sprite_set_action(moving, 4, 0, 0);
        sprite_set_action(selected, 9, 0, 0);
        owner->fn = ko_pick_up_end;
    }
}

void ko_react_wait(struct TaskNode *owner)
{
    u32 figSide = gWorld->ko.bits.hero;
    s32 figIndex = 1;

    figIndex ^= figSide;
    if (gWorld->heroes[figIndex]->body.sprite->flags.bits.animDone)
    {
        enter_task_state(owner, turn_act);
    }
}

/* Runs the battler's own state (getting up) before the turn goes on with gWorkBuf->savedState. */
void turn_wait_got_up(struct TaskNode *owner)
{
    struct Actor *obj = &gWorld->active->body;

    if (obj->state != NULL)
    {
        obj->state(obj);
    }
    else
    {
        owner->fn = gWorkBuf->savedState;
        owner->fn(owner);
    }
}

/* Waits for the scene of a status that ends, then goes on with gWorkBuf->savedState. */
void turn_wait_status_end(struct TaskNode *owner)
{
    if (!gWorld->active->turns.b.flags.bits.statusEnds)
    {
        owner->fn = gWorkBuf->savedState;
        owner->fn(owner);
    }
}

/* Once the poison's damage has been shown, the turn goes on, or it ends when the battler has fallen. */
void turn_poison_wait(struct TaskNode *owner)
{
    struct ActorPart *curObj = gWorld->active;

    if (gWorld->displayFlags.bits.popupBusy)
    {
        gWorld->displayFlags.bits.popupBusy = 0;
    }
    else if (curObj->hp != 0)
    {
        if (curObj->body.mode.bits.hold == 0)
        {
            owner->fn = turn_count_statuses;
        }
    }
    else if (!(u8)is_unpacking())
    {
        owner->fn = turn_finish_action;
    }
}

void turn_regen_wait(struct TaskNode *owner)
{
    if (gWorld->displayFlags.bits.popupBusy)
    {
        gWorld->displayFlags.bits.popupBusy = 0;
    }
    else
    {
        owner->fn = gWorkBuf->savedState;
    }
}

void turn_regen_effect(struct TaskNode *owner)
{
    struct ActorPart *obj;

    if ((u8)is_unpacking() == 0)
    {
        obj = gWorld->active;
        effect_spawn_at(gItemEffects[(u16)owner->index], obj->body.posX / 0x100, obj->body.posY / 0x100 + 2,
                        obj->body.posZ / 0x100 - 2, &obj->body);
        owner->fn = turn_regen_apply;
    }
}

/* The effect is the one of the item that heals HP, BP or both. */
void turn_regen_load(struct TaskNode *owner)
{
    s16 status = owner->step;
    u16 effectIndex;

    if (status != 1)
    {
        effectIndex = 0xE;
        if (status == 2)
        {
            effectIndex = 8;
        }
    }
    else
    {
        effectIndex = 0;
    }
    owner->index = effectIndex;
    owner->fn = turn_regen_effect;
    load_effect_sprites(gItemEffects[(u16)owner->index]);
}

/* Once the screen has faded in, darkens everything but the bro who gets the level up. */
void level_up_darken(struct TaskNode *owner)
{
    if ((u8)palette_fade_state(gWorld->fader) != 1)
    {
        struct ActorPart *target = owner->data;
        struct ActorPart *cand;

        hp_panels_close();
        cand = other_active_hero(target);
        if (cand != NULL)
        {
            battle_fade_start(4, 0, 0x20, 0, cand->body.sprite->palMask);
        }
        owner->timer = 0xC;
        owner->fn = level_up_hold_dark;
    }
}

/* Shows the number for ten more frames, then the cursor leaves. */
void bonus_show_points(struct TaskNode *owner)
{
    s32 row_y = (gWorld->commandCursor << 4) + 0x28;
    s32 number = owner->index;
    s32 right_x = number_right_edge(number, 0xB8);

    draw_big_digits_mario(number, right_x, row_y, 0);
    if (++owner->timer > 9)
    {
        task_list_add(&gWorld->lateTasks, bonus_cursor_slide_out);
        owner->timer = 0;
        owner->fn = bonus_add_points;
    }
}

void battle_fled_start(struct TaskNode *owner)
{
    if (!gWorld->displayFlags.bits.heroJumps && !(u8)is_unpacking())
    {
        bros_start_fleeing();
        owner->fn = battle_fled_run;
    }
}

/* The bonus cursor and its arrows leave to the right. */
void bonus_cursor_slide_out(struct TaskNode *owner)
{
    struct Actor *arrows = gWorld->arrowsObj;
    struct Actor *cursor = gWorld->cursor;
    s32 screenX;
    s32 screenY;
    s32 screenZ;

    cursor->posX = arrows->posX += 0x300;
    screenX = arrows->posX / 0x100;
    screenY = 0;
    screenZ = 0;
    battle_map_world_to_screen(gWorld->battleMap, &screenX, &screenY, &screenZ, 0);
    if (screenX > 0x103)
    {
        cursor_release();
        actor_release(arrows);
        gWorld->arrowsObj = NULL;
        owner->fn = NULL;
    }
}

/* Keeps the screen as dark as it is then. */
void level_up_hold_dark(struct TaskNode *owner)
{
    s32 timer = owner->timer;

    if (timer != 0)
    {
        owner->timer--;
    }
    else
    {
        battle_fade_hold();
        owner->fn = NULL;
    }
}
