/* Leaves a room for another room or screen, opens and closes the picture, and moves the camera. */

#include "global.h"
#include "struct/ring_wipe.h"
#include "struct/screen_timer.h"
#include "struct/script.h"
#include "struct/room.h"
#include "struct/wipe_task.h"
#include "struct/sprite.h"
#include "struct/io_shadow.h"
#include "struct/sys.h"
#include "struct/stack_arg.h"
#include "field/map_loader.h"
#include "field/obj_entry_update.h"
#include "field/obj_flags.h"
#include "hero/hero_follow.h"
#include "menu/menu_objects.h"
#include "menu/menu_screen.h"
#include "menu/party_stats.h"
#include "scene/entity_update.h"
#include "scene/obj_blocks.h"
#include "scene/pair_frame.h"
#include "scene/scene_modes.h"
#include "scene/scene_obj.h"
#include "scene/scene_obj_state.h"
#include "scene/scene_overlay.h"
#include "scene/world_task.h"
#include "system/agb_main.h"
#include "system/link_window.h"
#include "system/save_game.h"
#include "system/save_slots.h"
#include "text/text_window.h"
#include "text/window.h"
#include "effect/effect_state.h"
#include "field/pair_sub_actions.h"
#include "gfx/screen_wipe.h"
#include "system/ram_routines.h"
#include "agb/libagbsyscall.h"
#include "struct/save_file.h"
#include "struct/field_obj.h"
#include "struct/field_map.h"
#include "struct/map_tile.h"
#include "struct/file_select.h"
#include "struct/game_vars.h"

extern const u8 gHeapTagCircleWipe[];
extern const u8 gHeapTagBattle[];
extern const u8 gHeapTagAreaMap[];
extern const u8 gHeapTagGameOver[];
extern const u8 gHeapTagFileScreen[];
extern const u8 gHeapTagEnding[];

/* Sets the display up when the room is loaded or comes back: all backgrounds, no window, the text layer
 * cleared if it was used for something else, the music at its old volume. Bros who are new in the room walk
 * in. */
void room_restore_display(struct Room *obj)
{
    REG_BUF_DISPCNT = DISPCNT_OBJ_ON | DISPCNT_BG3_ON | DISPCNT_BG2_ON | DISPCNT_BG1_ON | DISPCNT_BG0_ON |
                      DISPCNT_OBJ_1D_MAP;
    if (obj->restoresBg0)
    {
        REG_BUF_BG0CNT = obj->savedBg0Cnt;
        MEM_FILL(0, (void *)(VRAM + 0xC000), 0x20);
        MEM_FILL(0, (void *)(VRAM + 0xC800), 0x800);
        obj->restoresBg0 = 0;
    }
    gBgRequestPtr->win0On = 0;
    if (obj->newRoom)
    {
        if (obj->entering)
        {
            if ((gSys.keyMask & 0xF0) == 0xF0)
            {
                bros_enter_room(obj);
            }
            else if (obj->pairMove == PAIR_MOVE_DASH)
            {
                obj->pairMove = PAIR_MOVE_NONE;
                bros_set_pair_move(obj, PAIR_MOVE_NONE, 0);
            }
        }
        obj->newRoom = 0;
    }
    if (obj->iconsForce == 2 || (obj->iconsForce == 0 && (gSys.keyMask & 0x33) == 0))
    {
        obj->iconsY = -0x38;
    }
    if (obj->phase == ROOM_IDLE)
    {
        obj->phase = ROOM_ENTER;
        obj->fromSave = 0;
        obj->afterGameOver = 0;
    }
    if (obj->restoresVolume)
    {
        music_set_volume(0, obj->savedVolume >> 8, 8);
        obj->restoresVolume = 0;
    }
    if (gScreenTimer->shown)
    {
        screen_timer_set_gfx(gScreenTimer, gScreenTimer->tile, gScreenTimer->palette);
    }
    task_resume(&gScreenTimer->task);
}

/* Loads the palettes of the picture that is about to open again. Colour 9 of the text's palette stays black
 * until the picture is open. */
static inline void room_prepare_opening(struct Room *obj)
{
    if (obj->dirtyMask != 0)
    {
        gSys.objPalDirty = obj->dirtyMask >> 16;
        gSys.bgPalDirty = obj->dirtyMask;
        gSys.palMask = obj->dirtyMask;
        room_restore_palettes(obj);
    }
    else
    {
        gSys.objPalDirty = 0xFFFF;
        gSys.bgPalDirty = 0xFFFF;
        gSys.palMask = 0xFFFFFFFF;
    }
    room_restore_display(obj);
    obj->savedColour9 = BG_PALETTE(15)[9];
    obj->restoresColour9 = 1;
}

/* Opens or closes the picture (enum RoomFade): with a fade of the palettes in the masks to or from `colour`,
 * or with the rings. */
