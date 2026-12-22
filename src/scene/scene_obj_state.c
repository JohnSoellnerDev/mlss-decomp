/* Scene object state helpers: unload, state and flag setters, palette and table loads, tile DMA,
 * entry sprites and frame handler slots. */

#include "global.h"
#include "struct/room.h"
#include "struct/sprite.h"
#include "struct/stack_arg.h"
#include "system/ram_routines.h"
#include "field/map_loader.h"
#include "field/obj_child_forward.h"
#include "menu/menu_objects.h"
#include "menu/party_stats.h"
#include "scene/obj_blocks.h"
#include "scene/object_defs.h"
#include "scene/scene_modes.h"
#include "scene/scene_obj_state.h"
#include "scene/scene_setup.h"
#include "system/agb_main.h"
#include "text/text_window.h"
#include "struct/sys.h"
#include "agb/libagbsyscall.h"
#include "globals.h"
#include "struct/field_obj.h"
#include "scene/scene_sprites.h"
#include "struct/bro_button.h"

extern void (*gVBlankHandlers[])(void);

#define SPRITE_ENTRY_UNLINKED 0x20 // Sprite.flags bit 5: taken off the sprite list (sprite_delist)

extern const u16 gSharedTileSprites[];
extern void *gBroActionLists[];
extern const u16 gSharedTileMapSprites[];

/* Unloads the scene in obj: disables the serial link, resets slot 0, tears down the object and its
 * text window, releases its resource parts, clears the IRQ callback, and switches the decompression
 * unpack mode (gUnpackTailRoutine) back to queuing jobs. The object is left in state 1; scene_setup is
 * given its old slot, then the slot is cleared to -1. */
void room_start_minigame(struct Room *obj)
{
    serial_link_disable();
    music_stop(0);
    room_tear_down(obj);
    text_window_close();
    if (obj->map != NULL)
    {
        field_map_destroy(obj->map, 3);
        obj->map = NULL;
    }
    set_irq_callback(2, NULL);
    obj->task.state = 1;
    if (gUnpackTailRoutine == NULL)
        gUnpackTailRoutine = decompress_routine_tail;
    scene_setup(obj->minigame);
    obj->minigame = -1;
}

/* Stores the scene slot (-1 when none) in the object's slot byte (0x12B). */
void room_request_minigame(struct Room *obj, s32 slot)
{
    obj->minigame = slot;
}

/* Asks for the shop screen, for buying in or selling to a shop. */
void room_request_shop(struct Room *obj, u32 buying, u32 shop)
{
    obj->opensShop = 1;
    obj->shopBuying = buying;
    obj->shop = shop;
}

/* Asks for the area map (script command 156). */
void room_request_map(struct Room *obj)
{
    obj->opensMap = 1;
}

/* Asks for the save menu. */
void room_request_save_menu(struct Room *obj)
{
    obj->opensSaveMenu = 1;
}

/* Enters scene mode 2: sets the scene's 2-2 flag, switches the scene to state 2 and the flow to
 * gFlowState 2, makes sure block loads are queued (gUnpackTailRoutine = decompress_routine_tail), opens the menu
 * object for state12C >> 2, and stores 0xF8 in the top bits of state12C (its low two bits kept). */
void room_open_menu_after_battle(struct Room *obj)
{
    set_flag_2_2(&obj->task);
    obj->task.state = 2;
    gFlowState = 2;
    if (gUnpackTailRoutine == NULL)
        gUnpackTailRoutine = decompress_routine_tail;
    create_menu_object(obj->menuId, 0);
    obj->menuId = 0x3e;
}

/* Sets the menu id (the top six bits of state12C, read back as state12C >> 2 by create_menu_object); the
 * two low flag bits are kept. */
void room_request_menu(struct Room *obj, u32 menuId)
{
    obj->menuId = menuId;
}

/* Copies each palette whose bit is set in obj->dirtyMask (bits 0-15: BG, 16-31: OBJ) into the palette shadow, shifting the mask down as it goes. */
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

/* Copies each palette whose bit is set in maskLo (BG) and maskHi (OBJ) from the palette shadow into
 * obj->palettes, and marks it dirty in obj->dirtyMask. */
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

/* Set the object's fc mode from its current one: in mode 1 it goes to value + 1, in mode 2 to
   2 - value, and the child display is faded with the same value first. */
void room_resume_fade(struct Room *obj, s32 value)
{
    switch (obj->fadeMode)
    {
    case 1:
        display_run_update(obj->fader, value);
        obj->fadeMode = value + 1;
        break;
    case 2:
        display_run_update(obj->fader, value);
        obj->fadeMode = 2 - value;
        break;
    }
}

