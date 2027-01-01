/* The classic game: a stage is loaded, its title is shown, and it is played. In a bonus stage the players
 * collect coins while the time runs. */

#include "agb/libagbsyscall.h"
#include "mario_bros/battle_draw.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/classic.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/link.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/panel_draw.h"
#include "mario_bros/player_draw.h"
#include "mario_bros/player_setup.h"
#include "mario_bros/result_draw.h"
#include "mario_bros/field_setup.h"
#include "mario_bros/score_panel.h"
#include "mario_bros/screen_util.h"
#include "mario_bros/scroll.h"
#include "mario_bros/song.h"
#include "mario_bros/spawn_schedule.h"
#include "struct/sio_multi_cnt.h"

/* Places in VRAM */
#define BONUS_TIME_FRAME ((u16 *)(VRAM + 0x8818))
#define BONUS_TIME_MAP   ((u16 *)(VRAM + 0x885A))
#define FIELD_MAP        ((u16 *)(VRAM + FIELD_MAP_OFFSET))
#define FIELD_BACK_MAP   ((void *)(VRAM + 0xB000))

/* Tile map entries of the bonus time */
#define BONUS_TIME_LEFT  0x6153 /* the sides of its frame */
#define BONUS_TIME_RIGHT 0x6154
#define BONUS_TIME_POINT 0x1120
#define BONUS_TIME_DIGIT 0x1140 /* 0, the other digits follow */

/* Tiles of the sprites in the question "CONTINUE?" */
#define CONTINUE_HAND_TILE  0x236
#define CONTINUE_GAME_TILE  0x2F0 /* "GAME" in front of "OVER" */
#define CONTINUE_DIGIT_TILE 0x360
#define CONTINUE_BOX_TILE   0x39C /* the dark box behind the text */

#define BONUS_SIGN_START_X (168 << 8)
#define BONUS_SIGN_SPEED   (32 << 8)

/* ==========================================================================
 * Loading and playing a stage
 * ========================================================================== */

/* offset of every pipe in VRAM, by the number of players - 1 */
const u16 gBonusPipePlaces[4][4] = {
#include "data/mario_bros/classic_play/gBonusPipePlaces.inc"
};

const u16 gBonusTimeColors[3][3] = {
#include "data/mario_bros/classic_play/gBonusTimeColors.inc"
};

const u16 gBonusTimeFrameTop[6] = {
#include "data/mario_bros/classic_play/gBonusTimeFrameTop.inc"
};

const u16 gBonusTimeFrameBottom[6] = {
#include "data/mario_bros/classic_play/gBonusTimeFrameBottom.inc"
};

/* nothing uses it */
const u16 gUnusedBonusSignTiles[] = {
#include "data/mario_bros/classic_play/gUnusedBonusSignTiles.inc"
};

const u8 gBonusSignDurations[4] = {
#include "data/mario_bros/classic_play/gBonusSignDurations.inc"
};

const u16 gBonusSignColors[4] = {
#include "data/mario_bros/classic_play/gBonusSignColors.inc"
};

const u16 gPressStartTiles[10] = {
#include "data/mario_bros/classic_play/gPressStartTiles.inc"
};

/* tiles of the letters: "OVER", "CONTINUE?" and so on */
const u16 gContinueOverTiles[4] = {
#include "data/mario_bros/classic_play/gContinueOverTiles.inc"
};

const u16 gContinueTiles[9] = {
#include "data/mario_bros/classic_play/gContinueTiles.inc"
};

const u16 gContinueYesTiles[3] = {
#include "data/mario_bros/classic_play/gContinueYesTiles.inc"
};

const u16 gContinueNoTiles[2] = {
#include "data/mario_bros/classic_play/gContinueNoTiles.inc"
};

const u16 gCreditTiles[6] = {
#include "data/mario_bros/classic_play/gCreditTiles.inc"
};

/* nothing uses it */
const u16 gUnusedContinueBoxTiles[] = {
#include "data/mario_bros/classic_play/gUnusedContinueBoxTiles.inc"
};

