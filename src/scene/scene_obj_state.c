/* Scene object state helpers: unload, state and flag setters, palette and table loads, tile DMA,
 * entry sprites and frame handler slots. */

#include "global.h"
#include "struct/entity.h"
#include "struct/bit1_bits.h"
#include "structs.h"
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


/* What a pair unit's sprite (SubObjA.sprite) holds at 4 and 6. */
struct SubSprite
{
    u8 filler0[4];
    u16 scale4; /* 0x100: 1.0 */
    u16 scale6;
};

/* SubObjA.anim368. */
struct SubAnim
{
    u8 state;
    u8 nextState; /* set instead of state while state is 1 or 2 */
    u8 filler2[0x10 - 0x2];
    s8 unk10;
    u8 filler11;
    s8 unk12;
    u8 filler13;
    s8 unk14;
};

/* One of the pair's two units (SceneObj.subA / subB). */
struct SubObjA
{
    u8 filler0[4];
    s16 unk4;
    u8 filler6[0xC - 0x6];
    s32 unkC;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x34 - 0x1C];
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    s32 unk40;
    u8 filler44[0x54 - 0x44];
    u8 unk54; /* 0 for the first of the pair */
    u8 filler55[0x20D - 0x55];
    u8 flags20D;
    u8 filler20E[0x210 - 0x20E];
    u8 flags210;
    u8 filler211;
    u8 flags212;
    u8 filler213;
    u8 flags214;
    u8 filler215[0x23B - 0x215];
    u8 unk23B;
    u8 filler23C[0x23E - 0x23C];
    u16 half23E;
    u16 half240;
    u8 filler242[0x260 - 0x242];
    u16 half260;
    u8 filler262[0x294 - 0x262];
    struct SubSprite *sprite;
    u8 filler298[0x351 - 0x298];
    u8 flags351;
    u8 flags352;
    u8 filler353[0x358 - 0x353];
    u8 flags358;
    u8 filler359;
    u8 flags35A;
    u8 flags35B;
    u8 filler35C[0x368 - 0x35C];
    struct SubAnim *anim368;
    void *aux36C;
};

struct DmaSource
{
    u8 filler0[8];
    void *data;
};

struct ObjSlot
{
    u8 unk0;
    u8 filler1;
    u8 unk2;
    u8 filler3[8 - 3];
    void *ptrA;
    void *ptrB;
    u8 unk10;
    u8 unk11;
    u8 unk12[4];
    u8 unk16 : 7;
    u8 flag16 : 1;
    u8 filler17;
};

struct SceneObj
{
    u8 state;
    u8 filler1[0x1C - 0x01];
    struct SceneTable *table;
    u8 filler20[0x24 - 0x20];
    u8 *blocks;
    void *entities[32];
    void *heapBufs[8];
    u16 *idTable;
    u8 filler0CC[0xF0 - 0xCC];
    u32 dirtyMask;
    u16 unkF4;
    u16 unkF6;
    u8 keyFlags;
    u8 pending;
    u8 filler0FA;
    u8 flagsFB;
    u16 fc;
    u8 filler0FE[0x100 - 0xFE];
    u16 half100;
    u8 filler102[0x10B - 0x102];
    u8 childCount;
    u8 idCount;
    u8 filler10D[0x112 - 0x10D];
    u8 itemFlag;
    u8 itemCount;
    u8 filler114[0x12B - 0x114];
                s8 slot; // 0x12B: the object's scene slot (set_scene_slot)
      u8 state12C;
    u8 flags12D;
    u8 filler12E[0x200 - 0x12E];
    struct SubObjA *subA;
    struct SubObjA *subB;
    u8 flags208;
    u8 flags209;
    u8 flags20A;
    u8 flags20B;
    struct ObjSlot slots[2];
    u8 filler23C[0x246 - 0x23C];
    u8 mode246;
    u8 filler247[0x26B - 0x247];
    u8 flags26B;
    u8 filler26C[0x274 - 0x26C];
    s16 unk274;
    s16 unk276;
    s16 unk278;
    u16 scrollX;        // view's top-left corner on the map, pixels
    u16 scrollY;
    s16 camX;
    s16 camY;
    u8 filler282[0x286 - 0x282];
    u16 mapWidth;       // pixels
    u16 mapHeight;
    u8 unk28A;
    u8 unk28B;
    u8 unk28C;
    u8 unk28D;
    u8 unk28E;
    u8 unk28F;
    u8 filler290[0x2AC - 0x290];
    u16 saved2AC;
    u8 filler2AE[0x2B4 - 0x2AE];
    u16 half2B4;
    u8 filler2B6[0x2D8 - 0x2B6];
    u8 flags2D8;
    u8 filler2D9[0x2EC - 0x2D9];
    u16 scrollFromX;    // a scroll move (see sprites_obj_set_move_target): start,
    u16 scrollFromY;
    u8 filler2F0[0x2F2 - 0x2F0];
    u16 scrollToX;      // target,
    u16 scrollToY;
    u8 filler2F6[0x2F8 - 0x2F6];
    u16 unk2F8;
    u16 scrollTime;     // frames done,
    u16 scrollDuration; // frames in all,
    u8 scrollAngle;     // direction (256 to a turn)
    u8 filler2FF[0x304 - 0x2FF];
    void *resource;
    u8 filler308[0x314 - 0x308];
    void *child;
};

