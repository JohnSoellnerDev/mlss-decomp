/* agbcc: -fno-builtin */
/* Object and sprite-task framework as one large run: number popups, frame task runner, raster
 * interrupts, object drawing, hero body and task states, and pose application to parts. */

#include "global.h"
#include "struct/flags76_bits.h"
#include "struct/sprite_record.h"
#include "struct/task.h"
#include "struct/sprite_part.h"
#include "struct/obj_slot.h"
#include "struct/sys.h"
#include "struct/sprite_obj.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/bits12.h"
#include "struct/bits1_f.h"
#include "struct/task_data.h"
#include "struct/sprite_state.h"
#include "struct/sprite.h"
#include "struct/sprite_node.h"
#include "struct/model_ctx.h"
#include "struct/part_template.h"
#include "struct/task_node.h"
#include "struct/rec_bits.h"
#include "struct/map_obj.h"
#include "struct/sprite_rec.h"
#include "struct/part_obj.h"
#include "struct/pose_bits12.h"
#include "struct/pose_bits11.h"
#include "structs.h"
#include "ram_routines.h"
#include "actor/actor_candidates.h"
#include "battle/battle_display.h"
#include "effect/particle_points.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/tile_slots.h"
#include "system/agb_main.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "text/text_window.h"
#include "battle/partner_contact.h"
#include "menu/menu_objects.h"
#include "scene/world_task.h"
#include "script/part_cmds.h"
#include "script/scene_task.h"
#include "script/slot_values.h"
#include "actor/actor_motion.h"
#include "battle/turn_states.h"
#include "field/map_loader.h"

extern struct Sys gSys;

/* A rising number's position and motion; taken from World.nodePool, back there when it's gone. */
struct PopupNode
{
    struct PopupNode *next;
    s32 x;      /* screen position, 8.8 fixed point */
    s32 y;
    u8 *out;    /* set to 1 while the number shows, 0 once it's gone (may be NULL) */
    s16 vx;     /* speed per frame, 8.8 fixed point */
    u16 vy;
    u8 filler14[2];
    u16 life;   /* frames left in the current step (rise, then fade) */
    s16 kind;   /* OBJ palette (POPUP_PAL_*) */
};

struct PopupDirtyBits
{
    u8 unk0 : 1;
    u8 bit1 : 1;
    u8 unk2 : 6;
};

struct SpriteRing;

struct PartIndexBits
{
    u8 low : 3;
    u8 high : 5;
} __attribute__((packed));

struct LevelBits
{
    u8 lo2 : 2;
    u8 mid2 : 2;
    u8 hi4 : 4;
} __attribute__((packed));

/* SpriteObj + 0x78 (draw_obj_pose): bit 0 blocks the number popup, bit 2 the pose; bits 1 and 3
   are copied down into them at the end of each draw. */
struct ObjDrawBits
{
    u8 noPopup : 1;
    u8 noPopupNext : 1;
    u8 noPose : 1;
    u8 noPoseNext : 1;
    u8 hi4 : 4;
} __attribute__((packed));

/* SpriteRing.flags111 */
struct RingFlags111
{
    u8 lo3 : 3;
    u8 timed : 1; /* draw_obj_pose: no effect, the pose runs on obj_timer_task */
    u8 hi4 : 4;
};

struct ModeBits
{
    u8 lo1 : 1;
    u8 mode : 2;
    u8 hi5 : 5;
};

#define OBJ_SLOT_PART(slot) ((struct SpritePart *)((u8 *)(slot) + 8))

struct SpriteObj;

typedef s32 (*ObjHandler)(struct SpriteObj *obj, struct SpritePart *part);
/* obj_run_part calls the same handlers with the search_frame_pairs result as well */
typedef s32 (*PartHandler)(struct SpriteObj *obj, void *part, s32 frames);

struct RingFlagsBits
{
    u8 bit0 : 1;
    u8 rest : 7;
};

struct RecordStateBits
{
    u8 lo1 : 1;
    u8 mid2 : 2;
    u8 hi5 : 5;
};

struct SpriteRing
{
    u8 filler0[0xEC];
    s16 kind;
    u8 fillerEE[0xF6 - 0xEE];
    s16 f6;
    u8 fillerF8[0x111 - 0xF8];
    u8 flags111;
    u8 filler112[0x11E - 0x112];
    u16 flags11E;
};

// A scanline (VCOUNT) interrupt entry. Nodes come from the same free pool as tasks
// (World.taskFree) and share their first two fields; the list is sorted by line.
struct RasterNode
{
    struct RasterNode *next;
    u32 fn; // run once per frame by task_frame_update; 0 frees the node
    u8 filler8[4];
    void (*handler)(struct RasterNode *node); // run by raster_irq_vcount at the line
    s16 line;
};

extern struct World *gWorld;
#define IRQ_SLOT_VCOUNT 3 // set_irq_callback
extern vu16 gUnk_02000004; // shadow of REG_DISPSTAT
extern u8 *gMemRoutines;
extern u8 gGlyphIndexTable[];
extern u32 gMapTable[];
extern u8 gUnk_02000440[]; /* shadow of OBJ palette 14 */
extern u8 iwram_copy[];

/* OBJ palettes of the number popups (number_popup's kind) */
#define POPUP_PAL_NUMBER 11
#define POPUP_PAL_SPECIAL 14 /* gUnk_02000440, loaded before use */
extern u8 iwram_div[];

/* gSys offsets: two 1 KiB OAM buffers, the bit picking the one being filled, and the write
 * cursor of the OAM queue. */
#define SYS_OAM_BUFFER 0x80

/* oam_write_tiles (code_0807ED70.c) as the original inlined it here: writes the BCD digits of
 * `tiles` right to left as 8x8 OBJs (tile 0x49 + 2 * digit) ending at x, in OBJ palette `prio`. */
static inline void oam_write_tiles_inline(u32 tiles, s32 x, s32 y, u32 prio, u32 right)
{
    u16 *oam;

    if (right != 0)
    {
        x = number_right_edge(tiles, x);
    }
    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (tiles & 0xF) * 2 + 0x49;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | (prio << 12);
        oam += 4;
        tiles >>= 4;
    } while (tiles != 0);
    gSys.oamCur = oam;
}


/* Shows `value` as a number that pops up from the world point (x, y, z) in OBJ palette `kind` and
 * sets *out to 1 until it's gone. Side 1 is number_popup_spawn's (up and to the left); otherwise
 * it starts 8 px right of and 16 px above the point, flies up and right, and slows down for 14
 * frames (popup_rise_step) before it fades. Returns the task that draws it. */
struct Task *number_popup(u32 value, s32 x, s32 y, s32 z, s32 side, s32 kind, u8 *out)
{
    struct Task *task;
    struct PopupNode *node;
    struct World *world;
    struct World **pworld;
    u32 drawFn;

    if (side == 1)
    {
        return number_popup_spawn(value, x, y, z, kind);
    }
    pworld = &gWorld;
    /* take a task from the free list and put it at the head of the task list */
    world = *pworld;
    drawFn = (u32)task_draw_step_b;
    task = world->taskFree;
    world->taskFree = task->next;
    task->next = world->taskList;
    task->fn = drawFn;
    task->timer = 0;
    world->taskList = task;
    node = (*pworld)->nodePool;
    (*pworld)->nodePool = node->next;
    ((void (*)(u32, void *, u32))gMemRoutines)(0, node, sizeof(struct PopupNode));
    /* world point to screen */
    offset_three_words((*pworld)->focus24C, &x, &y, &z, 0);
    if (out != NULL)
        *out = 1;
    node->out = out;
    node->x = (x + 8) << 8;
    node->vx = 0x100;
    node->y = (y - 0x10) << 8;
    node->vy = 0xFD9A;
    node->kind = kind;
    node->life = 14;
    task->fn = (u32)popup_rise_step;
    task->data = (u8 *)to_bcd(value);
    task->node = node;
    return task;
}

/* One frame of a rising number: its horizontal speed decays and it accelerates downward, it's drawn at its position, and once its life runs out it switches to popup_fade_step for 0x18 frames. */
void popup_rise_step(struct Task *task)
{
    struct PopupNode *node = task->node;
    s32 life;

    node->vx = (node->vx * 0xFA) / 0x100;
    node->vy += 0x3D;
    node->x += node->vx;
    node->y += (s16)node->vy;
    oam_write_tiles((u32)task->data, node->x / 0x100, node->y / 0x100, node->kind, 0);
    ((struct PopupDirtyBits *)&gWorld->flags0B.byte)->bit1 = 1;
    life = node->life - 1;
    node->life = life;
    if ((u16)life == 0)
    {
        node->life = 0x18;
        task->fn = (u32)popup_fade_step;
    }
}

/* One frame of a fading number: it is drawn at its position and its life counts down. When the
 * life runs out, the number's output flag is cleared, the node goes back to World.nodePool and
 * the task's fn is set to 0, which frees the task. */
void popup_fade_step(struct Task *task)
{
    struct PopupNode *node = task->node;
    u8 *out;
    s16 life;
    s32 lifeLeft;

    oam_write_tiles((u32)task->data, node->x / 0x100, node->y / 0x100, node->kind, 0);
    ((struct PopupDirtyBits *)&gWorld->flags0B.byte)->bit1 = 1;
    lifeLeft = node->life - 1;
    node->life = lifeLeft;
    life = lifeLeft;
    if (life == 0)
    {
        out = node->out;
        if (out != NULL)
            *out = 0;
        if (node != NULL)
        {
            node->next = gWorld->nodePool;
            gWorld->nodePool = node;
        }
        task->fn = life;
    }
}

/* number_popup's side 1: shows `value` as a number that pops up from the world point (x, y, z)
 * in OBJ palette `kind`, starting 12 px left of and 24 px above it, flying up and left and
 * slowing down for 14 frames (popup_rise_step_b) before it fades. Its node's `out` stays NULL.
 * Returns the task that draws it. */
struct Task *number_popup_spawn(u32 value, s32 x, s32 y, s32 z, s32 kind)
{
    struct Task *task;
    struct PopupNode *node;
    struct World *world;
    struct World **pworld;
    u32 drawFn;

    pworld = &gWorld;
    /* take a task from the free list and put it at the head of the task list */
    world = *pworld;
    drawFn = (u32)task_draw_step_a;
    task = world->taskFree;
    world->taskFree = task->next;
    task->next = world->taskList;
    task->fn = drawFn;
    task->timer = 0;
    world->taskList = task;
    node = (*pworld)->nodePool;
    (*pworld)->nodePool = node->next;
    ((void (*)(u32, void *, u32))gMemRoutines)(0, node, sizeof(struct PopupNode));
    /* world point to screen */
    offset_three_words((*pworld)->focus24C, &x, &y, &z, 0);
    node->x = (x - 12) << 8;
    node->vx = -0xCC;
    node->y = (y - 24) << 8;
    node->vy = -0x166;
    node->kind = kind;
    node->life = 14;
    task->fn = (u32)popup_rise_step_b;
    task->data = (u8 *)to_bcd(value);
    task->node = node;
    return task;
}

// One frame of a rising popup number: its horizontal speed eases off, gravity pulls its
// vertical speed down, it is drawn and the screen is marked dirty. When its rise time runs
// out it starts the fade step, which lasts 0x18 frames.
void popup_rise_step_b(struct Task *task)
{
    struct PopupNode *node = task->node;
    s32 framesLeft;

    node->vx = (node->vx * 0xFA) / 0x100;
    node->vy += 0x3D;
    node->x += node->vx;
    node->y += (s16)node->vy;
    oam_write_tiles((u32)task->data, node->x / 0x100, node->y / 0x100, node->kind, 0);
    ((struct PopupDirtyBits *)&gWorld->flags0B.byte)->bit1 = 1;
    framesLeft = node->life - 1;
    node->life = framesLeft;
    if ((u16)framesLeft == 0)
    {
        node->life = 0x18;
        task->fn = (u32)popup_fade_step_b;
    }
}

/* One frame of a popup's fade step: draws its digits, marks the screen dirty and counts its life down.
 * When the life runs out it clears the popup's out flag, returns its node to the world's pool and
 * clears the task's function, which ends the task. */
void popup_fade_step_b(struct Task *task)
{
    struct PopupNode *node = task->node;
    u8 *out;
    s16 life;
    s32 remaining;

    oam_write_tiles((u32)task->data, node->x / 0x100, node->y / 0x100, node->kind, 0);
    ((struct PopupDirtyBits *)&gWorld->flags0B.byte)->bit1 = 1;
    remaining = node->life - 1;
    node->life = remaining;
    life = remaining;
    if (life == 0)
    {
        out = node->out;
        if (out != NULL)
            *out = 0;
        if (node != NULL)
        {
            node->next = gWorld->nodePool;
            gWorld->nodePool = node;
        }
        task->fn = life;
    }
}

/* Spawns a floating digit popup: copies the glyph tile picked by gSys[0x888] into the object tile
 * buffer, sets the 0x4000 flag in gSys, starts a countdown task (from the free list) holding the
 * digit in BCD, and takes a popup node from the pool that rises from (x, y) with vy 0xFF00 for
 * 10 frames. Single digits sit 4 pixels right of x, larger numbers 8. */
struct Task *popup_digit_spawn(u32 digit, s32 x, s32 y, s32 z, u32 flag)
{
    struct World **pworld;
    struct PopupNode *node;
    struct Task *task;
    struct Task *t;
    struct World *state;
    u32 glyphIndex;
    u32 glyphTile;
    u8 *table;
    u32 fn;
    u32 zero;
    void (*copy)(u8 *, u8 *, u32);

    copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
    table = gGlyphIndexTable;
    glyphIndex = (gSys.linkMode != 0) ? 0x1C : 0x1A;
    glyphTile = *(u16 *)(table + glyphIndex);
    copy((u8 *)gMapTable + *(u32 *)((u8 *)gMapTable + (glyphTile << 2)), gUnk_02000440, 0x20);
    gSys.objPalDirty |= 0x4000;
    zero = 0;
    pworld = &gWorld;
    state = *pworld;
    fn = (u32)task_anim_countdown;
    t = state->taskFree;
    state->taskFree = t->next;
    t->next = state->taskList;
    t->fn = fn;
    t->timer = zero;
    state->taskList = t;
    task = t;
    {
        struct PopupNode *n = (*pworld)->nodePool;

        (*pworld)->nodePool = n->next;
        ((void (*)(u32, void *, u32))gMemRoutines)(0, n, 0x1C);
        node = n;
    }
    offset_three_words((*pworld)->focus24C, &x, &y, &z, zero);
    if (digit <= 9)
        node->x = x + 4;
    else
        node->x = x + 8;
    node->x = node->x << 8;
    node->y = y << 8;
    node->vy = 0xFF00;
    node->life = 0xA;
    task->data = (u8 *)to_bcd(digit);
    task->node = node;
    return task;
}
/*
 * Moves a rising number in its wave step: gravity pulls vy down by 0xB4 each frame, the number moves up,
 * and it is drawn at its position with a value from its remaining life. Once it has risen above the
 * screen top (y < -16 tiles) its node goes back to the world's node pool and the task ends.
 */
void popup_wave_step(struct Task *task)
{
    struct PopupNode *node = task->node;
    u8 *digits;
    s32 life;

    node->vy -= 0xB4;
    node->y += (s16)node->vy;
    life = node->life - 1;
    node->life = life;
    digits = task->data;
    oam_write_number((u32)digits, node->x / 0x100, node->y / 0x100, ((s16)node->life * 2 + (s16)node->life) * 4, 0);
    ((struct PopupDirtyBits *)&gWorld->flags0B.byte)->bit1 = 1;
    if (node->y / 0x100 <= -16)
    {
        if (node != NULL)
        {
            node->next = gWorld->nodePool;
            gWorld->nodePool = node;
        }
        task->fn = 0;
    }
}

/* Writes a number of hex digits as OBJ sprites at (x, y), scaled by scale/256 through an affine slot
   taken from the world (the digits are right-aligned to x when rightAlign is set). A scale above
   0xFF writes them unscaled instead, through oam_write_tiles_inline. */
void oam_write_number(u32 digits, s32 x, s32 y, s32 scale, s32 rightAlign)
{
    u16 *oam;
    s32 affineSlot;
    s32 invScale;
    u32 bank;
    u32 off;
    struct OamAffineParams *params;

    if (scale <= 0)
        return;
    if (scale > 0xFF)
    {
        oam_write_tiles_inline(digits, x, y, 0xE, 0);
        return;
    }
    oam = gSys.oamCur;
    affineSlot = ((struct WorldAffineBits *)gWorld)->affineNext--;
    invScale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x10000, scale);
    bank = gSys.oamBank;
    bank <<= 10;
    off = (affineSlot << 5) + (u32)(((u8 *)&gSys) + SYS_OAM_BUFFER);
    params = (struct OamAffineParams *)(bank + off);
    params->pa = invScale;
    params->pb = 0;
    params->pc = 0;
    params->pd = scale;
    y = (y - 8) & 0xFF;
    x -= 4;
    if (rightAlign != 0)
        x = number_right_edge(digits, x);
    do
    {
        s32 tile = (digits & 0xF) * 2 + 0x49;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8300;
        oam[1] = x | (affineSlot << 9);
        oam[2] = tile | 0xE000;
        oam += 4;
        digits >>= 4;
    } while (digits != 0);
    gSys.oamCur = oam;
}

// Turns on the VCOUNT interrupt and adds a raster node (taken from the task free pool) that calls
// `handler` when the screen reaches scanline `line`. The list stays sorted by line, a new node going
// after those with the same line. `frameFn` runs once per frame (task_frame_update) until it sets
// node->fn to 0; without one the node gets the empty raster_irq_default and stays until removed.
void *raster_line_add(void *handler, s32 line, void *frameFn)
{
    struct RasterNode *node;
    struct RasterNode *cur;
    struct RasterNode *prev;
    vu16 *irqReg;

    set_irq_callback(IRQ_SLOT_VCOUNT, raster_irq_vcount);
    REG_IME = 0;
    gUnk_02000004 &= 0xFF; // clear the VCOUNT line setting
    gUnk_02000004 |= DISPSTAT_VCOUNT_IRQ;
    irqReg = (vu16 *)REG_ADDR_IE;
    *irqReg |= IRQ_VCOUNT;
    irqReg++; // REG_IF
    *irqReg |= IRQ_VCOUNT;
    REG_IME = 1;

    node = (struct RasterNode *)gWorld->taskFree;
    gWorld->taskFree = (struct Task *)node->next;

    cur = gWorld->rasterList;
    prev = NULL;
    while (cur != NULL && line >= cur->line)
    {
        prev = cur;
        cur = cur->next;
    }
    node->next = cur;
    if (prev == NULL)
        goto insert_at_head;
    prev->next = node;
linked:
    if (frameFn == NULL)
        goto no_frame_fn;
    node->fn = (u32)frameFn;
    goto set_fields;
insert_at_head:
    gWorld->rasterList = node;
    goto linked;
no_frame_fn:
    node->fn = (u32)raster_irq_default;
set_fields:
    node->handler = handler;
    node->line = line;
    return node;
}

// Runs once per frame: calls the frame hook, then every frame task and every raster
// node's per-frame callback, returning to the free pool those whose fn is (or became) 0.
// Then re-arms the VCOUNT interrupt for the first raster line, or turns it off when
// no raster nodes are left.
void task_frame_update(void)
{
    struct Task **head;
    struct Task *task;
    struct Task *next;
    struct Task *prev;
    struct Task *cur;
    struct RasterNode **rhead;
    struct RasterNode *node;
    struct RasterNode *rnext;
    struct RasterNode *rprev;
    struct RasterNode *rcur;
    struct RasterNode *first;
    struct World *world;

    if (gWorld->frameHook != NULL)
        gWorld->frameHook();

    head = &gWorld->frameTasks;
    prev = NULL;
    task = *head;
    while (task != NULL)
    {
        next = task->next;
        if (task->fn != 0)
        {
            ((void (*)(struct Task *))task->fn)(task);
            if (task->fn != 0)
            {
                prev = task;
                goto keep_task;
            }
        }
        // Finished: unlink it and put it back on the free list.
        if (prev != NULL)
        {
            prev->next = next;
        }
        else
        {
            cur = *head;
            if (cur == task)
            {
                *head = next;
            }
            else
            {
                do
                {
                    prev = cur;
                    cur = prev->next;
                } while (cur != task);
                prev->next = next;
            }
        }
        task->next = gWorld->taskFree;
        gWorld->taskFree = task;
    keep_task:
        task = next;
    }

    if (gWorld->slot4 != NULL)
        flush_copy_queue(gWorld->slot4);

    if (gWorld->rasterList != NULL)
    {
        rhead = &gWorld->rasterList;
        rprev = NULL;
        node = *rhead;
        do
        {
            rnext = node->next;
            if (node->fn != 0)
            {
                ((void (*)(struct RasterNode *))node->fn)(node);
                if (node->fn != 0)
                {
                    rprev = node;
                    goto keep_node;
                }
            }
            if (rprev != NULL)
            {
                rprev->next = rnext;
            }
            else
            {
                rcur = *rhead;
                if (rcur == node)
                {
                    *rhead = rnext;
                }
                else
                {
                    do
                    {
                        rprev = rcur;
                        rcur = rprev->next;
                    } while (rcur != node);
                    rprev->next = rnext;
                }
            }
            node->next = (struct RasterNode *)gWorld->taskFree;
            gWorld->taskFree = (struct Task *)node;
        keep_node:
            node = rnext;
        } while (node != NULL);

        world = gWorld;
        first = world->rasterList;
        if (first != NULL)
        {
            REG_IME = 0;
            REG_DISPSTAT &= 0xFF;
            REG_DISPSTAT = (first->line << DISPSTAT_VCOUNT_SHIFT) | DISPSTAT_VCOUNT_IRQ | REG_DISPSTAT;
            REG_IE |= IRQ_VCOUNT;
            REG_IF |= IRQ_VCOUNT;
            REG_IME = 1;
            world->rasterCur = first;
        }
        else
        {
            set_irq_callback(IRQ_SLOT_VCOUNT, NULL);
            REG_IME = 0;
            gUnk_02000004 &= ~DISPSTAT_VCOUNT_IRQ;
            REG_IE &= ~IRQ_VCOUNT;
            REG_IF |= IRQ_VCOUNT;
            REG_IME = 1;
        }
    }
}

// Runs the raster nodes whose line has passed, then arms the VCOUNT interrupt for the next
// node's line. number_popup_raster returns DISPSTAT's HBlank flag: the line is only
// programmed while HBlank is set, so the change lands between scanlines.
void raster_irq_vcount(void)
{
    struct RasterNode *node;
    struct RasterNode *next;
    s32 line;
    s32 nextLine;
    u32 dispstat;
    s32 (*hblankFlag)(void);

    node = gWorld->rasterCur;
    line = node->line;
    hblankFlag = number_popup_raster;
    for (;;)
    {
        if (node->handler != NULL)
            node->handler(node);
        next = node->next;
        if (next == NULL)
            return;
        nextLine = next->line;
        if (line < nextLine)
        {
            gWorld->rasterCur = next;
            dispstat = nextLine << DISPSTAT_VCOUNT_SHIFT;
            while (hblankFlag() == 0)
                ;
            REG_IME = 0;
            REG_DISPSTAT = REG_DISPSTAT & 0xFF;
            dispstat |= DISPSTAT_VCOUNT_IRQ;
            dispstat |= REG_DISPSTAT;
            REG_DISPSTAT = dispstat;
            REG_IE |= IRQ_VCOUNT;
            REG_IF |= IRQ_VCOUNT;
            REG_IME = 1;
            return;
        }
        node = next;
    }
}

/* Pops up `value` (e.g. HP lost or gained) at the object's position plus (x, y, z). Kinds 0-2: a
 * number in OBJ palette 11; kind 4: the same in palette 14, which it loads first (and sets bit
 * 0x4000 of gWorld->flags12 and of gSys's first halfword); kind 3: popup_digit_spawn. The number
 * flies left when the object's ring kind is negative. Nothing for a negative value. */