/* The time that is left in a bonus stage: seconds with one decimal. It ticks while it runs. */
void mb_draw_bonus_time(void)
{
    u16 *map = BONUS_TIME_MAP;
    u16 time = gMb.game->bonusTime;
    u16 digits[3];

    if (time <= 1184 && !(time & 7))
        m4a_song_start(SONG_TIME_TICK);

    /* the time as three digits: the largest unit first, then the rest, then the decimal */
    digits[0] = BONUS_TIME_DIGIT;

    while (time >= 10 * 60)
    {
        digits[0]++;
        time -= 10 * 60;
    }

    digits[1] = BONUS_TIME_DIGIT;

    while (time >= 60)
    {
        digits[1]++;
        time -= 60;
    }

    digits[2] = time / 6 + BONUS_TIME_DIGIT;
    map[0] = digits[0];
    map[1] = digits[1];
    map[3] = digits[2];

    /* every fourth frame the colour of the time goes on to the next of three */
    if (!(gMb.frameCounter & 3))
    {
        u8 color;

        color = gMb.game->bonusTimeColor;
        gMb.bgPalette[0x68] = gBonusTimeColors[color][0];
        gMb.bgPalette[0x69] = gBonusTimeColors[color][1];
        gMb.bgPalette[0x6A] = gBonusTimeColors[color][2];

        color++;
        if (color > 2)
            color = 0;
        gMb.game->bonusTimeColor = color;
        gMb.palRequest |= PAL_REQUEST_BG;
    }
}

