/* The room (struct Room): making it, for a map or from the saved data; one frame of it; what it is filled
 * with; leaving it for menus, shops, battles and other rooms; the camera. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/battle_task.h"
#include "field/bros/bro_contacts.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bros_barrel.h"
#include "field/bros/bros_battle_start.h"
#include "field/bros/bros_bury.h"
#include "field/bros/bros_mini.h"
#include "field/bros/bros_pair_move.h"
#include "field/bros/bros_state.h"
#include "field/bros/bros_update.h"
#include "field/bros/bros_walk.h"
#include "field/enemies/enemy_class.h"
#include "field/field_map.h"
#include "field/field_map_anim.h"
#include "field/field_map_load.h"
#include "field/hit_block.h"
#include "field/obj.h"
#include "field/obj_defs.h"
#include "field/obj_move.h"
#include "field/obj_state.h"
#include "field/overlay_obj.h"
#include "field/room.h"
#include "field/room_build.h"
#include "field/room_camera.h"
#include "field/room_change.h"
#include "field/room_sprites.h"
#include "field/room_state.h"
#include "field/room_update.h"
#include "field/shot.h"
#include "gfx/ring_wipe.h"
#include "gfx/screen_wipe.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "math/mt19937.h"
#include "menu/area_map.h"
#include "menu/credits.h"
#include "menu/file_select.h"
#include "menu/game_over_screen.h"
#include "menu/menu_open.h"
#include "menu/shop_open.h"
#include "minigame/minigame_start.h"
#include "script/field_script.h"
#include "script/script_vars.h"
#include "struct/area_entry.h"
#include "struct/battle_params.h"
#include "struct/bean_spot.h"
#include "struct/bro_action.h"
#include "struct/bro_button.h"
#include "struct/bro_sprite.h"
#include "struct/credits.h"
#include "struct/field_map.h"
#include "struct/field_obj.h"
#include "struct/file_select.h"
#include "struct/game_over.h"
#include "struct/game_vars.h"
#include "struct/io_shadow.h"
#include "struct/items.h"
#include "struct/map_tile.h"
#include "struct/palette_fader.h"
#include "struct/ring_wipe.h"
#include "struct/room.h"
#include "struct/save_file.h"
#include "struct/screen_timer.h"
#include "struct/script.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/text_obj.h"
#include "struct/unpack_job.h"
#include "struct/water_shot.h"
#include "struct/wipe_task.h"
#include "system/dma_queue.h"
#include "system/gbplayer.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/save.h"
#include "system/save_slots.h"
#include "system/screen_timer.h"
#include "system/session.h"
#include "system/sound.h"
#include "system/task.h"
#include "system/unpack.h"
#include "text/text_system.h"

extern void *gRoom;
extern void *gRoomScript;
extern const u8 gRoom1C1Tiles[];
extern const u8 gRoom1C1TileMap[];
extern const u8 gRoomDefaultScript[];

#define ROOM_WITH_PICTURE 0x1C1 /* BG0 shows a picture there instead of text */

#define KONAMI_CODE_LENGTH 10

extern const u16 gKonamiCodeKeys[KONAMI_CODE_LENGTH];
extern u8 gPopupSounds[];

static void reset_vblank_handlers(void);
static void run_vblank_handlers(void);
static void room_circle_wipe_done(void *shape);

extern const u16 gBattleStartSounds[];

#define ACTIONS_ENDED_BY_EXIT 8

extern const u16 gActionsEndedByExit[ACTIONS_ENDED_BY_EXIT];

/* The sprites that every room uses: popups, shadows, the pictures of the buttons */
#define SHARED_SPRITES 11

extern void (*gVBlankHandlers[2])(void);
extern const u16 gSharedTileSprites[SHARED_SPRITES];
extern const u16 gSharedTileMapSprites[SHARED_SPRITES];

/* Makes the room object for room `id`, or with -1 for the one in the save slot. */
Room::Room(u8 prio, const char *tag, u32 id, bool runsEnterScript, bool unusedArg) : Task(prio, tag)
{
    u32 fromSave;
    u8 runs;

    fromSave = 0;

    if (id == -1)
        fromSave = 1;
    this->fromSave = fromSave;

    sideScript = new (0, "BEVS", 0) SideScript(7, "BEVS");
    sideScript->parent = this;
    sideScript->pause();

    script = new (0, "EVTS", 0) FieldScript(6, "EVTS");
    script->parent = this;
    script->pause();

    mt19937_seed(gSys.mt, gSys.updateCount);
    gRoom = this;
    gRoomScript = script;
    REG_BUF_DISPCNT = 0;
    keys = &gSys.keys[1];

    gfx = new (1, "FMEX", 1) RoomGfx;
    backup = new (1, "FMBK", 1) RoomBackup;
    queue = new (1, "PLST", 1) Vec2[BRO_QUEUE_POINTS];
    palettes = new (1, "PALW", 1) u16[PLTT_SIZE / sizeof(u16)];

    afterGameOver = 0;
    callbacksPending = 0;
    this->runsEnterScript = runsEnterScript;
    maySwitch = 1;
    scrollMode = SCROLL_NONE;
    cameraCentered = 0;
    dirtyMask = 0;
    exit = NULL;
    newRoom = 0;
    entering = 0;
    backWaits = 0;

    enterScript = 0;
    contactKeys = 0;
    savedKeyMask = 0;
    savedDpadTurns = 0;
    savedSwapUpDown = 0;
    savedSwapRightLeft = 0;
    unused = 0;

    room = id;
    fadeColour = 0;
    waveMode = -1;
    restoresColour9 = 0;
    resetsAction = 0;
    inTransition = 0;
    restoresBg0 = 0;
    startsBattle = 0;

    enterMusic = -1;
    cameSurfing = 0;
    minigame = NO_MINIGAME;
    menuId = NO_MENU;
    opensMap = 0;
    opensShop = 0;
    gameOver = 0;
    startsEnding = 0;

    messageDue = 0;
    messageDelay = 0;
    restoresVolume = 0;
    shakeX = 0;
    shakeY = 0;
    noContacts = 0;
    runs = runsEnterScript;

    suspended = runs ^ 1;

    scrollX = 0;
    scrollY = 0;
    camX = 0;
    camY = 0;
    prevScrollX = 0;
    prevScrollY = 0;
    followLeft = 104;
    followRight = 136;
    followTop = 80;
    followBottom = 106;
    jumpFollowTop = 38;
    jumpFollowBottom = 106;

    leader = 0;
    joinsOnTouch = 1;
    changingPlaces = 0;
    together = 0;
    catchUp = 0;
    switching = 0;
    joinsOnLeave = 0;
    firstLoad = 1;
    changingPlaces = 0;
    drawnInFront = 1;
    fastMoves = 0;
    atDistanceLimit = 0;
    flying = 0;
    prevFlying = 0;
    pendingZone = 0;
    leftBro = NO_BRO_LEFT;

    followDistance = ONE_CELL;
    iconsForce = ICONS_WITH_KEYS;
    iconsX = 0;
    iconsY = 0;
    resumesPairMove = 0;
    unusedSetting = 0;
    dashesIn = 0;
    inAction = 0;
    shrinksOtherButton = 1;
    iconSwap = 0;
    backApproaches = 0;
    noCombos = 0;
    tornDown = 0;
    unusedFlag = 1;
    pushFrames = 0;

    pairMove = PAIR_MOVE_NONE;
    battleScrolling = 0;
    scrollsBack = 0;
    this->unusedArg = unusedArg;
    savedVolume = FULL_VOLUME << 8;

    map = NULL;
    gradient = NULL;
    oamTask = NULL;
    entryTask = NULL;
    fader = NULL;
    konamiTimer = -1;
    konamiPos = 0;
    battle.menu = NO_MENU;
    wipe = NULL;
    init_buttons();

    gSys.maySleep = 1;
    gFieldScript->vars[FIELD_VAR_LEAD_HERO - 16] = 0;
    gFieldScript->vars[FIELD_VAR_CAMERA_TARGET - 16] = 0;
}

Room::~Room()
{
    delete fader;

    delete oamTask;

    delete entryTask;

    delete ringWipe;

    delete gradient;

    delete map;

    destroy_entries();
    delete gfx;
    delete backup;
    delete queue;
    delete palettes;
    delete script;

    delete sideScript;

    script->free_text();

    sprites_free();
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
    gSys.maySleep = 0;
}

/* Distance on the ground */
static s32 unit_distance(struct FieldObj *a, struct FieldObj *b)
{
    s32 dx = a->posX - b->posX;
    s32 dy = a->posY - b->posY;

    return gSqrt(dx * dx + dy * dy);
}

