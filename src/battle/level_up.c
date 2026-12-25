/* The level up: the bro jumps, his stats are raised, and a roulette adds a bonus to the one the player
 * chooses. */

#include <string.h>

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/actor_motion.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_hud.h"
#include "battle/battle_map.h"
#include "battle/battle_rewards.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/battle_steps.h"
#include "battle/level_up.h"
#include "battle/result_screen.h"
#include "battle/tile_window.h"
#include "gfx/archive.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_work.h"
#include "struct/map_units.h"
#include "struct/menu_sound.h"
#include "struct/palette_fader.h"
#include "struct/party.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/party.h"
#include "system/ram_routines.h"
#include "system/sound.h"

#define SPRITE_LEVEL_UP 0x7003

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

/* The Y of the bonus cursor at a stat */
#define BONUS_ROW_Y(row) (((row) * 2 + 5) * 8)

#define MAX_LEVEL 99

/* ==========================================================================
 * The start of a level up
 * ========================================================================== */

/* Clears the screen and starts the level up of the first bro whose EXP are enough for the next level. When
 * there is none, the battle ends. */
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

        tile_window_clear_rect(gWorld->tileWindow, 0, 0, 0, 30, 20);
        tile_window_clear_rect(gWorld->tileWindow, 1, 0, 0, 30, 20);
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

        if (gWorld->lakitu != NULL)
        {
            actor_release(gWorld->lakitu);
            gWorld->lakitu = NULL;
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

        bro->body.sprite->flags.hold = 0;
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
        return SPRITE_LEVEL_UP_ENGLISH;
    case LANG_FRENCH:
        return SPRITE_LEVEL_UP_FRENCH;
    case LANG_GERMAN:
        return SPRITE_LEVEL_UP_GERMAN;
    case LANG_ITALIAN:
        return SPRITE_LEVEL_UP_ITALIAN;
    case LANG_SPANISH:
        return SPRITE_LEVEL_UP_SPANISH;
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

    queue_tile_upload(2, battle_picture(gBattlePictureIds[PICTURE_LEVEL_UP_TILES]), BG_TILES(2, 0),
                      73 * TILE_SIZE_4BPP, NULL, 0);
    queue_tile_upload(2, battle_picture(gBattlePictureIds[PICTURE_LEVEL_UP_LANG_TILES + gSys.lang]),
                      BG_TILES(2, 73), 41 * TILE_SIZE_4BPP, NULL, 0);

    owner->timer = 0;
    owner->step = 3;
    owner->fn = level_up_wait_load;
}

/* The bro jumps to the middle of the screen. The gains so far (of all his levels) and his stats go to the
 * work buffer. */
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
    dx = PIXELS(battle_map_camera_x(gWorld->battleMap)) - (bro->body.posX - PIXELS(120));
    dy = PIXELS(battle_map_camera_y(gWorld->battleMap)) - (bro->body.posY - PIXELS(160));
    dh = PIXELS(56) - bro->body.posZ;
    bro->body.work.vars[0] =
        jump_velocity(&vx, &vy, &vh, dx, dy, dh, dh + PIXELS(30), FIXED(10), FIXED(1), NULL);

    bro->body.u.dx = vx;
    bro->body.dy = vy;
    bro->body.dh = vh;
    bro->body.targetX = dx + bro->body.posX;
    bro->body.targetY = dy + bro->body.posY;
    bro->body.targetZ = dh + bro->body.posZ;

    bro->body.flags.noShadow = 1;
    SPRITE_SET_PRIORITIES(bro->body.sprite, 0);
    bro_pose(bro, WIN_SPIN);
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