struct KeyFlagBits
{
    u8 unk0 : 6;
    u8 bit6 : 1;
    u8 unk7 : 1;
};

struct SceneStateBits
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 mode : 2;
    u8 unk4 : 4;
};

struct StateByteBits
{
    u8 low2 : 2;
    u8 field : 6;
};

struct FcByteBits
{
    u8 unk0 : 3;
    u8 mode : 4;
    u8 unk7 : 1;
};

struct FcHalfBits
{
    u16 unk0 : 7;
    u16 field : 4;
    u16 unk11 : 5;
};

extern void (*gFrameHandlerSlots[])(void);

struct EntryProc
{
    u8 filler0[8];
    s16 offset;
    u8 fillerA[0xC - 0xA];
    void (*fn)(void *, u32);
};

struct SpriteEntry
{
    u16 posX;       // on screen, pixels
    u16 posY;
    u8 filler4[0x12 - 0x4];
    u8 flags12;
};

#define SPRITE_ENTRY_UNLINKED 0x20 // SpriteEntry.flags12: taken off the sprite list (unlink_d54)

/* Load mode of table_register: decompress_routine_tail (the end of the RAM decompress routine) queues the
   blocks it gets for loading later; 0 decompresses each one at once. */
void decompress_routine_tail(void);
extern u8 gBgPaletteShadow[];
extern const u16 gLookup13b4Ids[];
extern u32 gBg3GradientColors;
extern u32 gBg3GradientLines;
void obj_draw_desc_entries(void *a0, u8 *p1, u32 p2, u32 p3, u32 x5, u32 p6, ByteArg p7, ByteArg p8);
extern void *gSlotInitPtrPairs[];
extern const u16 gLookup14b8Ids[];

/* Unloads the scene in obj: disables the serial link, resets slot 0, tears down the object and its
 * text window, releases its resource parts, clears the IRQ callback, and switches the decompression
 * unpack mode (gUnpackTailRoutine) back to queuing jobs. The object is left in state 1; scene_setup is
 * given its old slot, then the slot is cleared to -1. */
void unload_scene(struct SceneObj *obj)
{
    serial_link_disable();
    slot_reset(0);
    object_teardown(obj);
    text_window_close();
    if (obj->resource != 0)
    {
        obj_release_parts(obj->resource, 3);
        obj->resource = 0;
    }
    set_irq_callback(2, 0);
    obj->state = 1;
    if (gUnpackTailRoutine == 0)
        gUnpackTailRoutine = decompress_routine_tail;
    scene_setup(obj->slot);
    obj->slot = -1;
}

/* Stores the scene slot (-1 when none) in the object's slot byte (0x12B). */
void set_scene_slot(struct SceneObj *obj, s32 slot)
{
    obj->slot = slot;
}

/* Stores a scene state in the object's flags12D byte: sets its bit0 (active), writes the flag to
   bit1 and the mode to its 2-bit field. */
void set_scene_state(struct SceneObj *obj, u32 flag, u32 mode)
{
    struct SceneStateBits *bits = (struct SceneStateBits *)&obj->flags12D;

    bits->bit0 = 1;
    bits->bit1 = flag;
    bits->mode = mode;
}