/* One frame of the room's task: another step of loading, or the room itself (Room::update). */
void Room::run()
{
    s32 i;
    struct BroButtonState marioButton;
    struct BroButtonState luigiButton;
    u32 areaFlags;
    u32 underwater;
    s32 j;

    if (ringWipe != NULL && ringWipe->active)
        ringWipe->update();

    if (startsBattle && state == ROOM_LOAD_FADER)
    {
        if (battle.nextBattle >= 0)
        {
            start_next_battle();
        }
        else if (battle.menu >= -1)
        {
            request_menu(battle.menu);
            open_menu_after_battle();
            battle.menu = NO_MENU;
            return;
        }
        else if (battle.result == BATTLE_LOST && !mayLose)
        {
            start_game_over();
            return;
        }
    }

    switch (state)
    {
    case ROOM_LOAD_OBJECTS:
        BG_PALETTE(0)[0] = fadeColour;
        BACKDROP_COLOR = fadeColour;
        REG_BUF_DISPCNT = 0;
        gSys.palMask = 0;

        this->underwater = 0;
        shakeX = 0;
        shakeY = 0;
        scrollX = 0;
        scrollY = 0;
        camX = 0;
        camY = 0;

        playerSteers = 1;
        cameraFollows = 1;
        cameraTarget = leader;
        zones[0] = NULL;
        zones[1] = NULL;
        atDistanceLimit = 0;
        forceQueue = 0;

        if (fromSave)
        {
            struct SaveRoom *saved = &gSaveFile->slots[gSaveSlotCtl.bits.slot].data.room;
            struct SaveBro *bro;

            cameraFollows = saved->cameraFollows;
            maySwitch = saved->maySwitch;
            playerSteers = saved->playerSteers;
            leader = saved->leader;
            joinsOnTouch = saved->joinsOnTouch;
            together = saved->together;
            waterShots = saved->waterShots;
            pairMove = saved->pairMove;
            cameraTarget = saved->cameraTarget;
            switching = saved->switching;
            joinsOnLeave = saved->joinsOnLeave;
            key_sound_set_mask(saved->keyMask);

            gFieldScript->vars[FIELD_VAR_LEAD_HERO - 16] = leader;
            gFieldScript->vars[FIELD_VAR_CAMERA_TARGET - 16] = cameraTarget;
            bro = &saved->bros[leader];
            room = bro->room;
        }

        gFieldScript->vars[FIELD_VAR_CAMERA_TARGET - 16] = gFieldScript->vars[FIELD_VAR_LEAD_HERO - 16];
        area = &gAreaEntryTable[room];
        areaFlags = area->flags;
        underwater = (areaFlags >> 4) & 1;

        this->underwater = underwater;
        objList = area->objList;
        zoneTable = get_room_zones(area->zones);
        blockTable = get_room_blocks(area->blocks);
        exits = room_get_exits(room);

        this->script->reset();
        gMemFill(0, entries, sizeof(entries));
        build_entries(objList);
        if (fromSave)
        {
            struct SaveRoom *saved = &gSaveFile->slots[gSaveSlotCtl.bits.slot].data.room;
            struct SaveBro *bro = &saved->bros[leader];
            struct SaveBro *partner;

            front = (struct Bro *)entries[leader];
            back = (struct Bro *)entries[leader ^ 1];
            front->defaultRecord = bro->dir;
            front->posX = bro->x * ONE_PIXEL;
            front->posY = bro->y * ONE_PIXEL;
            front->posZ = bro->z * ONE_PIXEL;
            front->zOffset = bro->zOffset * ONE_PIXEL;
            front->solidToBros = 0;

            front->stoppedByBros = front->touchable = together ^ 1;

            partner = &saved->bros[leader ^ 1];
            if (partner->room == room)
            {
                back->defaultRecord = partner->dir;
                back->posX = partner->x * ONE_PIXEL;
                back->posY = partner->y * ONE_PIXEL;
                back->posZ = partner->z * ONE_PIXEL;
                back->zOffset = partner->zOffset * ONE_PIXEL;
                back->solidToBros = 0;

                back->stoppedByBros = back->touchable = together ^ 1;

                leftBro = NO_BRO_LEFT;
            }
            else
            {
                struct FieldObj *other;

                leftBro = leader ^ 1;
                leftBroRoom = partner->room;
                leftBroDir = partner->dir;
                leftBroX = partner->x * ONE_PIXEL;
                leftBroY = partner->y * ONE_PIXEL;
                leftBroZ = partner->z * ONE_PIXEL;
                leftBroZOffset = partner->zOffset * ONE_PIXEL;
                other = back;
                other->visible = 0;
                other->active = 0;
            }

            if (pairMove != PAIR_MOVE_NONE)
            {
                switch (pairMove)
                {
                case PAIR_MOVE_WATER:
                    buttons[0].savedPos[0] = 0;
                    break;
                case PAIR_MOVE_MINI:
                    break;
                case PAIR_MOVE_UNDERGROUND:
                    buttons[1].savedPos[0] = 0;
                    break;
                case PAIR_MOVE_BARREL:
                    buttons[0].savedPos[0] = 0;
                    break;
                }
            }

            if (!together)
                buttons[leader ^ 1].savedPosB[0] = 0;
        }

        walkSpeed = this->underwater ? ONE_PIXEL : 2 * ONE_PIXEL;
        animSpeed = 16 >> this->underwater;
        build_blocks();
        state = ROOM_LOAD_TEXT;
        break;

    case ROOM_LOAD_TEXT:
        REG_BUF_DISPCNT = 0;
        gSys.palMask = 0;
        text_system_open();
        state = ROOM_LOAD_FADER;
        break;

    case ROOM_LOAD_FADER:
        REG_BUF_DISPCNT = 0;
        gSys.palMask = 0;
        if (map != NULL)
            map->pause();

        fader = new (0, "PANM", 0) PaletteFader(8, "PANM", 8);
        fader->pause();
        state = ROOM_LOAD_MAP;
        break;

    case ROOM_LOAD_MAP:
        REG_BUF_DISPCNT = 0;
        gSys.palMask = 0;
        linksReported = 0;
        dirtyMask = 0;

        gSys.keyMask = savedKeyMask;
        gSys.dpadTurns = savedDpadTurns;
        gSys.swapUpDown = savedSwapUpDown;
        gSys.swapRightLeft = savedSwapRightLeft;

        savedKeyMask = 0;
        savedDpadTurns = 0;
        savedSwapUpDown = 0;
        savedSwapRightLeft = 0;

        if (gUnpackTask == NULL)
            gUnpackTask = unpack_queue_run;

        if (map != NULL)
        {
            map->reload_vram();
            map->resume();
        }
        else
        {
            map = new (0, "S_MP", 0) FieldMap(8, "S_MP", room, 0, 0, fader);
        }

        sprites_init(174 * TILE_SIZE_4BPP, 0, 1, 190);
        callbacksPending = 1;
        state = ROOM_WAIT_MAP;
        break;

    case ROOM_WAIT_MAP:
        if (map->phase != 0)
            break;

        ringWipe = new (0, "S_FX", 0) RingWipe();
        map->get_layer_size(2, &mapWidth, &mapHeight);
        state = ROOM_LOAD_SHARED_TILES;
        break;

    case ROOM_LOAD_SHARED_TILES:
        load_shared_tiles();
        state = ROOM_LOAD_SHARED_TILE_MAPS;
        break;

    case ROOM_LOAD_SHARED_TILE_MAPS:
        if (gUnpackQueueCount != 0)
            break;

        load_shared_tile_maps();
        copy_shared_tiles();
        state = ROOM_LOAD_TILES;
        break;

    case ROOM_LOAD_TILES:
        load_tiles(objList);
        state = ROOM_LOAD_TILE_MAPS;
        break;

    case ROOM_LOAD_TILE_MAPS:
        if (gUnpackQueueCount != 0)
            break;

        load_tile_maps();
        state = ROOM_LOAD_PALETTES;
        break;

    case ROOM_LOAD_PALETTES:
        load_palettes(objList);
        state = ROOM_CREATE_SPRITES;
        break;

    case ROOM_CREATE_SPRITES:
        create_sprites(objList);
        sprites_draw();
        state = ROOM_LOAD_SCRIPT_TEXT;
        break;

    case ROOM_LOAD_SCRIPT_TEXT:
        this->script->init_text(VRAM_OFFSET(BG_MAP(21)), VRAM_OFFSET(BG_MAP(22)));
        this->script->init_sprites(896 * TILE_SIZE_4BPP, 15);
        state = ROOM_WAIT_UNPACKING;
        break;

    case ROOM_WAIT_UNPACKING:
        if (gUnpackQueueCount != 0)
            break;
        state = ROOM_FINISH_LOADING;
        break;

    case ROOM_FINISH_LOADING:
        if (room == ROOM_WITH_PICTURE)
        {
            void *buf = new (1, "CGDW", 0) u8[read_packed_length(gRoom1C1Tiles)];

            gRamDecompressRoutine(gRoom1C1Tiles, buf);
            CpuFastCopy(buf, BG_TILES(3, 0), read_packed_length(gRoom1C1Tiles));
            delete[] buf;

            dma_copy_or_queue(gRoom1C1TileMap, BG_MAP(30), SCREEN_MAP_SIZE, 32, DMA_NEXT_VBLANK);
            REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(3) | BGCNT_SCREENBASE(30);
            cameraCentered = 1;
        }
        else
        {
            cameraCentered = 0;
        }

        if (startsBattle)
        {
            struct Enemy *enemy;

            if (entries[battleEntry]->type == FIELD_OBJ_ENEMY)
            {
                enemy = (struct Enemy *)entries[battleEntry];
                if (enemy->hidesBodyForBattle)
                {
                    enemy->body->active = 0;
                    enemy->body->visible = 0;
                }
            }

            enemy = (struct Enemy *)entries[battleEntry];

            switch (battle.result)
            {
            case BATTLE_WON:
                if (!staysAfterWin)
                {
                    enemy->start_defeat();
                    suspended = 1;
                }
                break;

            case BATTLE_FLED:
                if (!staysAfterFlight && battleEntry != 0)
                {
                    enemy->start_recovery();
                    suspended = 1;
                }
                break;

            case BATTLE_LOST:
                if (!mayLose)
                    suspended = 1;
                break;
            }
        }

        for (i = 0; i < entryCount; i++)
        {
            struct Enemy *e = (struct Enemy *)entries[i];

            if (e->visible)
                e->show_sprite();
        }

        oamTask = new (0, "FMDR", 0) RoomSpriteTask(8, "FMDR");
        entryTask = new (0, "FMPR", 0) RoomTriggerTask(5, "FMPR");
        front = (struct Bro *)entries[leader];
        back = (struct Bro *)entries[leader ^ 1];
        front->partner = back;
        back->partner = front;

        if (newRoom &&
            (front->button->actionSet == ACTIONS_HIGH_JUMP || front->button->actionSet == ACTIONS_SPIN_JUMP ||
             front->button->actionSet == ACTIONS_SQUASH_LUIGI ||
             front->button->actionSet == ACTIONS_SQUASH_MARIO ||
             front->button->actionSet == ACTIONS_BURN_LUIGI ||
             front->button->actionSet == ACTIONS_ZAP_MARIO || pairMove == PAIR_MOVE_DASH ||
             pairMove == PAIR_MOVE_SYNC))
        {
            pairMove = PAIR_MOVE_NONE;
            bros_set_pair_move(PAIR_MOVE_NONE, 0);
        }

        if (fromSave)
        {
            if (together)
                bros_line_up(0);
        }
        else if (newRoom)
        {
            place_bros();
        }
        else if (firstLoad && runsEnterScript)
        {
            back->posX = front->posX;
            back->posY = front->posY;
            back->posZ = front->posZ;

            bros_join(1);
        }

        if ((newRoom || fromSave) && cameraFollows)
            camera_jump_to_entry(cameraTarget, 1);
        else
            map->jump_to(scrollX, scrollY);

        iconsX = 174;
        iconsY = 0;

        if (newRoom || fromSave)
        {
            if (newRoom)
            {
                marioButton = *((struct Bro *)entries[0])->button;
                luigiButton = *((struct Bro *)entries[1])->button;
            }

            switch (pairMove)
            {
            case PAIR_MOVE_NONE:
                break;

            case PAIR_MOVE_WATER:
            {
                u32 shots = waterShots;

                bros_set_pair_move(pairMove, 0);
                waterShots = shots;
                break;
            }

            case PAIR_MOVE_MINI:
            case PAIR_MOVE_UNDERGROUND:
            case PAIR_MOVE_BARREL:
                bros_set_pair_move(pairMove, 0);

                if (marioButton.actionSet == ACTIONS_BARREL_RIDE)
                {
                    front->set_sprite(BRO_SPRITE_BARREL);
                    drawnInFront = 2;
                    orderSwitched = 0;

                    back->posX = front->posX;
                    back->posY = front->posY;
                    back->posZ = front->posZ;
                    back->zOffset = front->zOffset + 23 * ONE_PIXEL;

                    back->action = front->action = BRO_BARREL_RIDE;
                    back->busy = front->busy = 1;
                    back->joined = front->joined = 1;
                    back->hasShadow = 0;
                }
                break;

            case PAIR_MOVE_SURF:
                back->button->actionSet = front->button->actionSet = ACTIONS_SURF;

                back->action = front->action = BRO_SURF;
                back->joined = front->joined = 1;
                back->airborne = front->airborne = 1;
                back->blockedByOpenTop = front->blockedByOpenTop = 0;
                back->state = front->state = OBJ_STATE_PLAY;
                turnSpeed = 0;
                back->heading = front->heading;
                back->dir = front->dir;

                back->set_sprite(BRO_SPRITE_MARIO_SURF);
                front->set_sprite(BRO_SPRITE_LUIGI_BOARD);
                front->posZ = front->zOffset = back->posZ = back->zOffset = 0;
                drawnInFront = 2;
                break;
            }

            if (newRoom)
            {
                *((struct Bro *)entries[0])->button = marioButton;
                *((struct Bro *)entries[1])->button = luigiButton;
            }
        }
        else if (resetsAction)
        {
            pairMove = PAIR_MOVE_NONE;
            front->reset_jump();
            if (front->zOffset > 0)
                front->zOffset = 0;

            if (together)
            {
                back->reset_jump();
                if (back->zOffset > 0)
                    back->zOffset = 0;
            }

            bros_set_pair_move(PAIR_MOVE_NONE, 0);
            front->sync_facing(1);
            if (together)
            {
                back->posZ = front->posZ;
                back->zOffset = front->zOffset;

                if (back->start_straight_move(MOVE_BY_SPEED, 0, front->posX / ONE_PIXEL,
                                              front->posY / ONE_PIXEL, front->posZ / ONE_PIXEL, walkSpeed))
                {
                    while (unit_distance(back, front) > ONE_CELL || bro_is_stuck(back))
                    {
                        back->step_move(entries);
                        if (!back->move_running())
                            break;
                    }

                    back->end_move();
                }

                back->prev.posX = back->posX;
                back->prev.posY = back->posY;
                back->prev.posZ = back->posZ;
                back->prev.zOffset = back->zOffset;
                back->sync_facing(1);
            }

            resetsAction = 0;
        }

        reset_vblank_handlers();
        map->resume();
        fader->resume();
        if (!tornDown)
        {
            struct FieldScript *runner = this->script;
            u32 script;

            if (runsEnterScript)
            {
                script = enterScript;
                if (script == 0)
                    script = (zoneTable->enterScript[3] << 24) | (zoneTable->enterScript[2] << 16) |
                             (zoneTable->enterScript[1] << 8) | zoneTable->enterScript[0];
            }
            else
            {
                script = gRoomDefaultScript;
            }

            runner->start_room(script);
        }
        else
        {
            tornDown = 0;
        }

        for (i = 0; i < entryCount; i++)
        {
            struct Enemy *e = (struct Enemy *)entries[i];

            e->map = map;
            if (e->type == FIELD_OBJ_ENEMY && e->body != NULL)
                e->body->map = map;

            if (newRoom || fromSave || firstLoad)
            {
                entries[i]->settle_on_tiles(1);
            }
        }

        for (j = 0; j < ROOM_SHOTS; j++)
            this->shots[j]->map = map;

        if (pairMove == PAIR_MOVE_SURF)
            front->cellX = front->cellY = back->cellX = back->cellY = -1;

        if (startsBattle)
        {
            music_resume(0, -1, 16);
        }
        else if (newRoom || fromSave || firstLoad)
        {
            switch (enterMusic)
            {
            case 0:
                music_stop(0);
                break;
            case ENTER_MUSIC_IF_OTHER:
                if (music_is_playing(0) && area->music == music_current_song(0))
                    break;
            case ENTER_MUSIC_OF_ROOM:
                music_play(0, area->music, 0);
                break;
            default:
                music_play(0, enterMusic, -1);
                break;
            case ENTER_MUSIC_UNCHANGED:
                break;
            }

            if (enterMusic != 0)
                music_set_volume(0, FULL_VOLUME, 16);
        }

        firstLoad = 0;
        runsEnterScript = 0;
        fadedOut = 0;
        buttons[0].key = leader == LEADER_MARIO ? A_BUTTON : B_BUTTON;
        buttons[0].switchKey = leader == LEADER_MARIO ? R_BUTTON : L_BUTTON;

        bro_load_button_icon(front);
        if (front->button->prevBlocked)
        {
            dma_copy_or_queue(gfx->tiles[4]->dst + 136 * TILE_SIZE_4BPP, OBJ_TILES(126 + front->index * 32),
                              4 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
        }

        buttons[1].key = leader == LEADER_MARIO ? B_BUTTON : A_BUTTON;
        buttons[1].switchKey = leader == LEADER_MARIO ? L_BUTTON : R_BUTTON;

        bro_load_button_icon(back);
        if (back->button->prevBlocked)
        {
            dma_copy_or_queue(gfx->tiles[4]->dst + 136 * TILE_SIZE_4BPP, OBJ_TILES(126 + back->index * 32),
                              4 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
        }

        state = ROOM_RUN;
        if (phase != ROOM_BROS_JOIN)
            phase = ROOM_IDLE;
        if (startsBattle && together)
            bros_line_up(0);

        set_hammer_color();
        if (suspended)
        {
            if (menuId != NO_MENU)
                music_set_volume(0, FULL_VOLUME, 8);
            state = ROOM_FADE_IN;
        }
        else
        {
            this->script->resume();
            sideScript->resume();
            state = ROOM_RUN;
        }

        startsBattle = 0;

        opensSaveMenu = 0;
        opensMap = 0;
        opensShop = 0;
        gameOver = 0;
        menuId = NO_MENU;

        restart_waves();
        gbplayer_link_open();
        gUnpackTask = NULL;
        gRunningScreen = SCREEN_ROOM;
        break;

    case ROOM_FADE_IN:
        start_fade(FADE_IN, 8, RGB_BLACK, ALL_PALETTES, ALL_PALETTES);
        this->script->resume();
        sideScript->resume();
        if (scrollsBack)
        {
            s32 top;

            if (front->linkIndex != -1)
            {
                top = entries[front->linkIndex]->posZ + entries[front->linkIndex]->zOffset;
            }
            else
            {
                top = front->posZ;
            }

            start_scroll(1, 0, front->posX / ONE_PIXEL - SCREEN_WIDTH / 2,
                         (front->posY - top) / ONE_PIXEL -
                             (front->jumpFrame != -1 ? followBottom : jumpFollowBottom),
                         0xC00);
            battleScrolling = 1;
        }

        state = ROOM_RUN;

    case ROOM_RUN:
        update();
        break;
    }
}

/* One frame of a room that is loaded: opens the screen that was asked for, goes on with what the room is
 * doing (Room.phase), lets the bros and the objects move, then moves the camera and places all sprites. */
void Room::update()
{
    struct FieldObj **parts; /* walks obj->entries or a slice of it */
    struct FieldObj *support;
    s32 prio;
    struct WaterShot **shot;
    struct RoomZone *zone;
    s32 i;

    if (minigame != NO_MINIGAME)
    {
        start_minigame();
        return;
    }

    if (startsBattle)
    {
        start_battle();
        return;
    }

    if (menuId != NO_MENU)
    {
        open_menu();
        return;
    }

    if (opensSaveMenu)
    {
        open_save_menu();
        return;
    }

    if (opensMap)
    {
        open_map();
        return;
    }

    if (opensShop)
    {
        open_shop();
        return;
    }

    if (gameOver)
    {
        start_game_over();
        return;
    }

    if (startsEnding)
    {
        start_ending();
        return;
    }

    if (messageDelay > 0)
    {
        messageDelay--;
        if (phase >= ROOM_ENTER && phase <= ROOM_FILL_WATER && messageDelay == 0)
            messageDue = 1;
    }

    prevFlying = flying;

    if (!inTransition && battleScrolling)
    {
        step_scroll();
        battleScrolling = is_scrolling();
    }

    switch (phase)
    {
    case ROOM_IDLE:
        break;

    case ROOM_ENTER:
        if (fade_running())
            break;
        if (entering)
            break;

        phase = ROOM_PLAY;
        suspended = 0;
        noContacts = 0;
        break;

    case ROOM_PLAY:
        if (restoresColour9 && !fade_running())
        {
            BG_PALETTE(15)[9] = savedColour9;
            restoresColour9 = 0;
            gSys.bgPalDirty |= 1 << 15;
        }

        key_sound_update();
        step_konami_code();
        if (!front->joined && test_keys(KEYS_SHOULDERS_PRESSED))
            bros_reset_buttons(3);
        if (changingPlaces || resumesPairMove)
            break;

        back_bro_check_button((u32)keys);
        front_bro_check_button((u32)keys);
        break;

    case ROOM_BROS_JOIN:
        back->step_move(entries);
        if (back->move_running())
            break;

        front->speedX = front->speedY = back->speedX = back->speedY = 0;
        front->moveStopsAtObjs = front->moveStopsAtTiles = back->moveStopsAtObjs = back->moveStopsAtTiles = 0;
        front->busy = back->busy = 0;
        back->moveSpeed = front->moveSpeed = front->walkSpeed;
        together = 1;

        bros_line_up(0);
        switch (pairMove)
        {
        case PAIR_MOVE_MINI:
            if (back->index == 0)
            {
                resumesPairMove = 1;
                bros_start_resize();
            }
            break;

        case PAIR_MOVE_UNDERGROUND:
            if (back->index == 1)
            {
                resumesPairMove = 1;
                bro_dig_out(back);
            }
            break;

        case PAIR_MOVE_BARREL:
            if (back->index == 1)
            {
                resumesPairMove = 1;
                bro_break_barrel(back);
                front->busy = 1;
            }
            break;
        }

        phase = ROOM_PLAY;
        suspended = 0;
        break;

    case ROOM_SWITCH_LEADER:
        step_scroll();
        if (is_scrolling())
            break;

        if (back->button->savedPosB[0] != -1)
        {
            back->button->listPos[0] = back->button->savedPosB[0];
            back->button->savedPosB[0] = -1;
        }

        front->button->savedPosB[0] = front->button->listPos[0];
        front->button->listPos[0] = 0;
        if (cameraTarget == leader)
            cameraTarget ^= 1;

        leader ^= 1;
        gFieldScript->vars[FIELD_VAR_LEAD_HERO - 16] = leader;
        gFieldScript->vars[FIELD_VAR_CAMERA_TARGET - 16] = cameraTarget;

        front = (struct Bro *)entries[leader];
        back = (struct Bro *)entries[leader ^ 1];
        front->leads = 1;
        back->leads = 0;
        front->button->key = A_BUTTON;
        front->button->switchKey = R_BUTTON;
        back->button->key = B_BUTTON;
        back->button->switchKey = L_BUTTON;

        front->busy = 0;
        back->busy = 0;
        bro_update_button(front, 0, 0);
        bro_update_button(back, 0, 0);

        zone = zones[0];
        zones[0] = zones[1];
        zones[1] = zone;

        phase = ROOM_PLAY;
        suspended = 0;
        break;

    case ROOM_FILL_WATER:
        if (--timer > 0)
            break;

        bros_set_pair_move(PAIR_MOVE_WATER, 0);
        front->busy = 0;
        back->busy = 0;
        phase = ROOM_PLAY;
        break;

    case ROOM_LEAVE_6:
    case ROOM_CHANGE_ROOM:
    case ROOM_CHANGE_ROOM_SURFING:
    case ROOM_UNLOAD:
    case ROOM_MENU:
    case ROOM_SAVE_MENU:
    case ROOM_MAP:
    case ROOM_SHOP:
    case ROOM_GAME_OVER:
    case ROOM_ENDING:
    case ROOM_SWITCH_ROOM:
        if (!fadedOut)
        {
            if (fade_running())
                break;

            set_vblank_handler(NULL, 0);
            DmaStop(0);
            fadedOut = 1;
            break;
        }

        switch (phase)
        {
        case ROOM_CHANGE_ROOM:
        case ROOM_CHANGE_ROOM_SURFING:
            if (pairMove == PAIR_MOVE_SURF && phase != ROOM_CHANGE_ROOM_SURFING)
            {
                exitDir = front->dir;
                exitHeading = front->heading;
            }

            front->busy = 0;
            take_exit();
            cameSurfing = phase == ROOM_CHANGE_ROOM_SURFING;
            break;

        case ROOM_UNLOAD:
            request_minigame(0);
            start_minigame();
            suspended = 1;
            break;

        case ROOM_MENU:
            request_menu(-1);
            open_menu();
            suspended = 1;
            break;

        case ROOM_SAVE_MENU:
            request_save_menu();
            open_save_menu();
            suspended = 1;
            break;

        case ROOM_MAP:
            request_map();
            open_map();
            suspended = 1;
            break;

        case ROOM_SHOP:
            request_shop(0, 0);
            open_shop();
            suspended = 1;
            break;

        case ROOM_GAME_OVER:
            request_game_over();
            start_game_over();
            return;

        case ROOM_ENDING:
            request_ending();
            start_ending();
            return;

        case ROOM_SWITCH_ROOM:

            bro_update_button(front, 0, 0);
            bro_update_button(back, 0, 0);
            leader ^= 1;
            gFieldScript->vars[FIELD_VAR_LEAD_HERO - 16] = leader;

            back = (struct Bro *)entries[leader ^ 1];
            u16 leftRoom = leftBroRoom;
            u8 dir = leftBroDir;
            s32 x = leftBroX;
            s32 y = leftBroY;
            s32 z = leftBroZ;
            s32 zOffset = leftBroZOffset;

            leftBro = leader ^ 1;
            leftBroRoom = room;
            leftBroDir = back->dir;
            leftBroX = back->posX;
            leftBroY = back->posY;
            leftBroZ = back->posZ;
            leftBroZOffset = back->zOffset;
            front->busy = 0;
            back->busy = 0;

            change_room(leftRoom, 0, dir, x, y, z + zOffset, 0, 0, -1, true);
            front->leads = 1;
            back->leads = 0;
            break;
        }

        phase = ROOM_IDLE;
        return;

    case ROOM_BATTLE:
        if (fadedOut)
            break;

        step_battle_transition();
        if (in_transition())
            break;

        fadedOut = 1;
        if (!transitionToBattle)
            break;

        set_battle(touchedBattleId, battleEntry, battleBody != 0, battleStart, -1, -1, 0, 0, 0, battleBro);
        start_battle();
        phase = ROOM_IDLE;
        return;
    }

    bros_update_exhausted();
    slide_buttons();
    if (phase == ROOM_PLAY)
    {
        if (test_keys(KEYS_CHANGE_PLACES) && !changingPlaces && front->jumpFrame == -1 &&
            back->jumpFrame == -1 && front->action <= ACTION_WALK && back->action <= ACTION_WALK)
        {
            if (maySwitch)
            {
                if (together)
                {
                    if (front->compare_depth(back) == 0)
                    {
                        play_sound(leader == LEADER_MARIO ? 0x1B : 9, -1);
                        bros_change_places(0);
                    }
                }
                else
                {
                    if (leftBro == NO_BRO_LEFT)
                    {
                        play_sound(leader == LEADER_MARIO ? 0x1B : 9, -1);
                    }
                    else if (back->button->savedPosB[0] != -1)
                    {
                        back->button->listPos[0] = back->button->savedPosB[0];
                        back->button->savedPosB[0] = -1;
                    }

                    switch_bro(0);
                    if (leftBro != NO_BRO_LEFT)
                    {
                        front->button->savedPosB[0] = front->button->listPos[0];
                        front->button->listPos[0] = 0;
                    }
                }
            }
            else
            {
                play_buzzer();
            }
        }

        if (test_keys(KEYS_MENU) && test_flag(gGameVars->roomFlags, NULL, FLAG_MENU_ON))
        {
            if (!inAction)
            {
                start_fade(FADE_OUT, 8, RGB_BLACK, ALL_PALETTES, ALL_PALETTES);
                play_sound(SOUND_OPEN_MENU, -1);
                phase = ROOM_MENU;
            }
            else
            {
                play_buzzer();
            }
        }
    }

    if (!inTransition || gfxState < 0)
    {
        parts = entries;
        s32 j = entryCount;

        for (; j != 0; j--, parts++)
        {
            if (*parts != NULL)
            {
                (*parts)->clear_contacts();
                (*parts)->step_blink();
            }
        }

        if (blockStart != 0)
        {
            struct FieldObj **list = &entries[blockStart];
            s32 j = blockCount;

            for (; j != 0; j--, list++)
            {
                if (!(*list)->disabled)
                    ((struct Block *)(*list))->step_anim(runCount);
            }
        }

        if (walkerStart != 0)
        {
            s32 j;

            parts = &entries[walkerStart];
            j = walkerCount;
            for (; j != 0; j--, parts++)
            {
                if (!(*parts)->jumpRuns)
                    (*parts)->step_jump();
            }
        }

        if (changingPlaces)
            bros_step_change_places();
        if (!battleScrolling)
        {
            if (inTransition)
                bros_step_battle_start();
            else if (front->joined)
                bros_update();
            else
                bros_step_walking();
        }

        bros_check_buttons();
        front->update_doing(pairMove);
        back->update_doing(pairMove);
        if (enemyCount != 0)
        {
            struct FieldObj **list = &entries[enemyStart];
            s32 j = enemyCount;

            for (; j != 0; j--, list++)
                ((struct Enemy *)(*list))->step_toss();
        }

        shot = shots;
        for (i = 0; i < ROOM_SHOTS; i++, shot++)
            (*shot)->step(entries, entryCount);
    }

    if (!inTransition || gfxState <= 0)
    {
        if (phase != ROOM_CHANGE_ROOM && phase != ROOM_CHANGE_ROOM_SURFING && cameraFollows && !scrollMode)
        {
            camera_update(cameraTarget);
        }

        camX = scrollX + shakeX;
        camY = scrollY + shakeY;

        if (camX < 0)
            camX = 0;
        else if (camX > mapWidth - SCREEN_WIDTH)
            camX = mapWidth - SCREEN_WIDTH;

        if (camY < 0)
            camY = 0;
        else if (camY > mapHeight - SCREEN_HEIGHT)
            camY = mapHeight - SCREEN_HEIGHT;

        parts = entries;

        if (!inTransition)
        {
            s32 j = entryCount;

            for (; j != 0; j--, parts++)
            {
                (*parts)->place_sprite(camX, camY, entries);
                (*parts)->refresh_motion(0);
                (*parts)->update_priority();
            }
        }
        else
        {
            s32 j = entryCount;

            for (; j != 0; j--, parts++)
            {
                (*parts)->place_sprite(camX, camY, entries);
                (*parts)->update_priority();
            }
        }

        s32 j;

        shot = shots;
        j = ROOM_SHOTS;
        for (; j != 0; j--, shot++)
        {
            (*shot)->place_sprite(camX, camY);
            (*shot)->update_priority();
        }
    }

    if (!inTransition || gfxState < 0)
    {
        if (together && front->posY == back->posY)
        {
            if (drawnInFront == 1)
                front->sprite->depth--;
            else if (drawnInFront == 2)
                back->sprite->depth--;
        }

        if (front->standingOn != -1)
        {
            support = entries[front->standingOn];
            prio = support->sprite->prio1 > support->sprite->prio0 ? support->sprite->prio0
                                                                   : support->sprite->prio1;

            /* A bro on top of an object is drawn in front of it, and so is what is attached to him. */
            if (prio < front->sprite->prio0)
                front->sprite->prio0 = prio;
            if (prio < front->sprite->prio1)
                front->sprite->prio1 = prio;

            /* A bro on top of an object is drawn in front of it, and so is what is attached to him. */
            if (prio < front->attached->prio0)
                front->attached->prio0 = prio;
            if (prio < front->attached->prio1)
                front->attached->prio1 = prio;

            if (front->sprite->depth >= support->sprite->depth)
                front->sprite->depth = support->sprite->depth - 1;
            if (front->attached->depth >= support->sprite->depth)
                front->attached->depth = support->sprite->depth - 1;
        }

        if (back->standingOn != -1)
        {
            support = entries[back->standingOn];
            prio = support->sprite->prio1 > support->sprite->prio0 ? support->sprite->prio0
                                                                   : support->sprite->prio1;

            /* A bro on top of an object is drawn in front of it, and so is what is attached to him. */
            if (prio < back->sprite->prio0)
                back->sprite->prio0 = prio;
            if (prio < back->sprite->prio1)
                back->sprite->prio1 = prio;

            /* A bro on top of an object is drawn in front of it, and so is what is attached to him. */
            if (prio < back->attached->prio0)
                back->attached->prio0 = prio;
            if (prio < back->attached->prio1)
                back->attached->prio1 = prio;

            if (back->sprite->depth >= support->sprite->depth)
                back->sprite->depth = support->sprite->depth - 1;
            if (back->attached->depth >= support->sprite->depth)
                back->attached->depth = support->sprite->depth - 1;
        }

        if (front->posY / ONE_PIXEL < back->posY / ONE_PIXEL ||
            (front->posY / ONE_PIXEL == back->posY / ONE_PIXEL && drawnInFront == 2))
        {
            front->sort_among(entries, entryCount);
            back->sort_among(entries, entryCount);
        }
        else
        {
            back->sort_among(entries, entryCount);

            struct FieldObj **list = entries;

            front->sort_among(pairMove == PAIR_MOVE_UNDERGROUND ? list + 1 : list,
                              pairMove == PAIR_MOVE_UNDERGROUND ? entryCount - 1 : entryCount);
        }

        place_popups();
        sprites_step_anims();
        if (front->sides || front->contact)
            contactKeys = keys->held;
    }

    map->aim_camera(camX, camY);
    if (messageDue)
    {
        u8 *text = gfx->message;

        field_script_show_window((u32)script, !messageAtBottom ? 4 : 116, text, 0);
        messageDue = 0;
    }
}

static void run_vblank_handlers(void)
{
    s32 i;

    for (i = 0; i < 2; i++)
    {
        if (gVBlankHandlers[i] != NULL)
            gVBlankHandlers[i]();
    }
}

static void reset_vblank_handlers(void)
{
    void (*frameHandler)(void) = run_vblank_handlers;
    void (**slots)(void) = gVBlankHandlers;
    s32 i;

    for (i = 0; i < 2; i++)
        slots[i] = NULL;

    set_irq_callback(IRQ_SLOT_VBLANK, frameHandler);
}

/* Has `handler` called at each vertical blank (NULL: nothing any more). There are two slots. */
void set_vblank_handler(void (*handler)(void), u32 slot)
{
    if (gVBlankHandlers[slot] != handler)
    {
        REG_IME = 0;
        gVBlankHandlers[slot] = handler;
        REG_IME = 1;
    }
}

/* The sound for a button that does nothing now. */
void Room::play_buzzer()
{
    play_sound(SOUND_BUZZER, -1);
}

/* Takes a copy of the game's variables and of the room's flags that go with them. BUG: it copies four bytes
 * too many, past the end of the block. */
void Room::save_backup()
{
    CpuCopy32(gGameVars, backup->vars, sizeof(struct RoomBackup));
    backup->maySwitch = maySwitch;
    backup->playerSteers = playerSteers;
    backup->leader = leader;
    backup->joinsOnTouch = joinsOnTouch;
    backup->together = together;
    backup->switching = switching;
    backup->joinsOnLeave = joinsOnLeave;
    backup->taken = 1;
}

/* Goes back to the copy Room::save_backup took. */
void Room::restore_backup()
{
    CpuCopy32(backup->vars, gGameVars, sizeof(struct RoomBackup));
    maySwitch = backup->maySwitch;
    playerSteers = backup->playerSteers;
    leader = backup->leader;
    joinsOnTouch = backup->joinsOnTouch;
    together = backup->together;
    switching = backup->switching;
    joinsOnLeave = backup->joinsOnLeave;
    backup->taken = 0;
}

/* Lets every person, sign and enemy look at what it touches: the bros first, as far as they can be touched
 * in the state they are in, then the other objects. Broken barrels and rocks vanish. */
void Room::step_contacts()
{
    s32 first;
    struct FieldObj **slot;

    if (charStart != 0)
    {
        u32 remaining;

        slot = &entries[charStart];
        for (remaining = charCount; remaining != 0; remaining--)
        {
            if (!changingPlaces)
            {
                if (pairMove != PAIR_MOVE_UNDERGROUND)
                    (*slot)->resolve_contacts(&entries[leader], 1, 0);
                if (!together || pairMove == PAIR_MOVE_UNDERGROUND)
                {
                    (*slot)->resolve_contacts(&entries[leader ^ 1], 1, 0);
                }
            }

            (*slot)->resolve_contacts(&entries[2], entryCount - 2, 0);
            slot++;
        }
    }

    if (boardStart != 0)
    {
        struct FieldObj **slot = &entries[boardStart];
        u32 remaining = boardCount;

        while (remaining != 0)
        {
            u32 sel;
            u32 count;

            if (pairMove == PAIR_MOVE_UNDERGROUND)
            {
                (*slot)->resolve_contacts(entries, 1, 0);
                sel = 2;
                count = entryCount - 2;
            }
            else
            {
                sel = 0;
                count = entryCount;
            }

            (*slot)->resolve_contacts(&entries[sel], count, 0);
            remaining--;
            slot++;
        }
    }

    if (enemyStart != 0)
    {
        struct FieldObj **slot = &entries[enemyStart];
        u32 remaining = enemyCount;

        while (remaining != 0)
        {
            u32 sel;
            u32 count;

            if (pairMove == PAIR_MOVE_BARREL)
            {
                sel = 1;
                count = entryCount - 1;
            }
            else
            {
                sel = 2;
                count = entryCount - 2;
            }

            (*slot)->resolve_contacts(&entries[sel], count, 0);
            ((struct Enemy *)(*slot))->end_blink();
            remaining--;
            slot++;
        }
    }

    if (barrelStart != 0)
        first = barrelStart;
    else if (rockStart != 0)
        first = rockStart;
    else
        first = 0;

    if (first > 0)
    {
        u32 remaining;

        slot = &entries[first];
        remaining = barrelCount + rockCount;
        while (remaining != 0)
        {
            struct FieldObj *e = *slot;

            if (e->sprite->anim == ANIM_BREAKS && e->sprite->animDone)
            {
                e->set_visible(0);
                (*slot)->state = 0;
                sprite_set_anim((*slot)->sprite, 0, 0, NULL, 0);
                (*slot)->sprite->endMode = ANIM_LOOP;
                (*slot)->sprite->animDone = 0;
            }

            remaining--;
            slot++;
        }
    }
}

/* Moves everything in the room but the bros, from the first object of any kind on. */
void Room::step_entries()
{
    s32 first;
    u32 remaining;
    struct FieldObj **slot;

    if (charStart != 0)
        first = charStart;
    else if (boardStart != 0)
        first = boardStart;
    else if (enemyStart != 0)
        first = enemyStart;
    else if (barrelStart != 0)
        first = barrelStart;
    else if (rockStart != 0)
        first = rockStart;
    else if (blockStart != 0)
        first = blockStart;
    else
        first = 0;

    if (first > 0)
    {
        slot = &entries[first];
        remaining = entryCount - first;
        while (remaining != 0)
        {
            (*slot)->check_move_end();
            (*slot)->stop_at_tiles();
            (*slot)->update_depth(entries, 0);
            (*slot)->update_action();
            remaining--;
            slot++;
        }
    }
}

/* Which bros' boxes overlap that of object `idx`: bit 0 for Mario, bit 1 for Luigi. */
u32 Room::bros_touching(u32 idx)
{
    struct FieldObj *subject;
    struct FieldObj *other;
    u8 mask;
    s32 k;
    s32 leftS;
    s32 yS;
    s32 depthS;
    s32 leftO;
    s32 yO;
    s32 depthO;
    s32 lo;
    s32 hi;
    u32 fullO;

    subject = entries[idx];
    mask = 0;
    leftS = subject->posX - (subject->boxWidth >> 1);
    yS = subject->posY + subject->boxOfsY;
    depthS = subject->posZ;

    if (subject->zOffset > 0 || (subject->zOffset < 0 && subject->prev.zOffset < 0))
        depthS += subject->zOffset;
    for (k = 0; k < 2; k++)
    {
        other = entries[k];
        fullO = other->boxWidth;

        leftO = other->posX - (fullO >> 1);
        if (leftO < leftS)
        {
            hi = leftO + fullO;
            lo = leftS;
        }
        else
        {
            hi = subject->boxWidth + leftS;
            lo = leftO;
        }

        if (hi - lo <= 0)
            continue;

        yO = other->posY + other->boxOfsY;
        if (yO > yS)
            hi = yS - (yO - other->boxDepth);
        else
            hi = yO - (yS - subject->boxDepth);

        if (hi <= 0)
            continue;

        depthO = other->posZ;
        yO = other->zOffset;

        if (yO > 0 || (yO < 0 && other->prev.zOffset < 0))
            depthO += yO;
        if (depthO <= depthS)
            hi = depthO + other->boxHeight - depthS;
        else
            hi = depthS + subject->boxHeight - depthO;

        if (hi < 0)
            continue;
        mask |= 1 << k;
    }

    return mask;
}

/* Whether the player asks for something (enum RoomKeys). */
bool Room::test_keys(u32 which)
{
    if (phase <= ROOM_ENTER)
        return false;
    if (which > KEYS_SHOULDERS_HELD)
        return false;

    switch (which)
    {
    case KEYS_FRONT_BUTTON:
    {
        struct KeyRecord *keys = this->keys;

        if ((keys->held & (L_BUTTON | R_BUTTON)) == 0)
        {
            struct BroButtonState *bro = front->button;

            if (keys->pressed & bro->key)
                return true;
        }
        break;
    }

    case KEYS_BACK_BUTTON:
    {
        struct KeyRecord *keys = this->keys;

        if ((keys->held & (L_BUTTON | R_BUTTON)) == 0)
        {
            struct BroButtonState *bro = back->button;

            if (keys->pressed & bro->key)
                return true;
        }
        break;
    }

    case KEYS_FRONT_SWITCH:
    {
        struct KeyRecord *keys = this->keys;
        struct BroButtonState *bro = back->button;

        if (keys->held & bro->switchKey)
            break;

        bro = front->button;
        if (keys->pressed & bro->switchKey)
            return true;
        break;
    }

    case KEYS_BACK_SWITCH:
    {
        struct KeyRecord *keys = this->keys;
        struct BroButtonState *bro = front->button;

        if (keys->held & bro->switchKey)
            break;

        bro = back->button;
        if (keys->pressed & bro->switchKey)
            return true;
        break;
    }

    case KEYS_CHANGE_PLACES:
        if (this->keys->pressed & START_BUTTON)
            return true;
        break;

    case KEYS_MENU:
        if ((this->keys->held & (L_BUTTON | R_BUTTON)) == 0 && this->keys->pressed == SELECT_BUTTON)
            return true;
        break;

    case KEYS_SHOULDERS_PRESSED:
        /* pressed R with L held */
        if ((this->keys->held & L_BUTTON) && (this->keys->pressed & R_BUTTON))
            return true;

        /* pressed L with R held */
        if ((this->keys->held & R_BUTTON) && (this->keys->pressed & L_BUTTON))
            return true;
        break;

    case KEYS_SHOULDERS_HELD:
        if ((gSys.keys[0].held & (L_BUTTON | R_BUTTON)) == (L_BUTTON | R_BUTTON))
            return true;
        break;
    }

    return false;
}

/* Follows the Konami code: up to half a second between the keys, then it starts over. Returns 1 when it is
 * complete; nothing in the game uses that. */
bool Room::step_konami_code()
{
    if (gSys.keys[0].pressed != 0)
    {
        if (gSys.keys[0].pressed == gKonamiCodeKeys[konamiPos])
        {
            konamiPos++;
            if (konamiPos == sizeof(gKonamiCodeKeys) / sizeof(gKonamiCodeKeys[0]))
            {
                konamiPos = 0;
                konamiTimer = -1;
                return true;
            }

            konamiTimer = 30;
        }
        else
        {
            konamiPos = 0;
            konamiTimer = -1;
        }
    }

    konamiTimer--;
    if (konamiTimer <= 0)
    {
        konamiPos = 0;
        konamiTimer = -1;
    }

    return false;
}

/* Writes what the save file keeps of the room: how the bros act together, and where each of them is. */
void Room::write_save()
{
    struct SaveRoom *saved = &gSaveFile->slots[gSaveSlotCtl.bits.slot].data.room;
    struct SaveBro *lead;
    struct SaveBro *partner;

    saved->cameraFollows = cameraFollows;
    saved->maySwitch = maySwitch;
    saved->playerSteers = playerSteers;
    saved->leader = leader;
    saved->joinsOnTouch = joinsOnTouch;
    saved->together = together;

    saved->waterShots = waterShots;
    saved->pairMove = pairMove;
    saved->cameraTarget = cameraTarget;
    saved->switching = switching;
    saved->joinsOnLeave = joinsOnLeave;
    saved->keyMask = gKeySoundMask;

    lead = &saved->bros[leader];
    lead->room = room;
    lead->dir = front->dir;
    lead->x = front->posX / ONE_PIXEL;
    lead->y = front->posY / ONE_PIXEL;
    lead->z = front->posZ / ONE_PIXEL;
    lead->zOffset = front->zOffset / ONE_PIXEL;

    partner = &saved->bros[leader ^ 1];

    if (leftBro == NO_BRO_LEFT)
    {
        partner->room = room;
        partner->dir = back->dir;
        partner->x = back->posX / ONE_PIXEL;
        partner->y = back->posY / ONE_PIXEL;
        partner->z = back->posZ / ONE_PIXEL;
        partner->zOffset = back->zOffset / ONE_PIXEL;
    }
    else
    {
        s32 dir;

        partner->room = leftBroRoom;
        dir = leftBroDir;
        ((s8 *)partner)[2] = (((s8 *)partner)[2] & ~7) | dir;
        partner->x = leftBroX / ONE_PIXEL;
        partner->y = leftBroY / ONE_PIXEL;
        partner->z = leftBroZ / ONE_PIXEL;
        partner->zOffset = leftBroZOffset / ONE_PIXEL;
    }
}

/* The number of the bean spot the bro stands on, with 0x80 added if he is only near it, or -1. Mario finds
 * only the hidden ones. */
u32 Room::find_bean_spot(struct FieldObj *entry)
{
    struct BeanSpot *spot;
    s32 i;
    s16 x;
    s16 y;
    s16 tileZ;
    s32 left;
    s32 right;
    s32 top;
    s32 bottom;

    if (beanSpotCount != 0)
    {
        spot = beanSpots;
        x = entry->posX / ONE_PIXEL;
        y = entry->posY / ONE_PIXEL;
        tileZ = entry->posZ / (8 * ONE_PIXEL);

        for (i = 0; i < beanSpotCount; spot++, i++)
        {
            if (spot->dug)
                continue;
            if (entry->zOffset != 0)
                continue;
            if (tileZ != spot->tileZ)
                continue;
            if (entry->index != 1 && !spot->hidden)
                continue;

            left = spot->tileX * 16;
            right = left + 15;
            top = spot->tileY * 16;
            bottom = top + 15;
            left += 4;
            right -= 4;
            top += 7;
            if (x >= left && x <= right && y >= top && y <= bottom)
                return i;

            left -= 8;
            right += 8;
            top -= 8;
            bottom += 8;
            if (x >= left && x <= right && y >= top && y <= bottom)
                return i | BEAN_SPOT_NEAR;
        }
    }

    return -1;
}

/* Shows what comes out of a block or the ground (enum DropKind) rising from a place in the room. If all
 * popups are in use, the one that is furthest on is replaced. */
void Room::show_popup(s32 x, s32 y, s32 z, s32 h, s32 drop, bool unused, bool sound)
{
    struct RoomPopup *slot;
    s32 i;
    s32 furthest;
    s32 picture;

    if (drop == DROP_NOTHING)
        return;

    slot = NULL;
    picture = drop - 1;

    for (i = 0; i < ROOM_POPUPS; i++)
    {
        if (gfx->popups[i].sprite->hidden)
        {
            slot = &gfx->popups[i];
            break;
        }
    }

    if (slot == NULL)
    {
        furthest = -1;
        for (i = 0; i < ROOM_POPUPS; i++)
        {
            if (gfx->popups[i].sprite->frame > furthest)
            {
                slot = &gfx->popups[i];
                furthest = gfx->popups[i].sprite->frame;
            }
        }
    }

    x = x / ONE_PIXEL;
    y = (y - z - h) / ONE_PIXEL;
    sprite_set_anim(slot->sprite, picture, 0, NULL, 0);
    sprite_enlist(slot->sprite);
    slot->sprite->endMode = ANIM_VANISH;
    slot->sprite->depth = 2048 - y;
    slot->sprite->prio0 = 1;
    slot->x = x;
    slot->y = y;

    if (sound)
        play_sound(gPopupSounds[drop], -1);
}

/* What a message in the room starts with: the box is at the top (TEXT_CODE_PLACE), and three commands for the
 * printer */
static const char *sItemMessageStart = "\xFF\x0B\x01\xFF\x35\xFF\x41\xFF\x25";

/* Writes the message that names an item from a block and shows it in a moment. Coins
 * have none. */
void Room::build_item_message(u32 unused, u32 kind, u32 id, u32 flag)
{
    u8 *name = NULL;
    u8 *dst;
    const char *prefix;
    u32 offset;
    u32 names;

    if (kind >= DROP_MUSHROOM && kind <= DROP_GREEN_PEPPER)
    {
        /* gItemTable[id].names[gSys.lang][0], which loads the address of the table before the offset */
        offset = id * sizeof(struct ItemEntry);
        names = gItemTable;
        names += 12;
        name = *(*(u8 ****)(offset + names))[gSys.lang];
    }
    else if ((s32)kind >= DROP_BEAN)
    {
        name = *(&gBeanTable->names)[id * 3][gSys.lang];
    }

    if (name != NULL)
    {
        script->clear_text_box();
        dst = gfx->message;
        prefix = sItemMessageStart;
        while (*prefix != 0)
            *dst++ = *prefix++;

        while (*name != 0)
            name++;

        name++;
        while (*name != 0)
            *dst++ = *name++;

        *dst++ = TEXT_COMMAND;
        *dst++ = TEXT_CODE_WAIT;
        *dst++ = 30;
        *dst++ = TEXT_COMMAND;
        *dst = TEXT_CODE_RETURN;
        dst[1] = 0;
        messageAtBottom = flag;
        messageDelay = 20;
    }
}

/* Loads the palettes of the room's objects, of the bros in the barrel or the water, and the shared ones. */
void Room::load_palettes(u16 id)
{
    u16 slotMask;
    u16 *palId;
    s32 i;

    palId = paletteList = (u16 *)room_objs_palettes(id, &paletteCount);
    for (i = 0; i < paletteCount; i++, palId++)
        obj_palettes_load(0, *palId, 0, 0, 0, &slotMask, -1);

    if (pairMove == PAIR_MOVE_BARREL)
        obj_palettes_load(0, PALETTES_BARREL, 0, 0, 0, &slotMask, 12);
    else if (pairMove == PAIR_MOVE_WATER)
        obj_palettes_load(0, PALETTES_WATER, 0, 0, 0, &slotMask, 12);

    obj_palettes_load(0, PALETTES_POPUPS, 0, 0, 0, &slotMask, 13);
    obj_palettes_load(0, PALETTES_SIGNS, 0, 0, 0, &slotMask, 14);
    obj_palettes_load(0, PALETTES_BUBBLES, 0, 0, 0, &slotMask, 15);
}

/* Creates the sprites of the popups and of all objects, the leading bro first. */
void Room::create_sprites(u16 def)
{
    s32 i;
    struct FieldObj *e;

    for (i = 0; i < ROOM_POPUPS; i++)
    {
        gfx->popups[i].sprite = sprite_new(0, SPRITE_POPUPS, 1, -1, -1, -1, -1);
        sprite_set_anim(gfx->popups[i].sprite, 0, -1, NULL, 0);
    }

    entries[leader]->create_sprite(spriteList, paletteList, fader);
    e = entries[leader ^ 1];
    if (e != NULL)
    {
        e->create_sprite(spriteList, paletteList, fader);
    }

    for (i = 2; i < entryCount; i++)
    {
        entries[i]->create_sprite(spriteList, paletteList, fader);
    }

    for (i = 0; i < ROOM_SHOTS; i++)
        shots[i]->create_sprite();
}

/* Makes the objects of object list `def`. The list has the objects of one type next to each other, so the
 * room notes where each type starts and how many it has. Entries 0 and 1 are the bros. A rock that was
 * broken before is not there any more. */
void Room::build_entries(u32 def)
{
    s32 index;
    s32 slot;
    u8 kind;
    u32 firstWalker;
    struct FieldObj *entry;

    room_objs_count(def, &entryCount);

    charStart = 0;
    charCount = 0;
    enemyStart = 0;
    enemyCount = 0;
    blockStart = 0;
    blockCount = 0;

    rockStart = 0;
    rockCount = 0;
    barrelStart = 0;
    barrelCount = 0;
    screenStart = 0;
    screenCount = 0;
    boardStart = 0;
    boardCount = 0;

    for (index = 0; index < entryCount; index++)
    {
        kind = room_objs_type(def, index);
        switch (kind)
        {
        case FIELD_OBJ_BRO:
            entry = new (1, "FPC", 1) Bro(def, index);

            if (underwater)
                entry->set_speeds(0x100, 0x100, 210, 13);
            else
                entry->set_speeds(0x200, 0x200, 0x52C, DEFAULT_GRAVITY);

            ((struct Bro *)entry)->button = &buttons[index];
            entries[index] = entry;

            break;

        case FIELD_OBJ_CHAR:
        {
            struct FieldObj *character = new (1, "FCHR", 1) FieldObj(def, index);

            entries[index] = character;

            if (charStart == 0)
                charStart = index;
            charCount++;
            break;
        }

        case FIELD_OBJ_BOARD:
        {
            struct FieldObj *board = new (1, "FBRD", 1) FieldObj(def, index);

            entries[index] = board;

            if (boardStart == 0)
                boardStart = index;
            boardCount++;
            break;
        }

        case FIELD_OBJ_ENEMY:
        {
            struct Enemy *enemy = new (1, "FMON", 1) Enemy(def, index);

            entries[index] = enemy;

            if (enemy->body != NULL)
                enemy->body->index = index;
            if (enemyStart == 0)
                enemyStart = index;
            enemyCount++;
            break;
        }

        case FIELD_OBJ_BARREL:
        {
            struct FieldObj *barrel = new (1, "FBRL", 1) FieldObj(def, index);

            entries[index] = barrel;

            if (barrelStart == 0)
                barrelStart = index;
            barrelCount++;
            break;
        }

        case FIELD_OBJ_ROCK:
            entry = new (1, "FRCK", 1) FieldObj(def, index);
            if (test_flag(gGameVars->roomFlags, NULL, entry->defWord1.bits.flagId + 0x1160) == 1)
            {
                entry->active = 0;
                entry->visible = 0;
            }

            entry->stopsBuried = 1;
            entries[index] = entry;

            if (rockStart == 0)
                rockStart = index;
            rockCount++;
            break;

        case FIELD_OBJ_SCREEN:
        {
            struct OverlayObj *obj = new (1, "FSPL", 1) OverlayObj(def, index);

            entries[index] = obj;
            if (screenStart == 0)
                screenStart = index;
            screenCount++;
            break;
        }

        case FIELD_OBJ_BLOCK:
        {
            struct Block *block = new (1, "FBLK", 1) Block(def, index);

            entries[index] = block;
            if (blockStart == 0)
                blockStart = index;
            blockCount++;
            break;
        }

        default:
            entries[index] = NULL;
            break;
        }

        entries[index]->savedSolidToBros = entries[index]->solidToBros;
        entries[index]->animSpeed = 16 >> underwater;
        entries[index]->index = index;
    }

    ((struct Bro *)entries[leader])->leads = 1;
    firstWalker = charStart;
    if (firstWalker == 0)
    {
        firstWalker = boardStart;
        if (firstWalker == 0)
            firstWalker = enemyStart;
    }

    walkerStart = firstWalker;
    walkerCount = charCount + boardCount + enemyCount;

    for (slot = 0; slot < ROOM_SHOTS; slot++)
        shots[slot] = new (1, "FPSB", 1) WaterShot(slot);
}

/* Makes the blocks of the map and notes the places where beans are buried. The table starts with its entries
 * (8 bytes each); its address points behind them, to the number of entries, the number of the first one and
 * the way back to it. */
void Room::build_blocks()
{
    u8 *header;
    struct BlockDef *def;
    u16 blockId;
    s32 count;
    s32 i;
    u8 type;
    struct Block *item;
    u32 tag;

    header = blockTable;
    blockId = (header[2] << 8) | header[1];
    count = header[0];
    def = (struct BlockDef *)(header - ((header[4] << 8) | header[3]));
    beanSpotCount = 0;

    for (i = 0; i < count; i++, blockId++, def++)
    {
        type = def->kind;
        switch (type & ~BLOCK_HIDDEN)
        {
        case 0:
        case BLOCK_PER_BRO:
        case BLOCK_SECOND_LOOK:
            item = new (1, "SBLK", 1) Block(def, blockId, -1, -1);
            if ((type & BLOCK_HIDDEN) && item->hittable)
                item->visible = 0;

            item->index = entryCount;
            entries[entryCount] = item;
            if (blockStart == 0)
                blockStart = entryCount;

            blockCount++;
            entryCount++;
            break;

        case BEAN_SPOT:
        case BEAN_SPOT_HIDDEN:
            beanSpots[beanSpotCount].hidden = type != BEAN_SPOT;
            beanSpots[beanSpotCount].dug = test_flag(gGameVars->roomFlags, NULL, blockId + 0x1360);
            beanSpots[beanSpotCount].tileX = def->cellX;
            beanSpots[beanSpotCount].tileY = def->cellY;
            beanSpots[beanSpotCount].tileZ = tag =
                (def->cellZ & 0x7F) +
                ((((def->offsets[1] & 0x20) ? (u32)-0x20 : 0) | (def->offsets[1] >> 1)) >> 3);

            beanSpots[beanSpotCount].flagId = blockId;
            beanSpots[beanSpotCount].def = def;
            beanSpotCount++;
            break;
        }
    }
}

/* Sets the display up when the room is loaded or comes back: all backgrounds, no window, the text layer
 * cleared if it was used for something else, the music at its old volume. Bros who are new in the room walk
 * in. */
void Room::restore_display()
{
    REG_BUF_DISPCNT = DISPCNT_OBJ_ON | DISPCNT_BG3_ON | DISPCNT_BG2_ON | DISPCNT_BG1_ON | DISPCNT_BG0_ON |
                      DISPCNT_OBJ_1D_MAP;

    if (restoresBg0)
    {
        REG_BUF_BG0CNT = savedBg0Cnt;
        gMemFill(0, BG_TILES(3, 0), TILE_SIZE_4BPP);
        gMemFill(0, BG_MAP(25), BG_MAP_SIZE);
        restoresBg0 = 0;
    }

    gBgRequestPtr->win0On = 0;

    if (newRoom)
    {
        if (entering)
        {
            if ((gSys.keyMask & DPAD_ANY) == DPAD_ANY)
            {
                bros_enter_room();
            }
            else if (pairMove == PAIR_MOVE_DASH)
            {
                pairMove = PAIR_MOVE_NONE;
                bros_set_pair_move(PAIR_MOVE_NONE, 0);
            }
        }

        newRoom = 0;
    }

    if (iconsForce == ICONS_STAY_AWAY ||
        (iconsForce == ICONS_WITH_KEYS &&
         (gSys.keyMask & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT)) == 0))
    {
        iconsY = ICONS_HIDDEN_Y;
    }

    if (phase == ROOM_IDLE)
    {
        phase = ROOM_ENTER;
        fromSave = 0;
        afterGameOver = 0;
    }

    if (restoresVolume)
    {
        music_set_volume(0, savedVolume >> 8, 8);
        restoresVolume = 0;
    }

    if (gScreenTimer->shown)
        gScreenTimer->set_gfx(gScreenTimer->tile, gScreenTimer->palette);
    gScreenTimer->resume();
}

/* Opens or closes the picture (enum RoomFade): with a fade of the palettes in the masks to or from `colour`,
 * or with the rings. */
void Room::start_fade(u32 mode, u32 frames, u16 colour, u16 bgMask, u16 objMask)
{
    switch (mode)
    {
    case FADE_IN:
        restore_display();
        /* fall through */

    case FADE_OUT:
        fadeColour = colour;
        fade_palettes((mode != FADE_IN) ? 4 : 0, frames, colour, bgMask, objMask);
        break;

    case FADE_RINGS_OPEN:
        if (dirtyMask != 0)
        {
            gSys.objPalDirty = dirtyMask >> 16;
            gSys.bgPalDirty = dirtyMask;
            gSys.palMask = dirtyMask;
            restore_palettes();
        }
        else
        {
            gSys.objPalDirty = ALL_PALETTES;
            gSys.bgPalDirty = ALL_PALETTES;
            gSys.palMask = BG_AND_OBJ_PALETTES;
        }

        restore_display();
        savedColour9 = BG_PALETTE(15)[9];
        restoresColour9 = 1;
        /* fall through */

    case FADE_RINGS_CLOSE:
    case FADE_RINGS_CLOSE_2:
        BG_PALETTE(15)[9] = 0;
        gSys.bgPalDirty |= 1 << 15;
        ringWipe->start(mode - FADE_RINGS_CLOSE);
        fadeColour = 0;
        break;
    }

    fadeMode = mode;
}

/* Opens or closes the picture with a circle around (x, y). It gets as large as the way from there to the
 * farthest corner of the screen. */
void Room::start_circle_wipe(u32 mode, u32 duration, s16 x, s16 y)
{
    s16 pos;
    s16 distX;
    s16 distY;

    script->clear_text_box();
    messageDelay = 0;
    gMemFill(ALL_PIXELS(9), BG_TILES(3, 0), TILE_SIZE_4BPP);
    gMemFill(TWICE(TILEMAP_PALETTE(15)), BG_MAP(25), BG_MAP_SIZE);

    switch (mode)
    {
    case FADE_CIRCLE_OPEN:
        if (dirtyMask != 0)
        {
            gSys.objPalDirty = dirtyMask >> 16;
            gSys.bgPalDirty = dirtyMask;
            gSys.palMask = dirtyMask;
            restore_palettes();
        }
        else
        {
            gSys.objPalDirty = ALL_PALETTES;
            gSys.bgPalDirty = ALL_PALETTES;
            gSys.palMask = BG_AND_OBJ_PALETTES;
        }

        restore_display();
        savedColour9 = BG_PALETTE(15)[9];
        restoresColour9 = 1;
        /* fall through */

    case FADE_CIRCLE_CLOSE:
        gSys.cpuCopy = 1;
        circleWipe.x = x;
        circleWipe.y = y;
        circleWipe.mode = mode;
        pos = x;

        distX = pos < SCREEN_WIDTH / 2 ? SCREEN_WIDTH - pos : pos;
        pos = y;
        distY = pos < SCREEN_HEIGHT / 2 ? SCREEN_HEIGHT - pos : pos;
        circleWipe.radius = gSqrt(distX * distX + distY * distY);
        wipe = new (0, "WIPE", 0) WipeTask(1, "WIPE", mode - FADE_CIRCLE_OPEN + WIPE_CIRCLE_OPEN, duration,
                                           &circleWipe, 3, 62, room_circle_wipe_done);
        fadeColour = 0;
        break;
    }

    BG_PALETTE(15)[9] = 0;
    gSys.bgPalDirty |= 1 << 15;
    gBgRequestPtr->bg0Vofs = 0;
    gBgRequestPtr->bg0Hofs = 0;
    REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(3) | BGCNT_SCREENBASE(25);
    gBgRequestPtr->bg0On = 1;
    fadeMode = mode;
}

/* Whether the picture is still opening or closing. */
bool Room::fade_running()
{
    if (fadeMode <= FADE_OUT)
    {
        return fader->fade_state() != PALETTE_FADE_NONE;
    }
    else if (fadeMode >= FADE_RINGS_CLOSE && fadeMode <= FADE_RINGS_CLOSE_2)
    {
        return ringWipe->active;
    }
    else if (fadeMode >= FADE_CIRCLE_OPEN && fadeMode <= FADE_CIRCLE_CLOSE)
    {
        bool running = task_is_linked(wipe);

        return running;
    }
}

/* Frees what the room does not need while another screen is open. The objects and the script stay, and the
 * room loads the rest again when it comes back. */
void Room::tear_down()
{
    s32 i;

    bros_stop_hand_sounds();
    step_contacts();
    step_entries();
    savedKeyMask = gSys.keyMask;
    savedDpadTurns = gSys.dpadTurns;
    savedSwapUpDown = gSys.swapUpDown;
    savedSwapRightLeft = gSys.swapRightLeft;

    if (ringWipe != NULL)
    {
        delete ringWipe;
        ringWipe = NULL;
    }

    if (gradient != NULL)
    {
        delete gradient;
        gradient = NULL;
    }

    if (entryTask != NULL)
    {
        delete entryTask;

        entryTask = NULL;
    }

    if (oamTask != NULL)
    {
        delete oamTask;
        oamTask = NULL;
    }

    script->free_text();
    if (callbacksPending)
    {
        sprites_free();
        callbacksPending = 0;
    }

    if (fader != NULL)
    {
        delete fader;
        fader = NULL;
    }

    /* each of these holds its task node first */
    script->pause();
    sideScript->pause();
    pause();

    for (i = 0; i < entryCount; i++)
    {
        entries[i]->save_sprite();
    }

    tornDown = 1;
}

/* Opens the menu (Room.menuId) or one of its pages. */
void Room::open_menu()
{
    gScreenTimer->pause();
    gbplayer_link_close();

    savedVolume = gSys.musicVol[0];
    music_set_volume(0, (FULL_VOLUME + 1) / 2, 8);
    restoresVolume = 1;

    tear_down();
    map->clear_vram();
    map->pause();
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);

    state = ROOM_LOAD_FADER;
    gRunningScreen = SCREEN_MENU;

    /* From now on data is unpacked in the frame task, not at once. */
    if (gUnpackTask == NULL)
        gUnpackTask = unpack_queue_run;

    menu_open(menuId, 0);
}