/* Loads a stage of the classic game: the field, its cells and coins, the players and the sound. */
void mb_classic_load(void)
{
    struct MbField *field;
    struct MbPlayer *player;
    struct MbStageTitle *title;
    const struct MbSceneRecord *scene;
    u8 sceneNumber = gMb.game->sceneNumber;
    u8 localPlayer = gMb.game->localPlayer;
    u8 *cells;
    u16 *map;
    const u8 *layout;
    u16 place;
    u16 block;
    u16 i;

    /* the interrupts are off while the stage is built */
    mb_stop_irqs();
    gMb.dispcnt = DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
    scene = gSceneRecords[sceneNumber];
    mb_field_setup(scene);
    REG_BG3CNT = gMb.bg3cnt = BGCNT_PRIORITY(3) | BGCNT_SCREENBASE(22) | BGCNT_TXT512x512;

    /* the tiles are unpacked the first time only, then they stay in their copy */
    if (!gMb.game->tilesLoaded)
    {
        huff_uncomp(gFieldBgTiles, BG_TILES(0, 0));
        CpuFastCopy(BG_TILES(0, 0), (void *)FIELD_TILES_COPY, FIELD_TILES_SIZE);
        huff_uncomp(gFieldObjTiles, OBJ_TILES(0));
        gMb.game->tilesLoaded = true;
    }

    /* the tiles and palettes of this kind of field */
    CpuCopy32((void *)(FIELD_TILES_COPY + gFieldFirstTiles[scene->style]), BG_TILES(0, 1), TILE_SIZE_4BPP);
    CpuCopy32((void *)(FIELD_TILES_COPY + gFieldSecondTiles[scene->style]), BG_TILES(0, 16),
              18 * TILE_SIZE_4BPP);
    CpuCopy16(gFieldBgPalette, gMb.bgPalette, sizeof(gMb.bgPalette));
    CpuCopy16(gFieldObjPalette, gMb.objPalette, sizeof(gMb.objPalette));

    /* lava fields have their own colours */
    if (scene->style == FIELD_STYLE_LAVA)
    {
        gMb.bgPalette[0x13] = gLavaColors[0];
        gMb.bgPalette[0x14] = gLavaColors[1];
        gMb.bgPalette[0x15] = gLavaColors[2];
        gMb.bgPalette[0x16] = gLavaColors[3];
        gMb.objPalette[0xC8] = gLavaColors[1];
        gMb.objPalette[0xC9] = gLavaColors[2];
        gMb.objPalette[0xCB] = gLavaColors[3];
    }

    CpuCopy16(gMb.bgPalette, (void *)BG_PLTT, sizeof(gMb.bgPalette));
    CpuCopy16(gMb.objPalette, (void *)OBJ_PLTT, sizeof(gMb.objPalette));

    /* the layout: each cell, and how many times it comes in a row */
    field = &gMb.scene->field;
    cells = field->cells;
    map = FIELD_MAP;
    place = 0;
    block = 0;

    layout = gSceneLayouts[gMb.game->sceneNumber];
    while (*layout != LAYOUT_END)
    {
        if (*layout == LAYOUT_NEXT_BLOCK)
        {
            block += 32;
            place = 0;
            if (!(block & 32))
                block += 31 * 64;
        }
        else
        {
            u8 cell = *layout++;
            u16 tile;
            u8 count;

            /* The POW block stays as it was, only some stages bring a new one */
            if (cell >= CELL_POW && cell <= CELL_POW + 3 &&
                !(gMb.game->sceneNumber == 0 || gMb.game->sceneNumber == 3 || gMb.game->sceneNumber == 8 ||
                  gMb.game->sceneNumber == 15 || gMb.game->sceneNumber == 22))
                cell = cells[block + place];
            tile = gCellTiles[cell];

            count = *layout;
            for (i = 0; i < count; i++)
            {
                *map = tile;
                map++;
                cells[block + place] = cell;
                place++;
                if (!(place & 31))
                    place += 32;
            }
        }

        layout++;
    }

    /* the coins of a bonus stage are put on the field */
    mb_place_coins(scene->coins);

    /* the background picture of this field style goes behind the field */
    switch (scene->style)
    {
    case FIELD_STYLE_PIPES:
        lz77_uncomp_vram(gFieldPipesMap, FIELD_BACK_MAP);
        break;
    case FIELD_STYLE_LAVA:
        lz77_uncomp_vram(gFieldLavaMap, FIELD_BACK_MAP);
        break;
    case FIELD_STYLE_CASTLE:
        lz77_uncomp_vram(gFieldCastleMap, FIELD_BACK_MAP);
        break;
    case FIELD_STYLE_SNOW:
        lz77_uncomp_vram(gFieldSnowMap, FIELD_BACK_MAP);
        break;
    }

    /* the stage starts with its title */
    gMb.phase = CLASSIC_TITLE;
    gMb.sceneReady = true;
    gMb.game->powShake = 0;
    gMb.palRequest = 0;
    gMb.game->timer = 0;

    gMb.game->redrawPanel = false;
    gMb.game->frozen = false;
    gMb.game->winners = 0;
    gMb.game->fieldStyle = scene->style;
    gMb.game->fieldAnimStep = 0;
    gMb.game->fieldAnimTimer = 0;

    /* the title sign is reset */
    title = gMb.game->stageTitle;
    title->signX = BONUS_SIGN_START_X;
    title->signEndX = -BONUS_SIGN_START_X;
    title->signArrived = false;
    title->signTimer = 0;
    title->colorTimer = 0;
    title->color = 0;

    gMb.game->floorTimer = 0;
    gMb.actorsOut = 0;
    gMb.unused458F = 0;
    gMb.game->playerMax = gMbPlayerCount - 1;

    /* the credits are given once, at the first stage */
    if (gMb.level == 1)
        gMb.game->credits = gMbPlayerCount;

    /* the players, the actors and the enemy spawns are set up */
    mb_players_init();
    gMb.game->redrawPanel = true;
    mb_redraw_panel();
    mb_init_actors();
    mb_effects_init();
    mb_spawn_init(scene->spawns);
    mb_spawn_set_fireball_timers();

    /* the targets start at zero; the number of icicles depends on the frame of the start */
    field->redTarget = 0;
    field->greenTarget = 0;
    field->icicleCount = gMb.frameCounter & 31;
    mb_spawn_icicles();

    /* enemies to kick off the field; none left means the stage is cleared */
    gMb.game->targetsLeft = scene->targetCount;
    gMb.game->bonusCoins = 0;
    gMb.game->bonusTime = 0;
    gMb.game->bonusTimeColor = 0;

    /* a bonus stage: its coins, and the time, shorter from level 15 on */
    if (scene->coins != NULL)
    {
        u16 *frame;

        gMb.game->bonusCoins = gMb.game->targetsLeft;
        gMb.game->bonusTime = 20 * 60;
        if (gMb.level > 14)
            gMb.game->bonusTime = 15 * 60;

        /* the frame of the timer: a top row and a bottom row of tiles */
        frame = BONUS_TIME_FRAME;

        for (i = 0; i < 6; i++)
        {
            frame[i] = gBonusTimeFrameTop[i];
            frame[i + 64] = gBonusTimeFrameBottom[i];
        }

        frame += 32;
        frame[0] = BONUS_TIME_LEFT;
        frame[3] = BONUS_TIME_POINT;
        frame[5] = BONUS_TIME_RIGHT;
        mb_draw_bonus_time();
        gMb.palRequest = 0;
    }

    /* the screen starts at the camera of the player on this console */
    mb_reset_scroll();
    player = gMb.players[localPlayer];

    gMb.scroll[0].y = 256;
    gMb.scroll[2].x = player->cameraX;
    gMb.scroll[1].x = player->cameraX;
    gMb.scroll[2].y = player->cameraY;
    gMb.scroll[1].y = player->cameraY;
    gMb.scroll[3].x = player->cameraX >> 1;
    gMb.scroll[3].y = player->cameraY >> 1;

    /* the backgrounds are scrolled to the camera, then they are blended */
    mb_bg_scroll_to_regs();
    REG_BLDCNT = gMb.bldcnt =
        BLDCNT_TGT2_BG0 | BLDCNT_TGT2_BG1 | BLDCNT_TGT2_BG2 | BLDCNT_TGT2_BG3 | BLDCNT_EFFECT_BLEND;
    gMb.bldalpha = 0xB0B;
    REG_BLDALPHA = BLDALPHA_BLEND(11, 11);
    REG_BLDY = gMb.bldy = 11;

    /* more than one player: the link cable is set up */
    if (gMbPlayerCount > 1)
    {
        gMbLink.sendCount = -1;
        REG_SIO_MULTI->send = LINK_WORD_IDLE;

        /* each slot starts empty; the players in the game send the sync word */
        for (i = 0; i < LINK_PLAYERS_MAX; i++)
        {
            gMbLink.recvCount[i] = -1;
            gMbLink.joined[i] = false;
            gMbLink.complete[i] = false;
            if ((gMbFigureMask >> i) & 1)
                REG_SIOMULTI(i) = LINK_WORD_SYNC;
        }

        REG_IF = IRQ_TIMER3 | IRQ_SERIAL;

        /* the parent is driven by timer 3, a child by the serial interrupt */
        if (gMbLink.type == SIO_MULTI_SD)
            REG_IE = gMb.ie = IRQ_VBLANK | IRQ_TIMER3 | IRQ_GAMEPAK;
        else
            REG_IE = gMb.ie = IRQ_VBLANK | IRQ_SERIAL | IRQ_GAMEPAK;
    }
    else
    {
        REG_IE = gMb.ie = IRQ_VBLANK | IRQ_GAMEPAK;
    }

    /* the interrupts and the screen are switched on */
    gMb.vblankCallback = 1;
    REG_DISPSTAT = gMb.dispstat = DISPSTAT_VBLANK_IRQ;
    REG_IME = 1;
    REG_DISPCNT = gMb.dispcnt;
    gMb.vblankFlag &= ~1;

    /* wait for the next vertical blank */
    while (true)
    {
        if (gMb.vblankFlag & 1)
            break;
    }

    /* the sound is on; the stage's jingle plays first, if it has one */
    gMb.vblankFlag &= ~1;
    m4a_sound_vsync_on();
    gMb.game->jingle = scene->jingle;
    gMb.game->song = scene->song;

    if (gMb.game->jingle)
        m4a_song_start(scene->jingle);
}

