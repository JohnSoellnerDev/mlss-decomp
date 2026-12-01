#include "global.h"
#include "ram_routines.h"

struct Task
{
    struct Task *next;
    u32 fn;
    u8 *data;
    struct PopupNode *node;
    u16 timer;
};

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

struct SpritePart
{
    u8 filler0[0x28];
    struct SpriteRing *ring;
    u8 filler2C[0x76 - 0x2C];
    u8 flags76;
    u8 index;
    u8 filler78[0x94 - 0x78];
    s32 unk94;
    u8 filler98[0xB2 - 0x98];
    u16 unkB2;
};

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

/* World.slotA / slotB: a part at +8 (OBJ_SLOT_PART), and the object linked to it. */
struct ObjSlot
{
    u8 filler0[0x38];
    struct SpriteObj *link;
    u8 filler3C[0x7E - 0x3C];
    u8 flags7E;     /* the part's flags76: ModeBits.mode 1 while it is in play */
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

struct Flags76Bits
{
    u8 lo3 : 3;
    u8 mid3 : 3;
    u8 hi2 : 2;
};

struct RecordStateBits
{
    u8 lo1 : 1;
    u8 mid2 : 2;
    u8 hi5 : 5;
};

struct SpriteRecord
{
    u8 filler0[0x11];
    u8 flags11; /* 0x40: facing left (mirrors the box in X) */
    u8 state;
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

struct SpriteObj
{
    u8 filler0[0x08];
    struct SpriteRecord *record;
    u8 filler0C[0x28 - 0x0C];
    struct SpriteRing *ring;
    u8 filler2C[0x30 - 0x2C];
    struct SpriteObj *parent;
    struct SpriteObj *activeNext;
    s32 posX;
    s32 posY;
    s32 posZ;
    s8 boxMinX; /* box around the position, in pixels */
    s8 boxMaxX;
    s8 boxMinZ;
    s8 boxMaxZ;
    s8 boxMinY;
    s8 boxMaxY;
    u8 filler4A[0x4C - 0x4A];
    u32 stateFn;
    u8 filler50[0x54 - 0x50];
    u32 unk54;
    ObjHandler handlers[4];
    u32 unk68;
    u8 filler6C[0x76 - 0x6C];
    u8 flags76;
    u8 flags77;
    u8 filler78[0xB8 - 0x78];
    u16 b8;
    u8 fillerBA[0xBE - 0xBA];
    u8 popupShown; /* 1 while number_popup shows this object's number */
    u8 fillerBF[0xC3 - 0xBF];
    u8 ofsX;
    u8 ofsY;
    u8 ofsZ;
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

struct World
{
    u8 filler0[0x0B];
    u8 dirty;
    u8 flagsC;
    u8 levelD;
    u8 filler0E[0x12 - 0x0E];
    u16 flags12;
    u8 filler14[0x3C - 0x14];
    struct Task *taskFree;
    u8 filler40[0x48 - 0x40];
    struct Task *taskList;
    struct Task *list4C;
    struct Task *frameTasks;
    struct SpriteObj *objs;
    u8 filler58[0x70 - 0x58];
    struct SpriteObj *unk70;
    struct SpriteObj *unk74;
    u8 filler78[0x80 - 0x78];
    struct ObjSlot *slotA;
    struct ObjSlot *slotB;
    u8 filler88[0x240 - 0x88];
    struct PopupNode *nodePool;
    u8 filler244[0x24C - 0x244];
    void *camera;
    void *copyQueue;
    struct RasterNode *rasterList;
    struct RasterNode *rasterCur;
    void (*frameHook)(void);
};

extern struct World *gWorld;
void sprite_set_action(struct SpriteObj *obj, s32 index, s32 value, s32 flags);
void set_slot_value(s32 slot, s32 value);
void load_table_entries(s32 count);
void release_object(struct SpriteRing *ring);
void place_targets(struct SpriteObj *obj, s32 col, s32 row, s32 z, s32 extra);
void set_motion_start(struct SpriteObj *obj, s32 value);
void task_release_obj(struct Task *task);
extern void obj_update_pose(void);
void raster_irq_vcount(void);
void obj_run_part(struct SpriteObj *obj, struct SpritePart *part);
s32 obj_try_run_part(struct SpriteObj *obj, struct SpritePart *part);
void popup_rise_step_b(struct Task *task);
void set_irq_callback(u32 kind, void *cb);
#define IRQ_SLOT_VCOUNT 3 // set_irq_callback
void raster_irq_default(void);
extern vu16 gUnk_02000004; // shadow of REG_DISPSTAT
void oam_write_tiles(u8 *digits, s32 x, s32 y, s32 kind, s32 flags);
void oam_write_number(u32 digits, s32 x, s32 y, s32 scale, s32 flags);
void popup_fade_step(struct Task *task);
void popup_fade_step_b(struct Task *task);
void effect_follow(void);
u32 search_frame_pairs(struct SpriteObj *obj, struct SpritePart *part);
extern u8 *gMemRoutines;
extern void task_draw_step_a(void);
void offset_three_words(void *camera, s32 *a, s32 *b, s32 *c, u32 d);
u8 *to_bcd(u32 value);
s32 number_popup_raster(void);
struct Task *number_popup_spawn(u32 value, s32 x, s32 y, s32 z, s32 kind);
extern u8 gSys[];
extern u8 gGlyphIndexTable[];
extern u32 gMapTable[];
extern u8 gUnk_02000440[]; /* shadow of OBJ palette 14 */
extern u8 iwram_copy[];

/* OBJ palettes of the number popups (number_popup's kind) */
#define POPUP_PAL_NUMBER 11
#define POPUP_PAL_SPECIAL 14 /* gUnk_02000440, loaded before use */
extern u8 iwram_fill[];
extern u8 *gMathRoutines;
extern u8 iwram_sqrt[];
extern u8 iwram_div[];
s32 number_right_edge(u32 digits, s32 x);

/* gSys offsets: two 1 KiB OAM buffers, the bit picking the one being filled, and the write
 * cursor of the OAM queue. */
#define SYS_OAM_BUFFER 0x80
#define SYS_OAM_CURSOR 0x880
#define SYS_OAM_BANK 0x888

/* One OAM affine matrix (32 bytes): its four parameters sit in attr3 of four OAM entries. */
struct OamAffineParams
{
    u8 filler0[0x6];
    vu16 pa : 16;
    u8 filler8[0x6];
    vu16 pb : 16;
    u8 filler10[0x6];
    vu16 pc : 16;
    u8 filler18[0x6];
    vu16 pd : 16;
};

/* gSys + 0x880: the next free OAM entry of the buffer being filled */
struct SysOam
{
    u8 filler0[SYS_OAM_CURSOR];
    u16 *oamPtr;
};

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
    oam = ((struct SysOam *)gSys)->oamPtr;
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
    ((struct SysOam *)gSys)->oamPtr = oam;
}

/* World byte 7: the next free OAM affine matrix, counted down. */
struct WorldAffineBits
{
    u8 filler0[0x7];
    u8 affineNext : 5;
    u8 hi3 : 3;
};

extern void task_anim_countdown(void);
extern void task_draw_step_b(void);
extern void obj_step_task(void);
extern void obj_start_pose(void);
extern void obj_timer_task(void);
void effect_spawn_at(u32 effect, s32 x, s32 y, s32 z, struct SpriteObj *owner);
void body_set_pose(s32 pose, struct SpriteObj *obj, s32 dx, s32 dy);
void popup_rise_step(struct Task *task);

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
    offset_three_words((*pworld)->camera, &x, &y, &z, 0);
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
    task->data = to_bcd(value);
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
    oam_write_tiles(task->data, node->x / 0x100, node->y / 0x100, node->kind, 0);
    ((struct PopupDirtyBits *)&gWorld->dirty)->bit1 = 1;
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

