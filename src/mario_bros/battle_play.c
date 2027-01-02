/* A battle over the link cable: a course is loaded, and the next round follows. */

#include "agb/libagbsyscall.h"
#include "mario_bros/actor_slots.h"
#include "mario_bros/battle_draw.h"
#include "mario_bros/battle_play.h"
#include "mario_bros/battle_result.h"
#include "mario_bros/bowser.h"
#include "mario_bros/scroll.h"
#include "mario_bros/trash_can.h"
#include "mario_bros/cell_grid.h"
#include "mario_bros/classic.h"
#include "mario_bros/enemy.h"
#include "mario_bros/link.h"
#include "mario_bros/m4a.h"
#include "mario_bros/main.h"
#include "mario_bros/player_collision.h"
#include "mario_bros/player_setup.h"
#include "mario_bros/result_draw.h"
#include "mario_bros/field_setup.h"
#include "mario_bros/screen_util.h"
#include "mario_bros/spawn_schedule.h"
#include "struct/sio_multi_cnt.h"

#define FIELD_MAP ((u16 *)(VRAM + FIELD_MAP_OFFSET))

/* The interrupt of a cartridge that is pulled out */
#ifdef BATTLE_PROGRAM
#define IRQ_CARTRIDGE 0
#else
#define IRQ_CARTRIDGE IRQ_GAMEPAK
#endif

/* The courses with Bowser: the last one of every group */
#define SCENE_BOWSER_1 3
#define SCENE_BOWSER_2 7
#define SCENE_BOWSER_3 11

/* MbMain.phase in a battle: enum MbBattlePhase */
MbFn *const gBattlePhaseTable[] = {
#include "data/mario_bros/battle_play/gBattlePhaseTable.inc"
};

/* Sets up the field of the next round: the tiles, the cells of the layout, the coins, the players and the
 * sound. The round starts in the title phase. */