/* The sign "BONUS GAME". Returns true while it is on the screen. */
u8 mb_bonus_sign_step(void)
{
    struct MbStageTitle *title = gMb.game->stageTitle;
    u8 signTimer = title->signTimer;
    u8 colorTimer = title->colorTimer;
    u8 color = title->color;
    struct MbSprite sprite;

    /* no sign without bonus coins, and none when the timer is low or the sign is gone */
    if (gMb.game->bonusCoins == 0 || gMb.game->timer <= 24 || signTimer == SIGN_GONE)
        return false;

    /* the letters change their colour after a time for each colour */
    colorTimer++;
    if (colorTimer >= gBonusSignDurations[color])
    {
        colorTimer = 0;
        color = (color + 1) & 3;
        gMb.objPalette[0xAF] = gBonusSignColors[color];
        gMb.palRequest |= PAL_REQUEST_OBJ;
    }

    title->colorTimer = colorTimer;
    title->color = color;

    /* the sign is drawn from three sprites side by side */
    sprite.x = (title->signX >> 8) + 64;
    sprite.y = 24;
    sprite.shape = OAM_SHAPE_WIDE;
    sprite.hFlip = false;
    sprite.vFlip = false;
    sprite.palette = 10;

    sprite.priority = 0;
    sprite.objMode = 0;
    sprite.size = 3;
    sprite.tile = 0x380;
    gMb.game->drawSprite(&sprite);

    sprite.x += 64;
    sprite.shape = OAM_SHAPE_SQUARE;
    sprite.size = 2;
    sprite.tile = 0x388;
    gMb.game->drawSprite(&sprite);

    sprite.shape = OAM_SHAPE_TALL;
    sprite.x += 32;
    sprite.tile = 0x38C;
    gMb.game->drawSprite(&sprite);

    /* the sign slides until it stops in the middle */
    if (!title->signArrived)
    {
        s32 x = title->signX;

        if (x != 0)
        {
            x -= BONUS_SIGN_SPEED;
            if (x <= 0)
                x = 0;
        }

        title->signX = x;
        if (x == 0)
            title->signArrived = true;
    }
    else
    {
        /* it waits in the middle for a while */
        signTimer++;

        /* then the sign slides out to the left */
        if (signTimer > 119)
        {
            s32 x = title->signX - BONUS_SIGN_SPEED;

            if (x <= -BONUS_SIGN_START_X)
                x = -BONUS_SIGN_START_X;

            title->signX = x;
            if (x <= -BONUS_SIGN_START_X)
                title->signTimer = SIGN_GONE;
        }
        else
        {
            title->signTimer = signTimer;
        }
    }

    /* the timer goes down while the sign is on */
    gMb.game->timer--;
    return true;
}