/* Opens the save menu. */
void Room::open_save_menu()
{
    gScreenTimer->pause();
    gbplayer_link_close();

    savedVolume = gSys.musicVol[0];
    music_set_volume(0, (FULL_VOLUME + 1) / 2, 8);
    restoresVolume = 1;

    tear_down();
    map->clear_vram();
    map->pause();
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);

    state = ROOM_LOAD_FADER;
    gRunningScreen = SCREEN_MENU;

    /* From now on data is unpacked in the frame task, not at once. */
    if (gUnpackTask == NULL)
        gUnpackTask = unpack_queue_run;

    menu_open(-1, 1);
}

/* Opens the map of the area. */
void Room::open_map()
{
    gbplayer_link_close();

    savedVolume = gSys.musicVol[0];
    music_set_volume(0, (FULL_VOLUME + 1) / 2, 8);
    restoresVolume = 1;

    tear_down();

    if (map != NULL)
    {
        delete map;
        map = NULL;
    }

    set_irq_callback(IRQ_SLOT_VBLANK, NULL);

    state = ROOM_LOAD_FADER;
    gRunningScreen = SCREEN_MENU;

    /* From now on data is unpacked in the frame task, not at once. */
    if (gUnpackTask == NULL)
        gUnpackTask = unpack_queue_run;

    new (0, "SIGN", 0) AreaMapScreen(8, "SIGN", room);
}

