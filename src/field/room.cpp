/* The room (class Room): making it, for a map or from the saved data; one frame of it; what it is filled
 * with; leaving it for menus, shops, battles and other rooms; the camera. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/battle_task.h"
#include "field/bros/bro_sounds.h"
#include "field/bros/bros_battle_start.h"
#include "field/field_map.h"
#include "field/field_map_anim.h"
#include "field/field_map_load.h"
#include "field/hit_block.h"
#include "field/obj.h"
#include "field/obj_defs.h"
#include "field/obj_state.h"
#include "field/overlay_obj.h"
#include "field/room_build.h"
#include "field/room_sprites.h"
#include "field/room_state.h"
#include "field/room_update.h"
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

static void *gRoomScript;
static void *gRoom;

/* nothing uses it */
u16 gUnusedRoomTable[] = {
#include "data/field/room/gUnusedRoomTable.inc"
};

u8 gRoom1C1Tiles[] = {
#include "data/field/room/gRoom1C1Tiles.inc"
};

u8 gRoom1C1TileMap[] = {
#include "data/field/room/gRoom1C1TileMap.inc"
};

s16 gTileCodeOffsets[] = {
#include "data/field/room/gTileCodeOffsets.inc"
};

s16 gDirectionStepVectors[] = {
#include "data/field/room/gDirectionStepVectors.inc"
};

s16 gDirVectors[] = {
#include "data/field/room/gDirVectors.inc"
};

#define ROOM_WITH_PICTURE 0x1C1 /* BG0 shows a picture there instead of text */

#define KONAMI_CODE_LENGTH 10

u16 gKonamiCodeKeys[KONAMI_CODE_LENGTH] = {
#include "data/field/room/gKonamiCodeKeys.inc"
};

u8 gPopupSounds[] = {
#include "data/field/room/gPopupSounds.inc"
};

static void reset_vblank_handlers(void);
static void run_vblank_handlers(void);
static void room_circle_wipe_done(void *shape);

static void (*gVBlankHandlers[2])(void);

/* ==========================================================================
 * Making a room and its state
 * ========================================================================== */