/* "PHASE n" and the jingle, then the stage begins. */
void mb_classic_title(void)
{
    u16 timer = gMb.game->timer;
    u8 signShown;

    timer++;
    gMb.game->timer = timer;
    mb_floors_blink_step();
    signShown = mb_bonus_sign_step();
    mb_draw_stage_title(timer, 88, 64);

    /* with several players, this console's player sign is shown */
    if (gMb.game->playerMax != 0)
        mb_draw_local_player_sign();

    mb_draw_field();

    /* the stage starts when the sign is done, or after 120 steps */
    if (signShown || timer > 120)
    {
        gMb.game->timer = 121;

        /* the music was held back: it starts now, and the play begins */
        if (gMPlayMusic.status & PLAYER_PAUSED)
        {
            m4a_song_start(gMb.game->song);
            gMb.game->frozen = false;

            if (gMb.game->playersOver)
                gMb.phase = CLASSIC_PLAY_ON;
            else
                gMb.phase = CLASSIC_PLAY;
        }
    }
}

/* Runs one frame of a classic stage. The bonus time runs down; the field, the players and the enemies move
 * unless the game is paused. */
void mb_classic_play(void)
{
    /* the bonus time runs down; at zero the time is up */
    if (gMb.game->bonusCoins != 0)
    {
        if (gMb.pause == PAUSE_OFF)
        {
            gMb.game->bonusTime--;
            mb_draw_bonus_time();

            /* time is up: the stage freezes */
            if (gMb.game->bonusTime == 0)
            {
                gMb.game->timer = 0;
                gMb.game->frozen = true;
                gMb.phase = CLASSIC_TIME_UP;
            }
        }
    }

    /* nothing moves while the game is paused */
    if (gMb.pause == PAUSE_OFF)
    {
        mb_effects_update();
        mb_players_step();
        mb_update_actors();
    }

    /* the top panel is updated */
    mb_redraw_panel();

    /* new enemies and fireballs come only in a running stage without bonus coins */
    if (!gMb.game->frozen && !gMb.game->bonusCoins)
    {
        mb_spawn_enemies();
        mb_spawn_fireballs();
    }
}

/* ==========================================================================
 * Game over and continue
 * ========================================================================== */

/* "GAME OVER" for a player without lives; after five and a half seconds also "PHASE n" and a blinking "PRESS
 * START": the player may go on. */