/* Opens the shop that Room::request_shop asked for. */
void Room::open_shop()
{
    gbplayer_link_close();

    savedVolume = gSys.musicVol[0];
    music_set_volume(0, (FULL_VOLUME + 1) / 2, 8);
    restoresVolume = 1;

    tear_down();

    if (map != NULL)
    {
        delete map;
        map = NULL;
    }

    set_irq_callback(IRQ_SLOT_VBLANK, NULL);

    state = ROOM_LOAD_FADER;
    gRunningScreen = SCREEN_MENU;

    /* From now on data is unpacked in the frame task, not at once. */
    if (gUnpackTask == NULL)
        gUnpackTask = unpack_queue_run;

    shop_open(shopBuying, shop);
}

/* Gives the player the control of the bros back; the one in front walks at the room's speed again. */
void Room::give_control()
{
    playerSteers = 1;
    front->moveSpeed = walkSpeed;
    front->busy = 0;
}

/* Takes the control of the bros away from the player, so that a script can move them. */
void Room::take_control()
{
    playerSteers = 0;
    front->busy = 1;
}

/* Lets the picture wave (kind 0 is the only one). */
void Room::start_waves(s32 flag)
{
    if (flag == 0)
    {
        map->start_growing_waves();
        waveMode = 0;
    }
}