/* Sets bit 1 (0x2) of the object's state12C byte, the flag script command 156 raises. The menu id in the top six bits is kept. */
void set_obj_flags_12c_bit1(struct SceneObj *obj)
{
    s32 state = obj->state12C;
    state |= 2;
    obj->state12C = state;
}

/* Sets bit 0 of the object's state12C flags, leaving the other bits as they are. */
void set_obj_flags_12c_bit0(struct SceneObj *obj)
{
    s32 flags = obj->state12C;
    flags |= 1;
    obj->state12C = flags;
}

/* Enters scene mode 2: sets the scene's 2-2 flag, switches the scene to state 2 and the flow to
 * gFlowState 2, makes sure block loads are queued (gUnpackTailRoutine = decompress_routine_tail), opens the menu
 * object for state12C >> 2, and stores 0xF8 in the top bits of state12C (its low two bits kept). */
void enter_scene_mode2(struct SceneObj *obj)
{
    set_flag_2_2((u8 *)obj);
    obj->state = 2;
    gFlowState = 2;
    if (gUnpackTailRoutine == 0)
        gUnpackTailRoutine = decompress_routine_tail;
    create_menu_object((s8)obj->state12C >> 2, 0);
    obj->state12C = (obj->state12C & 3) | 0xF8;
}

/* Sets the menu id (the top six bits of state12C, read back as state12C >> 2 by create_menu_object); the two low flag bits are kept. */
void set_obj_12c_field(struct SceneObj *obj, u32 menuId)
{
    ((struct StateByteBits *)&obj->state12C)->field = menuId;
}

/* Copies each palette block whose bit is set in obj->dirtyMask (bit n is block n, 0x20 bytes each)
   into the palette shadow, shifting the mask down as it goes. */
void flush_dirty_blocks(struct SceneObj *obj)
{
    if (obj->dirtyMask != 0)
    {
        u8 *block = obj->blocks;
        u8 *shadow = gBgPaletteShadow;

        do
        {
            if (obj->dirtyMask & 1)
                cpu_fast_set(block, shadow, 8);
            block += 0x20;
            shadow += 0x20;
            obj->dirtyMask >>= 1;
        } while (obj->dirtyMask != 0);
    }
}

/* Copies each 32-byte block whose bit is set in the 32-bit mask (maskLo | maskHi << 16) from the palette shadow
 * (gBgPaletteShadow) into obj->blocks, and marks that block dirty in obj->dirtyMask. */
void load_dirty_blocks(struct SceneObj *obj, u32 maskHi, u16 maskLo)
{
    u32 mask = maskLo;
    u8 *shadow;
    u8 *blocks;
    u32 bit;

    mask |= maskHi << 16;
    shadow = gBgPaletteShadow;
    blocks = obj->blocks;
    bit = 1;

    while (mask != 0)
    {
        if (mask & 1)
        {
            cpu_fast_set(shadow, blocks, 8);
            obj->dirtyMask |= bit;
        }
        shadow += 0x20;
        blocks += 0x20;
        bit <<= 1;
        mask >>= 1;
    }
}

/* Set the object's fc mode from its current one: in mode 1 it goes to value + 1, in mode 2 to
   2 - value, and the child display is faded with the same value first. */
void set_obj_fc_state(struct SceneObj *obj, s32 value)
{
    struct FcByteBits *fcBits = (struct FcByteBits *)&obj->fc;

    switch ((u32)(*(u8 *)fcBits << 25) >> 28)
    {
    case 1:
        display_run_update(obj->child, value);
        fcBits->mode = value + 1;
        break;
    case 2:
        display_run_update(obj->child, value);
        fcBits->mode = 2 - value;
        break;
    }
}

/* Runs the child's display_save_frame_count step for an object whose fc mode (bits 3-6 of fc's low byte, see
   set_obj_fc_state) is 1 or 2. Other modes do nothing. */
void call_7380_for_state(struct SceneObj *obj)
{
    s32 mode = ((u32)(*(u8 *)&obj->fc) << 25) >> 28;

    switch (mode)
    {
    case 1:
    case 2:
        display_save_frame_count(obj->child);
        break;
    }
}