/* Draws the level. While the timer runs, the new number is also shown at four times its size (two affine
 * sprites) in the middle; then it shrinks into place. */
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
        affineIndex = gWorld->affine.affineNext--;
        affine = OAM_AFFINE(affineIndex);

        /* 4x zoom */
        affine->pa = 64;
        affine->pb = 0;
        affine->pc = 0;
        affine->pd = 64;

        /* two affine, double-size 32x32 objects sharing the affine slot */
        oam = gSys.oamCur;
        oam[4] = (68 - 32) | OAM_AFFINE_DOUBLE;
        oam[0] = (68 - 32) | OAM_AFFINE_DOUBLE;

        if (obj->index <= 8)
        {
            oam[5] = OAM_MATRIX(affineIndex) | (OAM_SIZE(2) | (104 - 32));
            oam[1] = OAM_MATRIX(affineIndex) | (OAM_SIZE(2) | (104 - 32));
        }
        else
        {
            oam[5] = OAM_MATRIX(affineIndex) | (OAM_SIZE(2) | (120 - 32));
            oam[1] = OAM_MATRIX(affineIndex) | (OAM_SIZE(2) | (120 - 32));
        }

        oam[2] = OAM_PALETTE(11) | 0x390;
        oam[6] = OAM_PALETTE(11) | 0x3A0;
        gSys.oamCur = oam + 8;
        draw_digits_mario(obj->index, obj->x + 8, obj->y - 8, 0);
    }
    else
    {
        obj->timer = 192;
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

    obj->timer -= 19;
    if (obj->timer <= 0)
    {
        obj->index = (u32)obj->obj;
        if (obj->index == 16)
            obj->x += 4;

        obj->timer = 0;
        enter_task_state(obj, level_number_draw);
    }
    else
    {
        affineIndex = gWorld->affine.affineNext--;
        affine = OAM_AFFINE(affineIndex);
        affine->pa = FIXED(1) - obj->timer;
        affine->pb = 0;
        affine->pc = 0;
        affine->pd = FIXED(1) - obj->timer;

        x = obj->x;

        if (obj->index <= 8)
        {
            x += DIV(PIXELS((104 - x) * obj->timer), PIXELS((256 - obj->timer) * 3));
        }
        else
        {
            x += DIV(PIXELS((120 - x) * obj->timer), PIXELS((256 - obj->timer) * 3));
            if (obj->index == 9)
                x += 4;
        }

        y = obj->y + DIV(((68 - obj->y) * obj->timer) << 8, ((256 - obj->timer) * 3) << 8);

        /* two affine, double-size 32x32 objects sharing the affine slot */
        oam = gSys.oamCur;
        oam[0] = oam[4] = OAM_Y(y - 32) | OAM_AFFINE_DOUBLE;
        oam[1] = oam[5] = OAM_X(x - 32) | OAM_MATRIX(affineIndex) | OAM_SIZE(2);
        oam[2] = OAM_PALETTE(11) | 0x390;
        oam[6] = OAM_PALETTE(11) | 0x3A0;
        gSys.oamCur = oam + 8;
        draw_digits_mario(obj->index, obj->x + 8, obj->y - 8, 0);
    }
}

extern u16 gStatBarPictureId; /* gBattlePictureIds[PICTURE_STAT_BARS] */

/* timer of the digit roulette: frame within the current digit (low 11 bits), digit index above */
#define ROULETTE_FRAME_MASK  0x7FF
#define ROULETTE_DIGIT_SHIFT 11

extern const u8 gBonusDigitTable[];

/* The number of the level below the signs */
static inline struct TaskNode *level_number_add(s32 level)
{
    struct TaskNode *number = task_list_add(&gWorld->drawTasks, level_number_draw_big);

    number->x = 120;
    if (level <= 9)
        number->x = 116;

    number->y = 58;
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
        bro_pose(bro, WIN_LAND);
        bro->body.sprite->flags.mode = ANIM_HOLD_LAST;

        sign = sprite_create(SPRITE_LEVEL_UP, bro->id != PART_ID_MARIO, 0, 1);
        gWorld->nameSign = sign;
        sprite_show(sign);
        sign->x = 120;
        sign->y = 28;

        sign = sprite_create(level_up_sign(), 0, 0, 1);
        gWorld->levelUpSign = sign;
        sprite_show(sign);
        sign->x = 120;
        sign->y = 64;
        sign->flags.hold = 1;
        gWorld->levelNumber = level_number_add(bro->level);

        owner->fn = level_up_raise_level;
    }
}

/* After the pause the bro gets the next level and its gains (up to STAT_MAX), as long as it is not the last
 * one and his EXP are enough. Then tasks animate the "level up" sign and change the number. */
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
        task->timer = 70;

        if (index != 0)
            play_sound(SE_LUIGI_LEVEL_UP, -1);
        else
            play_sound(SE_MARIO_LEVEL_UP, -1);

        task = late_task_add(level_up_new_number, NULL);
        task->x = owner->x;
        task->data = owner->data;
        task->timer = 30;
        owner->timer = 150;

        owner->fn = level_up_slide_start;
    }
}

