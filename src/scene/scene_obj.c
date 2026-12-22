/* Scene object setup, teardown and the state machine that builds the scene over several frames. */

#include "global.h"
#include "struct/ring_wipe.h"
#include "struct/script.h"
#include "struct/room.h"
#include "struct/field_obj.h"
#include "struct/save_file.h"
#include "struct/area_entry.h"
#include "field/obj_child_forward.h"
#include "field/pair_sub_actions.h"
#include "menu/menu_objects.h"
#include "scene/object_defs.h"
#include "scene/pair_frame.h"
#include "scene/scene_entries.h"
#include "scene/scene_modes.h"
#include "scene/scene_obj.h"
#include "scene/scene_obj_state.h"
#include "scene/scene_obj_update.h"
#include "system/link_window.h"
#include "text/text_window.h"
#include "effect/effect_state.h"
#include "field/obj_flags.h"
#include "field/obj_move.h"
#include "hero/hero_follow.h"
#include "scene/scene_sprites.h"
#include "scene/sprite_nodes.h"
#include "struct/sys.h"
#include "system/mt19937.h"
#include "system/ram_routines.h"
#include "agb/libagbsyscall.h"
#include "struct/obj_list_head.h"
#include "globals.h"
#include "struct/stack_arg.h"
#include "field/map_loader.h"
#include "system/agb_main.h"
#include "struct/bro_button.h"
#include "struct/field_map.h"
#include "struct/palette_fader.h"
#include "struct/water_shot.h"
#include "struct/bro_sprite.h"

extern const u8 gSceneObjClass[];
extern const u8 gTagTask[];
extern const u8 gTagEffect[];
extern const u8 gHeapTagObjBuf1c[];
extern const u8 gHeapTagObjBuf20[];
extern const u8 gHeapTagObjBuf23c[];
extern const u8 gHeapTagObjBuf24[];
extern void *gSpawnedSceneObj;
extern void *gSpawnedEffect;

/* Frees the object list's buffer (oamNodes), frees the RAM-copied sprite routines (release_timers_0908), and
 * clears the model context. */
void run_pending_obj_callbacks(void)
{
    void *buf = gObjLists.oamNodes;

    if (buf != NULL)
    {
        heap_free_a(buf);
    }
    release_timers_0908();
    gModelCtx = NULL;
}

/* Sets up a scene object: task, task slot, effect state, RNG seed, buffers and the initial flags. */
struct Room *init_scene_obj(struct Room *obj, u8 kind, const u8 *tag, u32 room, ByteArg arg5, ByteArg arg6)
{
    u32 a5;
    u32 a6;
    u32 fromSave;
    struct FieldScript **slot;
    struct FieldScript *script;
    struct Sys *sys;
    u8 runs;

    a5 = arg5.value;
    a6 = arg6.value;
    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gSceneObjClass;
    fromSave = 0;
    if (room == -1)
        fromSave = 1;
    obj->fromSave = fromSave;

    slot = &obj->sideScript;
    script = heap_alloc2(sizeof(struct FieldScript), 0, gTagTask, 0);
    script = side_script_init(script, 1, 7, gTagTask);
    *slot = script;
    script->base->task.parent = &obj->task;
    set_flag_2_2(&script->base->task);

    slot = &obj->script;
    script = heap_alloc2(sizeof(struct FieldScript), 0, gTagEffect, 0);
    script = field_script_init(script, 1, 6, gTagEffect);
    *slot = script;
    script->base->task.parent = &obj->task;
    set_flag_2_2(&script->base->task);

    sys = &gSys;
    mt19937_seed(sys->mt, sys->frameCount1C);
    gSpawnedSceneObj = obj;
    gSpawnedEffect = *slot;
    REG_BUF_DISPCNT = 0;
    obj->keys = &gSys.keys[1];

    obj->gfx = heap_alloc2(sizeof(struct RoomGfx), 1, gHeapTagObjBuf1c, 1);
    obj->backup = heap_alloc2(sizeof(struct RoomBackup), 1, gHeapTagObjBuf20, 1);
    STORE_NEW(obj->queue, heap_alloc(0x1000, 1, gHeapTagObjBuf23c, 1));
    obj->palettes = heap_alloc(0x400, 1, gHeapTagObjBuf24, 1);