void mb_battle_load(void)
{
    u8 sceneNumber = gMb.game->sceneNumber;
    u8 localPlayer = gMb.game->localPlayer;
    struct MbField *field;
    struct MbPlayer *player;
    const struct MbSceneRecord *scene;
    u8 *cells;
    u16 *map;
    const u8 *layout;
    u8 powPlaced;
    u16 place;
    u16 block;
    u16 i;

    /* the interrupts stop while the field is written */
#ifdef BATTLE_PROGRAM
    mb_screen_off();
#else
    mb_stop_irqs();
#endif
    gMb.dispcnt = DISPCNT_BG0_ON | DISPCNT_BG1_ON | DISPCNT_BG2_ON | DISPCNT_BG3_ON | DISPCNT_OBJ_ON;
    scene = gBattleSceneRecords[sceneNumber];
    REG_DISPCNT = gMb.dispcnt | DISPCNT_FORCED_BLANK;
    mb_field_setup(scene);

    /* the tiles of the field are copied aside the first time only */
    if (!gMb.game->tilesLoaded)
    {
        CpuFastCopy(BG_TILES(0, 0), (void *)FIELD_TILES_COPY, FIELD_TILES_SIZE);
        gMb.game->tilesLoaded = true;
    }

    /* the tiles of the field style go to the screen: the first set and the second set */
    DmaCopy32(3, FIELD_TILES_COPY + gFieldFirstTiles[scene->style], BG_TILES(0, 1), TILE_SIZE_4BPP);
    DmaCopy32(3, FIELD_TILES_COPY + gFieldSecondTiles[scene->style], BG_TILES(0, 16), 18 * TILE_SIZE_4BPP);

    /* the cells of the field are written while the layout is read */
    field = &gMb.scene->field;
    cells = field->cells;
    map = FIELD_MAP;
    place = 0;
    block = 0;
    layout = gBattleLayouts[gMb.game->sceneNumber];
    powPlaced = false;

    /* the layout is a list of cells, each with a count; LAYOUT_NEXT_BLOCK starts a new block */
    while (*layout != LAYOUT_END)
    {
        /* a new block is 32 tiles to the right; after every second block the map goes 32 rows down */
        if (*layout == LAYOUT_NEXT_BLOCK)
        {
            block += 32;
            place = 0;
            if (!(block & 32))
                block += 31 * 64;
        }
        else
        {
            u8 cell;
            u16 tile;
            u8 count;
            u16 n;

            /* With two players the trash can stands where the second POW block would be. */
            if (gMb.game->playerMax <= 1)
            {
                if (*layout >= CELL_POW && *layout <= CELL_POW + 3)
                {
                    if (powPlaced == true)
                    {
                        cell = CELL_AIR;
                    }
                    else
                    {
                        if (*layout == CELL_POW + 3)
                            powPlaced = true;

                        cell = *layout;
                    }
                }
                else
                {
                    cell = *layout;
                }
            }
            else
            {
                cell = *layout;
            }

            layout++;
            tile = gCellTiles[cell];

            /* the count: how many cells of this kind follow in a row */
            count = *layout;
            for (n = 0; n < count; n++)
            {
                *map = tile;
                map++;
                cells[block + place] = cell;
                place++;

                /* at the end of a row of 32 cells the place goes on to the next row of the block */
                if (!(place & 31))
                    place += 32;
            }
        }

        layout++;
    }

    mb_place_coins(scene->coins);
    gMb.phase = BATTLE_TITLE;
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
    gMb.actorsOut = 0;
    gMb.unused458F = 0;
    gMb.game->playerMax = gMbPlayerCount - 1;

    mb_draw_coin_meters();
    mb_players_init();

    /* each player starts with the coins of his handicap */
    for (i = 0; i <= gMb.game->playerMax; i++)
    {
        player = gMb.players[i];
        player->coins = gMb.game->handicaps[i];
        mb_player_show_coins(player);
    }

    mb_init_actors();
    mb_effects_init();
    mb_spawn_init(scene->spawns);
    mb_spawn_set_fireball_timers();

    /* the targets are reset; the icicles start with a number from the frame counter */
    field->redTarget = 0;
    field->greenTarget = 0;
    field->icicleCount = gMb.frameCounter & 31;
    mb_spawn_icicles();

    /* the three Bowser scenes start with Bowser on the field */
    if (sceneNumber == SCENE_BOWSER_1 || sceneNumber == SCENE_BOWSER_2 || sceneNumber == SCENE_BOWSER_3)
    {
        i = mb_actor_spawn(ACTOR_BOWSER, 0, 0);
        mb_bowser_update(gMb.actors[i]);
    }

    gMb.game->frozen = true;

    /* with one player the trash can is the last actor */
    if (gMb.game->playerMax <= 1)
    {
        i = ACTOR_COUNT - 1;
        gMb.actors[i]->index = i;
        gMb.actors[i]->kind = ACTOR_TRASH_CAN;
        gMb.actorKinds[i] = ACTOR_TRASH_CAN;
        mb_trash_can_init(gMb.actors[i]);
    }

    mb_reset_scroll();
    player = gMb.players[localPlayer];

    /* the screen layers scroll with the local player's camera; some move at half speed */
    gMb.scroll[0].y = 256;
    gMb.scroll[1].x = player->cameraX;
    gMb.scroll[1].y = player->cameraY;
    gMb.scroll[2].y = 256;
    gMb.scroll[3].x = player->cameraX >> 1;
    gMb.scroll[3].y = player->cameraY >> 1;

    mb_bg_scroll_to_regs();
    REG_BLDCNT = gMb.bldcnt =
        BLDCNT_TGT2_BG0 | BLDCNT_TGT2_BG1 | BLDCNT_TGT2_BG2 | BLDCNT_TGT2_BG3 | BLDCNT_EFFECT_BLEND;

    gMb.bldalpha = 0xB0B;
    REG_BLDALPHA = BLDALPHA_BLEND(11, 11);
    REG_BLDY = gMb.bldy = 11;
    gMbLink.sendCount = -1;
    REG_SIO_MULTI->send = LINK_WORD_IDLE;

    /* the link to the other consoles is reset: nothing received, nothing joined */
    for (i = 0; i < LINK_PLAYERS_MAX; i++)
    {
        gMbLink.recvCount[i] = -1;
        gMbLink.joined[i] = false;
        gMbLink.complete[i] = false;

        /* each console that takes part gets the sync word */
        if ((gMbFigureMask >> i) & 1)
            REG_SIOMULTI(i) = LINK_WORD_SYNC;
    }

    /* the interrupts for the link are switched on */
    REG_IF = IRQ_TIMER3 | IRQ_SERIAL;

    /* which link kind is used decides the serial or the timer interrupt */
    if (gMbLink.type == SIO_MULTI_SD)
        REG_IE = IRQ_VBLANK | IRQ_TIMER3 | IRQ_CARTRIDGE;
    else
        REG_IE = IRQ_VBLANK | IRQ_SERIAL | IRQ_CARTRIDGE;

    REG_DISPSTAT = DISPSTAT_VBLANK_IRQ;
    REG_IME = 1;
    REG_DISPCNT = gMb.dispcnt;
    gMb.vblankFlag &= ~1;

    while (true)
    {
        if (gMb.vblankFlag & 1)
            break;
    }

    /* the screen is on; the sound is switched on with the vertical blank */
    gMb.vblankFlag &= ~1;
    m4a_sound_vsync_on();
    gMb.game->jingle = scene->jingle;
    gMb.game->song = scene->song;

    /* the round starts with the scene's jingle, or else its song */
    if (gMb.game->jingle)
        m4a_song_start(scene->jingle);
    else
        m4a_song_start(scene->song);
}