void obj_draw_part(struct SpriteObj *obj, s32 value, s32 kind, s32 x, s32 y, s32 z)
{
    void (*copy)(u8 *, u8 *, u32);
    u8 *table;
    u32 paletteEntry;

    if (value < 0)
        return;
    x += obj->unk38 / 0x100 + (s8)obj->ofsX;
    y += obj->unk3C / 0x100 + (s8)obj->ofsY;
    z += obj->unk40 / 0x100 + (s8)(u8)obj->unkC5;
    switch (kind)
    {
    case 0:
    case 1:
    case 2:
        if (((struct SpriteRing *)obj->ring)->kind < 0)
            number_popup(value, x, y, z, 1, POPUP_PAL_NUMBER, &obj->popupShown);
        else
            number_popup(value, x, y, z, 0, POPUP_PAL_NUMBER, &obj->popupShown);
        break;
    case 4:
        gWorld->flags12 |= 0x4000;
        if (((struct SpriteRing *)obj->ring)->kind < 0)
            number_popup(value, x, y, z, 1, POPUP_PAL_SPECIAL, &obj->popupShown);
        else
            number_popup(value, x, y, z, 0, POPUP_PAL_SPECIAL, &obj->popupShown);
                  copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
        table = gGlyphIndexTable;
        paletteEntry = (gSys.linkMode != 0) ? 0x24 : 0x22;
        copy((u8 *)gMapTable + *(u32 *)((u8 *)gMapTable + (*(u16 *)(table + paletteEntry) << 2)), gUnk_02000440, 0x20);
        gSys.objPalDirty |= 0x4000;
        break;
    case 3:
        if (((struct SpriteRing *)obj->ring)->kind < 0)
            popup_digit_spawn(value, x, y, z, 1);
        else
            popup_digit_spawn(value, x, y, z, 0);
        break;
    }
}

/* Draws an object's popup number or digit (when its value is set and popups are not suppressed), then
 * starts its pose or action when a pose is pending, and clears the pending flags. */
void draw_obj_pose(struct SpriteObj *obj)
{
    u32 pose;
    s32 popupValue;
    s32 posX;
    s32 posY;
    s32 posZ;
    s32 kind;
    u8 *popupPos;
    struct SpriteRing *ring;
    struct ObjDrawBits *drawFlags;
    void (*copyFn)(u8 *, u8 *, u32);
    u8 *glyphTable;
    u32 paletteEntry;
    u8 busy;
    s8 action;
    s32 shift;

    pose = obj->b8;
    popupValue = *(u16 *)((u8 *)obj + 0xBA);
    posX = *(s16 *)((u8 *)obj + 0xBC);
    popupPos = (u8 *)obj + 0xBE;
    posY = *(s16 *)popupPos;
    posZ = *(s16 *)((u8 *)obj + 0xC0);
    kind = *((u8 *)obj + 0xC2);
    ring = (struct SpriteRing *)obj->ring;
    if (popupValue >= 0 && !((struct ObjDrawBits *)((u8 *)obj + 0x78))->noPopup)
    {
        switch (kind)
        {
        case 0:
        case 1:
        case 2:
            if (ring->kind < 0)
                number_popup(popupValue, posX, posY, posZ, 1, POPUP_PAL_NUMBER, popupPos);
            else
                number_popup(popupValue, posX, posY, posZ, 0, POPUP_PAL_NUMBER, popupPos);
            break;
        case 4:
            gWorld->flags12 |= 0x4000;
            if (ring->kind < 0)
                number_popup(popupValue, posX, posY, posZ, 1, POPUP_PAL_SPECIAL, popupPos);
            else
                number_popup(popupValue, posX, posY, posZ, 0, POPUP_PAL_SPECIAL, popupPos);
            copyFn = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
            glyphTable = gGlyphIndexTable;
            paletteEntry = (gSys.linkMode != 0) ? 0x24 : 0x22;
            copyFn((u8 *)gMapTable + *(u32 *)((u8 *)gMapTable + (*(u16 *)(glyphTable + paletteEntry) << 2)), gUnk_02000440, 0x20);
            gSys.objPalDirty |= 0x4000;
            break;
        case 3:
            if (ring->kind < 0)
                popup_digit_spawn(popupValue, posX, posY, posZ, 1);
            else
                popup_digit_spawn(popupValue, posX, posY, posZ, 0);
            break;
        }
    }
    drawFlags = (struct ObjDrawBits *)((u8 *)obj + 0x78);
    if (pose != 0 && !drawFlags->noPose)
    {
        if (ring->kind < 0)
        {
            if ((gWorld->flagsC.byte & 0x80) && ring->f6 == 0)
            {
                gWorld->flagsC.byte &= 0x7F;
                if (ring->kind == -1)
                    gWorld->slots[HERO_SLOT_B]->body.state = obj_start_pose;
                else
                    gWorld->slots[HERO_SLOT_A]->body.state = obj_start_pose;
            }
            {
                u32 fn = (u32)obj_step_task;
                struct World *world = gWorld;
                struct Task *task = world->taskFree;

                world->taskFree = task->next;
                task->next = world->list4C;
                task->fn = fn;
                task->timer = 0;
                world->list4C = task;
                task->data = (u8 *)obj;
            }
            shift = ring->kind + 1;
            sprite_set_action(obj, 0, pose - shift, 0);
            ((struct RecordStateBits *)&((struct SpriteRecord *)obj->entry)->unk12)->mid2 = 1;
            ((struct Flags76Bits *)&obj->flags76)->mid3 = 1;
        }
        else
        {
            if (!((struct RingFlags111 *)&ring->flags111)->timed)
                effect_spawn_at(pose, posX, posY, posZ, (struct Actor *)obj);
            busy = ((struct SpriteRecord *)obj->entry)->unk12 & 0x20;
            if (busy == 0)
            {
                if (((struct RingFlags111 *)&ring->flags111)->timed)
                {
                    u32 fn;
                    struct World *world;
                    struct Task *task;

                    action = (*(u8 **)((u8 *)ring + 0xE4))[9];
                    fn = (u32)obj_timer_task;
                    world = gWorld;
                    task = world->taskFree;
                    world->taskFree = task->next;
                    task->next = world->list4C;
                    task->fn = fn;
                    task->timer = 0;
                    world->list4C = task;
                    task->data = (u8 *)obj;
                    task->timer = 12;
                }
                else
                {
                    action = (*(u8 **)((u8 *)ring + 0xE4))[8];
                }
                if (action != -1)
                    sprite_set_action(obj, action, 0, 0);
                ((struct RingFlags111 *)&ring->flags111)->timed = 0;
                ((struct Flags76Bits *)&obj->flags76)->mid3 = 1;
            }
        }
    }
    switch (kind)
    {
    case 0:
        break;
    case 1:
        body_set_pose(4, (struct Actor *)obj, -0x20, -0x13);
        break;
    case 2:
        body_set_pose(5, (struct Actor *)obj, -0x20, -0x13);
        break;
    case 3:
        break;
    case 4:
        break;
    }
    drawFlags->noPopup = drawFlags->noPopupNext;
    drawFlags->noPose = drawFlags->noPoseNext;
    *(u32 *)((u8 *)obj + 0xB4) = 0;
}

/* Sets obj's sprite action and slot for a mode (0x100, 0x200, 1 or 2): a ring of kind -1 takes the first
 * set of action ids, any other kind the second. Then queues obj_step_task for obj and, when the world's
 * flag 0x80 is set and ring->f6 is 0, clears that flag and points the matching unk54 at obj_start_pose. */
void sprite_objects_obj_set_mode(struct SpriteObj *obj, s32 mode)
{
    struct SpriteRing *ring = (struct SpriteRing *)obj->ring;
    struct World **worldSlot;
    struct World *world;
    struct Task *task;
    u32 taskFn;

    switch (mode)
    {
    case 0x100:
        if (ring->kind == -1)
        {
            sprite_set_action(obj, 1, 0x2028, 0);
            set_slot_value(0x148, -1);
        }
        else
        {
            sprite_set_action(obj, 1, 0x2057, 0);
            set_slot_value(0x14C, -1);
        }
        break;
    case 0x200:
        if (ring->kind == -1)
        {
            sprite_set_action(obj, 1, 0x2029, 0);
            set_slot_value(0xE7, -1);
        }
        else
        {
            sprite_set_action(obj, 1, 0x2058, 0);
            set_slot_value(0x14B, -1);
        }
        break;
    case 1:
        if (ring->kind == -1)
        {
            sprite_set_action(obj, 0, 0x202A, 0);
            set_slot_value(0x149, -1);
        }
        else
        {
            sprite_set_action(obj, 0, 0x2059, 0);
            set_slot_value(0x104, -1);
        }
        break;
    case 2:
        if (ring->kind == -1)
        {
            sprite_set_action(obj, 0, 0x202C, 0);
            set_slot_value(0x149, -1);
        }
        else
        {
            sprite_set_action(obj, 0, 0x205B, 0);
            set_slot_value(0x104, -1);
        }
        break;
    default:
        return;
    }
    ((struct RecordStateBits *)&((struct SpriteRecord *)obj->entry)->unk12)->mid2 = 0;
    ((struct Flags76Bits *)&obj->flags76)->mid3 = 1;
    obj->b8 = 0;
    taskFn = (u32)obj_step_task;
    worldSlot = &gWorld;
    world = *worldSlot;
    task = world->taskFree;
    world->taskFree = task->next;
    task->next = world->list4C;
    task->fn = taskFn;
    task->timer = 0;
    world->list4C = task;
    task->data = (u8 *)obj;
    if (((*worldSlot)->flagsC.byte & 0x80) && ring->f6 == 0)
    {
        (*worldSlot)->flagsC.byte &= 0x7F;
        if (ring->kind == -1)
            (*worldSlot)->slots[HERO_SLOT_B]->body.state = obj_start_pose;
        else
            (*worldSlot)->slots[HERO_SLOT_A]->body.state = obj_start_pose;
    }
}
/* A task's one-shot start for its object: clears flags76's middle bits; when the object's ring has
 * f6 == 0 it sets bit 0 of the ring's flags111, hands the object to task_release_obj and loads 0x24
 * table entries. Otherwise it plays action 0 (0x2000 for a ring of kind -1, else 0x204D), plays
 * slot 0x47 when bit 0x200 of the ring's flags11E is set, and ends the task. */
void task_begin_obj(struct Task *task)
{
    struct SpriteObj *obj = (struct SpriteObj *)task->data;

    ((struct Flags76Bits *)&obj->flags76)->mid3 = 0;
    if (((struct SpriteRing *)obj->ring)->f6 == 0)
    {
        ((struct RingFlagsBits *)&((struct SpriteRing *)obj->ring)->flags111)->bit0 = 1;
        task_release_obj(task);
        load_table_entries(0x24);
        return;
    }
    if (((struct SpriteRing *)obj->ring)->kind == -1)
        sprite_set_action(obj, 0, 0x2000, 0);
    else
        sprite_set_action(obj, 0, 0x204D, 0);
    if (((struct SpriteRing *)obj->ring)->flags11E & 0x200)
    {
        if (((struct SpriteRing *)obj->ring)->kind == -1)
            set_slot_value(0x47, -1);
        else
            set_slot_value(0x47, -1);
    }
    task->fn = 0;
}

/* A task step for the object in task->data: releases its ring, clears its state handler, plays
 * action 1 (pose 0x2028 for a ring of kind -1, else 0x2057) with song 0x71 (set_slot_value plays a
 * song), clears its record's state bits 1-2, starts it moving 22 px to the left at speed 0x80 and
 * hands the task on to obj_update_pose. */
void task_release_obj(struct Task *task)
{
    struct SpriteObj *obj = (struct SpriteObj *)task->data;
    struct SpriteRecord *record;

    release_object((struct SpriteEntry *)obj->ring);
    obj->callback = 0;
    obj->unk68 = 0;
    if (((struct SpriteRing *)obj->ring)->kind == -1)
    {
        sprite_set_action(obj, 1, 0x2028, 0);
        set_slot_value(0x71, -1);
    }
    else
    {
        sprite_set_action(obj, 1, 0x2057, 0);
        set_slot_value(0x71, -1);
    }
    record = (struct SpriteRecord *)obj->entry;
    ((struct RecordStateBits *)&record->unk12)->mid2 = 0;
    place_targets((struct Actor *)obj, obj->unk38 / 0x100 - 0x16, obj->unk3C / 0x100, obj->unk40 / 0x100, 0x100);
    set_motion_start((struct Actor *)obj, 0x80);
    task->fn = (u32)obj_update_pose;
}

/* Runs one of obj's sprite parts against what it touches. The owner is obj's parent when obj
   is an effect that follows another sprite. The part's index picks a handler from the owner's
   table: a handler result of 0 unlinks obj from the active list, -1 skips the rest, and index 1
   parts are the level-gated ones (one per slot, see levelD.mid2). */
void obj_run_part(struct SpriteObj *obj, struct SpritePart *part)
{
    struct SpriteObj *owner;
    struct SpriteObj *cur;
    struct SpriteObj *prev;
    struct SpriteObj *next;
    PartHandler handler;
    u32 handlerIndex;
    s32 frames;
    s32 handlerResult;
    u32 levelBit;

    if ((u32)obj->callback == (u32)effect_follow)
        owner = obj->child;
    else
        owner = obj;
    handlerIndex = ((struct PartIndexBits *)&part->index)->low;
    handler = (PartHandler)owner->handlers[handlerIndex];
    if (part->flags76 & 0x38)
        return;
    if ((owner->flags77 & 0x20) && (part->flags76 & 0x80))
        return;
    if (owner->flags77 & 0x40)
    {
        if (part->ring->kind == -2)
        {
            if (owner->flags77 & 0x10)
                return;
        }
        else if (part->ring->kind == -1)
        {
            if (owner->flags77 & 8)
                return;
        }
    }
    frames = search_frame_pairs((struct Actor *)obj, (struct Actor *)part);
    if (frames == 0)
        return;
    if (owner != obj)
        owner->unk54 = 0;
    if (handlerIndex != 0 && handler != NULL)
    {
        if (handlerIndex != 1)
        {
            handlerResult = handler(owner, part, frames);
            if (handlerResult == -1)
                return;
            if (handlerResult == 0)
            {
                prev = NULL;
                cur = gWorld->objs;
                if (cur != NULL)
                {
                    do
                    {
                        next = cur->activeNext;
                        if (cur == obj)
                        {
                            if (prev != NULL)
                                prev->activeNext = next;
                            else
                                gWorld->objs = next;
                            obj->handlers[0] = 0;
                            obj->handlers[1] = 0;
                            obj->handlers[2] = 0;
                            obj->handlers[3] = 0;
                            obj->activeNext = NULL;
                            break;
                        }
                        prev = cur;
                        cur = next;
                    } while (cur != NULL);
                }
            }
            if (handlerResult <= 0)
                return;
        }
        else
        {
            if (part == OBJ_SLOT_PART(gWorld->slots[HERO_SLOT_A]))
                levelBit = 1;
            else
                levelBit = 2;
            if (((struct LevelBits *)&gWorld->flags.byte)->mid2 & levelBit)
                return;
            handlerResult = handler(owner, part, frames);
            if (handlerResult == -1)
                return;
            if (handlerResult == 0)
            {
                prev = NULL;
                cur = gWorld->objs;
                if (cur != NULL)
                {
                    do
                    {
                        next = cur->activeNext;
                        if (cur == obj)
                        {
                            if (prev != NULL)
                                prev->activeNext = next;
                            else
                                gWorld->objs = next;
                            obj->handlers[0] = 0;
                            obj->handlers[1] = 0;
                            obj->handlers[2] = 0;
                            obj->handlers[3] = 0;
                            obj->activeNext = NULL;
                            break;
                        }
                        prev = cur;
                        cur = next;
                    } while (cur != NULL);
                }
                ((struct LevelBits *)&gWorld->flags.byte)->mid2 |= levelBit;
            }
            if (handlerResult <= 0)
            {
                if (frames != 3)
                    return;
                if (part->unk94 > -0x30)
                    part->unk94 = -0x30;
                part->unkB2 = -part->unk94 * 10;
                sprite_set_action((struct SpriteObj *)part, 7, -1, 0);
                return;
            }
        }
    }
    if (owner->handlers[0] != 0)
        ((PartHandler)owner->handlers[0])(owner, (u8 *)part->ring + 8, frames);
}

/*
 * Runs part's contact handler on obj: part->index (low 3 bits) picks the handler slot of obj, or
 * of its parent when obj is an effect following it (effect_follow). Only when that slot is set and
 * the two touch (search_frame_pairs) is the handler called; if the handler returns 0, obj is taken
 * off the active list with its handlers cleared. Returns 1 when the handler ran and returned 0, else 0.
 */
s32 obj_try_run_part(struct SpriteObj *obj, struct SpritePart *part)
{
    struct SpriteObj *owner;
    struct SpriteObj *cur;
    struct SpriteObj *prev;
    struct SpriteObj *next;
    ObjHandler handler;
    u32 *handlers;
    u32 index;
    u32 offset;

    index = part->index;
    if ((index & 7) == 0)
        goto none;
    if ((u32)obj->callback == (u32)effect_follow)
        owner = obj->child;
    else
        owner = obj;
    offset = (u32)(index << 29) >> 27; /* (index & 7) * sizeof(ObjHandler) */
    handlers = owner->handlers;
    handler = *(ObjHandler *)((u8 *)handlers + offset);
    if (handler == NULL)
        goto none;
    if ((index = search_frame_pairs((struct Actor *)obj, (struct Actor *)part)) == 0)
        goto none;
    if (owner != obj)
        owner->unk54 = 0;
    if (handler(owner, part) != 0)
        goto none;

    /* unlink obj from the active list */
    prev = NULL;
    cur = gWorld->objs;
    if (cur != NULL)
    {
        do
        {
            next = cur->activeNext;
            if (cur == obj)
            {
                if (prev != NULL)
                    prev->activeNext = next;
                else
                    gWorld->objs = next;
                obj->handlers[0] = 0;
                obj->handlers[1] = 0;
                obj->handlers[2] = 0;
                obj->handlers[3] = 0;
                obj->activeNext = NULL;
                break;
            }
            prev = cur;
            cur = next;
        } while (cur != NULL);
    }
    return 1;
none:
    return 0;
}

/* Clears World.levelD's middle bits, then runs every object on the active list against slot A's
 * and slot B's part while that slot is in play (mode 1): through the slot's linked object when it
 * is in play too and obj_try_run_part takes it, else on the slot's own part. */
void update_active_objs(void)
{
    struct SpriteObj *obj;
    struct SpriteObj *next;
    struct ObjSlot *slot;
    struct SpriteObj *link;

    ((struct LevelBits *)&gWorld->flags.byte)->mid2 = 0;
    obj = gWorld->objs;
    while (obj != NULL)
    {
        next = obj->activeNext; /* obj_try_run_part may unlink obj */
        slot = (struct ObjSlot *)gWorld->fig[0];
        if (slot != NULL && ((struct ModeBits *)&slot->flags7E)->mode == 1)
        {
            link = slot->link;
            if (link == NULL || ((struct ModeBits *)&link->flags76)->mode != 1)
                obj_run_part(obj, OBJ_SLOT_PART(slot));
            else if (obj_try_run_part(obj, (struct SpritePart *)link) == 0)
                obj_run_part(obj, OBJ_SLOT_PART(slot));
        }
        slot = (struct ObjSlot *)gWorld->fig[1];
        if (slot != NULL && ((struct ModeBits *)&slot->flags7E)->mode == 1)
        {
            link = slot->link;
            if (link == NULL || ((struct ModeBits *)&link->flags76)->mode != 1)
                obj_run_part(obj, OBJ_SLOT_PART(slot));
            else if (obj_try_run_part(obj, (struct SpritePart *)link) == 0)
                obj_run_part(obj, OBJ_SLOT_PART(slot));
        }
        obj = next;
    }
}

/*
 * Puts a box-shaped object on screen: projects the box's corner (x, y, z) through the camera,
 * picks the OAM size from the box width (up to 8, 16, 32 or 64 pixels), writes two OAM entries
 * with the affine parameters for that slot's bank, and returns the next free OAM slot.
 */
s32 unknown_mario_bros_code_0807e996(struct SpriteObj *obj, s32 slot)
{
    u16 *oam;
    s32 x, y, z;
    s32 w, depthY, h;

    oam = gSys.oamCur;
    y = obj->boxMaxY;
    z = obj->boxMaxZ;
    w = obj->boxMaxX - obj->boxMinX;
    depthY = y - obj->boxMinY;
    h = z - obj->boxMinZ;
    if (((struct SpriteRecord *)obj->entry)->flags11 & 0x40)
        x = -obj->boxMaxX;
    else
        x = obj->boxMinX;
    x += obj->unk38 / 256;
    y += obj->unk3C / 256;
    z += obj->unk40 / 256;
    offset_three_words(gWorld->focus24C, &x, &y, &z, 0);
    if (w <= 8 && h <= 32)
    {
        u32 affine;
        u32 off;

        affine = gSys.oamBank;
        affine <<= 10;
        off = (slot << 5) + (u32)(((u8 *)&gSys) + SYS_OAM_BUFFER);
        affine += off;
        ((struct OamAffineParams *)affine)->pa = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x800, w);
        ((struct OamAffineParams *)affine)->pb = 0;
        ((struct OamAffineParams *)affine)->pc = 0;
        ((struct OamAffineParams *)affine)->pd = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x2000, h);
        x = (x - (8 - w) / 2) & 0x1FF;
        y = (y - (0x20 - h) / 2) & 0xFF;
        oam[0] = y | 0x8500;
        oam[1] = (slot << 9) | x | 0x4000;
        oam[2] = 0xBBB0;
        y = (y - depthY) & 0xFF;
        oam[4] = y | 0x8500;
        oam[5] = (slot << 9) | x | 0x4000;
        slot--;
        oam[6] = 0xCBB0;
    }
    else if (w <= 16)
    {
        u32 affine;
        u32 off;

        affine = gSys.oamBank;
        affine <<= 10;
        off = (slot << 5) + (u32)(((u8 *)&gSys) + SYS_OAM_BUFFER);
        affine += off;
        ((struct OamAffineParams *)affine)->pa = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x800, w);
        ((struct OamAffineParams *)affine)->pb = 0;
        ((struct OamAffineParams *)affine)->pc = 0;
        ((struct OamAffineParams *)affine)->pd = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x2000, h);
        x = (x - (0x10 - w) / 2) & 0x1FF;
        y = (y - (0x40 - h) / 2) & 0xFF;
        oam[0] = y | 0x8700;
        oam[1] = (slot << 9) | x | 0x4000;
        oam[2] = 0xBBB0;
        y = (y - depthY) & 0xFF;
        oam[4] = y | 0x8700;
        oam[5] = (slot << 9) | x | 0x4000;
        slot--;
        oam[6] = 0xCBB0;
    }
    else if (w <= 32)
    {
        u32 affine;
        u32 off;

        affine = gSys.oamBank;
        affine <<= 10;
        off = (slot << 5) + (u32)(((u8 *)&gSys) + SYS_OAM_BUFFER);
        affine += off;
        ((struct OamAffineParams *)affine)->pa = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x1000, w);
        ((struct OamAffineParams *)affine)->pb = 0;
        ((struct OamAffineParams *)affine)->pc = 0;
        ((struct OamAffineParams *)affine)->pd = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x2000, h);
        x = (x - (0x20 - w) / 2) & 0x1FF;
        y = (y - (0x40 - h) / 2) & 0xFF;
        oam[0] = y | 0x8700;
        oam[1] = (slot << 9) | x | 0x8000;
        oam[2] = 0xBBB0;
        y = (y - depthY) & 0xFF;
        oam[4] = y | 0x8700;
        oam[5] = (slot << 9) | x | 0x8000;
        slot--;
        oam[6] = 0xCBB0;
    }
    else if (w <= 64)
    {
        u32 affine;
        u32 off;

        affine = gSys.oamBank;
        affine <<= 10;
        off = (slot << 5) + (u32)(((u8 *)&gSys) + SYS_OAM_BUFFER);
        affine += off;
        ((struct OamAffineParams *)affine)->pa = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x2000, w);
        ((struct OamAffineParams *)affine)->pb = 0;
        ((struct OamAffineParams *)affine)->pc = 0;
        ((struct OamAffineParams *)affine)->pd = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x2000, h);
        x = (x - (0x40 - w) / 2) & 0x1FF;
        y = (y - (0x40 - h) / 2) & 0xFF;
        oam[0] = y | 0x700;
        oam[1] = (slot << 9) | x | 0x8000;
        oam[2] = 0xBBB0;
        y = (y - depthY) & 0xFF;
        oam[4] = y | 0x700;
        oam[5] = (slot << 9) | x | 0x8000;
        slot--;
        oam[6] = 0xCBB0;
    }
    else
    {
        oam -= 8;
    }
    gSys.oamCur = oam + 8;
    return slot;
}

struct SpriteNode;