/* Starts the waves of the picture again after another screen. */
void Room::restart_waves()
{
    s32 mode = waveMode;
    if (mode == 0)
        map->start_full_waves();
}

/* Ends the waves of an underwater picture. */
void Room::stop_waves()
{
    s32 mode = waveMode;
    if (mode == 0)
        map->stop_waves();
    waveMode = -1;
}

/* Shows a popup above an object, `offset` pixels higher than usual. */
void Room::show_popup_above(struct FieldObj *entry, u32 count, bool unused, s32 offset, bool sound)
{
    show_popup(entry->posX, entry->posY, entry->posZ, entry->zOffset + 15 * ONE_PIXEL + offset * ONE_PIXEL,
               count, unused, sound);
}

void Room::hide_popups()
{
    struct RoomPopup *popup = gfx->popups;
    s32 i;

    for (i = 0; i < ROOM_POPUPS; i++, popup++)
    {
        if (!popup->sprite->hidden)
            sprite_delist(popup->sprite);
    }
}

/* A battle begins because `lead` met the enemy `other` (mode: enum BattleStart): stops the enemy and the
 * bros, plays the sound for it and starts the transition. scrolls: the camera first moves to the bros. */
void Room::meet_enemy(u32 mode, struct Bro *lead, struct Enemy *other, bool scrolls)
{
    u32 bro;

    sound_stop_all();
    script->clear_text_box();
    hide_popups();

    messageDelay = 0;
    messageDue = 0;
    battleStart = mode;
    battleEntry = other->index;
    battleBody = lead->contactChild;
    bro = lead->index;
    battleBro = bro;

    if (!other->statePending)
    {
        u32 saved = other->state;

        other->pendingState = saved;
        other->statePending = 1;
    }

    other->state = OBJ_STATE_STILL;
    other->behaves = 0;

    if (other->body != NULL && other->body->active)
    {
        if (!other->body->statePending)
        {
            u32 saved = other->body->state;

            other->body->pendingState = saved;
            other->body->statePending = 1;
        }

        other->body->state = OBJ_STATE_STILL;
    }

    touchedBattleId = other->defWord1.word & 0x3FF;
    play_sound(gBattleStartSounds[battleStart * 2 + lead->index], -1);

    scrollsBack = battleScrolling = scrolls;
    start_battle_transition(0, 1);
}

