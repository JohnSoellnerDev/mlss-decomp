/* Leaving a room and coming back: fades, wipes, menus, shops, the map, battles, exits and the lost game. */

#include "global.h"
#include "battle/battle_task.h"
#include "field/bros/bros_battle_start.h"
#include "field/bros/bros_state.h"
#include "field/bros/bros_update.h"
#include "field/bros/bros_walk.h"
#include "field/field_map.h"
#include "field/field_map_anim.h"
#include "field/field_map_load.h"
#include "field/room.h"
#include "field/room_change.h"
#include "field/room_state.h"
#include "field/room_update.h"
#include "gfx/palette_fader.h"
#include "gfx/ring_wipe.h"
#include "gfx/screen_wipe.h"
#include "gfx/sprite_alloc.h"
#include "menu/area_map.h"
#include "menu/file_select.h"
#include "menu/game_over_screen.h"
#include "menu/menu_draw.h"
#include "menu/shop_goods.h"
#include "script/field_script.h"
#include "script/script_vars.h"
#include "struct/battle_params.h"
#include "struct/field_obj.h"
#include "struct/file_select.h"
#include "struct/game_over.h"
#include "struct/game_vars.h"
#include "struct/io_shadow.h"
#include "struct/ring_wipe.h"
#include "struct/room.h"
#include "struct/save_file.h"
#include "struct/screen_timer.h"
#include "struct/stack_arg.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/vtable.h"
#include "struct/wipe_task.h"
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
#include "text/text_system.h"

extern const u8 gHeapTagCircleWipe[];
extern const u8 gHeapTagAreaMap[];
extern const u8 gHeapTagGameOver[];
extern const u8 gHeapTagFileScreen[];

/* ==========================================================================
 * Display and fades
 * ========================================================================== */

/* Sets the display up when the room is loaded or comes back: all backgrounds, no window, the text layer
 * cleared if it was used for something else, the music at its old volume. Bros who are new in the room walk
 * in. */
void room_restore_display(struct Room *room)
{
    REG_BUF_DISPCNT = DISPCNT_OBJ_ON | DISPCNT_BG3_ON | DISPCNT_BG2_ON | DISPCNT_BG1_ON | DISPCNT_BG0_ON |
                      DISPCNT_OBJ_1D_MAP;

    if (room->restoresBg0)
    {
        REG_BUF_BG0CNT = room->savedBg0Cnt;
        MEM_FILL(0, BG_TILES(3, 0), TILE_SIZE_4BPP);
        MEM_FILL(0, BG_MAP(25), BG_MAP_SIZE);
        room->restoresBg0 = 0;
    }

    gBgRequestPtr->win0On = 0;

    if (room->newRoom)
    {
        if (room->entering)
        {
            if ((gSys.keyMask & DPAD_ANY) == DPAD_ANY)
            {
                bros_enter_room(room);
            }
            else if (room->pairMove == PAIR_MOVE_DASH)
            {
                room->pairMove = PAIR_MOVE_NONE;
                bros_set_pair_move(room, PAIR_MOVE_NONE, 0);
            }
        }

        room->newRoom = 0;
    }

    if (room->iconsForce == ICONS_STAY_AWAY ||
        (room->iconsForce == ICONS_WITH_KEYS &&
         (gSys.keyMask & (A_BUTTON | B_BUTTON | DPAD_RIGHT | DPAD_LEFT)) == 0))
    {
        room->iconsY = ICONS_HIDDEN_Y;
    }

    if (room->phase == ROOM_IDLE)
    {
        room->phase = ROOM_ENTER;
        room->fromSave = 0;
        room->afterGameOver = 0;
    }

    if (room->restoresVolume)
    {
        music_set_volume(0, room->savedVolume >> 8, 8);
        room->restoresVolume = 0;
    }

    if (gScreenTimer->shown)
        screen_timer_set_gfx(gScreenTimer, gScreenTimer->tile, gScreenTimer->palette);
    task_resume(&gScreenTimer->task);
}

/* Loads the palettes of the picture that is about to open again. Colour 9 of the text's palette stays black
 * until the picture is open. */
static inline void room_prepare_opening(struct Room *room)
{
    if (room->dirtyMask != 0)
    {
        gSys.objPalDirty = room->dirtyMask >> 16;
        gSys.bgPalDirty = room->dirtyMask;
        gSys.palMask = room->dirtyMask;
        room_restore_palettes(room);
    }
    else
    {
        gSys.objPalDirty = ALL_PALETTES;
        gSys.bgPalDirty = ALL_PALETTES;
        gSys.palMask = BG_AND_OBJ_PALETTES;
    }

    room_restore_display(room);
    room->savedColour9 = BG_PALETTE(15)[9];
    room->restoresColour9 = 1;
}

