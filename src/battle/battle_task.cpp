/* The task of a battle: set-up, one frame, the end, and the music. */

#include "global.h"
#include "battle/battle_engine.h"
#include "battle/battle_hud.h"
#include "battle/battle_map.h"
#include "battle/battle_screen.h"
#include "battle/battle_setup.h"
#include "battle/battle_sprites.h"
#include "battle/battle_task.h"
#include "battle/status_marks.h"
#include "battle/tile_window.h"
#include "effect/models.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "math/mt19937.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_params.h"
#include "struct/battle_work.h"
#include "struct/obj_list_head.h"
#include "struct/palette_fader.h"
#include "struct/room.h"
#include "struct/script.h"
#include "struct/songs.h"
#include "struct/sound_ids.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/tile_window.h"
#include "struct/world.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/task.h"

World *gWorld;
BattleWork *gWorkBuf;

const u8 gRoomBattleBackgrounds[] = {
#include "data/battle/battle_task/gRoomBattleBackgrounds.inc"
};

static void (*gBattleFrameFunc)(void);

static void battle_init(void);
static void battle_setup_frame(void);

/* Starts the battle that Room::start_next_battle has worked out (params). The background comes from the
 * battle, or from the room. */
BattleTask::BattleTask(u32 prio, const char *tag, BattleParams *params) : Task(prio, tag)
{
    gWorkBuf = (BattleWork *)params;
    mt19937_seed(gSys.mt, gSys.updateCount);

    gSys.keyMask = KEYS_ALL;
    gSys.dpadTurns = 0;
    gSys.swapUpDown = 0;
    gSys.swapRightLeft = 0;
    gSys.keys[KEY_SLOT_GAME].delay = 10;
    gSys.keys[KEY_SLOT_GAME].interval = 8;
    gBattleFrameFunc = battle_init;

    if (params->background <= 0)
    {
        params->background = gBattles[params->battle].background;

        if (params->background <= 0)
        {
            s8 background = gRoomBattleBackgrounds[((Room *)parent)->room];

            params->background = background;
        }
    }
}

/* Destructor of the task of a battle; the room goes on. */
BattleTask::~BattleTask()
{
    gSys.keys[KEY_SLOT_GAME].delay = 10;
    gSys.keys[KEY_SLOT_GAME].interval = 2;

    /* the battle world is only freed if it is still there */
    if (gWorld != NULL)
    {
        /* the hint window closes first */
        hint_window_close();
        set_irq_callback(IRQ_SLOT_VBLANK, gWorld->frameHook);
        for (Actor *obj = gWorld->layers; obj != NULL; obj = obj->next)
            actor_release(obj);

        /* the objects of the battle are freed */
        delete gWorld->cur;
        delete gWorld->battleMap;
        delete gWorld->fader;
        delete gWorld->tileWindow;
        delete gWorld->cellGrid;

        REG_BUF_BG0HOFS = 0;
        REG_BUF_BG0VOFS = 0;
        REG_BUF_BG1HOFS = 0;
        REG_BUF_BG1VOFS = 0;
        REG_BUF_BG2HOFS = 0;
        REG_BUF_BG2VOFS = 0;
        REG_BUF_BG3HOFS = 0;
        REG_BUF_BG3VOFS = 0;

        /* the world and the sprites go back to the heap */
        heap_free(gWorld);
        gWorld = NULL;
        sprites_free();
    }

    if (gWorkBuf != NULL)
    {
        heap_free(gWorkBuf);
        gWorkBuf = NULL;
    }

    parent->resume();
    gSys.noPoll = 0;
}

/* First frame: allocates everything. The parameters stay in the old gWorkBuf. */
static void battle_init(void)
{
    gWorld = heap_alloc_block(HEAP_IWRAM, sizeof(World), "yBtl");
    gMemFill(0, gWorld, sizeof(World));
    gWorld->params = (BattleParams *)gWorkBuf;

    gWorkBuf = heap_alloc_block(HEAP_EWRAM, sizeof(BattleWork), "yBtB");
    gMemFill(0, gWorkBuf, sizeof(BattleWork));
    gWorld->params->menu = NO_MENU;
    gWorld->tileBank = (u8 *)(((u32)gWorkBuf->scratch + 31) & ~31);

    for (s32 i = 0; i < 8; i++)
        gWorld->slots[i] = &gWorkBuf->parts[i];

    gWorld->stateTask.fn = battle_setup_start;

    gBattleFrameFunc = battle_setup_frame;
    BattleParams *params = gWorld->params;
    gWorld->battle = params->battle;
    gWorld->party = params->party;
    gWorld->background = params->background;
    gWorld->opening = params->opening;
    gWorld->luigiLeads = params->luigiLeads;
    sprites_init(32 * TILE_SIZE_4BPP, 0, 0, 170);

    gObjLists.mode |= LIST_SHARES_TILES;
    gObjLists.mode |= LIST_SHARES_AFFINE;
}