/* Runs the child's display_save_frame_count step for an object whose fc mode (bits 3-6 of fc's low byte, see
   room_resume_fade) is 1 or 2. Other modes do nothing. */
void room_hold_fade(struct Room *obj)
{
    switch (obj->fadeMode)
    {
    case 1:
    case 2:
        display_save_frame_count(obj->fader);
        break;
    }
}

/*
 * Syncs the object's dirty blocks and draws its child. The two halves of p5 and p6 go into the palette-control word in
 * gSys (+0x884) and into unkF4 / unkF6. load != 0 loads the dirty blocks, otherwise they are flushed when any is
 * marked. The child gets the pair gGradientColors / gGradientLines when p5 is odd.
 */
void room_fade_palettes(struct Room *obj, u32 loadBlocks, u32 p2, u16 p3, u16 p5, u16 p6)
{
    gSys.palMask |= (p6 << 16) | p5;
    if (loadBlocks == 0)
    {
        if (obj->dirtyMask != 0)
            room_restore_palettes(obj);
    }
    else
    {
        room_keep_palettes(obj, p6, p5);
    }
    obj->unkF4 = p5;
    obj->unkF6 = p6;
    display_start_fade(obj->fader, loadBlocks, p3, p2, p5, p6, (p5 & 1) ? gGradientColors : NULL,
                       (p5 & 1) ? gGradientLines : NULL);
}

/* Copies OAM and palettes with DMA again (gSys.cpuCopy). After the closing wipe, clears the first
 * BG0 tile and shows BG0 in front. */
void room_circle_wipe_done(void *shape)
{
    struct WipeCircle *wipe = shape;

    gSys.cpuCopy = 0;
    if (wipe->mode == 6)
    {
        MEM_FILL(0, (void *)0x0600C000, 0x20);
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(21);
    }
}

/* Destroys an object's children: each entity in entities[] gets its proc called with code 3, then the
 * object's eight heap buffers are freed. */
void room_destroy_entries(struct Room *obj)
{
    s32 j;
    s32 i;

    for (i = 0; i < obj->entryCount; i++)
    {
        struct FieldObj *e = obj->entries[i];

        if (e != NULL)
        {
            OBJ_CALL(e, destroy, 3);
        }
    }
    for (j = 0; j < 8; j++)
        heap_free_b(obj->shots[j]);
}

/* Updates the item children of a scene object: when itemFlag is set, each of the itemCount objects
 * stored from entities[2] on gets enemy_revive. */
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

/* Resolves each id in obj->idTable to its tile block (found or decompressed by sprite_load_tile_map)
 * and stores the block pointers in obj->gfx->ids15C. The counterpart of room_load_tiles, which
 * fills ids5C for the other table. */
void room_load_tile_maps(struct Room *obj)
{
    u16 *p;
    s32 i;

    p = obj->idTable;
    for (i = 0; i < obj->idCount; i++, p++)
        obj->gfx->roomTileMaps[i] = sprite_load_tile_map(0, *p, -1, 1);
}

/* Loads the id table of the given bank into obj: reads the bank's id list, then finds or decompresses
 * the tile block of each id into obj->gfx->ids5C. The decompression queue is off while the blocks
 * are looked up, so they are unpacked at once, and it is switched back on afterwards. */
void room_load_tiles(struct Room *obj, u16 bank)
{
    u16 *idPtr;
    s32 i;

    obj->idTable = (u16 *)bank_data_6bit(bank, &obj->idCount);
    gUnpackTailRoutine = NULL;
    idPtr = obj->idTable;
    for (i = 0; i < obj->idCount; i++, idPtr++)
        obj->gfx->roomTiles[i] = sprite_load_tiles(0, *idPtr, -1, 1);
    gUnpackTailRoutine = decompress_routine_tail;
}

/* Queues the DMA of the scene's two OBJ tile blocks (table->unk0 and table->unk0C, set by
   room_load_shared_tiles) into OBJ VRAM at 0x06010400 and 0x060108C0. */
void room_copy_shared_tiles(struct Room *obj)
{
    dma_copy_or_queue(obj->gfx->tiles[0]->dst, (void *)0x06010400, 0x4C0, 0x20, 0);
    dma_copy_or_queue(obj->gfx->tiles[3]->dst, (void *)0x060108C0, 0x500, 0x20, 0);
}

/* Finds or decodes the records of the 11 ids in gSharedTileMapSprites (bank 0, reused when already
 * loaded) with sprite_load_tile_map and keeps them in obj->gfx->ids2C. */
