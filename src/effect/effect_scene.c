/* The tile ring (a background that scrolls over a map larger than its tile map, and where that map's ground is),
 * the effect scene (one object that falls onto such a map; nothing starts it), and the text banners of the
 * transition scenes. */

#include "global.h"
#include "struct/vec.h"
#include "struct/tile_ring.h"
#include "struct/sys.h"
#include "struct/vtable.h"
#include "effect/banner_effects.h"
#include "effect/effect_scene.h"
#include "system/agb_main.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/sprite_nodes.h"
#include "system/ram_routines.h"
#include "system/class_list.h"
#include "agb/libagbsyscall.h"
#include "struct/obj_list.h"
#include "struct/obj_list_head.h"
#include "struct/task.h"
#include "globals.h"
#include "struct/sprite.h"

#define TILEMAP_ROWS 32
#define TILE_NUM_MASK 0x3FF /* BG tilemap entry: tile number */
#define TILE_HFLIP 0x400 /* BG tilemap entry: horizontal flip */

extern const u8 gHeapTagTileRing[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern const u8 gHeapTagEffectBg[];
extern const u8 gHeapTagEffectTilesA[];
extern const u8 gHeapTagEffectTilesB[];
extern const u8 gHeapTagEffectChild[];
extern const u8 gHeapTagOwnedList[];
extern const u8 gHeapTagEffectState[];
extern const u8 gHeapTagObjectPass[];
extern const struct EffectChildInit gEffectChildInit;
extern struct EffectScene *gEffectScene;

/* Fills the whole ring with the map tiles from tileCol, tileRow on (cursor, row and col are scratch variables) */
#define FILL_TILE_RING(ring_, cursor, row, col)                                                       \
    cursor = (ring_)->cursor;                                                                         \
    for (row = 0; row < 32; row++)                                                                    \
    {                                                                                                 \
        for (col = 0; col < 32; col++)                                                                \
        {                                                                                             \
            (ring_)->ring[cursor.row * 32 + cursor.col] =                                             \
                (ring_)->srcMap[((ring_)->tileRow + row) * (ring_)->mapW + (col + (ring_)->tileCol)]; \
            cursor.col++;                                                                             \
        }                                                                                             \
        cursor.row++;                                                                                 \
    }

/* Sets up a tile ring for a packed map: unpacks the map into a heap buffer, looks up the ground of its
 * columns and fills the ring from the camera position (x, y in pixels) on. surfaces is not used, as that
 * table is made here. */
void tile_ring_init_packed(struct TileRing *ring, const void *packedMap, s16 mapW, s16 mapH, s32 x, s32 y,
                           s32 vramDest, struct Surface *surfaces)
{
    struct RingCursor cursor;
    s32 row;
    s32 col;
    u16 **pMapBuf;
    struct Surface **pColTable;

    ring->srcMap = (u16 *)packedMap;
    pMapBuf = &ring->mapBuf;
    *pMapBuf = heap_alloc(mapH * mapW * 2, 1, gHeapTagTileRing, 0);
    pColTable = &ring->surfaces;
    *pColTable = heap_alloc(mapW * 4, 1, gHeapTagTileRing, 0);
    gRamDecompressRoutine(packedMap, ring->mapBuf);
    ring->srcMap = ring->mapBuf;
    ring->vramDest = vramDest;
    ring->mapW = mapW;
    ring->mapH = mapH;
    ring->lastX = x;
    ring->lastY = y;
    ring->tileCol = x / 8;
    ring->tileRow = y / 8;
    ring->cursor.col = ring->tileCol;
    ring->cursor.row = ring->tileRow;
    tile_ring_scan_surfaces(ring);
    FILL_TILE_RING(ring, cursor, row, col);
}

/* Sets up a tile ring for a map that is unpacked already, with the caller's table of its columns' ground. */
void tile_ring_init(struct TileRing *ring, u16 *srcMap, u16 mapW, u16 mapH, s32 x, s32 y, s32 vramDest,
                    struct Surface *surfaces)
{
    struct RingCursor cursor;
    s32 row;
    s32 col;

    ring->srcMap = srcMap;
    ring->vramDest = vramDest;
    ring->surfaces = surfaces;
    ring->mapW = mapW;
    ring->mapH = mapH;
    ring->lastX = x;
    ring->lastY = y;
    ring->tileCol = x / 8;
    ring->tileRow = y / 8;
    ring->cursor.col = ring->tileCol;
    ring->cursor.row = ring->tileRow;
    FILL_TILE_RING(ring, cursor, row, col);
}

/* Copies map column srcCol, from row srcRow on, into the ring's column at the cursor (i is a loop variable) */
#define COPY_MAP_COLUMN(ring_, cursor, srcCol, srcRow)                      \
    for (i = 0; i < 32; i++)                                                \
    {                                                                       \
        (ring_)->ring[(cursor).row * 32 + (cursor).col] =                   \
            (ring_)->srcMap[(s16)(srcRow) * (ring_)->mapW + (s16)(srcCol)]; \
        (cursor).row++;                                                     \
        (srcRow) = ((s16)(srcRow) + 1) % (ring_)->mapH;                     \
    }

/* The same for map row srcRow, from column srcCol on */
#define COPY_MAP_ROW(ring_, cursor, srcCol, srcRow)                         \
    for (i = 0; i < 32; i++)                                                \
    {                                                                       \
        (ring_)->ring[(cursor).row * 32 + (cursor).col] =                   \
            (ring_)->srcMap[(s16)(srcRow) * (ring_)->mapW + (s16)(srcCol)]; \
        (cursor).col++;                                                     \
        (srcCol) = ((s16)(srcCol) + 1) % (ring_)->mapW;                     \
    }

/* Moves the ring to a new camera position (x, y in pixels): each map column or row that comes into view
 * is copied into the ring in place of the one that left it. */
void tile_ring_scroll(struct TileRing *ring, u32 x, u32 y)
{
    struct RingCursor cursor;
    s32 i;

    if (x > ring->lastX)
    {
        while ((x >> 3) != ring->tileCol)
        {
            u16 srcCol = (ring->tileCol + 0x20) % ring->mapW;
            u16 srcRow = ring->tileRow % ring->mapH;

            cursor = ring->cursor;
            cursor.col += 32;
            COPY_MAP_COLUMN(ring, cursor, srcCol, srcRow);
            ring->cursor.col++;
            ring->tileCol++;
        }
    }
    else if (x < ring->lastX)
    {
        while ((x >> 3) != ring->tileCol)
        {
            u16 srcCol = (ring->tileCol - 1) % ring->mapW;
            u16 srcRow = ring->tileRow % ring->mapH;

            cursor = ring->cursor;
            cursor.col--;
            COPY_MAP_COLUMN(ring, cursor, srcCol, srcRow);
            ring->cursor.col--;
            ring->tileCol--;
        }
    }

    if (y > ring->lastY)
    {
        while ((y >> 3) != ring->tileRow)
        {
            u16 srcCol = ring->tileCol % ring->mapW;
            u16 srcRow = (ring->tileRow + 0x20) % ring->mapH;

            cursor = ring->cursor;
            cursor.row += 32;
            COPY_MAP_ROW(ring, cursor, srcCol, srcRow);
            ring->cursor.row++;
            ring->tileRow++;
        }
    }
    else if (y < ring->lastY)
    {
        while ((y >> 3) != ring->tileRow)
        {
            u16 srcCol = ring->tileCol % ring->mapW;
            u16 srcRow = (ring->tileRow - 1) % ring->mapH;

            cursor = ring->cursor;
            cursor.row--;
            COPY_MAP_ROW(ring, cursor, srcCol, srcRow);
            ring->cursor.row--;
            ring->tileRow--;
        }
    }

    ring->lastX = x;
    ring->lastY = y;
    ring->tileCol = ring->lastX / 8;
    ring->tileRow = ring->lastY / 8;
}

static inline s32 surface_row(const struct Surface *surface)
{
    return surface->row;
}

static inline s32 surface_kind(const struct Surface *surface)
{
    return surface->kind;
}

/* The surface of a tile in map row `row`: solid or a slope, which its horizontal flip mirrors. A tile
 * that is no ground gives row TILEMAP_ROWS. Knows fewer ground tiles than tile_ring_scan_column. */
struct Surface tile_ring_tile_surface(void *unused, u16 tile, s32 row)
{
    struct Surface result;

    switch (tile & TILE_NUM_MASK)
    {
    case 0xA5 ... 0xA6:
    case 0xC0 ... 0xC4:
        result.kind = SURFACE_SOLID;
        result.row = row;
        return *&result;
    case 0xCF:
    case 0xF0:
        if (tile & TILE_HFLIP)
            result.kind = SURFACE_SLOPE_FLIPPED;
        else
            result.kind = SURFACE_SLOPE;
        result.row = row;
        return result;
    case 0xF1:
        if (tile & TILE_HFLIP)
            result.kind = SURFACE_SLOPE2_A_FLIPPED;
        else
            result.kind = SURFACE_SLOPE2_A;
        result.row = row;
        return result;
    case 0xF2:
        if (tile & TILE_HFLIP)
            result.kind = SURFACE_SLOPE2_B_FLIPPED;
        else
            result.kind = SURFACE_SLOPE2_B;
        result.row = row;
        return result;
    }
    result.kind = SURFACE_SOLID;
    result.row = TILEMAP_ROWS;
    return result;
}

/* The surface of the topmost ground tile in map column col, or row TILEMAP_ROWS when there is none. */
struct Surface tile_ring_scan_column(struct TileRing *ring, u32 col)
{
    struct Surface result;
    s32 row;

    for (row = 0; row < TILEMAP_ROWS; row++)
    {
        u16 tile = ring->srcMap[ring->mapW * row + col];

        switch (tile & TILE_NUM_MASK)
        {
        case 0xA3 ... 0xA6:
        case 0xB2:
        case 0xC0 ... 0xC4:
        case 0x180 ... 0x181:
        case 0x1C0:
        case 0x1C7:
        case 0x1E0 ... 0x1E2:
        case 0x1EA ... 0x1ED:
        case 0x26E:
        case 0x28C ... 0x28D:
            result.kind = SURFACE_SOLID;
            result.row = row;
            return *&result;
        case 0xCF:
        case 0xF0:
        case 0x1EF:
        case 0x210:
            if (tile & TILE_HFLIP)
                result.kind = SURFACE_SLOPE_FLIPPED;
            else
                result.kind = SURFACE_SLOPE;
            result.row = row;
            return result;
        case 0xF1:
        case 0x1A6:
            if (tile & TILE_HFLIP)
                result.kind = SURFACE_SLOPE2_A_FLIPPED;
            else
                result.kind = SURFACE_SLOPE2_A;
            result.row = row;
            return result;
        case 0xF2:
        case 0x1A7:
            if (tile & TILE_HFLIP)
                result.kind = SURFACE_SLOPE2_B_FLIPPED;
            else
                result.kind = SURFACE_SLOPE2_B;
            result.row = row;
            return result;
        }
    }
    result.kind = SURFACE_SOLID;
    result.row = TILEMAP_ROWS;
    return result;
}

/* Returns the y in pixels of the surface's top at x within its tile */
#define RETURN_SURFACE_TOP_Y(surface, x)           \
    switch (surface_kind(&(surface)))              \
    {                                              \
    case SURFACE_SOLID:                            \
        return surface_row(&(surface)) * 8;        \
    case SURFACE_SLOPE: /* 0 to 7 */               \
    {                                              \
        s32 top = surface_row(&(surface)) * 8;     \
                                                   \
        return top + (x) % 8;                      \
    }                                              \
    case SURFACE_SLOPE_FLIPPED: /* 8 to 1 */       \
    {                                              \
        s32 top = surface_row(&(surface)) * 8 + 8; \
                                                   \
        return top - (x) % 8;                      \
    }                                              \
    case SURFACE_SLOPE2_B_FLIPPED: /* 8 to 5 */    \
    {                                              \
        s32 top = surface_row(&(surface)) * 8;     \
        s32 rise = (x) % 8 / 2 - 8;                \
                                                   \
        return top - rise;                         \
    }                                              \
    case SURFACE_SLOPE2_A_FLIPPED: /* 4 to 1 */    \
    {                                              \
        s32 top = surface_row(&(surface)) * 8 + 4; \
                                                   \
        return top - (x) % 8 / 2;                  \
    }                                              \
    case SURFACE_SLOPE2_A: /* 0 to 3 */            \
    {                                              \
        s32 top = surface_row(&(surface)) * 8;     \
                                                   \
        return top + (x) % 8 / 2;                  \
    }                                              \
    case SURFACE_SLOPE2_B: /* 4 to 7 */            \
    {                                              \
        s32 top = surface_row(&(surface)) * 8;     \
        s32 drop = (x) % 8 / 2 + 4;                \
                                                   \
        return top + drop;                         \
    }                                              \
    }                                              \
    return surface_row(&(surface)) * 8

/* The y in pixels of the ground at x (24.8 fixed point). */
s16 tile_ring_ground_y(struct TileRing *ring, s32 pos)
{
    s32 x = pos >> 8;
    struct Surface surface;

    surface = ring->surfaces[(s16)(((u32)x >> 3) % ring->mapW)];
    RETURN_SURFACE_TOP_Y(surface, x);
}

static inline u16 ring_tile(struct TileRing *ring, u32 x, s32 row)
{
    return ring->srcMap[ring->mapW * row + (x >> 3)];
}

/* Scans the tilemap column at x down from row y >> 3 for the first ground tile (inlined copy of
   tile_ring_surface_below). */
static inline struct Surface scan_rows_from(struct TileRing *ring, u32 x, u32 y)
{
    s32 row;
    struct Surface result;
    s16 col = (x >> 3) % ring->mapW;

    for (row = y >> 3; row < TILEMAP_ROWS; row++)
    {
        u16 tile = ring_tile(ring, x, row);

        result = tile_ring_tile_surface(ring, tile, row);
        if (result.row != TILEMAP_ROWS)
            return result;
    }

    return result;
}

/* The same for the first ground from 24 pixels above y on down, so that a floor higher up in the column
 * does not count. */
s16 tile_ring_ground_y_below(struct TileRing *ring, s32 xpos, s32 ypos)
{
    s32 x = xpos >> 8;
    struct Surface surface;

    surface = scan_rows_from(ring, x, (ypos >> 8) - 0x18);
    RETURN_SURFACE_TOP_Y(surface, x);
}

/* How steep the ground at pos is: 0 when flat, +-0x20 on a one-tile slope, +-0x10 on a two-tile one;
 * positive when it goes down to the right. */
s32 tile_ring_slope_step(struct TileRing *ring, s32 pos)
{
    struct Surface entry;
    s32 kind;

    entry = ring->surfaces[(s16)(((u32)(pos >> 8) >> 3) % ring->mapW)];
    kind = surface_kind(&entry);
    switch (kind)
    {
    case SURFACE_SOLID:
        return 0;
    case SURFACE_SLOPE:
        return 0x20;
    case SURFACE_SLOPE_FLIPPED:
        return -0x20;
    case SURFACE_SLOPE2_B_FLIPPED:
    case SURFACE_SLOPE2_A_FLIPPED:
        return -0x10;
    case SURFACE_SLOPE2_A:
    case SURFACE_SLOPE2_B:
        return 0x10;
    }
    return 0;
}

/* The angle (0x100 a turn) of the ground between two x positions. */
s32 tile_ring_ground_angle(struct TileRing *ring, s32 x, s32 y)
{
    s16 rowX = tile_ring_ground_y(ring, x);
    s16 rowY = tile_ring_ground_y(ring, y);

    return arc_tan2((y - x) >> 8, rowY - rowX) >> 8;
}

/* Looks up the ground of every map column. */
void tile_ring_scan_surfaces(struct TileRing *ring)
{
    struct Surface *table;
    struct Surface *entry;
    s32 col;

    for (col = 0; col < ring->mapW; col++)
    {
        table = ring->surfaces;
        entry = (struct Surface *)(col * 4 + (u32)table);
        *entry = tile_ring_scan_column(ring, col);
    }
}

/* The first ground tile from (x, y) on up. The flip bit is masked out, so every slope counts as not
 * flipped. */
struct Surface tile_ring_surface_above(struct TileRing *ring, u32 x, u32 y)
{
    s32 row;
    struct Surface result;
    s16 col = (x >> 3) % ring->mapW;

    for (row = y >> 3; row > 0; row--)
    {
        u16 tile = ring_tile(ring, x, row);

        result = tile_ring_tile_surface(ring, tile & TILE_NUM_MASK, row);
        if (result.row != TILEMAP_ROWS)
            return result;
    }
    return result;
}

/* The first ground tile from (x, y) on down. */
struct Surface tile_ring_surface_below(struct TileRing *ring, u32 x, u32 y)
{
    s32 row;
    struct Surface result;
    s16 col = (x >> 3) % ring->mapW;

    for (row = y >> 3; row < TILEMAP_ROWS; row++)
    {
        u16 tile = ring_tile(ring, x, row);

        result = tile_ring_tile_surface(ring, tile, row);
        if (result.row != TILEMAP_ROWS)
            return result;
    }

    return result;
}

/* The ground of the map column at x. */
struct Surface tile_ring_column_surface(struct TileRing *ring, u32 x)
{
    return ring->surfaces[(s16)((x >> 3) % ring->mapW)];
}

void tile_ring_copy_to_vram(struct TileRing *ring)
{
    DmaCopy32(3, ring, ring->vramDest, 0x800);
}

/* Frees the unpacked map and the table of the ground. */
void tile_ring_free_buffers(struct TileRing *ring)
{
    if (ring->mapBuf != NULL)
    {
        heap_free_a(ring->mapBuf);
        ring->mapBuf = NULL;
    }
    if (ring->surfaces != NULL)
    {
        heap_free_a(ring->surfaces);
        ring->surfaces = NULL;
    }
}

/* Frees the ring's buffers. flags bit 0: the ring too. */
void tile_ring_destroy(struct TileRing *ring, u32 flags)
{
    tile_ring_free_buffers(ring);
    if (flags & 1)
    {
        heap_free_b(ring);
    }
}

/* Constructor of a ring that has no buffers yet. */
struct TileRing *tile_ring_clear_buffers(struct TileRing *ring)
{
    ring->mapBuf = NULL;
    ring->surfaces = NULL;
    return ring;
}

/* Destroys the scene's object pass, its state and its own task. */
static inline void effect_scene_tear_down(struct EffectScene *scene, u32 flags)
{
    scene->task.vtable = &gEffectSceneClass;
    if (scene->frameTask != NULL)
    {
        task_remove(scene->frameTask, 3);
    }
    if (scene->state != NULL)
    {
        OBJ_CALL(scene->state, destroy, 3);
    }
    task_remove(&scene->task, flags);
}

/* Runs the scene for one frame. It ends when its state says so, or when Select is pressed. */
void effect_scene_update(struct EffectScene *scene)
{
    if (gSys.keys[0].pressed & SELECT_BUTTON)
    {
        if (scene != NULL)
        {
            effect_scene_tear_down(scene, 3);
        }
        return;
    }
    if (OBJ_CALL(scene->state, step, scene) != 0)
    {
        if (scene != NULL)
        {
            effect_scene_tear_down(scene, 3);
        }
    }
}

/* Updates all objects, sorts their sprites and writes them behind this frame's other OAM entries. */
void object_pass_task_update(void)
{
    u16 *oam;

    oam = gSys.oamCur;
    update_obj_list();
    obj_list_pass_0a8c();
    WRITE_OAM_NODES(oam);
    gSys.oamCur = oam;
}

/* Destructor of the effect scene. flags bit 0: free its memory too. */
void effect_scene_destroy(struct EffectScene *scene, u32 flags)
{
    effect_scene_tear_down(scene, flags);
}

/* Constructor of the effect scene: makes the object pass and the scene's state, and blacks out the
 * screen. */
struct EffectScene *effect_scene_init(struct EffectScene *scene, u8 prio, const u8 *tag)
{
    struct Task *frameTask;

    task_insert(&scene->task, prio, tag);
    scene->task.vtable = &gEffectSceneClass;
    frameTask = heap_alloc2(sizeof(struct Task), 1, gHeapTagObjectPass, 0);
    task_insert(frameTask, 8, gHeapTagObjectPass);
    frameTask->vtable = &gObjectPassTaskClass;
    scene->frameTask = frameTask;
    frameTask->parent = &scene->task;
    scene->state = effect_state_init(heap_alloc2(sizeof(struct EffectState), 1, gHeapTagEffectState, 0));
    scene->camera.x = 0;
    scene->camera.y = 0;
    scene->unk40 = 0;
    scene->unk44 = 0;
    REG_BUF_BLDCNT = BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN;
    REG_BUF_BLDY = 0x1f;
    return scene;
}

/* Loads the tiles and palettes of both backgrounds and turns BG1 and BG3 on. */
void effect_scene_load_bg(struct EffectScene *scene)
{
    const u8 *packed = gSceneBgGfxPack + 0x81F4;
    u8 *tiles = heap_alloc(read_varlen_plus1(packed), 1, gHeapTagEffectBg, 0);

    gRamDecompressRoutine(packed, tiles);
    CpuFastCopy(tiles, (void *)VRAM, 0x8000);
    if (tiles != NULL)
    {
        heap_free_a(tiles);
    }
    CpuFastCopy(gScenePaletteA, BG_PALETTE(0), 0x200);
    BG_PALETTE(0)[0] = 0x190; /* backdrop colour */
    /* the BG1CNT and BG3CNT shadows */
    REG_BUF_BG1CNT = BGCNT_SCREENBASE(23) | BGCNT_PRIORITY(1);
    REG_BUF_BG3CNT = BGCNT_SCREENBASE(29) | BGCNT_PRIORITY(2);
    REG_BUF_DISPCNT |= DISPCNT_BG1_ON | DISPCNT_BG3_ON;
    gSys.bgPalDirty |= 0x7FFF;
}

/* Whether the child is on the screen (up to 32 pixels beside it). */
u32 effect_child_in_view(struct EffectScene *scene, struct EffectChild *child)
{
    if (child->pos.x < scene->camera.x - 0x2000)
    {
        return 0;
    }
    if (child->pos.x > scene->camera.x + 0x11000)
    {
        return 0;
    }
    if (child->pos.y < scene->camera.y)
    {
        return 0;
    }
    if (child->pos.y > scene->camera.y + 0xA000)
    {
        return 0;
    }
    return 1;
}

/* Constructor of a task that only runs the object pass. */
struct Task *object_pass_task_init(struct Task *task, u8 prio, const u8 *tag)
{
    task_insert(task, prio, tag);
    task->vtable = &gObjectPassTaskClass;
    return task;
}

/* Moves the child one frame by its speed and gravity, but not below the ground under it. */
void effect_ground_child_move(struct EffectChild *child)
{
    s32 groundY;

    child->pos.x += child->speedX;
    child->pos.y += child->speedY + child->gravity;
    groundY = tile_ring_ground_y(child->ground, child->pos.x) << 8;
    if (child->pos.y > groundY)
    {
        child->pos.y = groundY;
    }
}

void effect_ground_child_update(void)
{
}

/* A child at rest at its start position, without a sprite. */
static inline void effect_child_setup(struct EffectChild *child, const struct EffectChildInit *init,
                                      s32 gravity)
{
    child->klass = &gEffectChildClass;
    child->gravity = gravity;
    child->init = *init;
    child->sprite = NULL;
    child->pos.x = child->prev.x = child->init.x << 8;
    child->pos.y = child->prev.y = child->init.y << 8;
    child->speedX = 0;
    child->speedY = 0;
}

static inline void load_child_gfx(struct EffectChild *child)
{
    s32 slotMask;
    s32 id;
    s32 bank;
    u16 index;

    lookup_or_alloc_13b4(0, child->init.spriteId, -1, 1);
    id = child->init.spriteId;
    bank = (id >> 12) & 0xF;
    index = id & 0xFFF;
    find_or_alloc_obj_slots(0, bank << 12 | index, 0, 0, 0, &slotMask, -1);
}

/* Constructor of a child that lands on the ground of a tile ring. */
struct EffectChild *effect_ground_child_init(struct EffectChild *child, const struct EffectChildInit *init,
                                             struct TileRing *ground, s32 gravity)
{
    effect_child_setup(child, init, gravity);
    load_child_gfx(child);
    child->klass = &gEffectGroundChildClass;
    child->ground = ground;
    return child;
}

/* Derives the child's speed from how far it moved this frame. */
void effect_child_update_speed(struct EffectChild *child)
{
    child->speedX = child->pos.x - child->prev.x;
    child->speedY = child->pos.y - child->prev.y;
    child->prev.x = child->pos.x;
    child->prev.y = child->pos.y;
}

/* Moves the child one frame by its speed and gravity. */
void effect_child_move(struct EffectChild *child)
{
    child->pos.x += child->speedX;
    child->pos.y += child->speedY + child->gravity;
}

/* Puts the child at pos, at rest. */
void effect_child_set_pos(struct EffectChild *child, struct Vec2 *pos)
{
    child->pos.x = child->prev.x = pos->x;
    child->pos.y = child->prev.y = pos->y;
}

/* Places the child's sprite on screen, relative to the camera. */
void effect_child_place_sprite(struct EffectChild *child, struct Vec2 *camera)
{
    child->sprite->x = (child->pos.x - camera->x) >> 8;
    child->sprite->y = (child->pos.y - camera->y) >> 8;
}

/* Shows the child's sprite (show != 0) or takes it off the screen. Its record is loaded the first time. */
void effect_child_refresh_sprite(struct EffectChild *child, u32 show)
{
    struct Sprite *sprite = child->sprite;

    if (!sprite->gfx.bits.loaded)
    {
        obj_load_record(sprite, child->init.record, -1, NULL, 0);
    }
    if (show != 0)
    {
        sprite_update_cd0(child->sprite);
    }
    else
    {
        obj_release_slots(child->sprite);
    }
}

void effect_child_remove_sprite(struct EffectChild *child)
{
    release_obj_131c(child->sprite);
    child->sprite = NULL;
}

void effect_child_create_sprite(struct EffectChild *child, u32 withSize)
{
    child->sprite = create_obj_de4(0, child->init.spriteId, withSize, -1, -1, -1, -1);
    child->sprite->x = child->pos.x >> 8;
    child->sprite->y = child->pos.y >> 8;
}

s32 effect_child_update(void)
{
    return 0;
}

/* Destructor of a child. flags bit 0: free its memory too. */
void effect_child_destroy(struct EffectChild *child, u32 flags)
{
    child->klass = &gEffectChildClass;
    if (child->sprite != NULL)
    {
        effect_child_remove_sprite(child);
    }
    if (flags & 1)
    {
        heap_free_b(child);
    }
}

/* Constructor of a child that falls through everything. */
struct EffectChild *effect_child_init(struct EffectChild *child, const struct EffectChildInit *init,
                                      s32 gravity)
{
    s32 slotMask;
    s32 id;
    s32 bank;
    u16 index;

    effect_child_setup(child, init, gravity);
    lookup_or_alloc_13b4(0, child->init.spriteId, -1, 1);
    id = child->init.spriteId;
    bank = (id >> 12) & 0xF;
    index = id & 0xFFF;
    find_or_alloc_obj_slots(0, bank << 12 | index, 0, 0, 0, &slotMask, -1);
    return child;
}

/* Runs the scene. State 0 sets it up: both backgrounds, and a child that lands on BG1's ground. State 1
 * moves the child and scrolls the backgrounds to the camera. It never ends by itself. */
s32 effect_state_step(struct EffectState *state, struct EffectScene *scene)
{
    s32 scrollX;
    s32 scrollY;

    switch (state->state)
    {
    case 0:
        gEffectScene = scene;
        {
            register const u8 *tilemap asm("r1");

            scene->tilesA =
                tile_ring_clear_buffers(heap_alloc2(sizeof(struct TileRing), 1, gHeapTagEffectTilesA, 0));
            tilemap = gSceneBgGfxPack + 4;
            tile_ring_init_packed(scene->tilesA, tilemap, 0xE0, 0x20, 0, 0, 0x0600B800, 0);
            scene->tilesB =
                tile_ring_clear_buffers(heap_alloc2(sizeof(struct TileRing), 1, gHeapTagEffectTilesB, 0));
            tilemap = gSceneBgGfxPack + 0x2F34;
            tile_ring_init_packed(scene->tilesB, tilemap, 0xE0, 0x20, 0, 0, 0x0600E800, 0);
        }
        effect_scene_load_bg(scene);
        scene->child =
            effect_ground_child_init(heap_alloc2(sizeof(struct EffectChild), 1, gHeapTagEffectChild, 0),
                                     &gEffectChildInit, scene->tilesA, 0x14);
        OBJ_CALL(scene->child, createSprite, 1);
        OBJ_CALL(scene->child, refreshSprite, 1);
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;
        set_irq_callback(2, effect_scene_copy_tilemaps);
        state->state++;
        break;
    case 1:
        OBJ_CALL(scene->child, update, &scene->camera);
        OBJ_CALL(scene->child, moveBySpeed);
        OBJ_CALL(scene->child, updateSpeed);
        OBJ_CALL(scene->child, placeSprite, &scene->camera);
        scrollX = scene->camera.x >> 8;
        scrollY = scene->camera.y >> 8;
        tile_ring_scroll(scene->tilesA, scrollX, scrollY);
        tile_ring_scroll(scene->tilesB, scrollX, scrollY);
        REG_BUF_BG1HOFS = scrollX;
        REG_BUF_BG1VOFS = scrollY;
        REG_BUF_BG3HOFS = scrollX;
        REG_BUF_BG3VOFS = scrollY;
        break;
    }
    return 0;
}

/* Destructor of the scene's state. flags bit 0: free its memory too (so in the others below). */
void effect_state_destroy(struct EffectState *state, u32 flags)
{
    state->klass = &gEffectStateBaseClass;
    if (flags & 1)
    {
        heap_free_b(state);
    }
}

/* Constructor of the scene's state. */
struct EffectState *effect_state_init(struct EffectState *state)
{
    state->state = 0;
    state->klass = &gEffectStateClass;
    return state;
}

void effect_idle_state_step(void)
{
}

/* Destructor of a state that does nothing. */
void effect_idle_state_destroy(struct EffectState *state, u32 flags)
{
    state->klass = &gEffectStateBaseClass;
    if (flags & 1)
    {
        heap_free_b(state);
    }
}

/* Constructor of a state that does nothing. */
void effect_idle_state_init(struct EffectState *state)
{
    state->state = 0;
    state->klass = &gEffectIdleStateClass;
}

s32 effect_state_base_step(void)
{
    return 0;
}

/* Destructor of the base class of the states. */
void effect_state_base_destroy(struct EffectState *state, u32 flags)
{
    state->klass = &gEffectStateBaseClass;
    if (flags & 1)
    {
        heap_free_b(state);
    }
}

/* Constructor of the base class of the states. */
void effect_state_base_init(struct EffectState *state)
{
    state->klass = &gEffectStateBaseClass;
    state->state = 0;
}

/* VBlank callback of the effect scene: copies both tile maps to VRAM. */
void effect_scene_copy_tilemaps(void)
{
    tile_ring_copy_to_vram(gEffectScene->tilesA);
    tile_ring_copy_to_vram(gEffectScene->tilesB);
}

/* Destructor of an object that owns an object list. flags bit 0: free the owner's memory too. */
void obj_list_owner_destroy(struct ObjListOwner *owner, u32 flags)
{
    owner->klass = &gObjListOwnerClass;
    if (owner->list != NULL)
    {
        OBJ_CALL(owner->list, destroy, 3);
    }
    if (flags & 1)
    {
        heap_free_b(owner);
    }
}

/* Gives the owner an empty list. */
struct ObjListOwner *obj_list_owner_init(struct ObjListOwner *owner)
{
    owner->klass = &gObjListOwnerClass;
    owner->list = obj_list_init(heap_alloc2(sizeof(struct ObjList), 1, gHeapTagOwnedList, 0));
    return owner;
}

void base_obj_nop(void)
{
}

/* Destructor of the root class. flags bit 0: free the object. */
void base_obj_destroy(struct BaseObj *obj, u32 flags)
{
    obj->klass = &gBaseObjClass;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Constructor of the root class. */
void base_obj_init(struct BaseObj *obj)
{
    obj->klass = &gBaseObjClass;
}

/* Shows a banner in the game's language: record `first` + language, or `other`. Both arguments are the sprite */
#define LOAD_BANNER_RECORD(shown, made, first, other)     \
    switch (gSys.lang)                                    \
    {                                                     \
    case 0:                                               \
        obj_load_record(shown, (first), -1, NULL, 0);     \
        break;                                            \
    case 1:                                               \
        obj_load_record(shown, (first) + 1, -1, NULL, 0); \
        break;                                            \
    case 2:                                               \
        obj_load_record(shown, (first) + 2, -1, NULL, 0); \
        break;                                            \
    case 3:                                               \
        obj_load_record(shown, (first) + 3, -1, NULL, 0); \
        break;                                            \
    case 4:                                               \
        obj_load_record(shown, (first) + 4, -1, NULL, 0); \
        break;                                            \
    default:                                              \
        obj_load_record(made, other, -1, NULL, 0);        \
        break;                                            \
    }

/* Sets up a drop banner: its sprite waits 40 pixels above the screen in the middle (x 120) and falls onto y 80 */
#define INIT_DROP_BANNER(banner, sprite_, i, first, other)                                      \
    banner->startX = 0x7800;                                                                    \
    banner->floorY = 0x5000;                                                                    \
    banner->unk24 = 0;                                                                          \
    banner->unk28 = 0;                                                                          \
    banner->timer = 300;                                                                        \
    banner->state = 0;                                                                          \
    for (i = 0; i <= 0; i++)                                                                    \
    {                                                                                           \
        sprite_ = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);                                 \
        banner->parts[i].sprite = sprite_;                                                      \
        LOAD_BANNER_RECORD(banner->parts[i].sprite, sprite_, i * 6 + (first), i * 6 + (other)); \
        sprite_update_cd0(banner->parts[i].sprite);                                             \
        banner->parts[i].x = banner->startX;                                                    \
        banner->parts[i].y = -0x2800;                                                           \
        banner->parts[i].ofsX = 0;                                                              \
        banner->parts[i].ofsY = 0;                                                              \
        banner->parts[i].unkC = 0;                                                              \
        banner->parts[i].speedY = 0;                                                            \
        banner->parts[i].sprite->x = (banner->parts[i].x + banner->parts[i].ofsX) >> 8;         \
        banner->parts[i].sprite->y = (banner->parts[i].y + banner->parts[i].ofsY) >> 8;         \
    }

/* Steps a drop banner. State 0: it falls, and bounces with 2/3 of its speed each time it passes the floor, until
 * the bounce is slower than a pixel per frame. State 1: it rests for 80 frames. Returns 1 when that is over */
#define RETURN_DROP_BANNER_STEP(banner, i)                                                  \
    switch (banner->state)                                                                  \
    {                                                                                       \
    case 0:                                                                                 \
        for (i = 0; i < 1; i++)                                                             \
        {                                                                                   \
            banner->parts[i].speedY += 0x14;                                                \
            banner->parts[i].y += banner->parts[i].speedY;                                  \
            if (banner->parts[i].y > 0x4FFF)                                                \
            {                                                                               \
                banner->parts[i].speedY = -banner->parts[i].speedY * 2 / 3;                 \
                if (banner->parts[i].speedY >> 8 == 0)                                      \
                {                                                                           \
                    banner->timer = 80;                                                     \
                    banner->state = 1;                                                      \
                    return 0;                                                               \
                }                                                                           \
            }                                                                               \
            banner->parts[i].sprite->x = (banner->parts[i].x + banner->parts[i].ofsX) >> 8; \
            banner->parts[i].sprite->y = (banner->parts[i].y + banner->parts[i].ofsY) >> 8; \
        }                                                                                   \
        break;                                                                              \
    case 1:                                                                                 \
        if (--banner->timer <= 0)                                                           \
            return 1;                                                                       \
        break;                                                                              \
    }                                                                                       \
    return 0;

/* Makes the banner that drops in when the game is lost in level 6. */
struct DropBanner *level6_game_over_banner_init(struct DropBanner *banner)
{
    struct Sprite *sprite;
    s32 i;

    INIT_DROP_BANNER(banner, sprite, i, 0x39, 0x3E);
    return banner;
}

s32 level6_game_over_banner_step(struct DropBanner *banner)
{
    s32 i;

    RETURN_DROP_BANNER_STEP(banner, i);
}

/* Releases the banner's sprite. flags bit 0: free the banner too (so in the others below). */
void level6_game_over_banner_destroy(struct DropBanner *banner, u32 flags)
{
    release_obj_131c(banner->parts[0].sprite);
    if (flags & 1)
    {
        heap_free_b(banner);
    }
}

/* Slides the two halves together until the timer runs out, then holds them for 80 frames. Returns 1 when
 * that is over. */
s32 slide_banner_step(struct SlideBanner *banner)
{
    switch (banner->state)
    {
    case 0:
        break;
    case 1:
        banner->timer--;
        if ((s16)banner->timer < 0)
        {
            banner->timer = 0x50;
            banner->state++;
        }
        banner->x[0] += 1000;
        banner->x[1] += -1000;
        banner->sprites[0]->x = (banner->x[0] >> 8) + banner->xOfs[0];
        banner->sprites[1]->x = (banner->x[1] >> 8) + banner->xOfs[1];
        break;
    case 2:
        banner->timer--;
        if ((s16)banner->timer > 0)
            return 0;
        return 1;
    }
    return 0;
}

/* Shows the halves of the banner at the left and right edge of the screen; they meet after 30 frames.
 * Some languages nudge them a few pixels apart. */
void slide_banner_start(struct SlideBanner *banner)
{
    struct Sprite *sprite;
    s32 i;

    for (i = 0; i < 2; i++)
    {
        sprite = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
        banner->sprites[i] = sprite;
        switch (gSys.lang)
        {
        case 0:
            obj_load_record(banner->sprites[i], i * 6 + 0x2E, -1, NULL, 0);
            break;
        case 1:
            obj_load_record(banner->sprites[i], i * 6 + 0x2F, -1, NULL, 0);
            banner->xOfs[0] = -4;
            banner->xOfs[1] = 4;
            break;
        case 2:
            obj_load_record(banner->sprites[i], i * 6 + 0x30, -1, NULL, 0);
            banner->xOfs[0] = -4;
            banner->xOfs[1] = 4;
            break;
        case 3:
            obj_load_record(banner->sprites[i], i * 6 + 0x31, -1, NULL, 0);
            banner->xOfs[0] = -2;
            banner->xOfs[1] = 2;
            break;
        case 4:
            obj_load_record(banner->sprites[i], i * 6 + 0x32, -1, NULL, 0);
            banner->xOfs[0] = -2;
            banner->xOfs[1] = 2;
            break;
        default:
            obj_load_record(sprite, i * 6 + 0x2D, -1, NULL, 0);
            break;
        }
        sprite_update_cd0(banner->sprites[i]);
        banner->x[i] = (i * 15) << 12; /* 0 or 240 px */
        banner->sprites[i]->x = banner->x[i] >> 8;
        banner->sprites[i]->y = 80;
    }
    banner->timer = 30;
    banner->state = 1;
}

/* Releases the halves' sprites. */
void slide_banner_destroy(struct SlideBanner *banner, u32 flags)
{
    s32 i;

    for (i = 0; i < 2; i++)
    {
        if (banner->sprites[i] != NULL)
        {
            release_obj_131c(banner->sprites[i]);
        }
    }
    if (flags & 1)
    {
        heap_free_b(banner);
    }
}

/* Constructor of a slide banner that is not shown yet. */
struct SlideBanner *slide_banner_init(struct SlideBanner *banner)
{
    s32 i;

    for (i = 0; i < 2; i++)
    {
        banner->sprites[i] = NULL;
        banner->x[i] = 0;
    }
    banner->timer = 0;
    banner->state = 0;
    banner->xOfs[0] = 0;
    banner->xOfs[1] = 0;
    return banner;
}

/* Makes a banner that grows in the middle of the screen. */
struct ZoomBanner *zoom_banner_init(struct ZoomBanner *banner)
{
    void *sprite;
    s32 y;

    sprite = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
    banner->sprite = sprite;
    LOAD_BANNER_RECORD(banner->sprite, sprite, 0x22, 0x21);
    sprite_update_cd0(banner->sprite);
    banner->sprite->x = 0x78;
    banner->sprite->y = y = 0x50;
    banner->timer = 0;
    banner->angle = y + 0xB0;
    banner->state = 0;
    return banner;
}

/* Sets both scales of the banner from the sine of phase. */
static inline void zoom_banner_set_scale(struct ZoomBanner *obj, s32 phase)
{
    obj->sprite->scaleX = (gSineTable[phase & 0xFF] / 64) * 2;
    obj->sprite->scaleY = (gSineTable[phase & 0xFF] / 64) * 2;
}

/* The banner's size follows a sine wave: it grows past its full size, eases back a little, then holds for
 * 80 frames. Returns 1 when that is over. */
u32 zoom_banner_step(struct ZoomBanner *banner)
{
    s32 phase = banner->angle >> 8;

    switch (banner->state)
    {
    case 0: /* grow */
        zoom_banner_set_scale(banner, phase);
        banner->angle += 0x200;
        if (phase > 0x40)
        {
            banner->state++;
        }
        break;
    case 1: /* ease back */
        zoom_banner_set_scale(banner, phase);
        banner->angle += 0x400;
        if (phase > 0x60)
        {
            banner->timer = 0x50;
            banner->state++;
        }
        break;
    case 2: /* hold */
        banner->timer -= 1;
        if (banner->timer > 0)
        {
            return 0;
        }
        return 1;
    }
    return 0;
}

void zoom_banner_destroy(struct ZoomBanner *banner, u32 flags)
{
    release_obj_131c(banner->sprite);
    if (flags & 1)
    {
        heap_free_b(banner);
    }
}

/* Makes the banner that drops in when the game is lost in levels 1 to 5. */
struct DropBanner *game_over_banner_init(struct DropBanner *banner)
{
    struct Sprite *sprite;
    s32 i;

    INIT_DROP_BANNER(banner, sprite, i, 0x4B, 0x4A);
    return banner;
}

s32 game_over_banner_step(struct DropBanner *banner)
{
    s32 i;

    RETURN_DROP_BANNER_STEP(banner, i);
}

void game_over_banner_destroy(struct DropBanner *banner, u32 flags)
{
    release_obj_131c(banner->parts[0].sprite);
    if (flags & 1)
    {
        heap_free_b(banner);
    }
}