/* Opens or closes the picture (enum RoomFade): with a fade of the palettes in the masks to or from `colour`,
 * or with the rings. */
void room_start_fade(struct Room *room, u32 mode, u32 frames, u16 colour, u16 bgMask, u16 objMask)
{
    switch (mode)
    {
    case FADE_IN:
        room_restore_display(room);
        /* fall through */

    case FADE_OUT:
        room->fadeColour = colour;
        room_fade_palettes(room, (mode != FADE_IN) ? 4 : 0, frames, colour, bgMask, objMask);
        break;

    case FADE_RINGS_OPEN:
        room_prepare_opening(room);
        /* fall through */

    case FADE_RINGS_CLOSE:
    case FADE_RINGS_CLOSE_2:
        BG_PALETTE(15)[9] = 0;
        gSys.bgPalDirty |= 1 << 15;
        ring_wipe_start(room->ringWipe, mode - FADE_RINGS_CLOSE);
        room->fadeColour = 0;
        break;
    }

    room->fadeMode = mode;
}

/* Opens or closes the picture with a circle around (x, y). It gets as large as the way from there to the
 * farthest corner of the screen. */
void room_start_circle_wipe(struct Room *room, u32 mode, u32 duration, s16 x, s16 y)
{
    s16 pos;
    s16 distX;
    s16 distY;

    field_script_clear_text_box(room->script);
    room->messageDelay = 0;
    MEM_FILL(ALL_PIXELS(9), BG_TILES(3, 0), TILE_SIZE_4BPP);
    MEM_FILL(TWICE(TILEMAP_PALETTE(15)), BG_MAP(25), BG_MAP_SIZE);

    switch (mode)
    {
    case FADE_CIRCLE_OPEN:
        room_prepare_opening(room);
        /* fall through */

    case FADE_CIRCLE_CLOSE:
        gSys.cpuCopy = 1;
        room->circleWipe.x = x;
        room->circleWipe.y = y;
        room->circleWipe.mode = mode;
        pos = x;

        distX = pos < SCREEN_WIDTH / 2 ? SCREEN_WIDTH - pos : pos;
        pos = y;
        distY = pos < SCREEN_HEIGHT / 2 ? SCREEN_HEIGHT - pos : pos;
        room->circleWipe.radius = SQRT(distX * distX + distY * distY);
        room->wipe = NEW(wipe_init(heap_new(sizeof(struct WipeTask), 0, gHeapTagCircleWipe, 0), 1,
                                   gHeapTagCircleWipe, mode - FADE_CIRCLE_OPEN + WIPE_CIRCLE_OPEN, duration,
                                   &room->circleWipe, 3, 62, room_circle_wipe_done));
        room->fadeColour = 0;
        break;
    }

    BG_PALETTE(15)[9] = 0;
    gSys.bgPalDirty |= 1 << 15;
    gBgRequestPtr->bg0Vofs = 0;
    gBgRequestPtr->bg0Hofs = 0;
    REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(3) | BGCNT_SCREENBASE(25);
    gBgRequestPtr->bg0On = 1;
    room->fadeMode = mode;
}

/* Whether the picture is still opening or closing. */
bool room_fade_running(struct Room *room)
{
    if (room->fadeMode <= FADE_OUT)
    {
        return palette_fade_state(room->fader) != PALETTE_FADE_NONE;
    }
    else if (room->fadeMode >= FADE_RINGS_CLOSE && room->fadeMode <= FADE_RINGS_CLOSE_2)
    {
        u8 busy = room->ringWipe->active;

        if (busy)
            busy = 1;
        return busy;
    }
    else if (room->fadeMode >= FADE_CIRCLE_OPEN && room->fadeMode <= FADE_CIRCLE_CLOSE)
    {
        bool running = task_is_linked(&room->wipe->task);

        return running;
    }
}

/* ==========================================================================
 * Leaving for a menu, the map or a shop
 * ========================================================================== */

static inline void trigger_task_destroy(struct Task *task, u32 flags)
{
    task->vtable = gRoomTriggerTaskClass;
    task_remove(task, flags);
}

/* The music plays at half its volume while another screen is open; room_restore_display turns it up again. */
static inline void room_lower_music(struct Room *room)
{
    room->savedVolume = gSys.musicVol[0];
    music_set_volume(0, (FULL_VOLUME + 1) / 2, 8);
    room->restoresVolume = 1;
}

