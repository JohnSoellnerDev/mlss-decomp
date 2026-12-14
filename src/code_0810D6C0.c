#include "global.h"

struct Obj
{
    u8 filler0[4];
    void *unk4;
    struct Obj *unk8;
    struct Obj *unkC;
    s16 unk10;
    u16 unk12;
    u16 unk14;
    u16 unk16;
    u16 unk18;
    u8 filler1A[0x40 - 0x1A];
    s32 unk40;
    s32 unk44;
    u8 filler48[0x4C - 0x48];
    void *unk4C;
    u8 filler50[0x79 - 0x50];
    u8 unk79;
    u8 filler7A[0x80 - 0x7A];
    void *unk80;
    u8 filler84[0xE0 - 0x84];
    s32 unkE0;
    u8 fillerE4[0xEC - 0xE4];
    s16 unkEC;
};

struct Fig
{
    u8 filler0[0x7E];
    u8 unk7E;
    u8 filler7F[0xEC - 0x7F];
    s16 unkEC;
};

struct SysState
{
    u8 filler0[0x3E];
    u16 held;
    u8 filler40[0x880 - 0x40];
    u16 *oamPtr;
};

struct MarkerPos
{
    u8 filler0[0x10];
    s32 unk10;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x84 - 0x1C];
    s32 unk84;
    s32 unk88;
    s32 unk8C;
};

struct Flags79
{
    u8 low : 4;
    u8 bit4 : 1;
    u8 high : 3;
};

struct Flags0B
{
    u8 low6 : 6;
    u8 bit6 : 1;
    u8 high : 1;
};

struct World
{
    u8 filler0[7];
    u8 modeByte;
    u8 filler8[0x0B - 0x08];
    u8 flags0B;
    u8 filler0C[0x0D - 0x0C];
    u8 flags0D;
    u8 filler0E[0x7C - 0x0E];
    struct Obj *active;
    struct Fig *fig1;
    struct Fig *fig2;
    u8 filler88[0x1F0 - 0x88];
    u8 *tileBank;
    u8 filler1F4[0x250 - 0x1F4];
    void *slot4Tiles;
    u8 filler254[0x278 - 0x254];
    struct Obj *markerObj;
    struct Obj *marks[2];
    struct Obj *slotObjs[2];
    struct Obj *effect;
    struct Obj *timerObj;
    u8 filler294[0x2BC - 0x294];
    u8 uploadState;
    u8 filler2BD[0x2C0 - 0x2BD];
    u8 figMode : 2;   /* 0: no hero block drawn */
    u8 figLead2 : 1;  /* fig2 leads */
    u8 figModeHi : 5;
    u8 filler2C1[0x2F9 - 0x2C1];
    u8 stateByte;
    u8 filler2FA[0x2FC - 0x2FA];
    struct Obj *slotTable[4];
    u32 statusValue;
    struct Obj *statusObj;
    u16 counter314;
};

struct FigModeBits
{
    u8 lo2 : 2;
    u8 bit2 : 1;
    u8 rest : 5;
};

struct PartnerState
{
    u8 filler0[0x7E];
    u8 unk7E;
    u8 filler7F[0xE4 - 0x7F];
    u8 *unkE4;
    u8 fillerE8[0xEC - 0xE8];
    s16 unkEC;
    u8 fillerEE[0xF6 - 0xEE];
    s16 unkF6;
    s16 unkF8;
    u8 filler0FA[0x104 - 0xFA];
    s16 unk104;
    u8 filler106[0x10A - 0x106];
    u16 unk10A;
    u16 unk10C;
    u8 filler10E[0x111 - 0x10E];
    u8 unk111;
    u8 filler112[0x11E - 0x112];
    u16 unk11E;
    u8 unk120;
    u8 filler121[0x124 - 0x121];
    u16 unk124;   /* 8.8 scale for the next hit dealt, then cleared */
    u8 filler126[0x12B - 0x126];
    u8 unk12B;
};

struct ObjAux
{
    u8 filler0[8];
    u8 unk8;
    u8 filler9[3];
    u16 unkC;
};

struct PartnerObj
{
    u8 filler0[0x10];
    s32 unk10;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x28 - 0x1C];
    struct PartnerState *unk28;
    u8 filler2C[4];
    void *unk30;
    u8 filler34[0x4C - 0x34];
    void *unk4C;
    u8 filler50[4];
    void *unk54;
    void (*unk58)(void *, void *, u32);
    u8 filler5C[0x6C - 0x5C];
    struct ObjAux *unk6C;
    u8 filler70[0x76 - 0x70];
    u8 unk76;
    u8 unk77;
    u8 filler78[0xB2 - 0x78];
    u16 unkB2;
    struct PartnerObj *unkB4;
    u16 unkB8;
    u16 unkBA;
    u16 unkBC;
    u16 unkBE;
    u16 unkC0;
    u8 unkC2;
    u8 fillerC3[0xC8 - 0xC3];
    u16 unkC8;
    u16 unkCA;
    u8 unkCC : 7;
    u8 unkCC_7 : 1;
};

extern struct World *gWorld;
extern u16 gUnk_0200001A;
extern u16 gUnk_0200001E;
extern u16 gUnk_02000048;

/* The 2-frame OBJ tile animation (see tile_upload_step): gWorld->uploadState counts the frames down. */
#define ANIM_TILES_SRC      0x4E70     /* gWorkBuf offset of the animation's tile blocks */
#define ANIM_TILES_VRAM     0x060113A0 /* OBJ VRAM the current frame is copied to */
#define ANIM_FRAME_BYTES    0x100      /* 8 tiles of 4bpp */
#define ANIM_SECOND_HALF    0x13       /* countdown value that shows the second frame */

void slide_window_panel(void);
void panel_slide_end(void);
void bg_slide_in(struct Obj *obj);
void bg_slide_offset_callback(struct Obj *obj);
void bg_restore_after_sprite(struct Obj *obj);
void child_slide_to_bg2(struct Obj *obj);
void scroll_text_step(struct Obj *obj);
void voice_message_step(struct Obj *obj);
void start_voice_message(struct Obj *obj);
void status_slots_update(struct Obj *owner);
void status_slots_setup(struct Obj *owner);
void step_slot_object(void);
void update_slot_display(u32 index);
void place_world_object(s32 x, s32 y, s32 z, struct Obj *obj, u32 mode);
void queue_display_entry(u32 kind, void *text, void *dst, u32 size, u32 a, u32 b);
struct Obj *list_add_task(void *list, void *next);
struct Obj *task_create_list_4c(u32 next, u32 obj);
s32 measure_text(u32 font, void *text, u32 pad);
u32 obj_motion_start(struct Obj *obj, s32 x, s32 y, s32 height, s32 extra);
u32 dma_copy_or_queue(u32 src, u32 dst, u32 count, u32 width, u32 mode);
extern u8 *gWorkBuf;
extern struct SysState gSys;
void figure_select_action(u32 arg);
void set_tile_slot(void *slot, u32 idx, u32 flag, u32 value, u32 p5, u32 p6, u32 p7);
void draw_slot_frame(void *slot, u32 idx, u32 rect, u32 kind);
void draw_slot_text(void *slot, u32 idx, u32 x, u32 y, void *text, u32 color);
void copy_slot_tiles(void *slot, u32 idx, u8 *dst, u32 off, u32 count);
void draw_obj_display(void);
void draw_panel_values(void);
void draw_counter_display(void);
void countdown_world_counter(struct Obj *obj);
extern u8 gGaugeTableC[];
struct GlyphIndexTable
{
    u8 filler0[0xE];
    u16 index;
    u16 index10;
};