void room_start_fade(struct Room *obj, u32 mode, u32 drawArgA, s32 drawArgBArg, s32 blockMaskLoArg,
                     s32 blockMaskHiArg)
{
    u16 drawArgB = drawArgBArg;
    u16 blockMaskLo = blockMaskLoArg;
    u16 blockMaskHi = blockMaskHiArg;

    switch (mode)
    {
    case FADE_IN:
        room_restore_display(obj);
        /* fall through */
    case FADE_OUT:
        obj->fadeColour = drawArgB;
        room_fade_palettes(obj, (mode != FADE_IN) ? 4 : 0, drawArgA, drawArgB, blockMaskLo, blockMaskHi);
        break;
    case FADE_RINGS_OPEN:
        room_prepare_opening(obj);
        /* fall through */
    case FADE_RINGS_CLOSE:
    case FADE_RINGS_CLOSE_2:
        BG_PALETTE(15)[9] = 0;
        gSys.bgPalDirty |= 1 << 15;
        ring_wipe_start(obj->ringWipe, mode - FADE_RINGS_CLOSE);
        obj->fadeColour = 0;
        break;
    }
    obj->fadeMode = mode;
}

/* Opens or closes the picture with a circle around (x, y). It gets as large as the way from there to the
 * farthest corner of the screen. */
void room_start_circle_wipe(struct Room *obj, u32 mode, u32 duration, s16 x, s16 y)
{
    s16 pos;
    s16 dist_x;
    s16 dist_y;

    field_script_clear_text_box(obj->script);
    obj->messageDelay = 0;
    MEM_FILL(0x99999999, (void *)(VRAM + 0xC000), 0x20);
    MEM_FILL(0xF000F000, (void *)(VRAM + 0xC800), 0x800);
    switch (mode)
    {
    case FADE_CIRCLE_OPEN:
        room_prepare_opening(obj);
        /* fall through */
    case FADE_CIRCLE_CLOSE:
        gSys.cpuCopy = 1;
        obj->circleWipe.x = x;
        obj->circleWipe.y = y;
        obj->circleWipe.mode = mode;
        pos = x;
        dist_x = pos < SCREEN_WIDTH / 2 ? SCREEN_WIDTH - pos : pos;
        pos = y;
        dist_y = pos < SCREEN_HEIGHT / 2 ? SCREEN_HEIGHT - pos : pos;
        obj->circleWipe.radius = SQRT(dist_x * dist_x + dist_y * dist_y);
        STORE_NEW(obj->wipe, wipe_init(heap_new(sizeof(struct WipeTask), 0, gHeapTagCircleWipe, 0), 1,
                                       gHeapTagCircleWipe, mode - FADE_CIRCLE_OPEN + WIPE_CIRCLE_OPEN,
                                       duration, &obj->circleWipe, 3, 0x3E, room_circle_wipe_done));
        obj->fadeColour = 0;
        break;
    }
    BG_PALETTE(15)[9] = 0;
    gSys.bgPalDirty |= 1 << 15;
    gBgRequestPtr->bg0Vofs = 0;
    gBgRequestPtr->bg0Hofs = 0;
    REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(3) | BGCNT_SCREENBASE(25);
    gBgRequestPtr->bg0On = 1;
    obj->fadeMode = mode;
}

/* Whether the picture is still opening or closing. */
u32 room_fade_running(struct Room *obj)
{
    u32 running;

    if (obj->fadeMode <= FADE_OUT)
    {
        running = palette_fade_state(obj->fader);
        if ((u8)running)
            running = 1;
        return running;
    }
    else if (obj->fadeMode >= FADE_RINGS_CLOSE && obj->fadeMode <= FADE_RINGS_CLOSE_2)
    {
        u8 busy = obj->ringWipe->active;

        if (busy)
            busy = 1;
        return busy;
    }
    else if (obj->fadeMode >= FADE_CIRCLE_OPEN && obj->fadeMode <= FADE_CIRCLE_CLOSE)
    {
        return task_is_linked(&obj->wipe->task);
    }
}

static inline void trigger_task_destroy(struct Task *task, u32 flags)
{
    task->vtable = gRoomTriggerTaskClass;
    task_remove(task, flags);
}

/* The music plays at half its volume while another screen is open; room_restore_display turns it up again. */
static inline void room_lower_music(struct Room *obj)
{
    obj->savedVolume = gSys.musicVol[0];
    music_set_volume(0, 0x80, 8);
    obj->restoresVolume = 1;
}

/* Frees what the room does not need while another screen is open. The objects and the script stay, and the
 * room loads the rest again when it comes back. */
