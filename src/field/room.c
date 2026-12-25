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

/* Makes the room object for room `id`, or with -1 for the one in the save slot. */
struct Room *room_init(struct Room *room, u8 prio, const u8 *tag, u32 id, BoolArg runsEnterScript,
                       BoolArg unusedArg)
{
    u32 runsScript;
    u32 unused;
    u32 fromSave;
    struct FieldScript **slot;
    struct FieldScript *script;
    struct Sys *sys;
    u8 runs;

    runsScript = runsEnterScript.value;
    unused = unusedArg.value;
    task_insert(&room->task, prio, tag);
    room->task.vtable = gRoomClass;
    fromSave = 0;

    if (id == -1)
        fromSave = 1;
    room->fromSave = fromSave;

    slot = &room->sideScript;
    script = heap_new(sizeof(struct FieldScript), 0, gTagTask, 0);
    script = side_script_init(script, 1, 7, gTagTask);
    *slot = script;
    script->base->task.parent = &room->task;
    task_pause(&script->base->task);

    slot = &room->script;
    script = heap_new(sizeof(struct FieldScript), 0, gTagEffect, 0);
    script = field_script_init(script, 1, 6, gTagEffect);
    *slot = script;
    script->base->task.parent = &room->task;
    task_pause(&script->base->task);

    sys = &gSys;
    mt19937_seed(sys->mt, sys->updateCount);
    gRoom = room;
    gRoomScript = *slot;
    REG_BUF_DISPCNT = 0;
    room->keys = &gSys.keys[1];

    room->gfx = NEW(heap_new(sizeof(struct RoomGfx), 1, gHeapTagRoomGfx, 1));
    room->backup = NEW(heap_new(sizeof(struct RoomBackup), 1, gHeapTagRoomBackup, 1));
    room->queue = NEW(heap_new_array(BRO_QUEUE_POINTS * sizeof(struct Vec2), 1, gHeapTagRoomQueue, 1));
    room->palettes = NEW(heap_new_array(PLTT_SIZE, 1, gHeapTagRoomPalettes, 1));

    room->afterGameOver = 0;
    room->callbacksPending = 0;
    room->runsEnterScript = runsScript;
    room->maySwitch = 1;
    room->scrollMode = SCROLL_NONE;
    room->cameraCentered = 0;
    room->dirtyMask = 0;
    room->exit = NULL;
    room->newRoom = 0;
    room->entering = 0;
    room->backWaits = 0;

    room->enterScript = 0;
    room->contactKeys = 0;
    room->savedKeyMask = 0;
    room->savedDpadTurns = 0;
    room->savedSwapUpDown = 0;
    room->savedSwapRightLeft = 0;
    room->unused = 0;

    room->room = id;
    room->fadeColour = 0;
    room->waveMode = -1;
    room->restoresColour9 = 0;
    room->resetsAction = 0;
    room->inTransition = 0;
    room->restoresBg0 = 0;
    room->startsBattle = 0;

    room->enterMusic = -1;
    room->cameSurfing = 0;
    room->minigame = NO_MINIGAME;
    room->menuId = NO_MENU;
    room->opensMap = 0;
    room->opensShop = 0;
    room->gameOver = 0;
    room->startsEnding = 0;

    room->messageDue = 0;
    room->messageDelay = 0;
    room->restoresVolume = 0;
    room->shakeX = 0;
    room->shakeY = 0;
    room->noContacts = 0;
    runs = runsScript;

    room->suspended = runs ^ 1;

    room->scrollX = 0;
    room->scrollY = 0;
    room->camX = 0;
    room->camY = 0;
    room->prevScrollX = 0;
    room->prevScrollY = 0;
    room->followLeft = 104;
    room->followRight = 136;
    room->followTop = 80;
    room->followBottom = 106;
    room->jumpFollowTop = 38;
    room->jumpFollowBottom = 106;

    room->leader = 0;
    room->joinsOnTouch = 1;
    room->changingPlaces = 0;
    room->together = 0;
    room->catchUp = 0;
    room->switching = 0;
    room->joinsOnLeave = 0;
    room->firstLoad = 1;
    room->changingPlaces = 0;
    room->drawnInFront = 1;
    room->fastMoves = 0;
    room->atDistanceLimit = 0;
    room->flying = 0;
    room->prevFlying = 0;
    room->pendingZone = 0;
    room->leftBro = NO_BRO_LEFT;

    room->followDistance = ONE_CELL;
    room->iconsForce = ICONS_WITH_KEYS;
    room->iconsX = 0;
    room->iconsY = 0;
    room->resumesPairMove = 0;
    room->unusedSetting = 0;
    room->dashesIn = 0;
    room->inAction = 0;
    room->shrinksOtherButton = 1;
    room->iconSwap = 0;
    room->backApproaches = 0;
    room->noCombos = 0;
    room->tornDown = 0;
    room->unusedFlag = 1;
    room->pushFrames = 0;

    room->pairMove = PAIR_MOVE_NONE;
    room->battleScrolling = 0;
    room->scrollsBack = 0;
    room->unusedArg = unused;
    room->savedVolume = FULL_VOLUME << 8;

    room->map = NULL;
    room->gradient = NULL;
    room->oamTask = NULL;
    room->entryTask = NULL;
    room->fader = NULL;
    room->konamiTimer = -1;
    room->konamiPos = 0;
    room->battle.menu = NO_MENU;
    room->wipe = NULL;
    room_init_buttons(room);

    sys = &gSys;
    sys->maySleep = 1;
    gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)] = 0;
    gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_CAMERA_TARGET)] = 0;

    return room;
}

