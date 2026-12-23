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

/* Starts the minigame that room_request_minigame asked for. The room comes back when it is over. */
void room_start_minigame(struct Room *obj)
{
    gbplayer_link_close();
    music_stop(0);
    room_tear_down(obj);
    text_system_close();
    DESTROY_AND_CLEAR(obj->map, field_map_destroy)
    set_irq_callback(2, NULL);
    obj->task.state = ROOM_LOAD_TEXT;
    QUEUE_UNPACKING();
    minigame_start(obj->minigame);
    obj->minigame = NO_MINIGAME;
}

void room_request_minigame(struct Room *obj, s32 slot)
{
    obj->minigame = slot;
}

/* Asks for the shop, to buy or to sell. */
void room_request_shop(struct Room *obj, u32 buying, u32 shop)
{
    obj->opensShop = 1;
    obj->shopBuying = buying;
    obj->shop = shop;
}

void room_request_map(struct Room *obj)
{
    obj->opensMap = 1;
}

void room_request_save_menu(struct Room *obj)
{
    obj->opensSaveMenu = 1;
}

/* Opens the menu that the battle asked for before the room comes back. */
void room_open_menu_after_battle(struct Room *obj)
{
    task_pause(&obj->task);
    ROOM_GIVE_WAY(obj, SCREEN_MENU)
    menu_open(obj->menuId, 0);
    obj->menuId = NO_MENU;
}

/* Asks for the menu, or for one of its pages (NO_MENU: none). */
void room_request_menu(struct Room *obj, u32 menuId)
{
    obj->menuId = menuId;
}

/* Puts the palettes that room_keep_palettes kept back. */
void room_restore_palettes(struct Room *obj)
{
    if (obj->dirtyMask != 0)
    {
        u16 *palette = obj->palettes;
        u16 *shadow = BG_PALETTE(0);

        do
        {
            if (obj->dirtyMask & 1)
                CpuFastCopy(palette, shadow, 0x20);
            palette += 16;
            shadow += 16;
            obj->dirtyMask >>= 1;
        } while (obj->dirtyMask != 0);
    }
}

/* Keeps a copy of the palettes in the masks, because a fade is about to change them. */
void room_keep_palettes(struct Room *obj, u32 maskHi, u16 maskLo)
{
    u32 mask = maskLo;
    u16 *shadow;
    u16 *palette;
    u32 bit;

    mask |= maskHi << 16;
    shadow = BG_PALETTE(0);
    palette = obj->palettes;
    bit = 1;

    while (mask != 0)
    {
        if (mask & 1)
        {
            CpuFastCopy(shadow, palette, 0x20);
            obj->dirtyMask |= bit;
        }
        shadow += 16;
        palette += 16;
        bit <<= 1;
        mask >>= 1;
    }
}

/* The palettes fade on from where they are: `opens` to the picture, else to the colour. */
void room_resume_fade(struct Room *obj, s32 opens)
{
    switch (obj->fadeMode)
    {
    case FADE_IN:
        palette_fade_resume(obj->fader, opens);
        obj->fadeMode = opens + 1;
        break;
    case FADE_OUT:
        palette_fade_resume(obj->fader, opens);
        obj->fadeMode = 2 - opens;
        break;
    }
}

/* Stops a fade of the palettes where it is, until room_resume_fade. */
void room_hold_fade(struct Room *obj)
{
    switch (obj->fadeMode)
    {
    case FADE_IN:
    case FADE_OUT:
        palette_fade_hold(obj->fader);
        break;
    }
}

/* Fades the palettes in the masks to `colour`, or back from it. With palette 0 the background's colour
 * gradient fades too. */
void room_fade_palettes(struct Room *obj, u32 closes, u32 frames, u16 colour, u16 bgMask, u16 objMask)
{
    gSys.palMask |= (objMask << 16) | bgMask;
    if (closes == 0)
    {
        if (obj->dirtyMask != 0)
            room_restore_palettes(obj);
    }
    else
    {
        room_keep_palettes(obj, objMask, bgMask);
    }
    obj->fadedBgPalettes = bgMask;
    obj->fadedObjPalettes = objMask;
    palette_fade_start(obj->fader, closes, colour, frames, bgMask, objMask,
                       (bgMask & 1) ? gGradientColors : NULL, (bgMask & 1) ? gGradientLines : NULL);
}

/* The circle is fully open or closed (called by the wipe). When it is open, the text layer is empty again. */
void room_circle_wipe_done(void *shape)
{
    struct WipeCircle *wipe = shape;

    gSys.cpuCopy = 0;
    if (wipe->mode == FADE_CIRCLE_OPEN)
    {
        MEM_FILL(0, (void *)(VRAM + 0xC000), 0x20);
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(21);
    }
}

void room_destroy_entries(struct Room *obj)
{
    room_free_objs(obj);
}

/* Brings back the enemies of the room that were defeated. They are taken from entry 2 on, so it works only
 * in rooms where they come first. */
void room_revive_enemies(struct Room *obj)
{
    struct FieldObj **child;
    s32 i;

    if (obj->enemyStart != 0)
    {
        child = &obj->entries[2];
        for (i = 0; i < obj->enemyCount; i++)
            enemy_revive(*child++);
    }
}

/* Unpacks the frames of the room's own sprites. */
void room_load_tile_maps(struct Room *obj)
{
    u16 *p;
    s32 i;

    p = obj->spriteList;
    for (i = 0; i < obj->spriteCount; i++, p++)
        obj->gfx->roomTileMaps[i] = sprite_load_tile_map(0, *p, -1, 1);
}