    oam_write_tiles(task->data, node->x / 0x100, node->y / 0x100, node->kind, 0);
    ((struct PopupDirtyBits *)&gWorld->dirty)->bit1 = 1;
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
    offset_three_words((*pworld)->camera, &x, &y, &z, 0);
    node->x = (x - 12) << 8;
    node->vx = -0xCC;
    node->y = (y - 24) << 8;
    node->vy = -0x166;
    node->kind = kind;
    node->life = 14;
    task->fn = (u32)popup_rise_step_b;
    task->data = to_bcd(value);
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
    oam_write_tiles(task->data, node->x / 0x100, node->y / 0x100, node->kind, 0);
    ((struct PopupDirtyBits *)&gWorld->dirty)->bit1 = 1;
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

    oam_write_tiles(task->data, node->x / 0x100, node->y / 0x100, node->kind, 0);
    ((struct PopupDirtyBits *)&gWorld->dirty)->bit1 = 1;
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
    glyphIndex = ((gSys[0x888] & 6) != 0) ? 0x1C : 0x1A;
    glyphTile = *(u16 *)(table + glyphIndex);
    copy((u8 *)gMapTable + *(u32 *)((u8 *)gMapTable + (glyphTile << 2)), gUnk_02000440, 0x20);
    ((struct { u16 unk0; } *)gSys)->unk0 |= 0x4000;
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
    offset_three_words((*pworld)->camera, &x, &y, &z, zero);
    if (digit <= 9)
        node->x = x + 4;
    else
        node->x = x + 8;
    node->x = node->x << 8;
    node->y = y << 8;
    node->vy = 0xFF00;
    node->life = 0xA;
    task->data = to_bcd(digit);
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
    ((struct PopupDirtyBits *)&gWorld->dirty)->bit1 = 1;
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
    oam = ((struct SysOam *)gSys)->oamPtr;
    affineSlot = ((struct WorldAffineBits *)gWorld)->affineNext--;
    invScale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x10000, scale);
    bank = ((u32)gSys[SYS_OAM_BANK] << 28) >> 31;
    bank <<= 10;
    off = (affineSlot << 5) + (u32)(gSys + SYS_OAM_BUFFER);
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
    ((struct SysOam *)gSys)->oamPtr = oam;
}