extern u32 gMapTable[];
extern struct GlyphIndexTable gGlyphIndexTable;
void spawn_slot_marker(u32 slot);
void update_slot_markers(void);
void obj_release(struct Obj *obj);
void obj_release_node(struct Obj *node);
void obj_stop(void *obj);
u32 mt19937_next(void);
u32 rand_below(u32 n, u32 rnd);
void set_slot_value(u32 id, s32 value);
void release_tile_slot(void *obj, u8 idx);
u8 motion_step(struct Obj *obj);
struct Obj *raster_line_add(void *fn, u32 kind, u32 arg);
void timer_window_setup(struct Obj *obj);
void update_voice_message(void);

/* Releases the objects of both battle-slot markers and clears their entries in gWorld->slotObjs. */
void release_slot_objects(void)
{
    struct Obj *slot = gWorld->slotObjs[0];

    if (slot != 0)
    {
        obj_release_node(slot->unk8);
        gWorld->slotObjs[0] = 0;
        slot->unk4 = 0;
    }
    slot = gWorld->slotObjs[1];
    if (slot != 0)
    {
        obj_release_node(slot->unk8);
        gWorld->slotObjs[1] = 0;
        slot->unk4 = 0;
    }
}

/* Releases the task node of battle-slot object index (0 or 1) and clears its gWorld->slotObjs entry. */
void release_slot_object(u32 index)
{
    struct Obj *slot = gWorld->slotObjs[index];

    if (slot != 0)
    {
        obj_release_node(slot->unk8);
        gWorld->slotObjs[index] = 0;
        slot->unk4 = 0;
    }
}

/* Returns the slot object for index (0 or 1), or 0 while world flag 0x08 is set. When the slot is
   empty it adds a task node to the world's list at +0x48 (step_slot_object) and stores it in
   gWorld->slotObjs[index]. */
struct Obj *unknown_thumb_0810d74c(u32 index)
{
    struct Obj *slot;
    struct Obj *node;

    if (gWorld->flags0B & 8)
    {
        return 0;
    }
    slot = gWorld->slotObjs[index];
    if (slot != 0)
    {
        return slot;
    }
    node = list_add_task((u8 *)gWorld + 0x48, step_slot_object);
    node->unk8 = slot;
    node->unk16 = (u32)slot;
    gWorld->slotObjs[index] = node;
    return node;
}

/* Updates the two battle-slot displays: each figure whose unk7E bits 1-2 equal 2 gets its slot
   display updated, and any other figure has its slot object released. Slot 1 is skipped when there
   is no fig2. */
void update_slot_markers(void)
{
    if ((gWorld->fig1->unk7E & 6) == 2)
    {
        update_slot_display(0);
    }
    else
    {
        release_slot_object(0);
    }
    if (gWorld->fig2 != 0)
    {
        if ((gWorld->fig2->unk7E & 6) == 2)
        {
            update_slot_display(1);
        }
        else
        {
            release_slot_object(1);
        }
    }
}

/* Stores the new slot state byte in the world, then refreshes both battle-slot markers to match it. */
void set_slot_state(u32 state)
{
    gWorld->stateByte = state;
    update_slot_markers();
}

/* Points the callback of the slot mark at index (gWorld->marks[index], if there is one) at panel_slide_end, so that mark's panel slides closed. */
void unknown_thumb_0810d818(u32 index)
{
    struct Obj *mark = gWorld->marks[index];

    if (mark != 0)
    {
        mark->unk4 = panel_slide_end;
    }
}

// Points each existing slot marker's callback (unk4) at panel_slide_end, so the panel slides closed.
void set_mark_callbacks(void)
{
    if (gWorld->marks[0] != 0)
    {
        gWorld->marks[0]->unk4 = panel_slide_end;
    }
    if (gWorld->marks[1] != 0)
    {
        gWorld->marks[1]->unk4 = panel_slide_end;
    }
}

/* Sets the state of mark `index`: copies the state's 0x300-byte graphic (3 blocks per state) into
 * the mark's tiles and, for states 0-2, picks the draw callback. Other states change only the
 * graphic. Does nothing when the mark is missing or already in this state. */
void set_mark_state(u32 index, u32 state)
{
    struct Obj *mark = gWorld->marks[index];
    void *callback;

    if (mark != 0)
    {
        if ((s16)mark->unk16 != (s32)state)
        {
            mark->unk16 = state;
            dma_copy_or_queue((u32)(gWorld->tileBank + (((state * 3) << 8) + 0x1880)), 0x06010DE0, 0x300, 0x20, 0);
            switch ((s32)state)
            {
            case 0:
                callback = draw_panel_values;
                break;
            case 1:
                callback = draw_counter_display;
                break;
            case 2:
                callback = draw_counter_display;
                break;
            default:
                return;
            }
            mark->unk4 = callback;
        }
    }
}

/* Queues the tiles of the mark glyph: the archive entry at gGlyphIndexTable.index in gMapTable is
 * copied to the world's tile bank at +0x1880 (0x900 bytes). */
void queue_mark_display(void)
{
    u16 idx = gGlyphIndexTable.index;
    u32 *entry = gMapTable + idx;
    u8 *text = (u8 *)gMapTable + *entry;

    queue_display_entry(0, text, gWorld->tileBank + 0x1880, 0x900, 0, 0);
}

/* Spawns the two slot markers, slot 0 then slot 1. */
void spawn_slot_markers(void)
{
    spawn_slot_marker(0);
    spawn_slot_marker(1);
}

/* Raster handler: while the object at unk8 is busy, copies the BG2/BG3 vertical scroll shadows
   (gUnk_0200001A / gUnk_0200001E, the RAM copies of REG_BG2VOFS / REG_BG3VOFS) back into the
   hardware registers; once it is idle, clears this object's handler (unk4). */
void bg_restore_while_busy(struct Obj *obj)
{
    if (obj->unk8->unk4 == 0)
    {
        obj->unk4 = 0;
    }
    else
    {
        REG_BG2VOFS = gUnk_0200001A;
        REG_BG3VOFS = gUnk_0200001E;
    }
}

/* Timer for the background slide: remaining = 0x19 minus the counter of the object at unk8 (stored in
   unk10). While remaining is 0x17 or less, the two BG vertical offsets are set from the saved scroll
   values (minus 0x18); once it passes that, the slide is over and unk4 is cleared. */
void bg_slide_timer(struct Obj *obj)
{
    s32 remaining = 0x19 - obj->unk8->unk14;

    obj->unk10 = remaining;
    if ((s16)remaining > 0x17)
    {
        obj->unk4 = 0;
    }
    else
    {
        REG_BG2VOFS = gUnk_0200001A - 0x18;
        REG_BG3VOFS = gUnk_0200001E - 0x18;
    }
}