    obj->unkF8_2 = 0;
    obj->callbacksPending = 0;
    obj->runsEnterScript = a5;
    obj->maySwitch = 1;
    obj->cameraAxes = 0;
    obj->cameraCentered = 0;
    obj->dirtyMask = 0;
    obj->exit = NULL;
    obj->newRoom = 0;
    obj->entering = 0;
    obj->backWaits = 0;
    obj->enterScript = 0;
    obj->contactKeys = 0;
    obj->savedKeyMask = 0;
    obj->savedDpadTurns = 0;
    obj->savedSwapUpDown = 0;
    obj->savedSwapRightLeft = 0;
    obj->unk122 = 0;
    obj->room = room;
    obj->fadeColour = 0;
    obj->unkFC_7 = -1;
    obj->restoresColour9 = 0;
    obj->resetsAction = 0;
    obj->inTransition = 0;
    obj->restoresBg0 = 0;
    obj->startsBattle = 0;
    obj->enterMusic = -1;
    obj->cameSurfing = 0;
    obj->slot = -1;
    obj->menuId = 0x3E;
    obj->opensMap = 0;
    obj->opensShop = 0;
    obj->gameOver = 0;
    obj->startsEnding = 0;
    obj->messageDue = 0;
    obj->messageDelay = 0;
    obj->restoresVolume = 0;
    obj->shakeX = 0;
    obj->shakeY = 0;
    obj->noContacts = 0;
    runs = a5;

    obj->suspended = runs ^ 1;
    obj->scrollX = 0;
    obj->scrollY = 0;
    obj->camX = 0;
    obj->camY = 0;
    obj->prevScrollX = 0;
    obj->prevScrollY = 0;
    obj->followLeft = 0x68;
    obj->followRight = 0x88;
    obj->followTop = 0x50;
    obj->followBottom = 0x6A;
    obj->jumpFollowTop = 0x26;
    obj->jumpFollowBottom = 0x6A;
    obj->leader = 0;
    obj->joinsOnTouch = 1;
    obj->changingPlaces = 0;
    obj->together = 0;
    obj->catchUp = 0;
    obj->switching = 0;
    obj->joinsOnLeave = 0;
    obj->firstLoad = 1;
    obj->changingPlaces = 0;
    obj->drawnInFront = 1;
    obj->fastMoves = 0;
    obj->atDistanceLimit = 0;
    obj->flying = 0;
    obj->prevFlying = 0;
    obj->pendingZone = 0;
    obj->leftBro = 0x1F;
    obj->followDistance = 0x1000;
    obj->iconsForce = 0;
    obj->iconsX = 0;
    obj->iconsY = 0;
    obj->resumesPairMove = 0;
    obj->unk20B_5 = 0;
    obj->dashesIn = 0;
    obj->inAction = 0;
    obj->shrinksOtherButton = 1;
    obj->iconSwap = 0;
    obj->backApproaches = 0;
    obj->noCombos = 0;
    obj->tornDown = 0;
    obj->unkFA_4 = 1;
    obj->pushFrames = 0;
    obj->pairMove = PAIR_MOVE_NONE;
    obj->battleScrolling = 0;
    obj->scrollsBack = 0;
    obj->unkF8_3 = a6;
    obj->timer1FA = 0xFF00;
    obj->map = NULL;
    obj->gradient = NULL;
    obj->oamTask = NULL;
    obj->entryTask = NULL;
    obj->fader = NULL;
    obj->seqTimer = 0xFFFF;
    obj->seqIndex = 0;
    obj->battle.menu = -2;
    obj->wipe = NULL;
    init_obj_slots(obj);

    sys = &gSys;
    sys->maySleep = 1;
    gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)] = 0;
    gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_CAMERA_TARGET)] = 0;
    return obj;
}

/* Destructor of the scene object init_scene_obj builds: frees its menu, tasks, map view, parts,
   children and buffers, its effect state and task slot, turns IRQ callback 2 off, clears the
   gSys flag init_scene_obj set and removes the object's own task. */