/* Sets up the next battle, against entries[index] (its body when `body` is set): Room::start_battle starts it.
 * start is an enum BattleStart, bro the index of the one who met the enemy. */
void Room::set_battle(u32 battle, u8 index, u8 body, u32 start, u32 background, u32 music, u32 staysAfterWin,
                      u32 staysAfterFlight, u32 mayLose, u32 bro)
{
    this->battle.battle = battle;
    this->battle.background = background;
    this->battle.music = music;

    this->staysAfterWin = staysAfterWin;
    this->staysAfterFlight = staysAfterFlight;
    this->mayLose = mayLose;
    battleEntry = index;
    battleBody = body;
    battleStart = start;
    battleBro = bro;

    startsBattle = 1;
}

/* Starts the battle of Room::set_battle. The bros get back the look they had before the transition. */
void Room::start_battle()
{
    struct Bro *part;
    s32 i;

    gbplayer_link_close();
    battle.opening = battleStart;

    if (together)
        battle.party = leader;
    else if (switching)
        battle.party = PARTY_MARIO_LEADS;
    else
        battle.party = PARTY_MARIO_ALONE + battleBro;

    battle.luigiLeads = battleBro;
    battle.nextBattle = NO_BATTLE;
    music_stop(0);

    for (i = 0; i < 2; i++)
    {
        if (i == 0)
            part = front;
        else
            part = back;

        if (!part->spriteSave.valid)
            continue;

        part->spriteKind = part->savedSpriteKind;
        part->dir = part->savedDir;

        part->sprite->flipX = part->spriteSave.flipX;
        part->sprite->prio0 = part->spriteSave.prio0;
        part->sprite->prio1 = part->spriteSave.prio1;
        part->sprite->endMode = part->spriteSave.mode;
        part->sprite->animDone = part->spriteSave.animDone;
        part->sprite->hold = part->spriteSave.hold;
        part->sprite->anim = part->spriteSave.anim;
        part->sprite->frame = part->spriteSave.frame;
        part->sprite->frameTime = part->spriteSave.frameTime;
        part->sprite->animTime = part->spriteSave.animTime;
        part->sprite->scaleX = part->spriteSave.scaleX;
        part->sprite->scaleY = part->spriteSave.scaleY;
        part->spriteSave.valid = 0;
        part->shapeLoaded = 0;
    }

    tear_down();

    if (map != NULL)
    {
        delete map;
        map = NULL;
    }

    set_irq_callback(IRQ_SLOT_VBLANK, NULL);

    state = ROOM_LOAD_FADER;
    gRunningScreen = SCREEN_BATTLE;

    /* From now on data is unpacked in the frame task, not at once. */
    if (gUnpackTask == NULL)
        gUnpackTask = unpack_queue_run;

    new (0, "BTL ", 0) BattleTask(8, "BTL ", &battle);
}