struct OamRow
{
    u16 hw0;
    u16 hw2;
    u16 hw4;
    u16 hw6;
    u8 filler8[8];
    struct OamRow *next;
};

/* The hero a body sprite belongs to, as an index into gWorld->partsA/partsB: the s16 hero index at
   ring + 0xEC (-1 Mario, -2 Luigi) + 2, so Luigi's parts are at 0 and Mario's at 1. */
#define HERO_PART_SLOT(obj) (*(s16 *)((u8 *)(obj)->ring + 0xEC) + 2)

extern u8 *gWorkBuf;
extern u8 *gParty;
void *memcpy(void *dst, const void *src, unsigned long n);

struct MenuTable;
void sub_08115F54(struct MenuTable *obj, u8 mode, u16 colour, u32 frames, u32 bgRows, u32 objRows, s32 extraSrc, s32 extraDst);
void sub_08117380(struct MenuTable *obj);
void sub_0811733C(struct MenuTable *obj, u32 fade);
u32 atan2_angle(s32 x, s32 y);

struct Lo77
{
    u8 lo3 : 3;
    u8 hi5 : 5;
};

struct Lo5
{
    u8 lo5 : 5;
    u8 hi3 : 3;
};

struct Bits13
{
    u8 lo2 : 2;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 hi4 : 4;
};

struct Bits76
{
    u8 lo3 : 3;
    u8 mid3 : 3;
    u8 hi2 : 2;
};

struct NodeDesc
{
    u32 unk0;
    struct SpriteNode *node;
    u32 value;
    u32 unkC;
};

struct DispObj
{
    u8 filler0[0x1C];
    u8 *rows;
    u8 filler20[0x30 - 0x20];
    u16 unk30;
    u8 filler32[0x34 - 0x32];
    u16 unk34;
    u16 unk36;
    u8 filler38[0x4A - 0x38];
    u16 unk4A;
};

extern u8 gUnk_02000080[];
u32 sub_obj_running(struct MenuTable *menu);
struct PaletteFadeObj;
void obj_draw_tile_rows(struct PaletteFadeObj *obj, u8 *src, u8 *dst, u16 level, u16 rows, u16 colour, u8 fill);

/* Draws the world display's palette fade into the BG palette shadow for this frame. A fade that is running
   is reversed (resuming it with its remaining frames kept), an idle one is started, and the rows it covers
   are then drawn and marked for the next palette upload. Nothing happens unless the display is enabled. */
void sprite_objects_draw_obj_tiles(u32 tileCol, u32 tileRow)
{
    if (gWorld->flagsC.byte & 4)
    {
        if ((u8)sub_obj_running((void *)gWorld->menu248) == 1)
        {
            u16 savedFrames = ((struct DispObj *)((void *)gWorld->menu248))->unk34;

            sub_0811733C((void *)gWorld->menu248, 1);
            ((struct DispObj *)((void *)gWorld->menu248))->unk34 = savedFrames;
        }
        else
        {
            u8 zero = sub_obj_running((void *)gWorld->menu248);

            if (zero != 0)
                return;
            sub_08115F54((void *)gWorld->menu248, 4, 0,
                         (u16)MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)((tileRow << 8) + ((s32)tileCol / 2), tileCol),
                         0xFF, zero, zero, zero);
        }
        ((struct DispObj *)((void *)gWorld->menu248))->unk4A = tileRow;
        obj_draw_tile_rows((void *)gWorld->menu248, ((struct DispObj *)((void *)gWorld->menu248))->rows, gUnk_02000080,
                           (u16)MATH_ROUTINE(u32 (*)(u32, u32), iwram_div)(((struct DispObj *)((void *)gWorld->menu248))->unk4A << 5,
                                                                         ((struct DispObj *)((void *)gWorld->menu248))->unk34),
                           ((struct DispObj *)((void *)gWorld->menu248))->unk36, ((struct DispObj *)((void *)gWorld->menu248))->unk30, 0);
        gSys.bgPalDirty |= ((struct DispObj *)((void *)gWorld->menu248))->unk36;
        sub_08117380((void *)gWorld->menu248);
        gWorld->flagsC.bits.bit1 = 1;
    }
}

static inline u32 part_key(struct SpriteObj *part)
{
    return ((struct Sprite *)part)->key16 | ((((u32)part->unk1E << 28) >> 16) + 0x1000);
}

static inline void part_copy_flags(struct SpriteObj *body, struct SpriteObj *part)
{
    ((struct Bits1F *)&part->flags1F)->b01 = ((struct Attr1F *)&((struct SpriteRecord *)body->entry)->flags1F)->f0;
    ((struct Bits1F *)&part->flags1F)->b23 = ((struct Attr1F *)&((struct SpriteRecord *)body->entry)->flags1F)->f2;
    ((struct Bits1F *)&part->flags1F)->bits45 = ((struct Attr1F *)&((struct SpriteRecord *)body->entry)->flags1F)->f4;
    ((struct Bits1F *)&part->flags1F)->top = ((struct Attr1F *)&((struct SpriteRecord *)body->entry)->flags1F)->f6;
    part->unkE = ((struct SpriteRecord *)body->entry)->unkE + 0xFF;
}

/* Sets one of the hero's body-part sprites from a part kind, placed at the body's record plus (dx, dy).
   Kinds 1 and 2 pick the side sprite (gWorld->partsA, variant 0 or 1); kind -1 points the pose sprite
   (gWorld->partsB) in the 8-way direction of (dx, dy); other kinds pick a pose frame from a table, offset
   by step. A kind with 0xFF000000 set is chosen from the mode bits in gWorld->flags0A instead. */
void set_body_part(struct SpriteObj *body, s32 kind, s32 dx, s32 dy, s32 step)
{
    struct SpriteObj *pose_part;
    struct SpriteObj *side_part;
    s32 side;
    s32 pose_index;
    s32 aim_dir;
    s32 mode;

    side_part = gWorld->partsA[HERO_PART_SLOT(body)];
    if ((kind & 0xFF000000) == 0xFF000000)
    {
        s32 flags = gWorld->mode.byte & 0xC0;

        if (flags == 0x80)
            kind &= 0x00FFFFFF;
        else
        {
            kind = -2;
            if (flags == 0x40)
                kind++;
        }
    }
    side = -1;
    if (kind != -1)
    {
        if (kind == 1)
            side = 0;
        else if (kind == 2)
            side = 1;
        if (side != -1)
        {
            if (side_part == NULL)
            {
                side_part = (struct SpriteObj *)spawn_obj_by_id(0x20B1, side, 0, 1);
                sprite_entry_update((struct SpriteEnt *)side_part);
                part_copy_flags(body, side_part);
            }
            else if (side_part->unk21 != side)
            {
                obj_load_record((struct RecObj *)side_part, side, -1, (void (*)(void *, s32))0, 0);
                sprite_entry_update((struct SpriteEnt *)side_part);
            }
        }
    }
    if (kind != -2)
    {
        side_part->x = ((struct SpriteRecord *)body->entry)->x;
        side_part->attr1 = ((struct SpriteRecord *)body->entry)->y;
        gWorld->partsA[HERO_PART_SLOT(body)] = side_part;
    }
    if ((gWorld->flagsC.byte & 0x10) == 0)
        return;
    pose_part = gWorld->partsB[HERO_PART_SLOT(body)];
    if ((kind & 0xFF000000) == 0xFF000000)
    {
        mode = gWorld->mode.byte & 0xC0;
        if (mode == 0x80)
            kind &= 0x00FFFFFF;
        else
        {
            if (mode != 0x40)
                return;
            kind = -1;
        }
    }
    if (kind == -1)
    {
        s32 angle = atan2_angle(dx, dy);

        aim_dir = ((angle / 16 + 5) / 2) & 7;
        if (pose_part == NULL)
        {
            pose_part = (struct SpriteObj *)spawn_obj_by_id(0x20B2, aim_dir, 0, 1);
            sprite_entry_update((struct SpriteEnt *)pose_part);
            pose_part->unkE = 0;
        }
        else if (part_key(pose_part) != 0x20B2)
        {
            obj_bind_slots((struct PoolRecord *)pose_part);
            ((struct Bits13 *)&pose_part->flags13)->bit2 = 0;
            ((struct Bits13 *)&pose_part->flags13)->bit3 = 0;
            setup_obj_10bc((struct ObjNode *)pose_part, 0, 0x20B2, 1, kind, kind, kind, kind);
            ((struct Bits13 *)&pose_part->flags13)->bit2 = 1;
            ((struct Bits13 *)&pose_part->flags13)->bit3 = 1;
            obj_load_record((struct RecObj *)pose_part, 0, kind, (void (*)(void *, s32))0, 0);
            list_remove_active((struct PartObj *)pose_part);
            obj_load_record((struct RecObj *)pose_part, aim_dir, kind, (void (*)(void *, s32))0, 0);
            sprite_entry_update((struct SpriteEnt *)pose_part);
        }
        else if (pose_part->unk21 != aim_dir)
        {
            obj_load_record((struct RecObj *)pose_part, aim_dir, kind, (void (*)(void *, s32))0, 0);
            sprite_entry_update((struct SpriteEnt *)pose_part);
        }
    }
    else
    {
        pose_index = 0;
        switch (kind)
        {
        case 1:
            pose_index = 2;
            break;
        case 2:
            pose_index = 3;
            break;
        case 3:
            pose_index = 0x1A - (step << 1);
            break;
        case 0:
            pose_index = 0xA;
            break;
        case 0x40:
            pose_index = 0xB;
            break;
        case 0x10:
            pose_index = 0xC;
            break;
        case 0x80:
            pose_index = 0xD;
            break;
        case 0x20:
            pose_index = 0xE;
            break;
        case 0x50:
            pose_index = 0xF;
            break;
        case 0xC0:
            pose_index = 0x10;
            break;
        case 0x60:
            pose_index = 0x11;
            break;
        case 0x90:
            pose_index = 0x12;
            break;
        case 0x30:
            pose_index = 0x13;
            break;
        case 0xA0:
            pose_index = 0x14;
            break;
        case 0xD0:
            pose_index = 0x15;
            break;
        case 0x70:
            pose_index = 0x16;
            break;
        case 0xE0:
            pose_index = 0x17;
            break;
        case 0xB0:
            pose_index = 0x18;
            break;
        case 0xF0:
            pose_index = 0x19;
            break;
        }
        pose_index += step << 1;
        if (pose_part == NULL)
        {
            pose_part = (struct SpriteObj *)spawn_obj_by_id(0x2083, pose_index, 0, 1);
            sprite_entry_update((struct SpriteEnt *)pose_part);
            pose_part->unkE = 0;
        }
        else if (pose_part->unk21 != pose_index)
        {
            obj_load_record((struct RecObj *)pose_part, pose_index, -1, (void (*)(void *, s32))0, 0);
            sprite_entry_update((struct SpriteEnt *)pose_part);
        }
    }
    pose_part->x = ((struct SpriteRecord *)body->entry)->x + dx;
    pose_part->attr1 = ((struct SpriteRecord *)body->entry)->y + dy;
    gWorld->partsB[HERO_PART_SLOT(body)] = pose_part;
}

/* Frees the part sprites set_body_part attached to obj's hero (gWorld->partsA and partsB at
   HERO_PART_SLOT), each with obj_bind_slots, flags13 bits 2-3 cleared, list_push_active and
   release_obj_131c, and clears their entries. */
void obj_free_parts(struct SpriteObj *obj)
{
    struct SpriteObj *part;

    part = gWorld->partsA[HERO_PART_SLOT(obj)];
    if (part != NULL)
    {
        obj_bind_slots((struct PoolRecord *)part);
        ((struct Bits13 *)&part->flags13)->bit2 = 0;
        ((struct Bits13 *)&part->flags13)->bit3 = 0;
        list_push_active((struct PartObj *)part);
        release_obj_131c((struct ObjNode *)part);
        gWorld->partsA[HERO_PART_SLOT(obj)] = NULL;
    }
    part = gWorld->partsB[HERO_PART_SLOT(obj)];
    if (part != NULL)
    {
        obj_bind_slots((struct PoolRecord *)part);
        ((struct Bits13 *)&part->flags13)->bit2 = 0;
        ((struct Bits13 *)&part->flags13)->bit3 = 0;
        list_push_active((struct PartObj *)part);
        release_obj_131c((struct ObjNode *)part);
        gWorld->partsB[HERO_PART_SLOT(obj)] = NULL;
    }
}

/* Per-hero flag groups in the party record: three 6-bit "open" sets and three
   "done" sets, packed without gaps (the fourth set crosses a word boundary). */
struct PartyHero
{
    u8 filler0[8];
    u32 lo : 12;
    u32 open0 : 6;
    u32 open1 : 6;
    u32 open2 : 6;
    u32 done0 : 6;
    u32 done1 : 6;
    u32 done2 : 6;
    u32 hi : 16;
    u8 filler10[0x3C - 0x10];
} __attribute__((packed, aligned(4)));

extern const u8 gPartUnitByArt[];
extern const u16 gSlotIdByArt[];
extern const u8 gPoseXLimitByArt[];
extern const u16 gPoseKeyRows[];

/* Places the hero body's sprite part for pose `art` at the body's screen position, clamped to the
   camera's edges. The part is rebound to its pose key row when the key for the current pose has
   changed; for art 2 the party's pose slot is also flagged done and cleared from open. */
void body_set_pose(u32 art, struct Actor *body, s32 x, s32 y)
{
    u8 unitByArt[8];
    u16 slotByArt[8];
    u8 limitByArt[8];
    u16 poseKeys[5][8];
    struct SpriteObj *part;
    s32 z;
    s32 xLimit;
    struct Sys *sys = &gSys;

    part = gWorld->sprites[((u8 *)body->part)[0xF4]];
    if (art == 6 && (part->unk12 & 0x20) == 0)
        return;
    memcpy(unitByArt, gPartUnitByArt, 8);
    memcpy(slotByArt, gSlotIdByArt, 0x10);
    memcpy(limitByArt, gPoseXLimitByArt, 8);
    memcpy(poseKeys, gPoseKeyRows, 0x50);
    z = body->posZ / 0x100 - y + 0x40;
    x += body->posX / 0x100;
    y = body->posY / 0x100 + 0x40;
    xLimit = limitByArt[art];
    offset_three_words(gWorld->focus24C, &x, &y, &z, 0);
    if (x < xLimit)
        x = xLimit;
    else if (0xF0 - xLimit < x)
        x = 0xF0 - xLimit;
    if (y < 0x1C)
        y = 0x1C;
    if (part_key(part) != poseKeys[MATH_ROUTINE(u32 (*)(u32, u32), iwram_math_08199424)(sys->lang, 5)][art])
    {
        u16 key = poseKeys[sys->lang][art];

        obj_bind_slots((struct PoolRecord *)part);
        ((struct Bits13 *)&part->flags13)->bit2 = 0;
        ((struct Bits13 *)&part->flags13)->bit3 = 0;
        setup_obj_10bc((struct ObjNode *)part, 0, key, 1, -1, -1, -1, -1);
        ((struct Bits13 *)&part->flags13)->bit2 = 1;
        ((struct Bits13 *)&part->flags13)->bit3 = 1;
        obj_load_record((struct RecObj *)part, 0, -1, (void (*)(void *, s32))0, 0);
        list_remove_active((struct PartObj *)part);
    }
    obj_load_record((struct RecObj *)part, unitByArt[art], -1, (void (*)(void *, s32))0, 0);
    sprite_entry_update((struct SpriteEnt *)part);
    part->x = x;
    part->attr1 = y;
    part->unkE = z;
    ((struct Bits12 *)&part->unk12)->b12 = 1;
    set_slot_value(slotByArt[art], -1);
    if (art == 2)
    {
        gWorld->flags0B.bits.bit0 = 1;
        if ((gWorld->mode.byte & 0xC0) == 0xC0)
        {
            switch (gWorld->unk0E)
            {
            case 0:
                ((struct PartyHero *)gParty)->done0 |= 1;
                ((struct PartyHero *)gParty)->open0 &= ~1;
                break;
            case 1:
                ((struct PartyHero *)gParty)->done0 |= 2;
                ((struct PartyHero *)gParty)->open0 &= ~2;
                break;
            case 2:
                ((struct PartyHero *)gParty)->done1 |= 1;
                ((struct PartyHero *)gParty)->open1 &= ~1;
                break;
            case 3:
                ((struct PartyHero *)gParty)->done2 |= 1;
                ((struct PartyHero *)gParty)->open2 &= ~1;
                break;
            case 4:
                ((struct PartyHero *)gParty)[1].done0 |= 1;
                ((struct PartyHero *)gParty)[1].open0 &= ~1;
                break;
            case 5:
                ((struct PartyHero *)gParty)[1].done1 |= 1;
                ((struct PartyHero *)gParty)[1].open1 &= ~1;
                break;
            case 6:
                ((struct PartyHero *)gParty)[1].done1 |= 2;
                ((struct PartyHero *)gParty)[1].open1 &= ~2;
                break;
            case 7:
                ((struct PartyHero *)gParty)[1].done2 |= 1;
                ((struct PartyHero *)gParty)[1].open2 &= ~1;
                break;
            }
        }
    }
}

extern const u8 gHeroCounterTable[];
extern const u8 gHeroThresholdTable[];
extern const u8 gHeroIndexTable[];
extern u8 *gUnk_03000FC0;

/* The bits of `mask` that are set in a byte-sized flag set. */
static inline u8 flags_test(u8 flags, u8 mask)
{
    return flags & mask;
}

/* Bumps the hero counter for the current mode and returns the hero index of that mode once its
   counter has reached the threshold (flag 0x22F set, index nonzero, open and done bits clear),
   marking it open; 0 otherwise. */
u32 hero_select_index(void)
{
    s32 count;
    u8 counterIds[8];
    u8 thresholds[8];
    u8 indices[8];

    if (!(gWorld->flags0B.byte & 1))
        return 0;
    memcpy(counterIds, gHeroCounterTable, 8);
    memcpy(thresholds, gHeroThresholdTable, 8);
    memcpy(indices, gHeroIndexTable, 8);
    count = 0;
    if (*(s16 *)((u8 *)((void *)gWorld->active) + 0xEC) == -1)
    {
        switch (gWorld->pick34A[1][0])
        {
        case 0:
            count = (u16)inc_counter(counterIds[0] + 0x1CD8);
            break;
        case 1:
            count = (u16)inc_counter(counterIds[1] + 0x1CD8);
            break;
        case 3:
            count = (u16)inc_counter(counterIds[2] + 0x1CD8);
            break;
        case 6:
            count = (u16)inc_counter(counterIds[3] + 0x1CD8);
            break;
        }
    }
    else
    {
        switch (gWorld->pick34A[1][1])
        {
        case 0:
            count = (u16)inc_counter(counterIds[4] + 0x1CD8);
            break;
        case 3:
            count = (u16)inc_counter(counterIds[5] + 0x1CD8);
            break;
        case 4:
            count = (u16)inc_counter(counterIds[6] + 0x1CD8);
            break;
        case 6:
            count = (u16)inc_counter(counterIds[7] + 0x1CD8);
            break;
        }
    }
    if (!test_flag(gUnk_03000FC0 + 0x38C, 0, 0x22F))
        return 0;
    if (*(s16 *)((u8 *)((void *)gWorld->active) + 0xEC) == -1)
    {
        switch (gWorld->pick34A[1][0])
        {
        case 0:
            if (indices[0] != 0 && !(((struct PartyHero *)gParty)->open0 & 1)
                && !(((struct PartyHero *)gParty)->done0 & 1) && thresholds[0] <= count)
            {
                ((struct PartyHero *)gParty)->open0 |= 1;
                return indices[0];
            }
            break;
        case 1:
            if (indices[1] != 0 && !(((struct PartyHero *)gParty)->open0 & 2)
                && !(((struct PartyHero *)gParty)->done0 & 2) && thresholds[1] <= count)
            {
                ((struct PartyHero *)gParty)->open0 |= 2;
                return indices[1];
            }
            break;
        case 3:
            if (indices[2] != 0 && !(((struct PartyHero *)gParty)->open1 & 1)
                && !flags_test(((struct PartyHero *)gParty)->done1, 1) && thresholds[2] <= count)
            {
                ((struct PartyHero *)gParty)->open1 |= 1;
                return indices[2];
            }
            break;
        case 6:
            if (indices[3] != 0 && !(((struct PartyHero *)gParty)->open2 & 1)
                && !flags_test(((struct PartyHero *)gParty)->done2, 1) && thresholds[3] <= count)
            {
                ((struct PartyHero *)gParty)->open2 |= 1;
                return indices[3];
            }
            break;
        }
    }
    else
    {
        switch (gWorld->pick34A[1][1])
        {
        case 0:
            if (indices[4] != 0 && !(((struct PartyHero *)gParty)[1].open0 & 1)
                && !(((struct PartyHero *)gParty)[1].done0 & 1) && thresholds[4] <= count)
            {
                ((struct PartyHero *)gParty)[1].open0 |= 1;
                return indices[4];
            }
            break;
        case 3:
            if (indices[5] != 0 && !(((struct PartyHero *)gParty)[1].open1 & 1)
                && !flags_test(((struct PartyHero *)gParty)[1].done1, 1) && thresholds[5] <= count)
            {
                ((struct PartyHero *)gParty)[1].open1 |= 1;
                return indices[5];
            }
            break;
        case 4:
            if (indices[6] != 0 && !(((struct PartyHero *)gParty)[1].open1 & 2)
                && !flags_test(((struct PartyHero *)gParty)[1].done1, 2) && thresholds[6] <= count)
            {
                ((struct PartyHero *)gParty)[1].open1 |= 2;
                return indices[6];
            }
            break;
        case 6:
            if (indices[7] != 0 && !(((struct PartyHero *)gParty)[1].open2 & 1)
                && !flags_test(((struct PartyHero *)gParty)[1].done2, 1) && thresholds[7] <= count)
            {
                ((struct PartyHero *)gParty)[1].open2 |= 1;
                return indices[7];
            }
            break;
        }
    }
    return 0;
}

/* A body as apply_partner_effect sees the one taking the hit. */
struct HitBody
{
    u8 filler0[0x10];
    s32 posX;
    u8 filler14[0x18 - 0x14];
    s32 posZ;
    u8 filler1C[0xB8 - 0x1C];
    u16 hitEffect;   /* effect shown for the hit; apply_partner_effect sets it from the attacker */
    u8 fillerBA[0xC3 - 0xBA];
    s8 hitOffsetX;   /* where on the body hits land, in pixels from posX/posZ */
    u8 fillerC4;
    s8 hitOffsetZ;
};

/* What a body's data pointer (+0x28) points at for something that can be defeated. */
struct HitOwner
{
    u8 filler0[0x08];
    struct HitBody body;  /* its main body */
    u8 fillerD0[0xF6 - 0xD0];
    s16 hp;               /* apply_partner_effect subtracts the damage, clamped to 0 */
    s16 maxHp;
    u8 fillerFA[0x111 - 0xFA];
    u8 status;            /* bit 1: already being stopped (obj_stop) */
};

#define HIT_EFFECT_DEFAULT 0x193


/* Hits `victim` (or, when it has no sprite record, its owner's main body) for `damage` from
   `attacker` via apply_partner_effect, at the body's hit point. Once the owner's HP is down to 0
   and it isn't being stopped already, obj_stop()s it and returns -1; otherwise returns 0. */
s32 sprite_objects_obj_show_at(void *attacker, struct SpriteObj *victim, u32 damage)
{
    struct HitOwner *owner;
    struct HitBody *body;

    body = (struct HitBody *)victim;
    owner = (struct HitOwner *)victim->ring;
    if (owner == NULL)
        return 0;
    if (victim->entry == NULL)
        body = &owner->body;
    apply_partner_effect(attacker, (struct PartnerObj *)body, damage, 0, body->posX / 0x100 + body->hitOffsetX,
                         body->posZ / 0x100 + body->hitOffsetZ, 0);
    body->hitEffect = HIT_EFFECT_DEFAULT;
    if (owner->status & 2)
        return 0;
    if (owner->hp != 0)
        return 0;
    obj_stop((struct Actor *)(&owner->body));
    return -1;
}

/* Sends the display's queued update to the hardware (sub_0811733C with value 1) when a flush is requested
   (flags0C bit 1, set by sprite_objects_draw_obj_tiles), then clears the request. */
void display_flush(void)
{
    if (gWorld->flagsC.byte & 2)
    {
        sub_0811733C((void *)gWorld->menu248, 1);
        gWorld->flagsC.bits.bit1 = 0;
    }
}

