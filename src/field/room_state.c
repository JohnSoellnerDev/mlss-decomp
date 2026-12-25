/* The short functions of the room: keys, requests for other screens, palettes, tiles, popups, waves and the
 * handlers of the VBlank interrupt. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "battle/battle_task.h"
#include "field/bros/bro_sounds.h"
#include "field/enemies/enemy_class.h"
#include "field/field_map.h"
#include "field/field_map_anim.h"
#include "field/obj_defs.h"
#include "field/room.h"
#include "field/room_build.h"
#include "field/room_change.h"
#include "field/room_state.h"
#include "gfx/palette_fader.h"
#include "gfx/sprite_alloc.h"
#include "menu/credits.h"
#include "menu/menu_draw.h"
#include "minigame/minigame_start.h"
#include "struct/battle_params.h"
#include "struct/bro_action.h"
#include "struct/credits.h"
#include "struct/field_obj.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "struct/stack_arg.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/unpack_job.h"
#include "struct/wipe_task.h"
#include "system/dma_queue.h"
#include "system/gbplayer.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/sound.h"
#include "system/task.h"
#include "text/text_system.h"

extern const u8 gHeapTagEnding[];

/* The sprites that every room uses: popups, shadows, the pictures of the buttons */
#define SHARED_SPRITES 11

extern void (*gVBlankHandlers[2])(void);
extern const u16 gSharedTileSprites[SHARED_SPRITES];
extern const u16 gSharedTileMapSprites[SHARED_SPRITES];
extern void *gBroActionLists[];

/* Blocks the keys in `blocked` for everything that looks at the second set of keys. */
void room_block_keys(struct Room *room, u16 blocked)
{
    u16 open = ~blocked & KEYS_ALL;
    u16 stillOpen = gSys.keyMask & open;

    gSys.keyMask = ~blocked & KEYS_ALL;

    if (!room->keysFiltered)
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

    room->keysFiltered = 1;
}

/* Loads a palette in place of the one in `slot` (-1: any free slot). */
void room_replace_palette(s32 unused, u32 bank, u32 index, s32 slot)
{
    u16 slotMask;

    if (slot != -1)
        obj_palettes_free_at(slot);
    obj_palettes_load(bank, index, 0, 0, 0, &slotMask, slot);
}

void room_stop_scroll(struct Room *room)
{
    room->scrollUnused = 0;
    room->scrollDuration = 0;
    room->scrollMode = SCROLL_NONE;
}

/* Whether room_start_scroll still moves the camera. */
bool room_is_scrolling(struct Room *room)
{
    return room->scrollMode != SCROLL_NONE;
}

/* Where object `index` is on the screen. */
void room_entry_screen_pos(struct Room *room, u32 index, s32 *screenX, s32 *screenY)
{
    struct FieldObj *entry = room->entries[index];

    *screenX = TO_PIXELS(entry->posX) - room->camX;
    *screenY = TO_PIXELS(entry->posY - entry->posZ - entry->zOffset) - room->camY;
}

void camera_stop_following(struct Room *room)
{
    room->cameraFollows = 0;
}

void camera_start_following(struct Room *room)
{
    room->cameraFollows = 1;
}

/* Starts the ending in place of the room. */
void room_start_ending(struct Room *scene)
{
    gbplayer_link_close();
    if (scene != NULL)
        room_destroy(scene, 3);
    credits_init(heap_new(sizeof(struct Credits), 0, gHeapTagEnding, 0), 8, gHeapTagEnding);
}

void room_request_ending(struct Room *room)
{
    room->startsEnding = 1;
}

void room_request_game_over(struct Room *room)
{
    room->gameOver = 1;
}

/* Goes on with the battle that the last one named as the next. */
void room_start_next_battle(struct Room *room)
{
    room->battle.battle = room->battle.nextBattle;
    room->battle.nextBattle = NO_BATTLE;
    task_pause(&room->task);
    ROOM_GIVE_WAY(room, SCREEN_BATTLE)
    battle_task_init(heap_new(sizeof(struct Task), 0, gHeapTagBattle, 0), 8, gHeapTagBattle, &room->battle);
}

/* Starts the minigame that room_request_minigame asked for. The room comes back when it is over. */
void room_start_minigame(struct Room *room)
{
    gbplayer_link_close();
    music_stop(0);
    room_tear_down(room);
    text_system_close();
    DESTROY_AND_CLEAR(room->map, field_map_destroy)
    set_irq_callback(IRQ_SLOT_VBLANK, NULL);

    room->task.state = ROOM_LOAD_TEXT;
    QUEUE_UNPACKING();
    minigame_start(room->minigame);
    room->minigame = NO_MINIGAME;
}

void room_request_minigame(struct Room *room, s32 slot)
{
    room->minigame = slot;
}

/* Asks for the shop, to buy or to sell. */
void room_request_shop(struct Room *room, u32 buying, u32 shop)
{
    room->opensShop = 1;
    room->shopBuying = buying;
    room->shop = shop;
}

void room_request_map(struct Room *room)
{
    room->opensMap = 1;
}

