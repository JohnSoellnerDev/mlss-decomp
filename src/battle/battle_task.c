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
#include "gfx/palette_fader.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "math/mt19937.h"
#include "script/battle_script.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_params.h"
#include "struct/battle_work.h"
#include "struct/menu_sound.h"
#include "struct/obj_list_head.h"
#include "struct/room.h"
#include "struct/songs.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/world.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/task.h"

extern const u8 gBattleTaskClass[];
extern const u8 gRoomBattleBackgrounds[];

extern void (*gBattleFrameFunc)(void);

/* Starts the battle that room_start_next_battle has worked out (params). The background comes from the
 * battle, or from the room. */
struct Task *battle_task_init(struct Task *task, u32 prio, const u8 *tag, struct BattleParams *params)
{
    s8 background;

    task_insert(task, prio, tag);
    task->vtable = gBattleTaskClass;
    gWorkBuf = (struct BattleWork *)params;
    mt19937_seed(gSys.mt, gSys.updateCount);

    gSys.keyMask = KEYS_ALL;
    gSys.dpadTurns = 0;
    gSys.swapUpDown = 0;
    gSys.swapRightLeft = 0;
    gSys.keys[1].delay = 10;
    gSys.keys[1].interval = 8;
    gBattleFrameFunc = battle_init;

    if (params->background <= 0)
    {
        background = gBattles[params->battle].background;
        params->background = background;
        if (background <= 0)
        {
            background = gRoomBattleBackgrounds[((struct Room *)task->parent)->room];
            params->background = background;
        }
    }

    return task;
}

/* Destructor of the task of a battle; the room goes on. */
void battle_task_destroy(struct Task *task, u32 flags)
{
    struct Actor *obj;

    task->vtable = gBattleTaskClass;
    gSys.keys[1].delay = 10;
    gSys.keys[1].interval = 2;

    if (gWorld != NULL)
    {
        hint_window_close();
        set_irq_callback(IRQ_SLOT_VBLANK, gWorld->frameHook);

        for (obj = gWorld->layers; obj != NULL; obj = obj->next)
            actor_release(obj);

        if (gWorld->cur != NULL)
            battle_script_destroy(gWorld->cur, 3);
        if (gWorld->battleMap != NULL)
            battle_map_destroy(gWorld->battleMap, 3);
        if (gWorld->fader != NULL)
            palette_fader_destroy(gWorld->fader, 3);
        if (gWorld->tileWindow != NULL)
            tile_window_destroy(gWorld->tileWindow, 3);
        if (gWorld->cellGrid != NULL)
            cell_grid_destroy(gWorld->cellGrid, 3);

        REG_BUF_BG0HOFS = 0;
        REG_BUF_BG0VOFS = 0;
        REG_BUF_BG1HOFS = 0;
        REG_BUF_BG1VOFS = 0;
        REG_BUF_BG2HOFS = 0;
        REG_BUF_BG2VOFS = 0;
        REG_BUF_BG3HOFS = 0;
        REG_BUF_BG3VOFS = 0;

        heap_free(gWorld);
        gWorld = NULL;
        sprites_free();
    }

    if (gWorkBuf != NULL)
    {
        heap_free(gWorkBuf);
        gWorkBuf = NULL;
    }

    task_resume(task->parent);
    gSys.noPoll = 0;
    task_remove(task, flags);
}

extern const u8 gHeapTagWorld[];
extern const u8 gHeapTagBattleWork[];

/* First frame: allocates everything. The parameters stay in the old gWorkBuf. */
void battle_init(void)
{
    s32 i;
    struct BattleParams *params;

    gWorld = heap_alloc_block(0, sizeof(struct World), gHeapTagWorld);
    MEM_FILL(0, gWorld, sizeof(struct World));
    gWorld->params = (struct BattleParams *)gWorkBuf;
    gWorkBuf = heap_alloc_block(1, sizeof(struct BattleWork), gHeapTagBattleWork);
    MEM_FILL(0, gWorkBuf, sizeof(struct BattleWork));
    gWorld->params->menu = NO_MENU;
    gWorld->tileBank = (u8 *)ALIGN_UP(WORK_TILES, 32);

    for (i = 0; i < 8; i++)
        gWorld->slots[i] = &gWorkBuf->parts[i];

    gWorld->stateTask.fn = battle_setup_start;
    gBattleFrameFunc = battle_setup_frame;
    params = gWorld->params;
    gWorld->battle = params->battle;
    gWorld->party = params->party;
    gWorld->background = params->background;
    gWorld->opening = params->opening;
    gWorld->status.luigiLeads = params->luigiLeads;
    sprites_init(32 * TILE_SIZE_4BPP, 0, 0, 170);

    gObjLists.mode |= LIST_SHARES_TILES;
    gObjLists.mode |= LIST_SHARES_AFFINE;
}