void room_tear_down(struct Room *obj)
{
    s32 i;

    bros_stop_hand_sounds(obj);
    room_step_contacts(obj);
    room_step_entries(obj);
    obj->savedKeyMask = gSys.keyMask;
    obj->savedDpadTurns = gSys.dpadTurns;
    obj->savedSwapUpDown = gSys.swapUpDown;
    obj->savedSwapRightLeft = gSys.swapRightLeft;
    DESTROY_AND_CLEAR(obj->ringWipe, ring_wipe_destroy)
    DESTROY_AND_CLEAR(obj->gradient, map_gradient_destroy)
    DESTROY_AND_CLEAR(obj->entryTask, trigger_task_destroy)
    DESTROY_AND_CLEAR(obj->oamTask, task_remove)
    field_script_free_text(obj->script);
    if (obj->callbacksPending)
    {
        sprites_free();
        obj->callbacksPending = 0;
    }
    DESTROY_AND_CLEAR(obj->fader, palette_fader_destroy)
    // each of these holds its task node first
    task_pause(&obj->script->base->task);
    task_pause(&obj->sideScript->base->task);
    task_pause(&obj->task);
    for (i = 0; i < obj->entryCount; i++)
    {
        OBJ_CALL(obj->entries[i], saveSprite);
    }
    obj->tornDown = 1;
}

/* Opens the menu (Room.menuId) or one of its pages. */
void room_open_menu(struct Room *obj)
{
    task_pause(&gScreenTimer->task);
    gbplayer_link_close();
    room_lower_music(obj);
    room_tear_down(obj);
    field_map_clear_vram(obj->map);
    task_pause(&obj->map->task);
    set_irq_callback(2, NULL);
    ROOM_GIVE_WAY(obj, SCREEN_MENU)
    menu_open(obj->menuId, 0);
}

/* Opens the save menu. */
void room_open_save_menu(struct Room *obj)
{
    task_pause(&gScreenTimer->task);
    gbplayer_link_close();
    room_lower_music(obj);
    room_tear_down(obj);
    field_map_clear_vram(obj->map);
    task_pause(&obj->map->task);
    set_irq_callback(2, NULL);
    ROOM_GIVE_WAY(obj, SCREEN_MENU)
    menu_open(-1, 1);
}

/* Opens the map of the area. */
void room_open_map(struct Room *obj)
{
    void *window;

    gbplayer_link_close();
    room_lower_music(obj);
    room_tear_down(obj);
    DESTROY_AND_CLEAR(obj->map, field_map_destroy)
    set_irq_callback(2, NULL);
    ROOM_GIVE_WAY(obj, SCREEN_MENU)
    window = heap_new(0x4C, 0, gHeapTagAreaMap, 0);
    area_map_create(window, 8, gHeapTagAreaMap, obj->room);
}

/* Opens the shop that room_request_shop asked for. */
void room_open_shop(struct Room *obj)
{
    gbplayer_link_close();
    room_lower_music(obj);
    room_tear_down(obj);
    DESTROY_AND_CLEAR(obj->map, field_map_destroy)
    set_irq_callback(2, NULL);
    ROOM_GIVE_WAY(obj, SCREEN_MENU)
    shop_open(obj->shopBuying, obj->shop);
}

extern const u16 gBattleStartSounds[];

/* A battle begins because `lead` met the enemy `other` (mode: enum BattleStart): stops the enemy and the
 * bros, plays the sound for it and starts the transition. flag: the camera first moves to the bros. */
void room_meet_enemy(struct Room *obj, u32 mode, struct FieldObj *lead, struct FieldObj *other, ByteArg flag)
{
    struct RoomPopup *popup;

    u8 f = flag.value;
    s32 i;
    u32 bro;
    u32 scrolls;

    sound_stop_all();
    field_script_clear_text_box(obj->script);
    popup = obj->gfx->popups;
    for (i = 0; i < ROOM_POPUPS; i++, popup++)
    {
        if (!popup->sprite->flags.bits.hidden)
            sprite_delist(popup->sprite);
    }
    obj->messageDelay = 0;
    obj->messageDue = 0;
    obj->battleStart = mode;
    obj->battleEntry = other->index;
    obj->battleBody = lead->u.bro.contactChild;
    bro = lead->index;
    obj->battleBro = bro;
    if (!other->u.enemy.statePending)
    {
        u32 saved = other->state;

        other->u.enemy.pendingState = saved;
        other->u.enemy.statePending = 1;
    }
    other->state = 0;
    other->u.enemy.behaves = 0;
    if (other->u.enemy.body != NULL && other->u.enemy.body->active)
    {
        if (!other->u.enemy.body->u.body.statePending)
        {
            u32 saved = other->u.enemy.body->state;

            other->u.enemy.body->u.body.pendingState = saved;
            other->u.enemy.body->u.body.statePending = 1;
        }
        other->u.enemy.body->state = 0;
    }
    obj->touchedBattleId = other->defWord1.word & 0x3FF;
    play_sound(gBattleStartSounds[obj->battleStart * 2 + lead->index], -1);
    scrolls = f;

    obj->scrollsBack = obj->battleScrolling = scrolls;
    room_start_battle_transition(obj, 0, 1);
}

/* Sets up the next battle, against entries[index] (its body when `body` is set): room_start_battle starts it.
 * start is an enum BattleStart, bro the index of the one who met the enemy. */