void room_request_save_menu(struct Room *room)
{
    room->opensSaveMenu = 1;
}

/* Opens the menu that the battle asked for before the room comes back. */
void room_open_menu_after_battle(struct Room *room)
{
    task_pause(&room->task);
    ROOM_GIVE_WAY(room, SCREEN_MENU)
    menu_open(room->menuId, 0);
    room->menuId = NO_MENU;
}

/* Asks for the menu, or for one of its pages (NO_MENU: none). */
void room_request_menu(struct Room *room, u32 menuId)
{
    room->menuId = menuId;
}

/* Puts the palettes that room_keep_palettes kept back. */
void room_restore_palettes(struct Room *room)
{
    if (room->dirtyMask != 0)
    {
        u16 *palette = room->palettes;
        u16 *shadow = BG_PALETTE(0);

        do
        {
            if (room->dirtyMask & 1)
                CpuFastCopy(palette, shadow, PALETTE_SIZE);

            palette += 16;
            shadow += 16;
            room->dirtyMask >>= 1;
        } while (room->dirtyMask != 0);
    }
}

/* Keeps a copy of the palettes in the masks, because a fade is about to change them. */
void room_keep_palettes(struct Room *room, u32 maskHi, u16 maskLo)
{
    u32 mask = maskLo;
    u16 *shadow;
    u16 *palette;
    u32 bit;

    mask |= maskHi << 16;
    shadow = BG_PALETTE(0);
    palette = room->palettes;
    bit = 1;

    while (mask != 0)
    {
        if (mask & 1)
        {
            CpuFastCopy(shadow, palette, PALETTE_SIZE);
            room->dirtyMask |= bit;
        }

        shadow += 16;
        palette += 16;
        bit <<= 1;
        mask >>= 1;
    }
}

/* Goes on with the fade that room_hold_fade stopped, with `reverse` in the other direction. */
void room_resume_fade(struct Room *room, s32 reverse)
{
    switch (room->fadeMode)
    {
    case FADE_IN:
        palette_fade_resume(room->fader, reverse);
        room->fadeMode = reverse + 1;
        break;

    case FADE_OUT:
        palette_fade_resume(room->fader, reverse);
        room->fadeMode = 2 - reverse;
        break;
    }
}

/* Stops a fade of the palettes where it is, until room_resume_fade. */
void room_hold_fade(struct Room *room)
{
    switch (room->fadeMode)
    {
    case FADE_IN:
    case FADE_OUT:
        palette_fade_hold(room->fader);
        break;
    }
}

/* Fades the palettes in the masks to `colour`, or back from it. With palette 0 the background's colour
 * gradient fades too. */
void room_fade_palettes(struct Room *room, u32 closes, u32 frames, u16 colour, u16 bgMask, u16 objMask)
{
    gSys.palMask |= (objMask << 16) | bgMask;

    if (closes == 0)
    {
        if (room->dirtyMask != 0)
            room_restore_palettes(room);
    }
    else
    {
        room_keep_palettes(room, objMask, bgMask);
    }

    room->fadedBgPalettes = bgMask;
    room->fadedObjPalettes = objMask;
    palette_fade_start(room->fader, closes, colour, frames, bgMask, objMask,
                       (bgMask & 1) ? gGradientColors : NULL, (bgMask & 1) ? gGradientLines : NULL);
}

/* The circle is fully open or closed (called by the wipe). When it is open, the text layer is empty again. */
void room_circle_wipe_done(void *shape)
{
    struct WipeCircle *wipe = shape;

    gSys.cpuCopy = 0;
    if (wipe->mode == FADE_CIRCLE_OPEN)
    {
        MEM_FILL(0, BG_TILES(3, 0), TILE_SIZE_4BPP);
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(21);
    }
}

void room_destroy_entries(struct Room *room)
{
    room_free_objs(room);
}

/* Brings back the enemies of the room that were defeated. They are taken from entry 2 on, so it works only
 * in rooms where they come first. */
void room_revive_enemies(struct Room *room)
{
    struct FieldObj **child;
    s32 i;

    if (room->enemyStart != 0)
    {
        child = &room->entries[2];
        for (i = 0; i < room->enemyCount; i++)
            enemy_revive(*child++);
    }
}

/* Unpacks the frames of the room's own sprites. */
void room_load_tile_maps(struct Room *room)
{
    u16 *p;
    s32 i;

    p = room->spriteList;
    for (i = 0; i < room->spriteCount; i++, p++)
        room->gfx->roomTileMaps[i] = sprite_load_tile_map(0, *p, -1, 1);
}

/* Loads the list of the room's sprites and unpacks their tiles at once. */
void room_load_tiles(struct Room *room, u16 bank)
{
    u16 *idPtr;
    s32 i;

    room->spriteList = (u16 *)room_objs_sprites(bank, &room->spriteCount);
    gUnpackTask = NULL;

    idPtr = room->spriteList;
    for (i = 0; i < room->spriteCount; i++, idPtr++)
        room->gfx->roomTiles[i] = sprite_load_tiles(0, *idPtr, -1, 1);

    gUnpackTask = unpack_queue_run;
}