/*
 * Syncs the object's dirty blocks and draws its child. The two halves of p5 and p6 go into the palette-control word in
 * gSys (+0x884) and into unkF4 / unkF6. load != 0 loads the dirty blocks, otherwise they are flushed when any is
 * marked. The child gets the pair gBg3GradientColors / E04 when p5 is odd.
 */
void sync_and_draw_obj(struct SceneObj *obj, u32 loadBlocks, u32 p2, u16 p3, u16 p5, u16 p6)
{
    u8 *palReg;

    palReg = (u8 *)&gSys;
    palReg += 0x884;
    *(u32 *)palReg |= (p6 << 16) | p5;
    if (loadBlocks == 0)
    {
        if (obj->dirtyMask != 0)
            flush_dirty_blocks(obj);
    }
    else
    {
        load_dirty_blocks(obj, p6, p5);
    }
    obj->unkF4 = p5;
    obj->unkF6 = p6;
    display_start_fade(obj->child, (u8)loadBlocks, (u16)p3, (u16)p2, p5, p6,
        (p5 & 1) ? gBg3GradientColors : 0, (p5 & 1) ? gBg3GradientLines : 0);
}

struct BdObj
{
    u8 filler0[6];
    s16 unk6;
};

/* Clears bit 6 of the system flags byte (gSys + 0x888). For an object in state 6 it also blanks the
 * 32-byte tile at VRAM 0x0600C000 and sets the BG0CNT shadow to 0x1508. */
void clear_bd4_bit6(struct BdObj *obj)
{
    u8 *flags = (u8 *)&gSys;

    flags += 0x888;
    ((struct KeyFlagBits *)flags)->bit6 = 0;
    if (obj->unk6 == 6)
    {
        MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, (void *)0x0600C000, 0x20);
        gBg0CntShadow = 0x1508;
    }
}

/* Destroys an object's children: each entity in entities[] gets its proc called with code 3, then the
 * object's eight heap buffers are freed. */
void destroy_obj_children(struct SceneObj *obj)
{
    s32 i;

    for (i = 0; i < obj->childCount; i++)
    {
        struct Entity *e = (struct Entity *)obj->entities[i];

        if (e != 0)
        {
            struct EntryProc *p = (struct EntryProc *)e->unk338;

            p->fn((u8 *)e + p->offset, 3);
        }
    }
    heap_free_b(obj->heapBufs[0]);
    heap_free_b(obj->heapBufs[1]);
    heap_free_b(obj->heapBufs[2]);
    heap_free_b(obj->heapBufs[3]);
    heap_free_b(obj->heapBufs[4]);
    heap_free_b(obj->heapBufs[5]);
    heap_free_b(obj->heapBufs[6]);
    heap_free_b(obj->heapBufs[7]);
}


/* Updates the item children of a scene object: when itemFlag is set, each of the itemCount objects
 * stored from entities[2] on gets obj_update_child. */
void process_obj_item_list(struct SceneObj *obj)
{
    void **child;
    s32 i;

    if (obj->itemFlag != 0)
    {
        child = &obj->entities[2];
        for (i = 0; i < obj->itemCount; i++)
            obj_update_child(*child++);
    }
}


/* Resolves each id in obj->idTable to its tile block (found or decompressed by lookup_or_alloc_14b8)
 * and stores the block pointers in obj->table->ids15C. The counterpart of load_id_table_13b4, which
 * fills ids5C for the other table. */
void resolve_ids_14b8(struct SceneObj *obj)
{
    u16 *p;
    s32 i;

    p = obj->idTable;
    for (i = 0; i < obj->idCount; i++, p++)
        obj->table->ids15C[i] = (void *)lookup_or_alloc_14b8(0, *p, -1, 1);
}

/* Loads the id table of the given bank into obj: reads the bank's id list, then finds or decompresses
 * the tile block of each id into obj->table->ids5C. The decompression queue is off while the blocks
 * are looked up, so they are unpacked at once, and it is switched back on afterwards. */
void load_id_table_13b4(struct SceneObj *obj, u16 bank)
{
    u16 *idPtr;
    s32 i;

    obj->idTable = (u16 *)bank_data_6bit(bank, &obj->idCount);
    gUnpackTailRoutine = 0;
    idPtr = obj->idTable;
    for (i = 0; i < obj->idCount; i++, idPtr++)
        obj->table->ids5C[i] = (void *)lookup_or_alloc_13b4(0, *idPtr, -1, 1);
    gUnpackTailRoutine = decompress_routine_tail;
}