/* Takes the bros through the exit into the next room. They come in at the exit's point there, or on the same
 * line as they left on. Actions that cannot go on there are ended first. */
void Room::take_exit()
{
    struct RoomExit *exit;
    s32 posX;
    s32 posY;
    u32 i;

    exit = this->exit;
    if (!exit->fixedPlace)
    {
        switch ((u32)exit->dir)
        {
        case DIR8_UP:
        case DIR8_DOWN:
            posX = exitOffsetX;
            posY = 15 * ONE_PIXEL;
            break;

        case DIR8_RIGHT:
        case DIR8_LEFT:
            posX = 8 * ONE_PIXEL;
            posY = exitOffsetY;
            break;
        }

        posX += this->exit->cellX << 12;
        posY += this->exit->cellY << 12;
    }
    else
    {
        posX = (exit->cellX << 12) + 8 * ONE_PIXEL + exit->pixelX * ONE_PIXEL;
        posY = (exit->cellY << 12) + 15 * ONE_PIXEL + exit->pixelY * ONE_PIXEL;
    }

    for (i = 0; i < ACTIONS_ENDED_BY_EXIT; i++)
    {
        if (back->action == gActionsEndedByExit[i])
        {
            bros_set_pair_move(PAIR_MOVE_NONE, 0);
            break;
        }
    }

    change_room(this->exit->room, this->exit->walkIn, this->exit->dir, posX, posY,
                this->exit->toUpperFloor == 0 ? ENTER_ON_FLOOR : ENTER_ON_UPPER_FLOOR,
                front->zOffset > 30 * ONE_PIXEL ? 30 * ONE_PIXEL : front->zOffset, 0, ENTER_MUSIC_IF_OTHER,
                true);
    this->exit = NULL;
}

/* Moves the popups along with the camera. */
void Room::place_popups()
{
    struct RoomPopup *popup = gfx->popups;
    s32 i;

    for (i = 0; i < ROOM_POPUPS; i++, popup++)
    {
        if (!popup->sprite->hidden)
        {
            popup->sprite->x = popup->x - camX;
            popup->sprite->y = popup->y - camY;
        }
    }
}

/* Unpacks the tiles of the sprites that every room uses, at once. */
void Room::load_shared_tiles()
{
    s32 i;

    gUnpackTask = NULL;
    for (i = 0; i < SHARED_SPRITES; i++)
        gfx->tiles[i] = sprite_load_tiles(0, gSharedTileSprites[i], -1, 1);

    gUnpackTask = unpack_queue_run;
}

/* Unpacks the frames of the sprites that every room uses. */
void Room::load_shared_tile_maps()
{
    for (s32 i = 0; i < SHARED_SPRITES; i++)
        gfx->tileMaps[i] = sprite_load_tile_map(0, gSharedTileMapSprites[i], -1, 1);
}