/* Takes `obj` off the active object list (gWorld->objs, linked by activeNext) and clears its
   four slots58 handlers and its link. Does nothing if the object is not on the list. */
void obj_list_remove(struct SpriteObj *obj)
{
    struct SpriteObj *prev = NULL;
    struct SpriteObj *cur = gWorld->objs;

    while (cur != NULL)
    {
        struct SpriteObj *next = cur->activeNext;
        if (cur == obj)
        {
            if (prev != NULL)
                prev->activeNext = next;
            else
                gWorld->objs = next;
            obj->handlers[0] = 0;
            obj->handlers[1] = 0;
            obj->handlers[2] = 0;
            obj->handlers[3] = 0;
            obj->activeNext = NULL;
            return;
        }
        prev = cur;
        cur = next;
    }
}

/* Adds obj to the front of the world's object list (gWorld->objs) unless it is already on it. Its state handler
 * becomes partner_link_update, with arg in the three slots after it, and the low 3 bits of flags77 are cleared. */
void obj_list_push_arg(struct SpriteObj *obj, u32 arg)
{
    if (obj->activeNext == NULL)
    {
        obj->activeNext = gWorld->objs;
        gWorld->objs = obj;
        obj->handlers[0] = (u32)partner_link_update;
        obj->handlers[1] = arg;
        obj->handlers[2] = arg;
        obj->handlers[3] = arg;
        ((struct Lo77 *)&obj->flags77)->lo3 = 0;
    }
}

/* If obj isn't on the active object list yet (activeNext == NULL), puts it at the front of gWorld->objs,
 * sets its three default handlers (slots58) and clears the low 3 bits of flags77. */
void obj_list_push_default(struct SpriteObj *obj)
{
    if (obj->activeNext == NULL)
    {
        obj->activeNext = gWorld->objs;
        gWorld->objs = obj;
        obj->handlers[0] = (u32)partner_link_update;
        obj->handlers[1] = (u32)lookup_part;
        obj->handlers[2] = (u32)lookup_link_slot;
        ((struct Lo77 *)&obj->flags77)->lo3 = 0;
    }
}

/* Starts a hero body sprite's pose: action 0xB with the Mario pose (0x2039) when the hero index at ring+0xEC is
 * -1, otherwise the Luigi pose (0x2068). Marks its record as posed, places it 24 px left and 6 px down from its
 * position, sets its step, and hands over to obj_start_anim. */
void obj_start_pose(struct Actor *obj)
{
    sprite_set_action((struct SpriteObj *)obj, 0xB, obj->part->slot == -1 ? 0x2039 : 0x2068, 0);
    obj->sprite->flags.bits.mode = 1;
    place_targets(obj, obj->baseX / 0x100 - 0x18, obj->baseY / 0x100 + 6, 0, 0x100);
    set_step_and_offsets(obj, 0x400, 0x10);
    obj->state = obj_start_anim;
}

/* Once the sprite's motion has finished, starts its pose animation (0x2039 when the
 * hero index at ring+0xEC is -1, otherwise 0x2068), marks its record as posed, spawns
 * effect 0x33 at its position and makes the task wait for the animation to finish. */
void obj_update_pose(struct Task *task)
{
    struct Actor *obj = (struct Actor *)task->data;

    if (step_motion(obj) == 0)
    {
        if (obj->part->slot == -1)
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2039, 0);
        else
            sprite_set_action((struct SpriteObj *)obj, 0, 0x2068, 0);
        obj->sprite->flags.bits.mode = 1;
        effect_spawn_at(0x33, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        task->fn = (u32)(void *)task_finish_anim;
    }
}

/* Falls the object one step (obj_step_z). Once its record's flag 8 is set: on landing (not in the
 * air any more) the task goes on to task_begin_obj; while still in the air it keeps stepping in task_step_z. */
void obj_step_task(struct Task *task)
{
    struct Actor *obj = (struct Actor *)task->data;
    u8 inAir = obj_step_z(obj);

    if (obj->sprite->flags.byte & 8)
    {
        if (inAir == 0)
            task_begin_obj(task);
        else
            task->fn = (u32)(void *)task_step_z;
    }
}

/* Counts the task's timer down; when it reaches zero, clears the object's mid3 bits. Once
   the timer has run out and the object is between its posZ floor and 0xC00, it is set back
   to action 0 and the task is finished (fn = NULL). */
void obj_timer_task(struct Task *task)
{
    struct Actor *obj = (struct Actor *)task->data;
    u16 timer = task->timer;

    if ((s16)task->timer > 0)
    {
        s32 t = timer - 1;

        task->timer = t;
        if ((t << 16) == 0)
            ((struct Bits76 *)&obj->mode)->mid3 = 0;
    }
    else if (obj->baseZ >= obj->posZ && obj->baseZ <= 0xC00)
    {
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
        task->fn = (u32)NULL;
    }
}

/* Pauses the display: sub_08117380 saves the running counter (unk34) into unk44 and clears it. */
void display_pause(void)
{
    sub_08117380((void *)gWorld->menu248);
}

/* Finishes the world display's pending update: hands `fade` to the display routine sub_0811733C. */
void display_finish(u32 fade, s32 b)
{
    sub_0811733C((void *)gWorld->menu248, fade);
}

/* Draws a sprite block (kind, origin x/y, size w x h) on the world's display through
 * sub_08115F54, with its last two arguments left at 0. */
void draw_sprite_block(u32 kind, u32 x, u32 y, u32 w, u32 h)
{
    u16 left = x;
    u16 width = w;
    u16 height = h;

    sub_08115F54((void *)gWorld->menu248, (u8)kind, left, (u16)y, width, height, 0, 0);
}

/* Draws a small sprite of the given kind at (x, y) on the world's display (gWorld->display) through the display
 * routine sub_08115F54, with 0xFF as its fourth argument and gSys & 0x6000 as its fifth. */
void draw_sprite_small(u32 kind, u32 x, u32 y)
{
    u16 px = x;

    sub_08115F54((void *)gWorld->menu248, (u8)kind, px, (u16)y, 0xFF, gSys.objPalDirty & 0x6000, 0, 0);
}

/* Returns the DISPSTAT HBlank flag: nonzero while the LCD is in horizontal blank. */
s32 number_popup_raster(void)
{
    return REG_DISPSTAT & DISPSTAT_HBLANK_FLAG;
}

/* Default raster (HBlank) interrupt handler: does nothing. Used for nodes that have no handler of their own. */
void raster_irq_default(void)
{
}

/* Writes a BCD number as OBJ sprites into the OAM buffer, one 8-pixel digit per entry, least
 * significant digit first and moving left. With rightAlign set, x first becomes the number's
 * right edge. prio is the sprite priority. */
void oam_write_tiles(u32 digits, s32 x, s32 y, u32 prio, u32 rightAlign)
{
    u16 *oam;

    if (rightAlign != 0)
    {
        x = number_right_edge(digits, x);
    }
    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (digits & 0xF) * 2 + 0x49;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | (prio << 12);
        oam += 4;
        digits >>= 4;
    } while (digits != 0);
    gSys.oamCur = oam;
}

/* Counts a number's frames down without drawing it: sets the world's pending flag (flags0B bit 1)
 * and decrements data->count. When the count runs out it resets it to 0x14 and hands the task to
 * task_slide_step. */
void task_anim_countdown(struct Task *task)
{
    struct TaskData *data = (struct TaskData *)task->node;

    {
        int flags = gWorld->flags0B.byte;

        flags |= 2;
        gWorld->flags0B.byte = flags;
    }
    {
        s32 framesLeft = data->count - 1;

        data->count = framesLeft;
        if ((u16)framesLeft == 0)
        {
            data->count = 0x14;
            task->fn = (u32)(void *)task_slide_step;
        }
    }
}

/* Draws a number popup's digits at its position, sets the world's pending flag (flags0B bit 1)
 * and counts down data->count frames. When they run out it hands the task to popup_rise_step_b. */
void task_draw_step_a(struct Task *task)
{
    struct TaskData *data = (struct TaskData *)task->node;
    struct SpriteObj *digits = (struct SpriteObj *)task->data;

    oam_write_tiles((u32)digits, data->posX / 0x100, data->posY / 0x100, data->posZ, 0);
    {
        int flags = gWorld->flags0B.byte;

        flags |= 2;
        gWorld->flags0B.byte = flags;
    }
    {
        s32 framesLeft = data->count - 1;

        data->count = framesLeft;
        if ((u16)framesLeft == 0)
        {
            data->count = 0xE;
            task->fn = (u32)(void *)(popup_rise_step_b);
        }
    }
}

/* One frame of a number before it rises: draws it at the task's position, sets the screen-dirty
   bit, and counts data->count down. When the count runs out it resets it and hands the task to
   popup_rise_step. */
void task_draw_step_b(struct Task *task)
{
    struct TaskData *data = (struct TaskData *)task->node;
    struct SpriteObj *obj = (struct SpriteObj *)task->data;

    oam_write_tiles((u32)obj, data->posX / 0x100, data->posY / 0x100, data->posZ, 0);
    {
        int flags = gWorld->flags0B.byte;

        flags |= 2;
        gWorld->flags0B.byte = flags;
    }
    {
        s32 framesLeft = data->count - 1;

        data->count = framesLeft;
        if ((u16)framesLeft == 0)
        {
            data->count = 0xE;
            task->fn = (u32)(void *)(popup_rise_step);
        }
    }
}

/* Walks a list of OAM rows and writes each one's sprite point into the point buffer at
 * gWorkBuf + 0x37E8: five halfwords per row (y, attr0, x, attr1 with the layer bits, tile).
 * Sets row->hw6 to 1 so the row counts as emitted. count is the number of rows. */
void oam_list_rows_a(struct OamRow *row, u32 count, u32 layer)
{
    u16 *out;
    u32 layerBits;
    u16 yAttr;
    u16 xAttr;

    out = (u16 *)(gWorkBuf + 0x37E8);
    layerBits = layer << 9;
    while (--count != -1)
    {
        yAttr = row->hw0;
        *out++ = *(u8 *)row - 0x50;
        *out++ = (yAttr & 0xFF00) | 0x100;
        xAttr = row->hw2;
        *out++ = (xAttr & 0x1FF) - 0x78;
        *out++ = (xAttr & 0xC000) | layerBits;
        *out++ = row->hw4;
        row->hw6 = 1;
        row = row->next;
    }
}

/* Copies a list of sprite rows into the OAM shadow buffer (gWorkBuf + 0x37E8) as five halfwords per row:
   y and its shape bits, x and its flip/size bits, and the tile. Each row's hw6 is set to 1 once emitted.
   count is the number of rows. */
void oam_list_rows_b(struct OamRow *row, u32 count)
{
    u16 *dst;
    u16 attr;

    dst = (u16 *)(gWorkBuf + 0x37E8);
    while (--count != -1)
    {
        attr = row->hw0;
        *dst++ = (u8)attr - 0x50;
        *dst++ = attr & 0xFF00;
        attr = row->hw2;
        *dst++ = (attr & 0x1FF) - 0x78;
        *dst++ = attr & 0xFE00;
        *dst++ = row->hw4;
        row->hw6 = 1;
        row = row->next;
    }
}

struct SpriteNode *sprite_node_take_link(struct NodeDesc *desc)
{
    struct SpriteState *state;
    struct SpriteNode *node;

    /* Takes a node off the free list, moves it to the used list, and links it to desc and its value. */
    state = (struct SpriteState *)gWorld;
    node = state->nodeFree;
    state->nodeFree = node->next;
    node->next = state->nodeUsed;
    state->nodeUsed = node;
    ((struct Lo5 *)&node->z)->lo5 = 0;
    desc->node = node;
    node->callback = (void (*)(void *))desc->value;
    node->unk8 = (struct SpriteNode **)(u32)&desc->unkC;
    return node;
}

/* Takes the first node off the free list, pushes it onto the used list, clears its low 5 flag bits and returns it. */
struct SpriteNode *sprite_node_take(void)
{
    struct SpriteState *state = (struct SpriteState *)gWorld;
    struct SpriteNode *node = state->nodeFree;

    state->nodeFree = node->next;
    node->next = state->nodeUsed;
    state->nodeUsed = node;
    ((struct Lo5 *)&node->z)->lo5 = 0;
    return node;
}

/* Address of fixed pool slot `slot` (0xD0 bytes each) in gWorkBuf, which starts at gWorkBuf + 0x980. */
u8 *work_buf_entry_addr(u32 slot)
{
    u8 **workBuf = &gWorkBuf;
    u32 offset = slot * 0xD0;
    offset += 0x980;
    return *workBuf + offset;
}

/* Returns node to the front of the world's node pool. Hands back the link node carried, so a caller can
   walk on through a chain it was releasing. Does nothing for NULL. */
u32 sprite_node_release(struct SpriteNode *node)
{
    s32 rest;

    if (node == NULL)
        return 0;
    rest = (s32)node->next;
    node->next = (struct SpriteNode *)gWorld->nodePool;
    ((struct SpriteState *)gWorld)->nodePool = node;
    return rest;
}

/* Takes a node from the world's free pool, clears its 0x1C-byte block through the RAM routine table, and stores the position (x, y, z) in it. */
struct SpriteNode *sprite_node_alloc(u32 x, u32 y, u32 z)
{
    struct SpriteNode *node = (struct SpriteNode *)gWorld->nodePool;

    ((struct SpriteState *)gWorld)->nodePool = node->next;
    ((void (*)(u32, struct SpriteNode *, u32))gMemRoutines)(0, node, 0x1C);
    node->callback = (void (*)(void *))x;
    node->unk8 = (struct SpriteNode **)y;
    node->z = z;
    return node;
}

/* Takes a sprite node off the front of the world's node pool, clears its 0x1C bytes (the memory
 * routine's fill with 0), and returns it. */
struct SpriteNode *sprite_node_alloc_default(void)
{
    struct SpriteNode *node = (struct SpriteNode *)gWorld->nodePool;

    ((struct SpriteState *)gWorld)->nodePool = node->next;
    ((void (*)(u32, struct SpriteNode *, u32))gMemRoutines)(0, node, 0x1C);
    return node;
}

/* Releases a sprite object: rebinds its slots, clears flags13 bits 2 and 3, pushes it onto the active
   list, then hands it back with release_obj_131c. Does nothing for NULL. */
void obj_release_node(struct SpriteObj *obj)
{
    if (obj != NULL)
    {
        obj_bind_slots((struct PoolRecord *)obj);
        ((struct Bits13 *)&obj->flags13)->bit2 = 0;
        ((struct Bits13 *)&obj->flags13)->bit3 = 0;
        list_push_active((struct PartObj *)obj);
        release_obj_131c((struct ObjNode *)obj);
    }
}

void obj_detach_active(void *obj)
{
    // Frees the object's slots, then takes it off the active list.
    obj_bind_slots(obj);
    list_remove_active(obj);
}

/* Sets up a sprite object from the setup id: binds its slots, loads the setup's graphics record
 * with the two flags13 bits cleared and then set, and takes the object off the active list. */
void obj_setup_load(struct SpriteObj *obj, u32 spriteId)
{
    obj_bind_slots((struct PoolRecord *)obj);
    ((struct Bits13 *)&obj->flags13)->bit2 = 0;
    ((struct Bits13 *)&obj->flags13)->bit3 = 0;
    setup_obj_10bc((struct ObjNode *)obj, 0, spriteId, 1, -1, -1, -1, -1);
    ((struct Bits13 *)&obj->flags13)->bit2 = 1;
    ((struct Bits13 *)&obj->flags13)->bit3 = 1;
    obj_load_record((struct RecObj *)obj, 0, -1, (void (*)(void *, s32))0, 0);
    list_remove_active((struct PartObj *)obj);
}

/* Runs offset_words_by_camera on the words x, y, z and w with the world's camera (gWorld->camera). */
void offset_words_camera(s32 *x, s32 *y, s32 *z, u32 w)
{
    offset_words_by_camera(gWorld->focus24C, x, y, z, w);
}

/* Runs offset_three_words on the three words at x, y and z (their addresses) with the world's camera (gWorld->camera); hide is passed through. */
void offset_three_words_camera(s32 *x, s32 *y, s32 *z, u32 hide)
{
    offset_three_words(gWorld->focus24C, x, y, z, hide);
}

/* Writes value as a screen entry through the world's camera (gWorld->camera). */
void unknown_code_08080474(struct SpriteObj *value)
{
    write_screen_entry(gWorld->focus24C, value);
}

/* Writes the entry's screen offsets for the world camera (see write_entry_offsets). The fifth argument is
 * passed on unchanged: write_entry_offsets does not read it. */
void write_entry_offsets_camera(u16 *entry, u32 x, u32 y, u32 z, u32 unused)
{
    write_entry_offsets(gWorld->focus24C, entry, x, y, z, unused);
}

struct SlotFlags
{
    u8 unk0 : 1;
    s8 kind : 3;
    u8 hi4 : 4;
};

static inline struct SpriteRecord *slot_entry_record(u8 *ent)
{
    return *(struct SpriteRecord **)(ent + 0x10);
}

static inline s32 slot_entry_kind(u8 *ent)
{
    return *(s16 *)(ent + 0xEC);
}

/* Returns the index of the first of the world's 6 enemy parts (gWorld + 0x58) that is in use
   (slot mode 0-2 in the slot flags), whose sprite record has flag 0x20 set and whose kind (+0xEC)
   is `kind` (any kind when `kind` is negative), or -1 if there is none. */
s32 find_slot_by_kind(s32 kind)
{
    struct SpriteState *world;
    u8 **parts;
    u8 *slotFlags;
    u8 *part;
    s32 i;

    world = (struct SpriteState *)gWorld;
    i = 0;
    /* 4 bytes of flags per slot; the mode sits in byte 2 */
    slotFlags = world->slotFlags + 8;
    parts = (u8 **)((u8 *)world + 0x58);
    for (i = 0; i < 6; i++)
    {
        if ((u8)((struct SlotFlags *)&slotFlags[i * 4 + 2])->kind <= 2)
        {
            part = parts[i];
            if ((slot_entry_record(part)->unk12 & 0x20) != 0)
            {
                if (kind < 0)
                    return i;
                if (slot_entry_kind(part) == kind)
                    return i;
            }
        }
    }
    return -1;
}

struct TwBit4
{
    u8 lo : 4;
    u8 b4 : 1;
    u8 rest : 3;
};

struct TwBit5
{
    u8 lo : 5;
    u8 b5 : 1;
    u8 rest : 2;
};

/* A part's graphics info; tileBlockList is its list in the tile-block list table (load_table_entries). */
struct PartTable
{
    u8 filler0[2];
    u16 tileBlockList;
};

struct PartRunner
{
    u8 filler0[0x10];
    void (*handler)(struct SpritePart *part);
    u8 filler14[0x1C - 0x14];
    u8 flags1C;
};

struct PartSlot
{
    u16 id;
    u8 flags;
    u8 pad3;
};

struct PartBlock
{
    u8 filler0[8];
    struct PartSlot slots[6];
};

struct SubInner
{
    u8 filler0[8];
    void *block8;
};

struct SubState
{
    u8 filler0[0x48];
    struct SubInner *inner48;
};

struct RingNode
{
    struct RingNode *next;
    u32 value;
    u8 filler8[8];
    u32 link;
    u8 filler14[0xE4 - 0x14];
    u16 *part;
};

struct SlideData
{
    u8 filler0[4];
    s32 posA; /* x, 1/256 px (oam_write_tiles takes it / 0x100) */
    s32 posB; /* y, 1/256 px, moved by step each frame */
    u8 filler0C[0x12 - 0x0C];
    s16 step;
    u8 filler14[0x16 - 0x14];
    u16 count;
};

/* Free-list nodes in gWorkBuf (task_init_sprites links them) */
struct PoolNode1C
{
    struct PoolNode1C *next;
    u8 filler4[0x1C - 0x04];
};

struct PoolNode10
{
    struct PoolNode10 *next;
    u8 filler4[0x10 - 0x04];
};

void sprite_update_parts(struct TaskNode *task);
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);
struct Task;
void task_begin_obj(struct Task *task);
void task_wait_idle(struct TaskNode *task);
void obj_finish_anim(struct Actor *obj);
void task_slide_back(struct TaskNode *task);
void popup_wave_step(struct Task *task);
void sprite_set_action(struct SpriteObj *obj, s32 mode, s32 image, s32 flags);
void oam_write_tiles(u32 digits, s32 x, s32 y, u32 prio, u32 rightAlign);
u32 is_state_busy(void);
struct SpriteTask;
void state_clear_mode_bit(struct SpriteTask *task);
void state_set_flags_and_run(struct SpriteTask *task);
void state_show_and_scale(struct SpriteTask *task);
void state_random_step(struct SpriteTask *task);
void state_set_anim_and_draw(struct SpriteTask *task);
void state_draw_pose(struct SpriteTask *task);
extern const u8 gTaskPickTable[];
void load_table_entries(u16 code);
struct MapObj;
void destroy_map_obj(struct MapObj *obj, u32 kind);
struct PartObj;
struct PartObj *create_map_object(struct PartObj *obj, u8 prio, u32 arg, u8 cfg, s16 x, s16 y, u32 ptr);
extern const u8 gMapObjTag[];
void task_init_map(struct TaskNode *task);
extern struct ModelCtx *gModelCtx;
struct ObjBit2
{
    u8 lo2 : 2;
    u8 b2 : 1;
    u8 rest : 5;
};
extern const u16 gTileHalfTable[];
extern const u8 gUnk_089F46B0[];
extern u8 gUnk_020003C0[];
void queue_display_entry(u32 kind, void *text, void *dst, u32 size, u32 a, u32 b);
void state_run_handler(struct SpriteTask *task);

/* Counts the world's 8 battle parts whose mode (bits 1-2 of byte 0x7E: 1 = on the field, so
   targetable) is `mode`, leaving out those with flag 0x20 of flags110 set (skipped by every
   targeting loop as well). */
u32 count_parts_with_mode(u32 mode)
{
    u32 count = 0;
    struct World *world = gWorld;
    s32 i;

    for (i = 0; i < 8; i++)
    {
        struct SpritePart *part = (struct SpritePart *)world->slots[i];

        if (((((u32)part->mode << 29) >> 30) == mode) && (part->flags110 & 0x20) == 0)
        {
            count++;
        }
    }
    return count;
}

/* Joins the rings headed by head_a and head_b (an empty ring's head stands in for its first node). Then finds
 * the first node of the joined ring whose part is set and copies its value into the link of each head whose
 * own part is clear. Returns early when no node's part is set. */
void list_splice_pair(struct RingNode *head_a, struct RingNode *head_b)
{
    struct RingNode *next_a = head_a->next;
    struct RingNode *link_b = head_b->next;
    struct RingNode *node;

    if (next_a == 0 || link_b == 0)
    {
        if (next_a == 0)
        {
            next_a = head_a;
        }
        if (link_b == 0)
        {
            link_b = head_b;
        }
        head_b->next = next_a;
        head_a->next = link_b;
    }

    node = head_a;
    for (;;)
    {
        if (*node->part != 0)
        {
            break;
        }
        node = node->next;
        if (node == head_a)
        {
            return;
        }
    }
    if (*head_a->part == 0)
    {
        head_a->link = node->value;
    }
    if (*head_b->part == 0)
    {
        head_b->link = node->value;
    }
}

/* Takes head out of its ring: every other node that links to head's value is pointed at its own value
   instead, the ring is closed up without head, and head's payload (at +8) is released. */
void task_list_remove(struct RingNode *head)
{
    if (head != 0)
    {
        struct RingNode *first = head->next;
        u8 *payload = (u8 *)head + 8;

        if (first != 0)
        {
            struct RingNode *node = first;
            struct RingNode *next;

            for (;;)
            {
                if (node->link == head->value)
                {
                    node->link = node->value;
                }
                next = node->next;
                if (next == head)
                {
                    break;
                }
                node = next;
            }
            node->next = first;
            head->next = 0;
        }
        obj_release((struct PoolObj *)payload);
    }
}

/* Puts the sprite object into the idle-wait state: sets flag 0x10 and queues a task node running
   task_wait_idle on the list4C list, taken from the pool of free nodes. */
void task_spawn_wait_idle(struct Actor *obj)
{
    u8 *flags = &obj->flags;
    struct World *world;
    struct TaskNode *task;
    void *fn;

    *flags |= 0x10;
    world = gWorld;
    fn = (void *)task_wait_idle;
    task = (struct TaskNode *)world->taskFree;
    world->taskFree = (struct Task *)task->next;
    task->next = (struct TaskNode *)world->list4C;
    task->fn = fn;
    task->timer = 0;
    world->list4C = (struct Task *)task;
    task->obj = obj;
}