/* Frees what the room does not need while another screen is open. The objects and the script stay, and the
 * room loads the rest again when it comes back. */
void room_tear_down(struct Room *room)
{
    s32 i;

    bros_stop_hand_sounds(room);
    room_step_contacts(room);
    room_step_entries(room);
    room->savedKeyMask = gSys.keyMask;
    room->savedDpadTurns = gSys.dpadTurns;
    room->savedSwapUpDown = gSys.swapUpDown;
    room->savedSwapRightLeft = gSys.swapRightLeft;
    DESTROY_AND_CLEAR(room->ringWipe, ring_wipe_destroy)
    DESTROY_AND_CLEAR(room->gradient, map_gradient_destroy)

    DESTROY_AND_CLEAR(room->entryTask, trigger_task_destroy)
    DESTROY_AND_CLEAR(room->oamTask, task_remove)
    field_script_free_text(room->script);
    if (room->callbacksPending)
    {
        sprites_free();
        room->callbacksPending = 0;
    }

    DESTROY_AND_CLEAR(room->fader, palette_fader_destroy)

    /* each of these holds its task node first */
    task_pause(&room->script->base->task);
    task_pause(&room->sideScript->base->task);
    task_pause(&room->task);

    for (i = 0; i < room->entryCount; i++)
    {
        OBJ_CALL(room->entries[i], saveSprite);
    }

    room->tornDown = 1;
}

/* Opens the menu (Room.menuId) or one of its pages. */
void room_open_menu(struct Room *room)
{
    task_pause(&gScreenTimer->task);
    gbplayer_link_close();
    room_lower_music(room);
    room_tear_down(room);
    field_map_clear_vram(room->map);
    task_pause(&room->map->task);
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
    ROOM_GIVE_WAY(room, SCREEN_MENU)
    menu_open(room->menuId, 0);
}

/* Opens the save menu. */
void room_open_save_menu(struct Room *room)
{
    task_pause(&gScreenTimer->task);
    gbplayer_link_close();
    room_lower_music(room);
    room_tear_down(room);
    field_map_clear_vram(room->map);
    task_pause(&room->map->task);
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
    ROOM_GIVE_WAY(room, SCREEN_MENU)
    menu_open(-1, 1);
}

/* Opens the map of the area. */
void room_open_map(struct Room *room)
{
    gbplayer_link_close();
    room_lower_music(room);
    room_tear_down(room);
    DESTROY_AND_CLEAR(room->map, field_map_destroy)
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
    ROOM_GIVE_WAY(room, SCREEN_MENU)
    area_map_create(heap_new(sizeof(struct AreaMapScreen), 0, gHeapTagAreaMap, 0), 8, gHeapTagAreaMap,
                    room->room);
}

/* Opens the shop that room_request_shop asked for. */
void room_open_shop(struct Room *room)
{
    gbplayer_link_close();
    room_lower_music(room);
    room_tear_down(room);
    DESTROY_AND_CLEAR(room->map, field_map_destroy)
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
    ROOM_GIVE_WAY(room, SCREEN_MENU)
    shop_open(room->shopBuying, room->shop);
}

/* ==========================================================================
 * Starting a battle
 * ========================================================================== */

extern const u16 gBattleStartSounds[];

/* A battle begins because `lead` met the enemy `other` (mode: enum BattleStart): stops the enemy and the
 * bros, plays the sound for it and starts the transition. scrolls: the camera first moves to the bros. */
void room_meet_enemy(struct Room *room, u32 mode, struct FieldObj *lead, struct FieldObj *other,
                     BoolArg scrollsArg)
{
    struct RoomPopup *popup;
    u8 scrolls = scrollsArg.value;
    s32 i;
    u32 bro;

    sound_stop_all();
    field_script_clear_text_box(room->script);

    popup = room->gfx->popups;
    for (i = 0; i < ROOM_POPUPS; i++, popup++)
    {
        if (!popup->sprite->flags.hidden)
            sprite_delist(popup->sprite);
    }

    room->messageDelay = 0;
    room->messageDue = 0;
    room->battleStart = mode;
    room->battleEntry = other->index;
    room->battleBody = lead->u.bro.contactChild;
    bro = lead->index;
    room->battleBro = bro;

    if (!other->u.enemy.statePending)
    {
        u32 saved = other->state;

        other->u.enemy.pendingState = saved;
        other->u.enemy.statePending = 1;
    }

    other->state = OBJ_STATE_STILL;
    other->u.enemy.behaves = 0;

    if (other->u.enemy.body != NULL && other->u.enemy.body->active)
    {
        if (!other->u.enemy.body->u.body.statePending)
        {
            u32 saved = other->u.enemy.body->state;

            other->u.enemy.body->u.body.pendingState = saved;
            other->u.enemy.body->u.body.statePending = 1;
        }

        other->u.enemy.body->state = OBJ_STATE_STILL;
    }

    room->touchedBattleId = other->defWord1.word & 0x3FF;
    play_sound(gBattleStartSounds[room->battleStart * 2 + lead->index], -1);

    room->scrollsBack = room->battleScrolling = scrolls;
    room_start_battle_transition(room, 0, 1);
}