/* ==========================================================================
 * The stats
 * ========================================================================== */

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

        owner->timer = 64;
        bro = owner->data;
        bro->body.posX -= PIXELS(3);
        gWorld->nameSign->x -= 3;
        gWorld->levelNumber->x -= 3;
        gWorld->levelUpSign->x -= 3;
        owner->timer -= 3;

        owner->fn = level_up_slide_left;
    }
}

/* Moves the bro, the signs, the number and BG3 to the left. Once they are there, the six stats appear at the
 * right, which count up one after the other. */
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

    bro->body.posX += -PIXELS(3);
    gWorld->nameSign->x -= 3;
    gWorld->levelNumber->x -= 3;
    gWorld->levelUpSign->x -= 3;
    REG_BUF_BG3HOFS += 3;
    owner->timer -= 3;
    overshoot = owner->timer - 24;
    if (overshoot > 0)
        return;

    if (overshoot != 0)
    {
        bro->body.posX -= PIXELS(overshoot);
        gWorld->nameSign->x -= overshoot;
        gWorld->levelNumber->x -= overshoot;
        gWorld->levelUpSign->x -= overshoot;
        REG_BUF_BG3HOFS += overshoot;
        owner->timer -= overshoot;
    }

    owner->timer = 0;
    REG_BUF_BG3HOFS = 0;
    tile_window_clear_rect(gWorld->tileWindow, 1, 8, 4, 14, 13);

    if (bro->id == PART_ID_MARIO)
    {
        tile_window_copy_rect(gWorld->tileWindow, 1, 3, 4, 14, 13,
                              BATTLE_PICTURE(gBattlePictureIds[PICTURE_MARIO]), TILEMAP_PALETTE(8));
    }
    else
    {
        tile_window_copy_rect(gWorld->tileWindow, 1, 3, 4, 14, 13,
                              BATTLE_PICTURE(gBattlePictureIds[PICTURE_LUIGI]), TILEMAP_PALETTE(8));
    }

    width = 168;
    i = 0;
    gain_x = 42;

    stat_x = 40;
    row_y = 93;
    row_y2 = 32;

    for (; i < 6; i++)
    {
        gWorld->resultCounts[i] = result_count_add(
            owner, gWorkBuf->after.list[i] - gWorkBuf->before.stats.list[i], gWorkBuf->before.stats.list[i],
            LIMIT_3_DIGITS, row_y2, row_y, row_y, 12, 192, stat_x, width, gain_x, width);
        gain_x += 16;
        stat_x += 16;
        row_y += 12;
        row_y2 += 12;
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
    x = OAM_X(sprite->x - 4);
    rowLen = sprite->y - owner->y - 18;

    if (sprite->anim == LEVEL_UP_CURSOR_TURNS)
        rowLen = sprite->y - owner->y - 14;

    oam = gSys.oamCur;
    for (i = 0; i < 7; i++)
    {
        y = owner->y + DIV(i * rowLen, 6);
        oam[0] = OAM_Y(y) | OAM_TALL;
        oam[1] = x;
        oam[2] = OAM_PALETTE(11) | 0xA5;
        oam += 4;
    }

    gSys.oamCur = oam;
}

/* The stats count up; the bar of each lights up when its number starts. A skips to the end of the count,
 * another A ends it. Then the bros's stats are stored and the cursor for the bonus comes in. */
