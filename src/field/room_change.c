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
        obj->iconsY = -0x38;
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
        screen_timer_set_gfx(gScreenTimer, gScreenTimer->tile, gScreenTimer->palette);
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
    /* each of these holds its task node first */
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