/* One frame of the BG slide-out: moves the offset (obj->unk14) up by 3 and scrolls BG2/BG3 by it. When the slide
 * ends, the handler (obj->unk4) is cleared. gUnk_0200001A / gUnk_0200001E are the RAM copies of REG_BG2VOFS / REG_BG3VOFS. */
void bg_slide_out(struct Obj *obj)
{
    s32 offset = obj->unk14 - 3;

    obj->unk14 = offset;
    if ((s16)offset <= 0)
    {
        obj->unk4 = 0;
    }
    else
    {
        REG_BG2VOFS = gUnk_0200001A + offset;
        REG_BG3VOFS = *(vu16 *)&gUnk_0200001E + obj->unk14;
    }
}

/* Raster handler for the battle background: pins BG2's vertical scroll to -0x1A, sets BG3's to the
   saved scroll (gUnk_0200001E, the RAM copy of REG_BG3VOFS) minus 0x20, then clears its own handler (unk4). */
void battle_bg_scroll_callback(struct Obj *obj)
{
    *(vs16 *)REG_ADDR_BG2VOFS = -0x1A;
    REG_BG3VOFS = gUnk_0200001E - 0x20;
    obj->unk4 = 0;
}

/* Adds the slide_window_panel raster line at line 0x86 (the timer window's line) and clears its unk14. */
void spawn_timer_child(void)
{
    struct Obj *child = raster_line_add(slide_window_panel, 0x86, 0);

    child->unk14 = 0;
}

/* Adds the background slide-in raster line at line 0, and the restore line at line 0x18 that points back to it. */
void spawn_linked_children(void)
{
    struct Obj *first = raster_line_add(bg_slide_in, 0, 0);

    first->unk14 = 0;
    raster_line_add(bg_restore_after_sprite, 0x18, 0)->unk8 = first;
}

/* Clears the world's effect object if one is running: unlinks it, clears its state pointer
   and frees its tile slots 2 and 3 of slot4Tiles. */
void clear_world_effect(void)
{
    struct Obj *effect = gWorld->effect;

    if (effect != 0)
    {
        gWorld->effect = 0;
        effect->unk4 = 0;
        release_tile_slot(gWorld->slot4Tiles, 2);
        release_tile_slot(gWorld->slot4Tiles, 3);
    }
}

/* Copies the gauge's filled tiles into the tile bank: the fill is gGaugeTableC[kind] tiles wide by the
   height of rows (at most 5) in 11/8 tile steps. The next frame then draws the object. */
void copy_gauge_tiles(struct Obj *obj)
{
    u8 *bank = gWorld->tileBank;
    s32 rows = (s16)obj->unk16;
    s32 height;
    void *slot;
    u32 tileCount;

    if (rows > 5)
    {
        rows = 5;
    }
    slot = gWorld->slot4Tiles;
    height = (rows * 11 + 8) / 8;
    tileCount = gGaugeTableC[(u32)obj->unkC & 0xF] * height;
    copy_slot_tiles(slot, 2, bank, 0, tileCount);
    obj->unk4 = draw_obj_display;
}

/* Removes the timer task: clears its window line's handler and its own handler, and forgets the task in gWorld->timerObj. */
void timer_object_state_db08(struct Obj *obj)
{
    obj->unkC->unk4 = 0;
    obj->unk4 = 0;
    gWorld->timerObj = 0;
}

/* Frees the two tile slots of the timer panel and points the timer task at timer_object_state_db08, so it is removed on its next run. Does nothing when no timer task exists. */
void release_timer_tiles(void)
{
    if (gWorld->timerObj != 0)
    {
        release_tile_slot(gWorld->slot4Tiles, 4);
        release_tile_slot(gWorld->slot4Tiles, 5);
        gWorld->timerObj->unk4 = timer_object_state_db08;
    }
}

/* Raster task for the timer panel: scrolls BG2 so the panel's text follows the timer, and sets up window 0
   around the panel. BG2HOFS gets the horizontal scroll (8 while the timer is under 0x40, else timer/0x100);
   BG2VOFS gets obj->unk16 - 6 in the same 32-bit store. WININ, WIN0H and WIN0V are then set to frame the
   panel from the RAM copy of BG2VOFS. */
void timer_window_setup(struct Obj *obj)
{
    s32 scroll;
    s32 left;
    vu32 *hofs;

    if ((s16)gWorld->timerObj->unk12 <= 0x3F)
    {
        scroll = 8;
    }
    else
    {
        scroll = (s16)gWorld->timerObj->unk12 / 0x100;
    }
    hofs = (vu32 *)REG_ADDR_BG2HOFS;
    left = (u16)(scroll - 7);
    *hofs = left | (((s32)(s16)obj->unk16 - 6) << 16);
    *(vu32 *)REG_ADDR_WININ = 0x3F3B3F3F;
    *(vu32 *)REG_ADDR_WIN0H = 0x7FF07FF0;
    *(vu32 *)REG_ADDR_WIN0V = (*(vu16 *)&gUnk_0200001A + 0x99) | ((*(vu16 *)&gUnk_0200001A + 0x8E) << 8)
        | (((*(vu16 *)&gUnk_0200001A + 0x99) | ((*(vu16 *)&gUnk_0200001A + 0x8E) << 8)) << 16);
}

/* Slides the voice-message panel up 3 units a frame until it reaches the BG2 scroll (gUnk_0200001A,
 * the RAM copy of REG_BG2VOFS) minus 0xF. Then it starts the message and hands the object to child_slide_to_bg2. */
void voice_message_step(struct Obj *obj)
{
    struct Obj *child = obj->unkC;

    child->unk16 -= 3;
    if (*(vu16 *)&gUnk_0200001A - 0xF > (s16)child->unk16)
    {
        child->unk16 = *(vu16 *)&gUnk_0200001A - 0xF;
        start_voice_message(obj);
        obj->unk4 = child_slide_to_bg2;
    }
}

/* Timer window step: while a voice message is playing (world flags0B bit 6) it hands the frame to
 * voice_message_step. Otherwise it counts down the hold time in unk16; once that has run out and unk18
 * is 0, it slides the window's offset (unk12) by 0x40 a frame. */
void scroll_text_step(struct Obj *obj)
{
    if (gWorld->flags0B & 0x40)
    {
        voice_message_step(obj);
    }
    else
    {
        u16 holdLeft = obj->unk16;

        if ((s16)obj->unk16 > 0)
        {
            obj->unk16 = holdLeft - 1;
        }
        else if ((s16)obj->unk18 == 0)
        {
            obj->unk12 += 0x40;
        }
    }
}

/* Starts the timer's status panel if no timer task exists yet: the task (gWorld->timerObj) scrolls the
   timer text, and a raster line at line 0x86 runs timer_window_setup and loads the window's WININ shadow. */
void start_timer_display(void)
{
    struct Obj *timerTask;
    struct Obj *windowLine;

    if (gWorld->timerObj == 0)
    {
        timerTask = task_create_list_4c((u32)scroll_text_step, 0);
        gWorld->timerObj = timerTask;
        ((struct Flags0B *)&gWorld->flags0B)->bit6 = 1;
        windowLine = raster_line_add(timer_window_setup, 0x86, (u32)update_voice_message);
        gWorld->timerObj->unkC = windowLine;
        windowLine->unk16 = gUnk_0200001A;
        {
            register vu16 *win asm("r1") = (vu16 *)&gUnk_02000048;
            *win = 0x3F3F;
            win++;
            *win = 0x3F3B;
        }
    }
}