void room_set_battle(struct Room *obj, s32 idArg, u8 index, s32 bodyArg, u32 start, u32 background, u32 music,
                     u32 staysAfterWin, u32 staysAfterFlight, u32 mayLose, u32 bro)
{
    u16 id = idArg;
    u8 body = bodyArg;

    obj->battle.battle = id;
    obj->battle.background = background;
    obj->battle.music = music;
    obj->staysAfterWin = staysAfterWin;
    obj->staysAfterFlight = staysAfterFlight;
    obj->mayLose = mayLose;
    obj->battleEntry = index;
    obj->battleBody = body;
    obj->battleStart = start;
    obj->battleBro = bro;
    obj->startsBattle = 1;
}

/* Starts the battle of room_set_battle. The bros get back the look they had before the transition. */
void room_start_battle(struct Room *obj)
{
    struct FieldObj *part;
    s32 i;

    gbplayer_link_close();
    obj->battle.opening = obj->battleStart;
    if (obj->together)
        obj->battle.party = obj->leader;
    else if (obj->switching)
        obj->battle.party = 0;
    else
        obj->battle.party = obj->battleBro + 2;
    obj->battle.luigiLeads = obj->battleBro;
    obj->battle.nextBattle = NO_BATTLE;
    music_stop(0);
    for (i = 0; i < 2; i++)
    {
        if (i == 0)
            part = obj->front;
        else
            part = obj->back;
        if (!part->spriteSave.valid)
            continue;
        part->spriteKind = part->u.bro.savedSpriteKind;
        part->dir = part->u.bro.savedDir;
        part->sprite->oam.flip.x = part->spriteSave.flipX;
        part->sprite->priority.bits.prio0 = part->spriteSave.prio0;
        part->sprite->priority.bits.prio1 = part->spriteSave.prio1;
        part->sprite->flags.bits.mode = part->spriteSave.mode;
        part->sprite->flags.bits.animDone = part->spriteSave.animDone;
        part->sprite->flags.bits.hold = part->spriteSave.hold;
        part->sprite->anim = part->spriteSave.anim;
        part->sprite->frame = part->spriteSave.frame;
        part->sprite->frameTime = part->spriteSave.frameTime;
        part->sprite->animTime = part->spriteSave.animTime;
        part->sprite->scaleX = part->spriteSave.scaleX;
        part->sprite->scaleY = part->spriteSave.scaleY;
        part->spriteSave.valid = 0;
        part->shapeLoaded = 0;
    }
    room_tear_down(obj);
    DESTROY_AND_CLEAR(obj->map, field_map_destroy)
    set_irq_callback(2, NULL);
    ROOM_GIVE_WAY(obj, SCREEN_BATTLE)
    battle_task_init(heap_new(sizeof(struct Task), 0, gHeapTagBattle, 0), 8, gHeapTagBattle, &obj->battle);
}

#define ACTIONS_ENDED_BY_EXIT 8

extern const u16 gActionsEndedByExit[ACTIONS_ENDED_BY_EXIT];

/* Takes the bros through the exit into the next room. They come in at the exit's point there, or on the same
 * line as they left on. Actions that cannot go on there are ended first. */
void room_take_exit(struct Room *obj)
{
    struct RoomExit *exit;
    s32 posX;
    s32 posY;
    u32 i;

    exit = obj->exit;
    if (!exit->fixedPlace)
    {
        switch ((u32)exit->dir)
        {
        case DIR8_UP:
        case DIR8_DOWN:
            posX = obj->exitOffsetX;
            posY = 0xF00;
            break;
        case DIR8_RIGHT:
        case DIR8_LEFT:
            posX = 0x800;
            posY = obj->exitOffsetY;
            break;
        }
        posX += obj->exit->cellX << 12;
        posY += obj->exit->cellY << 12;
    }
    else
    {
        posX = (exit->cellX << 12) + 0x800 + (exit->pixelX << 8);
        posY = (exit->cellY << 12) + 0xF00 + (exit->pixelY << 8);
    }
    for (i = 0; i < ACTIONS_ENDED_BY_EXIT; i++)
    {
        if (obj->back->action == gActionsEndedByExit[i])
        {
            bros_set_pair_move(obj, PAIR_MOVE_NONE, 0);
            break;
        }
    }
    room_change_room(obj, obj->exit->room, obj->exit->walkIn, obj->exit->dir, posX, posY,
                     obj->exit->toUpperFloor == 0 ? ENTER_ON_FLOOR : ENTER_ON_UPPER_FLOOR,
                     obj->front->zOffset > 0x1E00 ? 0x1E00 : obj->front->zOffset, 0, ENTER_MUSIC_IF_OTHER,
                     (u8)1);
    obj->exit = NULL;
}

/* Leaves for room `id`, or for another place in the same room. The objects and everything loaded go; the
 * room's task then loads the new room. If the bros are apart, the other one stays behind, unless the script
 * says he comes along. */