/* Sets up the next battle, against entries[index] (its body when `body` is set): room_start_battle starts it.
 * start is an enum BattleStart, bro the index of the one who met the enemy. */
void room_set_battle(struct Room *room, u32 battle, u8 index, u8 body, u32 start, u32 background, u32 music,
                     u32 staysAfterWin, u32 staysAfterFlight, u32 mayLose, u32 bro)
{
    room->battle.battle = battle;
    room->battle.background = background;
    room->battle.music = music;

    room->staysAfterWin = staysAfterWin;
    room->staysAfterFlight = staysAfterFlight;
    room->mayLose = mayLose;
    room->battleEntry = index;
    room->battleBody = body;
    room->battleStart = start;
    room->battleBro = bro;

    room->startsBattle = 1;
}

/* Starts the battle of room_set_battle. The bros get back the look they had before the transition. */
void room_start_battle(struct Room *room)
{
    struct FieldObj *part;
    s32 i;

    gbplayer_link_close();
    room->battle.opening = room->battleStart;

    if (room->together)
        room->battle.party = room->leader;
    else if (room->switching)
        room->battle.party = PARTY_MARIO_LEADS;
    else
        room->battle.party = PARTY_MARIO_ALONE + room->battleBro;

    room->battle.luigiLeads = room->battleBro;
    room->battle.nextBattle = NO_BATTLE;
    music_stop(0);

    for (i = 0; i < 2; i++)
    {
        if (i == 0)
            part = room->front;
        else
            part = room->back;

        if (!part->spriteSave.valid)
            continue;

        part->spriteKind = part->u.bro.savedSpriteKind;
        part->dir = part->u.bro.savedDir;

        part->sprite->oam.flipX = part->spriteSave.flipX;
        part->sprite->priority.prio0 = part->spriteSave.prio0;
        part->sprite->priority.prio1 = part->spriteSave.prio1;
        part->sprite->flags.mode = part->spriteSave.mode;
        part->sprite->flags.animDone = part->spriteSave.animDone;
        part->sprite->flags.hold = part->spriteSave.hold;
        part->sprite->anim = part->spriteSave.anim;
        part->sprite->frame = part->spriteSave.frame;
        part->sprite->frameTime = part->spriteSave.frameTime;
        part->sprite->animTime = part->spriteSave.animTime;
        part->sprite->scaleX = part->spriteSave.scaleX;
        part->sprite->scaleY = part->spriteSave.scaleY;
        part->spriteSave.valid = 0;
        part->shapeLoaded = 0;
    }

    room_tear_down(room);
    DESTROY_AND_CLEAR(room->map, field_map_destroy)
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
    ROOM_GIVE_WAY(room, SCREEN_BATTLE)
    battle_task_init(heap_new(sizeof(struct Task), 0, gHeapTagBattle, 0), 8, gHeapTagBattle, &room->battle);
}

/* ==========================================================================
 * Exits, other rooms and the game over
 * ========================================================================== */

#define ACTIONS_ENDED_BY_EXIT 8

extern const u16 gActionsEndedByExit[ACTIONS_ENDED_BY_EXIT];

/* Takes the bros through the exit into the next room. They come in at the exit's point there, or on the same
 * line as they left on. Actions that cannot go on there are ended first. */