/* Runs the sprite's motion and height steps while their checks are set. Bit 4 of the flags
   stays set while a step is still going; once both have finished, the task ends. */
void task_wait_idle(struct TaskNode *task)
{
    u8 *flags;
    struct Actor *obj = task->obj;
    u8 busy;

    flags = &obj->flags;
    ((struct TwBit4 *)flags)->b4 = 0;
    if (obj->motionLeft != 0)
    {
        if (motion_step((struct MotionObj *)obj) == 0)
        {
            ((struct TwBit4 *)flags)->b4 = 1;
        }
    }
    if (obj->dhStep != 0)
    {
        if (advance_height(obj) == 0)
        {
            ((struct TwBit4 *)&obj->flags)->b4 = 1;
        }
    }
    busy = obj->flags & 0x10;
    if (busy == 0)
    {
        task->fn = NULL;
    }
}

/* Takes a node from the free pool and pushes it onto the front of the list50 task list, with `next`
 * as its callback and `obj` as its owner. Returns the node. */
struct TaskNode *task_push_list_50(void *next, void *obj)
{
    struct World *st = gWorld;
    struct TaskNode *node = (struct TaskNode *)st->taskFree;

    st->taskFree = (struct Task *)node->next;
    node->next = (struct TaskNode *)st->frameTasks;
    node->fn = next;
    node->timer = 0;
    st->frameTasks = (struct Task *)node;
    node->obj = obj;
    return node;
}

/* Takes a node from the free pool and pushes it on the front of list4C, which run_task_list calls
   fn(node) on every frame. Returns the node so the caller can set timer and other fields. */
struct TaskNode *task_create_list_4c(void *fn, void *obj)
{
    struct World *st = gWorld;
    struct TaskNode *node = (struct TaskNode *)st->taskFree;

    st->taskFree = (struct Task *)node->next;
    node->next = (struct TaskNode *)st->list4C;
    node->fn = fn;
    node->timer = 0;
    st->list4C = (struct Task *)node;
    node->obj = obj;
    return node;
}

/* Takes a free task node, sets its callback fn and owner obj, timer 0, and pushes it onto
   the list48 task list. Returns the new node. */
struct TaskNode *task_create_list_48(void *fn, void *obj)
{
    struct World *world = gWorld;
    struct TaskNode *node = (struct TaskNode *)world->taskFree;

    world->taskFree = (struct Task *)node->next;
    node->next = (struct TaskNode *)world->taskList;
    node->fn = fn;
    node->timer = 0;
    world->taskList = (struct Task *)node;
    node->obj = obj;
    return node;
}

/* Takes a node from the free pool, sets its per-frame callback fn and timer 0, and pushes it on
   the front of list44. Returns the node so the caller can set the owner and other fields. */
struct TaskNode *task_create_list_44(void *fn)
{
    struct World *st = gWorld;
    struct TaskNode *node = (struct TaskNode *)st->taskFree;

    st->taskFree = (struct Task *)node->next;
    node->next = (struct TaskNode *)st->unk44;
    node->fn = fn;
    node->timer = 0;
    st->unk44 = (u32)node;
    return node;
}

/* Takes a node off the free list, sets its per-frame callback to fn and its timer to 0, and pushes it
   onto the front of list40. */
struct TaskNode *task_create_list_40(void *fn)
{
    struct World *tasks = gWorld;
    struct TaskNode *node = (struct TaskNode *)tasks->taskFree;

    tasks->taskFree = (struct Task *)node->next;
    node->next = (struct TaskNode *)tasks->unk40;
    node->fn = fn;
    node->timer = 0;
    tasks->unk40 = (u32)node;
    return node;
}

/* Takes a node off the world's free list, sets its per-frame callback fn and timer, and pushes it onto the front of *list. */
struct TaskNode *list_add_task(struct TaskNode **list, void *fn)
{
    struct World *world = gWorld;
    struct TaskNode *node = (struct TaskNode *)world->taskFree;

    world->taskFree = (struct Task *)node->next;
    node->next = *list;
    node->fn = fn;
    node->timer = 0;
    *list = node;
    return node;
}

// Runs every task in the list in order. A task whose fn was cleared while it ran is unlinked
// from the list and pushed onto the world's free list.
void run_task_list(struct TaskNode **list)
{
    struct TaskNode *prev;
    struct TaskNode *node;
    struct TaskNode *next;

    prev = 0;
    node = *list;
    while (node != 0)
    {
        next = node->next;

        if (node->fn != 0)
        {
            ((void (*)(struct TaskNode *))node->fn)(node);
        }
        if (node->fn != 0)
        {
            prev = node;
        }
        else
        {
            if (prev != 0)
            {
                prev->next = next;
            }
            else if (*list == node)
            {
                *list = next;
            }
            else
            {
                struct TaskNode *cur = *list;

                do
                {
                    prev = cur;
                    cur = prev->next;
                } while (cur != node);
                prev->next = next;
            }
            {
                struct World *pool = gWorld;

                node->next = (struct TaskNode *)pool->taskFree;
                pool->taskFree = (struct Task *)node;
            }
        }
        node = next;
    }
}

/*
 * Once the sprite has stepped into place, starts its animation: action 0xC with the animation for
 * its ring kind (kind -1 has its own), sets the record's mode to 1, spawns effect 0x33 at the
 * sprite's position, and hands over to obj_finish_anim.
 */
void obj_start_anim(struct Actor *obj)
{
    u32 anim;

    if (step_motion(obj) == 0)
    {
        s32 kind = obj->part->slot;

        if (kind == -1)
        {
            anim = 0x2039;
        }
        else
        {
            anim = 0x2068;
        }
        sprite_set_action((struct SpriteObj *)obj, 0xC, anim, 0);
        obj->sprite->flags.bits.mode = 1;
        effect_spawn_at(0x33, obj->baseX / 0x100, obj->baseY / 0x100, obj->baseZ / 0x100, obj);
        obj->state = obj_finish_anim;
    }
}

/* Ends a sprite's animation task once its record reports the animation done (state bit 3).
 * Starts the closing action for the sprite's ring kind (-1 has its own), sets the matching slot
 * value, clears the record's mode and the ring's bit 0, and drops the task's state function. */
void task_finish_anim(struct TaskNode *task)
{
    struct Actor *obj = task->obj;

    if ((obj->sprite->flags.byte & 8) != 0)
    {
        if (obj->part->slot == -1)
        {
            sprite_set_action((struct SpriteObj *)obj, 1, 0x2039, 0);
            set_slot_value(0x14A, -1);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 1, 0x2068, 0);
            set_slot_value(0x14E, -1);
        }
        obj->sprite->flags.bits.mode = 0;
        set_cur_flags_pending(0x80000);
        ((struct RecBits *)&obj->part->unk111)->unk0 = 0;
        task->fn = 0;
    }
}

/* One frame of vertical motion: returns 1 while the object is in the air. Each frame the z step drops by
   0x5E and zSum = posZ + step; when zSum reaches the ground the step and zSum are cleared and it returns 0. */
u8 obj_step_z(struct Actor *obj)
{
    u8 inAir;

    if (obj->baseZ <= 0)
    {
        inAir = 0;
    }
    else
    {
        s32 newZ;

        obj->dh -= 0x5E;
        newZ = obj->baseZ + obj->dh;
        obj->posZ = newZ;
        if (newZ <= 0)
        {
            obj->dh = 0;
            obj->posZ = 0;
            inAir = 0;
        }
        else
        {
            inAir = 1;
        }
    }
    return inAir;
}

/* Falls the task's object one frame (obj_step_z). Once it has landed the task moves on to
   task_begin_obj; while it is still in the air the task stays in this state. */
void task_step_z(struct TaskNode *task)
{
    if (obj_step_z(task->obj) == 0)
    {
        task_begin_obj((struct Task *)task);
    }
}

/* Slide task, first half: moves the object's y by step each frame and sets bit 1 of the world's
   flagsB while it moves. After count frames it turns to task_slide_back. */
void task_slide_step(struct TaskNode *task)
{
    struct SlideData *data = task->data;

    data->posB += data->step;
    oam_write_tiles((u32)task->obj, data->posA / 0x100, data->posB / 0x100, 0xE, 0);
    {
        u8 *worldFlags = &gWorld->flags0B.byte;

        *worldFlags |= 2;
    }
    data->count -= 1;
    if (data->count == 0)
    {
        data->count = 0x1E;
        task->fn = (void *)task_slide_back;
    }
}

/* Ends the object's current animation once bit 3 of its record state is set: plays the
 * idle action for this ring kind (-1 has its own), then clears the record's mode and the
 * object's state callback. */
void obj_finish_anim(struct Actor *obj)
{
    if ((obj->sprite->flags.byte & 8) != 0)
    {
        if (obj->part->slot == -1)
        {
            sprite_set_action((struct SpriteObj *)obj, 1, 0x2039, 0);
        }
        else
        {
            sprite_set_action((struct SpriteObj *)obj, 1, 0x2068, 0);
        }
        obj->sprite->flags.bits.mode = 0;
        obj->state = 0;
    }
}

/* Slide task, second half: keeps the object drawn at its slid position and bit 1 of the world's
 * flagsB set while count runs down. Then it stops moving (step 0) and turns to popup_wave_step. */
void task_slide_back(struct TaskNode *task)
{
    struct SlideData *data = task->data;

    oam_write_tiles((u32)task->obj, data->posA / 0x100, data->posB / 0x100, 0xE, 0);
    {
        u8 *worldFlags = &gWorld->flags0B.byte;

        *worldFlags |= 2;
    }
    if ((s16)data->count > 0)
    {
        data->count = data->count - 1;
    }
    else
    {
        data->step = 0;
        data->count = 0x16;
        task->fn = (void *)popup_wave_step;
    }
}

void init_sprite_pools(void);
void task_frame_update(void);
void task_wait_poll_flag(struct TaskNode *task);
extern const u8 gSpriteInitTag[];
extern const u8 gSpritePoolTag[];
void task_init_sprites(struct TaskNode *task)
{
    struct Menu **slot;
    void **sprites;
    s32 i;

    {
        struct Sys *sys = &gSys;
        sys->palMask = 0;
    }
    slot = &gWorld->menu248;
    *slot = (struct Menu *)menu_obj_init(heap_alloc2(0x5C, 0, gSpriteInitTag, 0), 8, gSpriteInitTag, 8);
    gWorld->timer2D4 = 0;
    gWorld->uploadState = 0x10;

    gWorld->taskFree = (struct Task *)(gWorkBuf + 0x1D00);
    for (i = 0; i < 71; i++)
    {
        struct PoolNode1C *pool = (struct PoolNode1C *)(gWorkBuf + 0x1D00);
        struct PoolNode1C *node = pool + i;

        node->next = &((struct PoolNode1C *)(gWorkBuf + 0x1D00))[i] + 1;
    }
    ((struct PoolNode1C *)(gWorkBuf + 0x1D00))[i].next = NULL;

    gWorld->nodeFree = (struct DrawNode *)(gWorkBuf + 0x32E0);
    for (i = 0; i < 15; i++)
    {
        u8 *buf = gWorkBuf;
        u32 j = i * sizeof(struct PoolNode10);
        u32 offset = 0x32E0;

        *(struct PoolNode10 **)(buf + offset + j) = &((struct PoolNode10 *)(buf + 0x32E0))[i] + 1;
    }
    {
        u8 *buf = gWorkBuf;
        u32 j = i * sizeof(struct PoolNode10);
        u32 offset = 0x32E0;

        ((struct PoolNode10 *)(buf + offset + j))->next = NULL;
    }

    gWorld->nodePool = (struct PopupNode *)(gWorkBuf + 0x24E0);
    for (i = 0; i < 127; i++)
    {
        struct PoolNode1C *pool = (struct PoolNode1C *)(gWorkBuf + 0x24E0);
        struct PoolNode1C *node = pool + i;

        node->next = &((struct PoolNode1C *)(gWorkBuf + 0x24E0))[i] + 1;
    }
    ((struct PoolNode1C *)(gWorkBuf + 0x24E0))[i].next = NULL;

    {
        struct Sys *sys = &gSys;
        gWorld->frameHook = (void (*)(void))sys->irqCallback;
    }
    set_irq_callback(2, task_frame_update);
    sprites = &gWorld->slot4;
    *sprites = init_sprite_object(heap_alloc2(0x28C, 0, gSpritePoolTag, 0));
    init_sprite_pools();
    clear_ewram_from_obj();
    task->fn = (void *)task_wait_poll_flag;
}

/*
 * Waits until poll_flag_bd0 reports ready. Then it resets the display and the OBJ BG VRAM, replaces the
 * world's map object (freeing the old one) with a new one in the world's mode, and moves the task on to
 * task_init_map.
 */
void task_wait_poll_flag(struct TaskNode *task)
{
    if (poll_flag_bd0() == 0)
    {
        void **slot;
        void *mem;
        void *mapObj;
        u8 mode;

        reset_display((u32)gWorld->slot4);
        clear_obj_bg_vram();
        if (gWorld->focus24C != 0)
        {
            destroy_map_obj(gWorld->focus24C, 3);
        }
        slot = &gWorld->focus24C;
        mem = heap_alloc2(0x77C, 0, gMapObjTag, 0);
        mode = gWorld->unk2B8;
        mapObj = create_map_object(mem, 9, (u32)gMapObjTag, mode, 0x10, 0x50, (u32)gWorld->menu248);
        *slot = mapObj;
        task->fn = (void *)task_init_map;
    }
}

void ensure_code_entry(u32 id);
extern const u8 gMapTableTag[];
extern u32 gTaskPickMaskTable[];

/* A gTaskPickMaskTable entry: the tile counts of the three part groups (kinds 0, 2 and 4). */
struct PickMask
{
    u32 tiles0 : 10;
    u32 tiles2 : 10;
    u32 tiles4 : 10;
    u32 unk30 : 2;
};
extern const struct PartTemplate gPartTemplates[];
extern const u16 gPartSetupA;
extern const u16 gPartSetupB;

/* Sets up the map's task state: a random pick from gTaskPickTable (weighted by each entry's
   0x7F-masked first byte, the table index advancing as it goes), the three tile lists the
   pick's mask selects, and the part setups for the current block; then the task's update
   function. Does nothing when the map object already has its flag set. */
void task_init_map(struct TaskNode *task)
{
    struct Owner **slot;
    void *stateMem;
    u8 *pickTable;
    u8 *pickEntry;
    struct PartSlot *parts;
    struct PickMask maskCopy;
    u32 *worldMask;
    u32 *partTiles;
    u32 *maskPtr;
    s32 pickLeft;
    u32 pickWeight;
    u32 objSlotOut;
    s32 idx;

    if (*(s16 *)((u8 *)gWorld->focus24C + 0x1C) != 0)
    {
        return;
    }
    if (gWorld->cur != 0)
    {
        free_task_state((struct ObjTask *)gWorld->cur, 3);
    }
    slot = &gWorld->cur;
    stateMem = heap_alloc2(0x34, 0, gMapTableTag, 0);
    *slot = (struct Owner *)owner_init_state(stateMem, 7, (u8 *)gMapTableTag);
    set_flag_2_2((u8 *)gWorld->cur);
    pickTable = (u8 *)gTaskPickTable + (gWorld->unk2B6 << 5);
    gWorld->unk1C = pickTable;
    pickWeight = pickTable[0] & 0x7F;
    pickLeft = 0x64;
    while (pickWeight < (u32)rand_below(pickLeft, mt19937_next()))
    {
        gWorld->unk2B6++;
        gWorld->unk1C += 0x20;
        pickLeft -= pickWeight;
        if (pickLeft < 0)
        {
            pickLeft = 0;
        }
        pickWeight = gWorld->unk1C[0] & 0x7F;
    }

    pickEntry = gWorld->unk1C;
    maskPtr = &gTaskPickMaskTable[pickEntry[2]];
    partTiles = (u32 *)((u8 *)gWorld + 0x2E0);
    parts = (struct PartSlot *)(pickEntry + 8);
    worldMask = (u32 *)((u8 *)gWorld + 0x2EC);
    *worldMask = *maskPtr;

    for (idx = 0;; idx++)
    {
        if ((parts[idx].flags & 0xE) == 0)
        {
            partTiles[0] = (u32)lookup_or_alloc_13b4(0, *gPartTemplates[parts[idx].id].tiles, ((struct PickMask *)maskPtr)->tiles0, 1);
            goto done1;
        }
        if (idx == 5)
        {
            partTiles[0] = (u32)alloc_list_entry(2, (((struct PickMask *)maskPtr)->tiles0 << 5) + 0x10, 0, 0);
            goto done1;
        }
    }
done1:

    for (idx = 0;; idx++)
    {
        if ((parts[idx].flags & 0xE) == 2)
        {
            partTiles[1] = (u32)lookup_or_alloc_13b4(0, *gPartTemplates[parts[idx].id].tiles, ((struct PickMask *)maskPtr)->tiles2, 1);
            goto done2;
        }
        if (idx == 5)
        {
            partTiles[1] = (u32)alloc_list_entry(2, (((struct PickMask *)maskPtr)->tiles2 << 5) + 0x10, 0, 0);
            goto done2;
        }
    }
done2:

    for (idx = 0, maskCopy = *(struct PickMask *)maskPtr;; idx++)
    {
        if ((parts[idx].flags & 0xE) == 4)
        {
            partTiles[2] = (u32)lookup_or_alloc_13b4(0, *gPartTemplates[parts[idx].id].tiles, maskCopy.tiles4, 1);
            goto done3;
        }
        if (idx == 5)
        {
            partTiles[2] = (u32)alloc_list_entry(2, (maskCopy.tiles4 << 5) + 0x10, 0, 0);
            goto done3;
        }
    }
done3:

    if (gWorld->unk2B9 != 3)
    {
        ensure_code_entry(gPartSetupB);
    }
    if (gWorld->unk2B9 != 2)
    {
        ensure_code_entry(gPartSetupA);
    }
    find_or_alloc_obj_slots(0, 0x7000, 0, 0, 0, &objSlotOut, 0xB);
    task->fn = (void *)sprite_update_parts;
}

void task_run_parts(struct TaskNode *task);
/*
 * Task step for the part sprites, skipped while a state is busy. It places every slot that is not
 * placed yet (flags bit 0 clear) from its table entry, then links the parts of each slot that has
 * flags 0x30 and whose runner is active into one ring with the other slots that share those flags.
 * Last it places the one or two parts that the world state (unk2B9) shows, sets unk80 and unk84 to
 * them, and hands the task on to task_run_parts.
 */
void sprite_update_parts(struct TaskNode *task)
{
    struct PartSlot *slots;
    struct SpritePart **parts;
    s32 i;
    s32 j;

    if ((u8)is_state_busy())
        return;
    slots = ((struct PartBlock *)gWorld->unk1C)->slots;
    for (i = 0; i < 6; i++)
    {
        if ((slots[i].flags & 1) == 0)
            place_from_table(i, slots[i].id, 1);
    }
    for (i = 0; i < 6; i++)
    {
        parts = (struct SpritePart **)gWorld->slots;
        if ((slots[i].flags & 0x30) != 0 && (parts[i]->runner->flags1C & 0x80) != 0)
        {
            for (j = 0; j < 6; j++)
            {
                if (i != j && (slots[j].flags & 0x30) == (slots[i].flags & 0x30))
                    list_splice_pair((struct RingNode *)parts[i], (struct RingNode *)parts[j]);
            }
        }
    }
    switch (gWorld->unk2B9)
    {
    case 0:
        place_part_in_slot(6, -1, 0x36, 0x5C, 0, 0, 0);
        place_part_in_slot(7, -2, 0x28, 0x7C, 0, 0, 0);
        gWorld->fig[0] = (struct Figure *)gWorld->slots[6];
        gWorld->fig[1] = (struct Figure *)gWorld->slots[7];
        break;
    case 1:
        place_part_in_slot(6, -1, 0x36, 0x5C, 0, 0, 0);
        place_part_in_slot(7, -2, 0x28, 0x7C, 0, 0, 0);
        gWorld->fig[0] = (struct Figure *)gWorld->slots[6];
        gWorld->fig[1] = (struct Figure *)gWorld->slots[7];
        break;
    case 2:
        place_part_in_slot(6, -1, 0x2F, 0x73, 0, 0, 0);
        gWorld->fig[0] = (struct Figure *)gWorld->slots[6];
        gWorld->fig[1] = 0;
        break;
    case 3:
        place_part_in_slot(7, -2, 0x2F, 0x73, 0, 0, 0);
        gWorld->fig[0] = (struct Figure *)gWorld->slots[7];
        gWorld->fig[1] = 0;
        break;
    }
    task->timer = 0;
    task->fn = (void *)task_run_parts;
}

void task_spawn_objects(struct TaskNode *task);
/* Task step after the part sprites are placed: runs the handler of each part that has one, one per
   step (the task resumes at the next part), then loads the picture palettes for the preview objects
   (gPictureArchive holds the pictures, gTileHalfTable their entry numbers) and hands on to task_spawn_objects. */
void task_run_parts(struct TaskNode *task)
{
    s32 index;
    struct SpritePart *part;
    void *next_fn;

    for (index = *(s16 *)&task->timer; index < 6; index++)
    {
        part = (struct SpritePart *)gWorld->slots[index];
        if (part->runner != 0 && part->runner->handler != 0)
        {
            part->runner->handler(part);
            task->timer = index + 1;
            task->data = (u8 *)part + 8;
            task->fn = (void *)state_run_handler;
            return;
        }
    }
    gWorld->scene = (struct Scene *)lookup_or_alloc_13b4(0, 0x700A, -1, 1);
    task->fn = (void *)task_spawn_objects;
    task->timer = 0;
    queue_display_entry(2, (u8 *)gUnk_089F46B0 + *(u32 *)(gUnk_089F46B0 + (gTileHalfTable[54] << 2)),
        (void *)0x06016800, 0x200, 0, 0);
    {
        void (*copy)(u8 *, u8 *, u32);
        u8 *paletteSrc;

        copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
        paletteSrc = (u8 *)gUnk_089F46B0 + *(u32 *)(gUnk_089F46B0 + (gTileHalfTable[gSys.linkMode != 0 ? 56 : 55] << 2));
        copy(paletteSrc, gUnk_020003C0, 0x20);
    }
    gSys.objPalDirty |= 0x400;
    next_fn = (void *)task_spawn_objects;
    task->fn = next_fn;
}

void task_load_part_codes(struct TaskNode *task);
/* Waits until no state is busy, then builds the eight preview objects (sprites 0x700A..0x7011).
   Each one's frame list is copied into the table at gWorkBuf + 0x3A68, and the object is freed.
   The buffer's unk8 grows by the frames' span, and the parts that are in play (mode 2 or 4) get a
   random pose. Then the task moves on to task_load_part_codes. */
void task_spawn_objects(struct TaskNode *task)
{
    u8 frameCount;
    u32 span;
    u16 *out;
    s32 i;
    struct SpritePart *part;
    struct SpriteObj *pose;
    s32 poseFrames;
    s32 randomPose;

    if ((u8)is_state_busy() == 0)
    {
        out = (u16 *)(gWorkBuf + 0x3A68);
        for (i = 0; i < 8; i++)
        {
            u8 *obj = (u8 *)create_obj_de4(0, i + 0x700A, 0, -1, -1, -1, -1);

            obj_load_record((struct RecObj *)obj, 0, -1, (void (*)(void *, s32))0, 0);
            sprite_update_cd0((struct ObjNode *)obj);
            *(u16 *)obj = 0x78;
            *(u16 *)(obj + 2) = 0x50;
            frameCount = 0;
            obj_gfx_step((struct GfxSprite *)obj, (u32)gModelCtx->list3C, (u32)(&frameCount));
            span = *(u16 *)(obj + 0x30);
            ((struct ObjBit2 *)(obj + 0x13))->b2 = 0;
            release_obj_131c((struct ObjNode *)obj);
            gWorld->frames[i] = out;
            *out = frameCount;
            out++;
            {
                u8 *frameRec = gModelCtx->list3C;

                frameCount--;
                if (frameCount != 0xFF)
                {
                    u16 attr;
                    u16 pos;

                    do
                    {
                        attr = *(u16 *)frameRec;
                        *out = *frameRec - 0x50;
                        out++;
                        *out = (attr & 0xFF00) | 0x400;
                        out++;
                        pos = *(u16 *)(frameRec + 2);
                        *out = (pos & 0x1FF) - 0x78;
                        out++;
                        *out = pos & 0xFE00;
                        out++;
                        *out = (*(s16 *)(frameRec + 4) & 0xFFF) | -0x4800;
                        out++;
                        frameRec = *(u8 **)(frameRec + 0x10);
                        frameCount--;
                    } while (frameCount != 0xFF);
                }
            }
        }
        gModelCtx->unk8 += span;
        release_block((struct SubState *)gWorld->scene);
        for (i = 0; i < 8; i += 2)
        {
            part = (struct SpritePart *)gWorld->slots[i];
            if ((part->mode & 6) == 4 || (part->mode & 6) == 2)
            {
                pose = (struct SpriteObj *)((u8 *)part + 8);
                poseFrames = *(u8 *)(part->ptr10 + 0x25);
                randomPose = rand_below(poseFrames, mt19937_next());
                sprite_set_action(pose, 0, 0, randomPose);
            }
            {
            s32 oddIndex = i + 1;

            part = (struct SpritePart *)gWorld->slots[oddIndex];
        }
            if ((part->mode & 6) == 4 || (part->mode & 6) == 2)
            {
                pose = (struct SpriteObj *)((u8 *)part + 8);
                poseFrames = *(u8 *)(part->ptr10 + 0x25);
                randomPose = rand_below(poseFrames, mt19937_next());
                sprite_set_action(pose, 0, 0, randomPose);
            }
        }
        task->fn = (void *)task_load_part_codes;
    }
}