/* One frame of the battle. It is over when its state function is NULL. */
void battle_frame(void)
{
    s32 i;
    u8 vcount;
    struct OamNode *node;

    vcount_store(&vcount);
    poll_keys();
    gSys.noPoll = 1;

    if (gSys.keys[0].pressed & gWorld->blockedKeys)
        play_sound(SE_KEY_BLOCKED, -1);
    if (!gWorld->hitFlags.blocksKeys && (gSys.keys[0].pressed & (START_BUTTON | SELECT_BUTTON)))
        play_sound(SE_KEY_BLOCKED, -1);

    gWorld->affine.affineNext = 31;

    if (gSys.palMask != 0 && gWorld->holdTimer != 0)
    {
        gWorld->holdTimer--;
        if (gWorld->holdTimer == 0)
            gSys.oamHold = 0;
        else if (gSys.oamHold)
            return;
    }

    if (gWorld->battleMap != NULL)
        battle_map_scroll(gWorld->battleMap);
    if (gWorld->tileWindow != NULL)
        tile_window_free_blocks(gWorld->tileWindow);

    battle_update_sprites();
    run_task_list(&gWorld->blockingTasks);
    model_tasks_step();
    sprites_draw();
    run_task_list(&gWorld->modelTasks);
    run_task_list(&gWorld->drawTasks);
    draw_nodes_step();

    if (gModelCtx->oamUsed != 0)
        gSortOamNodes(gModelCtx->oamNodes, gModelCtx->oamCur);

    command_ring_draw_labels();
    status_marks_update();

    if (gModelCtx->oamUsed != 0)
    {
        /* all but the last node, which only ends the list */
        node = gModelCtx->oamCur->prev;
        node->next = NULL;
        gSys.oamCur = gWriteOamNodes(gObjLists.oamNodes, gSys.oamCur);
        node->next = gModelCtx->oamCur;
    }

    gSys.oamCur = shadows_draw(gSys.oamCur);
    sprites_step_anims();
    hammer_sprites_set_colour();

    if (gWorld->paused == 0)
    {
        struct ActorPart **parts;
        u32 confirm;

        /* the buttons of the bro whose turn it is */
        confirm = gSys.keys[1].pressed & A_BUTTON;
        gWorld->status.confirm = confirm;
        gWorld->status.cancel = (gSys.keys[1].pressed >> 1) & 1; /* B */

        if (gWorld->active->id == PART_ID_LUIGI)
        {
            u32 marioConfirm = gWorld->status.confirm;

            gWorld->status.confirm = gWorld->status.cancel;
            gWorld->status.cancel = marioConfirm;
        }

        /* stretched anew every frame */
        parts = gWorld->slots;
        for (i = 0; i < 8; i++)
        {
            if (parts[i] != NULL && parts[i]->body.sprite != NULL)
                parts[i]->body.sprite->stretchY = FIXED(1);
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

/* Every frame until the background is there. */
void battle_setup_frame(void)
{
    u8 vcount;

    vcount_store(&vcount);
    gWorld->stateTask.fn(&gWorld->stateTask);
    run_task_list(&gWorld->lateTasks);
    battle_update_vram(vcount);

    if (gWorld->battleMap != NULL)
        gBattleFrameFunc = battle_frame;
}

void battle_task_update(struct Task *task)
{
    gBattleFrameFunc();
    if (gBattleFrameFunc == NULL && task != NULL)
        battle_task_destroy(task, 3);
}

/* Starts the music once the battle has faded in. -2 and -3 go on with the usual music when it plays
 * already. */
void battle_start_music(struct TaskNode *node)
{
    struct BattleParams *params;
    u8 kind;
    s32 music;

    if (!battle_fade_running())
    {
        params = gWorld->params;
        kind = params->music;

        music = params->music;
        if (music > 0)
        {
            music_play(1, music, -1);
        }
        else if (music == -1 || ((kind == (u8)-3 || kind == (u8)-2) && music_current_song(1) != SONG_BATTLE))
        {
            music_play(1, SONG_BATTLE, -1);
        }
        else
        {
            params = gWorld->params;
            if (params->music == 0)
                music_stop(1);
        }

        node->fn = NULL;
    }
}