void mb_draw_game_over(struct MbPlayer *player)
{
    u8 id = player->id;
    u16 overTimer = player->overTimer;
    struct MbSprite sprite;

    /* only the console of this player draws the words */
    if (id == gMb.game->localPlayer)
    {
        sprite.x = 52;
        sprite.y = 48;
        sprite.hFlip = false;
        sprite.vFlip = false;
        sprite.palette = 15;

        sprite.priority = 0;
        sprite.objMode = 0;
        sprite.shape = OAM_SHAPE_WIDE;
        sprite.size = 2;
        sprite.tile = 0x2E0;
        gMb.game->drawSprite(&sprite);

        sprite.x += 32;
        sprite.tile = 0x2E4;
        gMb.game->drawSprite(&sprite);
        sprite.x += 38;
        sprite.tile = 0x2E8;
        gMb.game->drawSprite(&sprite);

        sprite.x += 32;
        sprite.tile = 0x2EC;
        gMb.game->drawSprite(&sprite);
    }

    /* the words come after a wait, and only while enemies are left */
    if (gMb.game->targetsLeft != 0 && overTimer > 329)
    {
        /* the notice sound plays once, when the words start */
        if (overTimer == 330)
        {
            m4a_song_start(SONG_NOTICE);
        }
        else
        {
            if (id == gMb.game->localPlayer)
                mb_draw_stage_title(25, 88, 80);

            /* PRESS START blinks */
            if (!(gMb.frameCounter & 0x10) && id == gMb.game->localPlayer)
            {
                u8 i;

                sprite.y = 120;
                sprite.palette = 9;
                sprite.x = 76;
                sprite.shape = OAM_SHAPE_SQUARE;
                sprite.size = 0;

                for (i = 0; i < 5; i++)
                {
                    sprite.tile = gPressStartTiles[i];
                    gMb.game->drawSprite(&sprite);
                    sprite.x += 8;
                }

                /* the second half of the letters starts further right */
                sprite.x = 124;
                sprite.shape = OAM_SHAPE_SQUARE;
                sprite.size = 0;

                for (i = 5; i < 10; i++)
                {
                    sprite.tile = gPressStartTiles[i];
                    gMb.game->drawSprite(&sprite);
                    sprite.x += 8;
                }
            }
        }
    }
}

/* The question "CONTINUE?" for a player without lives: "GAME OVER" is above it, and the players with that
 * question are asked one after the other. Only his own console shows it. */
void mb_draw_continue(struct MbPlayer *player)
{
    u8 id = player->id;
    u8 declines = player->declines;
    u16 overTimer = player->overTimer;
    struct MbSprite sprite;
    u8 i;

    /* only the console of this player draws the question */
    if (id == gMb.game->localPlayer)
    {
        sprite.x = 84;
        sprite.y = 48;
        sprite.hFlip = false;
        sprite.vFlip = false;
        sprite.priority = 0;
        sprite.objMode = 0;

        sprite.palette = 12;
        sprite.shape = OAM_SHAPE_WIDE;
        sprite.size = 2;
        sprite.tile = CONTINUE_GAME_TILE;
        gMb.game->drawSprite(&sprite);

        /* the four letters of OVER come after the wide picture */
        sprite.x += 40;
        sprite.shape = OAM_SHAPE_TALL;
        sprite.size = 0;

        for (i = 0; i < 4; i++)
        {
            sprite.tile = gContinueOverTiles[i];
            gMb.game->drawSprite(&sprite);
            sprite.x += 8;
        }
    }

    /* the player waits until it is his turn in the queue of questions */
    overTimer++;
    if (overTimer < 104)
    {
        player->overTimer = overTimer;
    }
    else if (overTimer == 104)
    {
        /* his turn in the queue: the notice sounds on his own console */
        if (gMb.game->continueQueue[0] == id + 1)
        {
            player->overTimer = overTimer;
            if (id == gMb.game->localPlayer)
                m4a_song_start(SONG_NOTICE);
        }
    }
    else if (gMb.game->credits != 0 && id == gMb.game->localPlayer && gMb.game->continueQueue[0] == id + 1)
    {
        /* the question is drawn only while credits are left */
        sprite.palette = 9;
        sprite.shape = OAM_SHAPE_SQUARE;
        sprite.size = 0;
        sprite.x = 84;
        sprite.y = 72;
        sprite.palette = 10;

        /* the word CONTINUE? in nine letters */
        for (i = 0; i < 9; i++)
        {
            sprite.tile = gContinueTiles[i];
            gMb.game->drawSprite(&sprite);
            sprite.x += 8;
        }

        /* the answers YES and NO, coloured by the declines */
        sprite.x = 112;
        sprite.y = 88;
        sprite.palette = (declines ^ 1) + 10;

        for (i = 0; i < 3; i++)
        {
            sprite.tile = gContinueYesTiles[i];
            gMb.game->drawSprite(&sprite);
            sprite.x += 8;
        }

        sprite.x = 112;
        sprite.y = 104;
        sprite.palette = declines + 10;

        for (i = 0; i < 2; i++)
        {
            sprite.tile = gContinueNoTiles[i];
            gMb.game->drawSprite(&sprite);
            sprite.x += 8;
        }

        /* the hand points at the answer and blinks */
        if (gMb.frameCounter & 0x10)
        {
            sprite.x = 88;
            sprite.y = declines * 16 + 83;
            sprite.palette = 10;
            sprite.shape = OAM_SHAPE_SQUARE;
            sprite.size = 1;
            sprite.tile = CONTINUE_HAND_TILE;
            gMb.game->drawSprite(&sprite);
            sprite.size = 0;
        }

        /* the credit count, with its label */
        sprite.x = 88;
        sprite.y = 120;
        sprite.palette = 12;

        for (i = 0; i < 6; i++)
        {
            sprite.tile = gCreditTiles[i];
            gMb.game->drawSprite(&sprite);
            sprite.x += 8;
        }

        sprite.x += 8;
        sprite.tile = gMb.game->credits + CONTINUE_DIGIT_TILE;
        gMb.game->drawSprite(&sprite);

        /* the boxes that frame the answers */
        sprite.palette = 10;
        sprite.priority = 0;
        sprite.size = 2;
        sprite.shape = OAM_SHAPE_SQUARE;
        sprite.x = 80;
        sprite.y = 68;
        sprite.tile = CONTINUE_BOX_TILE;

        gMb.game->drawSprite(&sprite);
        sprite.y = 100;
        sprite.tile = CONTINUE_BOX_TILE;
        gMb.game->drawSprite(&sprite);

        sprite.x = 112;
        sprite.y = 68;
        sprite.tile = CONTINUE_BOX_TILE;
        gMb.game->drawSprite(&sprite);
        sprite.y = 100;
        sprite.tile = CONTINUE_BOX_TILE;
        gMb.game->drawSprite(&sprite);

        sprite.shape = OAM_SHAPE_TALL;
        sprite.x = 144;
        sprite.y = 68;
        sprite.tile = CONTINUE_BOX_TILE;
        gMb.game->drawSprite(&sprite);

        sprite.y = 100;
        sprite.tile = CONTINUE_BOX_TILE;
        gMb.game->drawSprite(&sprite);
    }
}