void obj_teardown_subs(struct Room *obj, u32 flags)
{
    struct Task *entryTask;

    obj->task.vtable = gSceneObjClass;
    if (obj->fader != NULL)
    {
        menu_obj_free(obj->fader, 3);
    }
    if (obj->oamTask != NULL)
    {
        task_remove(obj->oamTask, 3);
    }
    entryTask = obj->entryTask;
    if (entryTask != NULL)
    {
        entryTask->vtable = gRoomTriggerTaskClass;
        task_remove(entryTask, 3);
    }
    if (obj->ringWipe != NULL)
    {
        ring_wipe_destroy(obj->ringWipe, 3);
    }
    if (obj->gradient != NULL)
    {
        map_gradient_destroy(obj->gradient, 3);
    }
    if (obj->map != NULL)
    {
        field_map_destroy(obj->map, 3);
    }
    destroy_obj_children(obj);
    heap_free_b(obj->gfx);
    heap_free_b(obj->backup);
    heap_free_b(obj->queue);
    heap_free_b(obj->palettes);
    if (obj->script != NULL)
    {
        field_script_destroy(obj->script, 3);
    }
    if (obj->sideScript != NULL)
    {
        side_script_destroy(obj->sideScript, 3);
    }
    field_script_free_text(obj->script);
    run_pending_obj_callbacks();
    set_irq_callback(2, NULL);
    gSys.maySleep = 0;
    task_remove(&obj->task, flags);
}