/* Per hero (0/1), six rows of three action codes; ensure_code_entry loads each (code + 1 is its
   follow-up). */
extern const u16 gActionCodes[2][6][3];
void run_sequence(s32 index);
void state_fill_table_and_spawn(struct SpriteTask *task);
/*
 * Loads the code entries (sprite and sound codes) the current stage needs, once the game state is
 * idle: the sequences of active parts, the common codes, the action codes for the first group
 * (unless world mode 3) and the +1 variants for the second group (unless world mode 2). Then it
 * loads the two tables and hands the task on to state_fill_table_and_spawn.
 */
void task_load_part_codes(struct TaskNode *task)
{
    s32 i;

    if ((u8)is_state_busy() == 0)
    {
        for (i = 0; i < 6; i++)
        {
            struct SpritePart *part = (struct SpritePart *)gWorld->slots[i];

            if ((part->mode & 6) == 4)
                run_sequence(*(s16 *)((u8 *)part + 0xEC));
        }
        ensure_code_entry(0x7001);
        ensure_code_entry(0x2083);
        if (gWorld->unk2B9 != 3)
        {
            s32 j;

            ensure_code_entry(0x2039);
            ensure_code_entry(0x2025);
            ensure_code_entry(0x203A);
            ensure_code_entry(0x203B);
            ensure_code_entry(0x203C);
            ensure_code_entry(0x203D);
            ensure_code_entry(0x2002);
            ensure_code_entry(0x2029);
            ensure_code_entry(0x203F);
            ensure_code_entry(0x2028);
            ensure_code_entry(0x203E);
            ensure_code_entry(0x202A);
            ensure_code_entry(0x202C);
            ensure_code_entry(0x2020);
            for (j = 0; j < 6; j++)
            {
                ensure_code_entry(gActionCodes[0][j][0]);
                ensure_code_entry(gActionCodes[0][j][1]);
                ensure_code_entry(gActionCodes[0][j][2]);
                ensure_code_entry(gActionCodes[1][j][0]);
                ensure_code_entry(gActionCodes[1][j][1]);
                ensure_code_entry(gActionCodes[1][j][2]);
            }
        }
        if (gWorld->unk2B9 != 2)
        {
            s32 k;

            ensure_code_entry(0x2068);
            ensure_code_entry(0x2054);
            ensure_code_entry(0x2069);
            ensure_code_entry(0x206A);
            ensure_code_entry(0x206B);
            ensure_code_entry(0x206C);
            ensure_code_entry(0x204F);
            ensure_code_entry(0x2058);
            ensure_code_entry(0x206E);
            ensure_code_entry(0x2057);
            ensure_code_entry(0x206D);
            ensure_code_entry(0x2059);
            ensure_code_entry(0x205B);
            ensure_code_entry(0x2021);
            for (k = 0; k < 6; k++)
            {
                ensure_code_entry(gActionCodes[0][k][0] + 1);
                ensure_code_entry(gActionCodes[0][k][1] + 1);
                ensure_code_entry(gActionCodes[0][k][2] + 1);
                ensure_code_entry(gActionCodes[1][k][0] + 1);
                ensure_code_entry(gActionCodes[1][k][1] + 1);
                ensure_code_entry(gActionCodes[1][k][2] + 1);
            }
        }
        load_table_entries(0x17B);
        load_table_entries(0x172);
        lookup_or_alloc_14b8(0, 0x8004, -1, 1);
        task->fn = (void *)state_fill_table_and_spawn;
    }
}

static inline u8 *task_pick_table(void)
{
    return (u8 *)gTaskPickTable;
}

/* Task step: once the state isn't busy, frees the sub-object's block, sets up the script owner
 * (unk244) again (two text entries in BG VRAM at 0x06004020 and 0x060082C0, its bg entry, flags2BF
 * bit 5 cleared), restarts it with word +4 of the gTaskPickTable entry picked earlier
 * (unk2B6, 0x20 bytes each) and moves the task on to state_clear_mode_bit. */
void task_free_blocks(struct TaskNode *task)
{
    s32 paramOffset = 4;
    u8 busy = is_state_busy();

    if (busy == 0)
    {
        struct World **world = &gWorld;

        release_block(((struct SubState *)(*world)->scene)->inner48->block8);
        set_flags_2_3((u8 *)(*world)->cur);
        *(u32 *)((*world)->slot4 + 0x280) = create_text_entry((u8 *)(*world)->cur, 0, 0x06004020, 0x3FE0, 0xC);
        *(u32 *)((*world)->slot4 + 0x284) = create_text_entry((u8 *)(*world)->cur, 1, 0x060082C0, 0x3D40, 0xC);
        setup_bg_entry((struct OwnerObj *)(*world)->cur, 0, 2, 0xF, (void *)(*(u32 *)((*world)->slot4 + 0x288)), busy, 0x7000, 0xF);
        ((struct TwBit5 *)&(*world)->flags2BF.byte)->b5 = 0;
        reset_root_params((struct OwnerObj *)(*world)->cur, *(u32 *)(task_pick_table() + paramOffset + ((*world)->unk2B6 << 5)));
        task->fn = (void *)state_clear_mode_bit;
    }
}

// Once the state isn't busy: takes parts[6] or parts[7] (by bit 0 of unk2BE) as the task's object
// when its mode is 1, then hands the task to the state handler chosen by unk2BA (0-5). With no
// object, index 0 or an index out of range it runs state_set_flags_and_run and waits for the owner.
void task_state_machine(struct TaskNode *task)
{
    u8 busy = is_state_busy();

    if (busy == 0)
    {
        struct SpritePart *part;
        u8 *partObj;
        struct Actor *obj;
        u8 stateIndex;
        u32 animValue;
        s32 *animSlot;

        ((struct Lo2Bits *)&gWorld->mode.byte)->lo2 = 1;
        task->obj = (void *)(u32)busy; /* NULL */
        part = (struct SpritePart *)((gWorld->status.byte & 1) == 0 ? gWorld->slots[6] : gWorld->slots[7]);
        partObj = (u8 *)part + 8;
        if (((struct RecBits *)&part->mode)->mode == 1)
        {
            task->obj = partObj;
        }
        obj = task->obj;
        if (obj == 0)
        {
            goto wait_entry;
        }
        stateIndex = gWorld->unk2BA;
        if (stateIndex > 5)
        {
            goto default_entry;
        }
        else
        {
            switch (stateIndex)
            {
            case 0:
            wait_entry:
                task->fn = (void *)state_set_flags_and_run;
                run_obj_entry((u32)state_set_flags_and_run);
                task_create_list_4c(owner_wait_entry, 0);
                break;
            case 1:
                animSlot = &obj->param9C;
                animValue = 0;
                goto anim_store;
            case 2:
                task->fn = (void *)state_show_and_scale;
                break;
            case 3:
                obj->param9C = 0;
                task->fn = (void *)state_random_step;
                break;
            case 5:
                animSlot = &obj->param9C;
                animValue = 1;
            anim_store:
                *animSlot = animValue;
                task->fn = (void *)state_set_anim_and_draw;
                break;
            case 4:
                task->fn = (void *)state_draw_pose;
                break;
            }
        }
    }
    return;
default_entry:
    task->fn = (void *)state_set_flags_and_run;
    run_obj_entry((u32)state_set_flags_and_run);
    task_create_list_4c(owner_wait_entry, 0);
}

/* Loads tile-block list 0x17B, then the list of every active world part (run_slot_script in
   code_08081DA4.c, inlined here and unrolled by two): parts 0-5 whose mode ((mode >> 1) & 3)
   is 1 or 2 and that have graphics info, once the loaded-block stack has been set up. */
void sprite_load_active_tables(void)
{
    s32 partIndex;

    load_table_entries(0x17B);
    for (partIndex = 0; partIndex <= 7; partIndex += 2)
    {
        if (gWorld->list1F4 != 0 && partIndex >= 0 && partIndex <= 5)
        {
            struct SpritePart *part = (struct SpritePart *)gWorld->slots[partIndex];
            u8 mode = part->mode & 6;

            if (mode == 4 || mode == 2)
            {
                if (part->table != 0)
                {
                    load_table_entries(part->table->tileBlockList);
                }
            }
        }
        {
            s32 nextIndex = partIndex + 1;

            if (gWorld->list1F4 != 0 && nextIndex >= 0 && nextIndex <= 5)
            {
                struct SpritePart *part = (struct SpritePart *)gWorld->slots[nextIndex];
                u8 mode = part->mode & 6;

                if (mode == 4 || mode == 2)
                {
                    if (part->table != 0)
                    {
                        load_table_entries(part->table->tileBlockList);
                    }
                }
            }
        }
    }
}

/* Centers obj on the world's six parts that are in mode 4 ((mode & 6) == 4): x and y become their
   average position, z the highest top among them (pose z plus the part's unkCD pixels). */
void sprite_sum_parts(struct Actor *obj)
{
    s32 sumX = 0;
    s32 sumY = 0;
    s32 top = 0;
    s32 count = 0;
    s32 i;

    for (i = 0; i < 6; i++)
    {
        struct SpritePart *part = (struct SpritePart *)gWorld->slots[i];
        struct Actor *pose = (struct Actor *)((u8 *)part + 8);

        if ((part->mode & 6) == 4)
        {
            s32 partTop;

            sumX += pose->baseX;
            sumY += pose->baseY;
            partTop = pose->baseZ + ((s32)part->unkCD << 8);
            if (top < partTop)
            {
                top = partTop;
            }
            count++;
        }
    }
    sumX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(sumX, count);
    sumY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(sumY, count);
    obj->posX = sumX;
    obj->baseX = sumX;
    obj->posY = sumY;
    obj->baseY = sumY;
    obj->posZ = top;
    obj->baseZ = top;
}
struct DispEntry;
struct SpriteHead;
struct SpriteRunner;
typedef void (*TaskFunc)(struct SpriteTask *task);

struct SpriteTask
{
    u8 filler0[4];
    TaskFunc next;
    struct SpriteObj *obj;
    struct SpriteRunner *runner;
    u16 timer;
};

struct SpriteRunner
{
    u8 filler0[0x4C];
    void (*handler)(struct SpriteRunner *runner);
};

struct SpriteRecordBits
{
    u8 unk0 : 1;
    u8 mode : 2;
};

struct SpriteHead
{
    u8 filler0[0xD8];
    s32 unkD8;
    s32 unkDC;
    u8 filler0E0[0xE4 - 0xE0];
    s8 *unkE4;           /* byte 8: the action to play when hit (-1: none) */
    u8 filler0E8[0xEC - 0xE8];
    u8 unkEC;
    u8 filler0ED[0xF6 - 0xED];
    s16 timerF6;         /* HP: 0 knocks the object out */
    u8 filler0F8[0x102 - 0xF8];
    s16 unk102;          /* attack */
    s16 unk104;          /* defense */
    u8 filler106[0x108 - 0x106];
    s16 size108;
    u8 filler10A[0x111 - 0x10A];
    u8 flags111;         /* bit 0: being knocked out (task_release_obj), cleared when it's done */
    u8 filler112[0x12B - 0x112];
    u8 unk12B;
};

struct ListEntry
{
    u16 unk0;
    u16 unk2;
    void *block;
};

struct SpriteBit2Bits
{
    u8 lo2 : 2;
    u8 bit2 : 1;
};

/* The low byte of DispEntry.tileInfo */
struct DispKindBits
{
    u8 kind : 2;
    u8 rest : 6;
};

/* Copy modes in DispEntry.tileInfo bits 0-1 */
#define UPLOAD_NONE 0 /* unpacked straight into VRAM */
#define UPLOAD_CPU  1
#define UPLOAD_DMA  2

/*
 * A tile upload: packed graphics are decompressed into unpackBuf, then
 * copied to dstAddr. A stack in gWorkBuf + 0x3668, gWorld->uploadTop
 * points at the top entry.
 */
struct DispEntry
{
    u16 tileInfo;        /* bits 0-1: copy mode, bits 2-15: size in 0x20-byte tiles */
    u16 srcOffset;       /* where in unpackBuf the copy starts */
    u32 dstAddr;
    /* From here on a decompression job, as submitted with table_register */
    u32 unpackState;     /* 0 unpacked, 1 to submit, 2 submitted */
    void *packedSrc;
    u32 unpackBuf;
    u8 filler14[4];
};

extern const u8 gMapObjDescriptor[];

void run_obj_entry(u32 arg);
struct Actor;
void *effect_spawn_at(s32 type, s32 x, s32 y, s32 h, struct Actor *owner);
u32 load_table_value(s32 *value, u32 index);

/* Resource ids (lookup_or_alloc_14b8): bits 12-15 pick the bank ((id >> 12) - 1), bits 0-11 the entry. */
#define RES_BANK_MASK 0xF000
/* Banks whose resources aren't preloaded with lookup_or_alloc_14b8. */
#define RES_BANK_PRELOADS(bank) ((bank) != 0x2000 && (bank) != 0xB000 && (bank) != 0x4000 && (bank) != 0x7000)
/* In a preload list: ends the resource groups; single resource ids follow. */
#define PRELOAD_GROUPS_END 0xFFFF
/* Ends the single ids of a preload list. */
#define PRELOAD_LIST_END 0
extern u16 gEffectCodeTable[];
extern u16 gSpriteLoadList[];
extern u8 gUnk_02000280[];
extern u32 gUnk_03000C88[];
s32 rand_below(s32 n, u32 seed);

/* The bonus from the party's four gear slots (0xFF: empty), weighted 0x33, 0x33, 0x40, 0x4C, / 0x100. */
static inline s32 party_gear_bonus(void)
{
    s32 first = (gParty[0x8A] != 0xFF) ? gParty[0x8A] * 0x33 : 0;
    s32 sum = first;
    s32 total;

    if (gParty[0x8B] != 0xFF)
        sum += gParty[0x8B] * 0x33;
    if (gParty[0x8C] != 0xFF)
        sum += gParty[0x8C] * 0x40;
    if (gParty[0x8D] != 0xFF)
        total = sum + gParty[0x8D] * 0x4C;
    else
        total = sum;
    return total / 0x100;
}

/* Damage of an attack: (attack * 0x66 - defense * 0x33) / 0x200, at least 2. */
static inline s32 hit_damage(s32 attack, s32 defense)
{
    s32 damage = attack * 0x66;

    damage -= defense * 0x33;
    damage /= 0x200;
    if (damage < 2)
        damage = 2;
    return damage;
}

/* Hits the active battle slots (gWorld->part58, flags7E bits 1-2 == 2) with obj's attack: damage
 * is attack vs defense, doubled when obj->unk9C is set or the world flag is on, and modified by the
 * party gear bonus for record kind 9. The slot loses HP (knocked out at 0), shows the damage number
 * and the hit effect, and plays its hit action. */
void move_slots_toward(struct SpriteObj *obj)
{
    s32 slot;
    struct SpritePart *slotPart;
    struct SpriteObj *target;
    s32 damage;
    s8 hitAction;

    for (slot = 0; slot < 6; slot++)
    {
        slotPart = (struct SpritePart *)gWorld->slots[slot];
        target = (struct SpriteObj *)((u8 *)slotPart + 8);
        if ((slotPart->mode & 6) == 4)
        {
            damage = hit_damage(((struct SpriteHead *)obj->ring)->unk102, ((struct SpriteHead *)target->ring)->unk104);
            if (obj->mode != 0)
                damage *= 2;
            if (((struct SpriteHead *)obj->ring)->unk12B == 9)
                damage = (damage > 0) ? damage + party_gear_bonus() : damage - party_gear_bonus();
            if (gWorld->flags.byte & 1)
                damage *= 2;
            if (((struct SpriteHead *)target->ring)->timerF6 <= damage)
            {
                ((struct SpriteHead *)target->ring)->timerF6 = 0;
                obj_stop((struct Actor *)target);
            }
            else
            {
                ((struct SpriteHead *)target->ring)->timerF6 -= damage;
            }
            number_popup(damage, target->unk38 / 0x100, target->unk3C / 0x100, target->unk40 / 0x100 + target->unkC5, 0, 0xB, 0);
            effect_spawn_at(0x17B, target->unk38 / 0x100, target->unk3C / 0x100, target->unk40 / 0x100, (struct Actor *)target);
            hitAction = ((struct SpriteHead *)target->ring)->unkE4[8];
            if (hitAction != -1)
                hitAction = 1;
            sprite_set_action(target, hitAction, 0, 0);
        }
    }
}

static inline void show_part_scaled(struct SpriteObj *obj, s32 index)
{
    struct SpritePart *part = (struct SpritePart *)gWorld->slots[index];
    struct SpriteObj *slotObj = (struct SpriteObj *)((u8 *)part + 8);
    s32 objSize;
    s32 slotSize;
    s32 scale;
    s32 ratio;
    s16 kind;

    if ((part->mode & 6) == 4)
    {
        objSize = ((struct SpriteHead *)obj->ring)->size108;
        slotSize = ((struct SpriteHead *)slotObj->ring)->size108;
        kind = *(s16 *)&((struct SpriteHead *)obj->ring)->unkEC;
        scale = (kind == -1) ? 0x78 : 0x8C;
        ratio = (scale * objSize) / slotSize;
        anim_bit100_step((struct AnimObj *)slotObj->ring, ratio);
        sprite_set_action(slotObj, 0, -1, 0);
    }
}

/*
 * Task state: plays action 3 with animation 0x2054 (0x2025 when bit 0 of
 * gWorld->unk2BE is clear) and spawns effect 0x1E0 on the object. Each of the six
 * parts in gWorld->part58 whose mode is 2 is scaled to the object's size (120%, or
 * 140% when the object's head->unkEC isn't -1; see show_part_scaled) and redrawn.
 * Then waits 30 frames in state_start_wait.
 */
void state_show_and_scale(struct SpriteTask *task)
{
    struct SpriteObj *obj = task->obj;
    s32 variant;
    s32 anim;
    s32 part;

    variant = gWorld->status.byte & 1;
    anim = 0x2054;
    if (variant == 0)
    {
        anim -= 0x2F;
    }
    sprite_set_action(obj, 3, anim, 0);
    ((struct SpriteRecordBits *)&((struct SpriteRecord *)obj->entry)->unk12)->mode = 0;
    effect_spawn_at(0x1E0, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, (struct Actor *)obj);
    /* parts 0-5, two at a time */
    for (part = 0; part <= 5; part += 2)
    {
        show_part_scaled(obj, part);
        show_part_scaled(obj, part + 1);
    }
    task->timer = 0x1E;
    task->next = state_start_wait;
}

/*
 * The object takes a random hit: 1-3 damage (doubled while gWorld->unkD bit 0 is set) comes off
 * its HP (head->timerF6, not below 0) and pops up as a number above it. It shows the hurt pose
 * and starts hopping back home (head->unkD8/unkDC) in 4 hops, this one a quarter of the way;
 * state_timed_motion makes the rest.
 */
void state_random_step(struct SpriteTask *task)
{
    struct SpriteObj *obj = task->obj;
    s32 damage;
    s32 hpLeft;
    s32 hopX;
    s32 hopY;
    s32 anim;
    s16 *hp;
    s32 three;
    s32 *homeX;
    s32 (*div)(s32, s32);

    sprite_sum_parts((struct Actor *)obj);
    damage = rand_below(3, mt19937_next()) + 1;
    if (gWorld->flags.byte & 1)
    {
        damage <<= 1;
    }
    hp = &((struct SpriteHead *)obj->ring)->timerF6;
    if (*hp <= damage)
    {
        hpLeft = 0;
    }
    else
    {
        hpLeft = (u16)*hp - damage;
    }
    *hp = hpLeft;
    number_popup(damage, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100 + obj->unkC5, 1, 0xB, 0);
    anim = gActionCodes[0][1][2];
    if ((1 & gWorld->status.byte) != 0)
    {
        anim++;
    }
    sprite_set_action(obj, 0, anim, 0);
    ((struct SpriteRecordBits *)&((struct SpriteRecord *)obj->entry)->unk12)->mode = 0;
    task->timer = 4;
    /* first hop: (home + 3 * position) / 4 */
    div = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    homeX = &((struct SpriteHead *)obj->ring)->unkD8;
    three = 3;
    hopX = div((*homeX + obj->unk38 * three) / 0x100, 4);
    hopY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((((struct SpriteHead *)obj->ring)->unkDC + obj->unk3C * three) / 0x100, 4);
    place_targets((struct Actor *)obj, hopX, hopY, 0, 0x100);
    set_step_and_offsets((struct Actor *)obj, 0x700, obj->unk40 / 0x100 + 0x18);
    task->timer--;
    task->next = state_start_motion;
}


/* Task state after state_random_step: once the current hop has landed, hop again 1/n of the way
   from the object's position (unk38/unk3C) back home (head->unkD8/unkDC), n being the hops left
   in task->timer, each hop peaking 0x14 above the current height. With no hops left it waits 20
   frames in state_wait_arrival. */
void state_timed_motion(struct SpriteTask *task)
{
    struct SpriteObj *obj = task->obj;
    s32 hopsLeft;
    s32 hopX;
    s32 hopY;
    if ((u8)step_motion((struct Actor *)obj) != 0)
    {
        return;
    }
    if ((s16)task->timer != 0)
    {
        hopsLeft = (s16)task->timer;
        /* (home + position * (n - 1)) / n, in whole pixels */
        hopX = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((((struct SpriteHead *)obj->ring)->unkD8 + obj->unk38 * (hopsLeft - 1)) / 0x100, hopsLeft);
        hopY = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((((struct SpriteHead *)obj->ring)->unkDC + obj->unk3C * (hopsLeft - 1)) / 0x100, hopsLeft);
        place_targets((struct Actor *)obj, hopX, hopY, 0, 0x100);
        set_step_and_offsets((struct Actor *)obj, 0x700, obj->unk40 / 0x100 + 0x14);
        task->timer--;
    }
    else
    {
        task->timer = 0x14;
        task->next = state_wait_arrival;
    }
}

/*
 * Task state after the last hop home (state_timed_motion). An object whose HP (head->timerF6) is 0
 * is knocked out: flags111 bit 0 is set, task_release_obj sends it away, gWorld->unk2C0 gets 1 in
 * its low two bits and, in bit 2, the inverse of bit 0 of head->unkEC, and the task waits in
 * state_wait_flag for the knock-out to finish. Otherwise it waits task->timer frames, puts the
 * object back in its idle pose (action 0) and goes on with state_set_flags_and_run.
 */
void state_wait_arrival(struct SpriteTask *task)
{
    struct SpriteObj *obj = task->obj;
    struct SpriteHead *head = (struct SpriteHead *)obj->ring;
    s32 hp = head->timerF6;
    struct SpriteState *world;
    u8 notOdd;

    if (hp == 0)
    {
        head->flags111 |= 1;
        task_create_list_4c(task_release_obj, obj);
        task->next = state_wait_flag;
        task->timer = hp;
        gWorld->figMode2C0.bits.mode = 1;
        world = (struct SpriteState *)gWorld;
        notOdd = ~((struct SpriteHead *)obj->ring)->unkEC & 1;
        ((struct SpriteBit2Bits *)&world->unk2C0)->bit2 = notOdd;
    }
    else
    {
        u16 framesLeft = task->timer;

        if ((s16)task->timer > 0)
        {
            task->timer = framesLeft - 1;
        }
        else
        {
            sprite_set_action(obj, 0, -1, 0);
            ((struct SpriteRecordBits *)&((struct SpriteRecord *)obj->entry)->unk12)->mode = 0;
            task->next = state_set_flags_and_run;
        }
    }
}