/* Like mb_classic_play while some players have no lives left. */
void mb_classic_play_on(void)
{
    if (gMb.game->bonusCoins != 0)
    {
        if (gMb.pause == PAUSE_OFF)
        {
            /* the bonus time counts down while the game is not paused */
            gMb.game->bonusTime--;
            mb_draw_bonus_time();

            if (gMb.game->bonusTime == 0)
            {
                gMb.game->timer = 0;
                gMb.phase = CLASSIC_TIME_UP;
            }
        }
    }

    /* when not paused: effects, players and actors take their step */
    if (gMb.pause == PAUSE_OFF)
    {
        u8 i;

        for (i = 0; i < PLAYER_COUNT; i++)
        {
            struct MbPlayer *player;

            player = gMb.players[i];
            if (player->state == PLAYER_CONTINUE)
                mb_draw_continue(player);
            if (gMb.game->playersOver & gFigureMaskTable[i])
                mb_draw_game_over(player);
        }

        mb_effects_update();
        mb_players_step();
        mb_update_actors();
    }

    mb_redraw_panel();

    /* new enemies and fireballs come, unless the game is frozen and paused */
    if (!gMb.game->frozen || gMb.pause == PAUSE_OFF)
    {
        mb_spawn_enemies();
        mb_spawn_fireballs();
    }
}

/* ==========================================================================
 * The stage is cleared
 * ========================================================================== */

/* All enemies are gone: three seconds until the next stage, longer with a "GAME OVER" on the screen. */
void mb_classic_cleared(void)
{
    u16 duration = 180;
    u16 timer = gMb.game->timer;

    mb_draw_field();

    /* the GAME OVER signs are drawn only when not paused */
    if (gMb.pause == PAUSE_OFF)
    {
        u8 i;

        for (i = 0; i < PLAYER_COUNT; i++)
        {
            struct MbPlayer *player;

            player = gMb.players[i];

            if (gMb.game->playersOver & gFigureMaskTable[i])
            {
                mb_draw_game_over(player);
                duration = 330;
            }
        }
    }

    timer++;
    gMb.game->timer = timer;

    /* at the end of the wait the screen darkens and the next stage begins */
    if (timer >= duration)
    {
        gMb.game->timer = 0;
        gMb.bldcnt = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
        if (gMb.game->playerMax == 0)
            gMb.bldy = 0;

        gMb.phase = CLASSIC_NEXT_STAGE;
    }
}