void room_load_shared_tile_maps(struct Room *obj)
{
    const u16 *id = gSharedTileMapSprites;
    s32 i;

    for (i = 0; i < 11; id++, i++)
        obj->gfx->tileMaps[i] = sprite_load_tile_map(0, *id, -1, 1);
}

/* Finds or makes the tile blocks of the 11 ids in gSharedTileSprites (bank 0, reused when already
 * there) and keeps them as the first 11 pointers of obj->gfx. submit_unpack_job decompresses them
 * at once meanwhile (gUnpackTailRoutine = 0), then goes back to queuing loads. */
void room_load_shared_tiles(struct Room *obj)
{
    const u16 *id;
    s32 i;

    gUnpackTailRoutine = NULL;
    id = gSharedTileSprites;
    for (i = 0; i < 11; id++, i++)
    {
        obj->gfx->tiles[i] = sprite_load_tiles(0, *id, -1, 1);
    }
    gUnpackTailRoutine = decompress_routine_tail;
}

/* Moves the scene's four entry sprites that are still on the sprite list to their map positions
   seen from the camera (camX, camY). */
void room_place_popups(struct Room *obj)
{
    struct RoomPopup *popup = obj->gfx->popups;
    s32 i;

    for (i = 0; i < 4; i++, popup++)
    {
        if ((popup->sprite->flags.byte & SPRITE_ENTRY_UNLINKED) == 0)
        {
            popup->sprite->x = popup->x - obj->camX;
            popup->sprite->y = popup->y - obj->camY;
        }
    }
}

/* Takes the object's four table sprites off the sprite list, skipping any that already are off it. */
void room_hide_popups(struct Room *obj)
{
    s32 i;
    struct RoomGfx *gfx = obj->gfx;
    struct Sprite *sprite;

    for (i = 0; i < 4; i++)
    {
        sprite = gfx->popups[i].sprite;
        if ((sprite->flags.byte & SPRITE_ENTRY_UNLINKED) == 0)
            sprite_delist(sprite);
    }
}

/* Draws descriptor desc through room_show_popup. Words 3-6 of desc give the entry's data and position;
   word 6's pointer is moved by (offset << 8) + 0xF00 before the call. */
void room_show_popup_above(struct Room *obj, struct FieldObj *desc, u32 count, ByteArg flag, s32 offset,
                           ByteArg flagB)
{
    u32 *words = (u32 *)desc;

    room_show_popup(obj, words[3], words[4], words[5], (s32)((u8 *)words[6] + ((offset << 8) + 0xF00)), count,
                    flag, flagB);
}

/* Ends the room's line scroll mode: in mode 0 the map stops its line scroll, then the mode is -1 (none). */
void room_stop_waves(struct Room *obj)
{
    if (obj->waveMode == 0)
        field_map_stop_waves(obj->map);
    obj->waveMode = -1;
}

/* In line scroll mode 0, re-initialises the display of the map (field_map_start_full_waves). */
void room_restart_waves(struct Room *obj)
{
    if (obj->waveMode == 0)
        field_map_start_full_waves(obj->map);
}

/* When flag is 0, re-initialises the display of the map (field_map_start_growing_waves) and starts line scroll mode 0. */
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
    play_sound(0x50, -1);
}

/* Stores handler in frame-handler slot `slot` of gVBlankHandlers (run each frame by run_vblank_handlers),
 * with interrupts off. Nothing is written when the slot already holds that handler. */
void set_vblank_handler(void (*handler)(void), u32 slot)
{
    if (gVBlankHandlers[slot] != handler)
    {
        REG_IME = 0;
        gVBlankHandlers[slot] = handler;
        REG_IME = 1;
    }
}

/* Clears the two per-frame handler slots in gVBlankHandlers, then points IRQ slot 2 at
 * run_vblank_handlers so the slots run on each frame. */
void reset_vblank_handlers(void)
{
    void (*frameHandler)(void) = run_vblank_handlers;
    void (**slots)(void) = gVBlankHandlers;
    s32 i;

    for (i = 0; i < 2; i++)
        slots[i] = NULL;
    set_irq_callback(2, frameHandler);
}

/* Per-frame IRQ callback: runs each frame-handler slot of gVBlankHandlers (0, then 1) that is set. */
void run_vblank_handlers(void)
{
    s32 i;

    for (i = 0; i < 2; i++)
    {
        if (gVBlankHandlers[i] != NULL)
            gVBlankHandlers[i]();
    }
}

/* Clears the scene's object slot table, then sets up its two slots: each takes its pointer pair from
 * gBroActionLists and has its four saved positions cleared (-1). */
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