/* Steps the task's head animation, plays the pose's effect (0x166, or 0x15A when world flag bit 0 is
   clear), then waits 0x3C frames before the idle state. */
void state_draw_pose(struct SpriteTask *task)
{
    struct SpriteObj *obj = task->obj;
    s32 effectType;
    s32 flag;

    anim_bit200_step((struct AnimObj *)obj->ring, 0xC8);
    flag = gWorld->status.byte & 1;
    effectType = 0x166;
    if (flag == 0)
    {
        effectType -= 0xC;
    }
    effect_spawn_at(effectType, obj->unk38 / 0x100, obj->unk3C / 0x100, obj->unk40 / 0x100, (struct Actor *)obj);
    task->timer = 0x3C;
    task->next = state_start_idle;
}

/* Waits while the head's flag 1 is set; once it clears, the task moves on to state_set_flags_and_run. */
void state_wait_flag(struct SpriteTask *task)
{
    struct SpriteHead *head = (struct SpriteHead *)task->obj->ring;

    if (!(head->flags111 & 1))
    {
        task->next = state_set_flags_and_run;
    }
}

/* Starts a sprite task's motion: runs its object entry, queues owner_wait_entry, sets world
 * state 4 and flag 0x10 in gSys+0x888, then hands the task over to state_timed_motion. */
void state_start_motion(struct SpriteTask *task)
{
    run_obj_entry((u32)task);
    task_create_list_4c(owner_wait_entry, 0);
    gWorld->holdTimer = 4;
    gSys.oamHold = 1;
    task->next = state_timed_motion;
}

/* Starts the wait: runs the task's object entry, queues owner_wait_entry, sets the world state to 4 and
   flag 0x10 in the system byte, then hands the task to state_countdown_reset. */
void state_start_wait(struct SpriteTask *task)
{
    run_obj_entry((u32)task);
    task_create_list_4c(owner_wait_entry, 0);
    gWorld->holdTimer = 4;
    gSys.oamHold = 1;
    task->next = state_countdown_reset;
}

/* Moves the sprite onto its head position and starts its action-5 animation, flags the record's mode as 1,
 * then hands the task to state_countdown_start with a 20-tick timer. */
void state_set_anim_and_draw(struct SpriteTask *task)
{
    struct SpriteObj *obj = task->obj;
    struct SpriteHead *head;
    s32 x;
    s32 y;

    sprite_sum_parts((struct Actor *)obj);
    head = (struct SpriteHead *)obj->ring;
    x = head->unkD8 / 0x100;
    y = head->unkDC / 0x100;
    place_targets((struct Actor *)obj, x, y, 0, 0x100);
    set_step_and_offsets((struct Actor *)obj, 0x600, obj->unk40 / 0x100 + 0x20);
    sprite_set_action(obj, 5, 0, 0);
    ((struct SpriteRecordBits *)&((struct SpriteRecord *)obj->entry)->unk12)->mode = 1;
    task->timer = 0x14;
    task->next = state_countdown_start;
}

/* Runs part template `index`'s sequence list (its u16 list at +0x14): the first 0xFFFF-ended group is
 * skipped, each id of the second 0xFFFF-ended group is loaded with load_table_entries, and each id of
 * the last 0-ended group is made resident with ensure_code_entry. A 0 ends the list early. */
void run_sequence(s32 index)
{
    const struct PartTemplate *tpl = &gPartTemplates[index];
    u16 *list = tpl->sequence;
    u16 entry;

    if (list == 0)
    {
        return;
    }
    do
    {
        entry = *list;
        list++;
        if (entry == 0)
        {
            return;
        }
    } while (entry != 0xFFFF);
    entry = *list;
    list++;
    if (entry == 0)
    {
        return;
    }
    if (entry != 0xFFFF)
    {
        do
        {
            load_table_entries(entry);
            entry = *list;
            list++;
            if (entry == 0)
            {
                return;
            }
        } while (entry != 0xFFFF);
    }
    for (;;)
    {
        entry = *list;
        list++;
        if (entry == 0)
        {
            return;
        }
        ensure_code_entry(entry);
    }
}

/* Does nothing: the script command that calls it (case 1 in the slot script runner) has no effect here. */
void noop_callback_0808261C(void)
{
}

/* run_sequence for an object: the sequence list is at obj->seq6C, and its first entry is not read.
 * The second 0xFFFF-ended group's ids are loaded with load_table_entries, and the last 0-ended
 * group's ids are made resident with ensure_code_entry. A 0 ends the list early. */
void run_sequence_of_obj(struct SpriteObj *obj)
{
    u16 *base = *((u16 **)obj->unk6C);
    u16 *cursor = (u16 *)base + 1;
    u16 item;

    if (cursor == 0)
    {
        return;
    }
    item = base[1];
    cursor++;
    if (item == 0)
    {
        return;
    }
    if (item != 0xFFFF)
    {
        do
        {
            load_table_entries(item);
            item = *cursor;
            cursor++;
            if (item == 0)
            {
                return;
            }
        } while (item != 0xFFFF);
    }
    for (;;)
    {
        item = *cursor;
        cursor++;
        if (item == 0)
        {
            return;
        }
        ensure_code_entry(item);
    }
}

/* Walks the object's sequence list (obj->seq6C points at a list of 16-bit ids, 0 ends the list).
   The ids before a 0xFFFF marker are passed to load_table_entries; the ids after it to
   ensure_code_entry. Returns at the 0 that ends the list. */
void run_sequence_of_obj_b(struct SpriteObj *obj)
{
    u16 *cursor = *((u16 **)obj->unk6C);
    u16 id;

    if (cursor == 0)
    {
        return;
    }
    id = *cursor;
    cursor++;
    if (id == 0)
    {
        return;
    }
    if (id != 0xFFFF)
    {
        do
        {
            load_table_entries(id);
            id = *cursor;
            cursor++;
            if (id == 0)
            {
                return;
            }
        } while (id != 0xFFFF);
    }
    for (;;)
    {
        id = *cursor;
        cursor++;
        if (id == 0)
        {
            return;
        }
        ensure_code_entry(id);
    }
}

/* Empty hook: the game calls it at points where a step could go but none is needed. */
void noop_stub_080826AC(void)
{
}

/* Makes the five fixed sprite codes used by the labels resident (ensure_code_entry loads each one
 * unless it is already in memory). */
void draw_fixed_labels(void)
{
    ensure_code_entry(0x2027);
    ensure_code_entry(0x2046);
    ensure_code_entry(0x2056);
    ensure_code_entry(0x2075);
    ensure_code_entry(0x2089);
}

/*
 * Loads the sprite resources the current world needs: its effect table group
 * and its map-wide preload list. The list holds groups of resource tables
 * (ended by PRELOAD_GROUPS_END), then single resource ids (ended by PRELOAD_LIST_END).
 */
void sprite_load_tables(u32 index)
{
    u32 effectIndex;
    u16 *preload;
    u16 resId;

    effectIndex = ((u8 *)gWorld->curEntry)[2];
    ensure_code_entry(effectIndex + 0x4188);
    effectIndex = gWorld->item349;
    load_table_entries(gEffectCodeTable[effectIndex]);
    load_table_entries(gEffectCodeTable[effectIndex]);
    preload = gSpriteLoadList;
    if (preload == 0)
    {
        return;
    }
    resId = *preload;
    preload++;
    if (resId == PRELOAD_LIST_END)
    {
        return;
    }
    if (resId != PRELOAD_GROUPS_END)
    {
        do
        {
            load_table_entries(resId);
            resId = *preload;
            preload++;
            if (resId == PRELOAD_LIST_END)
            {
                return;
            }
        } while (resId != PRELOAD_GROUPS_END);
    }
    for (;;)
    {
        resId = *preload;
        preload++;
        if (resId == PRELOAD_LIST_END)
        {
            return;
        }
        ensure_code_entry(resId);
    }
}

/* Runs the script of battle slot `slot` (0-5): when the slot's part is in play (mode 1 or 2) and has a
 * script, loads the table entries that the script's second word names. Does nothing until the entry list exists. */
void run_slot_script(s32 slot)
{
    struct SpritePart *part;

    if (gWorld->list1F4 == 0)
    {
        return;
    }
    if (slot < 0)
    {
        return;
    }
    if (slot > 5)
    {
        return;
    }
    part = (struct SpritePart *)gWorld->slots[slot];
    if (((struct SpriteRecordBits *)&part->mode)->mode == 2
        || ((struct SpriteRecordBits *)&part->mode)->mode == 1)
    {
        if ((u16 *)part->table != 0)
        {
            load_table_entries(((u16 *)part->table)[1]);
        }
    }
}

/* Resumes the world's paused task (set_flags_2_3 sets its active and ran-this-frame bits), then
 * switches this task to world_begin_scene and runs it in the same frame. */
void state_set_flags_and_run(struct SpriteTask *task)
{
    set_flags_2_3((void *)gWorld->cur);
    task->next = (TaskFunc)world_begin_scene;
    task->next(task);
}

/* Task state: waits while the world is busy (is_state_busy). Once it is free, rebuilds the free list
   (set_free_list_head), reloads the active sprite tables, and moves the task on to task_state_machine. */
void state_wait_idle(struct SpriteTask *task)
{
    if (!(u8)is_state_busy())
    {
        set_free_list_head();
        sprite_load_active_tables();
        task->next = (TaskFunc)task_state_machine;
    }
}

/* When bit 5 of the world's mode byte (unk2BF) is set, clears it, sets flag 2 on the world's object (unk244),
   and moves the task on to state_wait_idle, which runs at once. */
void state_clear_mode_bit(struct SpriteTask *task)
{
    if (gWorld->flags2BF.byte & 0x20)
    {
        gWorld->flags2BF.bits.bit5 = 0;
        set_flag_2_2((void *)gWorld->cur);
        task->next = state_wait_idle;
        task->next(task);
    }
}

/* Once the world is free (is_state_busy() is 0), frees the block of the
 * world's current object, replaces that object with a new sprite 0x2091,
 * stores it in the world and puts the task back on the free list. */
void state_spawn_object(struct SpriteTask *task)
{
    u32 busy = (u8)is_state_busy();

    if (busy == 0)
    {
        u8 *node = (u8 *)gWorld->scene;

        release_block(*(void **)(*(u8 **)(node + 0x48) + 8));
        node = (u8 *)create_obj_de4(0, 0x2091, 0, -1, -1, -1, -1);
        obj_load_record((struct RecObj *)node, 0, -1, (void (*)(void *, s32))0, busy);
        ((struct SpriteState *)gWorld)->unk0 = node;
        task->next = (TaskFunc)task_free_blocks;
    }
}

/* Task state: once nothing is busy, spawns eight 0x2084 objects into gWorld->unk200, creates the
   scene object from resource 0x7000 (loading its record) as gWorld->unk0, and goes on to
   state_spawn_object, which swaps it for 0x2091. */
void state_fill_table_and_spawn(struct SpriteTask *task)
{
    s32 i;
    u8 *sceneObj;

    if (!(u8)is_state_busy())
    {
        for (i = 0; i < 8; i++)
        {
            ((struct SpriteState *)gWorld)->partsByUnit[i] = (struct SpriteObj *)spawn_obj_by_id(0x2084, 0, 2, 1);
        }
        sceneObj = (u8 *)create_obj_de4(0, 0x7000, 0, -1, -1, -1, -1);
        obj_load_record((struct RecObj *)sceneObj, 0, -1, (void (*)(void *, s32))0, 0);
        ((struct SpriteState *)gWorld)->unk0 = sceneObj;
        task->next = state_spawn_object;
    }
}

/* Runs the task's runner handler. While the handler stays set the task stays on this step; once it
 * clears, the task moves on to task_run_parts. */
void state_run_handler(struct SpriteTask *task)
{
    struct SpriteRunner *runner = task->runner;

    if (runner->handler != 0)
    {
        runner->handler(runner);
        if (runner->handler != 0)
        {
            return;
        }
    }
    task->next = (TaskFunc)task_run_parts;
}

/* Starts the idle phase of a sprite task: runs the common object setup, queues
   owner_wait_entry, sets the world counter to 4, sets bit 0x10 of the sys flags
   (gSys[0x888]), then moves the task on to the countdown state. */
void state_start_idle(struct SpriteTask *task)
{
    run_obj_entry((u32)task);
    task_create_list_4c(owner_wait_entry, 0);
    gWorld->holdTimer = 4;
    gSys.oamHold = 1;
    task->next = state_countdown_next;
}

/* Counts the task's timer down one frame at a time. When it runs out, resets the object's
   sprite action and its record mode, then moves on to state_set_flags_and_run. */
void state_countdown_reset(struct SpriteTask *task)
{
    struct SpriteObj *obj = task->obj;
    u16 t = task->timer;

    if ((s16)task->timer > 0)
    {
        task->timer = t - 1;
    }
    else
    {
        sprite_set_action(obj, 0, -1, 0);
        ((struct SpriteRecordBits *)&((struct SpriteRecord *)obj->entry)->unk12)->mode = 0;
        task->next = state_set_flags_and_run;
    }
}

/* Counts the task's timer down by one (it stops at 1), runs the object entry, queues
   owner_wait_entry, sets the world state to 4 and flag 0x10 in the system byte, then
   moves the task on to state_move_then_check. */
void state_countdown_start(struct SpriteTask *task)
{
    if ((s16)task->timer > 1)
        task->timer--;
    else
        task->timer = 1;
    ((void (*)(void))run_obj_entry)();
    task_create_list_4c(owner_wait_entry, 0);
    gWorld->holdTimer = 4;
    gSys.oamHold = 1;
    task->next = state_move_then_check;
}

/* Counts the task's timer down one frame; once it has run out, the task moves on to state_set_flags_and_run. */
void state_countdown_next(struct SpriteTask *task)
{
    u16 timer = task->timer;

    if ((s16)task->timer > 0)
    {
        task->timer = timer - 1;
    }
    else
    {
        task->next = state_set_flags_and_run;
    }
}

/* Moving state: steps the sprite's motion, counts the task timer down and, when it runs out, moves
 * the sprite's slots toward their targets. Once the object has reached its end height (unk40 >= unk18)
 * it plays action 6, marks its record, and hands over to state_move_then_image. */
void state_move_then_check(struct SpriteTask *task)
{
    struct SpriteObj *obj = task->obj;

    step_motion((struct Actor *)obj);
    {
        u16 timer = task->timer;

        if ((s16)task->timer > 0)
        {
            s32 remaining = timer - 1;

            task->timer = remaining;
            if ((u16)remaining == 0)
            {
                move_slots_toward(obj);
            }
        }
    }
    if (obj->unk40 >= obj->unk18)
    {
        sprite_set_action(obj, 6, 0, 0);
        ((struct SpriteRecordBits *)&((struct SpriteRecord *)obj->entry)->unk12)->mode = 1;
        task->next = state_move_then_image;
    }
}

/* Task state: counts the task's timer down, and when it runs out moves the slots toward the object. Each
 * frame it steps the object's motion; once the motion is done it plays action 8 and moves on to
 * state_move_then_check_bit3. */
void state_move_then_image(struct SpriteTask *task)
{
    struct SpriteObj *obj = task->obj;
    u16 timer = task->timer;

    if ((s16)task->timer > 0)
    {
        s32 remaining = timer - 1;

        task->timer = remaining;
        if ((u16)remaining == 0)
        {
            move_slots_toward(obj);
        }
    }
    if (!(u8)step_motion((struct Actor *)obj))
    {
        sprite_set_action(obj, 8, 0, 0);
        task->next = state_move_then_check_bit3;
    }
}

/* Counts the task's timer down while it is above 0; when it reaches 0 the slots move toward their target. Once bit 3
 * of the record's flags is set, it stops the action, clears the record's mode and hands over to state_wait_mode_bit1. */
void state_move_then_check_bit3(struct SpriteTask *task)
{
    struct SpriteObj *obj = task->obj;
    u16 timer = task->timer;

    if ((s16)task->timer > 0)
    {
        s32 left = timer - 1;

        task->timer = left;
        if ((u16)left == 0)
        {
            move_slots_toward(obj);
        }
    }
    if (((struct SpriteRecord *)obj->entry)->unk12 & 8)
    {
        sprite_set_action(obj, 0, 0, 0);
        ((struct SpriteRecordBits *)&((struct SpriteRecord *)obj->entry)->unk12)->mode = 0;
        task->next = state_wait_mode_bit1;
    }
}

/* Counts the task's timer down; when it reaches 0 the slots move toward their target. After the timer
 * has run out, it clears the world's bit 1 (unkB & 2) if that is set, and otherwise hands over to
 * state_set_flags_and_run. */
void state_wait_mode_bit1(struct SpriteTask *task)
{
    struct SpriteObj *obj = task->obj;
    u16 t = task->timer;

    if ((s16)task->timer > 0)
    {
        s32 left = t - 1;

        task->timer = left;
        if ((u16)left == 0)
        {
            move_slots_toward(obj);
        }
    }
    else if (gWorld->flags0B.byte & 2)
    {
        gWorld->flags0B.bits.bit1 = 0;
    }
    else
    {
        task->next = state_set_flags_and_run;
    }
}

/* Creates the sprite objects the object pools hand out and takes each one off the active list, so it
 * waits there until it is used: 8 parts of 0x130 bytes at gWorkBuf + 4 (their sprite at +0 and +0xC),
 * 8 fixed PoolObj slots at gWorkBuf + 0x980 and 16 spawn slots at gWorkBuf + 0x1000 (their sprite at +8). */
void init_sprite_pools(void)
{
    u8 *partPool;
    u8 *slotPool;
    s32 i;

    partPool = gWorkBuf + 4;
    for (i = 0; i < 8; i++)
    {
        u8 *sprite = (u8 *)create_obj_de4(0, -1, 1, -1, -1, -1, -1);
        sprite[0x29] |= 0x10;
        *(u8 **)(partPool + i * 0x130) = sprite;
        *(u8 **)(partPool + i * 0x130 + 0xC) = sprite;
        list_remove_active((struct PartObj *)sprite);
    }
    slotPool = gWorkBuf + 0x980;
    for (i = 0; i < 8; i++)
    {
        u8 *sprite = (u8 *)create_obj_de4(0, -1, 1, -1, -1, -1, -1);
        *(u8 **)(slotPool + i * 0xD0 + 8) = sprite;
        list_remove_active((struct PartObj *)sprite);
    }
    slotPool = gWorkBuf + 0x1000;
    for (i = 0; i < 16; i++)
    {
        u8 *sprite = (u8 *)create_obj_de4(0, -1, 1, -1, -1, -1, -1);
        *(u8 **)(slotPool + i * 0xD0 + 8) = sprite;
        list_remove_active((struct PartObj *)sprite);
    }
}

/*
 * Once a frame: while the screen fader runs, copies the OBJ palettes it changed
 * into gUnk_02000280 (the OBJ palette shadow), then handles the top tile upload
 * (starts its decompression, or copies the unpacked tiles to VRAM and pops it),
 * and sets unpackBusy while gUnk_03000C88 still holds decompression jobs.
 */
void refresh_sprite_display(void)
{
    u32 dirty;
    u8 *palDst;
    u8 *palSrc;
    u16 *palMask;
    struct Sys *sys;
    struct DispEntry *upload;
    s32 state;
    s32 mode;
    s32 i;

    if ((u8)sub_obj_running((void *)gWorld->menu248) != 0)
    {
        sys = &gSys;
        palMask = (u16 *)&sys->palMask;
        dirty = palMask[1];          /* OBJ half of the palette mask */
        dirty &= sys->objPalDirty;        /* OBJ palettes enabled */
        dirty &= gWorld->flags12;
        palDst = gUnk_02000280;
        /* the fader's working palette: BG at +0, OBJ at +0x200 */
        palSrc = *(u8 **)((u8 *)((void *)gWorld->menu248) + 0x1C) + 0x200;
        if (dirty != 0)
        {
            do
            {
                if ((dirty & 1) != 0)
                {
                    MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy)(palDst, palSrc, 0x20);
                }
                dirty >>= 1;
                palDst += 0x20;
                palSrc += 0x20;
            } while (dirty != 0);
        }
    }
    gWorld->flags12 = 0;
    upload = gWorld->uploadTop;
    if (upload != 0)
    {
        state = upload->unpackState;
        if (state != 0)
        {
            if (state == 1)
            {
                table_register((struct UnpackJob *)((u8 *)upload + 8));
            }
        }
        else
        {
            mode = (((u32)*(u8 *)upload) << 30) >> 30;
            switch (mode)
            {
            case UPLOAD_CPU:
                MEM_ROUTINE(void (*)(u8 *, u32, s32), iwram_copy)((u8 *)upload->unpackBuf + upload->srcOffset, upload->dstAddr, (((s16)upload->tileInfo) >> 2) << 5);
                break;
            case UPLOAD_DMA: /* at the next VBlank */
                dma_copy_or_queue((u8 *)upload->unpackBuf + upload->srcOffset, (void *)upload->dstAddr, (((s16)upload->tileInfo) >> 2) << 5, 0x20, state);
                break;
            case UPLOAD_NONE:
                break;
            }
            if (upload == (struct DispEntry *)(gWorkBuf + 0x3668))
            {
                gWorld->uploadTop = 0;
            }
            else
            {
                gWorld->uploadTop = gWorld->uploadTop - 1;
            }
        }
    }
    gWorld->flags0B.bits.unpackBusy = 0;
    for (i = 0; i < 0x20; i++)
    {
        if (gUnk_03000C88[i] != 0)
        {
            gWorld->flags0B.bits.unpackBusy = 1;
            break;
        }
    }
}

/* Preloads the resources of a 0-terminated u16 list: first group codes (each a counted list of
 * resource ids, load_table_value) up to PRELOAD_GROUPS_END, then single resource ids. Every id that
 * isn't 0 and whose bank preloads goes through lookup_or_alloc_14b8. */
void unknown_code_08082f54(u16 *list)
{
    s32 count;
    s32 stop;
    s32 none;
    u32 mask;
    u32 bank;
    u16 *group;
    u16 code;
    u16 id;

    if (list == 0)
    {
        return;
    }
    code = *list;
    list++;
    if (code == 0)
    {
        return;
    }
    if (code != PRELOAD_GROUPS_END)
    {
        none = -1;
        stop = PRELOAD_GROUPS_END;
        do
        {
            group = (u16 *)load_table_value(&count, code);
            count--;
            while (count != none)
            {
                id = group[count];
                if (id != 0)
                {
                    mask = RES_BANK_MASK;
                    bank = mask & id;

                    if (RES_BANK_PRELOADS(bank))
                    {
                        lookup_or_alloc_14b8(0, id, -1, 1);
                    }
                }
                count--;
            }
            code = *list;
            list++;
            if (code == 0)
            {
                return;
            }
        } while (code != stop);
    }
    for (;;)
    {
        id = *list;
        list++;
        if (id == 0)
        {
            return;
        }
        {
            mask = RES_BANK_MASK;
            bank = mask & id;

            if (RES_BANK_PRELOADS(bank))
            {
                lookup_or_alloc_14b8(0, id, -1, 1);
            }
        }
    }
}

/* Pushes a tile upload onto the stack at gWorkBuf + 0x3668 (gWorld->uploadTop): `packed` is
   decompressed into `unpackBuf` (0: gWorld->defaultUnpackBuf; with UPLOAD_NONE straight into
   `dst`), then copied from srcOffset on to `dst` with copy mode `mode`. `size` is the size in
   bytes, or negative to take it from the packed data's header. */
void queue_display_entry(u32 mode, void *packed, void *dst, u32 size, u32 unpackBuf, u32 srcOffset)
{
    struct DispEntry **top;
    struct DispEntry *next;
    struct DispEntry *ent;
    u32 tiles;
    u32 sizeBits;
    u16 tileInfo;

    top = &gWorld->uploadTop;
    next = *top;
    if (next != 0)
    {
        next = next + 1;
    }
    else
    {
        next = (struct DispEntry *)(gWorkBuf + 0x3668);
    }
    *top = next;
    ent = gWorld->uploadTop;
    ((struct DispKindBits *)ent)->kind = mode;
    ent->dstAddr = (u32)dst;
    ent->srcOffset = srcOffset;
    if ((s32)size < 0)
    {
        tiles = read_varlen_plus1(packed) >> 5;
    }
    else
    {
        tiles = size >> 5;
    }
    /* size in 0x20-byte tiles goes in bits 2-15, next to the copy mode */
    sizeBits = tiles << 2;
    tileInfo = (ent->tileInfo & 3) | sizeBits;
    ent->tileInfo = tileInfo;
    ent->packedSrc = packed;
    if (mode != UPLOAD_NONE)
    {
        if (unpackBuf == 0)
        {
            ent->unpackBuf = ((struct SpriteState *)gWorld)->defaultUnpackBuf;
        }
        else
        {
            ent->unpackBuf = unpackBuf;
        }
    }
    else
    {
        ent->unpackBuf = (u32)dst;
    }
    ent->unpackState = 1; /* to submit */
}