extern const u8 gHeapTagMenuObj[];
extern const u8 gHeapTagMapObj[];
extern const u8 gHeapTagSceneView[];
extern const u8 gHeapTagSceneGfx[];
extern const u8 gHeapTagPartA[];
extern const u8 gHeapTagPartB[];
extern const u8 gOtherBg083a07c0[];
extern const u8 gSceneObjState13Tilemap[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern const u8 gScript08220949[];

/* Distance in the ground plane between two units (square root from gMathRoutines) */
static inline s32 unit_distance(struct FieldObj *a, struct FieldObj *b)
{
    s32 dx = a->posX - b->posX;
    s32 dy = a->posY - b->posY;

    return SQRT(dx * dx + dy * dy);
}

/* A bro who walks with the other one is not touched */
#define SET_TOUCHABLE_IF_APART(room, bro)                            \
    {                                                                \
        struct FieldObj *bro_ = (bro);                               \
        u32 apart = (((u32)ROOM_BYTE(room, 0x208) << 27) >> 31) ^ 1; \
                                                                     \
        bro_->touchable = apart;                                     \
        apart &= 1;                                                  \
        bro_->stoppedByBros = apart;                                 \
    }

/* One step of the scene object's state machine: states 0-13 build the scene over several frames and
 * state 15 updates the running scene (state 14 first sets up the entry move). */
void scene_obj_state_dispatch(struct Room *obj)
{
    s32 i;
    struct BroButtonState animA;
    struct BroButtonState animB;
    u32 areaFlags;
    u32 bit;
    s32 j;

    if (obj->ringWipe != NULL && obj->ringWipe->active)
        ring_wipe_step(obj->ringWipe);

    if (obj->startsBattle && obj->task.state == 2)
    {
        if ((s16)obj->battle.nextBattle >= 0)
        {
            start_battle_block(obj);
        }
        else if (obj->battle.menu >= -1)
        {
            set_obj_12c_field(obj, obj->battle.menu);
            enter_scene_mode2(obj);
            obj->battle.menu = 0xFFFE;
            return;
        }
        else if (obj->battle.result == BATTLE_LOST && !obj->mayLose)
        {
            scene_transition_step(obj);
            return;
        }
    }

    switch (obj->task.state)
    {
    case 0:
        BG_PALETTE(0)[0] = obj->fadeColour;
        *(u16 *)0x05000000 = *(volatile u16 *)((u8 *)obj + 0x128);
        REG_BUF_DISPCNT = 0;
        gSys.palMask = 0;
        obj->underwater = 0;
        obj->shakeX = 0;
        obj->shakeY = 0;
        obj->scrollX = 0;
        obj->scrollY = 0;
        obj->camX = 0;
        obj->camY = 0;
        obj->playerSteers = 1;
        obj->cameraFollows = 1;
        obj->cameraTarget = obj->leader;
        obj->zones[0] = NULL;
        obj->zones[1] = NULL;
        obj->atDistanceLimit = 0;
        obj->forceQueue = 0;
        if (obj->fromSave)
        {
            struct SaveRoom *saved = &gSaveImageBuf->slots[gSaveSlotCtl.bits.slot].data.room;
            struct SaveBro *bro;

            obj->cameraFollows = saved->cameraFollows;
            obj->maySwitch = saved->maySwitch;
            obj->playerSteers = saved->playerSteers;
            obj->leader = saved->leader;
            obj->joinsOnTouch = saved->unk208_3;
            obj->together = saved->together;
            obj->waterShots = saved->waterShots;
            obj->pairMove = saved->pairMove;
            obj->cameraTarget = saved->cameraTarget;
            obj->switching = saved->switching;
            obj->joinsOnLeave = saved->unk208_7;
            set_link_slot_mask(saved->keyMask);
            gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)] = obj->leader;
            gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_CAMERA_TARGET)] = obj->cameraTarget;
            bro = &saved->bros[obj->leader];
            obj->room = bro->room;
        }
        gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_CAMERA_TARGET)] =
            gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)];
        obj->area = &gAreaEntryTable[obj->room];
        areaFlags = obj->area->flags;
        bit = (areaFlags >> 4) & 1;

        obj->underwater = bit;
        obj->recordSet = obj->area->recordSet;
        obj->zoneTable = table_083d8e28(obj->area->zones);
        obj->blockTable = table_085213d0(obj->area->blocks);
        obj->exits = room_get_exits(obj->room);
        field_script_reset(obj->script);
        MEM_FILL(0, obj->entries, 0x80);
        build_scene_children(obj, obj->recordSet);
        if (obj->fromSave)
        {
            struct SaveRoom *saved = &gSaveImageBuf->slots[gSaveSlotCtl.bits.slot].data.room;
            struct SaveBro *bro = &saved->bros[obj->leader];
            struct SaveBro *partner;

            obj->front = obj->entries[obj->leader];
            obj->back = obj->entries[obj->leader ^ 1];
            obj->front->defaultRecord = bro->dir;
            obj->front->posX = bro->x << 8;
            obj->front->posY = bro->y << 8;
            obj->front->posZ = bro->z << 8;
            obj->front->zOffset = bro->zOffset << 8;
            obj->front->solidToBros = 0;
            SET_TOUCHABLE_IF_APART(obj, obj->front);
            partner = &saved->bros[obj->leader ^ 1];
            if (partner->room == obj->room)
            {
                obj->back->defaultRecord = partner->dir;
                obj->back->posX = partner->x << 8;
                obj->back->posY = partner->y << 8;
                obj->back->posZ = partner->z << 8;
                obj->back->zOffset = partner->zOffset << 8;
                obj->back->solidToBros = 0;
                SET_TOUCHABLE_IF_APART(obj, obj->back);
                obj->leftBro = 0x1F;
            }
            else
            {
                struct FieldObj *other;

                obj->leftBro = obj->leader ^ 1;
                obj->leftBroRoom = partner->room;
                obj->leftBroDir = partner->dir;
                obj->leftBroX = partner->x << 8;
                obj->leftBroY = partner->y << 8;
                obj->leftBroZ = partner->z << 8;
                obj->leftBroZOffset = partner->zOffset << 8;
                other = obj->back;
                other->visible = 0;
                other->active = 0;
            }
            if (obj->pairMove != PAIR_MOVE_NONE)
            {
                switch (obj->pairMove)
                {
                case PAIR_MOVE_WATER:
                    obj->buttons[0].savedPos[0] = 0;
                    break;
                case PAIR_MOVE_MINI:
                    break;
                case PAIR_MOVE_UNDERGROUND:
                    obj->buttons[1].savedPos[0] = 0;
                    break;
                case PAIR_MOVE_BARREL:
                    obj->buttons[0].savedPos[0] = 0;
                    break;
                }
            }
            if (!obj->together)
                obj->buttons[obj->leader ^ 1].savedPosB[0] = 0;
        }
        obj->walkSpeed = obj->underwater ? 0x100 : 0x200;
        obj->animSpeed = 0x10 >> obj->underwater;
        build_object_table(obj);
        obj->task.state = 1;
        break;
    case 1:
        REG_BUF_DISPCNT = 0;
        gSys.palMask = 0;
        text_window_open();
        obj->task.state = 2;
        break;
    case 2:
        REG_BUF_DISPCNT = 0;
        gSys.palMask = 0;
        if (obj->map != NULL)
            set_flag_2_2(&obj->map->task);
        STORE_NEW(obj->fader, menu_obj_init(heap_alloc2(sizeof(struct PaletteFader), 0, gHeapTagMenuObj, 0),
                                            8, gHeapTagMenuObj, 8));
        set_flag_2_2(&obj->fader->task);
        obj->task.state = 3;
        break;
    case 3:
        REG_BUF_DISPCNT = 0;
        gSys.palMask = 0;
        obj->linksReported = 0;
        obj->dirtyMask = 0;
        gSys.keyMask = obj->savedKeyMask;
        gSys.dpadTurns = obj->savedDpadTurns;
        gSys.swapUpDown = obj->savedSwapUpDown;
        gSys.swapRightLeft = obj->savedSwapRightLeft;
        obj->savedKeyMask = 0;
        obj->savedDpadTurns = 0;
        obj->savedSwapUpDown = 0;
        obj->savedSwapRightLeft = 0;
        if (gUnpackTailRoutine == NULL)
            gUnpackTailRoutine = decompress_routine_tail;
        if (obj->map != NULL)
        {
            field_map_reload_vram(obj->map);
            set_flags_2_3(&obj->map->task);
        }
        else
        {
            obj->map = field_map_init(heap_alloc2(sizeof(struct FieldMap), 0, gHeapTagMapObj, 0), 8,
                                      gHeapTagMapObj, obj->room, 0, 0, obj->fader);
        }
        init_obj_09a8(0x15C0, 0, 1, 0xBE);
        obj->callbacksPending = 1;
        obj->task.state = 4;
        break;
    case 4:
        if (obj->map->phase != 0)
            break;
        STORE_NEW(obj->ringWipe,
                  ring_wipe_init(heap_alloc2(sizeof(struct RingWipe), 0, gHeapTagSceneView, 0)));
        field_map_get_layer_size(obj->map, 2, &obj->mapWidth, &obj->mapHeight);
        obj->task.state = 5;
        break;
    case 5:
        load_table_13b4(obj);
        obj->task.state = 6;
        break;
    case 6:
        if (gUnpackQueueCount != 0)
            break;
        load_table_14b8(obj);
        queue_tile_dmas(obj);
        obj->task.state = 7;
        break;
    case 7:
        load_id_table_13b4(obj, obj->recordSet);
        obj->task.state = 8;
        break;
    case 8:
        if (gUnpackQueueCount != 0)
            break;
        resolve_ids_14b8(obj);
        obj->task.state = 9;
        break;
    case 9:
        obj_load_resources(obj, obj->recordSet);
        obj->task.state = 10;
        break;
    case 10:
        sprites_obj_setup_sprites(obj, obj->recordSet);
        obj_list_pass_0a8c();
        obj->task.state = 11;
        break;
    case 11:
        field_script_init_text(obj->script, 0xA800, 0xB000);
        field_script_init_sprites(obj->script, 0x7000, 0xF);
        obj->task.state = 12;
        break;
    case 12:
        if (gUnpackQueueCount != 0)
            break;
        obj->task.state = 13;
        break;
    case 13:
        if (obj->room == 0x1C1)
        {
            void *buf = heap_alloc(read_varlen_plus1(gOtherBg083a07c0), 1, gHeapTagSceneGfx, 0);

            gRamDecompressRoutine(gOtherBg083a07c0, buf);
            CpuFastCopy(buf, (void *)0x0600C000, read_varlen_plus1(gOtherBg083a07c0));
            if (buf != NULL)
                heap_free_a(buf);
            dma_copy_or_queue(gSceneObjState13Tilemap, (void *)0x0600F000, 0x500, 0x20, 0);
            REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(3) | BGCNT_SCREENBASE(30);
            obj->cameraCentered = 1;
        }
        else
        {
            obj->cameraCentered = 0;
        }
        if (obj->startsBattle)
        {
            struct FieldObj *e;

            if (obj->entries[obj->battleEntry]->type == FIELD_OBJ_ENEMY)
            {
                e = obj->entries[obj->battleEntry];
                if (e->u.enemy.hidesBodyForBattle)
                {
                    e->u.enemy.body->active = 0;
                    e->u.enemy.body->visible = 0;
                }
            }
            e = obj->entries[obj->battleEntry];
            switch (obj->battle.result)
            {
            case BATTLE_WON:
                if (!obj->staysAfterWin)
                {
                    enemy_start_defeat(e);
                    obj->suspended = 1;
                }
                break;
            case BATTLE_FLED:
                if (!obj->staysAfterFlight && obj->battleEntry != 0)
                {
                    enemy_start_recovery(e);
                    obj->suspended = 1;
                }
                break;
            case BATTLE_LOST:
                if (!obj->mayLose)
                    obj->suspended = 1;
                break;
            }
        }
        for (i = 0; i < obj->entryCount; i++)
        {
            struct FieldObj *e = obj->entries[i];

            if (e->visible)
                OBJ_CALL(e, showSprite);
        }
        {
            struct Task **slot = &obj->oamTask;
            struct Task *task = heap_alloc2(sizeof(struct Task), 0, gHeapTagPartA, 0);

            task_insert(task, 8, gHeapTagPartA);
            task->vtable = gRoomSpriteTaskClass;
            *slot = task;
        }
        {
            struct Task **slot = &obj->entryTask;
            struct Task *task = heap_alloc2(sizeof(struct Task), 0, gHeapTagPartB, 0);

            task_insert(task, 5, gHeapTagPartB);
            task->vtable = gRoomTriggerTaskClass;
            *slot = task;
        }
        obj->front = obj->entries[obj->leader];
        obj->back = obj->entries[obj->leader ^ 1];
        obj->front->u.bro.partner = obj->back;
        obj->back->u.bro.partner = obj->front;
        if (obj->newRoom && (obj->front->u.bro.button->actionSet == ACTIONS_HIGH_JUMP ||
                             obj->front->u.bro.button->actionSet == ACTIONS_SPIN_JUMP ||
                             obj->front->u.bro.button->actionSet == ACTIONS_SQUASH_LUIGI ||
                             obj->front->u.bro.button->actionSet == ACTIONS_SQUASH_MARIO ||
                             obj->front->u.bro.button->actionSet == ACTIONS_BURN_LUIGI ||
                             obj->front->u.bro.button->actionSet == ACTIONS_ZAP_MARIO ||
                             obj->pairMove == PAIR_MOVE_DASH || obj->pairMove == PAIR_MOVE_SYNC))
        {
            obj->pairMove = PAIR_MOVE_NONE;
            bros_set_pair_move(obj, PAIR_MOVE_NONE, 0);
        }
        if (obj->fromSave)
        {
            if (obj->together)
                bros_line_up(obj, 0);
        }
        else if (obj->newRoom)
        {
            update_entity_render(obj);
        }
        else if (obj->firstLoad && obj->runsEnterScript)
        {
            obj->back->posX = obj->front->posX;
            obj->back->posY = obj->front->posY;
            obj->back->posZ = obj->front->posZ;
            bros_join(obj, 1);
        }
        if ((obj->newRoom || obj->fromSave) && obj->cameraFollows)
            camera_track_entity(obj, obj->cameraTarget, 1);
        else
            field_map_jump_to(obj->map, obj->scrollX, obj->scrollY);
        obj->iconsX = 0xAE;
        obj->iconsY = 0;
        if (obj->newRoom || obj->fromSave)
        {
            if (obj->newRoom)
            {
                animA = *obj->entries[0]->u.bro.button;
                animB = *obj->entries[1]->u.bro.button;
            }
            switch (obj->pairMove)
            {
            case PAIR_MOVE_NONE:
                break;
            case PAIR_MOVE_WATER:
            {
                u32 saved = obj->waterShots;

                bros_set_pair_move(obj, obj->pairMove, 0);
                obj->waterShots = saved;
                break;
            }
            case PAIR_MOVE_MINI:
            case PAIR_MOVE_UNDERGROUND:
            case PAIR_MOVE_BARREL:
                bros_set_pair_move(obj, obj->pairMove, 0);
                if (animA.actionSet == ACTIONS_BARREL_RIDE)
                {
                    bro_set_sprite(obj->front, BRO_SPRITE_BARREL);
                    obj->drawnInFront = 2;
                    obj->orderSwitched = 0;
                    obj->back->posX = obj->front->posX;
                    obj->back->posY = obj->front->posY;
                    obj->back->posZ = obj->front->posZ;
                    obj->back->zOffset = obj->front->zOffset + 0x1700;
                    obj->back->action = obj->front->action = BRO_BARREL_RIDE;
                    obj->back->u.bro.busy = obj->front->u.bro.busy = 1;
                    obj->back->u.bro.joined = obj->front->u.bro.joined = 1;
                    obj->back->hasShadow = 0;
                }
                break;
            case PAIR_MOVE_SURF:
                obj->back->u.bro.button->actionSet = obj->front->u.bro.button->actionSet = ACTIONS_SURF;
                obj->back->action = obj->front->action = BRO_SURF;
                obj->back->u.bro.joined = obj->front->u.bro.joined = 1;
                obj->back->airborne = obj->front->airborne = 1;
                obj->back->blockedByOpenTop = obj->front->blockedByOpenTop = 0;
                obj->back->state = obj->front->state = 1;
                obj->turnSpeed = 0;
                obj->back->heading = obj->front->heading;
                obj->back->dir = obj->front->dir;
                bro_set_sprite(obj->back, BRO_SPRITE_MARIO_SURF);
                bro_set_sprite(obj->front, BRO_SPRITE_LUIGI_BOARD);
                obj->front->posZ = obj->front->zOffset = obj->back->posZ = obj->back->zOffset = 0;
                obj->drawnInFront = 2;
                break;
            }
            if (obj->newRoom)
            {
                *obj->entries[0]->u.bro.button = animA;
                *obj->entries[1]->u.bro.button = animB;
            }
        }
        else if (obj->resetsAction)
        {
            obj->pairMove = PAIR_MOVE_NONE;
            obj_reset_jump(obj->front);
            if (obj->front->zOffset > 0)
                obj->front->zOffset = 0;
            if (obj->together)
            {
                obj_reset_jump(obj->back);
                if (obj->back->zOffset > 0)
                    obj->back->zOffset = 0;
            }
            bros_set_pair_move(obj, PAIR_MOVE_NONE, 0);
            OBJ_CALL(obj->front, syncFacing, 1);
            if (obj->together)
            {
                obj->back->posZ = obj->front->posZ;
                obj->back->zOffset = obj->front->zOffset;
                if (obj_start_straight_move(obj->back, MOVE_BY_SPEED, 0, obj->front->posX / 256,
                                            obj->front->posY / 256, obj->front->posZ / 256, obj->walkSpeed))
                {
                    while (unit_distance(obj->back, obj->front) > 0x1000 || bro_is_stuck(obj, obj->back))
                    {
                        obj_step_move(obj->back, obj->entries);
                        if (!obj_move_running(obj->back))
                            break;
                    }
                    obj_end_move(obj->back);
                }
                obj->back->prev.posX = obj->back->posX;
                obj->back->prev.posY = obj->back->posY;
                obj->back->prev.posZ = obj->back->posZ;
                obj->back->prev.zOffset = obj->back->zOffset;
                OBJ_CALL(obj->back, syncFacing, 1);
            }
            obj->resetsAction = 0;
        }
        reset_0d80_table();
        set_flags_2_3(&obj->map->task);
        set_flags_2_3(&obj->fader->task);
        if (!obj->tornDown)
        {
            struct FieldScript *task = obj->script;
            u32 script;

            if (obj->runsEnterScript)
            {
                script = obj->enterScript;
                if (script == 0)
                    script = (obj->zoneTable->enterScript[3] << 24) | (obj->zoneTable->enterScript[2] << 16) |
                             (obj->zoneTable->enterScript[1] << 8) | obj->zoneTable->enterScript[0];
            }
            else
            {
                script = (u32)(gScript08220949 + 0x5D);
            }
            field_script_start_room(task, script);
        }
        else
        {
            obj->tornDown = 0;
        }
        for (i = 0; i < obj->entryCount; i++)
        {
            struct FieldObj *e = obj->entries[i];

            e->map = obj->map;
            if (e->type == FIELD_OBJ_ENEMY && e->u.enemy.body != NULL)
                e->u.enemy.body->map = obj->map;
            if (obj->newRoom || obj->fromSave || obj->firstLoad)
            {
                OBJ_CALL(obj->entries[i], settleOnTiles, 1);
            }
        }
        for (j = 0; j < 8; j++)
            obj->shots[j]->map = obj->map;
        if (obj->pairMove == PAIR_MOVE_SURF)
            obj->front->cellX = obj->front->cellY = obj->back->cellX = obj->back->cellY = -1;
        if (obj->startsBattle)
        {
            music_resume(0, -1, 0x10);
        }
        else if (obj->newRoom || obj->fromSave || obj->firstLoad)
        {
            switch (obj->enterMusic)
            {
            case 0:
                music_stop(0);
                break;
            case -3:
                if ((u8)music_is_playing(0) && obj->area->unk14 == music_current_song(0))
                    break;
            case -1:
                music_play(0, obj->area->unk14, 0);
                break;
            default:
                music_play(0, obj->enterMusic, -1);
                break;
            case -2:
                break;
            }
            if (obj->enterMusic != 0)
                music_set_volume(0, 0xFF, 0x10);
        }
        obj->firstLoad = 0;
        obj->runsEnterScript = 0;
        obj->fadedOut = 0;
        obj->buttons[0].key = !ROOM_LUIGI_LEADS(obj) ? 1 : 2;
        obj->buttons[0].switchKey = !ROOM_LUIGI_LEADS(obj) ? 0x100 : 0x200;
        bro_load_button_icon(obj, obj->front);
        if (obj->front->u.bro.button->prevBlocked)
            dma_copy_or_queue(obj->gfx->tiles[4]->dst + 0x1100,
                              (void *)(obj->front->index * 0x400 + 0x06010FC0), 0x80, 0x20, 0);
        obj->buttons[1].key = !ROOM_LUIGI_LEADS(obj) ? 2 : 1;
        obj->buttons[1].switchKey = !ROOM_LUIGI_LEADS(obj) ? 0x200 : 0x100;
        bro_load_button_icon(obj, obj->back);
        if (obj->back->u.bro.button->prevBlocked)
            dma_copy_or_queue(obj->gfx->tiles[4]->dst + 0x1100,
                              (void *)(obj->back->index * 0x400 + 0x06010FC0), 0x80, 0x20, 0);
        obj->task.state = 15;
        if (obj->phase != ROOM_BROS_JOIN)
            obj->phase = ROOM_IDLE;
        if (obj->startsBattle && obj->together)
            bros_line_up(obj, 0);
        room_set_hammer_color(obj);
        if (obj->suspended)
        {
            if (obj->menuId != -2)
                music_set_volume(0, 0xFF, 8);
            obj->task.state = 14;
        }
        else
        {
            set_flags_2_3(&obj->script->base->task);
            set_flags_2_3(&obj->sideScript->base->task);
            obj->task.state = 15;
        }
        obj->startsBattle = 0;
        obj->opensSaveMenu = 0;
        obj->opensMap = 0;
        obj->opensShop = 0;
        obj->gameOver = 0;
        obj->menuId = 0x3E;
        release_obj_resource_if_idle(obj);
        serial_link_enable();
        gUnpackTailRoutine = NULL;
        gFlowState = 0;
        break;
    case 14:
        set_object_mode(obj, 1, 8, 0, 0xFFFF, 0xFFFF);
        set_flags_2_3(&obj->script->base->task);
        set_flags_2_3(&obj->sideScript->base->task);
        if (obj->scrollsBack)
        {
            s32 top;

            if (obj->front->linkIndex != -1)
                top =
                    obj->entries[obj->front->linkIndex]->posZ + obj->entries[obj->front->linkIndex]->zOffset;
            else
                top = obj->front->posZ;
            sprites_obj_set_move_target(obj, 1, 0, obj->front->posX / 256 - 0x78,
                                        (obj->front->posY - top) / 256 - (obj->front->jumpFrame != -1
                                                                              ? obj->followBottom
                                                                              : obj->jumpFollowBottom),
                                        0xC00);
            obj->battleScrolling = 1;
        }
        obj->task.state = 15;
    case 15:
        scene_obj_update(obj);
        break;
    }
}