void level_up_count_stats(struct TaskNode *owner)
{
    s32 i;
    u16 *cell;
    s32 layer;
    u32 row;
    u32 next;
    u16 timer;

    i = 0;
    cell = &gStatBarPictureId;
    layer = 5;
    row = (u32)gBattlePictures;
    for (; i < 6; i++)
    {
        if (gWorld->resultCounts[i]->u.gain->until == owner->timer + 1)
        {
            tile_window_copy_rect(gWorld->tileWindow, 0, 12, layer, 6, 2,
                                  (void *)(gBattlePictures[*cell] + row), TILEMAP_PALETTE(8) | 512);
        }

        layer += 2;
        next = row + 128;
        row = next;
    }

    timer = owner->timer;
    if (owner->timer <= 91)
    {
        owner->timer = timer + 1;

        if (gSys.keys[1].pressed & A_BUTTON)
        {
            owner->timer = 92;

            tile_window_copy_rect(gWorld->tileWindow, 0, 12, 5, 6, 12,
                                  BATTLE_PICTURE(gBattlePictureIds[PICTURE_STAT_BARS]),
                                  TILEMAP_PALETTE(8) | 512);
        }
    }
    else if (owner->timer == 92)
    {
        sound_stop_song(SE_STATS_COUNT);
        if (gSys.keys[1].pressed & A_BUTTON)
        {
            play_sound(SE_COUNT, -1);
            owner->timer++;
        }
    }
    else if (owner->timer <= 164)
    {
        owner->timer = timer + 1;
        if (gSys.keys[1].pressed & A_BUTTON)
            owner->timer = 165;
    }
    else
    {
        s32 index = owner->x;
        struct BroStats *hero = &gParty->bros[index];
        struct Actor *lakitu;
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

        lakitu = actor_spawn(NULL, SPRITE_LEVEL_UP_LAKITU, battle_map_camera_x(gWorld->battleMap) + 260,
                             battle_map_camera_y(gWorld->battleMap) + 160, 132, 1, 1);
        gWorld->lakitu = lakitu;
        SPRITE_SET_PRIORITIES(lakitu->sprite, 0);
        lakitu->mode.noContact = 1;
        lakitu->mode.side = SIDE_OUT;
        gWorld->active = NULL;

        cursor_place(TO_PIXELS(lakitu->baseX), TO_PIXELS(lakitu->baseY),
                     112 - battle_map_camera_y(gWorld->battleMap), LEVEL_UP_CURSOR_COMES, SPRITE_LEVEL_UP);
        cursor = gWorld->cursor;
        rowY = 28;
        sprite = cursor->sprite;
        task = task_list_add(&gWorld->drawTasks, bonus_cursor_draw_rope);
        task->y = rowY;
        task->obj = sprite;
        lakitu->mode.side = SIDE_OUT;

        bro = owner->data;
        sound_stop_song(SE_COUNT);
        bro_pose(bro, WIN_WAIT);
        owner->fn = bonus_cursor_slide_in;
        play_sound(SE_BONUS_CURSOR, -1);
    }
}

/* ==========================================================================
 * The bonus roulette
 * ========================================================================== */

/* Lakitu brings the cursor for the bonus on his rope. They come in from the right, a pixel a frame, up to x
 * 208. */
void bonus_cursor_slide_in(struct TaskNode *owner)
{
    struct Actor *lakitu = gWorld->lakitu;
    struct Actor *cursor = gWorld->cursor;
    s32 screenX;
    s32 screenY;
    s32 screenZ;
    s32 stopX;

    cursor->posX = lakitu->posX -= ONE_PIXEL;
    screenX = TO_PIXELS(lakitu->posX);
    screenY = 0;
    screenZ = 0;

    battle_map_world_to_screen(gWorld->battleMap, &screenX, &screenY, &screenZ, 0);
    if (screenX <= 208)
    {
        stopX = PIXELS(battle_map_camera_x(gWorld->battleMap)) + PIXELS(208);
        lakitu->posX = stopX;
        cursor->posX = stopX;
        PLAY(cursor, LEVEL_UP_CURSOR_TURNS);
        gWorld->commandCursor = 0;

        owner->fn = bonus_cursor_ready;
    }
}