/* Loads the list of the room's sprites and unpacks their tiles at once. */
void room_load_tiles(struct Room *obj, u16 bank)
{
    u16 *idPtr;
    s32 i;

    obj->spriteList = (u16 *)room_objs_sprites(bank, &obj->spriteCount);
    gUnpackMode = NULL;
    idPtr = obj->spriteList;
    for (i = 0; i < obj->spriteCount; i++, idPtr++)
        obj->gfx->roomTiles[i] = sprite_load_tiles(0, *idPtr, -1, 1);
    gUnpackMode = decompress_routine_tail;
}

/* Copies the tiles of the popups and the buttons to the video memory. */
void room_copy_shared_tiles(struct Room *obj)
{
    dma_copy_or_queue(obj->gfx->tiles[0]->dst, (void *)(OBJ_VRAM + 0x400), 0x4C0, 32, 0);
    dma_copy_or_queue(obj->gfx->tiles[3]->dst, (void *)(OBJ_VRAM + 0x8C0), 0x500, 32, 0);
}

/* Unpacks the frames of the sprites that every room uses. */
void room_load_shared_tile_maps(struct Room *obj)
{
    const u16 *id = gSharedTileMapSprites;
    s32 i;

    for (i = 0; i < SHARED_SPRITES; id++, i++)
        obj->gfx->tileMaps[i] = sprite_load_tile_map(0, *id, -1, 1);
}

/* Unpacks the tiles of the sprites that every room uses, at once. */
void room_load_shared_tiles(struct Room *obj)
{
    const u16 *id;
    s32 i;

    gUnpackMode = NULL;
    id = gSharedTileSprites;
    for (i = 0; i < SHARED_SPRITES; id++, i++)
        obj->gfx->tiles[i] = sprite_load_tiles(0, *id, -1, 1);
    gUnpackMode = decompress_routine_tail;
}

/* Moves the popups along with the camera. */
void room_place_popups(struct Room *obj)
{
    struct RoomPopup *popup = obj->gfx->popups;
    s32 i;

    for (i = 0; i < ROOM_POPUPS; i++, popup++)
    {
        if (!popup->sprite->flags.bits.hidden)
        {
            popup->sprite->x = popup->x - obj->camX;
            popup->sprite->y = popup->y - obj->camY;
        }
    }
}

void room_hide_popups(struct Room *obj)
{
    s32 i;
    struct RoomGfx *gfx = obj->gfx;
    struct Sprite *sprite;

    for (i = 0; i < ROOM_POPUPS; i++)
    {
        sprite = gfx->popups[i].sprite;
        if (!sprite->flags.bits.hidden)
            sprite_delist(sprite);
    }
}

/* Shows a popup above an object, `offset` pixels higher than usual. */
void room_show_popup_above(struct Room *obj, struct FieldObj *entry, u32 count, ByteArg unused, s32 offset,
                           ByteArg sound)
{
    room_show_popup(obj, entry->posX, entry->posY, entry->posZ,
                    (s32)((u8 *)entry->zOffset + ((offset << 8) + 0xF00)), count, unused, sound);
}

/* Ends the waves of an underwater picture. */
void room_stop_waves(struct Room *obj)
{
    if (obj->waveMode == 0)
        field_map_stop_waves(obj->map);
    obj->waveMode = -1;
}

/* Starts the waves of the picture again after another screen. */
void room_restart_waves(struct Room *obj)
{
    if (obj->waveMode == 0)
        field_map_start_full_waves(obj->map);
}

/* Lets the picture wave (kind 0 is the only one). */
void room_start_waves(struct Room *obj, s32 flag)
{
    if (flag == 0)
    {
        field_map_start_growing_waves(obj->map);
        obj->waveMode = 0;
    }
}

/* Takes the control of the bros away from the player, so that a script can move them. */
void room_take_control(struct Room *obj)
{
    obj->playerSteers = 0;
    obj->front->u.bro.busy = 1;
}

/* Gives the player the control of the bros back; the one in front walks at the room's speed again. */
void room_give_control(struct Room *obj)
{
    obj->playerSteers = 1;
    obj->front->moveSpeed = obj->walkSpeed;
    obj->front->u.bro.busy = 0;
}

/* The sound for a button that does nothing now. */
void play_buzzer(struct Room *obj)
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
    set_irq_callback(2, frameHandler);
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
void room_init_buttons(struct Room *obj)
{
    s32 slot;

    MEM_FILL(0, obj->buttons, sizeof obj->buttons);
    for (slot = 0; slot < 2; slot++)
    {
        obj->buttons[slot].actionSet = ACTIONS_NORMAL;
        obj->buttons[slot].actionLists[0] = gBroActionLists[slot * 2];
        obj->buttons[slot].actionLists[1] = gBroActionLists[slot * 2 + 1];
        obj->buttons[slot].listPos[0] = 0;
        obj->buttons[slot].listPos[1] = 0;
        obj->buttons[slot].savedPos[0] = -1;
        obj->buttons[slot].savedPos[1] = -1;
        obj->buttons[slot].savedPosB[0] = -1;
        obj->buttons[slot].savedPosB[1] = -1;
        obj->buttons[slot].action = BUTTON_JUMP;
        obj->buttons[slot].blockReasons = 0;
    }
}