void timer_window_setup(struct Obj *obj);
void update_voice_message(void);
static inline void release_slot4_pair(void)
{
    release_tile_slot(gWorld->slot4Tiles, 0);
    release_tile_slot(gWorld->slot4Tiles, 1);
}

/* Shows a text line centred on the screen in the frame of slot 4: clears the slot pair, sets up the
   frame's rectangle, then draws the text centred on x = 0x60. */
void show_slot4_text_centered(void *text)
{
    s32 width;
    void *window;

    release_slot4_pair();
    set_tile_slot(gWorld->slot4Tiles, 0, 0, 0, 0, 0xE, 3);
    draw_slot_frame(gWorld->slot4Tiles, 1, 0, 1);
    width = measure_text(3, text, 0);
    window = gWorld->slot4Tiles;
    draw_slot_text(window, 0, 0x60 - width, 6, text, 0x91);
}

/* Frees tile slots 0 and 1 of the world's slot-4 window (the text frame). */
void release_slot4_tiles(void)
{
    release_tile_slot(gWorld->slot4Tiles, 0);
    release_tile_slot(gWorld->slot4Tiles, 1);
}

/* Shows a text line at the left of the screen in the frame of slot 4: clears the slot pair, sets up the
   frame's rectangle, then draws the text at x = 7, y = 6. */
void show_slot4_text_left(void *text)
{
    release_slot4_tiles();
    set_tile_slot(gWorld->slot4Tiles, 0, 0, 0xD, 0, 0x12, 3);
    draw_slot_frame(gWorld->slot4Tiles, 1, 0, 0);
    draw_slot_text(gWorld->slot4Tiles, 0, 7, 6, text, 0x91);
}

/* Uploads the OBJ tile frame of block `block` that the animation countdown shows now: the block's first
   8 tiles while the countdown is above ANIM_SECOND_HALF, the other 8 while it is 1..0x12 (see
   tile_upload_step). Does nothing at 0 and at ANIM_SECOND_HALF. */
void upload_obj_tiles(u32 block)
{
    u16 blockIdx = block;
    u8 countdown = gWorld->uploadState;

    if (countdown > ANIM_SECOND_HALF)
    {
        dma_copy_or_queue((u32)(gWorkBuf + ((blockIdx << 9) + ANIM_TILES_SRC)), ANIM_TILES_VRAM, ANIM_FRAME_BYTES, 0x20, 0);
    }
    else if ((u8)(countdown - 1) <= 0x11)
    {
        dma_copy_or_queue((u32)(gWorkBuf + ((((blockIdx << 4) + 8) << 5) + ANIM_TILES_SRC)), ANIM_TILES_VRAM, ANIM_FRAME_BYTES, 0x20, 0);
    }
}

/* Queues the upload of the gMapTable entry named by index10 of gGlyphIndexTable into gWorkBuf + 0x4E70, then
 * clears the world's upload state. */
void queue_obj_upload_entry(void)
{
    u16 idx = gGlyphIndexTable.index10;
    u32 *entry = gMapTable + idx;
    u8 *text = (u8 *)gMapTable + *entry;

    queue_display_entry(0, text, gWorkBuf + 0x4E70, -1, 0, 0);
    gWorld->uploadState = 0;
}

/* Releases the world's marker object if it has one: clears its unk80 field, frees it with obj_release
   and clears gWorld->markerObj. Does nothing when there is no marker. */
void release_marker_object(void)
{
    struct Obj *marker = gWorld->markerObj;

    if (marker != 0)
    {
        marker->unk80 = 0;
        obj_release(marker);
        gWorld->markerObj = 0;
    }
}

/* Releases the sprite attached to obj (obj->unk8): clears its bit 4 (flags79) and, if it still has
 * a motion pending in unk80, waits while motion_step is running. Once that is done, obj's state
 * (unk4) is cleared. */
void release_sprite_state(struct Obj *obj)
{
    struct Obj *sprite = obj->unk8;

    ((struct Flags79 *)&sprite->unk79)->bit4 = 0;
    if (sprite->unk80 != 0)
    {
        if (motion_step(sprite) == 0)
        {
            return;
        }
    }
    obj->unk4 = 0;
}

/* Puts the target cursor (sprite 0x7001) on the active figure: 4 px left of its x and 0x18 above its
 * height, with obj passed on as the placement argument. */
void place_at_active(struct Obj *obj)
{
    struct Obj *active = gWorld->active;

    place_world_object(active->unk40 / 0x100 - 4, active->unk44 / 0x100, active->unkE0 / 0x100 + 0x18, obj, 0x7001);
}

/* Moves the world's marker to (x, y, z), given in whole pixels. Each axis is stored in 8.8 fixed point
 * in both of the marker's position copies (the 0x10.. and the 0x84.. fields). */
void set_marker_position(s32 x, s32 y, s32 z)
{
    struct MarkerPos *marker = (struct MarkerPos *)gWorld->markerObj;

    marker->unk84 = x << 8;
    marker->unk10 = x << 8;
    marker->unk88 = y << 8;
    marker->unk14 = y << 8;
    marker->unk8C = z << 8;
    marker->unk18 = z << 8;
}

/* Returns x moved right by 4 for each hex digit of value (at least one digit), i.e. where a
 * right-aligned number with that many digits ends. */
s32 number_right_edge(u32 value, s32 x)
{
    s32 width = 0;

    do
    {
        value >>= 4;
        width += 4;
    } while (value != 0);
    return x + width;
}

/* Draws `value` as hex digits: one OAM sprite per digit, 8 px apart, going left from x, each using the
   tile pair from 0xC0 and palette 12. With `right` set, x first moves to the number's right edge
   (number_right_edge). Writes the OAM entries at gSys.oamPtr and advances it. */
void draw_digits_c0_p12(u32 value, u32 x, s32 y, s32 right)
{
    u16 *oam;

    if (right != 0)
    {
        x = number_right_edge(value, x);
    }
    y &= 0xFF;
    oam = gSys.oamPtr;
    do
    {
        s32 tile = (value & 0xF) * 2 + 0xC0;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | 0xC000;
        oam += 4;
        value >>= 4;
    } while (value != 0);
    gSys.oamPtr = oam;
}

/* Draws `digits` as hex digits: one OAM sprite per digit, 8 px apart, going left from x, each using the
 * tile pair from 0x49 and palette 12. With `rightAlign` set, x first moves to the number's right edge
 * (number_right_edge). Writes the OAM entries at gSys.oamPtr and advances it. */
void draw_digits_49_p12(u32 digits, u32 x, s32 y, s32 rightAlign)
{
    s16 *oam;

    if (rightAlign != 0)
    {
        x = number_right_edge(digits, x);
    }
    y &= 0xFF;
    oam = (s16 *)gSys.oamPtr;
    do
    {
        s32 tile = (digits & 0xF) * 2 + 0x49;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | 0xC000;
        oam += 4;
        digits >>= 4;
    } while (digits != 0);
    gSys.oamPtr = (u16 *)oam;
}