/* Choosing the stat that gets the bonus: Up and Down move the cursor, which wraps around, A grabs the row. */
void bonus_choose_stat(struct TaskNode *owner)
{
    struct Actor *cursor = gWorld->cursor;
    struct Actor *lakitu = gWorld->lakitu;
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
        cursor_set_position(TO_PIXELS(cursor->baseX), TO_PIXELS(cursor->baseY),
                            32 - battle_map_camera_y(gWorld->battleMap));
    }

    if (row > 5)
    {
        row = 0;
        cursor_set_position(TO_PIXELS(cursor->baseX), TO_PIXELS(cursor->baseY),
                            112 - battle_map_camera_y(gWorld->battleMap));
    }

    if (row != gWorld->commandCursor)
    {
        s32 z;
        s32 x;
        s32 y;
        s32 cameraY;
        s32 rowY;

        /* the cursor slides to the new row, 16 pixels per row from y 48 */
        gWorld->commandCursor = row;
        cameraY = battle_map_camera_y(gWorld->battleMap);
        rowY = row << 4;
        rowY += 48;
        z = 160 - (cameraY + rowY);
        x = TO_PIXELS(cursor->baseX);
        y = TO_PIXELS(cursor->baseY);
        cursor_place(x, y, z, LEVEL_UP_CURSOR_POINTS, SPRITE_BATTLE_ICONS);
    }

    if (gSys.keys[1].pressed & DPAD_UP)
        PLAY(lakitu, LAKITU_PULL_UP);
    else if (gSys.keys[1].pressed & DPAD_DOWN)
        PLAY(lakitu, LAKITU_LET_DOWN);
    else if (gSys.keys[1].released & (DPAD_UP | DPAD_DOWN))
        PLAY(lakitu, LAKITU_WAIT);

    if (gSys.keys[1].pressed & A_BUTTON)
    {
        if (lakitu->sprite->anim != LAKITU_WAIT)
            PLAY(lakitu, LAKITU_WAIT);

        PLAY(cursor, LEVEL_UP_CURSOR_GRABS);
        play_sound(SE_MENU_CONFIRM, -1);
        owner->fn = bonus_roulette_start;
    }
}

/* 8.8 fixed point */
#define FACTOR_1_1 0x119
#define FACTOR_1_2 0x133
#define FACTOR_1_3 0x14C

/* Rolls the ten numbers (1-5) of the bonus roulette from two random rows of gBonusDigitTable. The table is
 * chosen by how far the stat is behind (or ahead of) what the bro should have at his level, so a neglected
 * stat gets more, and the numbers grow with the level. */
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
        case BONUS_HP:
            classScale = FACTOR_1_3;
            scale = FACTOR_1_2;
            break;

        case BONUS_BP:
            classScale = scale = FACTOR_1_2;
            break;

        case BONUS_POW:
            classScale = scale = FACTOR_1_2;
            break;

        case BONUS_DEF:
            classScale = scale = FACTOR_1_2;
            break;

        case BONUS_SPEED:
            classScale = scale = FACTOR_1_2;
            break;

        case BONUS_STACHE:
            classScale = scale = FACTOR_1_3;
            break;
        }
    }
    else
    {
        switch (stat)
        {
        case BONUS_HP:
            classScale = FACTOR_1_1;
            scale = FACTOR_1_2;
            break;

        case BONUS_BP:
            classScale = scale = FACTOR_1_2;
            break;

        case BONUS_POW:
            classScale = scale = FACTOR_1_2;
            break;

        case BONUS_DEF:
            classScale = scale = FACTOR_1_1;
            break;

        case BONUS_SPEED:
            classScale = scale = FACTOR_1_2;
            break;

        case BONUS_STACHE:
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
    if (quotient < 256)
        quotient = FIXED(1);
    scale = (scale * quotient) / 256;

    if (j == 1)
        scale = (((scale - FIXED(1)) * 2) / 3) + FIXED(1);
    if (j == 2)
        scale = ((scale - FIXED(1)) / 3) + FIXED(1);
    if (j == 3)
        scale = FIXED(1);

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
                } while (j < 32);

                adjusted--;
            } while (adjusted > 0);
        }
    }
}

/* Once the cursor has grabbed the row, the roulette with the ten numbers starts. */
void bonus_roulette_start(struct TaskNode *owner)
{
    struct Actor *cursor = gWorld->cursor;

    if (cursor->sprite->flags.animDone)
    {
        s32 index = owner->x;
        struct BroStats *hero = &gParty->bros[index];

        bonus_digits_roll(gWorkBuf->bonusDigits, hero->level, gWorkBuf->after.list, gWorkBuf->gains.list,
                          gWorld->commandCursor, index);
        PLAY(cursor, LEVEL_UP_CURSOR_WAITS);
        owner->timer = 0;
        owner->fn = bonus_roulette_run;
        play_sound(SE_BONUS_ROULETTE, -1);
    }
}

