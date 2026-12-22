/* Scene object setup, teardown and the state machine that builds the scene over several frames. */

#include "global.h"
#include "struct/script.h"
#include "struct/room.h"
#include "struct/room_zone.h"
#include "struct/field_obj.h"
#include "struct/save_ctl.h"
#include "struct/save_file.h"
#include "struct/area_entry.h"
#include "struct/scene_bits20_a.h"
#include "structs.h"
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
#include "stack_arg.h"
#include "field/map_loader.h"
#include "system/agb_main.h"
#include "struct/bro_slot.h"
#include "struct/field_map.h"
#include "struct/water_shot.h"

extern const u8 gSceneObjClass[];
extern const u8 gTagTask[];
extern const u8 gTagEffect[];
extern const u8 gHeapTagObjBuf1c[];
extern const u8 gHeapTagObjBuf20[];
extern const u8 gHeapTagObjBuf23c[];
extern const u8 gHeapTagObjBuf24[];
extern void *gSpawnedSceneObj;
extern void *gSpawnedEffect;

/* Frees the object list's buffer (buf3C), frees the RAM-copied sprite routines (release_timers_0908), and
 * clears the model context. */
void run_pending_obj_callbacks(void)
{
    void *buf = gObjLists.buf3C;

    if (buf != NULL)
    {
        heap_free_a(buf);
    }
    release_timers_0908();
    gModelCtx = NULL;
}

/* Sets up a scene object: task, task slot, effect state, RNG seed, buffers and the initial flags. */
struct Room *init_scene_obj(struct Room *obj, u8 kind, const u8 *tag, u32 speed, ByteArg arg5, ByteArg arg6)
{
    u32 a5;
    u32 a6;
    struct Room *o;
    u32 noSpeed;
    void **slot;
    void **buf;
    void *task;
    void *effect;
    struct Sys *sys;
    u8 *byte;
    u16 *half;
    u32 val;

    o = obj;
    a5 = arg5.value;
    a6 = arg6.value;
    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gSceneObjClass;
    noSpeed = 0;
    /* speed -1 means "no speed"; the -1 sits in task until the allocations below reuse it */
    task = (void *)0xFFFFFFFF;
    if (speed == (u32)task)
        noSpeed = 1;
    o->fromSave = noSpeed;

    slot = &obj->taskSlot;
    task = heap_alloc2(0x24, 0, gTagTask, 0);
    task = task_slot_attach(task, 1, 7, (u8 *)gTagTask);
    *slot = task;
    *(struct Room **)(*(u8 **)task + 0x14) = obj;
    set_flag_2_2(*(void **)task);

    slot = (void **)&obj->effect31C;
    effect = heap_alloc2(0x24, 0, gTagEffect, 0);
    effect = init_effect_state(effect, 1, 6, (u8 *)gTagEffect);
    *slot = effect;
    *(struct Room **)(*(u8 **)effect + 0x14) = obj;
    set_flag_2_2(*(void **)effect);

    sys = &gSys;
    mt19937_seed(sys->mt, sys->frameCount1C);
    gSpawnedSceneObj = obj;
    gSpawnedEffect = *slot;
    REG_BUF_DISPCNT = 0;
    *(u8 **)(((u8 *)o) + 0xD0) = (u8 *)&gSys.keys[1];

    obj->table = heap_alloc2(0x2C0, 1, gHeapTagObjBuf1c, 1);
    obj->attr20 = heap_alloc2(0x574, 1, gHeapTagObjBuf20, 1);
    buf = (void **)&obj->queue;
    *buf = heap_alloc(0x1000, 1, gHeapTagObjBuf23c, 1);
    obj->blocks = heap_alloc(0x400, 1, gHeapTagObjBuf24, 1);