/* Loads the id table for a code and makes sure each non-zero id has a block in the entry list at
   gWorkBuf + 0x3660 (the list grows downwards). Ids already in the list are skipped; a new one is
   looked up or loaded with lookup_or_alloc_13b4 and stored with its block, when the block is valid. */
void load_table_entries(u16 code)
{
    s32 index;
    u16 *table;

    table = (u16 *)load_table_value(&index, (u16)code);
    index--;
    while (index != -1)
    {
        u32 key = table[index];

        if (key != 0)
        {
            struct ListEntry *entry = (struct ListEntry *)(gWorkBuf + 0x3660);

            while (entry->unk0 != 0)
            {
                if (entry->unk0 == key)
                {
                    goto next;
                }
                entry--;
            }
            {
                u32 block = (u32)lookup_or_alloc_13b4(0, key, -1, 0);

                if (block != 0)
                {
                    if (block <= 0x07FFFFFF)
                    {
                        entry->unk0 = key;
                        entry->block = (void *)block;
                    }
                }
            }
        }
    next:
        index--;
    }
}

/* Loads the table for code (load_table_value) backwards: every non-zero id whose top four bits
   (kind) are not 2, 0xB, 4 or 7 is loaded with lookup_or_alloc_14b8. */
void load_table_entries_typed(u16 code)
{
    s32 count;
    u16 *table;

    table = (u16 *)load_table_value(&count, (u16)code);
    count--;
    while (count != -1)
    {
        u32 item = table[count];

        if (item != 0)
        {
            u32 kind = item & RES_BANK_MASK;

            if (RES_BANK_PRELOADS(kind))
            {
                lookup_or_alloc_14b8(0, item, -1, 1);
            }
        }
        count--;
    }
}

/* Releases every loaded block in the list at gWorld->list1F4 and clears its entries. The list grows
   downwards in memory and ends at the first entry with a 0 code, which is left alone. */
void clear_list_entries(void)
{
    struct ListEntry *entry = gWorld->list1F4;

    if (entry != 0 && entry->unk0 != 0)
    {
        do
        {
            if (entry->block != 0)
            {
                release_block(entry->block);
            }
            entry->unk0 = 0;
            entry->block = 0;
            entry--;
        } while (entry->unk0 != 0);
    }
}

/* Always returns 1 (true): a callback that always says yes. */
s32 unknown_code_0808320c(void)
{
    return 1;
}

/* Releases the loaded block of code id `code` and removes its entry from the list at gWorld->list1F4
   (see set_free_list_head), moving the entries after it down to close the gap. Returns 1 if the code
   was in the list, else 0. */
s32 list_remove_key(u32 code)
{
    struct ListEntry *entry;
    struct ListEntry *head = gWorld->list1F4;

    if (head != 0)
    {
        entry = head;
        while (entry->unk0 != 0)
        {
            if (entry->unk0 == code)
            {
                struct ListEntry *prev;

                release_block(entry->block);
                while (entry->unk0 != 0)
                {
                    prev = entry - 1;
                    entry->unk0 = prev->unk0;
                    entry->block = prev->block;
                    entry = prev;
                }
                return 1;
            }
            entry--;
        }
    }
    return 0;
}

/* Points gWorld->list1F4 at the first free entry (unk0 == 0) of the loaded-block list, which grows
   down from gWorkBuf + 0x3660. Returns 1 and leaves the head alone when gWorld->unkB has bit 0x10. */
s32 set_free_list_head(void)
{
    struct ListEntry *freeEntry;

    if (gWorld->flags0B.byte & 0x10)
    {
        return 1;
    }
    freeEntry = (struct ListEntry *)(gWorkBuf + 0x3660);
    while (freeEntry->unk0 != 0)
    {
        freeEntry--;
    }
    gWorld->list1F4 = freeEntry;
    return 0;
}

/* Loads the resource behind a code id unless it is 0 or belongs to one of the banks
   0x2000, 0xB000, 0x4000 and 0x7000, which are not preloaded that way. */
void alloc_code_entry(u32 code)
{
    if (code != 0)
    {
        u32 kind = code & RES_BANK_MASK;

        if (RES_BANK_PRELOADS(kind))
        {
            lookup_or_alloc_14b8(0, code, -1, 1);
        }
    }
}

/* Makes sure a code's id is in the list of loaded blocks at gWorkBuf + 0x3660 (the list grows downwards,
   and a 0 id ends it). If it isn't there yet, its block is looked up or loaded with lookup_or_alloc_13b4
   and added to the list, when the block is valid. */
void ensure_code_entry(u32 key)
{
    struct ListEntry *entry;

    if (key != 0)
    {
        entry = (struct ListEntry *)(gWorkBuf + 0x3660);
        while (entry->unk0 != 0)
        {
            if (entry->unk0 == key)
            {
                return;
            }
            entry--;
        }
        {
            u32 block = (u32)lookup_or_alloc_13b4(0, key, -1, 0);

            if (block != 0)
            {
                if (block <= 0x07FFFFFF)
                {
                    entry->unk0 = key;
                    entry->block = (void *)block;
                }
            }
        }
    }
}

/* Returns 1 while the world still has decompression jobs queued (unpackBusy, bit 4 of unkB), else 0. */
u32 is_state_busy(void)
{
    struct SpriteState *state = (struct SpriteState *)gWorld;

    if (state->flags0B & 0x10)
    {
        return 1;
    }
    return 0;
}

/* If the object's target position has moved since the last sync, sets its impulse to the step from the
   last position to the target (in 16-bit units), then makes the target the new last position. */
void sync_obj_impulse(struct MapObj *obj)
{
    u32 target = *(u32 *)&obj->unk778;

    if (target != *(u32 *)&obj->lastX)
    {
        s32 dx = (s16)(obj->unk778 - *(u16 *)&obj->lastX);
        s32 dy = (s16)(obj->unk77A - *(u16 *)&obj->lastY);

        map_obj_set_impulse((struct MapLoaderObj *)obj, dx, dy);
        obj->lastX = obj->unk778;
        obj->lastY = obj->unk77A;
    }
}

struct ScreenEntry
{
    u16 x;
    u16 y;
    u8 filler4[0xE - 4];
    u16 unkE;
};

struct ScreenCamera
{
    u8 filler0[0x774];
    u16 unk774;
    u16 unk776;
};

/* Writes obj's position into its screen entry: the position in pixels, less the camera's scroll.
   Unless obj's flags79 bit 2 is set, it also sets the entry's draw order from its height, 0x1F0 minus
   its Y plus the two offset bytes (unk74, unk75), never below 0. */
void write_screen_entry(struct ScreenCamera *camera, struct SpriteObj *obj)
{
    struct ScreenEntry *entry;
    s32 px;
    s32 py;
    s32 pz;
    s32 screenY;
    s32 order;
    s32 base;

    entry = (struct ScreenEntry *)obj->entry;
    if (entry == 0)
    {
        return;
    }
    px = obj->unk38 / 0x100;
    py = obj->unk3C / 0x100;
    pz = obj->unk40 / 0x100;
    screenY = py - pz;
    entry->x = px - camera->unk774;
    entry->y = screenY - camera->unk776;
    if ((obj->flags79 & 4) == 0)
    {
        base = 0x1F0;
        order = (s8)obj->unk74 + base - py + (s8)obj->unk75;
        if (order < 0)
        {
            entry->unkE = 0;
        }
        else
        {
            entry->unkE = order;
        }
    }
}

/* Adds the camera's scroll (its s16 fields at +0x774 and +0x776) to the screen position *x, *y. */
void offset_pair_by_camera(u8 *camera, s32 *x, s32 *y)
{
    *x += *(s16 *)(camera + 0x774);
    *y += *(s16 *)(camera + 0x776);
}

/* Moves the words' x and y back by the camera's last position and adds 0x1F0 to the height (z). */
void offset_words_by_camera(struct MapObj *camera, s32 *x, s32 *y, s32 *z, u32 e)
{
    *x -= camera->lastX;
    *y -= camera->lastY;
    *z += 0x1F0;
}

/* Moves the screen position (*a, *b) by the camera offset at +0x774/+0x776. *b first has *d subtracted,
   and *d is then set to 0x1F0 minus the old *b. */
void offset_three_words(u8 *camera, s32 *a, s32 *b, s32 *d, u32 hide)
{
    s32 x = *a;
    s32 oldY = *b;
    s32 y = oldY - *d;

    x -= *(s16 *)(camera + 0x774);
    *a = x;
    y -= *(s16 *)(camera + 0x776);
    *b = y;
    *d = 0x1F0 - oldY;
}

/* Writes an entry's screen position from the world x, y and z, like write_entry_offsets, but with z itself
 * (not y minus z) as the base of entry[7]: x and y are moved back by the camera offset (+0x774, +0x776),
 * and entry[7] gets z + 0x1F0. */
void write_entry_offsets_fixed(u8 *camera, u16 *entry, s32 x, s32 y, s32 z)
{
    entry[0] = x - *(u16 *)(camera + 0x774);
    entry[1] = y - *(u16 *)(camera + 0x776);
    entry[7] = z + 0x1F0;
}

/* Writes an entry's screen position from the world x, y and z: x and y are moved back by the camera
   offset (+0x774, +0x776), y is taken relative to z, and entry[7] gets 0x1F0 minus y. */
void write_entry_offsets(u8 *camera, u16 *entry, u32 x, u32 y, u32 z, u32 f)
{
    s32 relY = y - z;

    entry[0] = x - *(u16 *)(camera + 0x774);
    entry[1] = relY - *(u16 *)(camera + 0x776);
    entry[7] = 0x1F0 - y;
}

/* Moves the object's target point by (dx, dy). */
void add_obj_target_offset(struct MapObj *obj, s32 dx, s32 dy)
{
    obj->unk778 += dx;
    obj->unk77A += dy;
}

/* Sets the position obj is moving toward (targetX/targetY). */
void set_obj_target(struct MapObj *obj, s32 x, s32 y)
{
    obj->unk778 = x;
    obj->unk77A = y;
}

/* Returns the Y position the object had at the previous frame. */
s32 obj_last_y(struct MapObj *obj)
{
    return obj->lastY;
}

/* Returns the X position the object had at the previous frame. */
s32 obj_last_x(struct MapObj *obj)
{
    return obj->lastX;
}

/* Destroys a map object: resets its descriptor to gMapObjDescriptor, then tears it down (map_loader_map_obj_destroy) under the given task kind. */
void destroy_map_obj(struct MapObj *obj, u32 kind)
{
    obj->posH = (u32)gMapObjDescriptor;
    map_loader_map_obj_destroy((struct MapLoaderObj *)obj, kind);
}
struct MapLoaderObj;
struct MapLoaderObj *obj_setup_map_object(struct MapLoaderObj *obj, s32 kind, u8 *data, s32 selector, s32 x, s32 y, void *spriteCtx);

/* Sets up a map object at (x, y) through obj_setup_map_object, points it at the shared map object
 * descriptor, and clears its four 16-bit fields at 0x774..0x77A. */
struct PartObj *create_map_object(struct PartObj *obj, u8 prio, u32 arg, u8 cfg, s16 x, s16 y, u32 ptr)
{
    obj_setup_map_object((struct MapLoaderObj *)obj, prio, (u8 *)arg, cfg, x, y, (void *)ptr);
    obj->descriptor = gMapObjDescriptor;
    obj->unk778 = 0;
    obj->unk774 = 0;
    obj->unk77A = 0;
    obj->unk776 = 0;
    return obj;
}

/* Like create_map_object at (0, 0): sets up a map object, points it at the shared map object
   descriptor and clears its four 16-bit fields at 0x774..0x77A. */
struct PartObj *map_object_init_default(struct PartObj *obj, u8 prio, u32 arg, u8 cfg, u32 ptr)
{
    obj_setup_map_object((struct MapLoaderObj *)obj, prio, (u8 *)arg, cfg, 0, 0, (void *)ptr);
    obj->descriptor = gMapObjDescriptor;
    obj->unk778 = 0;
    obj->unk774 = 0;
    obj->unk77A = 0;
    obj->unk776 = 0;
    return obj;
}

struct ImgEntry
{
    u16 image;
    u8 filler2[6];
    s8 mode8;
};

struct SpriteBlock
{
    u8 filler0[0x1C];
    u8 flags;
};

/* An actor's part (Actor.part, struct ActorPart) as the pose code reads it: the parts are chained
   through next, and each part's sprite record sits at 0x10 (its body's sprite). */
struct PosePart
{
    struct PosePart *next;
    u8 filler04[0x10 - 0x04];
    struct SpriteRec *part;
    u8 filler14[0x38 - 0x14];
    struct SpriteObj *children;
    u8 filler3C[0xE4 - 0x3C];
    struct ImgEntry *imgEntry;
    u8 fillerE8[0xEC - 0xE8];
    s16 anim;
    u8 fillerEE[0xF0 - 0xEE];
    struct SpriteBlock *block;
    u8 fillerF4[0xF6 - 0xF4];
    s16 speed;
    s16 size;
    u8 fillerFA[0x11E - 0xFA];
    u16 flags;
};

struct ModeBits76
{
    u8 b0 : 1;
    u8 state : 2;
    u8 hold : 3;
    u8 hi : 2;
};


static inline void sprite_update_part(struct SpriteRec *p, s32 mode, u32 flags, s32 flip, s32 bit4, s32 anim)
{
    u16 img = p->partImage;
    obj_load_record((struct RecObj *)p, mode, flags, (void (*)(void *, s32))0, 0);
    p->partImage = img;
    ((struct PoseBits12 *)&p->bits12)->b3 = 0;
    ((struct PoseBits11 *)&p->flags11)->bit6 = flip;
    sprite_entry_update((struct SpriteEnt *)p);
    p->anim20 = anim;
    ((struct PoseBits12 *)&p->bits12)->b4 = bit4;
}

/* Sets the action of obj: mode and image (negative or 0 means the defaults of the ring head or
 * the pose). For a ring head in state 2 the bros' images are swapped for their alternatives,
 * and when both bros are active the partner's part is loaded with the matching image too. In
 * state 4 the mode comes from the head's image entry. Then the image is loaded and the part of
 * obj, or of every member of its ring, is updated. */
void sprite_set_action(struct SpriteObj *obj, s32 mode, s32 image, s32 flags)
{
    struct SpriteRec *part;
    struct PosePart *node;
    struct PosePart *scan;
    struct SpriteObj *child;
    s32 poseAnim;
    s32 defImage;
    s32 defMode;
    s32 bit4;
    s32 flip;
    s32 headImage;
    s32 altA;
    s32 altB;
    s32 state;
    struct PosePart *ring;

    if (obj->flags76 & 0x38) {
        if (((struct PosePart *)obj->ring)->anim < 0) {
            return;
        }
    }

    part = (struct SpriteRec *)obj->entry;
    poseAnim = (s8)part->anim20;
    defImage = part->recImage | ((((u32)part->palette1E << 28) >> 16) + 0x1000);
    defMode = obj->defMode;
    bit4 = 0;
    flip = ((u32)part->flags11 << 25) >> 31;
    if ((struct PosePart *)obj->ring == 0 || obj != (struct SpriteObj *)((u8 *)obj->ring + 8)) {
        headImage = 0;
    } else {
        headImage = ((struct PosePart *)obj->ring)->imgEntry->image;
        if (headImage == 0) {
            scan = ((struct PosePart *)obj->ring)->next;
            while (!(scan->block->flags & 0x80)) {
                scan = scan->next;
            }
            headImage = scan->imgEntry->image;
        }
    }

    if (image < 0) {
        image = headImage;
    }
    if (image == 0) {
        image = defImage;
    }
    if (mode < 0) {
        mode = defMode;
    }

    if (obj == (struct SpriteObj *)((u8 *)obj->ring + 8)) {
        state = obj->flags76 & 6;
        if (state == 2) {
            s16 anim;

            /* Looks up the ring head and its first child; both are set again before the ring
             * walk below, so this leaves no code. */
            if ((struct PosePart *)obj->ring != 0) {
                node = (struct PosePart *)obj->ring;
                child = node->children;
            } else {
                node = 0;
                child = 0;
            }
            anim = ((struct PosePart *)obj->ring)->anim;
            if (anim == -1) {
                altA = 0x2029;
                altB = 0x2028;
            } else if (anim == -2) {
                altA = 0x2058;
                altB = 0x2057;
            }
            if (image == headImage) {
                if (mode == 0) {
                    if (((struct PosePart *)obj->ring)->flags & 0x200) {
                        image = altA;
                    } else if (((struct PosePart *)obj->ring)->flags & 0x100) {
                        image = altB;
                    }
                }
                if (image == headImage) {
                    if (((struct PosePart *)obj->ring)->speed * 100 < ((struct PosePart *)obj->ring)->size * 15 && mode == 0) {
                        mode = 0xE;
                    }
                }
            }

            if (gWorld->flagsC.byte & 0x80) {
                switch (image) {
                case 0x2000: image = 0x203A; break;
                case 0x204D: image = 0x2069; break;
                case 0x2025: image = 0x203C; break;
                case 0x2054: image = 0x206B; break;
                }
                if (image != 0 && image != defImage) {
                    obj_setup_load((struct SpriteObj *)part, image);
                }

                sprite_update_part(part, mode, flags, flip, bit4, poseAnim);

                if (obj != (struct SpriteObj *)((u8 *)((struct PosePart *)gWorld->slots[HERO_SLOT_A]) + 8)) {
                    part = ((struct PosePart *)gWorld->slots[HERO_SLOT_A])->part;
                } else {
                    part = ((struct PosePart *)gWorld->slots[HERO_SLOT_B])->part;
                }

                defImage = part->recImage | ((((u32)part->palette1E << 28) >> 16) + 0x1000);
                switch (image) {
                case 0x203A: image = 0x206A; break;
                case 0x2069: image = 0x203B; break;
                case 0x203C:
                    if (mode == 6) {
                        return;
                    }
                    image = 0x206C;
                    break;
                case 0x206B:
                    if (mode == 6) {
                        return;
                    }
                    image = 0x203D;
                    break;
                case 0x2029: image = 0x206E; break;
                case 0x2058: image = 0x203F; break;
                case 0x2028: image = 0x206D; break;
                case 0x2057: image = 0x203E; break;
                case 0x2027: image = 0x2075; break;
                case 0x2056: image = 0x2046; break;
                case 0x2010: image = 0x206F; break;
                case 0x2011: image = 0x2040; break;
                case 0x2008: image = 0x2070; break;
                case 0x2009: image = 0x2041; break;
                case 0x200C: image = 0x2071; break;
                case 0x200D: image = 0x2042; break;
                case 0x2006: image = 0x2072; break;
                case 0x2007: image = 0x2043; break;
                case 0x200A: image = 0x2073; break;
                case 0x200B: image = 0x2044; break;
                case 0x200E: image = 0x2074; break;
                case 0x200F: image = 0x2045; break;
                case 0x2016: image = 0x2077; break;
                case 0x201A: image = 0x2078; break;
                case 0x2014: image = 0x2079; break;
                case 0x2018: image = 0x207A; break;
                case 0x201C: image = 0x207B; break;
                case 0x2012:
                case 0x201E: image = 0x2076; break;
                case 0x2017: image = 0x2048; break;
                case 0x201B: image = 0x2049; break;
                case 0x2015: image = 0x204A; break;
                case 0x2019: image = 0x204B; break;
                case 0x201D: image = 0x204C; break;
                case 0x2013:
                case 0x201F: image = 0x2047; break;
                default:
                    return;
                }
                if (image != defImage) {
                    obj_setup_load((struct SpriteObj *)part, image);
                }
                sprite_update_part(part, mode, flags, flip, bit4, poseAnim);
                return;
            }
        } else if (state == 4) {
            if (image == headImage && mode == 0) {
                if (((struct PosePart *)obj->ring)->flags & 0x100) {
                    mode = ((struct PosePart *)obj->ring)->imgEntry->mode8;
                    if (mode == -1) {
                        mode = 1;
                    }
                    bit4 = 1;
                }
                ((struct ModeBits76 *)&obj->flags76)->hold = 0;
            }
        }
    }

    if (image != defImage) {
        obj_setup_load((struct SpriteObj *)part, image);
    }
    ring = (struct PosePart *)obj->ring;
    if (ring == 0) {
        goto update;
    }
    if ((struct SpriteObj *)((u8 *)ring + 8) != obj && !(obj->flags79 & 8)) {
        goto update;
    }

    sprite_update_part(ring->part, mode, flags, flip, bit4, poseAnim);
    for (child = ring->children; child != 0; child = child->child) {
        if (child->flags79 & 8) {
            sprite_update_part((struct SpriteRec *)child->entry, mode, flags, flip, bit4, poseAnim);
        }
    }

    node = ring->next;
    if (node == 0) {
        return;
    }
    while (node != ring) {
        sprite_update_part(node->part, mode, flags, flip, bit4, poseAnim);
        for (child = node->children; child != 0; child = child->child) {
            if (child->flags79 & 8) {
                sprite_update_part((struct SpriteRec *)child->entry, mode, flags, flip, bit4, poseAnim);
            }
        }
        node = node->next;
    }
    return;

update:
    sprite_update_part(part, mode, flags, flip, bit4, poseAnim);
}

/* Gives part p the pose values of another part (see apply_pose_to_parts). */
static inline void sprite_copy_pose(struct SpriteRec *p, s32 a, s32 b, s32 c, s32 d, s32 e, s32 flip, s32 mid, s32 bit4, s32 anim)
{
    p->unk4 = a;
    p->unk6 = b;
    p->unk8 = c;
    p->unkA = d;
    p->unkC = e;
    ((struct PoseBits11 *)&p->flags11)->bit6 = flip;
    ((struct PoseBits12 *)&p->bits12)->mode = mid;
    ((struct PoseBits12 *)&p->bits12)->b4 = bit4;
    p->anim20 = anim;
}


/* Copies the object's pose (its part values, flip, mid and bit4 flags and anim)
 * onto every part of its sprite ring: the ring's head part, then the children of each
 * ring member. Parts are only copied when their flag 0x08 is set. */
void apply_pose_to_parts(struct SpriteObj *obj)
{
    struct SpriteRec *part;
    struct PosePart *ring;
    struct PosePart *node;
    struct SpriteObj *child;
    s32 a;
    s32 b;
    s32 c;
    s32 d;
    s32 e;
    s32 flip;
    s32 mid;
    s32 bit4;
    s32 anim;

    part = (struct SpriteRec *)obj->entry;
    a = part->unk4;
    b = part->unk6;
    c = part->unk8;
    d = part->unkA;
    e = part->unkC;
    flip = ((u32)part->flags11 << 25) >> 31;
    mid = ((u32)part->bits12 << 29) >> 30;
    bit4 = ((u32)part->bits12 << 27) >> 31;
    anim = (s8)part->anim20;
    ring = (struct PosePart *)obj->ring;
    if (ring == 0)
        return;
    if ((struct SpriteObj *)((u8 *)ring + 8) != obj)
    {
        if (!(obj->flags79 & 8))
            return;
        sprite_copy_pose(ring->part, a, b, c, d, e, flip, mid, bit4, anim);
    }
    for (child = ring->children; child != 0; child = child->child)
    {
        if (child->flags79 & 8)
            sprite_copy_pose((struct SpriteRec *)child->entry, a, b, c, d, e, flip, mid, bit4, anim);
    }

    node = ring->next;
    if (node == 0)
        return;
    while (node != ring)
    {
        sprite_copy_pose(node->part, a, b, c, d, e, flip, mid, bit4, anim);
        for (child = node->children; child != 0; child = child->child)
        {
            if (child->flags79 & 8)
                sprite_copy_pose((struct SpriteRec *)child->entry, a, b, c, d, e, flip, mid, bit4, anim);
        }
        node = node->next;
    }
}

u8 filler0[0x40];