void room_change_room(struct Room *obj, u16 id, u16 walkIn, u8 dir, s32 x, s32 y, s32 z, s32 zOffset,
                      s32 script, s8 music, ByteArg leavesBro)
{
    u32 leaves = leavesBro.value;

    bros_stop_hand_sounds(obj);
    gbplayer_link_close();
    if (leaves == 1 && !obj->together && !obj->switching && obj->leftBro == NO_BRO_LEFT)
    {
        obj->leftBro = obj->leader ^ 1;
        obj->leftBroRoom = obj->room;
        obj->leftBroDir = obj->back->dir;
        obj->leftBroX = obj->back->posX;
        obj->leftBroY = obj->back->posY;
        obj->leftBroZ = obj->back->posZ;
        obj->leftBroZOffset = obj->back->zOffset;
    }
    room_free_objs(obj);
    DESTROY_AND_CLEAR(obj->entryTask, trigger_task_destroy)
    DESTROY_AND_CLEAR(obj->oamTask, task_remove)
    field_script_free_text(obj->script);
    text_system_close();
    DESTROY_AND_CLEAR(obj->gradient, map_gradient_destroy)
    DESTROY_AND_CLEAR(obj->fader, palette_fader_destroy)
    DESTROY_AND_CLEAR(obj->ringWipe, ring_wipe_destroy)
    DESTROY_AND_CLEAR(obj->map, field_map_destroy)
    set_irq_callback(2, NULL);
    task_pause(&obj->script->base->task);
    task_pause(&obj->sideScript->base->task);
    obj->entering = walkIn;
    obj->enterDir = dir;
    obj->enterX = x;
    obj->enterY = y;
    obj->enterZ = z;
    obj->enterZOffset = zOffset;
    obj->enterScript = script;
    obj->enterMusic = music;
    if (obj->callbacksPending)
    {
        sprites_free();
        obj->callbacksPending = 0;
    }
    obj->newRoom = 1;
    obj->cameSurfing = 0;
    obj->room = id;
    obj->runsEnterScript = 1;
    obj->fromSave = 0;
    obj->task.state = ROOM_LOAD_OBJECTS;
}

/* After a lost battle: shows the Game Over screen of the kind the script variable names. Without one the
 * game starts again from the save, or from the choice of a file if there is none. */