/* Makes the room object for room `id`, or with -1 for the one in the save slot. */
Room::Room(u8 prio, const char *tag, u32 id, bool runsEnterScript, bool unusedArg) : Task(prio, tag)
{
    u32 fromSave = 0;

    /* id -1 means the room in the save slot */
    if (id == -1)
        fromSave = 1;

    this->fromSave = fromSave;
    sideScript = new (HEAP_IWRAM, "BEVS", false) SideScript(7, "BEVS");
    sideScript->parent = this;
    sideScript->pause();

    /* the room script and the side script both wait until the room runs them */
    script = new (HEAP_IWRAM, "EVTS", false) FieldScript(6, "EVTS");
    script->parent = this;
    script->pause();

    /* the random numbers start from the frame count */
    mt19937_seed(gSys.mt, gSys.updateCount);
    gRoom = this;
    gRoomScript = script;
    REG_BUF_DISPCNT = 0;
    keys = &gSys.keys[KEY_SLOT_GAME];

    /* the room's memory: graphics, a backup of the variables, the queue of points and the palettes */
    gfx = new (HEAP_EWRAM, "FMEX", true) RoomGfx;
    backup = new (HEAP_EWRAM, "FMBK", true) RoomBackup;
    queue = new (HEAP_EWRAM, "PLST", true) Vec2[BRO_QUEUE_POINTS];
    palettes = new (HEAP_EWRAM, "PALW", true) u16[PLTT_SIZE / sizeof(u16)];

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

    /* no entry script and no contact keys yet */
    enterScript = 0;
    contactKeys = 0;
    savedKeyMask = 0;
    savedDpadTurns = 0;
    savedSwapUpDown = 0;
    savedSwapRightLeft = 0;
    unused = 0;

    /* the room number; no fade and no waves yet */
    room = id;
    fadeColour = 0;
    waveMode = -1;
    restoresColour9 = 0;
    resetsAction = 0;
    inTransition = 0;
    restoresBg0 = 0;
    startsBattle = 0;

    /* no music or minigame is chosen yet, and no menu is open */
    enterMusic = -1;
    cameSurfing = 0;
    minigame = NO_MINIGAME;
    menuId = NO_MENU;
    opensMap = 0;
    opensShop = 0;
    gameOver = 0;
    startsEnding = 0;

    /* no message waits and the screen does not shake */
    messageDue = 0;
    messageDelay = 0;
    restoresVolume = 0;
    shakeX = 0;
    shakeY = 0;
    noContacts = 0;
    u8 runs = runsEnterScript;
    suspended = runs ^ 1;

    /* the camera starts at the top left corner of the map */
    scrollX = 0;
    scrollY = 0;
    camX = 0;
    camY = 0;
    prevScrollX = 0;
    prevScrollY = 0;

    /* where the bro may walk on the screen before the camera follows him, in pixels */
    followLeft = 104;
    followRight = 136;
    followTop = 80;
    followBottom = 106;
    jumpFollowTop = 38;
    jumpFollowBottom = 106;

    /* the bros start apart; touching a bro joins him */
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

    /* nothing flies, and no bro is left behind in the room */
    fastMoves = 0;
    atDistanceLimit = 0;
    flying = 0;
    prevFlying = 0;
    pendingZone = 0;
    leftBro = NO_BRO_LEFT;

    /* the bros keep one cell apart; the button icons show when keys are pressed */
    followDistance = ONE_CELL;
    iconsForce = ICONS_WITH_KEYS;
    iconsX = 0;
    iconsY = 0;
    resumesPairMove = 0;
    unusedSetting = 0;
    dashesIn = 0;
    inAction = 0;

    /* the second button is drawn small at first */
    shrinksOtherButton = 1;
    iconSwap = 0;
    backApproaches = 0;
    noCombos = 0;
    tornDown = 0;
    unusedFlag = 1;
    pushFrames = 0;

    /* no pair move is running yet */
    pairMove = PAIR_MOVE_NONE;
    battleScrolling = 0;
    scrollsBack = 0;
    this->unusedArg = unusedArg;
    savedVolume = FULL_VOLUME << 8;

    /* no map, gradient or task yet: they are made while the room loads */
    map = NULL;
    gradient = NULL;
    oamTask = NULL;
    entryTask = NULL;
    fader = NULL;
    konamiTimer = -1;
    konamiPos = 0;

    /* no battle menu and no wipe yet; the buttons are set up */
    battle.menu = NO_MENU;
    wipe = NULL;
    init_buttons();

    /* the system may sleep again; the lead and the camera target start at zero */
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
static s32 unit_distance(FieldObj *a, FieldObj *b)
{
    s32 dx = a->posX - b->posX;
    s32 dy = a->posY - b->posY;

    return gSqrt(dx * dx + dy * dy);
}

/* ==========================================================================
 * Loading a room, one step per frame
 * ========================================================================== */

/* One frame of the room's task: another step of loading, or the room itself (Room::update). */
void Room::run()
{
    s32 i;
    BroButtonState marioButton;
    BroButtonState luigiButton;
    u32 areaFlags;
    u32 underwater;
    s32 j;

    if (ringWipe != NULL && ringWipe->active)
        ringWipe->update();

    /* after a battle: the next battle, the menu it asked for, or game over when it was lost */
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

    /* one step of loading per frame, in the order of the states */
    switch (state)
    {
    /* the backdrop takes the fade colour; the camera goes back to the map corner */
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

        /* the player steers the bros and the camera follows the leader */
        playerSteers = 1;
        cameraFollows = 1;
        cameraTarget = leader;
        zones[0] = NULL;
        zones[1] = NULL;
        atDistanceLimit = 0;
        forceQueue = 0;

        /* a room loaded from the save file gets its settings back */
        if (fromSave)
        {
            SaveRoom *saved = &gSaveFile->slots[gSaveSlotCtl.bits.slot].data.room;
            SaveBro *bro;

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

            /* the lead and the camera target are also in the script's variables */
            gFieldScript->vars[FIELD_VAR_LEAD_HERO - 16] = leader;
            gFieldScript->vars[FIELD_VAR_CAMERA_TARGET - 16] = cameraTarget;
            bro = &saved->bros[leader];
            room = bro->room;
        }

        /* the camera target is the lead bro, as the script sees it */
        gFieldScript->vars[FIELD_VAR_CAMERA_TARGET - 16] = gFieldScript->vars[FIELD_VAR_LEAD_HERO - 16];
        area = &gAreaEntryTable[room];
        areaFlags = area->flags;
        underwater = (areaFlags >> 4) & 1;
        this->underwater = underwater;

        /* the area of the room: its object list, zones, blocks and exits */
        objList = area->objList;
        zoneTable = get_room_zones(area->zones);
        blockTable = get_room_blocks(area->blocks);
        exits = room_get_exits(room);

        /* the script starts over, and the objects of the room are made again */
        this->script->reset();
        gMemFill(0, entries, sizeof(entries));
        build_entries(objList);

        /* the bros stand where the save file has them */
        if (fromSave)
        {
            SaveRoom *saved = &gSaveFile->slots[gSaveSlotCtl.bits.slot].data.room;
            SaveBro *bro = &saved->bros[leader];
            SaveBro *partner;

            /* the lead bro is in front, the other one behind */
            front = bros[leader];
            back = bros[leader ^ 1];

            front->defaultRecord = bro->dir;
            front->posX = bro->x * ONE_PIXEL;
            front->posY = bro->y * ONE_PIXEL;
            front->posZ = bro->z * ONE_PIXEL;
            front->zOffset = bro->zOffset * ONE_PIXEL;
            front->solidToBros = 0;
            front->stoppedByBros = front->touchable = together ^ 1;

            /* the other bro is either in this room or left behind in another one */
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
                FieldObj *other;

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

            /* a pair move that was running is set up again */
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

        /* walking and the animation are slower under water */
        walkSpeed = this->underwater ? ONE_PIXEL : 2 * ONE_PIXEL;
        animSpeed = 16 >> this->underwater;
        build_blocks();
        state = ROOM_LOAD_TEXT;
        break;

    /* the text boxes are opened */
    case ROOM_LOAD_TEXT:
        REG_BUF_DISPCNT = 0;
        gSys.palMask = 0;
        text_system_open();
        state = ROOM_LOAD_FADER;
        break;

    /* the palette fader is made, paused until the room is shown */
    case ROOM_LOAD_FADER:
        REG_BUF_DISPCNT = 0;
        gSys.palMask = 0;
        if (map != NULL)
            map->pause();

        fader = new (HEAP_IWRAM, "PANM", false) PaletteFader(8, "PANM", 8);
        fader->pause();
        state = ROOM_LOAD_MAP;
        break;

    case ROOM_LOAD_MAP:
        REG_BUF_DISPCNT = 0;
        gSys.palMask = 0;
        linksReported = 0;
        dirtyMask = 0;

        /* the key settings saved before the room are put back */
        gSys.keyMask = savedKeyMask;
        gSys.dpadTurns = savedDpadTurns;
        gSys.swapUpDown = savedSwapUpDown;
        gSys.swapRightLeft = savedSwapRightLeft;

        /* and cleared, so that they are used only once */
        savedKeyMask = 0;
        savedDpadTurns = 0;
        savedSwapUpDown = 0;
        savedSwapRightLeft = 0;

        /* the frame task unpacks the data of the room */
        if (gUnpackTask == NULL)
            gUnpackTask = unpack_queue_run;

        /* the map is reloaded when it exists, else made new */
        if (map != NULL)
        {
            map->reload_vram();
            map->resume();
        }
        else
        {
            map = new (HEAP_IWRAM, "S_MP", false) FieldMap(8, "S_MP", room, 0, 0, fader);
        }

        sprites_init(174 * TILE_SIZE_4BPP, 0, 1, 190);
        callbacksPending = 1;
        state = ROOM_WAIT_MAP;
        break;

    /* waits for the map, then the ring wipe is made */
    case ROOM_WAIT_MAP:
        if (map->phase != 0)
            break;

        ringWipe = new (HEAP_IWRAM, "S_FX", false) RingWipe();
        map->get_layer_size(2, &mapWidth, &mapHeight);
        state = ROOM_LOAD_SHARED_TILES;
        break;

    /* the tiles that all rooms share come first */
    case ROOM_LOAD_SHARED_TILES:
        load_shared_tiles();
        state = ROOM_LOAD_SHARED_TILE_MAPS;
        break;

    /* waits until the unpacking queue is empty */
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

    /* the palettes of the objects come next */
    case ROOM_LOAD_PALETTES:
        load_palettes(objList);
        state = ROOM_CREATE_SPRITES;
        break;

    /* the sprites of all objects are made and drawn */
    case ROOM_CREATE_SPRITES:
        create_sprites(objList);
        sprites_draw();
        state = ROOM_LOAD_SCRIPT_TEXT;
        break;

    /* the script's text and sprites get their places in video memory */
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

    /* the last step: the picture and the bros are set up */
    case ROOM_FINISH_LOADING:
        /* a room with a picture: its tiles and map go to background 0 */
        if (room == ROOM_WITH_PICTURE)
        {
            void *buf = new (HEAP_EWRAM, "CGDW", false) u8[read_packed_length(gRoom1C1Tiles)];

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

        /* the result of the battle decides whether the enemy stays */
        if (startsBattle)
        {
            Enemy *enemy;

            if (entries[battleEntry]->type == FIELD_OBJ_ENEMY)
            {
                enemy = enemies[battleEntry];
                if (enemy->hidesBodyForBattle)
                {
                    enemy->body->active = 0;
                    enemy->body->visible = 0;
                }
            }

            enemy = enemies[battleEntry];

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

        /* the enemies that are visible show their sprites */
        for (i = 0; i < entryCount; i++)
        {
            Enemy *e = enemies[i];

            if (e->visible)
                e->show_sprite();
        }

        /* the tasks that draw the sprites and check the triggers */
        oamTask = new (HEAP_IWRAM, "FMDR", false) RoomSpriteTask(8, "FMDR");
        entryTask = new (HEAP_IWRAM, "FMPR", false) RoomTriggerTask(5, "FMPR");
        front = bros[leader];
        back = bros[leader ^ 1];
        front->partner = back;
        back->partner = front;

        /* a jump, a dash or a squash does not go on into the new room */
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

        /* the bros are put where they were saved, or at the entrance */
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

        /* the camera is placed on the entry, or at the scroll position */
        if ((newRoom || fromSave) && cameraFollows)
            camera_jump_to_entry(cameraTarget, 1);
        else
            map->jump_to(scrollX, scrollY);

        /* the button icons go to their place at the top */
        iconsX = 174;
        iconsY = 0;

        /* a pair move that was running comes back in the new room */
        if (newRoom || fromSave)
        {
            if (newRoom)
            {
                marioButton = *bros[0]->button;
                luigiButton = *bros[1]->button;
            }

            switch (pairMove)
            {
            case PAIR_MOVE_NONE:
                break;

            case PAIR_MOVE_WATER:
            {
                /* the water shots are kept while the pair move starts again */
                u32 shots = waterShots;

                bros_set_pair_move(pairMove, 0);
                waterShots = shots;
                break;
            }

            case PAIR_MOVE_MINI:
            case PAIR_MOVE_UNDERGROUND:
            case PAIR_MOVE_BARREL:
                bros_set_pair_move(pairMove, 0);

                /* a bro rides the barrel, and both bros are on it */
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

            /* surfing: both bros ride, one of them on the board */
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

            /* the buttons go back to how they were before the room changed */
            if (newRoom)
            {
                *bros[0]->button = marioButton;
                *bros[1]->button = luigiButton;
            }
        }
        else if (resetsAction)
        {
            /* a reset action: no jump and no pair move */
            pairMove = PAIR_MOVE_NONE;
            front->reset_jump();
            if (front->zOffset > 0)
                front->zOffset = 0;

            /* the other bro walks back to the lead bro, when they are together */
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

        /* the map and the palette fader go on again */
        reset_vblank_handlers();
        map->resume();
        fader->resume();

        /* the script starts at the entry script, but not after a screen that tore the room down */
        if (!tornDown)
        {
            FieldScript *runner = this->script;
            ScriptAddr script;

            /* the entry script is the one set for the entry, else the zone's own */
            if (runsEnterScript)
            {
                script = enterScript;
                if (script == 0)
                    script = (zoneTable->enterScript[3] << 24) | (zoneTable->enterScript[2] << 16) |
                             (zoneTable->enterScript[1] << 8) | zoneTable->enterScript[0];
            }
            else
            {
                script = (u32)gRoomDefaultScript;
            }

            runner->start_room(script);
        }
        else
        {
            tornDown = 0;
        }

        /* the objects get the map; new objects settle onto the tiles */
        for (i = 0; i < entryCount; i++)
        {
            Enemy *e = enemies[i];

            e->map = map;
            if (e->type == FIELD_OBJ_ENEMY && e->body != NULL)
                e->body->map = map;

            if (newRoom || fromSave || firstLoad)
            {
                entries[i]->settle_on_tiles(1);
            }
        }

        /* the water shots get the map too */
        for (j = 0; j < ROOM_SHOTS; j++)
            this->shots[j]->map = map;
        if (pairMove == PAIR_MOVE_SURF)
            front->cellX = front->cellY = back->cellX = back->cellY = -1;

        /* after a battle the music resumes; otherwise the room's music starts */
        if (startsBattle)
        {
            music_resume(0, -1, 16);
        }
        else if (newRoom || fromSave || firstLoad)
        {
            /* the music when entering: silent, the area's song, or the song of the entry */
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

        /* the room is not new any more; the keys of the buttons follow the lead bro */
        firstLoad = 0;
        runsEnterScript = 0;
        fadedOut = 0;
        buttons[0].key = leader == LEADER_MARIO ? A_BUTTON : B_BUTTON;
        buttons[0].switchKey = leader == LEADER_MARIO ? R_BUTTON : L_BUTTON;
        bro_load_button_icon(front);

        /* a blocked button picture is copied again */
        if (front->button->prevBlocked)
        {
            dma_copy_or_queue(gfx->tiles[4]->dst + 136 * TILE_SIZE_4BPP, OBJ_TILES(126 + front->index * 32),
                              4 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
        }

        /* the second button gets the other key */
        buttons[1].key = leader == LEADER_MARIO ? B_BUTTON : A_BUTTON;
        buttons[1].switchKey = leader == LEADER_MARIO ? L_BUTTON : R_BUTTON;
        bro_load_button_icon(back);

        if (back->button->prevBlocked)
        {
            dma_copy_or_queue(gfx->tiles[4]->dst + 136 * TILE_SIZE_4BPP, OBJ_TILES(126 + back->index * 32),
                              4 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
        }

        /* the room runs now; a join that is under way is kept */
        state = ROOM_RUN;
        if (phase != ROOM_BROS_JOIN)
            phase = ROOM_IDLE;
        if (startsBattle && together)
            bros_line_up(0);

        set_hammer_color();

        /* a suspended room fades in and waits; else its scripts go on */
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

        /* the flags of the screens that were asked for are cleared */
        startsBattle = 0;
        opensSaveMenu = 0;
        opensMap = 0;
        opensShop = 0;
        gameOver = 0;
        menuId = NO_MENU;

        /* the waves start again, and the room is the running screen */
        restart_waves();
        gbplayer_link_open();
        gUnpackTask = NULL;
        gRunningScreen = SCREEN_ROOM;
        break;

    /* the picture fades in from black */
    case ROOM_FADE_IN:
        start_fade(FADE_IN, 8, RGB_BLACK, ALL_PALETTES, ALL_PALETTES);
        this->script->resume();
        sideScript->resume();

        /* the camera scrolls back to the lead bro */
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

    /* the room is loaded: one frame of update */
    case ROOM_RUN:
        update();
        break;
    }
}

/* ==========================================================================
 * One frame of a loaded room
 * ========================================================================== */

/* One frame of a room that is loaded: opens the screen that was asked for, goes on with what the room is
 * doing (Room.phase), lets the bros and the objects move, then moves the camera and places all sprites. */
void Room::update()
{
    FieldObj **parts; /* walks obj->entries or a slice of it */
    WaterShot **shot;
    RoomZone *zone;
    s32 i;

    /* the first screen that was asked for takes over this frame, in this order */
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

    /* a message is shown when its delay has run out */
    if (messageDelay > 0)
    {
        messageDelay--;
        if (phase >= ROOM_ENTER && phase <= ROOM_FILL_WATER && messageDelay == 0)
            messageDue = 1;
    }

    /* the flying state of the last frame is kept */
    prevFlying = flying;

    /* after a battle the camera keeps scrolling to its place */
    if (!inTransition && battleScrolling)
    {
        step_scroll();
        battleScrolling = is_scrolling();
    }

    /* what the room does now, one phase per frame */
    switch (phase)
    {
    case ROOM_IDLE:
        break;

    /* the room starts once the fade has ended and the entry is done */
    case ROOM_ENTER:
        if (fade_running())
            break;
        if (entering)
            break;

        phase = ROOM_PLAY;
        suspended = 0;
        noContacts = 0;
        break;

    /* the bros are under the control of the player */
    case ROOM_PLAY:
        if (restoresColour9 && !fade_running())
        {
            BG_PALETTE(15)[9] = savedColour9;
            restoresColour9 = 0;
            gSys.bgPalDirty |= 1 << 15;
        }

        key_sound_update();
        step_konami_code();

        /* one shoulder button pressed while the other is held: the buttons are reset */
        if (!front->joined && test_keys(KEYS_SHOULDERS_PRESSED))
            bros_reset_buttons(3);
        if (changingPlaces || resumesPairMove)
            break;

        /* the buttons of both bros look at the keys */
        back_bro_check_button((u32)keys);
        front_bro_check_button((u32)keys);
        break;

    /* the back bro walks to the front one, then they are together */
    case ROOM_BROS_JOIN:
        back->step_move(entries);
        if (back->move_running())
            break;

        /* they stop, then walk at the same speed and line up */
        front->speedX = front->speedY = back->speedX = back->speedY = 0;
        front->moveStopsAtObjs = front->moveStopsAtTiles = back->moveStopsAtObjs = back->moveStopsAtTiles = 0;
        front->busy = back->busy = 0;

        back->moveSpeed = front->moveSpeed = front->walkSpeed;
        together = 1;
        bros_line_up(0);

        /* a pair move that waited for the bros to join starts now */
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

    /* the camera scrolls to the other bro, then he leads */
    case ROOM_SWITCH_LEADER:
        step_scroll();
        if (is_scrolling())
            break;

        /* the buttons change their places in their lists */
        if (back->button->savedPosB[0] != -1)
        {
            back->button->listPos[0] = back->button->savedPosB[0];
            back->button->savedPosB[0] = -1;
        }

        front->button->savedPosB[0] = front->button->listPos[0];
        front->button->listPos[0] = 0;
        if (cameraTarget == leader)
            cameraTarget ^= 1;

        /* the other bro leads now; the script learns it */
        leader ^= 1;
        gFieldScript->vars[FIELD_VAR_LEAD_HERO - 16] = leader;
        gFieldScript->vars[FIELD_VAR_CAMERA_TARGET - 16] = cameraTarget;

        front = bros[leader];
        back = bros[leader ^ 1];
        front->leads = 1;
        back->leads = 0;

        /* the lead bro has A and R, the other one B and L */
        front->button->key = A_BUTTON;
        front->button->switchKey = R_BUTTON;
        back->button->key = B_BUTTON;
        back->button->switchKey = L_BUTTON;

        front->busy = 0;
        back->busy = 0;
        bro_update_button(front, 0, 0);
        bro_update_button(back, 0, 0);

        /* the two zones change sides with the bros */
        zone = zones[0];
        zones[0] = zones[1];
        zones[1] = zone;

        phase = ROOM_PLAY;
        suspended = 0;
        break;

    /* the water rises: after a while the water pair move starts */
    case ROOM_FILL_WATER:
        if (--timer > 0)
            break;

        bros_set_pair_move(PAIR_MOVE_WATER, 0);
        front->busy = 0;
        back->busy = 0;
        phase = ROOM_PLAY;
        break;

    /* the room leaves: it fades out first, then does what was asked */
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

        /* the fade has ended: the screen that was asked for opens */
        switch (phase)
        {
        case ROOM_CHANGE_ROOM:
        case ROOM_CHANGE_ROOM_SURFING:
            if (pairMove == PAIR_MOVE_SURF && phase != ROOM_CHANGE_ROOM_SURFING)
            {
                exitDir = front->dir;
                exitHeading = front->heading;
            }

            /* the bros take the exit; surfing keeps the direction */
            front->busy = 0;
            take_exit();
            cameSurfing = phase == ROOM_CHANGE_ROOM_SURFING;
            break;

        /* unloading the room opens the minigame that was asked for */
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

        /* game over and the ending replace the room */
        case ROOM_GAME_OVER:
            request_game_over();
            start_game_over();
            return;

        case ROOM_ENDING:
            request_ending();
            start_ending();
            return;

        /* the room switches: the lead bro changes, the other one is left behind */
        case ROOM_SWITCH_ROOM:
            bro_update_button(front, 0, 0);
            bro_update_button(back, 0, 0);
            leader ^= 1;
            gFieldScript->vars[FIELD_VAR_LEAD_HERO - 16] = leader;

            /* the bro who is left behind is kept with his place */
            back = bros[leader ^ 1];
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

            /* the bros are free again, and the room changes */
            front->busy = 0;
            back->busy = 0;
            change_room(leftRoom, 0, dir, x, y, z + zOffset, 0, 0, -1, true);

            front->leads = 1;
            back->leads = 0;
            break;
        }

        phase = ROOM_IDLE;
        return;

    /* a battle: the screen fades out, then the battle starts */
    case ROOM_BATTLE:
        if (fadedOut)
            break;

        /* the transition to the battle goes on until it is done */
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

    /* the bros' tiredness and the sliding of the buttons are updated */
    bros_update_exhausted();
    slide_buttons();

    if (phase == ROOM_PLAY)
    {
        /* START changes the places of the bros, when neither one jumps */
        if (test_keys(KEYS_CHANGE_PLACES) && !changingPlaces && front->jumpFrame == -1 &&
            back->jumpFrame == -1 && front->action <= ACTION_WALK && back->action <= ACTION_WALK)
        {
            /* the bros may switch; else the buzzer sounds */
            if (maySwitch)
            {
                if (together)
                {
                    /* together, the bros change places only at the same depth */
                    if (front->compare_depth(back) == 0)
                    {
                        play_sound(leader == LEADER_MARIO ? 0x1B : 9, -1);
                        bros_change_places(0);
                    }
                }
                else
                {
                    /* apart: the switch sound plays when no bro is left behind */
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

        /* SELECT opens the menu; while a bro is in an action the buzzer sounds */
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
        /* each object forgets the contacts of the last frame and blinks */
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

        /* the blocks go on with their animation */
        if (blockStart != 0)
        {
            Block **list = &blocks[blockStart];
            s32 j = blockCount;

            for (; j != 0; j--, list++)
            {
                if (!(*list)->disabled)
                    (*list)->step_anim(runCount);
            }
        }

        /* the walkers jump: characters, boards and enemies */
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

        /* the bros change places step by step */
        if (changingPlaces)
            bros_step_change_places();

        /* the bros do not move while the camera scrolls after a battle */
        if (!battleScrolling)
        {
            if (inTransition)
                bros_step_battle_start();
            else if (front->joined)
                bros_update();
            else
                bros_step_walking();
        }

        /* the buttons are checked, then each bro's action goes on */
        bros_check_buttons();
        front->update_doing(pairMove);
        back->update_doing(pairMove);

        /* the tossed enemies keep moving */
        if (enemyCount != 0)
        {
            Enemy **list = &enemies[enemyStart];
            s32 j = enemyCount;

            for (; j != 0; j--, list++)
                (*list)->step_toss();
        }

        /* the water shots move */
        shot = shots;
        for (i = 0; i < ROOM_SHOTS; i++, shot++)
            (*shot)->step(entries, entryCount);
    }

    if (!inTransition || gfxState <= 0)
    {
        /* the camera follows the lead bro, but not while the room changes */
        if (phase != ROOM_CHANGE_ROOM && phase != ROOM_CHANGE_ROOM_SURFING && cameraFollows && !scrollMode)
        {
            camera_update(cameraTarget);
        }

        /* the camera is the scroll plus the shake */
        camX = scrollX + shakeX;
        camY = scrollY + shakeY;

        /* the camera stays inside the map */
        if (camX < 0)
            camX = 0;
        else if (camX > mapWidth - SCREEN_WIDTH)
            camX = mapWidth - SCREEN_WIDTH;

        if (camY < 0)
            camY = 0;
        else if (camY > mapHeight - SCREEN_HEIGHT)
            camY = mapHeight - SCREEN_HEIGHT;

        /* objects go to their places on the screen; in a transition they do not move */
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

        /* the water shots are placed too */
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
        s32 prio;
        FieldObj *support;

        /* side by side, one bro is drawn on top, as drawnInFront says */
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
            if (prio < back->sprite->prio0)
                back->sprite->prio0 = prio;
            if (prio < back->sprite->prio1)
                back->sprite->prio1 = prio;

            if (prio < back->attached->prio0)
                back->attached->prio0 = prio;
            if (prio < back->attached->prio1)
                back->attached->prio1 = prio;

            if (back->sprite->depth >= support->sprite->depth)
                back->sprite->depth = support->sprite->depth - 1;
            if (back->attached->depth >= support->sprite->depth)
                back->attached->depth = support->sprite->depth - 1;
        }

        /* the bro further back on the screen is sorted first */
        if (front->posY / ONE_PIXEL < back->posY / ONE_PIXEL ||
            (front->posY / ONE_PIXEL == back->posY / ONE_PIXEL && drawnInFront == 2))
        {
            front->sort_among(entries, entryCount);
            back->sort_among(entries, entryCount);
        }
        else
        {
            back->sort_among(entries, entryCount);
            FieldObj **list = entries;
            front->sort_among(pairMove == PAIR_MOVE_UNDERGROUND ? list + 1 : list,
                              pairMove == PAIR_MOVE_UNDERGROUND ? entryCount - 1 : entryCount);
        }

        /* popups move along; the keys held while a bro touches something are kept */
        place_popups();
        sprites_step_anims();
        if (front->sides || front->contact)
            contactKeys = keys->held;
    }

    /* the map is aimed at the camera */
    map->aim_camera(camX, camY);

    /* a message is shown at the top or the bottom, as set */
    if (messageDue)
    {
        u8 *text = gfx->message;

        script->show_window(!messageAtBottom ? 4 : 116, text, 0);
        messageDue = 0;
    }
}

/* ==========================================================================
 * Vertical blank handlers and backups
 * ========================================================================== */

static void run_vblank_handlers(void)
{
    for (s32 i = 0; i < 2; i++)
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
    CpuCopy32(gGameVars, backup->vars, sizeof(RoomBackup));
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
    CpuCopy32(backup->vars, gGameVars, sizeof(RoomBackup));
    maySwitch = backup->maySwitch;
    playerSteers = backup->playerSteers;
    leader = backup->leader;
    joinsOnTouch = backup->joinsOnTouch;

    together = backup->together;
    switching = backup->switching;
    joinsOnLeave = backup->joinsOnLeave;
    backup->taken = 0;
}

/* ==========================================================================
 * Contacts of the bros and the objects
 * ========================================================================== */

/* Lets every person, sign and enemy look at what it touches: the bros first, as far as they can be touched
 * in the state they are in, then the other objects. Broken barrels and rocks vanish. */
void Room::step_contacts()
{
    s32 first;
    FieldObj **slot;

    /* characters look at the bros first, then at the other objects */
    if (charStart != 0)
    {
        u32 remaining;

        slot = &entries[charStart];

        for (remaining = charCount; remaining != 0; remaining--)
        {
            /* the bros touch the character, unless they are changing places */
            if (!changingPlaces)
            {
                if (pairMove != PAIR_MOVE_UNDERGROUND)
                    (*slot)->resolve_contacts(&entries[leader], 1, 0);

                /* the other bro counts too, unless the bros walk together (not underground) */
                if (!together || pairMove == PAIR_MOVE_UNDERGROUND)
                {
                    (*slot)->resolve_contacts(&entries[leader ^ 1], 1, 0);
                }
            }

            /* then the character looks at all objects from the third entry on */
            (*slot)->resolve_contacts(&entries[2], entryCount - 2, 0);
            slot++;
        }
    }

    /* signs and boards look at the objects too */
    if (boardStart != 0)
    {
        FieldObj **slot = &entries[boardStart];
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

    /* the enemies look at the objects, then stop blinking */
    if (enemyStart != 0)
    {
        Enemy **slot = &enemies[enemyStart];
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
            (*slot)->end_blink();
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

    /* a broken barrel or rock is hidden once its animation is done */
    if (first > 0)
    {
        u32 remaining;

        slot = &entries[first];

        remaining = barrelCount + rockCount;
        while (remaining != 0)
        {
            FieldObj *e = *slot;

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

    /* the first object is the first entry of the first list that has objects */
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
        FieldObj **slot = &entries[first];
        u32 remaining = entryCount - first;

        while (remaining != 0)
        {
            /* each object ends its move, stops at the tiles, updates its depth and its action, in that
             * order */
            (*slot)->check_move_end();
            (*slot)->stop_at_tiles();
            (*slot)->update_depth(entries, 0);
            (*slot)->update_action();
            remaining--;
            slot++;
        }
    }
}

/* ==========================================================================
 * Where a bro's box overlaps an object
 * ========================================================================== */

/* Which bros' boxes overlap that of object `idx`: bit 0 for Mario, bit 1 for Luigi. */
u32 Room::bros_touching(u32 idx)
{
    u8 mask;
    FieldObj *subject = entries[idx];

    /* the box of the object: its left side, its height and its depth */
    mask = 0;
    s32 leftS = subject->posX - (subject->boxWidth >> 1);
    s32 yS = subject->posY + subject->boxOfsY;
    s32 depthS = subject->posZ;

    /* the height above the ground counts in the depth */
    if (subject->zOffset > 0 || (subject->zOffset < 0 && subject->prev.zOffset < 0))
        depthS += subject->zOffset;

    /* each of the two bros must overlap the object in all three directions */
    for (s32 k = 0; k < 2; k++)
    {
        s32 hi;
        s32 lo;
        FieldObj *other = entries[k];
        u32 fullO = other->boxWidth;
        s32 leftO = other->posX - (fullO >> 1);

        /* the overlap in width, from the left edge of the box further left */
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

        /* the overlap in height on the ground */
        s32 yO = other->posY + other->boxOfsY;
        if (yO > yS)
            hi = yS - (yO - other->boxDepth);
        else
            hi = yO - (yS - subject->boxDepth);

        if (hi <= 0)
            continue;

        /* the overlap in depth, counting the height of the other object */
        s32 depthO = other->posZ;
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

/* ==========================================================================
 * Keys the player presses
 * ========================================================================== */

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
        KeyRecord *keys = this->keys;

        if ((keys->held & (L_BUTTON | R_BUTTON)) == 0)
        {
            BroButtonState *bro = front->button;

            if (keys->pressed & bro->key)
                return true;
        }

        break;
    }

    case KEYS_BACK_BUTTON:
    {
        KeyRecord *keys = this->keys;

        if ((keys->held & (L_BUTTON | R_BUTTON)) == 0)
        {
            BroButtonState *bro = back->button;

            if (keys->pressed & bro->key)
                return true;
        }

        break;
    }

    case KEYS_FRONT_SWITCH:
    {
        KeyRecord *keys = this->keys;
        BroButtonState *bro = back->button;

        if (keys->held & bro->switchKey)
            break;

        bro = front->button;
        if (keys->pressed & bro->switchKey)
            return true;

        break;
    }

    case KEYS_BACK_SWITCH:
    {
        KeyRecord *keys = this->keys;
        BroButtonState *bro = front->button;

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
        if ((gSys.keys[KEY_SLOT_PAD].held & (L_BUTTON | R_BUTTON)) == (L_BUTTON | R_BUTTON))
            return true;

        break;
    }

    return false;
}

/* Follows the Konami code: up to half a second between the keys, then it starts over. Returns 1 when it is
 * complete; nothing in the game uses that. */
bool Room::step_konami_code()
{
    if (gSys.keys[KEY_SLOT_PAD].pressed != 0)
    {
        if (gSys.keys[KEY_SLOT_PAD].pressed == gKonamiCodeKeys[konamiPos])
        {
            konamiPos++;

            /* the last key: the code is complete, and it starts over */
            if (konamiPos == sizeof(gKonamiCodeKeys) / sizeof(gKonamiCodeKeys[0]))
            {
                konamiPos = 0;
                konamiTimer = -1;
                return true;
            }

            /* the next key must come within half a second (30 frames) */
            konamiTimer = 30;
        }
        else
        {
            konamiPos = 0;
            konamiTimer = -1;
        }
    }

    /* when the time runs out, the code starts over */
    konamiTimer--;
    if (konamiTimer <= 0)
    {
        konamiPos = 0;
        konamiTimer = -1;
    }

    return false;
}

/* ==========================================================================
 * Saving the room and finding bean spots
 * ========================================================================== */

/* Writes what the save file keeps of the room: how the bros act together, and where each of them is. */
void Room::write_save()
{
    SaveRoom *saved = &gSaveFile->slots[gSaveSlotCtl.bits.slot].data.room;

    saved->cameraFollows = cameraFollows;
    saved->maySwitch = maySwitch;
    saved->playerSteers = playerSteers;
    saved->leader = leader;
    saved->joinsOnTouch = joinsOnTouch;
    saved->together = together;

    /* the shots, the pair move and the camera target are saved too */
    saved->waterShots = waterShots;
    saved->pairMove = pairMove;
    saved->cameraTarget = cameraTarget;
    saved->switching = switching;
    saved->joinsOnLeave = joinsOnLeave;
    saved->keyMask = gKeySoundMask;

    /* the bro in front is saved in the leader's slot, with its room, direction and place in whole pixels */
    SaveBro *lead = &saved->bros[leader];
    lead->room = room;
    lead->dir = front->dir;
    lead->x = front->posX / ONE_PIXEL;
    lead->y = front->posY / ONE_PIXEL;
    lead->z = front->posZ / ONE_PIXEL;
    lead->zOffset = front->zOffset / ONE_PIXEL;
    SaveBro *partner = &saved->bros[leader ^ 1];

    /* the other bro is the back one, or the bro that left the room earlier */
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
        partner->room = leftBroRoom;
        partner->dir = leftBroDir;
        partner->x = leftBroX / ONE_PIXEL;
        partner->y = leftBroY / ONE_PIXEL;
        partner->z = leftBroZ / ONE_PIXEL;
        partner->zOffset = leftBroZOffset / ONE_PIXEL;
    }
}

/* The number of the bean spot the bro stands on, with 0x80 added if he is only near it, or -1. Mario finds
 * only the hidden ones. */
u32 Room::find_bean_spot(FieldObj *entry)
{
    s32 i;

    if (beanSpotCount != 0)
    {
        BeanSpot *spot = beanSpots;
        s16 x = entry->posX / ONE_PIXEL;
        s16 y = entry->posY / ONE_PIXEL;
        s16 tileZ = entry->posZ / (8 * ONE_PIXEL);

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

            /* a spot is one tile, 16 by 16 pixels */
            s32 left = spot->tileX * 16;
            s32 right = left + 15;
            s32 top = spot->tileY * 16;
            s32 bottom = top + 15;

            /* the spot itself: the tile, without 4 pixels at each side and 7 at the top */
            left += 4;
            right -= 4;
            top += 7;
            if (x >= left && x <= right && y >= top && y <= bottom)
                return i;

            /* near the spot: the area grows by 8 pixels on every side */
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

/* ==========================================================================
 * Popups and the items from blocks
 * ========================================================================== */

/* Shows what comes out of a block or the ground (enum DropKind) rising from a place in the room. If all
 * popups are in use, the one that is furthest on is replaced. */
void Room::show_popup(s32 x, s32 y, s32 z, s32 h, s32 drop, bool unused, bool sound)
{
    if (drop == DROP_NOTHING)
        return;

    RoomPopup *slot = NULL;
    s32 picture = drop - 1;

    /* a hidden popup is used first */
    for (s32 i = 0; i < ROOM_POPUPS; i++)
    {
        if (gfx->popups[i].sprite->hidden)
        {
            slot = &gfx->popups[i];
            break;
        }
    }

    if (slot == NULL)
    {
        s32 furthest = -1;

        for (s32 i = 0; i < ROOM_POPUPS; i++)
        {
            if (gfx->popups[i].sprite->frame > furthest)
            {
                slot = &gfx->popups[i];
                furthest = gfx->popups[i].sprite->frame;
            }
        }
    }

    /* the popup starts at the place, lifted by its height and the z offset */
    x /= ONE_PIXEL;
    y = (y - z - h) / ONE_PIXEL;
    sprite_set_anim(slot->sprite, picture, 0, NULL, 0);
    sprite_enlist(slot->sprite);

    /* the popup vanishes at the end of its animation */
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
void Room::build_item_message(u32 unused, s32 kind, u32 id, u32 flag)
{
    u8 *name = NULL;

    if (kind >= DROP_MUSHROOM && kind <= DROP_GREEN_PEPPER)
    {
        const ItemEntry *item = &gItemTable[id]; /* not used */

        name = gItemTable[id].names[gSys.lang][0];
    }
    else if (kind >= DROP_BEAN)
    {
        const KeyItemEntry *bean = &gBeanTable[id]; /* not used */

        name = gBeanTable[id].names[gSys.lang][0];
    }

    if (name != NULL)
    {
        script->clear_text_box();
        u8 *dst = gfx->message;
        const char *prefix = sItemMessageStart;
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

/* ==========================================================================
 * Palettes and sprites of a loaded room
 * ========================================================================== */

/* Loads the palettes of the room's objects, of the bros in the barrel or the water, and the shared ones. */
void Room::load_palettes(u16 id)
{
    u16 slotMask;
    u16 *palId;

    palId = paletteList = room_objs_palettes(id, &paletteCount);
    for (s32 i = 0; i < paletteCount; i++, palId++)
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
    for (s32 i = 0; i < ROOM_POPUPS; i++)
    {
        gfx->popups[i].sprite = sprite_new(0, SPRITE_POPUPS, 1, -1, -1, -1, -1);
        sprite_set_anim(gfx->popups[i].sprite, 0, -1, NULL, 0);
    }

    entries[leader]->create_sprite(spriteList, paletteList, fader);

    FieldObj *e = entries[leader ^ 1];
    if (e != NULL)
    {
        e->create_sprite(spriteList, paletteList, fader);
    }

    for (s32 i = 2; i < entryCount; i++)
    {
        entries[i]->create_sprite(spriteList, paletteList, fader);
    }

    for (s32 i = 0; i < ROOM_SHOTS; i++)
        shots[i]->create_sprite();
}

/* ==========================================================================
 * Making the objects and blocks of a room
 * ========================================================================== */

/* Makes the objects of object list `def`. The list has the objects of one type next to each other, so the
 * room notes where each type starts and how many it has. Entries 0 and 1 are the bros. A rock that was
 * broken before is not there any more. */
void Room::build_entries(u32 def)
{
    /* the number of objects; then the counters of every kind start at zero */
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

    /* every object of the list is made by its kind */
    for (s32 index = 0; index < entryCount; index++)
    {
        FieldObj *entry;
        u8 kind = room_objs_type(def, index);

        switch (kind)
        {
        case FIELD_OBJ_BRO:
        {
            Bro *bro = new (HEAP_EWRAM, "FPC", true) Bro(def, index);

            /* under water the bros have slower speeds */
            if (underwater)
                bro->set_speeds(0x100, 0x100, 210, 13);
            else
                bro->set_speeds(0x200, 0x200, 0x52C, DEFAULT_GRAVITY);

            bro->button = &buttons[index];
            bros[index] = bro;
            break;
        }

        case FIELD_OBJ_CHAR:
        {
            FieldObj *character = new (HEAP_EWRAM, "FCHR", true) FieldObj(def, index);

            entries[index] = character;
            if (charStart == 0)
                charStart = index;

            charCount++;
            break;
        }

        case FIELD_OBJ_BOARD:
        {
            FieldObj *board = new (HEAP_EWRAM, "FBRD", true) FieldObj(def, index);

            entries[index] = board;
            if (boardStart == 0)
                boardStart = index;

            boardCount++;
            break;
        }

        case FIELD_OBJ_ENEMY:
        {
            Enemy *enemy = new (HEAP_EWRAM, "FMON", true) Enemy(def, index);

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
            FieldObj *barrel = new (HEAP_EWRAM, "FBRL", true) FieldObj(def, index);

            entries[index] = barrel;
            if (barrelStart == 0)
                barrelStart = index;

            barrelCount++;
            break;
        }

        case FIELD_OBJ_ROCK:
            entry = new (HEAP_EWRAM, "FRCK", true) FieldObj(def, index);
            if (test_flag(gGameVars->roomFlags, NULL, entry->defWord1.bits.flagId + FLAG_OBJ_BROKEN_BASE) ==
                1)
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
            OverlayObj *obj = new (HEAP_EWRAM, "FSPL", true) OverlayObj(def, index);

            entries[index] = obj;
            if (screenStart == 0)
                screenStart = index;

            screenCount++;
            break;
        }

        case FIELD_OBJ_BLOCK:
        {
            Block *block = new (HEAP_EWRAM, "FBLK", true) Block(def, index);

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

    /* the lead bro is marked as the leader */
    bros[leader]->leads = 1;

    /* the walkers: characters, then boards, then enemies, one after another */
    u32 firstWalker = charStart;
    if (firstWalker == 0)
    {
        firstWalker = boardStart;
        if (firstWalker == 0)
            firstWalker = enemyStart;
    }

    walkerStart = firstWalker;
    walkerCount = charCount + boardCount + enemyCount;

    /* the water shots are made, one for each slot */
    for (s32 slot = 0; slot < ROOM_SHOTS; slot++)
        shots[slot] = new (HEAP_EWRAM, "FPSB", true) WaterShot(slot);
}

/* Makes the blocks of the map and notes the places where beans are buried. The table starts with its entries
 * (8 bytes each); its address points behind them, to the number of entries, the number of the first one and
 * the way back to it. */
void Room::build_blocks()
{
    u8 *header = blockTable;
    u16 blockId = (header[2] << 8) | header[1];
    s32 count = header[0];
    BlockDef *def = (BlockDef *)(header - ((header[4] << 8) | header[3]));

    /* no bean spot is known yet */
    beanSpotCount = 0;

    /* each entry of the table: blocks become objects, bean spots go to a list of their own */
    for (s32 i = 0; i < count; i++, blockId++, def++)
    {
        u32 tag;
        Block *item;
        u8 type = def->kind;

        /* the hidden bit is not part of the kind */
        switch (type & ~BLOCK_HIDDEN)
        {
        case 0:
        case BLOCK_PER_BRO:
        case BLOCK_SECOND_LOOK:
            item = new (HEAP_EWRAM, "SBLK", true) Block(def, blockId, -1, -1);

            /* a hidden block that can be hit starts invisible */
            if ((type & BLOCK_HIDDEN) && item->hittable)
                item->visible = 0;

            /* the block takes the next free entry */
            item->index = entryCount;
            entries[entryCount] = item;
            if (blockStart == 0)
                blockStart = entryCount;

            blockCount++;
            entryCount++;
            break;

        /* bean spots are no objects: they have a list of their own, and a flag says if they were dug */
        case BEAN_SPOT:
        case BEAN_SPOT_HIDDEN:
            beanSpots[beanSpotCount].hidden = type != BEAN_SPOT;
            beanSpots[beanSpotCount].dug =
                test_flag(gGameVars->roomFlags, NULL, blockId + FLAG_BLOCK_HIT_BASE);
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

/* ==========================================================================
 * Display, fades and wipes
 * ========================================================================== */

/* Sets the display up when the room is loaded or comes back: all backgrounds, no window, the text layer
 * cleared if it was used for something else, the music at its old volume. Bros who are new in the room walk
 * in. */
void Room::restore_display()
{
    REG_BUF_DISPCNT = DISPCNT_OBJ_ON | DISPCNT_BG3_ON | DISPCNT_BG2_ON | DISPCNT_BG1_ON | DISPCNT_BG0_ON |
                      DISPCNT_OBJ_1D_MAP;

    /* background 0 goes back to its saved settings */
    if (restoresBg0)
    {
        REG_BUF_BG0CNT = savedBg0Cnt;
        gMemFill(0, BG_TILES(3, 0), TILE_SIZE_4BPP);
        gMemFill(0, BG_MAP(25), BG_MAP_SIZE);
        restoresBg0 = 0;
    }

    /* no window is shown */
    gBgRequestPtr->win0On = 0;

    /* a new room: the bros walk in when the whole d-pad is held */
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

    /* the button icons hide unless A, B or sideways on the d-pad is held */
    if (iconsForce == ICONS_STAY_AWAY ||
        (iconsForce == ICONS_WITH_KEYS &&
         (gSys.keyMask & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT)) == 0))
    {
        iconsY = ICONS_HIDDEN_Y;
    }

    /* the room starts its entry the first time it is shown */
    if (phase == ROOM_IDLE)
    {
        phase = ROOM_ENTER;
        fromSave = 0;
        afterGameOver = 0;
    }

    /* the music gets its volume back */
    if (restoresVolume)
    {
        music_set_volume(0, savedVolume >> 8, 8);
        restoresVolume = 0;
    }

    /* the timer on the screen is drawn again */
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
    /* the text goes, and the picture is cleared for the wipe */
    script->clear_text_box();
    messageDelay = 0;
    gMemFill(ALL_PIXELS(9), BG_TILES(3, 0), TILE_SIZE_4BPP);
    gMemFill(TWICE(TILEMAP_PALETTE(15)), BG_MAP(25), BG_MAP_SIZE);

    switch (mode)
    {
    case FADE_CIRCLE_OPEN:
        /* opening: the palettes that were changed come back, else all palettes do */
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

    /* the circle: its centre, and a radius that reaches the far corner */
    case FADE_CIRCLE_CLOSE:
        gSys.cpuCopy = 1;
        circleWipe.x = x;
        circleWipe.y = y;
        circleWipe.mode = mode;

        s16 pos = x;
        s16 distX = pos < SCREEN_WIDTH / 2 ? SCREEN_WIDTH - pos : pos;
        pos = y;
        s16 distY = pos < SCREEN_HEIGHT / 2 ? SCREEN_HEIGHT - pos : pos;
        circleWipe.radius = gSqrt(distX * distX + distY * distY);

        wipe = new (HEAP_IWRAM, "WIPE", false) WipeTask(1, "WIPE", mode - FADE_CIRCLE_OPEN + WIPE_CIRCLE_OPEN,
                                                        duration, &circleWipe, 3, 62, room_circle_wipe_done);
        fadeColour = 0;
        break;
    }

    /* the wipe is drawn on background 0, from map block 25 */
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

/* ==========================================================================
 * Freeing the room while another screen is open
 * ========================================================================== */

/* Frees what the room does not need while another screen is open. The objects and the script stay, and the
 * room loads the rest again when it comes back. */
void Room::tear_down()
{
    /* the hands' sounds stop; the keys and the objects are kept for the return */
    bros_stop_hand_sounds();
    step_contacts();
    step_entries();
    savedKeyMask = gSys.keyMask;
    savedDpadTurns = gSys.dpadTurns;
    savedSwapUpDown = gSys.swapUpDown;
    savedSwapRightLeft = gSys.swapRightLeft;

    /* the memory of the wipe, the gradient and the tasks goes */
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

    /* the sprites go if they were made */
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

    /* each object saves its sprite, so that it can be drawn again */
    for (s32 i = 0; i < entryCount; i++)
    {
        entries[i]->save_sprite();
    }

    tornDown = 1;
}

/* ==========================================================================
 * The menu, save, map and shop screens
 * ========================================================================== */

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

    new (HEAP_IWRAM, "SIGN", false) AreaMapScreen(8, "SIGN", room);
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

/* ==========================================================================
 * Waves on an underwater picture
 * ========================================================================== */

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
void Room::show_popup_above(FieldObj *entry, u32 count, bool unused, s32 offset, bool sound)
{
    show_popup(entry->posX, entry->posY, entry->posZ, entry->zOffset + 15 * ONE_PIXEL + offset * ONE_PIXEL,
               count, unused, sound);
}

void Room::hide_popups()
{
    RoomPopup *popup = gfx->popups;

    for (s32 i = 0; i < ROOM_POPUPS; i++, popup++)
    {
        if (!popup->sprite->hidden)
            sprite_delist(popup->sprite);
    }
}

/* ==========================================================================
 * Battles: start and setup
 * ========================================================================== */

/* The sprites that every room uses: popups, shadows, the pictures of the buttons */
#define SHARED_SPRITES 11

u16 gSharedTileSprites[SHARED_SPRITES] = {
#include "data/field/room/gSharedTileSprites.inc"
};

u16 gSharedTileMapSprites[SHARED_SPRITES] = {
#include "data/field/room/gSharedTileMapSprites.inc"
};

/* by what kind of start a battle has, and which brother leads */
u16 gBattleStartSounds[] = {
#include "data/field/room/gBattleStartSounds.inc"
};

#define ACTIONS_ENDED_BY_EXIT 8

u16 gActionsEndedByExit[ACTIONS_ENDED_BY_EXIT] = {
#include "data/field/room/gActionsEndedByExit.inc"
};

/* A battle begins because `lead` met the enemy `other` (mode: enum BattleStart): stops the enemy and the
 * bros, plays the sound for it and starts the transition. scrolls: the camera first moves to the bros. */
void Room::meet_enemy(u32 mode, Bro *lead, Enemy *other, bool scrolls)
{
    sound_stop_all();
    script->clear_text_box();
    hide_popups();

    messageDelay = 0;
    messageDue = 0;
    battleStart = mode;
    battleEntry = other->index;
    battleBody = lead->contactChild;
    battleBro = lead->index;

    /* the enemy's state is saved as pending before it stops */
    if (!other->statePending)
    {
        u32 saved = other->state;

        other->pendingState = saved;
        other->statePending = 1;
    }

    /* the enemy stands still and stops behaving */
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

    /* the battle number is the enemy's own; the start sound depends on the mode and the bro */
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
    /* the Game Boy Player link is closed for the battle */
    gbplayer_link_close();
    battle.opening = battleStart;

    /* the party: both bros together, Mario leading, or one bro alone */
    if (together)
        battle.party = leader;
    else if (switching)
        battle.party = PARTY_MARIO_LEADS;
    else
        battle.party = PARTY_MARIO_ALONE + battleBro;

    /* the battle remembers which bro leads */
    battle.luigiLeads = battleBro;
    battle.nextBattle = NO_BATTLE;
    music_stop(0);

    for (s32 i = 0; i < 2; i++)
    {
        Bro *part;

        if (i == 0)
            part = front;
        else
            part = back;

        /* only a bro with a saved sprite gets his look back */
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

    /* the room is torn down, then its map is freed */
    tear_down();

    if (map != NULL)
    {
        delete map;
        map = NULL;
    }

    /* the room is loaded again after the battle; the battle screen is the running one */
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
    state = ROOM_LOAD_FADER;
    gRunningScreen = SCREEN_BATTLE;

    /* From now on data is unpacked in the frame task, not at once. */
    if (gUnpackTask == NULL)
        gUnpackTask = unpack_queue_run;

    /* the battle task takes over the frames */
    new (HEAP_IWRAM, "BTL ", false) BattleTask(8, "BTL ", &battle);
}

/* ==========================================================================
 * Leaving the room through an exit
 * ========================================================================== */

/* Takes the bros through the exit into the next room. They come in at the exit's point there, or on the same
 * line as they left on. Actions that cannot go on there are ended first. */
void Room::take_exit()
{
    s32 posX, posY;

    /* no fixed place: the bros come in on the line of the exit, at the exit's offset */
    if (!this->exit->fixedPlace)
    {
        switch (this->exit->dir)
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
        posX = (this->exit->cellX << 12) + 8 * ONE_PIXEL + this->exit->pixelX * ONE_PIXEL;
        posY = (this->exit->cellY << 12) + 15 * ONE_PIXEL + this->exit->pixelY * ONE_PIXEL;
    }

    /* an action that cannot go on in the next room ends the pair move */
    for (u32 i = 0; i < ACTIONS_ENDED_BY_EXIT; i++)
    {
        if (back->action == gActionsEndedByExit[i])
        {
            bros_set_pair_move(PAIR_MOVE_NONE, 0);
            break;
        }
    }

    /* the bros enter the next room on the floor or the upper floor, at most 30 pixels high */
    change_room(this->exit->room, this->exit->walkIn, this->exit->dir, posX, posY,
                this->exit->toUpperFloor == 0 ? ENTER_ON_FLOOR : ENTER_ON_UPPER_FLOOR,
                front->zOffset > 30 * ONE_PIXEL ? 30 * ONE_PIXEL : front->zOffset, 0, ENTER_MUSIC_IF_OTHER,
                true);
    this->exit = NULL;
}

/* Moves the popups along with the camera. */
void Room::place_popups()
{
    RoomPopup *popup = gfx->popups;

    for (s32 i = 0; i < ROOM_POPUPS; i++, popup++)
    {
        if (!popup->sprite->hidden)
        {
            popup->sprite->x = popup->x - camX;
            popup->sprite->y = popup->y - camY;
        }
    }
}

/* ==========================================================================
 * Loading the tiles of the room
 * ========================================================================== */

/* Unpacks the tiles of the sprites that every room uses, at once. */
void Room::load_shared_tiles()
{
    gUnpackTask = NULL;
    for (s32 i = 0; i < SHARED_SPRITES; i++)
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
    spriteList = room_objs_sprites(bank, &spriteCount);
    gUnpackTask = NULL;
    u16 *idPtr = spriteList;
    for (s32 i = 0; i < spriteCount; i++, idPtr++)
        gfx->roomTiles[i] = sprite_load_tiles(0, *idPtr, -1, 1);

    gUnpackTask = unpack_queue_run;
}

/* Unpacks the frames of the room's own sprites. */
void Room::load_tile_maps()
{
    u16 *p = spriteList;

    for (s32 i = 0; i < spriteCount; i++, p++)
        gfx->roomTileMaps[i] = sprite_load_tile_map(0, *p, -1, 1);
}

/* ==========================================================================
 * Enemies that come back, objects that go
 * ========================================================================== */

/* Brings back the enemies of the room that were defeated. They are taken from entry 2 on, so it works only
 * in rooms where they come first. */
void Room::revive_enemies()
{
    if (enemyStart != 0)
    {
        Enemy **child = &enemies[2];

        for (s32 i = 0; i < enemyCount; i++)
            (*child++)->revive();
    }
}

/* Destroys all objects of the room and the water shots. */
void Room::destroy_entries()
{
    for (s32 i = 0; i < entryCount; i++)
    {
        FieldObj *e = entries[i];

        delete e;
    }

    for (s32 j = 0; j < ROOM_SHOTS; j++)
        delete shots[j];
}

/* ==========================================================================
 * Changing to another room
 * ========================================================================== */

/* Leaves for room `id`, or for another place in the same room. The objects and everything loaded go; the
 * room's task then loads the new room. If the bros are apart, the other one stays behind, unless the script
 * says he comes along. */
void Room::change_room(u16 id, u16 walkIn, u8 dir, s32 x, s32 y, s32 z, s32 zOffset, s32 script, s8 music,
                       bool leavesBro)
{
    /* the hands' sounds stop and the link closes */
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

    /* the room's tasks are deleted; the new room makes them again */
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

    /* the text system closes, and the room's pictures go */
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

    /* the scripts pause and the vblank handler is removed */
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
    this->script->pause();
    sideScript->pause();

    /* the values the new room needs to place the bros */
    entering = walkIn;
    enterDir = dir;
    enterX = x;
    enterY = y;
    enterZ = z;
    enterZOffset = zOffset;
    enterScript = script;
    enterMusic = music;

    /* the sprites go free if they were made */
    if (callbacksPending)
    {
        sprites_free();
        callbacksPending = 0;
    }

    /* the room task loads the new room from the start */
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
    WipeCircle *wipe = shape;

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
    gbplayer_link_close();

    if (gameOver)
    {
        /* the room is taken down: its map is freed and the vblank handler removed */
        tear_down();

        if (map != NULL)
        {
            delete map;
            map = NULL;
        }

        set_irq_callback(IRQ_SLOT_VBLANK, NULL);
        gameOver = 0;
    }

    /* the script variable names the Game Over screen; 0 means none */
    u8 gameOverKind = read_var(VAR_GAME_OVER);
    if (gameOverKind != 0)
    {
        pause();
        state = ROOM_LOAD_FADER;
        new (HEAP_IWRAM, "OVER", false) GameOver(8, "OVER", gameOverKind);
    }
    else
    {
        delete this;
        party_free();
        gMemFill(0, gGameVars, sizeof(GameVars));

        /* with a save in use, its variables and party are loaded and the field starts */
        if (save_slot_in_use())
        {
            gSaveSlotCtl.bits.fromSave = 1;
            save_slot_load_vars();
            party_load();
            field_start(1);
        }
        else
        {
            new (HEAP_IWRAM, "LOAD", false) FileSelect(8, "LOAD", 0);
        }
    }
}

/* ==========================================================================
 * Placing the bros when they enter
 * ========================================================================== */

/* Puts the bros where they come into the room. With no height given they stand on the floor there. A bro who
 * was left behind in this room is where he was; in another room he is not shown. */
void Room::place_bros()
{
    FieldObj *back = this->back;
    FieldObj *front = this->front;

    /* the lead bro is put at the entrance */
    front->posX = enterX;
    front->posY = enterY;
    front->zOffset = enterZOffset;

    /* a given height is used, else the floor is looked up */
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

        /* the floor height is read from the map at the bro's place */
        front->map = map;
        MapTile *tile =
            map->map_tile_heights(front->posX, front->posY, &lowerZ, &middleZ, &upperZ, true, true);

        /* an entrance can be on the upper floor */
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

    /* the previous place is the same, so the bro does not move in the first frame */
    front->prev.posX = front->posX;
    front->prev.posY = front->posY;
    front->prev.posZ = front->posZ;
    front->prev.zOffset = front->zOffset;
    front->dir = enterDir;
    front->heading = enterDir << 5;
    front->refresh_motion(1);

    /* the other bro: with the lead one, or left behind */
    if (back != NULL)
    {
        back->zOffset = front->zOffset;

        /* together or switching: the bros join again */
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

    /* surfing: both take the direction the surf had when they left */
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
    if (idx >= 0)
    {
        s16 prevX = scrollX;
        s16 prevY = scrollY;
        FieldObj *target = entries[idx];
        s16 relX = target->posX / ONE_PIXEL - scrollX;
        s16 relY = (target->posY - target->posZ - target->zOffset) / ONE_PIXEL - scrollY;

        if (relX < followLeft || relX > followRight)
            scrollX = relX + scrollX - SCREEN_WIDTH / 2;
        if (relY < followTop || relY > followBottom)
            scrollY = relY + scrollY - 96;

        camera_update(-1);

        if (snap)
        {
            map->jump_to(scrollX, scrollY);
        }
        else if (prevX != scrollX || prevY != scrollY)
        {
            s16 dx = prevX - scrollX;
            s16 dy = prevY - scrollY;

            /* a jump of 32 pixels or more draws the whole map again; a shorter one only aims the camera */
            if (dx >= 32 || dx <= -32 || dy >= 32 || dy <= -32)
                map->jump_to(scrollX, scrollY);
            else
                map->aim_camera(scrollX, scrollY);
        }

        focusX = relX;

        /* the focus is on the floor the target stands on, or on the height where its jump began */
        s32 floorZ = target->jumpFrame >= 0 ? target->jumpStartZ : target->posZ;
        if (target->zOffset < 0)
            floorZ += target->zOffset;

        focusFloorY = (target->posY - floorZ) / ONE_PIXEL;
        focusY = focusFloorY - (target->posZ + target->zOffset - floorZ) / ONE_PIXEL;
    }

    camX = scrollX + shakeX;
    camY = scrollY + shakeY;
}

/* ==========================================================================
 * The camera follows the bros
 * ========================================================================== */

/* Moves the camera with object `focusIndex` when it leaves the middle part of the screen (Room.followLeft and
 * so on), and keeps the camera on the map. A jump moves it up only near the upper edge. */
void Room::camera_update(s32 focusIndex)
{
    /* the camera follows the focus object, if there is one */
    if (focusIndex >= 0)
    {
        s16 deadBottom;
        s16 deadTop;
        FieldObj *focus = entries[focusIndex];
        s16 prevFocusX = focusX;

        focusX = focus->posX / ONE_PIXEL;
        s16 relX = focusX - scrollX - focus->spriteWidth / 2;
        s16 relRight = relX + focus->spriteWidth;
        u8 deadLeft = !cameraCentered ? followLeft : SCREEN_WIDTH / 2;
        u8 deadRight = !cameraCentered ? followRight : SCREEN_WIDTH / 2;

        /* walking left or right beyond the dead zone moves the camera */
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

        /* up and down: the ground counts, and during a jump the place where it started */
        s32 prevFocusY = focusY;
        s32 floorZ = focus->jumpFrame >= 0 ? focus->jumpStartZ : focus->posZ + focus->zOffset;
        s32 prevFloorZ = focus->jumpFrame >= 0 ? focus->jumpStartZ : focus->prev.posZ + focus->prev.zOffset;
        s32 prevFloorY = (focus->prev.posY - prevFloorZ) / ONE_PIXEL;
        focusFloorY = (focus->posY - floorZ) / ONE_PIXEL;
        focusY = focusFloorY - (focus->posZ + focus->zOffset - floorZ) / ONE_PIXEL;
        s16 relY = focusY - scrollY;

        /* during a jump the camera uses other limits */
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

        s32 scrolledUp = false;

        /* moving up past the top limit scrolls the camera up */
        if (relY < deadTop && focusY < prevFocusY)
        {
            scrollY -= prevFocusY - focusY;
            scrolledUp = true;
        }

        /* otherwise moving down: the camera follows at the bottom limit */
        if (!scrolledUp)
        {
            /* moving toward the bottom of the screen */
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

    /* the scroll stays inside the map */
    if (scrollX < 0)
        scrollX = 0;
    else if (scrollX > mapWidth - SCREEN_WIDTH)
        scrollX = mapWidth - SCREEN_WIDTH;

    if (scrollY < 0)
        scrollY = 0;
    else if (scrollY > mapHeight - SCREEN_HEIGHT)
        scrollY = mapHeight - SCREEN_HEIGHT;
}

/* ==========================================================================
 * Scripts started by touching objects
 * ========================================================================== */

/* Runs the script of `other`, which the bro touched. The script learns from which side the bro touched the
 * object, and what the bro is doing. */
void Room::start_obj_script(Bro *bro, FieldObj *other)
{
    u8 dir = DIR8_UP;
    u8 contact = 0;
    u32 sides = bro->sides;

    /* the side that the bro touched, as the script gets it as a direction */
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

    /* a spit is its own doing */
    if (bro->contactTool == TOOL_SPIT)
    {
        bro->doing = DOING_SPIT;
    }
    else
    {
        /* without a tool touching the object, a hammer action becomes nothing, a mini one becomes mini */
        s8 tool = bro->doing - DOING_HAMMER;

        switch (tool)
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

    /* the object's script starts, with the side, the contact and what the bro does */
    script->start_object_event(bro->contactIndex, other->defWord1.word, dir, contact,
                               bro->doing != DOING_BURIED, bro->doing);
}

/* ==========================================================================
 * Scrolling the camera to a place
 * ========================================================================== */

/* Starts to move the camera to a place on the map, or by a distance. `speed`: in 1/256 pixels per frame, or
 * the number of frames for SCROLL_BY_FRAMES. */
void Room::start_scroll(u32 mode, u32 relative, s32 targetX, s32 targetY, s16 speed)
{
    if (relative == 1)
    {
        targetX += scrollX;
        targetY += scrollY;
    }

    /* the target is kept on the map, so the camera stays on it */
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

    /* by speed, the frames are the distance divided by the speed, plus one */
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

    /* the direction of the scroll is kept as an angle */
    scrollAngle = arc_tan2(scrollFromY - scrollToY, scrollToX - scrollFromX) >> 8;
    scrollMode = mode;
}

/* Moves the camera one step to where Room::start_scroll sent it. */
void Room::step_scroll()
{
    if (scrollMode)
    {
        scrollTime++;
        scrollX = scrollFromX + (scrollToX - scrollFromX) * scrollTime / scrollDuration;
        scrollY = scrollFromY + (scrollToY - scrollFromY) * scrollTime / scrollDuration;
        u32 arrived = 0;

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

/* ==========================================================================
 * Blocked keys and palette fades
 * ========================================================================== */

/* Blocks the keys in `blocked` for everything that looks at the second set of keys. */
void Room::block_keys(u16 blocked)
{
    u16 open = ~blocked & KEYS_ALL;
    u16 stillOpen = gSys.keyMask & open;

    gSys.keyMask = ~blocked & KEYS_ALL;

    if (!keysFiltered)
    {
        gSys.keys[KEY_SLOT_GAME].held |= blocked;
        poll_keys();
        gSys.keys[KEY_SLOT_GAME].pressed &= stillOpen;
        gSys.keys[KEY_SLOT_GAME].released &= stillOpen;
        gSys.keys[KEY_SLOT_GAME].fired &= stillOpen;
    }
    else
    {
        gSys.keys[KEY_SLOT_GAME].held = gSys.keys[KEY_SLOT_PAD].held & open;
        gSys.keys[KEY_SLOT_GAME].pressed = gSys.keys[KEY_SLOT_PAD].pressed & open;
        gSys.keys[KEY_SLOT_GAME].released = gSys.keys[KEY_SLOT_PAD].released & open;
        gSys.keys[KEY_SLOT_GAME].fired = gSys.keys[KEY_SLOT_PAD].fired & open;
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

    mask |= maskHi << 16;
    u16 *shadow = BG_PALETTE(0);
    u16 *palette = palettes;
    u32 bit = 1;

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

/* ==========================================================================
 * Requests for the next screen
 * ========================================================================== */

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

    new (HEAP_IWRAM, "BTL ", false) BattleTask(8, "BTL ", &battle);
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
    new (HEAP_IWRAM, "ENDD", false) Credits(8, "ENDD");
}

/* ==========================================================================
 * Camera targets and palette slots
 * ========================================================================== */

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
    FieldObj *entry = entries[index];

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
void Room::replace_palette(u32 bank, u32 index, s32 slot)
{
    u16 slotMask;

    if (slot != -1)
        obj_palettes_free_at(slot);

    obj_palettes_load(bank, index, 0, 0, 0, &slotMask, slot);
}