/* Copies the tiles of the popups and the buttons to the video memory. */
void Room::copy_shared_tiles()
{
    dma_copy_or_queue(gfx->tiles[0]->dst, OBJ_TILES(32), 38 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
    dma_copy_or_queue(gfx->tiles[3]->dst, OBJ_TILES(70), 40 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
}

/* Loads the list of the room's sprites and unpacks their tiles at once. */
void Room::load_tiles(u16 bank)
{
    u16 *idPtr;
    s32 i;

    spriteList = (u16 *)room_objs_sprites(bank, &spriteCount);
    gUnpackTask = NULL;

    idPtr = spriteList;
    for (i = 0; i < spriteCount; i++, idPtr++)
        gfx->roomTiles[i] = sprite_load_tiles(0, *idPtr, -1, 1);

    gUnpackTask = unpack_queue_run;
}

/* Unpacks the frames of the room's own sprites. */
void Room::load_tile_maps()
{
    u16 *p;
    s32 i;

    p = spriteList;
    for (i = 0; i < spriteCount; i++, p++)
        gfx->roomTileMaps[i] = sprite_load_tile_map(0, *p, -1, 1);
}

/* Brings back the enemies of the room that were defeated. They are taken from entry 2 on, so it works only
 * in rooms where they come first. */
void Room::revive_enemies()
{
    struct FieldObj **child;
    s32 i;

    if (enemyStart != 0)
    {
        child = &entries[2];
        for (i = 0; i < enemyCount; i++)
            ((struct Enemy *)(*child++))->revive();
    }
}

/* Destroys all objects of the room and the water shots. */
void Room::destroy_entries()
{
    s32 i;
    s32 j;

    for (i = 0; i < entryCount; i++)
    {
        struct FieldObj *e = entries[i];

        delete e;
    }

    for (j = 0; j < ROOM_SHOTS; j++)
        delete shots[j];
}

/* Leaves for room `id`, or for another place in the same room. The objects and everything loaded go; the
 * room's task then loads the new room. If the bros are apart, the other one stays behind, unless the script
 * says he comes along. */
void Room::change_room(u16 id, u16 walkIn, u8 dir, s32 x, s32 y, s32 z, s32 zOffset, s32 script, s8 music,
                       bool leavesBro)
{
    bros_stop_hand_sounds();
    gbplayer_link_close();

    if (leavesBro == 1 && !together && !switching && leftBro == NO_BRO_LEFT)
    {
        leftBro = leader ^ 1;
        leftBroRoom = room;
        leftBroDir = back->dir;
        leftBroX = back->posX;
        leftBroY = back->posY;
        leftBroZ = back->posZ;
        leftBroZOffset = back->zOffset;
    }

    destroy_entries();

    if (entryTask != NULL)
    {
        delete entryTask;

        entryTask = NULL;
    }

    if (oamTask != NULL)
    {
        delete oamTask;
        oamTask = NULL;
    }

    this->script->free_text();
    text_system_close();

    if (gradient != NULL)
    {
        delete gradient;
        gradient = NULL;
    }

    if (fader != NULL)
    {
        delete fader;
        fader = NULL;
    }

    if (ringWipe != NULL)
    {
        delete ringWipe;
        ringWipe = NULL;
    }

    if (map != NULL)
    {
        delete map;
        map = NULL;
    }

    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
    this->script->pause();
    sideScript->pause();

    entering = walkIn;
    enterDir = dir;
    enterX = x;
    enterY = y;
    enterZ = z;
    enterZOffset = zOffset;
    enterScript = script;
    enterMusic = music;

    if (callbacksPending)
    {
        sprites_free();
        callbacksPending = 0;
    }

    newRoom = 1;
    cameSurfing = 0;
    room = id;
    runsEnterScript = 1;
    fromSave = 0;

    state = ROOM_LOAD_OBJECTS;
}

/* The circle is fully open or closed (called by the wipe). When it is open, the text layer is empty again. */
static void room_circle_wipe_done(void *shape)
{
    struct WipeCircle *wipe = shape;

    gSys.cpuCopy = 0;
    if (wipe->mode == FADE_CIRCLE_OPEN)
    {
        gMemFill(0, BG_TILES(3, 0), TILE_SIZE_4BPP);
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(21);
    }
}

/* Fades the palettes in the masks to `colour`, or back from it. With palette 0 the background's colour
 * gradient fades too. */
void Room::fade_palettes(u32 closes, u32 frames, u16 colour, u16 bgMask, u16 objMask)
{
    gSys.palMask |= (objMask << 16) | bgMask;

    if (closes == 0)
    {
        if (dirtyMask != 0)
            restore_palettes();
    }
    else
    {
        keep_palettes(objMask, bgMask);
    }

    fadedBgPalettes = bgMask;
    fadedObjPalettes = objMask;
    fader->fade_start(closes, colour, frames, bgMask, objMask, (bgMask & 1) ? gGradientColors : NULL,
                      (bgMask & 1) ? gGradientLines : NULL);
}

/* After a lost battle: shows the Game Over screen of the kind the script variable names. Without one the
 * game starts again from the save, or from the choice of a file if there is none. */
void Room::start_game_over()
{
    u8 gameOverKind;

    gbplayer_link_close();

    if (gameOver)
    {
        tear_down();
        if (map != NULL)
        {
            delete map;
            map = NULL;
        }

        set_irq_callback(IRQ_SLOT_VBLANK, NULL);
        gameOver = 0;
    }

    gameOverKind = read_var(VAR_GAME_OVER);
    if (gameOverKind != 0)
    {
        pause();
        state = ROOM_LOAD_FADER;
        new (0, "OVER", 0) GameOver(8, "OVER", gameOverKind);
    }
    else
    {
        delete this;

        party_free();
        gMemFill(0, gGameVars, sizeof(struct GameVars));

        if (save_slot_in_use())
        {
            gSaveSlotCtl.bits.fromSave = 1;
            save_slot_load_vars();
            party_load();
            field_start(1);
        }
        else
        {
            new (0, "LOAD", 0) FileSelect(8, "LOAD", 0);
        }
    }
}

/* Puts the bros where they come into the room. With no height given they stand on the floor there. A bro who
 * was left behind in this room is where he was; in another room he is not shown. */
void Room::place_bros()
{
    struct FieldObj *back = this->back;
    struct FieldObj *front = this->front;

    front->posX = enterX;
    front->posY = enterY;
    front->zOffset = enterZOffset;

    if (enterZ >= 0)
    {
        front->posZ = enterZ;
    }
    else
    {
        s32 lowerZ;
        s32 middleZ;
        s32 upperZ;
        s32 height;
        struct MapTile *tile;

        front->map = map;
        tile = map->map_tile_heights(front->posX, front->posY, &lowerZ, &middleZ, &upperZ, true, true);

        if (enterZ == ENTER_ON_UPPER_FLOOR)
        {
            height = upperZ;
            front->onUpperFloor = 1;
        }
        else
        {
            height = lowerZ;
            front->onUpperFloor = 0;
        }

        front->posZ = height;
        front->tile = tile;
    }

    front->prev.posX = front->posX;
    front->prev.posY = front->posY;
    front->prev.posZ = front->posZ;
    front->prev.zOffset = front->zOffset;
    front->dir = enterDir;

    front->heading = enterDir << 5;
    front->refresh_motion(1);

    if (back != NULL)
    {
        back->zOffset = front->zOffset;

        if (together || switching)
        {
            back->dir = front->dir;

            together = 0;
            bros_join(1);
            back->refresh_motion(1);
            leftBro = NO_BRO_LEFT;
        }
        else if (!switching && leftBro != NO_BRO_LEFT)
        {
            if (leftBroRoom == room)
            {
                back->place(leftBroX, leftBroY, leftBroZ + leftBroZOffset, 1, 0);
                back->dir = leftBroDir;
                leftBro = NO_BRO_LEFT;
            }
            else
            {
                back->set_visible(0);
                back->set_active(0);
            }
        }
    }

    if (pairMove == PAIR_MOVE_SURF && turnAngle != 0)
    {
        front->dir = back->dir = exitDir;
        back->heading = exitHeading;
        front->heading = exitHeading;
    }
}

/* Moves the camera onto object `idx`, if it is outside of the part of the screen that it may move in.
 * `snap`: the whole map is drawn again, which is also done for more than 32 pixels. */
void Room::camera_jump_to_entry(s32 idx, u32 snap)
{
    struct FieldObj *target;
    s32 prevX;
    u16 prevY;
    u16 newX;
    s16 relX;
    s16 relY;
    s16 dx;
    s16 dy;
    s32 floorZ;

    if (idx >= 0)
    {
        prevX = (u16)scrollX;
        prevY = scrollY;
        target = entries[idx];
        relX = target->posX / ONE_PIXEL - prevX;
        relY = (target->posY - target->posZ - target->zOffset) / ONE_PIXEL - prevY;

        if (relX < followLeft || relX > followRight)
            scrollX = relX + prevX - SCREEN_WIDTH / 2;

        if (relY < followTop || relY > followBottom)
        {
            scrollY = relY + scrollY - 96;
        }

        camera_update(-1);

        if (snap)
        {
            map->jump_to(scrollX, scrollY);
        }
        else
        {
            newX = scrollX;

            if ((s16)prevX != scrollX || (s16)prevY != scrollY)
            {
                s32 movedX = (s16)prevX - newX;
                u16 newY;
                s32 movedY;

                dx = movedX;
                newY = scrollY;
                movedY = (s16)prevY - newY;

                dy = movedY;
                if (dx >= 32 || dx <= -32 || dy >= 32 || dy <= -32)
                    map->jump_to(scrollX, scrollY);
                else
                    map->aim_camera(scrollX, scrollY);
            }
        }

        focusX = relX;
        floorZ = target->jumpFrame >= 0 ? target->jumpStartZ : target->posZ;
        if (target->zOffset < 0)
            floorZ += target->zOffset;
        focusFloorY = (target->posY - floorZ) / ONE_PIXEL;
        focusY = focusFloorY - (target->posZ + target->zOffset - floorZ) / ONE_PIXEL;
    }

    camX = scrollX + shakeX;
    camY = scrollY + shakeY;
}

/* Moves the camera with object `focusIndex` when it leaves the middle part of the screen (Room.followLeft and
 * so on), and keeps the camera on the map. A jump moves it up only near the upper edge. */
void Room::camera_update(s32 focusIndex)
{
    struct FieldObj *focus;
    s16 prevFocusX;
    s32 prevFocusY;
    s16 relX;
    s16 relRight;
    u8 deadLeft;
    u8 deadRight;
    s32 floorZ;
    s32 prevFloorZ;
    s32 prevFloorY;
    s16 relY;
    s16 deadTop;
    s16 deadBottom;
    s32 scrolledUp;

    if (focusIndex >= 0)
    {
        focus = entries[focusIndex];
        prevFocusX = focusX;
        focusX = focus->posX / ONE_PIXEL;
        relX = focusX - scrollX - focus->spriteWidth / 2;
        relRight = relX + focus->spriteWidth;
        deadLeft = !cameraCentered ? followLeft : SCREEN_WIDTH / 2;
        deadRight = !cameraCentered ? followRight : SCREEN_WIDTH / 2;

        if (relX < deadLeft)
        {
            if (focusX < prevFocusX)
                scrollX -= prevFocusX - focusX;
        }
        else if (relRight > deadRight)
        {
            if (focusX > prevFocusX)
                scrollX += focusX - prevFocusX;
        }

        prevFocusY = focusY;
        floorZ = focus->jumpFrame >= 0 ? focus->jumpStartZ : focus->posZ + focus->zOffset;
        prevFloorZ = focus->jumpFrame >= 0 ? focus->jumpStartZ : focus->prev.posZ + focus->prev.zOffset;
        prevFloorY = (focus->prev.posY - prevFloorZ) / ONE_PIXEL;
        focusFloorY = (focus->posY - floorZ) / ONE_PIXEL;
        focusY = focusFloorY - (focus->posZ + focus->zOffset - floorZ) / ONE_PIXEL;
        relY = focusY - scrollY;

        if (focus->jumpFrame >= 0)
        {
            deadTop = jumpFollowTop;
            deadBottom = jumpFollowBottom;
            relY -= focus->spriteHeight;
        }
        else
        {
            deadTop = !cameraCentered ? followTop : 100;
            deadBottom = !cameraCentered ? followBottom : 100;
        }

        scrolledUp = false;

        if (relY < deadTop && focusY < prevFocusY)
        {
            scrollY -= prevFocusY - focusY;
            scrolledUp = true;
        }

        if (!scrolledUp)
        {
            if (focus->posY > focus->prev.posY)
            {
                relY = focusY - scrollY;
                if (relY > deadBottom)
                {
                    if (focus->zOffset > 0)
                        scrollY += focusY - prevFocusY;
                    else
                        scrollY += focusFloorY - prevFloorY;
                }
                else if (focus->jumpFrame >= 0 && focus->posZ == focus->jumpStartZ)
                {
                    relY = focusFloorY - scrollY;
                    if (relY > deadBottom)
                        scrollY += focusFloorY - prevFloorY;
                }
            }
            else if (focus->posZ + focus->zOffset < focus->prev.posZ + focus->prev.zOffset)
            {
                relY = focusY - scrollY;
                if (relY > deadBottom)
                    scrollY += focusY - prevFocusY;
            }
        }
    }

    if (scrollX < 0)
        scrollX = 0;
    else if (scrollX > mapWidth - SCREEN_WIDTH)
        scrollX = mapWidth - SCREEN_WIDTH;

    if (scrollY < 0)
        scrollY = 0;
    else if (scrollY > mapHeight - SCREEN_HEIGHT)
        scrollY = mapHeight - SCREEN_HEIGHT;
}

/* Runs the script of `other`, which the bro touched. The script learns from which side the bro touched the
 * object, and what the bro is doing. */
void Room::start_obj_script(struct Bro *bro, struct FieldObj *other)
{
    u8 dir = DIR8_UP;
    u8 contact = 0;
    u32 sides = bro->sides;

    switch (sides)
    {
    case OBJ_SIDE_UP:
        dir = DIR8_DOWN;
        break;
    case OBJ_SIDE_RIGHT:
        dir = DIR8_LEFT;
        break;
    case OBJ_SIDE_DOWN:
        break;
    case OBJ_SIDE_LEFT:
        dir = DIR8_RIGHT;
        break;
    }

    switch (bro->contact)
    {
    case OBJ_ABOVE:
        contact = OBJ_BELOW; /* seen from the object */
        break;
    case OBJ_BELOW:
        contact = OBJ_ABOVE;
        break;
    }

    if (bro->contactTool == TOOL_SPIT)
    {
        bro->doing = DOING_SPIT;
    }
    else
    {
        switch ((s8)(bro->doing - DOING_HAMMER))
        {
        case DOING_HAMMER - DOING_HAMMER:
        case DOING_FIREBRAND - DOING_HAMMER:
        case DOING_THUNDERHAND - DOING_HAMMER:
            if (bro->contactTool == TOOL_NONE)
                bro->doing = DOING_NOTHING;
            break;
        case DOING_MINI_HAMMER - DOING_HAMMER:
        case DOING_MINI_FIREBRAND - DOING_HAMMER:
            if (bro->contactTool == TOOL_NONE)
                bro->doing = DOING_MINI;
            break;
        }
    }

    script->start_object_event(bro->contactIndex, other->defWord1.word, dir, contact,
                               bro->doing != DOING_BURIED, bro->doing);
}

/* Starts to move the camera to a place on the map, or by a distance. `speed`: in 1/256 pixels per frame, or
 * the number of frames for SCROLL_BY_FRAMES. */
void Room::start_scroll(u32 mode, u32 relative, s32 targetX, s32 targetY, s16 speed)
{
    if (relative == 1)
    {
        targetX += scrollX;
        targetY += scrollY;
    }

    if (targetX < 0)
        targetX = 0;
    else if (targetX > mapWidth - SCREEN_WIDTH)
        targetX = mapWidth - SCREEN_WIDTH;

    if (targetY < 0)
        targetY = 0;
    else if (targetY > mapHeight - SCREEN_HEIGHT)
        targetY = mapHeight - SCREEN_HEIGHT;

    scrollFromX = scrollX;
    scrollFromY = scrollY;
    scrollToX = targetX;
    scrollToY = targetY;

    if (mode == SCROLL_BY_SPEED)
    {
        s32 dx = scrollToX - scrollFromX;
        s32 dy = scrollToY - scrollFromY;
        s32 dist = gSqrt(dx * dx + dy * dy);

        scrollDuration = (dist << 8) / speed;
        scrollDuration++;
    }
    else
    {
        scrollDuration = speed;
    }

    scrollTime = 0;
    scrollAngle = arc_tan2(scrollFromY - scrollToY, scrollToX - scrollFromX) >> 8;
    scrollMode = mode;
}

/* Moves the camera one step to where Room::start_scroll sent it. */
void Room::step_scroll()
{
    u32 arrived;

    if (scrollMode)
    {
        scrollTime++;
        scrollX = scrollFromX + (scrollToX - scrollFromX) * scrollTime / scrollDuration;
        scrollY = scrollFromY + (scrollToY - scrollFromY) * scrollTime / scrollDuration;
        arrived = 0;

        if ((scrollToX >= scrollFromX && scrollToX <= scrollX) ||
            (scrollToX <= scrollFromX && scrollToX >= scrollX))
        {
            scrollX = scrollToX;
            arrived = 1;
        }

        if ((scrollToY >= scrollFromY && scrollToY <= scrollY) ||
            (scrollToY <= scrollFromY && scrollToY >= scrollY))
        {
            scrollY = scrollToY;
            arrived |= 2;
        }

        if (arrived == 3)
            stop_scroll();
    }
}

/* Blocks the keys in `blocked` for everything that looks at the second set of keys. */
void Room::block_keys(u16 blocked)
{
    u16 open = ~blocked & KEYS_ALL;
    u16 stillOpen = gSys.keyMask & open;

    gSys.keyMask = ~blocked & KEYS_ALL;

    if (!keysFiltered)
    {
        gSys.keys[1].held |= blocked;
        poll_keys();
        gSys.keys[1].pressed &= stillOpen;
        gSys.keys[1].released &= stillOpen;
        gSys.keys[1].fired &= stillOpen;
    }
    else
    {
        gSys.keys[1].held = gSys.keys[0].held & open;
        gSys.keys[1].pressed = gSys.keys[0].pressed & open;
        gSys.keys[1].released = gSys.keys[0].released & open;
        gSys.keys[1].fired = gSys.keys[0].fired & open;
    }

    keysFiltered = 1;
}

/* Stops a fade of the palettes where it is, until Room::resume_fade. */
void Room::hold_fade()
{
    switch (fadeMode)
    {
    case FADE_IN:
    case FADE_OUT:
        fader->fade_hold();
        break;
    }
}

/* Goes on with the fade that Room::hold_fade stopped, with `reverse` in the other direction. */
void Room::resume_fade(s32 reverse)
{
    switch (fadeMode)
    {
    case FADE_IN:
        fader->fade_resume(reverse);
        fadeMode = reverse + 1;
        break;

    case FADE_OUT:
        fader->fade_resume(reverse);
        fadeMode = 2 - reverse;
        break;
    }
}

/* Keeps a copy of the palettes in the masks, because a fade is about to change them. */
void Room::keep_palettes(u32 maskHi, u16 maskLo)
{
    u32 mask = maskLo;
    u16 *shadow;
    u16 *palette;
    u32 bit;

    mask |= maskHi << 16;
    shadow = BG_PALETTE(0);
    palette = palettes;
    bit = 1;

    while (mask != 0)
    {
        if (mask & 1)
        {
            CpuFastCopy(shadow, palette, PALETTE_SIZE);
            dirtyMask |= bit;
        }

        shadow += 16;
        palette += 16;
        bit <<= 1;
        mask >>= 1;
    }
}

/* Puts the palettes that Room::keep_palettes kept back. */
void Room::restore_palettes()
{
    if (dirtyMask != 0)
    {
        u16 *palette = palettes;
        u16 *shadow = BG_PALETTE(0);

        do
        {
            if (dirtyMask & 1)
                CpuFastCopy(palette, shadow, PALETTE_SIZE);

            palette += 16;
            shadow += 16;
            dirtyMask >>= 1;
        } while (dirtyMask != 0);
    }
}

/* Asks for the menu, or for one of its pages (NO_MENU: none). */
void Room::request_menu(u32 menuId)
{
    this->menuId = menuId;
}

/* Opens the menu that the battle asked for before the room comes back. */
void Room::open_menu_after_battle()
{
    pause();

    state = ROOM_LOAD_FADER;
    gRunningScreen = SCREEN_MENU;

    /* From now on data is unpacked in the frame task, not at once. */
    if (gUnpackTask == NULL)
        gUnpackTask = unpack_queue_run;

    menu_open(menuId, 0);
    menuId = NO_MENU;
}

void Room::request_save_menu()
{
    opensSaveMenu = 1;
}

void Room::request_map()
{
    opensMap = 1;
}

/* Asks for the shop, to buy or to sell. */
void Room::request_shop(u32 buying, u32 shop)
{
    opensShop = 1;
    shopBuying = buying;
    this->shop = shop;
}

void Room::request_minigame(s32 slot)
{
    minigame = slot;
}

/* Starts the minigame that Room::request_minigame asked for. The room comes back when it is over. */
void Room::start_minigame()
{
    gbplayer_link_close();
    music_stop(0);
    tear_down();
    text_system_close();

    if (map != NULL)
    {
        delete map;
        map = NULL;
    }

    set_irq_callback(IRQ_SLOT_VBLANK, NULL);

    state = ROOM_LOAD_TEXT;

    /* From now on data is unpacked in the frame task, not at once. */
    if (gUnpackTask == NULL)
        gUnpackTask = unpack_queue_run;
    minigame_start(minigame);
    minigame = NO_MINIGAME;
}

/* Goes on with the battle that the last one named as the next. */
void Room::start_next_battle()
{
    battle.battle = battle.nextBattle;
    battle.nextBattle = NO_BATTLE;
    pause();

    state = ROOM_LOAD_FADER;
    gRunningScreen = SCREEN_BATTLE;

    /* From now on data is unpacked in the frame task, not at once. */
    if (gUnpackTask == NULL)
        gUnpackTask = unpack_queue_run;

    new (0, "BTL ", 0) BattleTask(8, "BTL ", &battle);
}

void Room::request_game_over()
{
    gameOver = 1;
}

void Room::request_ending()
{
    startsEnding = 1;
}

/* Starts the ending in place of the room. */
void Room::start_ending()
{
    gbplayer_link_close();
    delete this;
    new (0, "ENDD", 0) Credits(8, "ENDD");
}

void Room::camera_start_following()
{
    cameraFollows = 1;
}

void Room::camera_stop_following()
{
    cameraFollows = 0;
}

/* Where object `index` is on the screen. */
void Room::entry_screen_pos(u32 index, s32 *screenX, s32 *screenY)
{
    struct FieldObj *entry = entries[index];

    *screenX = entry->posX / ONE_PIXEL - camX;
    *screenY = (entry->posY - entry->posZ - entry->zOffset) / ONE_PIXEL - camY;
}

/* Whether Room::start_scroll still moves the camera. */
bool Room::is_scrolling()
{
    return scrollMode != SCROLL_NONE;
}

void Room::stop_scroll()
{
    scrollUnused = 0;
    scrollDuration = 0;
    scrollMode = SCROLL_NONE;
}

/* Loads a palette in place of the one in `slot` (-1: any free slot). */
void room_replace_palette(s32 unused, u32 bank, u32 index, s32 slot)
{
    u16 slotMask;

    if (slot != -1)
        obj_palettes_free_at(slot);
    obj_palettes_load(bank, index, 0, 0, 0, &slotMask, slot);
}