/* Draws `value` as hex digits: one OAM sprite per digit, 8 px apart, going left from x, each using the
   tile pair from 0xC0 and palette 11. With `right` set, x first moves to the number's right edge
   (number_right_edge). Writes the OAM entries at gSys.oamPtr and advances it. */
void draw_digits_c0_p11(u32 value, u32 x, s32 y, s32 right)
{
    u16 *oam;

    if (right != 0)
    {
        x = number_right_edge(value, x);
    }
    y &= 0xFF;
    oam = gSys.oamPtr;
    do
    {
        s32 tile = (value & 0xF) * 2 + 0xC0;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | 0xB000;
        oam += 4;
        value >>= 4;
    } while (value != 0);
    gSys.oamPtr = oam;
}

/* Draws `value` as hex digits: one OAM sprite per digit, 8 px apart, going left from x, each using the
   tile pair from 0x49 and palette 11. With `right` set, x first moves to the number's right edge
   (number_right_edge). Writes the OAM entries at gSys.oamPtr and advances it. */
void draw_digits_49_p11(u32 value, u32 x, s32 y, s32 right)
{
    s16 *oam;

    if (right != 0)
    {
        x = number_right_edge(value, x);
    }
    y &= 0xFF;
    oam = (s16 *)gSys.oamPtr;
    do
    {
        s32 tile = (value & 0xF) * 2 + 0x49;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | 0xB000;
        oam += 4;
        value >>= 4;
    } while (value != 0);
    gSys.oamPtr = (u16 *)oam;
}

/* Sets the world's mode bits to 0xA0, busy-waits until the status object pointer is set,
 * then starts its motion with the active object's position (unk40/unk44) and the 0x3000/0x3800 speeds. */
u32 status_anim_wait(void)
{
    u32 value = gWorld->statusValue;

    gWorld->modeByte = (gWorld->modeByte & 0x1F) | 0xA0;
    while (value == 0)
    {
    }
    return obj_motion_start((struct Obj *)value, gWorld->active->unk40, gWorld->active->unk44, 0x3000, 0x3800);
}

/* Takes the object out of the status slot (slotTable[statusObj->unk10]), keeps it in statusValue and
   starts its jump to a point left of and above the active object (32 and 8 px in 8.8 fixed point).
   status_anim_wait then sends it on to the active object. */
u32 status_anim_start(void)
{
    struct World *world = gWorld;
    s32 offset = world->statusObj->unk10 * sizeof(struct Obj *);
    struct Obj **entry = world->slotTable;
    struct Obj *obj, *active, *empty;
    s32 targetY;

    entry = (struct Obj **)((u8 *)entry + offset);
    obj = *entry;
    active = world->active;
    targetY = active->unk44 - 0x800;
    empty = 0;
    world->statusValue = (u32)obj;
    *entry = empty;
    return obj_motion_start(obj, active->unk40 - 0x2000, targetY, 0, 0x3800);
}

/* Sets the status display's word (unk18 of gWorld->statusObj) to 0x241. */
void set_status_word(void)
{
    gWorld->statusObj->unk18 = 0x241;
}

/* Per-frame state while the status display waits for its slot object: updates the slots, then once the
   object in the status slot has no pending work (unk4C == 0) clears the top three mode bits and switches
   the owner to status_slots_update for good. */
void status_wait_slot(struct Obj *owner)
{
    struct Obj *statusSlot;

    status_slots_update(owner);
    statusSlot = gWorld->slotTable[gWorld->statusObj->unk10];
    if (statusSlot->unk4C == 0)
    {
        gWorld->modeByte &= 0x1F;
        owner->unk4 = status_slots_update;
    }
}

/* Sets the status display's entry (gWorld->statusObj) to value, dst and flag. The first call creates
 * the status object and sets up its slots; later calls update the entry and restart its countdown. */
s32 set_status_entry(u32 value, u32 dst, u32 flag)
{
    struct Obj *obj;

    obj = gWorld->statusObj;
    if (obj == 0)
    {
        obj = task_create_list_4c(0, 0);
        gWorld->statusObj = obj;
        obj->unk12 = value;
        obj->unk14 = flag;
        obj->unkC = (struct Obj *)dst;
        obj->unk18 = 0;
        status_slots_setup(obj);
    }
    else
    {
        obj->unk12 = value;
        obj->unk14 = flag;
        obj->unkC = (struct Obj *)dst;
        obj->unk4 = countdown_world_counter;
    }
}

/* A and B press: each calls figure_select_action with slot 0 when fig1's unkEC is the matching
   no-slot value (-1 for A, -2 for B), otherwise with slot 1. */
void hero_select_input(void)
{
    if (gSys.held & A_BUTTON)
    {
        if (gWorld->fig1->unkEC == -1)
        {
            figure_select_action(0);
        }
        else
        {
            figure_select_action(1);
        }
    }
    if (gSys.held & B_BUTTON)
    {
        if (gWorld->fig1->unkEC == -2)
        {
            figure_select_action(0);
        }
        else
        {
            figure_select_action(1);
        }
    }
}

/* Raster-line handler (added with raster_line_add): once the sprite link in obj->unk8 is idle, clears
 * the handler (obj->unk4). Either way it restores BG2 and BG3 vertical offsets from their RAM copies. */
void bg_restore_after_sprite(struct Obj *obj)
{
    if (obj->unk8->unk4 == 0)
    {
        obj->unk4 = 0;
    }
    REG_BG2VOFS = gUnk_0200001A;
    REG_BG3VOFS = gUnk_0200001E;
}

/* Slides the BG layers in: each frame obj->unk14 (the slide offset) grows by 3 until it reaches 0x18.
 * Then the slot-4 pair is released and bg_slide_offset_callback takes over. Both BG vertical offsets are
 * the scroll copies gUnk_0200001A / gUnk_0200001E (the REG_BG2VOFS / REG_BG3VOFS shadows) plus the slide. */
void bg_slide_in(struct Obj *obj)
{
    s32 offset = obj->unk14 + 3;

    obj->unk14 = offset;
    if ((s16)offset > 0x18)
    {
        obj->unk14 = 0x18;
        release_slot4_pair();
        obj->unkC = (struct Obj *)bg_slide_offset_callback;
    }
    REG_BG2VOFS = *(vu16 *)&gUnk_0200001A + obj->unk14;
    REG_BG3VOFS = *(vu16 *)&gUnk_0200001E + obj->unk14;
}

/* Slides the voice-message panel's child 3 units a frame toward the BG2 scroll (gUnk_0200001A, the RAM
 * copy of REG_BG2VOFS). Once it passes that value it is set there, and obj hands back to scroll_text_step. */
void child_slide_to_bg2(struct Obj *obj)
{
    struct Obj *child = obj->unkC;

    child->unk16 += 3;
    if ((s16)child->unk16 > *(vu16 *)&gUnk_0200001A)
    {
        child->unk16 = *(vu16 *)&gUnk_0200001A;
        obj->unk4 = scroll_text_step;
    }
}

/* Status display countdown: each frame takes 0x400 off gWorld->counter314. While it is still above zero the
   status slots are updated; when it runs out it is reset, the status slots are set up again and updated. */