void mb_battle_nop(void) {}

/* The screen fades out with the result on it, then the next course of the group is loaded. */
void mb_battle_next_round(void)
{
    struct MbBattleResult *result = gMb.game->result;
    u8 wins = 0;

    /* someone has won a round: the stage title and the table of wins are drawn */
    if (gMb.game->winners != 0)
    {
        u8 i;

        mb_draw_stage_title(25, 88, result->titleY);

        /* the most wins of any player, to check for the champion */
        for (i = 0; i <= gMb.game->playerMax; i++)
        {
            if (wins < gMb.game->wins[i])
                wins = gMb.game->wins[i];
        }

        /* with BATTLE_WINS_MAX wins a player is the champion; below that the new total is shown */
        if (wins < BATTLE_WINS_MAX)
            mb_result_draw_table(0, RESULT_VIEW_NEW_TOTAL);
        else
            mb_result_draw_table(0, RESULT_VIEW_CHAMPION);
    }

    /* the screen fades out; the result stays on it */
    mb_fade_to_stage(gMb.stage);

    /* at the load phase the next course is loaded */
    if (gMb.phase == BATTLE_LOAD)
    {
        /* a champion starts a new battle from the first course */
        if (wins >= BATTLE_WINS_MAX)
            mb_battle_reset();

        gMb.game->sceneNumber++;

        /* after four courses the next group starts: course 0, 4 or 8, by the battle level */
        if ((gMb.game->sceneNumber & 3) == 0)
        {
            if (gMb.game->battleLevel == 0)
                gMb.game->sceneNumber = 0;
            else if (gMb.game->battleLevel == 1)
                gMb.game->sceneNumber = 4;
            else
                gMb.game->sceneNumber = 8;
        }

        /* the wall tile is cleared, and the actors of the old course are removed */
        CpuFastFill(0, BG_TILES(0, 7), TILE_SIZE_4BPP);
        mb_actors_remove_all();
    }
    else
    {
        /* at the end of the fade the music stops, and a pending sound is started */
        if (gMb.bldy == 30)
            m4a_mplay_all_stop();
        if (gMb.bldy == 31)
            gMb.soundPending = true;
    }
}

/* One frame of the battle */
void mb_battle_step(void)
{
    gBattlePhaseTable[gMb.phase]();
}