/* Copies the tiles of the popups and the buttons to the video memory. */
void room_copy_shared_tiles(struct Room *room)
{
    dma_copy_or_queue(room->gfx->tiles[0]->dst, OBJ_TILES(32), 38 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
    dma_copy_or_queue(room->gfx->tiles[3]->dst, OBJ_TILES(70), 40 * TILE_SIZE_4BPP, 32, DMA_NEXT_VBLANK);
}

/* Unpacks the frames of the sprites that every room uses. */
void room_load_shared_tile_maps(struct Room *room)
{
    const u16 *id = gSharedTileMapSprites;
    s32 i;

    for (i = 0; i < SHARED_SPRITES; id++, i++)
        room->gfx->tileMaps[i] = sprite_load_tile_map(0, *id, -1, 1);
}

/* Unpacks the tiles of the sprites that every room uses, at once. */
void room_load_shared_tiles(struct Room *room)
{
    const u16 *id;
    s32 i;

    gUnpackTask = NULL;
    id = gSharedTileSprites;
    for (i = 0; i < SHARED_SPRITES; id++, i++)
        room->gfx->tiles[i] = sprite_load_tiles(0, *id, -1, 1);

    gUnpackTask = unpack_queue_run;
}

/* Moves the popups along with the camera. */
void room_place_popups(struct Room *room)
{
    struct RoomPopup *popup = room->gfx->popups;
    s32 i;

    for (i = 0; i < ROOM_POPUPS; i++, popup++)
    {
        if (!popup->sprite->flags.hidden)
        {
            popup->sprite->x = popup->x - room->camX;
            popup->sprite->y = popup->y - room->camY;
        }
    }
}

void room_hide_popups(struct Room *room)
{
    s32 i;
    struct RoomGfx *gfx = room->gfx;
    struct Sprite *sprite;

    for (i = 0; i < ROOM_POPUPS; i++)
    {
        sprite = gfx->popups[i].sprite;
        if (!sprite->flags.hidden)
            sprite_delist(sprite);
    }
}

/* Shows a popup above an object, `offset` pixels higher than usual. */
void room_show_popup_above(struct Room *room, struct FieldObj *entry, u32 count, BoolArg unused, s32 offset,
                           BoolArg sound)
{
    room_show_popup(room, entry->posX, entry->posY, entry->posZ, entry->zOffset + PIXELS(15) + PIXELS(offset),
                    count, unused, sound);
}

/* Ends the waves of an underwater picture. */
void room_stop_waves(struct Room *room)
{
    if (room->waveMode == 0)
        field_map_stop_waves(room->map);
    room->waveMode = -1;
}

/* Starts the waves of the picture again after another screen. */
void room_restart_waves(struct Room *room)
{
    if (room->waveMode == 0)
        field_map_start_full_waves(room->map);
}

/* Lets the picture wave (kind 0 is the only one). */
void room_start_waves(struct Room *room, s32 flag)
{
    if (flag == 0)
    {
        field_map_start_growing_waves(room->map);
        room->waveMode = 0;
    }
}

/* Takes the control of the bros away from the player, so that a script can move them. */
void room_take_control(struct Room *room)
{
    room->playerSteers = 0;
    room->front->u.bro.busy = 1;
}

/* Gives the player the control of the bros back; the one in front walks at the room's speed again. */
void room_give_control(struct Room *room)
{
    room->playerSteers = 1;
    room->front->moveSpeed = room->walkSpeed;
    room->front->u.bro.busy = 0;
}

/* The sound for a button that does nothing now. */
void play_buzzer(struct Room *room)
{
    play_sound(SOUND_BUZZER, -1);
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

void reset_vblank_handlers(void)
{
    void (*frameHandler)(void) = run_vblank_handlers;
    void (**slots)(void) = gVBlankHandlers;
    s32 i;

    for (i = 0; i < 2; i++)
        slots[i] = NULL;

    set_irq_callback(IRQ_SLOT_VBLANK, frameHandler);
}

void run_vblank_handlers(void)
{
    s32 i;

    for (i = 0; i < 2; i++)
    {
        if (gVBlankHandlers[i] != NULL)
            gVBlankHandlers[i]();
    }
}

/* Gives each bro the jump on his button. */
void room_init_buttons(struct Room *room)
{
    s32 slot;

    MEM_FILL(0, room->buttons, sizeof room->buttons);

    for (slot = 0; slot < 2; slot++)
    {
        room->buttons[slot].actionSet = ACTIONS_NORMAL;
        room->buttons[slot].actionLists[0] = gBroActionLists[slot * 2];
        room->buttons[slot].actionLists[1] = gBroActionLists[slot * 2 + 1];

        room->buttons[slot].listPos[0] = 0;
        room->buttons[slot].listPos[1] = 0;
        room->buttons[slot].savedPos[0] = -1;
        room->buttons[slot].savedPos[1] = -1;
        room->buttons[slot].savedPosB[0] = -1;
        room->buttons[slot].savedPosB[1] = -1;

        room->buttons[slot].action = BUTTON_JUMP;
        room->buttons[slot].blockReasons = 0;
    }
}