void countdown_world_counter(struct Obj *obj)
{
    s16 *counter = (s16 *)&gWorld->counter314;

    if ((*counter -= 0x400) > 0)
    {
        status_slots_update(obj);
    }
    else
    {
        *counter = 0;
        status_slots_setup(obj);
        status_slots_update(obj);
    }
}

/* Scrolls BG2 and BG3 vertically: each RAM scroll copy plus the object's slide (unk14). Then clears the object's handler (unk4). */
void bg_slide_offset_callback(struct Obj *obj)
{
    REG_BG2VOFS = *(vu16 *)&gUnk_0200001A + obj->unk14;
    REG_BG3VOFS = *(vu16 *)&gUnk_0200001E + obj->unk14;
    obj->unk4 = 0;
}

void candidates_countdown_then_state(void);
u32 state_bits(void *part, u32 kind);
void apply_slot_reward(u32 value, u32 count);
s32 action_factor(struct PartnerObj *a, struct PartnerObj *b, u32 flags);
void body_set_pose(u32 art, struct PartnerObj *body, s32 x, s32 y);
void apply_partner_effect(struct PartnerObj *a, struct PartnerObj *b, s32 strength, s32 c, s32 x, s32 z, s32 d);
struct ContactBits
{
    u8 b0 : 1;
    u8 stage : 1;
    u8 running : 1;
    u8 rest : 5;
};

/* The same flags (gWorld byte 0x2C1) reached as a field of the world itself */
struct WorldContact
{
    u8 filler0[0x2C1];
    u8 b0 : 1;
    u8 stage : 1;
    u8 running : 1;
    u8 rest : 5;
    u8 filler2C2[0x2D6 - 0x2C2];
    u16 unk2D6;
};

/* The two possible rewards of an action entry: each halfword holds a 5-bit weight and an 11-bit
   item id. */
struct ActionDrops
{
    u8 filler0[0x28];
    u16 weight0 : 5;
    u16 item0 : 11;
    u16 weight1 : 5;
    u16 item1 : 11;
};

/* A partner's strength (s16 at +0x108) as 8.8 fixed point. */
static inline s32 strength_8_8(struct PartnerState *p)
{
    return *(s16 *)((u8 *)p + 0x108) << 8;
}

/* Not matching yet: only registers in the two strength reads differ. The original builds both
   addresses in r4 (constant in r0); here the first address stays in r0 (constant in r1), which
   swaps r0 and r4 in the second read as well. Cause: local-alloc puts the first address in r0
   and reload finds two free registers for that add, so it never moves the address out of r0
   (it does so for the second address, which then becomes an in/out reload). Ruled out: field
   access, a shared pointer or reads without the helper (the 0x108 constant is loaded once),
   other helper bodies, merged or block-local temporaries, a separate variable for the power
   value, if/else instead of the goto, /256 forms, u32 roll, other declaration orders. */