void room_destroy(struct Room *room, u32 flags)
{
    struct Task *entryTask;

    room->task.vtable = gRoomClass;
    DESTROY(room->fader, palette_fader_destroy)
    DESTROY(room->oamTask, task_remove)

    entryTask = room->entryTask;
    if (entryTask != NULL)
    {
        entryTask->vtable = gRoomTriggerTaskClass;
        task_remove(entryTask, 3);
    }

    DESTROY(room->ringWipe, ring_wipe_destroy)
    DESTROY(room->gradient, map_gradient_destroy)
    DESTROY(room->map, field_map_destroy)

    room_destroy_entries(room);
    heap_delete(room->gfx);
    heap_delete(room->backup);
    heap_delete(room->queue);
    heap_delete(room->palettes);
    DESTROY(room->script, field_script_destroy)
    DESTROY(room->sideScript, side_script_destroy)
    field_script_free_text(room->script);

    sprites_free();
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
    gSys.maySleep = 0;
    task_remove(&room->task, flags);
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
#define SET_TOUCHABLE_IF_APART(room, bro)                         \
    {                                                             \
        struct FieldObj *bro_ = (bro);                            \
        u8 together = (room)->together;                           \
                                                                  \
        bro_->stoppedByBros = bro_->touchable = together != true; \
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
void room_step(struct Room *room)
{
    s32 i;
    struct BroButtonState marioButton;
    struct BroButtonState luigiButton;
    u32 areaFlags;
    u32 underwater;
    s32 j;

    if (room->ringWipe != NULL && room->ringWipe->active)
        ring_wipe_step(room->ringWipe);

    if (room->startsBattle && room->task.state == ROOM_LOAD_FADER)
    {
        if (room->battle.nextBattle >= 0)
        {
            room_start_next_battle(room);
        }
        else if (room->battle.menu >= -1)
        {
            room_request_menu(room, room->battle.menu);
            room_open_menu_after_battle(room);
            room->battle.menu = NO_MENU;
            return;
        }
        else if (room->battle.result == BATTLE_LOST && !room->mayLose)
        {
            room_start_game_over(room);
            return;
        }
    }

    switch (room->task.state)
    {
    case ROOM_LOAD_OBJECTS:
        BG_PALETTE(0)[0] = room->fadeColour;
        BACKDROP_COLOR = room->fadeColour;
        REG_BUF_DISPCNT = 0;
        gSys.palMask = 0;

        room->underwater = 0;
        room->shakeX = 0;
        room->shakeY = 0;
        room->scrollX = 0;
        room->scrollY = 0;
        room->camX = 0;
        room->camY = 0;

        room->playerSteers = 1;
        room->cameraFollows = 1;
        room->cameraTarget = room->leader;
        room->zones[0] = NULL;
        room->zones[1] = NULL;
        room->atDistanceLimit = 0;
        room->forceQueue = 0;

        if (room->fromSave)
        {
            struct SaveRoom *saved = &gSaveFile->slots[gSaveSlotCtl.bits.slot].data.room;
            struct SaveBro *bro;

            room->cameraFollows = saved->cameraFollows;
            room->maySwitch = saved->maySwitch;
            room->playerSteers = saved->playerSteers;
            room->leader = saved->leader;
            room->joinsOnTouch = saved->joinsOnTouch;
            room->together = saved->together;
            room->waterShots = saved->waterShots;
            room->pairMove = saved->pairMove;
            room->cameraTarget = saved->cameraTarget;
            room->switching = saved->switching;
            room->joinsOnLeave = saved->joinsOnLeave;
            key_sound_set_mask(saved->keyMask);

            gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)] = room->leader;
            gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_CAMERA_TARGET)] = room->cameraTarget;
            bro = &saved->bros[room->leader];
            room->room = bro->room;
        }

        gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_CAMERA_TARGET)] =
            gFieldScript->vars[SCRIPT_VAR(FIELD_VAR_LEAD_HERO)];
        room->area = &gAreaEntryTable[room->room];
        areaFlags = room->area->flags;
        underwater = (areaFlags >> 4) & 1;

        room->underwater = underwater;
        room->objList = room->area->objList;
        room->zoneTable = get_room_zones(room->area->zones);
        room->blockTable = get_room_blocks(room->area->blocks);
        room->exits = room_get_exits(room->room);

        field_script_reset(room->script);
        MEM_FILL(0, room->entries, sizeof(room->entries));
        room_build_entries(room, room->objList);
        if (room->fromSave)
        {
            struct SaveRoom *saved = &gSaveFile->slots[gSaveSlotCtl.bits.slot].data.room;
            struct SaveBro *bro = &saved->bros[room->leader];
            struct SaveBro *partner;

            room->front = room->entries[room->leader];
            room->back = room->entries[room->leader ^ 1];
            room->front->defaultRecord = bro->dir;
            room->front->posX = PIXELS(bro->x);
            room->front->posY = PIXELS(bro->y);
            room->front->posZ = PIXELS(bro->z);
            room->front->zOffset = PIXELS(bro->zOffset);
            room->front->solidToBros = 0;

            SET_TOUCHABLE_IF_APART(room, room->front);

            partner = &saved->bros[room->leader ^ 1];
            if (partner->room == room->room)
            {
                room->back->defaultRecord = partner->dir;
                room->back->posX = PIXELS(partner->x);
                room->back->posY = PIXELS(partner->y);
                room->back->posZ = PIXELS(partner->z);
                room->back->zOffset = PIXELS(partner->zOffset);
                room->back->solidToBros = 0;
                SET_TOUCHABLE_IF_APART(room, room->back);
                room->leftBro = NO_BRO_LEFT;
            }
            else
            {
                struct FieldObj *other;

                room->leftBro = room->leader ^ 1;
                room->leftBroRoom = partner->room;
                room->leftBroDir = partner->dir;
                room->leftBroX = PIXELS(partner->x);
                room->leftBroY = PIXELS(partner->y);
                room->leftBroZ = PIXELS(partner->z);
                room->leftBroZOffset = PIXELS(partner->zOffset);
                other = room->back;
                other->visible = 0;
                other->active = 0;
            }

            if (room->pairMove != PAIR_MOVE_NONE)
            {
                switch (room->pairMove)
                {
                case PAIR_MOVE_WATER:
                    room->buttons[0].savedPos[0] = 0;
                    break;
                case PAIR_MOVE_MINI:
                    break;
                case PAIR_MOVE_UNDERGROUND:
                    room->buttons[1].savedPos[0] = 0;
                    break;
                case PAIR_MOVE_BARREL:
                    room->buttons[0].savedPos[0] = 0;
                    break;
                }
            }

            if (!room->together)
                room->buttons[room->leader ^ 1].savedPosB[0] = 0;
        }

        room->walkSpeed = room->underwater ? PIXELS(1) : PIXELS(2);
        room->animSpeed = ANIM_SPEED(1) >> room->underwater;
        room_build_blocks(room);
        room->task.state = ROOM_LOAD_TEXT;
        break;

    case ROOM_LOAD_TEXT:
        REG_BUF_DISPCNT = 0;
        gSys.palMask = 0;
        text_system_open();
        room->task.state = ROOM_LOAD_FADER;
        break;

    case ROOM_LOAD_FADER:
        REG_BUF_DISPCNT = 0;
        gSys.palMask = 0;
        if (room->map != NULL)
            task_pause(&room->map->task);

        room->fader = NEW(palette_fader_init(heap_new(sizeof(struct PaletteFader), 0, gHeapTagRoomFader, 0),
                                             8, gHeapTagRoomFader, 8));
        task_pause(&room->fader->task);
        room->task.state = ROOM_LOAD_MAP;
        break;

    case ROOM_LOAD_MAP:
        REG_BUF_DISPCNT = 0;
        gSys.palMask = 0;
        room->linksReported = 0;
        room->dirtyMask = 0;

        gSys.keyMask = room->savedKeyMask;
        gSys.dpadTurns = room->savedDpadTurns;
        gSys.swapUpDown = room->savedSwapUpDown;
        gSys.swapRightLeft = room->savedSwapRightLeft;

        room->savedKeyMask = 0;
        room->savedDpadTurns = 0;
        room->savedSwapUpDown = 0;
        room->savedSwapRightLeft = 0;

        if (gUnpackTask == NULL)
            gUnpackTask = unpack_queue_run;

        if (room->map != NULL)
        {
            field_map_reload_vram(room->map);
            task_resume(&room->map->task);
        }
        else
        {
            room->map = NEW(field_map_init(heap_new(sizeof(struct FieldMap), 0, gHeapTagRoomMap, 0), 8,
                                           gHeapTagRoomMap, room->room, 0, 0, room->fader));
        }

        sprites_init(174 * TILE_SIZE_4BPP, 0, 1, 190);
        room->callbacksPending = 1;
        room->task.state = ROOM_WAIT_MAP;
        break;

    case ROOM_WAIT_MAP:
        if (room->map->phase != 0)
            break;

        room->ringWipe = NEW(ring_wipe_init(heap_new(sizeof(struct RingWipe), 0, gHeapTagRingWipe, 0)));
        field_map_get_layer_size(room->map, 2, &room->mapWidth, &room->mapHeight);
        room->task.state = ROOM_LOAD_SHARED_TILES;
        break;

    case ROOM_LOAD_SHARED_TILES:
        room_load_shared_tiles(room);
        room->task.state = ROOM_LOAD_SHARED_TILE_MAPS;
        break;

    case ROOM_LOAD_SHARED_TILE_MAPS:
        if (gUnpackQueueCount != 0)
            break;

        room_load_shared_tile_maps(room);
        room_copy_shared_tiles(room);
        room->task.state = ROOM_LOAD_TILES;
        break;

    case ROOM_LOAD_TILES:
        room_load_tiles(room, room->objList);
        room->task.state = ROOM_LOAD_TILE_MAPS;
        break;

    case ROOM_LOAD_TILE_MAPS:
        if (gUnpackQueueCount != 0)
            break;

        room_load_tile_maps(room);
        room->task.state = ROOM_LOAD_PALETTES;
        break;

    case ROOM_LOAD_PALETTES:
        room_load_palettes(room, room->objList);
        room->task.state = ROOM_CREATE_SPRITES;
        break;

    case ROOM_CREATE_SPRITES:
        room_create_sprites(room, room->objList);
        sprites_draw();
        room->task.state = ROOM_LOAD_SCRIPT_TEXT;
        break;

    case ROOM_LOAD_SCRIPT_TEXT:
        field_script_init_text(room->script, VRAM_OFFSET(BG_MAP(21)), VRAM_OFFSET(BG_MAP(22)));
        field_script_init_sprites(room->script, 896 * TILE_SIZE_4BPP, 15);
        room->task.state = ROOM_WAIT_UNPACKING;
        break;

    case ROOM_WAIT_UNPACKING:
        if (gUnpackQueueCount != 0)
            break;
        room->task.state = ROOM_FINISH_LOADING;
        break;

    case ROOM_FINISH_LOADING:
        if (room->room == ROOM_WITH_PICTURE)
        {
            void *buf = heap_new_array(read_packed_length(gRoom1C1Tiles), 1, gHeapTagRoomPicture, 0);

            gRamDecompressRoutine(gRoom1C1Tiles, buf);
            CpuFastCopy(buf, BG_TILES(3, 0), read_packed_length(gRoom1C1Tiles));
            if (buf != NULL)
                heap_delete_array(buf);

            dma_copy_or_queue(gRoom1C1TileMap, BG_MAP(30), SCREEN_MAP_SIZE, 32, DMA_NEXT_VBLANK);
            REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(3) | BGCNT_SCREENBASE(30);
            room->cameraCentered = 1;
        }
        else
        {
            room->cameraCentered = 0;
        }

        if (room->startsBattle)
        {
            struct FieldObj *enemy;

            if (room->entries[room->battleEntry]->type == FIELD_OBJ_ENEMY)
            {
                enemy = room->entries[room->battleEntry];
                if (enemy->u.enemy.hidesBodyForBattle)
                {
                    enemy->u.enemy.body->active = 0;
                    enemy->u.enemy.body->visible = 0;
                }
            }

            enemy = room->entries[room->battleEntry];

            switch (room->battle.result)
            {
            case BATTLE_WON:
                if (!room->staysAfterWin)
                {
                    enemy_start_defeat(enemy);
                    room->suspended = 1;
                }
                break;

            case BATTLE_FLED:
                if (!room->staysAfterFlight && room->battleEntry != 0)
                {
                    enemy_start_recovery(enemy);
                    room->suspended = 1;
                }
                break;

            case BATTLE_LOST:
                if (!room->mayLose)
                    room->suspended = 1;
                break;
            }
        }

        for (i = 0; i < room->entryCount; i++)
        {
            struct FieldObj *e = room->entries[i];

            if (e->visible)
                OBJ_CALL(e, showSprite);
        }

        room->oamTask = NEW(sprite_task_init(heap_new(sizeof(struct Task), 0, gHeapTagRoomSpriteTask, 0), 8,
                                             gHeapTagRoomSpriteTask));
        room->entryTask = NEW(trigger_task_init(heap_new(sizeof(struct Task), 0, gHeapTagRoomTriggerTask, 0),
                                                5, gHeapTagRoomTriggerTask));
        room->front = room->entries[room->leader];
        room->back = room->entries[room->leader ^ 1];
        room->front->u.bro.partner = room->back;
        room->back->u.bro.partner = room->front;

        if (room->newRoom && (room->front->u.bro.button->actionSet == ACTIONS_HIGH_JUMP ||
                              room->front->u.bro.button->actionSet == ACTIONS_SPIN_JUMP ||
                              room->front->u.bro.button->actionSet == ACTIONS_SQUASH_LUIGI ||
                              room->front->u.bro.button->actionSet == ACTIONS_SQUASH_MARIO ||
                              room->front->u.bro.button->actionSet == ACTIONS_BURN_LUIGI ||
                              room->front->u.bro.button->actionSet == ACTIONS_ZAP_MARIO ||
                              room->pairMove == PAIR_MOVE_DASH || room->pairMove == PAIR_MOVE_SYNC))
        {
            room->pairMove = PAIR_MOVE_NONE;
            bros_set_pair_move(room, PAIR_MOVE_NONE, 0);
        }

        if (room->fromSave)
        {
            if (room->together)
                bros_line_up(room, 0);
        }
        else if (room->newRoom)
        {
            room_place_bros(room);
        }
        else if (room->firstLoad && room->runsEnterScript)
        {
            room->back->posX = room->front->posX;
            room->back->posY = room->front->posY;
            room->back->posZ = room->front->posZ;

            bros_join(room, 1);
        }

        if ((room->newRoom || room->fromSave) && room->cameraFollows)
            camera_jump_to_entry(room, room->cameraTarget, 1);
        else
            field_map_jump_to(room->map, room->scrollX, room->scrollY);

        room->iconsX = 174;
        room->iconsY = 0;

        if (room->newRoom || room->fromSave)
        {
            if (room->newRoom)
            {
                marioButton = *room->entries[0]->u.bro.button;
                luigiButton = *room->entries[1]->u.bro.button;
            }

            switch (room->pairMove)
            {
            case PAIR_MOVE_NONE:
                break;

            case PAIR_MOVE_WATER:
            {
                u32 shots = room->waterShots;

                bros_set_pair_move(room, room->pairMove, 0);
                room->waterShots = shots;
                break;
            }

            case PAIR_MOVE_MINI:
            case PAIR_MOVE_UNDERGROUND:
            case PAIR_MOVE_BARREL:
                bros_set_pair_move(room, room->pairMove, 0);

                if (marioButton.actionSet == ACTIONS_BARREL_RIDE)
                {
                    bro_set_sprite(room->front, BRO_SPRITE_BARREL);
                    room->drawnInFront = 2;
                    room->orderSwitched = 0;

                    room->back->posX = room->front->posX;
                    room->back->posY = room->front->posY;
                    room->back->posZ = room->front->posZ;
                    room->back->zOffset = room->front->zOffset + PIXELS(23);

                    room->back->action = room->front->action = BRO_BARREL_RIDE;
                    room->back->u.bro.busy = room->front->u.bro.busy = 1;
                    room->back->u.bro.joined = room->front->u.bro.joined = 1;
                    room->back->hasShadow = 0;
                }
                break;

            case PAIR_MOVE_SURF:
                room->back->u.bro.button->actionSet = room->front->u.bro.button->actionSet = ACTIONS_SURF;

                room->back->action = room->front->action = BRO_SURF;
                room->back->u.bro.joined = room->front->u.bro.joined = 1;
                room->back->airborne = room->front->airborne = 1;
                room->back->blockedByOpenTop = room->front->blockedByOpenTop = 0;
                room->back->state = room->front->state = OBJ_STATE_PLAY;
                room->turnSpeed = 0;
                room->back->heading = room->front->heading;
                room->back->dir = room->front->dir;

                bro_set_sprite(room->back, BRO_SPRITE_MARIO_SURF);
                bro_set_sprite(room->front, BRO_SPRITE_LUIGI_BOARD);
                room->front->posZ = room->front->zOffset = room->back->posZ = room->back->zOffset = 0;
                room->drawnInFront = 2;
                break;
            }

            if (room->newRoom)
            {
                *room->entries[0]->u.bro.button = marioButton;
                *room->entries[1]->u.bro.button = luigiButton;
            }
        }
        else if (room->resetsAction)
        {
            room->pairMove = PAIR_MOVE_NONE;
            obj_reset_jump(room->front);
            if (room->front->zOffset > 0)
                room->front->zOffset = 0;

            if (room->together)
            {
                obj_reset_jump(room->back);
                if (room->back->zOffset > 0)
                    room->back->zOffset = 0;
            }

            bros_set_pair_move(room, PAIR_MOVE_NONE, 0);
            OBJ_CALL(room->front, syncFacing, 1);
            if (room->together)
            {
                room->back->posZ = room->front->posZ;
                room->back->zOffset = room->front->zOffset;

                if (obj_start_straight_move(room->back, MOVE_BY_SPEED, 0, TO_PIXELS(room->front->posX),
                                            TO_PIXELS(room->front->posY), TO_PIXELS(room->front->posZ),
                                            room->walkSpeed))
                {
                    while (unit_distance(room->back, room->front) > CELLS(1) ||
                           bro_is_stuck(room, room->back))
                    {
                        obj_step_move(room->back, room->entries);
                        if (!obj_move_running(room->back))
                            break;
                    }

                    obj_end_move(room->back);
                }

                room->back->prev.posX = room->back->posX;
                room->back->prev.posY = room->back->posY;
                room->back->prev.posZ = room->back->posZ;
                room->back->prev.zOffset = room->back->zOffset;
                OBJ_CALL(room->back, syncFacing, 1);
            }

            room->resetsAction = 0;
        }

        reset_vblank_handlers();
        task_resume(&room->map->task);
        task_resume(&room->fader->task);
        if (!room->tornDown)
        {
            struct FieldScript *runner = room->script;
            u32 script;

            if (room->runsEnterScript)
            {
                script = room->enterScript;
                if (script == 0)
                    script = DEF_WORD(room->zoneTable->enterScript);
            }
            else
            {
                script = (u32)(gRoomScripts + 93);
            }

            field_script_start_room(runner, script);
        }
        else
        {
            room->tornDown = 0;
        }

        for (i = 0; i < room->entryCount; i++)
        {
            struct FieldObj *e = room->entries[i];

            e->map = room->map;
            if (e->type == FIELD_OBJ_ENEMY && e->u.enemy.body != NULL)
                e->u.enemy.body->map = room->map;

            if (room->newRoom || room->fromSave || room->firstLoad)
            {
                OBJ_CALL(room->entries[i], settleOnTiles, 1);
            }
        }

        for (j = 0; j < ROOM_SHOTS; j++)
            room->shots[j]->map = room->map;

        if (room->pairMove == PAIR_MOVE_SURF)
            room->front->cellX = room->front->cellY = room->back->cellX = room->back->cellY = -1;

        if (room->startsBattle)
        {
            music_resume(0, -1, 16);
        }
        else if (room->newRoom || room->fromSave || room->firstLoad)
        {
            switch (room->enterMusic)
            {
            case 0:
                music_stop(0);
                break;
            case ENTER_MUSIC_IF_OTHER:
                if (music_is_playing(0) && room->area->music == music_current_song(0))
                    break;
            case ENTER_MUSIC_OF_ROOM:
                music_play(0, room->area->music, 0);
                break;
            default:
                music_play(0, room->enterMusic, -1);
                break;
            case ENTER_MUSIC_UNCHANGED:
                break;
            }

            if (room->enterMusic != 0)
                music_set_volume(0, FULL_VOLUME, 16);
        }

        room->firstLoad = 0;
        room->runsEnterScript = 0;
        room->fadedOut = 0;
        room->buttons[0].key = room->leader == LEADER_MARIO ? A_BUTTON : B_BUTTON;
        room->buttons[0].switchKey = room->leader == LEADER_MARIO ? R_BUTTON : L_BUTTON;

        bro_load_button_icon(room, room->front);
        if (room->front->u.bro.button->prevBlocked)
        {
            dma_copy_or_queue(BUTTON_CROSS(room->gfx->tiles[4]), BUTTON_CROSS_TILES(room->front),
                              4 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
        }

        room->buttons[1].key = room->leader == LEADER_MARIO ? B_BUTTON : A_BUTTON;
        room->buttons[1].switchKey = room->leader == LEADER_MARIO ? L_BUTTON : R_BUTTON;

        bro_load_button_icon(room, room->back);
        if (room->back->u.bro.button->prevBlocked)
        {
            dma_copy_or_queue(BUTTON_CROSS(room->gfx->tiles[4]), BUTTON_CROSS_TILES(room->back),
                              4 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
        }

        room->task.state = ROOM_RUN;
        if (room->phase != ROOM_BROS_JOIN)
            room->phase = ROOM_IDLE;
        if (room->startsBattle && room->together)
            bros_line_up(room, 0);

        room_set_hammer_color(room);
        if (room->suspended)
        {
            if (room->menuId != NO_MENU)
                music_set_volume(0, FULL_VOLUME, 8);
            room->task.state = ROOM_FADE_IN;
        }
        else
        {
            task_resume(&room->script->base->task);
            task_resume(&room->sideScript->base->task);
            room->task.state = ROOM_RUN;
        }

        room->startsBattle = 0;

        room->opensSaveMenu = 0;
        room->opensMap = 0;
        room->opensShop = 0;
        room->gameOver = 0;
        room->menuId = NO_MENU;

        room_restart_waves(room);
        gbplayer_link_open();
        gUnpackTask = NULL;
        gRunningScreen = SCREEN_ROOM;
        break;

    case ROOM_FADE_IN:
        room_start_fade(room, FADE_IN, 8, RGB_BLACK, ALL_PALETTES, ALL_PALETTES);
        task_resume(&room->script->base->task);
        task_resume(&room->sideScript->base->task);
        if (room->scrollsBack)
        {
            s32 top;

            if (room->front->linkIndex != -1)
            {
                top = room->entries[room->front->linkIndex]->posZ +
                      room->entries[room->front->linkIndex]->zOffset;
            }
            else
            {
                top = room->front->posZ;
            }

            room_start_scroll(room, 1, 0, TO_PIXELS(room->front->posX) - SCREEN_WIDTH / 2,
                              TO_PIXELS(room->front->posY - top) - (room->front->jumpFrame != -1
                                                                        ? room->followBottom
                                                                        : room->jumpFollowBottom),
                              FIXED(12));
            room->battleScrolling = 1;
        }

        room->task.state = ROOM_RUN;

    case ROOM_RUN:
        room_update(room);
        break;
    }
}