/* One frame of the battle. It is over when its state function is NULL. */
static void battle_frame(void)
{
    u8 vcount;

    vcount_store(&vcount);
    poll_keys();
    gSys.noPoll = 1;

    if (gSys.keys[KEY_SLOT_PAD].pressed & gWorld->blockedKeys)
        play_sound(SE_KEY_BLOCKED, -1);
    if (!gWorld->blocksKeys && (gSys.keys[KEY_SLOT_PAD].pressed & (START_BUTTON | SELECT_BUTTON)))
        play_sound(SE_KEY_BLOCKED, -1);

    gWorld->affineNext = 31;

    if (gSys.palMask != 0 && gWorld->holdTimer != 0)
    {
        gWorld->holdTimer--;

        if (gWorld->holdTimer == 0)
            gSys.oamHold = 0;
        else if (gSys.oamHold)
            return;
    }

    if (gWorld->battleMap != NULL)
        gWorld->battleMap->scroll();
    if (gWorld->tileWindow != NULL)
        gWorld->tileWindow->free_blocks();

    battle_update_sprites();
    run_task_list(&gWorld->blockingTasks);
    model_tasks_step();
    sprites_draw();
    run_task_list(&gWorld->modelTasks);
    run_task_list(&gWorld->drawTasks);
    draw_nodes_step();

    if (gActiveObjList->oamUsed != 0)
        gSortOamNodes(gActiveObjList->oamNodes, gActiveObjList->oamCur);

    command_ring_draw_labels();
    status_marks_update();

    if (gActiveObjList->oamUsed != 0)
    {
        /* all but the last node, which only ends the list */
        OamNode *node = gActiveObjList->oamCur->prev;

        node->next = NULL;
        gSys.oamCur = gWriteOamNodes(gObjLists.oamNodes, gSys.oamCur);
        node->next = gActiveObjList->oamCur;
    }

    gSys.oamCur = shadows_draw(gSys.oamCur);
    sprites_step_anims();
    hammer_sprites_set_color();

    if (gWorld->paused == 0)
    {
        /* the buttons of the bro whose turn it is */
        u32 confirm = gSys.keys[KEY_SLOT_GAME].pressed & A_BUTTON;

        gWorld->confirm = confirm;
        gWorld->cancel = (gSys.keys[KEY_SLOT_GAME].pressed >> 1) & 1; /* B */

        if (gWorld->active->id == PART_ID_LUIGI)
        {
            u32 marioConfirm = gWorld->confirm;

            gWorld->confirm = gWorld->cancel;
            gWorld->cancel = marioConfirm;
        }

        /* stretched anew every frame */
        ActorPart **parts = gWorld->slots;

        for (s32 i = 0; i < 8; i++)
        {
            if (parts[i] != NULL && parts[i]->body.sprite != NULL)
                parts[i]->body.sprite->stretchY = Q8(1.0);
        }

        gWorld->stateTask.fn(&gWorld->stateTask);
        contact_list_update();
        gWorld->frameCount++;
    }

    run_task_list(&gWorld->lateTasks);
    battle_update_vram(vcount);

    if (gWorld->stateTask.fn == NULL)
    {
        set_irq_callback(IRQ_SLOT_VCOUNT, NULL);
        gBattleFrameFunc = NULL;
    }
}

/* Starts the music once the battle has faded in. -2 and -3 go on with the usual music when it plays
 * already. */
void battle_start_music(TaskNode *node)
{
    if (!battle_fade_running())
    {
        BattleParams *params = gWorld->params;

        if (params->music > 0)
        {
            music_play(1, params->music, -1);
        }
        else if (params->music == -1 ||
                 ((params->music == -3 || params->music == -2) && music_current_song(1) != SONG_BATTLE))
        {
            music_play(1, SONG_BATTLE, -1);
        }
        else if (gWorld->params->music == 0)
        {
            music_stop(1);
        }

        node->fn = NULL;
    }
}

void BattleTask::run()
{
    gBattleFrameFunc();
    if (gBattleFrameFunc == NULL)
        delete this;
}

/* Every frame until the background is there. */
static void battle_setup_frame(void)
{
    u8 vcount;

    vcount_store(&vcount);
    gWorld->stateTask.fn(&gWorld->stateTask);
    run_task_list(&gWorld->lateTasks);
    battle_update_vram(vcount);

    if (gWorld->battleMap != NULL)
        gBattleFrameFunc = battle_frame;
}