/* Draws a frame of the roulette and returns its new timer: the numbers follow each other every framesPerDigit
 * frames and roll in from above. The current one is in owner->index (decimal digits). */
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
            digit = 0;
        owner->index = to_bcd(gWorkBuf->bonusDigits[digit]);
    }

    frame++;
    if (frame == framesPerDigit)
        frame = 0;

    if (digit != 0)
        prevBcd = to_bcd(gWorkBuf->bonusDigits[digit - 1]);
    else
        prevBcd = to_bcd(gWorkBuf->bonusDigits[BONUS_DIGIT_COUNT - 1]);

    rowY = BONUS_ROW_Y(gWorld->commandCursor);

    /* roll progress: 0..63 is a quarter turn of the sine table */
    angle = UDIV(frame << 6, framesPerDigit);
    draw_big_number_rolling(owner->index, prevBcd, number_right_edge(owner->index, 184), rowY, angle);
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
        PLAY_SPRITE_FROM(cursor, LEVEL_UP_CURSOR_GRABS, SAME_SPRITE, 11);
        cursor->sprite->animSpeed = ANIM_SPEED(-1);
        play_sound(SE_MENU_BACK, -1);
        owner->fn = bonus_cursor_ready;
        sound_stop_song(SE_BONUS_ROULETTE);
    }
}

/* The number that has come up stands still for ten frames, then a star bursts beside it. */
void bonus_roulette_stop(struct TaskNode *owner)
{
    s32 rowY = BONUS_ROW_Y(gWorld->commandCursor);
    s32 value = owner->index;
    s32 rightEdge = number_right_edge(value, 184);
    struct Sprite *sprite;

    draw_big_digits_mario(value, rightEdge, rowY, 0);

    if (++owner->timer > 9)
    {
        sprite = sprite_create(SPRITE_LEVEL_UP, LEVEL_UP_BURST, 0, 1);
        sprite_show(sprite);
        sprite->x = 184;
        sprite->y = rowY + 10;
        sprite->depth = 0;
        owner->obj = sprite;
        owner->timer = 0;
        owner->fn = bonus_burst_wait;
        sound_stop_song(SE_BONUS_ROULETTE);
    }
}

/* The points of the bonus (decimal digits in owner->index) stand beside the row for ten frames, then they are
 * added to the bro's stat, and the row counts up. */
void bonus_add_points(struct TaskNode *owner)
{
    u8 statRow = gWorld->commandCursor;
    s32 rowY = BONUS_ROW_Y(statRow);
    s32 points = owner->index;
    s32 rightEdge = number_right_edge(points, 184);

    draw_big_digits_mario(points, rightEdge, rowY, 0);

    if (++owner->timer > 9)
    {
        u16 bcd = owner->index;
        struct ResultCount *entry;
        struct BroStats *hero;

        owner->index = (bcd & 0xF) + ((s16)bcd >> 4) * 10;
        gWorld->resultCounts[statRow]->fn = NULL;
        entry = result_count_add(owner, owner->index, gWorkBuf->after.list[statRow], LIMIT_3_DIGITS, 0, 0, 32,
                                 12, (owner->index <= 9) ? 188 : 192, rowY, 168, (statRow << 4) + 42, 168);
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

    if (owner->timer <= 43)
    {
        if (owner->timer == 32)
            play_sound(SE_COUNT, -1);
        owner->timer++;
    }
    else
    {
        sound_stop_song(SE_COUNT);
        bro = owner->data;
        bro_pose(bro, WIN_POSE_LEVEL);
        bro->body.sprite->flags.mode = ANIM_HOLD_LAST;
        owner->fn = level_up_wait_pose;
    }
}

/* ==========================================================================
 * The end of a level up
 * ========================================================================== */

struct Actor;

/* A ends the level up: the bro's stats are worked out anew, and the next level up starts, of the same bro at
 * once, of the other one after this one has gone back. Without another one the battle ends. */
void level_up_wait_key(struct TaskNode *owner)
{
    struct BroStats *stats;
    struct ActorPart *bro;
    struct TaskNode *task;
    s32 index;

    if ((gSys.keys[1].pressed ^ A_BUTTON) & A_BUTTON)
        return;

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
            gWorld->fader->fadeFrames = 32;
            gWorld->fader->fadeLevel = 12;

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
    tile_window_copy_rect(gWorld->tileWindow, 1, 0, 0, 30, 2,
                          BATTLE_PICTURE(gBattlePictureIds[PICTURE_BORDER]), TILEMAP_PALETTE(8));
    tile_window_copy_rect(gWorld->tileWindow, 1, 0, 18, 30, 2,
                          BATTLE_PICTURE(gBattlePictureIds[PICTURE_BORDER]), TILEMAP_PALETTE(8));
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
        tile_window_copy_rect(gWorld->tileWindow, 1, 0, 0, 30, 2,
                              (u16 *)BATTLE_PICTURE(gBattlePictureIds[PICTURE_BORDER]) + owner->x * 2,
                              TILEMAP_PALETTE(8));
        tile_window_copy_rect(gWorld->tileWindow, 1, 0, 18, 30, 2,
                              (u16 *)BATTLE_PICTURE(gBattlePictureIds[PICTURE_BORDER]) + owner->x * 2,
                              TILEMAP_PALETTE(8));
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
                        obj->homeZ - obj->body.posZ, FIXED(4)) > FIXED(4.5))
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