void room_start_game_over(struct Room *obj)
{
    u8 gameOverKind;
    void *block;

    gbplayer_link_close();
    if (obj->gameOver)
    {
        room_tear_down(obj);
        if (obj->map != NULL)
        {
            field_map_destroy(obj->map, 3);
            obj->map = NULL;
        }
        set_irq_callback(2, NULL);
        obj->gameOver = 0;
    }
    gameOverKind = read_var(VAR_GAME_OVER);
    if (gameOverKind != 0)
    {
        task_pause(&obj->task);
        obj->task.state = 2;
        block = heap_new(0x68, 0, gHeapTagGameOver, 0);
        game_over_init(block, 8, gHeapTagGameOver, gameOverKind);
    }
    else
    {
        if (obj != NULL)
            room_destroy(obj, 3);
        party_free();
        MEM_FILL(0, gGameVars, sizeof(struct GameVars));
        if (save_slot_in_use() != 0)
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

/* Puts the bros where they come into the room. With no height given they stand on the floor there. A bro who
 * was left behind in this room is where he was; in another room he is not shown. */
void room_place_bros(struct Room *obj)
{
    struct FieldObj *back = obj->back;
    struct FieldObj *front = obj->front;
    s32 x;
    s32 y;

    x = obj->enterX;
    front->posX = x;
    y = obj->enterY;
    front->posY = y;
    front->zOffset = obj->enterZOffset;
    if (obj->enterZ >= 0)
    {
        front->posZ = obj->enterZ;
    }
    else
    {
        s32 lowerZ;
        s32 middleZ;
        s32 upperZ;
        s32 height;
        struct MapTile *tile;

        front->map = obj->map;
        tile = TILE_QUERY_CONST(obj->map, x, y, &lowerZ, &middleZ, &upperZ, (u8)1, (u8)1);
        if (obj->enterZ == ENTER_ON_UPPER_FLOOR)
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
    FIELD_OBJ_SET(front, dir, obj->enterDir);
    front->heading = obj->enterDir << 5;
    OBJ_CALL(front, refreshMotion, 1);
    if (back != NULL)
    {
        back->zOffset = front->zOffset;
        if (obj->together || obj->switching)
        {
            FIELD_OBJ_SET(back, dir, front->dir);
            obj->together = 0;
            bros_join(obj, 1);
            OBJ_CALL(back, refreshMotion, 1);
            obj->leftBro = NO_BRO_LEFT;
        }
        else if (!obj->switching && obj->leftBro != NO_BRO_LEFT)
        {
            if (obj->leftBroRoom == obj->room)
            {
                obj_place(back, obj->leftBroX, obj->leftBroY, obj->leftBroZ + obj->leftBroZOffset, 1, 0);
                back->dir = obj->leftBroDir;
                obj->leftBro = NO_BRO_LEFT;
            }
            else
            {
                obj_set_visible(back, 0);
                obj_set_active(back, 0);
            }
        }
    }
    if (obj->pairMove == PAIR_MOVE_SURF && obj->turnAngle != 0)
    {
        u8 dir = obj->exitDir;

        back->dir = dir;
        front->dir = dir;
        back->heading = obj->exitHeading;
        front->heading = obj->exitHeading;
    }
}

/* Moves the camera onto object `idx`, if it is outside of the part of the screen that it may move in.
 * `snap`: the whole map is drawn again, which is also done for more than 32 pixels. */
void camera_jump_to_entry(struct Room *obj, s32 idx, u32 snap)
{
    struct FieldObj *ent;
    s32 oldX;
    s32 oldY;
    s32 newX;
    s32 camY;
    s16 relX;
    s16 relY;
    s16 dx;
    s16 dy;
    s32 floorZ;

    if (idx >= 0)
    {
        oldX = obj->scrollX;
        oldY = obj->scrollY;
        ent = obj->entries[idx];
        relX = (ent->posX / 0x100) - oldX;
        relY = (((ent->posY - ent->posZ) - ent->zOffset) / 0x100) - oldY;
        if (relX < obj->followLeft || relX > obj->followRight)
            obj->scrollX = relX + oldX - SCREEN_WIDTH / 2;
        if (relY < obj->followTop || relY > obj->followBottom)
        {
            camY = obj->scrollY;
            obj->scrollY = relY + camY - 96;
        }
        camera_update(obj, -1);
        if (snap)
            field_map_jump_to(obj->map, obj->scrollX, obj->scrollY);
        else
        {
            newX = obj->scrollX;
            if ((s16)oldX != (s16)obj->scrollX || (s16)oldY != (s16)obj->scrollY)
            {
                s32 d = ((s16)oldX) - newX;
                s32 newY;
                s32 e;

                dx = d;
                newY = obj->scrollY;
                e = ((s16)oldY) - newY;
                dy = e;
                if (dx >= 32 || dx <= -32 || dy >= 32 || dy <= -32)
                {
                    field_map_jump_to(obj->map, obj->scrollX, obj->scrollY);
                }
                else
                {
                    field_map_aim_camera(obj->map, obj->scrollX, obj->scrollY);
                }
            }
        }
        obj->focusX = relX;
        floorZ = ent->jumpFrame >= 0 ? ent->jumpStartZ : ent->posZ;
        if (ent->zOffset < 0)
            floorZ += ent->zOffset;
        obj->focusFloorY = (ent->posY - floorZ) / 0x100;
        obj->focusY = obj->focusFloorY - (ent->posZ + ent->zOffset - floorZ) / 0x100;
    }
    obj->camX = obj->scrollX + obj->shakeX;
    obj->camY = obj->scrollY + obj->shakeY;
}

/* Moves the camera with object `focus_idx` when it leaves the middle part of the screen (Room.followLeft and
 * so on), and keeps the camera on the map. A jump moves it up only near the upper edge. */
void camera_update(struct Room *obj, s32 focus_idx)
{
    struct FieldObj *focus;
    s16 prev_cell_x;
    s32 prev_y;
    s16 rel_x;
    u16 rel_right;
    u8 dead_left;
    u8 dead_right;
    s32 top_y;
    s32 base_y;
    s32 low_y;
    s16 rel_y;
    s16 dead_top;
    s16 dead_bottom;
    s32 scrolled_y;

    if (focus_idx >= 0)
    {
        focus = obj->entries[focus_idx];
        prev_cell_x = obj->focusX;
        obj->focusX = focus->posX / 256;
        rel_x = obj->focusX - obj->scrollX - focus->spriteWidth / 2;
        rel_right = focus->spriteWidth;
        rel_right += rel_x;
        dead_left = !obj->cameraCentered ? obj->followLeft : SCREEN_WIDTH / 2;
        dead_right = !obj->cameraCentered ? obj->followRight : SCREEN_WIDTH / 2;
        if (rel_x < dead_left)
        {
            if (obj->focusX < prev_cell_x)
                obj->scrollX -= prev_cell_x - obj->focusX;
        }
        else if ((s16)rel_right > dead_right)
        {
            if (obj->focusX > prev_cell_x)
                obj->scrollX += obj->focusX - prev_cell_x;
        }

        prev_y = obj->focusY;
        top_y = focus->jumpFrame >= 0 ? focus->jumpStartZ : focus->posZ + focus->zOffset;
        base_y = focus->jumpFrame >= 0 ? focus->jumpStartZ : focus->prev.posZ + focus->prev.zOffset;
        low_y = (focus->prev.posY - base_y) / 256;
        obj->focusFloorY = (focus->posY - top_y) / 256;
        obj->focusY = obj->focusFloorY - (focus->posZ + focus->zOffset - top_y) / 256;
        rel_y = obj->focusY - obj->scrollY;
        if (focus->jumpFrame >= 0)
        {
            dead_top = obj->jumpFollowTop;
            dead_bottom = obj->jumpFollowBottom;
            rel_y -= focus->spriteHeight;
        }
        else
        {
            dead_top = !obj->cameraCentered ? obj->followTop : 100;
            dead_bottom = !obj->cameraCentered ? obj->followBottom : 100;
        }
        scrolled_y = 0;
        if (rel_y < dead_top && obj->focusY < prev_y)
        {
            obj->scrollY -= prev_y - obj->focusY;
            scrolled_y = 1;
        }
        if (!scrolled_y)
        {
            if (focus->posY > focus->prev.posY)
            {
                rel_y = obj->focusY - obj->scrollY;
                if (rel_y > dead_bottom)
                {
                    if (focus->zOffset > 0)
                        obj->scrollY += obj->focusY - prev_y;
                    else
                        obj->scrollY += obj->focusFloorY - low_y;
                }
                else if (focus->jumpFrame >= 0 && focus->posZ == focus->jumpStartZ)
                {
                    if ((s16)(obj->focusFloorY - obj->scrollY) > dead_bottom)
                        obj->scrollY += obj->focusFloorY - low_y;
                }
            }
            else if (focus->posZ + focus->zOffset < focus->prev.posZ + focus->prev.zOffset)
            {
                rel_y = obj->focusY - obj->scrollY;
                if (rel_y > dead_bottom)
                    obj->scrollY += obj->focusY - prev_y;
            }
        }
    }
    if ((s16)obj->scrollX < 0)
        obj->scrollX = 0;
    else if ((s16)obj->scrollX > obj->mapWidth - SCREEN_WIDTH)
        obj->scrollX = obj->mapWidth - SCREEN_WIDTH;
    if ((s16)obj->scrollY < 0)
        obj->scrollY = 0;
    else if ((s16)obj->scrollY > obj->mapHeight - SCREEN_HEIGHT)
        obj->scrollY = obj->mapHeight - SCREEN_HEIGHT;
}

/* Runs the script of `other`, which the bro touched: the script's object is the bro's contact entry, it
 * gets the side of the contact as a facing (and whether it was above or below), and what the bro is doing. */
void room_start_obj_script(struct Room *room, struct FieldObj *bro, struct FieldObj *other)
{
    u8 facing = 0;
    u8 altFacing = 0;
    u32 sides = bro->u.bro.sides;

    switch (sides)
    {
    case OBJ_SIDE_UP:
        facing = DIR8_DOWN;
        break;
    case OBJ_SIDE_RIGHT:
        facing = DIR8_LEFT;
        break;
    case OBJ_SIDE_DOWN:
        break;
    case OBJ_SIDE_LEFT:
        facing = DIR8_RIGHT;
        break;
    }

    switch (bro->u.bro.kind)
    {
    case 1:
        altFacing = 2;
        break;
    case 2:
        altFacing = 1;
        break;
    }

    if (bro->u.bro.contactTool == 3)
    {
        bro->u.bro.doing = DOING_SPIT;
    }
    else
    {
        switch ((s8)(bro->u.bro.doing - DOING_HAMMER))
        {
        case DOING_HAMMER - DOING_HAMMER:
        case DOING_FIREBRAND - DOING_HAMMER:
        case DOING_THUNDERHAND - DOING_HAMMER:
            if (bro->u.bro.contactTool == -1)
                bro->u.bro.doing = DOING_NOTHING;
            break;
        case DOING_MINI_HAMMER - DOING_HAMMER:
        case DOING_MINI_FIREBRAND - DOING_HAMMER:
            if (bro->u.bro.contactTool == -1)
                bro->u.bro.doing = DOING_MINI;
            break;
        }
    }

    field_script_start_object_event(room->script, bro->u.bro.contactIndex, other->defWord1.word, facing,
                                    altFacing, bro->u.bro.doing != DOING_BURIED, bro->u.bro.doing);
}

/* Starts to move the camera to a place on the map, or by a distance. `speed`: in 1/256 pixels per frame for
 * mode 1, else the number of frames. */
void room_start_scroll(struct Room *obj, u32 mode, u32 relative, s32 targetX, s32 targetY, s32 speed)
{
    s16 spd = speed;

    if (relative == 1)
    {
        targetX += (s16)obj->scrollX;
        targetY += (s16)obj->scrollY;
    }
    if (targetX < 0)
    {
        targetX = 0;
    }
    else if (targetX > obj->mapWidth - SCREEN_WIDTH)
    {
        targetX = obj->mapWidth - SCREEN_WIDTH;
    }
    if (targetY < 0)
    {
        targetY = 0;
    }
    else if (targetY > obj->mapHeight - SCREEN_HEIGHT)
    {
        targetY = obj->mapHeight - SCREEN_HEIGHT;
    }
    obj->scrollFromX = obj->scrollX;
    obj->scrollFromY = obj->scrollY;
    obj->scrollToX = targetX;
    obj->scrollToY = targetY;
    if (mode == 1)
    {
        s32 dx = (s16)obj->scrollToX - (s16)obj->scrollFromX;
        s32 dy = (s16)obj->scrollToY - (s16)obj->scrollFromY;
        s32 dist = SQRT(dx * dx + dy * dy);
        s32 frames = (dist << 8) / spd;
        u16 *duration = &obj->scrollDuration;

        *duration = frames + 1;
    }
    else
    {
        obj->scrollDuration = spd;
    }
    obj->scrollTime = 0;
    obj->scrollAngle = arc_tan2(obj->scrollFromY - obj->scrollToY, obj->scrollToX - obj->scrollFromX) >> 8;
    obj->cameraAxes = mode;
}

/* Moves the camera one step to where room_start_scroll sent it. */
void room_step_scroll(struct Room *obj)
{
    u32 arrived;

    if (obj->cameraAxes)
    {
        obj->scrollTime++;
        obj->scrollX = obj->scrollFromX +
                       ((s16)obj->scrollToX - (s16)obj->scrollFromX) * obj->scrollTime / obj->scrollDuration;
        obj->scrollY = obj->scrollFromY +
                       ((s16)obj->scrollToY - (s16)obj->scrollFromY) * obj->scrollTime / obj->scrollDuration;
        arrived = 0;
        if (((s16)obj->scrollToX >= (s16)obj->scrollFromX && (s16)obj->scrollToX <= (s16)obj->scrollX) ||
            ((s16)obj->scrollToX <= (s16)obj->scrollFromX && (s16)obj->scrollToX >= (s16)obj->scrollX))
        {
            obj->scrollX = obj->scrollToX;
            arrived = 1;
        }
        if (((s16)obj->scrollToY >= (s16)obj->scrollFromY && (s16)obj->scrollToY <= (s16)obj->scrollY) ||
            ((s16)obj->scrollToY <= (s16)obj->scrollFromY && (s16)obj->scrollToY >= (s16)obj->scrollY))
        {
            obj->scrollY = obj->scrollToY;
            arrived |= 2;
        }
        if (arrived == 3)
            room_stop_scroll(obj);
    }
}

/* Blocks the keys in `blocked` for everything that looks at the second set of keys. */
void room_block_keys(struct Room *obj, u16 blocked)
{
    u16 open = ~blocked & 0x3FF;
    u16 stillOpen = gSys.keyMask & open;

    gSys.keyMask = ~blocked & 0x3FF;
    if (!obj->keysFiltered)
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
    obj->keysFiltered = 1;
}

/* Loads a palette in place of the one in `slot` (-1: any free slot). */
void room_replace_palette(s32 unused, u32 bank, u32 index, s32 slot)
{
    u16 slotMask;

    if (slot != -1)
        obj_palettes_free_at(slot);
    obj_palettes_load(bank, index, 0, 0, 0, &slotMask, slot);
}

void room_stop_scroll(struct Room *obj)
{
    obj->scrollUnused = 0;
    obj->scrollDuration = 0;
    obj->cameraAxes = 0;
}

/* Whether room_start_scroll still moves the camera. */
u16 room_is_scrolling(struct Room *obj)
{
    u32 pendingAxes = ROOM_BYTE(obj, 0xF9) & 0x3;
    u8 result = pendingAxes;
    while (pendingAxes != 0)
    {
        result = 1;
        break;
    }
    return result;
}

/* Where object `index` is on the screen. */
void room_entry_screen_pos(struct Room *obj, u32 index, s32 *screenX, s32 *screenY)
{
    struct FieldObj *entry = obj->entries[index];

    *screenX = entry->posX / 0x100 - obj->camX;
    *screenY = (entry->posY - entry->posZ - entry->zOffset) / 0x100 - obj->camY;
}

void camera_stop_following(struct Room *obj)
{
    obj->cameraFollows = 0;
}

void camera_start_following(struct Room *obj)
{
    obj->cameraFollows = 1;
}

/* Starts the ending in place of the room. */
void room_start_ending(struct Room *scene)
{
    void *endObj;

    gbplayer_link_close();
    if (scene != NULL)
        room_destroy(scene, 3);
    endObj = heap_new(0x4AC, 0, gHeapTagEnding, 0);
    credits_init(endObj, 8, gHeapTagEnding);
}

void room_request_ending(struct Room *obj)
{
    obj->startsEnding = 1;
}

void room_request_game_over(struct Room *obj)
{
    obj->gameOver = 1;
}

/* Goes on with the battle that the last one named as the next. */
void room_start_next_battle(struct Room *obj)
{
    obj->battle.battle = obj->battle.nextBattle;
    obj->battle.nextBattle = NO_BATTLE;
    task_pause(&obj->task);
    ROOM_GIVE_WAY(obj, SCREEN_BATTLE)
    battle_task_init(heap_new(sizeof(struct Task), 0, gHeapTagBattle, 0), 8, gHeapTagBattle, &obj->battle);
}