/* Queues the DMA of the scene's two OBJ tile blocks (table->unk0 and table->unk0C, set by
   load_table_13b4) into OBJ VRAM at 0x06010400 and 0x060108C0. */
void queue_tile_dmas(struct SceneObj *obj)
{
    dma_copy_or_queue(obj->table->unk0->data, (void *)0x06010400, 0x4C0, 0x20, 0);
    dma_copy_or_queue(obj->table->unk0C->data, (void *)0x060108C0, 0x500, 0x20, 0);
}

/* Finds or decodes the records of the 11 ids in gLookup14b8Ids (bank 0, reused when already
 * loaded) with lookup_or_alloc_14b8 and keeps them in obj->table->ids2C. */
void load_table_14b8(struct SceneObj *obj)
{
    const u16 *id = gLookup14b8Ids;
    s32 i;

    for (i = 0; i < 11; id++, i++)
        obj->table->ids2C[i] = (void *)lookup_or_alloc_14b8(0, *id, -1, 1);
}

/* Finds or makes the tile blocks of the 11 ids in gLookup13b4Ids (bank 0, reused when already
 * there) and keeps them as the first 11 pointers of obj->table. table_register decompresses them
 * at once meanwhile (gUnpackTailRoutine = 0), then goes back to queuing loads. */
void load_table_13b4(struct SceneObj *obj)
{
    const u16 *id;
    s32 i;
    u8 *table;

    gUnpackTailRoutine = 0;
    id = gLookup13b4Ids;
    for (i = 0; i < 11; id++, i++)
    {
        void *block = (void *)lookup_or_alloc_13b4(0, *id, -1, 1);

        table = (u8 *)obj->table;
        *(void **)(table + (i << 2)) = block;
    }
    gUnpackTailRoutine = decompress_routine_tail;
}

/* Moves the scene's four entry sprites that are still on the sprite list to their map positions
   seen from the camera (camX, camY). */
void update_entry_sprites(struct SceneObj *obj)
{
    struct SceneTable *table = obj->table;
    struct EntrySlot *entry = table->entries25C;
    s32 i;

    for (i = 0; i < 4; i++, entry++)
    {
        if ((entry->sprite->flags12 & SPRITE_ENTRY_UNLINKED) == 0)
        {
            entry->sprite->posX = entry->x - *(u16 *)&obj->camX;
            entry->sprite->posY = entry->y - *(u16 *)&obj->camY;
        }
    }
}

/* Takes the object's four table sprites off the sprite list, skipping any that already are off it. */
void unlink_entry_sprites(struct SceneObj *obj)
{
    struct SceneTable *table = obj->table;
    struct SpriteEntry *sprite;

    sprite = table->entries25C[0].sprite;
    if ((sprite->flags12 & SPRITE_ENTRY_UNLINKED) == 0)
        unlink_d54((struct ObjNode *)sprite);
    sprite = table->entries25C[1].sprite;
    if ((sprite->flags12 & SPRITE_ENTRY_UNLINKED) == 0)
        unlink_d54((struct ObjNode *)sprite);
    sprite = table->entries25C[2].sprite;
    if ((sprite->flags12 & SPRITE_ENTRY_UNLINKED) == 0)
        unlink_d54((struct ObjNode *)sprite);
    sprite = table->entries25C[3].sprite;
    if ((sprite->flags12 & SPRITE_ENTRY_UNLINKED) == 0)
        unlink_d54((struct ObjNode *)sprite);
}

/* Draws descriptor desc through obj_draw_desc_entries. Words 3-6 of desc give the entry's data and position;
   word 6's pointer is moved by (offset << 8) + 0xF00 before the call. */
void draw_desc_with_offset(void *obj, u32 *desc, u32 count, ByteArg flag, s32 offset, ByteArg flagB)
{
    obj_draw_desc_entries(obj, (u8 *)desc[3], desc[4], desc[5], (u32)((u8 *)desc[6] + ((offset << 8) + 0xF00)), count, flag, flagB);
}

/* Ends the object's fc mode (its 4-bit field): if the mode is 0 (idle) the resource stops its
   line scroll, then the mode is set to 0xF. */