NONMATCH("asm/code_0810D6C0/resolve_contact_action.s", s32 resolve_contact_action(struct PartnerObj *actor, struct PartnerObj *target, s32 a2, s32 a3, s32 flags))
{
    struct BounceFields
    {
        u8 pad[0xAC];
        u32 bounce : 16;
        u32 speed : 16;
        u32 padB0 : 16;
        u32 accel : 16;
    };
    struct MoodField
    {
        u8 pad[0xC8];
        u32 mood : 16;
    };
    struct PartnerState *aPart;
    struct PartnerState *tPart;
    s32 scale;
    s32 effect;
    s32 mode;
    s32 roll;
    struct PartnerObj *own;
    u8 *actionData;
    s32 code;
    s32 val;
    s32 power;
    s32 kind;
    s32 cap;
    u32 act;
    s32 x;
    s32 z;
    s32 factor;

    aPart = actor->unk28;
    tPart = target->unk28;
    ((struct WorldContact *)gWorld)->running = 0;
    if ((tPart->unk7E & 6) != 2 && (tPart->unk7E & 6) != 4)
    {
        return -1;
    }
    if (*(u32 *)((u8 *)target + 8) == 0)
    {
        target = (struct PartnerObj *)((u8 *)target->unk28 + 8);
    }
    ((struct WorldContact *)gWorld)->stage = ((u32)flags >> 19) & 1;
    power = -1;
    scale = 0x100;
    effect = 0;
    if ((((u8 *)target)[0x76] & 6) == 4)
    {
        struct ObjAux *link = target->unk6C;

        if (link != 0 && (flags & 6) == 0 && (((u8 *)link)[9] & 0x80) == 0)
        {
            return 2;
        }
    }
    own = (struct PartnerObj *)((u8 *)tPart + 8);
    if (own != target || (tPart->unk7E & 6) != 4)
    {
        goto strength;
    }

    if ((flags & 0x1000) == 0)
    {
        if ((flags & 0x2000) != 0)
            kind = 1;
        else
            kind = 2;
    }
    else
    {
        kind = 0;
    }
    code = state_bits(tPart, kind);
    if (code != 1)
    {
        goto l_e68a;
    }
    if ((flags & 6) == 0)
    {
        if (((u8 *)actor->unk28)[0x12B] == 2 || (flags & 0x10000) != 0)
        {
            goto l_e5fc;
        }
        apply_partner_effect(target, actor, rand_below(3, mt19937_next()) + 1, 2, actor->unk10 / 256,
                             actor->unk18 / 256, flags & 0x10000);
    }
    goto l_e604;

l_e5fc:
    scale = 0x200;
    code = 0;
l_e604:
    if (code != 1)
    {
        goto l_e68a;
    }
    if ((flags & 6) != 2 && (flags & 6) != 4)
    {
        goto l_e68a;
    }
    if ((flags & 0x18) != 0x10 && (flags & 0x20000) == 0)
    {
        goto l_e62a;
    }
    code = 0;
    goto l_e68a;

l_e62a:
    if ((flags & 0x40000) != 0)
    {
        target->unk4C = (void *)candidates_countdown_then_state;
    }
    body_set_pose(6, actor, -0x20, -0x18);
    if (((flags >> 8) & 0xF) == 1)
    {
        ((struct BounceFields *)target)->bounce = 5;
        ((struct BounceFields *)target)->speed = 0x166;
        ((struct BounceFields *)target)->accel = 0xFE9A;
    }
    else
    {
        ((struct BounceFields *)target)->bounce = 2;
        ((struct BounceFields *)target)->speed = 0x100;
        ((struct BounceFields *)target)->accel = 0xFF00;
    }
    code |= 4;

l_e68a:
    if (code == 2)
    {
        ((struct WorldContact *)gWorld)->running = 1;
        power = 1;
        code = 0;
    }
    if (code > 0)
    {
        ((struct WorldContact *)gWorld)->running = 0;
        return (code == 1) ? 1 : 2;
    }

strength:
    actionData = *(u8 **)((u8 *)tPart + 0xF0);
    mode = 0;
    if (power > 0)
    {
        goto l_e9ea;
    }
    if ((flags & 0x18) == 0x10)
    {
        effect = 0;
    }
    else if ((flags & 0x18) == 8)
    {
        effect = (flags >> 8) & 0xF;
    }
    else
    {
        s32 n = (flags >> 8) & 0xF;

        if (n == 1)
        {
            effect = 0;
        }
        else if (n == 0)
        {
            effect = 1;
        }
    }

    switch (flags & 0x3F00000)
    {
    case 0x2000000:
        if ((*(u16 *)((u8 *)target->unk28 + 0x122) & 0x180) == 0)
        {
            struct ActionDrops *drops = (struct ActionDrops *)actionData;

            if (drops->weight0 <= (s32)rand_below(drops->weight0 + drops->weight1, mt19937_next()))
            {
                *(s16 *)((u8 *)target->unk28 + 0x122) = (*(s16 *)((u8 *)target->unk28 + 0x122) & ~0x180) | 0x100;
                act = drops->item0;
            }
            else
            {
                *(s16 *)((u8 *)target->unk28 + 0x122) = (*(s16 *)((u8 *)target->unk28 + 0x122) & ~0x180) | 0x80;
                act = drops->item1;
            }
            apply_slot_reward(act, 1);
        }
        break;
    case 0x100000:
        ((struct MoodField *)actor)->mood = 1;
        break;
    case 0x200000:
        ((struct MoodField *)actor)->mood = 2;
        break;
    case 0x400000:
        ((struct MoodField *)actor)->mood = 8;
        break;
    case 0x800000:
        ((struct MoodField *)actor)->mood = 0x20;
        break;
    case 0x1000000:
        ((struct MoodField *)actor)->mood = 0x100;
        break;
    }

    if (((flags & 0x4000) != 0 && (actionData[0x1E] & 0xC0) == 0x40)
        || ((flags & 0x8000) != 0 && (actionData[0x1E] & 0x30) == 0x10))
    {
        mode = 2;
    }
    else if (((flags & 0x4000) != 0 && (actionData[0x1E] & 0xC0) == 0x80)
             || ((flags & 0x8000) != 0 && (actionData[0x1E] & 0x30) == 0x20))
    {
        mode = 3;
    }
    else if ((flags & 0x18) == 0 && effect == 0)
    {
        roll = rand_below(0x64, mt19937_next());
        kind = *(s16 *)((u8 *)aPart + 0x108);
        if (((u8 *)aPart)[0x12B] == 7)
        {
            power = kind * 0x133;
        }
        else
        {
            power = kind << 8;
        }
        {
            s32 tgtF58;
            s32 tgt108;
            s32 kval;
            s32 range;
            s32 q;

            val = (s8)((u8 *)aPart)[0xF5] << 8;
            tgtF58 = (s8)((u8 *)tPart)[0xF5] << 8;
            tgt108 = strength_8_8(tPart);
            kval = strength_8_8(aPart);
            if (tgtF58 == 0x6300)
            {
                cap = 0;
                goto l_e99e;
            }
            range = tgtF58 * 25;
            code = range / 256;
            if (val <= code + tgtF58 + 1 && val >= tgtF58 - code - 1)
            {
                q = kval * 0xA00 / tgt108;
                if (q < 0)
                {
                    q += 0xFF;
                }
                q >>= 8;
                if (q <= 5)
                {
                    q = 6;
                }
                if (q > 16)
                {
                    q = 0xF;
                }
            }
            else
            {
                range = tgtF58 / 4;
                if (val <= range + tgtF58 + 2 && val >= tgtF58 - range - 2)
                {
                    q = kval * 0xC00 / tgt108;
                    if (q < 0)
                    {
                        q += 0xFF;
                    }
                    q >>= 8;
                    if (q <= 9)
                    {
                        q = 10;
                    }
                    if (q > 20)
                    {
                        q = 0x14;
                    }
                }
                else
                {
                    q = kval * 0x600 / tgt108;
                    if (q < 0)
                    {
                        q += 0xFF;
                    }
                    q >>= 8;
                    if (q <= 3)
                    {
                        q = 4;
                    }
                    if (q > 10)
                    {
                        q = 10;
                    }
                }
            }
            cap = q;
            if (power != kval)
            {
                cap += 0xF;
                if (cap > 0x19)
                {
                    cap = 0x19;
                }
            }
        }

    l_e99e:
        if ((u32)roll < (u32)cap)
        {
            effect = 2;
            flags = (flags & 0xFFFFFCFF) | (effect << 8);
            mode = 1;
        }
    }

    factor = action_factor(actor, target, flags);
    {
        s32 t = factor * scale;

        if (t < 0)
        {
            t += 0xFF;
        }
        power = t >> 8;
    }
    switch (mode)
    {
    case 2:
        power <<= 1;
        break;
    case 3:
        power = -power;
        break;
    }

l_e9ea:
    if ((flags & 0x4000000) != 0)
    {
        x = target->unk10 / 256 + (s8)((u8 *)target)[0xC3];
        z = target->unk18 / 256 + (s8)((u8 *)target)[0xC5];
    }
    else
    {
        x = target->unk10 / 256 + (s8)((u8 *)target)[0xC3];
        z = 0;
    }
    apply_partner_effect(actor, target, power, effect, x, z, mode);

    if ((flags & 0x18) == 0 && effect != 1)
    {
        kind = ((u8 *)aPart)[0x12B];
        if ((kind == 4 && (flags & 6) == 0) || (kind == 5 && (flags & 6) == 2)
            || (kind == 6 && (flags &= 6) == 4))
        {
            ((struct WorldContact *)gWorld)->unk2D6 = target->unkBA;
        }
    }

    if ((tPart->unk111 & 2) == 0 && tPart->unkF6 == 0)
    {
        obj_stop(own);
        tPart->unk11E = 0;
        return -1;
    }
    return 0;
}
END_NONMATCH

void apply_partner_effect(struct PartnerObj *a, struct PartnerObj *b, s32 strength, s32 c, s32 x, s32 z, s32 d);
// Hits `partner` (only while its state bits 1-2 say 2 or 4) with an amount worked out like damage:
// obj's power (aux +0xC) * 0x66 scaled by obj's state +0x10A, minus partner's +0x104 * 0x33 scaled
// by partner's +0x10C, all / 256, at least 1. `mode` picks the effect kind (1 -> 1, 3 -> 2 and turns
// partner +0xB2 by 0x400). Afterwards a partner whose +0xF6 is 0 (and bit 1 of +0x111 clear) is
// stopped; otherwise obj's aux flag 0x80 copies +0x54 to +0x4C, partner's +0x30 object is released
// and partner's +0x58 callback runs. Always returns 1.
u32 partner_link_update(struct PartnerObj *obj, struct PartnerObj *partner, u32 mode)
{
    s32 amount;
    s32 t;
    s32 effect;
    s32 remaining;
    s32 power;
    s32 powerScale;
    s32 resist;
    s32 resistScale;

    switch (partner->unk28->unk7E & 6)
    {
    case 2:
    case 4:
        break;
    default:
        return 1;
    }
    power = obj->unk6C->unkC;
    powerScale = obj->unk28->unk10A;
    resist = partner->unk28->unk104;
    resistScale = partner->unk28->unk10C;
    amount = power * 0x66;
    amount = (amount * powerScale) / 0x100;
    t = resist * 0x33;
    amount -= (t * resistScale) / 0x100;
    t = amount;
    if (amount < 0)
        t += 0xFF;
    amount = t >> 8;
    if (amount <= 0)
        amount = 1;
    effect = 0;
    if (mode == 2)
    {
        partner->unkB2 = effect;
    }
    else if (mode == 1)
    {
        partner->unkB2 = effect;
        effect = 1;
    }
    else if (mode == 3)
    {
        partner->unkB2 += 0x400;
        effect = 2;
    }
    else
    {
        partner->unkB2 = effect;
    }
    apply_partner_effect(obj, partner, amount, effect, partner->unk10 / 0x100, partner->unk18 / 0x100, 0);
    if ((partner->unk28->unk111 & 2) == 0)
    {
        remaining = partner->unk28->unkF6;
        if (remaining == 0)
        {
            obj_stop(partner);
            partner->unk28->unk11E = remaining;
            return 1;
        }
    }
    if (obj->unk6C != 0 && (obj->unk6C->unk8 & 0x80) != 0 && obj->unk54 != 0)
        obj->unk4C = obj->unk54;
    if (partner->unk30 != 0)
        obj_release(partner->unk30);
    if (partner->unk58 != 0)
        partner->unk58(partner, obj, 0);
    return 1;
}