    o->unkF8_2 = 0;
    o->callbacksPending = 0;
    o->runsEnterScript = a5;
    o->maySwitch = 1;
    o->cameraAxes = 0;
    o->cameraCentered = 0;
    o->dirtyMask = 0;
    o->exit = NULL;
    o->newRoom = 0;
    o->entering = 0;
    o->subBHeldBack = 0;
    o->enterScript = 0;
    o->contactKeys = 0;
    o->savedKeyMask = 0;
    o->savedDpadTurns = 0;
    o->savedSwapUpDown = 0;
    o->savedSwapRightLeft = 0;
    o->unk122 = 0;
    o->room = speed;
    o->fadeColour = 0;
    o->unkFC_7 = 0xF;
    o->restoresColour9 = 0;
    o->resetsAction = 0;
    o->inTransition = 0;
    o->restoresBg0 = 0;
    o->startsBattle = 0;
    *(((u8 *)o) + 0x2B9) = 0xFF;
    o->unk2B8_6 = 0;
    byte = ((u8 *)o) + 0x12B;
    val = -1;
    *byte = val;
    o->menuId = 0x3E;
    o->unk12C_1 = 0;
    o->unk12D_0 = 0;
    o->gameOver = 0;
    o->unk12D_5 = 0;
    o->messageDue = 0;
    *(((u8 *)o) + 0x10A) = 0;
    o->restoresVolume = 0;
    o->shakeX = 0;
    o->shakeY = 0;
    o->noContacts = 0;
    {
        u32 lo = (u8)a5;

        o->suspended = lo ^ 1;
    }
    o->scrollX = 0;
    o->scrollY = 0;
    o->camX = 0;
    o->camY = 0;
    *(u16 *)(((u8 *)o) + 0x282) = 0;
    *(u16 *)(((u8 *)o) + 0x284) = 0;
    *(((u8 *)o) + 0x28A) = 0x68;
    *(((u8 *)o) + 0x28B) = 0x88;
    *(((u8 *)o) + 0x28C) = 0x50;
    *(((u8 *)o) + 0x28D) = 0x6A;
    *(((u8 *)o) + 0x28E) = 0x26;
    *(((u8 *)o) + 0x28F) = 0x6A;
    o->leader = 0;
    o->unk208_3 = 1;
    o->changingPlaces = 0;
    o->together = 0;
    o->catchUp = 0;
    o->switching = 0;
    o->unk208_7 = 0;
    o->firstLoad = 1;
    o->changingPlaces = 0;
    o->unk209_7 = 1;
    o->fastMoves = 0;
    o->unk20A_2 = 0;
    o->flying = 0;
    o->prevFlying = 0;
    o->pendingZone = 0;
    o->leftBro = 0x1F;
    o->speed240 = 0x1000;
    o->iconsForce = 0;
    o->iconsX = 0;
    o->iconsY = 0;
    o->resumesPairMove = 0;
    o->unk20B_5 = 0;
    o->unk20B_6 = 0;
    o->inAction = 0;
    o->unk20B_1 = 1;
    o->iconSwap = 0;
    o->subBApproaches = 0;
    o->noCombos = 0;
    o->tornDown = 0;
    o->unkFA_4 = 1;
    *(((u8 *)o) + 0x26C) = 0;
    o->pairMove = PAIR_MOVE_NONE;
    o->battleScrolling = 0;
    o->scrollsBack = 0;
    o->unkF8_3 = a6;
    half = &o->timer1FA;
    val = 0xFF00;
    *half = val;
    o->map = NULL;
    o->mapView = 0;
    o->task30C = 0;
    o->task310 = 0;
    o->menu314 = 0;
    {
        u16 *p = &o->seqTimer;
        u32 v = 0xFFFF;

        *p = v;
    }
    *(((u8 *)o) + 0x1F8) = 0;
    o->battle.menu = -2;
    o->sub318 = 0;
    init_obj_slots(obj);

    sys = &gSys;
    sys->maySleep = 1;
    gEffectState->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)] = 0;
    gEffectState->vars[SCRIPT_VAR(FIELD_VAR_CAMERA_TARGET)] = 0;
    return obj;
}

/* Destructor of the scene object init_scene_obj builds: frees its menu, tasks, map view, parts,
   children and buffers, its effect state and task slot, turns IRQ callback 2 off, clears the
   gSys flag init_scene_obj set and removes the object's own task. */
