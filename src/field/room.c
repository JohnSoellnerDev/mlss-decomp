/* The room (struct Room): making it, for a map or from the saved data, and the states it goes through from
 * loading to leaving. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "field/bros/bros_state.h"
#include "field/bros/bros_update.h"
#include "field/bros/bros_walk.h"
#include "field/enemies/enemy_class.h"
#include "field/field_map.h"
#include "field/field_map_anim.h"
#include "field/field_map_load.h"
#include "field/obj_defs.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/room.h"
#include "field/room_build.h"
#include "field/room_camera.h"
#include "field/room_change.h"
#include "field/room_state.h"
#include "field/room_update.h"
#include "gfx/palette_fader.h"
#include "gfx/ring_wipe.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "math/mt19937.h"
#include "script/field_script.h"
#include "struct/area_entry.h"
#include "struct/battle_params.h"
#include "struct/bro_action.h"
#include "struct/bro_button.h"
#include "struct/bro_sprite.h"
#include "struct/field_map.h"
#include "struct/field_obj.h"
#include "struct/palette_fader.h"
#include "struct/ring_wipe.h"
#include "struct/room.h"
#include "struct/save_file.h"
#include "struct/script.h"
#include "struct/stack_arg.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/unpack_job.h"
#include "struct/vtable.h"
#include "struct/water_shot.h"
#include "system/dma_queue.h"
#include "system/gbplayer.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/save_slots.h"
#include "system/session.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/unpack.h"
#include "text/text_system.h"

extern const u8 gRoomClass[];
extern const u8 gTagTask[];
extern const u8 gTagEffect[];
extern const u8 gHeapTagRoomGfx[];
extern const u8 gHeapTagRoomBackup[];
extern const u8 gHeapTagRoomQueue[];
extern const u8 gHeapTagRoomPalettes[];
extern void *gRoom;
extern void *gRoomScript;

/* Makes the room object for room `room`, or with -1 for the one in the save slot. */
struct Room *room_init(struct Room *obj, u8 kind, const u8 *tag, u32 room, ByteArg arg5, ByteArg arg6)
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
    obj->task.vtable = gRoomClass;
    fromSave = 0;
    if (room == -1)
        fromSave = 1;
    obj->fromSave = fromSave;

    slot = &obj->sideScript;
    script = heap_new(sizeof(struct FieldScript), 0, gTagTask, 0);
    script = side_script_init(script, 1, 7, gTagTask);
    *slot = script;
    script->base->task.parent = &obj->task;
    task_pause(&script->base->task);

    slot = &obj->script;
    script = heap_new(sizeof(struct FieldScript), 0, gTagEffect, 0);
    script = field_script_init(script, 1, 6, gTagEffect);
    *slot = script;
    script->base->task.parent = &obj->task;
    task_pause(&script->base->task);

    sys = &gSys;
    mt19937_seed(sys->mt, sys->updateCount);
    gRoom = obj;
    gRoomScript = *slot;
    REG_BUF_DISPCNT = 0;
    obj->keys = &gSys.keys[1];

    obj->gfx = NEW(heap_new(sizeof(struct RoomGfx), 1, gHeapTagRoomGfx, 1));
    obj->backup = NEW(heap_new(sizeof(struct RoomBackup), 1, gHeapTagRoomBackup, 1));
    obj->queue = NEW(heap_new_array(0x1000, 1, gHeapTagRoomQueue, 1));
    obj->palettes = NEW(heap_new_array(0x400, 1, gHeapTagRoomPalettes, 1));

    obj->afterGameOver = 0;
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
    obj->unused = 0;
    obj->room = room;
    obj->fadeColour = 0;
    obj->waveMode = -1;
    obj->restoresColour9 = 0;
    obj->resetsAction = 0;
    obj->inTransition = 0;
    obj->restoresBg0 = 0;
    obj->startsBattle = 0;
    obj->enterMusic = -1;
    obj->cameSurfing = 0;
    obj->minigame = NO_MINIGAME;
    obj->menuId = NO_MENU;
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
    obj->leftBro = NO_BRO_LEFT;
    obj->followDistance = 0x1000;
    obj->iconsForce = 0;
    obj->iconsX = 0;
    obj->iconsY = 0;
    obj->resumesPairMove = 0;
    obj->unusedSetting = 0;
    obj->dashesIn = 0;
    obj->inAction = 0;
    obj->shrinksOtherButton = 1;
    obj->iconSwap = 0;
    obj->backApproaches = 0;
    obj->noCombos = 0;
    obj->tornDown = 0;
    obj->unusedFlag = 1;
    obj->pushFrames = 0;
    obj->pairMove = PAIR_MOVE_NONE;
    obj->battleScrolling = 0;
    obj->scrollsBack = 0;
    obj->unusedArg = a6;
    obj->savedVolume = 0xFF00;
    obj->map = NULL;
    obj->gradient = NULL;
    obj->oamTask = NULL;
    obj->entryTask = NULL;
    obj->fader = NULL;
    obj->konamiTimer = 0xFFFF;
    obj->konamiPos = 0;
    obj->battle.menu = NO_MENU;
    obj->wipe = NULL;
    room_init_buttons(obj);

    sys = &gSys;
    sys->maySleep = 1;
    gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)] = 0;
    gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_CAMERA_TARGET)] = 0;
    return obj;
}