void room_take_exit(struct Room *room)
{
    struct RoomExit *exit;
    s32 posX;
    s32 posY;
    u32 i;

    exit = room->exit;
    if (!exit->fixedPlace)
    {
        switch ((u32)exit->dir)
        {
        case DIR8_UP:
        case DIR8_DOWN:
            posX = room->exitOffsetX;
            posY = PIXELS(15);
            break;

        case DIR8_RIGHT:
        case DIR8_LEFT:
            posX = PIXELS(8);
            posY = room->exitOffsetY;
            break;
        }

        posX += room->exit->cellX << 12;
        posY += room->exit->cellY << 12;
    }
    else
    {
        posX = (exit->cellX << 12) + PIXELS(8) + PIXELS(exit->pixelX);
        posY = (exit->cellY << 12) + PIXELS(15) + PIXELS(exit->pixelY);
    }

    for (i = 0; i < ACTIONS_ENDED_BY_EXIT; i++)
    {
        if (room->back->action == gActionsEndedByExit[i])
        {
            bros_set_pair_move(room, PAIR_MOVE_NONE, 0);
            break;
        }
    }

    room_change_room(room, room->exit->room, room->exit->walkIn, room->exit->dir, posX, posY,
                     room->exit->toUpperFloor == 0 ? ENTER_ON_FLOOR : ENTER_ON_UPPER_FLOOR,
                     room->front->zOffset > PIXELS(30) ? PIXELS(30) : room->front->zOffset, 0,
                     ENTER_MUSIC_IF_OTHER, true);
    room->exit = NULL;
}

/* Leaves for room `id`, or for another place in the same room. The objects and everything loaded go; the
 * room's task then loads the new room. If the bros are apart, the other one stays behind, unless the script
 * says he comes along. */
void room_change_room(struct Room *room, u16 id, u16 walkIn, u8 dir, s32 x, s32 y, s32 z, s32 zOffset,
                      s32 script, s8 music, BoolArg leavesBro)
{
    u32 leaves = leavesBro.value;

    bros_stop_hand_sounds(room);
    gbplayer_link_close();

    if (leaves == 1 && !room->together && !room->switching && room->leftBro == NO_BRO_LEFT)
    {
        room->leftBro = room->leader ^ 1;
        room->leftBroRoom = room->room;
        room->leftBroDir = room->back->dir;
        room->leftBroX = room->back->posX;
        room->leftBroY = room->back->posY;
        room->leftBroZ = room->back->posZ;
        room->leftBroZOffset = room->back->zOffset;
    }

    room_free_objs(room);

    DESTROY_AND_CLEAR(room->entryTask, trigger_task_destroy)
    DESTROY_AND_CLEAR(room->oamTask, task_remove)
    field_script_free_text(room->script);
    text_system_close();
    DESTROY_AND_CLEAR(room->gradient, map_gradient_destroy)
    DESTROY_AND_CLEAR(room->fader, palette_fader_destroy)
    DESTROY_AND_CLEAR(room->ringWipe, ring_wipe_destroy)
    DESTROY_AND_CLEAR(room->map, field_map_destroy)
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);
    task_pause(&room->script->base->task);
    task_pause(&room->sideScript->base->task);

    room->entering = walkIn;
    room->enterDir = dir;
    room->enterX = x;
    room->enterY = y;
    room->enterZ = z;
    room->enterZOffset = zOffset;
    room->enterScript = script;
    room->enterMusic = music;

    if (room->callbacksPending)
    {
        sprites_free();
        room->callbacksPending = 0;
    }

    room->newRoom = 1;
    room->cameSurfing = 0;
    room->room = id;
    room->runsEnterScript = 1;
    room->fromSave = 0;

    room->task.state = ROOM_LOAD_OBJECTS;
}

/* After a lost battle: shows the Game Over screen of the kind the script variable names. Without one the
 * game starts again from the save, or from the choice of a file if there is none. */
void room_start_game_over(struct Room *room)
{
    u8 gameOverKind;
    void *block;

    gbplayer_link_close();

    if (room->gameOver)
    {
        room_tear_down(room);
        if (room->map != NULL)
        {
            field_map_destroy(room->map, 3);
            room->map = NULL;
        }

        set_irq_callback(IRQ_SLOT_VBLANK, NULL);
        room->gameOver = 0;
    }

    gameOverKind = read_var(VAR_GAME_OVER);
    if (gameOverKind != 0)
    {
        task_pause(&room->task);
        room->task.state = ROOM_LOAD_FADER;
        game_over_init(heap_new(sizeof(struct GameOver), 0, gHeapTagGameOver, 0), 8, gHeapTagGameOver,
                       gameOverKind);
    }
    else
    {
        if (room != NULL)
            room_destroy(room, 3);

        party_free();
        MEM_FILL(0, gGameVars, sizeof(struct GameVars));

        if (save_slot_in_use())
        {
            gSaveSlotCtl.bits.fromSave = 1;
            save_slot_load_vars();
            party_load();
            field_start(1);
        }
        else
        {
            block = heap_new(sizeof(struct FileSelect), 0, gHeapTagFileScreen, 0);
            file_select_create(block, 8, gHeapTagFileScreen, 0);
        }
    }
}