/* After a pause the digits of the new level are copied to the tiles of the big number, and the stars
 * appear. */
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
        gWorld->levelNumber->timer = 30;
        vram = (u8 *)OBJ_VRAM;
        MEM_FILL(0, vram + 912 * TILE_SIZE_4BPP, 32 * TILE_SIZE_4BPP);

        MEM_COPY(vram + ((digits & 0xF) * 2 + 73) * TILE_SIZE_4BPP, vram + 918 * TILE_SIZE_4BPP,
                 TILE_SIZE_4BPP);
        MEM_COPY(vram + ((digits & 0xF) * 2 + 74) * TILE_SIZE_4BPP, vram + 922 * TILE_SIZE_4BPP,
                 TILE_SIZE_4BPP);

        digits >>= 4;
        if (digits != 0)
        {
            MEM_COPY(vram + ((digits & 0xF) * 2 + 73) * TILE_SIZE_4BPP, vram + 933 * TILE_SIZE_4BPP,
                     TILE_SIZE_4BPP);
            MEM_COPY(vram + ((digits & 0xF) * 2 + 74) * TILE_SIZE_4BPP, vram + 937 * TILE_SIZE_4BPP,
                     TILE_SIZE_4BPP);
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
        return;

    bro = owner->data;
    if (bro->id == PART_ID_MARIO)
    {
        tile_window_copy_rect(gWorld->tileWindow, 1, 8, 4, 14, 13,
                              BATTLE_PICTURE(gBattlePictureIds[PICTURE_MARIO]), TILEMAP_PALETTE(8));
    }
    else
    {
        tile_window_copy_rect(gWorld->tileWindow, 1, 8, 4, 14, 13,
                              BATTLE_PICTURE(gBattlePictureIds[PICTURE_LUIGI]), TILEMAP_PALETTE(8));
    }

    x = battle_map_camera_x(gWorld->battleMap) + 120;
    y = battle_map_camera_y(gWorld->battleMap) + 160;

    orbit = actor_spawn(NULL, SPRITE_LEVEL_UP, x, y, 80, 0, 1);
    PLAY(orbit, LEVEL_UP_STAR);
    SPRITE_SET_PRIORITIES(orbit->sprite, 0);
    orbit->work.circle.radius = 48;
    orbit->posX += COSINE(0) * orbit->work.circle.radius;
    orbit->posZ += SINE(0) * orbit->work.circle.radius;

    orbitLink = draw_node_take();
    orbit->node = orbitLink;
    orbitLink->sprite = orbit->sprite;
    orbitLink->chain = ACTOR_NODE(orbit);

    for (i = 1; i < 12; i++)
    {
        angle = UDIV(i << 8, 12);
        node = sprite_node_alloc(orbit->baseX + COSINE(angle) * orbit->work.circle.radius, orbit->baseY,
                                 orbit->baseZ + SINE(angle) * orbit->work.circle.radius);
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
        angle = UDIV(i << 8, 12);
        scale = &chain->work.circle.radius;
        centerX = PIXELS(battle_map_camera_x(gWorld->battleMap)) + PIXELS(SCREEN_WIDTH / 2);
        node->x = centerX + COSINE(angle) * *scale;
        node->z = SINE(angle) * *scale + PIXELS(80);
        node = node->next;
    }

    if (chain->work.circle.radius >= SCREEN_HEIGHT)
    {
        actor_release(chain);
        gWorld->ringObj = NULL;
        owner->timer = 40;
        owner->fn = NULL;
    }
}