void finish_obj_fc(struct SceneObj *obj)
{
    if (((obj->fc << 21) >> 28) == 0)
        obj_stop_line_scroll(obj->resource);
    ((struct FcHalfBits *)&obj->fc)->field = 0xF;
}

/* If the object's fc mode (its 4-bit field) is 0 (idle), re-initialises its display resource (map_obj_init_display_b). */
void release_obj_resource_if_idle(struct SceneObj *obj)
{
    if (((obj->fc << 21) >> 28) == 0)
        map_obj_init_display_b(obj->resource);
}

/* When flag is 0, re-initialises the object's display resource (map_obj_init_display) and clears the
   4-bit field of fc, the sprite's display mode. */
void reset_obj_fc(struct SceneObj *obj, s32 flag)
{
    if (flag == 0)
    {
        map_obj_init_display(obj->resource);
        ((struct FcHalfBits *)&obj->fc)->field = 0;
    }
}

/* Takes sub A back: clears bit 1 of flags208 and sets sub A's busy bit (flags351 bit 6). */
void clear_208_bit1_set_351_bit6(struct SceneObj *obj)
{
    ((struct Bit1Bits *)&obj->flags208)->bit1 = 0;
    ((struct KeyFlagBits *)&obj->subA->flags351)->bit6 = 1;
}

/* Releases sub A of the pair: sets bit 1 of flags208, copies the pair's base speed (half100) into sub A's
 * half23E, and clears sub A's busy bit (flags351 bit 6). clear_208_bit1_set_351_bit6 is the opposite. */
void set_208_bit1_copy_100(struct SceneObj *obj)
{
    ((struct Bit1Bits *)&obj->flags208)->bit1 = 1;
    obj->subA->half23E = obj->half100;
    ((struct KeyFlagBits *)&obj->subA->flags351)->bit6 = 0;
}

/* Plays sound 0x50 (set_slot_value with -1 queues it). */
void reset_slot_50(struct SceneObj *obj)
{
    set_slot_value(0x50, -1);
}

/* Stores handler in frame-handler slot `slot` of gFrameHandlerSlots (run each frame by call_0d80_handlers),
 * with interrupts off. Nothing is written when the slot already holds that handler. */
void set_0d80_slot(void (*handler)(void), u32 slot)
{
    if (gFrameHandlerSlots[slot] != handler)
    {
        REG_IME = 0;
        gFrameHandlerSlots[slot] = handler;
        REG_IME = 1;
    }
}

/* Clears the two per-frame handler slots in gFrameHandlerSlots, then points IRQ slot 2 at
 * call_0d80_handlers so the slots run on each frame. */
void reset_0d80_table(void)
{
    void (*frameHandler)(void) = call_0d80_handlers;
    void (**slots)(void) = gFrameHandlerSlots;
    s32 i;

    for (i = 0; i < 2; i++)
        slots[i] = 0;
    set_irq_callback(2, frameHandler);
}

/* Per-frame IRQ callback: runs each frame-handler slot of gFrameHandlerSlots (0, then 1) that is set. */
void call_0d80_handlers(void)
{
    if (gFrameHandlerSlots[0] != 0)
        gFrameHandlerSlots[0]();
    if (gFrameHandlerSlots[1] != 0)
        gFrameHandlerSlots[1]();
}

/* Clears the scene's object slot table, then sets up its two slots: each takes its pointer pair from
 * gSlotInitPtrPairs and has its 4 unk12 bytes set to 0xFF. */
void init_obj_slots(struct SceneObj *obj)
{
    s32 slot;

    MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, obj->slots, sizeof(obj->slots));
    for (slot = 0; slot < 2; slot++)
    {
        obj->slots[slot].unk0 = 0;
        obj->slots[slot].ptrA = gSlotInitPtrPairs[slot * 2];
        obj->slots[slot].ptrB = gSlotInitPtrPairs[slot * 2 + 1];
        obj->slots[slot].unk10 = 0;
        obj->slots[slot].unk11 = 0;
        obj->slots[slot].unk12[0] |= 0xFF;
        obj->slots[slot].unk12[1] |= 0xFF;
        obj->slots[slot].unk12[2] |= 0xFF;
        obj->slots[slot].unk12[3] |= 0xFF;
        obj->slots[slot].unk2 = 0;
        obj->slots[slot].unk16 = 0;
    }
}