// Turns on the VCOUNT interrupt and adds a raster node (taken from the task free pool) that calls
// `handler` when the screen reaches scanline `line`. The list stays sorted by line, a new node going
// after those with the same line. `frameFn` runs once per frame (task_frame_update) until it sets
// node->fn to 0; without one the node gets the empty raster_irq_default and stays until removed.
struct RasterNode *raster_line_add(void (*handler)(struct RasterNode *node), s32 line, void *frameFn)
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

void flush_copy_queue(void *win);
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

    if (gWorld->copyQueue != NULL)
        flush_copy_queue(gWorld->copyQueue);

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
    x += obj->posX / 0x100 + (s8)obj->ofsX;
    y += obj->posY / 0x100 + (s8)obj->ofsY;
    z += obj->posZ / 0x100 + (s8)obj->ofsZ;
    switch (kind)
    {
    case 0:
    case 1:
    case 2:
        if (obj->ring->kind < 0)
            number_popup(value, x, y, z, 1, POPUP_PAL_NUMBER, &obj->popupShown);
        else
            number_popup(value, x, y, z, 0, POPUP_PAL_NUMBER, &obj->popupShown);
        break;
    case 4:
        gWorld->flags12 |= 0x4000;
        if (obj->ring->kind < 0)
            number_popup(value, x, y, z, 1, POPUP_PAL_SPECIAL, &obj->popupShown);
        else
            number_popup(value, x, y, z, 0, POPUP_PAL_SPECIAL, &obj->popupShown);
                  copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
        table = gGlyphIndexTable;
        paletteEntry = ((gSys[0x888] & 6) != 0) ? 0x24 : 0x22;
        copy((u8 *)gMapTable + *(u32 *)((u8 *)gMapTable + (*(u16 *)(table + paletteEntry) << 2)), gUnk_02000440, 0x20);
        ((struct { u16 unk0; } *)gSys)->unk0 |= 0x4000;
        break;
    case 3:
        if (obj->ring->kind < 0)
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
    ring = obj->ring;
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
            paletteEntry = ((gSys[0x888] & 6) != 0) ? 0x24 : 0x22;
            copyFn((u8 *)gMapTable + *(u32 *)((u8 *)gMapTable + (*(u16 *)(glyphTable + paletteEntry) << 2)), gUnk_02000440, 0x20);
            ((struct { u16 unk0; } *)gSys)->unk0 |= 0x4000;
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
            if ((gWorld->flagsC & 0x80) && ring->f6 == 0)
            {
                gWorld->flagsC &= 0x7F;
                if (ring->kind == -1)
                    gWorld->unk74->unk54 = (u32)obj_start_pose;
                else
                    gWorld->unk70->unk54 = (u32)obj_start_pose;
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
            ((struct RecordStateBits *)&obj->record->state)->mid2 = 1;
            ((struct Flags76Bits *)&obj->flags76)->mid3 = 1;
        }
        else
        {
            if (!((struct RingFlags111 *)&ring->flags111)->timed)
                effect_spawn_at(pose, posX, posY, posZ, obj);
            busy = obj->record->state & 0x20;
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
        body_set_pose(4, obj, -0x20, -0x13);
        break;
    case 2:
        body_set_pose(5, obj, -0x20, -0x13);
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
    struct SpriteRing *ring = obj->ring;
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
    ((struct RecordStateBits *)&obj->record->state)->mid2 = 0;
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
    if (((*worldSlot)->flagsC & 0x80) && ring->f6 == 0)
    {
        (*worldSlot)->flagsC &= 0x7F;
        if (ring->kind == -1)
            (*worldSlot)->unk74->unk54 = (u32)obj_start_pose;
        else
            (*worldSlot)->unk70->unk54 = (u32)obj_start_pose;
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
    if (obj->ring->f6 == 0)
    {
        ((struct RingFlagsBits *)&obj->ring->flags111)->bit0 = 1;
        task_release_obj(task);
        load_table_entries(0x24);
        return;
    }
    if (obj->ring->kind == -1)
        sprite_set_action(obj, 0, 0x2000, 0);
    else
        sprite_set_action(obj, 0, 0x204D, 0);
    if (obj->ring->flags11E & 0x200)
    {
        if (obj->ring->kind == -1)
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

    release_object(obj->ring);
    obj->stateFn = 0;
    obj->unk68 = 0;
    if (obj->ring->kind == -1)
    {
        sprite_set_action(obj, 1, 0x2028, 0);
        set_slot_value(0x71, -1);
    }
    else
    {
        sprite_set_action(obj, 1, 0x2057, 0);
        set_slot_value(0x71, -1);
    }
    record = obj->record;
    ((struct RecordStateBits *)&record->state)->mid2 = 0;
    place_targets(obj, obj->posX / 0x100 - 0x16, obj->posY / 0x100, obj->posZ / 0x100, 0x100);
    set_motion_start(obj, 0x80);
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

    if (obj->stateFn == (u32)effect_follow)
        owner = obj->parent;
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
    frames = search_frame_pairs(obj, part);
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
                            obj->handlers[0] = NULL;
                            obj->handlers[1] = NULL;
                            obj->handlers[2] = NULL;
                            obj->handlers[3] = NULL;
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
            if (part == OBJ_SLOT_PART(gWorld->unk70))
                levelBit = 1;
            else
                levelBit = 2;
            if (((struct LevelBits *)&gWorld->levelD)->mid2 & levelBit)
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
                            obj->handlers[0] = NULL;
                            obj->handlers[1] = NULL;
                            obj->handlers[2] = NULL;
                            obj->handlers[3] = NULL;
                            obj->activeNext = NULL;
                            break;
                        }
                        prev = cur;
                        cur = next;
                    } while (cur != NULL);
                }
                ((struct LevelBits *)&gWorld->levelD)->mid2 |= levelBit;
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
    if (owner->handlers[0] != NULL)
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
    ObjHandler *handlers;
    u32 index;
    u32 offset;

    index = part->index;
    if ((index & 7) == 0)
        goto none;
    if (obj->stateFn == (u32)effect_follow)
        owner = obj->parent;
    else
        owner = obj;
    offset = (u32)(index << 29) >> 27; /* (index & 7) * sizeof(ObjHandler) */
    handlers = owner->handlers;
    handler = *(ObjHandler *)((u8 *)handlers + offset);
    if (handler == NULL)
        goto none;
    if ((index = search_frame_pairs(obj, part)) == 0)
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
                obj->handlers[0] = NULL;
                obj->handlers[1] = NULL;
                obj->handlers[2] = NULL;
                obj->handlers[3] = NULL;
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

    ((struct LevelBits *)&gWorld->levelD)->mid2 = 0;
    obj = gWorld->objs;
    while (obj != NULL)
    {
        next = obj->activeNext; /* obj_try_run_part may unlink obj */
        slot = gWorld->slotA;
        if (slot != NULL && ((struct ModeBits *)&slot->flags7E)->mode == 1)
        {
            link = slot->link;
            if (link == NULL || ((struct ModeBits *)&link->flags76)->mode != 1)
                obj_run_part(obj, OBJ_SLOT_PART(slot));
            else if (obj_try_run_part(obj, (struct SpritePart *)link) == 0)
                obj_run_part(obj, OBJ_SLOT_PART(slot));
        }
        slot = gWorld->slotB;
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

    oam = ((struct SysOam *)gSys)->oamPtr;
    y = obj->boxMaxY;
    z = obj->boxMaxZ;
    w = obj->boxMaxX - obj->boxMinX;
    depthY = y - obj->boxMinY;
    h = z - obj->boxMinZ;
    if (obj->record->flags11 & 0x40)
        x = -obj->boxMaxX;
    else
        x = obj->boxMinX;
    x += obj->posX / 256;
    y += obj->posY / 256;
    z += obj->posZ / 256;
    offset_three_words(gWorld->camera, &x, &y, &z, 0);
    if (w <= 8 && h <= 32)
    {
        u32 affine;
        u32 off;

        affine = ((u32)gSys[SYS_OAM_BANK] << 28) >> 31;
        affine <<= 10;
        off = (slot << 5) + (u32)(gSys + SYS_OAM_BUFFER);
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

        affine = ((u32)gSys[SYS_OAM_BANK] << 28) >> 31;
        affine <<= 10;
        off = (slot << 5) + (u32)(gSys + SYS_OAM_BUFFER);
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

        affine = ((u32)gSys[SYS_OAM_BANK] << 28) >> 31;
        affine <<= 10;
        off = (slot << 5) + (u32)(gSys + SYS_OAM_BUFFER);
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

        affine = ((u32)gSys[SYS_OAM_BANK] << 28) >> 31;
        affine <<= 10;
        off = (slot << 5) + (u32)(gSys + SYS_OAM_BUFFER);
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
    ((struct SysOam *)gSys)->oamPtr = oam + 8;
    return slot;
}