void room_destroy(struct Room *obj, u32 flags)
{
    struct Task *entryTask;

    obj->task.vtable = gRoomClass;
    DESTROY(obj->fader, palette_fader_destroy)
    DESTROY(obj->oamTask, task_remove)
    entryTask = obj->entryTask;
    if (entryTask != NULL)
    {
        entryTask->vtable = gRoomTriggerTaskClass;
        task_remove(entryTask, 3);
    }
    DESTROY(obj->ringWipe, ring_wipe_destroy)
    DESTROY(obj->gradient, map_gradient_destroy)
    DESTROY(obj->map, field_map_destroy)
    room_destroy_entries(obj);
    heap_delete(obj->gfx);
    heap_delete(obj->backup);
    heap_delete(obj->queue);
    heap_delete(obj->palettes);
    DESTROY(obj->script, field_script_destroy)
    DESTROY(obj->sideScript, side_script_destroy)
    field_script_free_text(obj->script);
    sprites_free();
    set_irq_callback(2, NULL);
    gSys.maySleep = 0;
    task_remove(&obj->task, flags);
}

extern const u8 gHeapTagRoomFader[];
extern const u8 gHeapTagRoomMap[];
extern const u8 gHeapTagRingWipe[];
extern const u8 gHeapTagRoomPicture[];
extern const u8 gHeapTagRoomSpriteTask[];
extern const u8 gHeapTagRoomTriggerTask[];
extern const u8 gRoom1C1Tiles[];
extern const u8 gRoom1C1TileMap[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern const u8 gRoomScripts[];

/* Distance on the ground */
static inline s32 unit_distance(struct FieldObj *a, struct FieldObj *b)
{
    s32 dx = a->posX - b->posX;
    s32 dy = a->posY - b->posY;

    return SQRT(dx * dx + dy * dy);
}

#define ROOM_WITH_PICTURE 0x1C1 /* BG0 shows a picture there instead of text */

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

static inline struct Task *sprite_task_init(struct Task *task, u8 prio, const u8 *tag)
{
    task_insert(task, prio, tag);
    task->vtable = gRoomSpriteTaskClass;
    return task;
}

static inline struct Task *trigger_task_init(struct Task *task, u8 prio, const u8 *tag)
{
    task_insert(task, prio, tag);
    task->vtable = gRoomTriggerTaskClass;
    return task;
}

/* One frame of the room's task: another step of loading, or the room itself (room_update). */
void room_step(struct Room *obj)
{
    s32 i;
    struct BroButtonState animA;
    struct BroButtonState animB;
    u32 areaFlags;
    u32 bit;
    s32 j;

    if (obj->ringWipe != NULL && obj->ringWipe->active)
        ring_wipe_step(obj->ringWipe);

    if (obj->startsBattle && obj->task.state == ROOM_LOAD_FADER)
    {
        if ((s16)obj->battle.nextBattle >= 0)
        {
            room_start_next_battle(obj);
        }
        else if (obj->battle.menu >= -1)
        {
            room_request_menu(obj, obj->battle.menu);
            room_open_menu_after_battle(obj);
            obj->battle.menu = NO_MENU;
            return;
        }
        else if (obj->battle.result == BATTLE_LOST && !obj->mayLose)
        {
            room_start_game_over(obj);
            return;
        }
    }

    switch (obj->task.state)
    {
    case ROOM_LOAD_OBJECTS:
        BG_PALETTE(0)[0] = obj->fadeColour;
        BACKDROP_COLOR = obj->fadeColour;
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
            struct SaveRoom *saved = &gSaveFile->slots[gSaveSlotCtl.bits.slot].data.room;
            struct SaveBro *bro;

            obj->cameraFollows = saved->cameraFollows;
            obj->maySwitch = saved->maySwitch;
            obj->playerSteers = saved->playerSteers;
            obj->leader = saved->leader;
            obj->joinsOnTouch = saved->joinsOnTouch;
            obj->together = saved->together;
            obj->waterShots = saved->waterShots;
            obj->pairMove = saved->pairMove;
            obj->cameraTarget = saved->cameraTarget;
            obj->switching = saved->switching;
            obj->joinsOnLeave = saved->joinsOnLeave;
            key_sound_set_mask(saved->keyMask);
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
        obj->objList = obj->area->objList;
        obj->zoneTable = get_room_zones(obj->area->zones);
        obj->blockTable = get_room_blocks(obj->area->blocks);
        obj->exits = room_get_exits(obj->room);
        field_script_reset(obj->script);
        MEM_FILL(0, obj->entries, 0x80);
        room_build_entries(obj, obj->objList);
        if (obj->fromSave)
        {
            struct SaveRoom *saved = &gSaveFile->slots[gSaveSlotCtl.bits.slot].data.room;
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
                obj->leftBro = NO_BRO_LEFT;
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
        room_build_blocks(obj);
        obj->task.state = ROOM_LOAD_TEXT;
        break;
    case ROOM_LOAD_TEXT:
        REG_BUF_DISPCNT = 0;
        gSys.palMask = 0;
        text_system_open();
        obj->task.state = ROOM_LOAD_FADER;
        break;
    case ROOM_LOAD_FADER:
        REG_BUF_DISPCNT = 0;
        gSys.palMask = 0;
        if (obj->map != NULL)
            task_pause(&obj->map->task);
        obj->fader = NEW(palette_fader_init(heap_new(sizeof(struct PaletteFader), 0, gHeapTagRoomFader, 0), 8,
                                            gHeapTagRoomFader, 8));
        task_pause(&obj->fader->task);
        obj->task.state = ROOM_LOAD_MAP;
        break;
    case ROOM_LOAD_MAP:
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
        if (gUnpackTask == NULL)
            gUnpackTask = unpack_queue_run;
        if (obj->map != NULL)
        {
            field_map_reload_vram(obj->map);
            task_resume(&obj->map->task);
        }
        else
        {
            obj->map = NEW(field_map_init(heap_new(sizeof(struct FieldMap), 0, gHeapTagRoomMap, 0), 8,
                                          gHeapTagRoomMap, obj->room, 0, 0, obj->fader));
        }
        sprites_init(0x15C0, 0, 1, 0xBE);
        obj->callbacksPending = 1;
        obj->task.state = ROOM_WAIT_MAP;
        break;
    case ROOM_WAIT_MAP:
        if (obj->map->phase != 0)
            break;
        obj->ringWipe = NEW(ring_wipe_init(heap_new(sizeof(struct RingWipe), 0, gHeapTagRingWipe, 0)));
        field_map_get_layer_size(obj->map, 2, &obj->mapWidth, &obj->mapHeight);
        obj->task.state = ROOM_LOAD_SHARED_TILES;
        break;
    case ROOM_LOAD_SHARED_TILES:
        room_load_shared_tiles(obj);
        obj->task.state = ROOM_LOAD_SHARED_TILE_MAPS;
        break;
    case ROOM_LOAD_SHARED_TILE_MAPS:
        if (gUnpackQueueCount != 0)
            break;
        room_load_shared_tile_maps(obj);
        room_copy_shared_tiles(obj);
        obj->task.state = ROOM_LOAD_TILES;
        break;
    case ROOM_LOAD_TILES:
        room_load_tiles(obj, obj->objList);
        obj->task.state = ROOM_LOAD_TILE_MAPS;
        break;
    case ROOM_LOAD_TILE_MAPS:
        if (gUnpackQueueCount != 0)
            break;
        room_load_tile_maps(obj);
        obj->task.state = ROOM_LOAD_PALETTES;
        break;
    case ROOM_LOAD_PALETTES:
        room_load_palettes(obj, obj->objList);
        obj->task.state = ROOM_CREATE_SPRITES;
        break;
    case ROOM_CREATE_SPRITES:
        room_create_sprites(obj, obj->objList);
        sprites_draw();
        obj->task.state = ROOM_LOAD_SCRIPT_TEXT;
        break;
    case ROOM_LOAD_SCRIPT_TEXT:
        field_script_init_text(obj->script, 0xA800, 0xB000);
        field_script_init_sprites(obj->script, 0x7000, 0xF);
        obj->task.state = ROOM_WAIT_UNPACKING;
        break;
    case ROOM_WAIT_UNPACKING:
        if (gUnpackQueueCount != 0)
            break;
        obj->task.state = ROOM_FINISH_LOADING;
        break;
    case ROOM_FINISH_LOADING:
        if (obj->room == ROOM_WITH_PICTURE)
        {
            void *buf = heap_new_array(read_packed_length(gRoom1C1Tiles), 1, gHeapTagRoomPicture, 0);

            gRamDecompressRoutine(gRoom1C1Tiles, buf);
            CpuFastCopy(buf, (void *)(VRAM + 0xC000), read_packed_length(gRoom1C1Tiles));
            if (buf != NULL)
                heap_delete_array(buf);
            dma_copy_or_queue(gRoom1C1TileMap, (void *)(VRAM + 0xF000), 0x500, 0x20, 0);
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
        obj->oamTask = NEW(sprite_task_init(heap_new(sizeof(struct Task), 0, gHeapTagRoomSpriteTask, 0), 8,
                                            gHeapTagRoomSpriteTask));
        obj->entryTask = NEW(trigger_task_init(heap_new(sizeof(struct Task), 0, gHeapTagRoomTriggerTask, 0),
                                               5, gHeapTagRoomTriggerTask));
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
            room_place_bros(obj);
        }
        else if (obj->firstLoad && obj->runsEnterScript)
        {
            obj->back->posX = obj->front->posX;
            obj->back->posY = obj->front->posY;
            obj->back->posZ = obj->front->posZ;
            bros_join(obj, 1);
        }
        if ((obj->newRoom || obj->fromSave) && obj->cameraFollows)
            camera_jump_to_entry(obj, obj->cameraTarget, 1);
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
        reset_vblank_handlers();
        task_resume(&obj->map->task);
        task_resume(&obj->fader->task);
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
                script = (u32)(gRoomScripts + 0x5D);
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
        for (j = 0; j < ROOM_SHOTS; j++)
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
            case ENTER_MUSIC_IF_OTHER:
                if (music_is_playing(0) && obj->area->music == music_current_song(0))
                    break;
            case ENTER_MUSIC_OF_ROOM:
                music_play(0, obj->area->music, 0);
                break;
            default:
                music_play(0, obj->enterMusic, -1);
                break;
            case ENTER_MUSIC_UNCHANGED:
                break;
            }
            if (obj->enterMusic != 0)
                music_set_volume(0, 0xFF, 0x10);
        }
        obj->firstLoad = 0;
        obj->runsEnterScript = 0;
        obj->fadedOut = 0;
        obj->buttons[0].key = obj->leader == LEADER_MARIO ? 1 : 2;
        obj->buttons[0].switchKey = obj->leader == LEADER_MARIO ? 0x100 : 0x200;
        bro_load_button_icon(obj, obj->front);
        if (obj->front->u.bro.button->prevBlocked)
            dma_copy_or_queue(obj->gfx->tiles[4]->dst + 0x1100,
                              (void *)(obj->front->index * 0x400 + 0x06010FC0), 0x80, 0x20, 0);
        obj->buttons[1].key = obj->leader == LEADER_MARIO ? 2 : 1;
        obj->buttons[1].switchKey = obj->leader == LEADER_MARIO ? 0x200 : 0x100;
        bro_load_button_icon(obj, obj->back);
        if (obj->back->u.bro.button->prevBlocked)
            dma_copy_or_queue(obj->gfx->tiles[4]->dst + 0x1100,
                              (void *)(obj->back->index * 0x400 + 0x06010FC0), 0x80, 0x20, 0);
        obj->task.state = ROOM_RUN;
        if (obj->phase != ROOM_BROS_JOIN)
            obj->phase = ROOM_IDLE;
        if (obj->startsBattle && obj->together)
            bros_line_up(obj, 0);
        room_set_hammer_color(obj);
        if (obj->suspended)
        {
            if (obj->menuId != NO_MENU)
                music_set_volume(0, 0xFF, 8);
            obj->task.state = ROOM_FADE_IN;
        }
        else
        {
            task_resume(&obj->script->base->task);
            task_resume(&obj->sideScript->base->task);
            obj->task.state = ROOM_RUN;
        }
        obj->startsBattle = 0;
        obj->opensSaveMenu = 0;
        obj->opensMap = 0;
        obj->opensShop = 0;
        obj->gameOver = 0;
        obj->menuId = NO_MENU;
        room_restart_waves(obj);
        gbplayer_link_open();
        gUnpackTask = NULL;
        gRunningScreen = SCREEN_ROOM;
        break;
    case ROOM_FADE_IN:
        room_start_fade(obj, FADE_IN, 8, 0, 0xFFFF, 0xFFFF);
        task_resume(&obj->script->base->task);
        task_resume(&obj->sideScript->base->task);
        if (obj->scrollsBack)
        {
            s32 top;

            if (obj->front->linkIndex != -1)
                top =
                    obj->entries[obj->front->linkIndex]->posZ + obj->entries[obj->front->linkIndex]->zOffset;
            else
                top = obj->front->posZ;
            room_start_scroll(obj, 1, 0, obj->front->posX / 256 - SCREEN_WIDTH / 2,
                              (obj->front->posY - top) / 256 -
                                  (obj->front->jumpFrame != -1 ? obj->followBottom : obj->jumpFollowBottom),
                              0xC00);
            obj->battleScrolling = 1;
        }
        obj->task.state = ROOM_RUN;
    case ROOM_RUN:
        room_update(obj);
        break;
    }
}