/*
 * Takes a random step off the partner's remaining count (unkF6, clamped at zero): 2-6 when
 * unk120's low bits are set, else 4-12, doubled while the world's flags0D bit 0 is set. At zero
 * the object stops (unless unk111 bit 1 holds it). Then it sets the step and the display offsets
 * from its position. A negative unkEC takes the figure path: it sets the sprite code, sets the
 * world's figure mode once the count is used up, and plays a sound.
 */
u32 hero_random_offset(struct PartnerObj *obj)
{
    struct PartnerState *state = obj->unk28;
    s32 amount;
    s32 remaining;

    if (state->unk120 & 7)
        amount = rand_below(5, mt19937_next()) + 2;
    else
        amount = rand_below(9, mt19937_next()) + 4;
    if (gWorld->flags0D & 1)
        amount *= 2;
    if (state->unkF6 - amount < 0)
        state->unkF6 = 0;
    else
        state->unkF6 -= amount;
    if ((state->unk111 & 2) == 0)
    {
        remaining = state->unkF6;
        if (remaining == 0)
        {
            obj_stop(obj);
            state->unk11E = remaining;
        }
    }
    obj->unkBA = amount;
    obj->unkC2 = 4;
    obj->unkBC = obj->unk10 / 0x100 + (s8)obj->unk28->unkE4[4];
    obj->unkBE = obj->unk14 / 0x100 + (s8)obj->unk28->unkE4[5];
    obj->unkC0 = obj->unk18 / 0x100 + (s8)obj->unk28->unkE4[6];
    if (state->unkEC < 0)
    {
        obj->unkB8 = 0x2020;
        if (state->unkF6 == 0)
        {
            gWorld->figMode = 1;
            gWorld->figLead2 = ~state->unkEC;
        }
        set_slot_value(state->unkEC == -1 ? 0xE7 : 0x14D, -1);
    }
    else
    {
        obj->unkB8 = 0x193;
    }
    return 1;
}

extern u8 *gParty;

/* `value` plus the bonus from the party's four gear slots (0xFF: empty), weighted 0x33, 0x33, 0x40,
 * 0x4C, / 0x100; minus it when `sub` is set. */
static inline s32 party_gear_apply(s32 value, s32 sub)
{
    s32 first = (gParty[0x8A] != 0xFF) ? gParty[0x8A] * 0x33 : 0;
    s32 sum = first;

    if (gParty[0x8B] != 0xFF)
        sum += gParty[0x8B] * 0x33;
    if (gParty[0x8C] != 0xFF)
        sum += gParty[0x8C] * 0x40;
    if (sub)
    {
        if (gParty[0x8D] != 0xFF)
            return value - (sum + gParty[0x8D] * 0x4C) / 0x100;
        return value - sum / 0x100;
    }
    if (gParty[0x8D] != 0xFF)
        return value + (sum + gParty[0x8D] * 0x4C) / 0x100;
    return value + sum / 0x100;
}

void attach_marker_to_part(struct PartnerObj *obj, struct PartnerObj *marker, s32 damage, s32 idx, s32 arg5, s32 arg6, s32 arg7);
u8 anim_dispatch(struct PartnerState *part, u32 mode, u32 arg, u32 arg2);
void set_cur_flags_both(u32 value);
void obj_task_attach(struct PartnerState *obj);
void obj_task_attach_idx(struct PartnerState *obj);

/* Apply one hit from attacker to target: scale the damage by the attacker's bonus, subtract it from the target's HP (negative amounts heal, capped at max HP), then play the hit animation and queue the hit's marker and sound codes. */
void apply_partner_effect(struct PartnerObj *attacker, struct PartnerObj *target, s32 amount, s32 code_idx, s32 pos_x, s32 pos_z, s32 extra)
{
    struct PartnerState *attacker_stats;
    u16 *codes;

    if (target->unk28 == NULL)
    {
        ((struct ContactBits *)((u8 *)gWorld + 0x2C1))->running = 0;
        return;
    }
    if (target->unk28->unkEC < 0)
    {
        ((struct ContactBits *)((u8 *)gWorld + 0x2C1))->running = 0;
        attach_marker_to_part(attacker, target, amount, code_idx, pos_x, pos_z, 0);
        return;
    }
    if (!((struct ContactBits *)((u8 *)gWorld + 0x2C1))->running)
    {
        attacker_stats = attacker->unk28;
        if (attacker_stats->unk124 != 0)
        {
            amount = amount * attacker_stats->unk124 / 0x100;
            attacker_stats->unk124 = 0;
        }
        if (attacker->unk28->unk12B == 9)
            amount = (amount > 0) ? party_gear_apply(amount, 0) : party_gear_apply(amount, 1);
    }
    ((struct ContactBits *)((u8 *)gWorld + 0x2C1))->running = 0;
    if (gWorld->flags0D & 1)
        amount *= 2;
    ((struct Flags0B *)&target->unk76)->high = 1;
    if (!(target->unk77 & 0x80))
    {
        if (target->unk28->unkF6 <= amount)
            target->unk28->unkF6 = 0;
        else
            target->unk28->unkF6 -= amount;
        if (amount < 0)
        {
            if (target->unk28->unkF6 > target->unk28->unkF8)
                target->unk28->unkF6 = target->unk28->unkF8;
            amount = -amount;
        }
        else if (attacker->unkC8 != 0)
        {
            anim_dispatch(target->unk28, attacker->unkC8, attacker->unkCC, attacker->unkCA);
        }
        attacker->unkC8 = 0;
        attacker->unkCC = 0;
        attacker->unkCA = 0;
    }
    if (gWorld->active->unkEC < 0)
    {
        set_cur_flags_both(0x20);
        obj_task_attach_idx(target->unk28);
    }
    else
    {
        set_cur_flags_both(0x800);
        obj_task_attach(target->unk28);
    }
    target->unkB4 = attacker;
    if (attacker->unk6C != NULL)
    {
        codes = *(u16 **)attacker->unk6C;
        if (codes[0] != 0x193)
            target->unkB8 = codes[code_idx];
        else
            target->unkB8 = codes[0];
    }
    target->unkBA = amount;
    target->unkC2 = extra;
    target->unkBC = pos_x;
    target->unkBE = target->unk14 / 0x100;
    target->unkC0 = pos_z;
}