void obj_teardown_subs(struct Room *obj, u32 flags)
{
    struct Room *entryTask;
    struct Sys *sys;

    obj->task.vtable = gSceneObjClass;
    if (obj->menu314 != NULL)
    {
        menu_obj_free(obj->menu314, 3);
    }
    if (obj->task30C != NULL)
    {
        task_remove(obj->task30C, 3);
    }
    entryTask = (void *)obj->task310;
    if (entryTask != NULL)
    {
        entryTask->task.vtable = gEntryUpdateTaskClass;
        task_remove(&entryTask->task, 3);
    }
    if (obj->block1FC != NULL)
    {
        free_block_if_bit0(obj->block1FC, 3);
    }
    if (obj->mapView != NULL)
    {
        map_view_map_obj_destroy(obj->mapView, 3);
    }
    if (obj->map != NULL)
    {
        obj_release_parts(obj->map, 3);
    }
    destroy_obj_children(obj);
    heap_free_b(obj->table);
    heap_free_b(obj->attr20);
    heap_free_b(obj->queue);
    heap_free_b(obj->blocks);
    if (obj->effect31C != NULL)
    {
        teardown_effect_task(obj->effect31C, 3);
    }
    if (obj->taskSlot != NULL)
    {
        task_slot_release(obj->taskSlot, 3);
    }
    free_effect_state(obj->effect31C);
    run_pending_obj_callbacks();
    set_irq_callback(2, NULL);
    sys = &gSys;
    sys->maySleep = 0;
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

/* One step of the scene object's state machine: states 0-13 build the scene over several frames and
 * state 15 updates the running scene (state 14 first sets up the entry move). */
void scene_obj_state_dispatch(struct Room *obj)
{
    s32 i;
    struct BroSlot animA;
    struct BroSlot animB;
    u32 noMode; /* 0xFFFE (-2): no mode pending at 0x2B2 */

    if (obj->block1FC != NULL && ((u8 *)obj->block1FC)[0xA] != 0)
        map_view_transition_step(obj->block1FC);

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
            noMode = 0xFFFE;
            obj->battle.menu = noMode;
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
    {
        struct Sys *sys;

        *(u16 *)gBgPaletteShadow = obj->fadeColour;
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
        obj->unk20A_2 = 0;
        obj->forceQueue = 0;
        if (obj->fromSave)
        {
            struct SaveRoom *saved = &gSaveImageBuf->slots[gSaveSlotCtl.bits.slot].room;
            struct SaveBro *bro;

            obj->cameraFollows = saved->cameraFollows;
            obj->maySwitch = saved->maySwitch;
            obj->playerSteers = saved->playerSteers;
            obj->leader = saved->leader;
            obj->unk208_3 = saved->unk208_3;
            obj->together = saved->together;
            obj->waterShots = saved->waterShots;
            obj->pairMove = saved->pairMove;
            obj->cameraTarget = saved->cameraTarget;
            obj->switching = saved->switching;
            obj->unk208_7 = saved->unk208_7;
            set_link_slot_mask(saved->keyMask);
            gEffectState->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)] = obj->leader;
            gEffectState->vars[SCRIPT_VAR(FIELD_VAR_CAMERA_TARGET)] = obj->cameraTarget;
            bro = &saved->bros[obj->leader];
            obj->room = bro->room;
        }
        gEffectState->vars[SCRIPT_VAR(FIELD_VAR_CAMERA_TARGET)] =
            gEffectState->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)];
        obj->area = &gAreaEntryTable[obj->room];
        {
            u32 areaFlags = obj->area->flags;
            u32 bit = (areaFlags >> 4) & 1;

            obj->underwater = bit;
        }
        obj->recordSet = obj->area->recordSet;
        obj->zoneTable = (struct RoomZoneTable *)table_083d8e28(obj->area->zones);
        obj->blockTable = (void *)table_085213d0(obj->area->blocks);
        obj->exits = table_083b0dac(obj->room);
        reset_effect_state(obj->effect31C);
        MEM_FILL(0, obj->entries, 0x80);
        build_scene_children(obj, obj->recordSet);
        if (obj->fromSave)
        {
            struct SaveRoom *saved = &gSaveImageBuf->slots[gSaveSlotCtl.bits.slot].room;
            struct SaveBro *bro = &saved->bros[obj->leader];
            struct SaveBro *partner;

            obj->subA = obj->entries[obj->leader];
            obj->subB = obj->entries[obj->leader ^ 1];
            obj->subA->defaultRecord = bro->dir;
            obj->subA->posX = bro->x << 8;
            obj->subA->posY = bro->y << 8;
            obj->subA->posZ = bro->z << 8;
            obj->subA->zOffset = bro->zOffset << 8;
            obj->subA->solidToBros = 0;
            obj->subA->stoppedByBros = ((struct FieldObjFlagWord *)obj->subA)->touchable =
                ((struct SceneBitsW *)&ROOM_BYTE(obj, 0x208))->b4 ^ 1;
            partner = &saved->bros[obj->leader ^ 1];
            if (partner->room == obj->room)
            {
                obj->subB->defaultRecord = partner->dir;
                obj->subB->posX = partner->x << 8;
                obj->subB->posY = partner->y << 8;
                obj->subB->posZ = partner->z << 8;
                obj->subB->zOffset = partner->zOffset << 8;
                obj->subB->solidToBros = 0;
                obj->subB->stoppedByBros = ((struct FieldObjFlagWord *)obj->subB)->touchable =
                    ((struct SceneBitsW *)&ROOM_BYTE(obj, 0x208))->b4 ^ 1;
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
                other = obj->subB;
                other->visible = 0;
                other->active = 0;
            }
            if (obj->pairMove != PAIR_MOVE_NONE)
            {
                switch (obj->pairMove)
                {
                case PAIR_MOVE_WATER:
                    obj->slots[0].savedPos[0] = 0;
                    break;
                case PAIR_MOVE_MINI:
                    break;
                case PAIR_MOVE_UNDERGROUND:
                    obj->slots[1].savedPos[0] = 0;
                    break;
                case PAIR_MOVE_BARREL:
                    obj->slots[0].savedPos[0] = 0;
                    break;
                }
            }
            if (!obj->together)
                obj->slots[obj->leader ^ 1].savedPosB[0] = 0;
        }
        obj->move100 = obj->underwater ? 0x100 : 0x200;
        obj->animSpeed = 0x10 >> obj->underwater;
        build_object_table(obj);
        obj->task.state = 1;
        break;
    }
    case 1:
    {
        struct Sys *sys;

        REG_BUF_DISPCNT = 0;
        gSys.palMask = 0;
        text_window_open();
        obj->task.state = 2;
        break;
    }
    case 2:
    {
        struct Sys *sys;
        void **slot;

        REG_BUF_DISPCNT = 0;
        gSys.palMask = 0;
        if (obj->map != NULL)
            set_flag_2_2(&obj->map->task);
        slot = &obj->menu314;
        *slot = menu_obj_init(heap_alloc2(0x5C, 0, gHeapTagMenuObj, 0), 8, gHeapTagMenuObj, 8);
        set_flag_2_2(obj->menu314);
        obj->task.state = 3;
        break;
    }
    case 3:
    {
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
            init_obj_bg_layers(obj->map);
            set_flags_2_3(&obj->map->task);
        }
        else
        {
            obj->map = map_obj_start(heap_alloc2(0x59C, 0, gHeapTagMapObj, 0), 8, (u8 *)gHeapTagMapObj,
                                     obj->room, 0, 0, obj->menu314);
        }
        init_obj_09a8(0x15C0, 0, 1, 0xBE);
        obj->callbacksPending = 1;
        obj->task.state = 4;
        break;
    }
    case 4:
    {
        void **slot;

        if (obj->map->phase != 0)
            break;
        slot = &obj->block1FC;
        *slot = clear_byte_0a(heap_alloc2(0xC, 0, gHeapTagSceneView, 0));
        copy_track_limits(obj->map, 2, &obj->mapWidth, &obj->mapHeight);
        obj->task.state = 5;
        break;
    }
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
        update_setup_bg_layer(obj->effect31C, 0xA800, 0xB000);
        init_effect_pool(obj->effect31C, 0x7000, 0xF);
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
            cpu_fast_set(buf, (void *)0x0600C000, (read_varlen_plus1(gOtherBg083a07c0) << 9) >> 11);
            if (buf != NULL)
                heap_free_a(buf);
            dma_copy_or_queue(gSceneObjState13Tilemap, (void *)0x0600F000, 0x500, 0x20, 0);
            gBg0CntShadow = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(3) | BGCNT_SCREENBASE(30);
            obj->cameraCentered = 1;
        }
        else
        {
            obj->cameraCentered = 0;
        }
        if (obj->startsBattle)
        {
            struct FieldObj *e;

            if (obj->entries[obj->battleEntry]->type == 3)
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
                    obj_refresh_child_sprite(e);
                    obj->suspended = 1;
                }
                break;
            case BATTLE_FLED:
                if (!obj->staysAfterFlight && obj->battleEntry != 0)
                {
                    obj_set_mode_4(e);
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
                OBJ_CALL(e, syncSpriteLink);
        }
        {
            void **slot = &obj->task30C;
            struct Room *task = heap_alloc2(0x1C, 0, gHeapTagPartA, 0);

            task_insert(&task->task, 8, gHeapTagPartA);
            task->task.vtable = gObjUpdateOamTaskClass;
            *slot = task;
        }
        {
            void **slot = (void **)&obj->task310;
            struct Room *task = heap_alloc2(0x1C, 0, gHeapTagPartB, 0);

            task_insert(&task->task, 5, gHeapTagPartB);
            task->task.vtable = gEntryUpdateTaskClass;
            *slot = task;
        }
        obj->subA = obj->entries[obj->leader];
        obj->subB = obj->entries[obj->leader ^ 1];
        obj->subA->u.bro.partner = obj->subB;
        obj->subB->u.bro.partner = obj->subA;
        if (obj->newRoom)
        {
            if (obj->subA->u.bro.slot->actionSet == 3 || obj->subA->u.bro.slot->actionSet == 4 ||
                obj->subA->u.bro.slot->actionSet == 14 || obj->subA->u.bro.slot->actionSet == 15 ||
                obj->subA->u.bro.slot->actionSet == 16 || obj->subA->u.bro.slot->actionSet == 17 ||
                obj->pairMove == PAIR_MOVE_5 || obj->pairMove == PAIR_MOVE_6)
            {
                obj->pairMove = PAIR_MOVE_NONE;
                pair_set_mode(obj, PAIR_MOVE_NONE, 0);
            }
        }
        if (obj->fromSave)
        {
            if (obj->together)
                pair_turn_and_sample(obj, 0);
        }
        else if (obj->newRoom)
        {
            update_entity_render(obj);
        }
        else if (obj->firstLoad && obj->runsEnterScript)
        {
            obj->subB->posX = obj->subA->posX;
            obj->subB->posY = obj->subA->posY;
            obj->subB->posZ = obj->subA->posZ;
            follow_anchor(obj, 1);
        }
        if ((obj->newRoom || obj->fromSave) && obj->cameraFollows)
            camera_track_entity(obj, obj->cameraTarget, 1);
        else
            obj_set_scroll_target(obj->map, obj->scrollX, obj->scrollY);
        obj->iconsX = 0xAE;
        obj->iconsY = 0;
        if (obj->newRoom || obj->fromSave)
        {
            if (obj->newRoom)
            {
                animA = *obj->entries[0]->u.bro.slot;
                animB = *obj->entries[1]->u.bro.slot;
            }
            switch (obj->pairMove)
            {
            case PAIR_MOVE_NONE:
                break;
            case PAIR_MOVE_WATER:
            {
                u32 saved = obj->waterShots;

                pair_set_mode(obj, obj->pairMove, 0);
                obj->waterShots = saved;
                break;
            }
            case PAIR_MOVE_MINI:
            case PAIR_MOVE_UNDERGROUND:
            case PAIR_MOVE_BARREL:
                pair_set_mode(obj, obj->pairMove, 0);
                if (animA.actionSet == 10)
                {
                    obj_set_id(obj->subA, 0x1045);
                    obj->unk209_7 = 2;
                    obj->orderSwitched = 0;
                    obj->subB->posX = obj->subA->posX;
                    obj->subB->posY = obj->subA->posY;
                    obj->subB->posZ = obj->subA->posZ;
                    obj->subB->zOffset = obj->subA->zOffset + 0x1700;
                    obj->subB->action = obj->subA->action = 0x55;
                    obj->subB->u.bro.busy = obj->subA->u.bro.busy = 1;
                    obj->subB->u.bro.joined = obj->subA->u.bro.joined = 1;
                    obj->subB->hasShadow = 0;
                }
                break;
            case PAIR_MOVE_7:
                obj->subB->u.bro.slot->actionSet = obj->subA->u.bro.slot->actionSet = 0x13;
                obj->subB->action = obj->subA->action = 0xA4;
                obj->subB->u.bro.joined = obj->subA->u.bro.joined = 1;
                obj->subB->airborne = obj->subA->airborne = 1;
                obj->subB->blockedByOpenTop = obj->subA->blockedByOpenTop = 0;
                obj->subB->state = obj->subA->state = 1;
                obj->turnSpeed = 0;
                obj->subB->heading = obj->subA->heading;
                obj->subB->dir = obj->subA->dir;
                obj_set_id(obj->subB, 0x1038);
                obj_set_id(obj->subA, 0x1050);
                obj->subA->posZ = obj->subA->zOffset = obj->subB->posZ = obj->subB->zOffset = 0;
                obj->unk209_7 = 2;
                break;
            }
            if (obj->newRoom)
            {
                *obj->entries[0]->u.bro.slot = animA;
                *obj->entries[1]->u.bro.slot = animB;
            }
        }
        else if (obj->resetsAction)
        {
            obj->pairMove = PAIR_MOVE_NONE;
            obj_reset_move_state(obj->subA);
            if (obj->subA->zOffset > 0)
                obj->subA->zOffset = 0;
            if (obj->together)
            {
                obj_reset_move_state(obj->subB);
                if (obj->subB->zOffset > 0)
                    obj->subB->zOffset = 0;
            }
            pair_set_mode(obj, PAIR_MOVE_NONE, 0);
            OBJ_CALL(obj->subA, syncFacing, 1);
            if (obj->together)
            {
                obj->subB->posZ = obj->subA->posZ;
                obj->subB->zOffset = obj->subA->zOffset;
                if (contacts_obj_start_move(obj->subB, 1, 0, obj->subA->posX / 256, obj->subA->posY / 256,
                                            obj->subA->posZ / 256, obj->move100))
                {
                    while (unit_distance(obj->subB, obj->subA) > 0x1000 ||
                           overlaps_entry_lists(obj, obj->subB))
                    {
                        advance_obj_motion(obj->subB, obj->entries);
                        if (!obj_flags_2b5_07_set(obj->subB))
                            break;
                    }
                    obj_finish_move_step(obj->subB);
                }
                obj->subB->prev.posX = obj->subB->posX;
                obj->subB->prev.posY = obj->subB->posY;
                obj->subB->prev.posZ = obj->subB->posZ;
                obj->subB->prev.zOffset = obj->subB->zOffset;
                OBJ_CALL(obj->subB, syncFacing, 1);
            }
            obj->resetsAction = 0;
        }
        reset_0d80_table();
        set_flags_2_3(&obj->map->task);
        set_flags_2_3(obj->menu314);
        if (!obj->tornDown)
        {
            void *effect = obj->effect31C;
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
            start_effect(effect, script);
        }
        else
        {
            obj->tornDown = 0;
        }
        for (i = 0; i < obj->entryCount; i++)
        {
            struct FieldObj *e = obj->entries[i];

            e->map = obj->map;
            if (e->type == 3 && e->u.enemy.body != NULL)
                e->u.enemy.body->map = obj->map;
            if (obj->newRoom || obj->fromSave || obj->firstLoad)
            {
                OBJ_CALL(obj->entries[i], settleOnTiles, 1);
            }
        }
        {
            s32 j;

            for (j = 0; j < 8; j++)
                obj->shots[j]->map = obj->map;
        }
        if (obj->pairMove == PAIR_MOVE_7)
            obj->subA->cellX = obj->subA->cellY = obj->subB->cellX = obj->subB->cellY = -1;
        if (obj->startsBattle)
        {
            slot_set_mode(0, -1, 0x10);
        }
        else if (obj->newRoom || obj->fromSave || obj->firstLoad)
        {
            switch (obj->enterMusic)
            {
            case 0:
                slot_reset(0);
                break;
            case -3:
                if ((u8)slot_bit_test(0) && obj->area->unk14 == sys_table_898(0))
                    break;
            case -1:
                set_slot_target(0, obj->area->unk14, 0);
                break;
            default:
                set_slot_target(0, obj->enterMusic, -1);
                break;
            case -2:
                break;
            }
            if (obj->enterMusic != 0)
                set_slot_fields(0, 0xFF, 0x10);
        }
        obj->firstLoad = 0;
        obj->runsEnterScript = 0;
        obj->fadedOut = 0;
        obj->slots[0].button = !ROOM_LUIGI_LEADS(obj) ? 1 : 2;
        obj->slots[0].switchButton = !ROOM_LUIGI_LEADS(obj) ? 0x100 : 0x200;
        dma_tile_frame((struct TileCtx *)obj, obj->subA);
        if (obj->subA->u.bro.slot->prevBlocked)
            dma_copy_or_queue(*(u8 **)(*(u8 **)((u8 *)obj->table + 0x10) + 8) + 0x1100,
                              (void *)(obj->subA->index * 0x400 + 0x06010FC0), 0x80, 0x20, 0);
        obj->slots[1].button = !ROOM_LUIGI_LEADS(obj) ? 2 : 1;
        obj->slots[1].switchButton = !ROOM_LUIGI_LEADS(obj) ? 0x200 : 0x100;
        dma_tile_frame((struct TileCtx *)obj, obj->subB);
        if (obj->subB->u.bro.slot->prevBlocked)
            dma_copy_or_queue(*(u8 **)(*(u8 **)((u8 *)obj->table + 0x10) + 8) + 0x1100,
                              (void *)(obj->subB->index * 0x400 + 0x06010FC0), 0x80, 0x20, 0);
        obj->task.state = 15;
        if (obj->phase != ROOM_BROS_JOIN)
            obj->phase = ROOM_IDLE;
        if (obj->startsBattle && obj->together)
            pair_turn_and_sample(obj, 0);
        apply_test_level(obj);
        if (obj->suspended)
        {
            if (obj->menuId != -2)
                set_slot_fields(0, 0xFF, 8);
            obj->task.state = 14;
        }
        else
        {
            set_flags_2_3(&obj->effect31C->base->task);
            set_flags_2_3(*(void **)obj->taskSlot);
            obj->task.state = 15;
        }
        obj->startsBattle = 0;
        obj->unk12C_0 = 0;
        obj->unk12C_1 = 0;
        obj->unk12D_0 = 0;
        obj->gameOver = 0;
        obj->menuId = 0x3E;
        release_obj_resource_if_idle(obj);
        serial_link_enable();
        gUnpackTailRoutine = NULL;
        gFlowState = 0;
        break;
    case 14:
        set_object_mode(obj, 1, 8, 0, 0xFFFF, 0xFFFF);
        set_flags_2_3(&obj->effect31C->base->task);
        set_flags_2_3(*(void **)obj->taskSlot);
        if (obj->scrollsBack)
        {
            s32 top;

            if (obj->subA->linkIndex != -1)
                top = obj->entries[obj->subA->linkIndex]->posZ + obj->entries[obj->subA->linkIndex]->zOffset;
            else
                top = obj->subA->posZ;
            sprites_obj_set_move_target(obj, 1, 0, obj->subA->posX / 256 - 0x78,
                                        (obj->subA->posY - top) / 256 - (obj->subA->jumpFrame != -1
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
