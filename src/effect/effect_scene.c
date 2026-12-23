/* The tile ring (a background that scrolls over a map larger than its tile map, and where that map's ground
 * is), * its unused test (one object that falls onto such a map), and the banners at the end of a level of
 * the mine * cart game. */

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
#include "scene/cart_common.h"
#include "struct/sprite.h"
#include "struct/cart_obj.h"

#define TILEMAP_ROWS 32
#define TILE_NUM_MASK 0x3FF /* BG tilemap entry: tile number */
#define TILE_HFLIP 0x400 /* BG tilemap entry: horizontal flip */

extern const u8 gHeapTagTileRing[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);
extern const u8 gHeapTagRingTestBg[];
extern const u8 gHeapTagRingTestTilesA[];
extern const u8 gHeapTagRingTestTilesB[];
extern const u8 gHeapTagRingTestObj[];
extern const u8 gHeapTagOwnedList[];
extern const u8 gHeapTagRingTestState[];
extern const u8 gHeapTagRingTestDrawTask[];
extern const struct RingTestObjInit gRingTestObjInit;
extern struct RingTest *gRingTest;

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
    *pMapBuf = heap_new_array(mapH * mapW * sizeof(u16), 1, gHeapTagTileRing, 0);
    pColTable = &ring->surfaces;
    *pColTable = heap_new_array(mapW * sizeof(struct Surface), 1, gHeapTagTileRing, 0);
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
            u16 srcCol = (ring->tileCol + 32) % ring->mapW;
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
            u16 srcRow = (ring->tileRow + 32) % ring->mapH;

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

/* tile_ring_surface_below, which its caller has inline */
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

    surface = scan_rows_from(ring, x, (ypos >> 8) - 24);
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
    DmaCopy32(3, ring->ring, ring->vramDest, sizeof(ring->ring));
}

/* Frees the unpacked map and the table of the ground. */
void tile_ring_free_buffers(struct TileRing *ring)
{
    if (ring->mapBuf != NULL)
    {
        heap_delete_array(ring->mapBuf);
        ring->mapBuf = NULL;
    }
    if (ring->surfaces != NULL)
    {
        heap_delete_array(ring->surfaces);
        ring->surfaces = NULL;
    }
}

/* Frees the ring's buffers. flags bit 0: the ring too. */
void tile_ring_destroy(struct TileRing *ring, u32 flags)
{
    tile_ring_free_buffers(ring);
    if (flags & 1)
        heap_delete(ring);
}

/* Constructor of a ring that has no buffers yet. */
struct TileRing *tile_ring_clear_buffers(struct TileRing *ring)
{
    ring->mapBuf = NULL;
    ring->surfaces = NULL;
    return ring;
}

static inline void ring_test_tear_down(struct RingTest *scene, u32 flags)
{
    scene->task.vtable = &gRingTestClass;
    if (scene->frameTask != NULL)
        task_remove(scene->frameTask, 3);
    if (scene->state != NULL)
        OBJ_CALL(scene->state, destroy, 3);
    task_remove(&scene->task, flags);
}

/* Ends when its state says so or SELECT is pressed. */
void ring_test_update(struct RingTest *scene)
{
    if (gSys.keys[0].pressed & SELECT_BUTTON)
    {
        if (scene != NULL)
            ring_test_tear_down(scene, 3);
        return;
    }
    if (OBJ_CALL(scene->state, step, scene) != 0)
    {
        if (scene != NULL)
            ring_test_tear_down(scene, 3);
    }
}

/* Draws the sprites. */
void ring_test_draw_task_update(void)
{
    u16 *oam;

    oam = gSys.oamCur;
    sprites_step_anims();
    sprites_draw();
    WRITE_OAM_NODES(oam);
    gSys.oamCur = oam;
}

void ring_test_destroy(struct RingTest *scene, u32 flags)
{
    ring_test_tear_down(scene, flags);
}

struct RingTest *ring_test_init(struct RingTest *scene, u8 prio, const u8 *tag)
{
    struct Task *frameTask;

    task_insert(&scene->task, prio, tag);
    scene->task.vtable = &gRingTestClass;
    frameTask = heap_new(sizeof(struct Task), 1, gHeapTagRingTestDrawTask, 0);
    task_insert(frameTask, 8, gHeapTagRingTestDrawTask);
    frameTask->vtable = &gRingTestDrawTaskClass;
    scene->frameTask = frameTask;
    frameTask->parent = &scene->task;
    scene->state = ring_test_state_init(heap_new(sizeof(struct RingTestState), 1, gHeapTagRingTestState, 0));
    scene->camera.x = 0;
    scene->camera.y = 0;
    scene->unk40 = 0;
    scene->unk44 = 0;
    REG_BUF_BLDCNT = BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN;
    REG_BUF_BLDY = 0x1F;
    return scene;
}

void ring_test_load_bg(struct RingTest *scene)
{
    const u8 *packed = gCartTilesPack + 0x81F4;
    u8 *tiles = heap_new_array(read_packed_length(packed), 1, gHeapTagRingTestBg, 0);

    gRamDecompressRoutine(packed, tiles);
    CpuFastCopy(tiles, (void *)VRAM, 0x8000);
    if (tiles != NULL)
        heap_delete_array(tiles);
    CpuFastCopy(gCartPalette, BG_PALETTE(0), 0x200);
    BG_PALETTE(0)[0] = 0x190; /* backdrop colour */
    /* the BG1CNT and BG3CNT shadows */
    REG_BUF_BG1CNT = BGCNT_SCREENBASE(23) | BGCNT_PRIORITY(1);
    REG_BUF_BG3CNT = BGCNT_SCREENBASE(29) | BGCNT_PRIORITY(2);
    REG_BUF_DISPCNT |= DISPCNT_BG1_ON | DISPCNT_BG3_ON;
    gSys.bgPalDirty |= 0x7FFF;
}

u32 ring_test_obj_in_view(struct RingTest *scene, struct RingTestObj *child)
{
    if (child->pos.x < scene->camera.x - (32 << 8))
        return 0;
    if (child->pos.x > scene->camera.x + ((SCREEN_WIDTH + 32) << 8))
        return 0;
    if (child->pos.y < scene->camera.y)
        return 0;
    if (child->pos.y > scene->camera.y + (SCREEN_HEIGHT << 8))
        return 0;
    return 1;
}

struct Task *ring_test_draw_task_init(struct Task *task, u8 prio, const u8 *tag)
{
    task_insert(task, prio, tag);
    task->vtable = &gRingTestDrawTaskClass;
    return task;
}

/* It stops on the ground. */
void ring_test_ground_obj_move(struct RingTestObj *child)
{
    s32 groundY;

    child->pos.x += child->speedX;
    child->pos.y += child->speedY + child->gravity;
    groundY = tile_ring_ground_y(child->ground, child->pos.x) << 8;
    if (child->pos.y > groundY)
        child->pos.y = groundY;
}

void ring_test_ground_obj_update(void)
{
}

static inline void ring_test_obj_setup(struct RingTestObj *child, const struct RingTestObjInit *init,
                                       s32 gravity)
{
    child->klass = &gRingTestObjClass;
    child->gravity = gravity;
    child->init = *init;
    child->sprite = NULL;
    child->pos.x = child->prev.x = child->init.x << 8;
    child->pos.y = child->prev.y = child->init.y << 8;
    child->speedX = 0;
    child->speedY = 0;
}

static inline void load_child_gfx(struct RingTestObj *child)
{
    u16 slotMask;
    s32 id;
    s32 bank;
    u16 index;

    sprite_load_tiles(0, child->init.spriteId, -1, 1);
    id = child->init.spriteId;
    bank = (id >> 12) & 0xF;
    index = id & 0xFFF;
    obj_palettes_load(0, bank << 12 | index, 0, 0, 0, &slotMask, -1);
}

struct RingTestObj *ring_test_ground_obj_init(struct RingTestObj *child, const struct RingTestObjInit *init,
                                              struct TileRing *ground, s32 gravity)
{
    ring_test_obj_setup(child, init, gravity);
    load_child_gfx(child);
    child->klass = &gRingTestGroundObjClass;
    child->ground = ground;
    return child;
}

/* Sets the speed to how far it moved since the last call. */
void ring_test_obj_update_speed(struct RingTestObj *child)
{
    child->speedX = child->pos.x - child->prev.x;
    child->speedY = child->pos.y - child->prev.y;
    child->prev.x = child->pos.x;
    child->prev.y = child->pos.y;
}

void ring_test_obj_move(struct RingTestObj *child)
{
    child->pos.x += child->speedX;
    child->pos.y += child->speedY + child->gravity;
}

void ring_test_obj_set_pos(struct RingTestObj *child, struct Vec2 *pos)
{
    child->pos.x = child->prev.x = pos->x;
    child->pos.y = child->prev.y = pos->y;
}

void ring_test_obj_place_sprite(struct RingTestObj *child, struct Vec2 *camera)
{
    child->sprite->x = (child->pos.x - camera->x) >> 8;
    child->sprite->y = (child->pos.y - camera->y) >> 8;
}

void ring_test_obj_refresh_sprite(struct RingTestObj *child, u32 show)
{
    struct Sprite *sprite = child->sprite;

    if (!sprite->gfx.bits.loaded)
        sprite_set_anim(sprite, child->init.record, -1, NULL, 0);
    if (show != 0)
        sprite_turn_on(child->sprite);
    else
        sprite_turn_off(child->sprite);
}

void ring_test_obj_remove_sprite(struct RingTestObj *child)
{
    sprite_delete(child->sprite);
    child->sprite = NULL;
}

void ring_test_obj_create_sprite(struct RingTestObj *child, u32 withSize)
{
    child->sprite = sprite_new(0, child->init.spriteId, withSize, -1, -1, -1, -1);
    child->sprite->x = child->pos.x >> 8;
    child->sprite->y = child->pos.y >> 8;
}

s32 ring_test_obj_update(void)
{
    return 0;
}

void ring_test_obj_destroy(struct RingTestObj *child, u32 flags)
{
    child->klass = &gRingTestObjClass;
    if (child->sprite != NULL)
        ring_test_obj_remove_sprite(child);
    if (flags & 1)
        heap_delete(child);
}

struct RingTestObj *ring_test_obj_init(struct RingTestObj *child, const struct RingTestObjInit *init,
                                       s32 gravity)
{
    u16 slotMask;
    s32 id;
    s32 bank;
    u16 index;

    ring_test_obj_setup(child, init, gravity);
    sprite_load_tiles(0, child->init.spriteId, -1, 1);
    id = child->init.spriteId;
    bank = (id >> 12) & 0xF;
    index = id & 0xFFF;
    obj_palettes_load(0, bank << 12 | index, 0, 0, 0, &slotMask, -1);
    return child;
}

/* Sets up both backgrounds and the object in the first frame, then lets the object fall. It never ends by
 * itself. */
s32 ring_test_state_step(struct RingTestState *state, struct RingTest *scene)
{
    s32 scrollX;
    s32 scrollY;

    switch (state->state)
    {
    case 0:
        gRingTest = scene;
        {
            register const u8 *tilemap asm("r1");

            scene->tilesA =
                tile_ring_clear_buffers(heap_new(sizeof(struct TileRing), 1, gHeapTagRingTestTilesA, 0));
            tilemap = gCartTilesPack + 4;
            tile_ring_init_packed(scene->tilesA, tilemap, 0xE0, 0x20, 0, 0, 0x0600B800, 0);
            scene->tilesB =
                tile_ring_clear_buffers(heap_new(sizeof(struct TileRing), 1, gHeapTagRingTestTilesB, 0));
            tilemap = gCartTilesPack + 0x2F34;
            tile_ring_init_packed(scene->tilesB, tilemap, 0xE0, 0x20, 0, 0, 0x0600E800, 0);
        }
        ring_test_load_bg(scene);
        scene->child =
            ring_test_ground_obj_init(heap_new(sizeof(struct RingTestObj), 1, gHeapTagRingTestObj, 0),
                                      &gRingTestObjInit, scene->tilesA, 0x14);
        OBJ_CALL(scene->child, createSprite, 1);
        OBJ_CALL(scene->child, refreshSprite, 1);
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;
        set_irq_callback(IRQ_SLOT_VBLANK, ring_test_copy_tilemaps);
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

void ring_test_state_destroy(struct RingTestState *state, u32 flags)
{
    state->klass = &gRingTestStateBaseClass;
    if (flags & 1)
        heap_delete(state);
}

struct RingTestState *ring_test_state_init(struct RingTestState *state)
{
    state->state = 0;
    state->klass = &gRingTestStateClass;
    return state;
}

void ring_test_idle_state_step(void)
{
}

void ring_test_idle_state_destroy(struct RingTestState *state, u32 flags)
{
    state->klass = &gRingTestStateBaseClass;
    if (flags & 1)
        heap_delete(state);
}

void ring_test_idle_state_init(struct RingTestState *state)
{
    state->state = 0;
    state->klass = &gRingTestIdleStateClass;
}

s32 ring_test_state_base_step(void)
{
    return 0;
}

void ring_test_state_base_destroy(struct RingTestState *state, u32 flags)
{
    state->klass = &gRingTestStateBaseClass;
    if (flags & 1)
        heap_delete(state);
}

void ring_test_state_base_init(struct RingTestState *state)
{
    state->klass = &gRingTestStateBaseClass;
    state->state = 0;
}

void ring_test_copy_tilemaps(void)
{
    tile_ring_copy_to_vram(gRingTest->tilesA);
    tile_ring_copy_to_vram(gRingTest->tilesB);
}

void obj_list_owner_destroy(struct ObjListOwner *owner, u32 flags)
{
    owner->klass = &gObjListOwnerClass;
    if (owner->list != NULL)
        OBJ_CALL(owner->list, destroy, 3);
    if (flags & 1)
        heap_delete(owner);
}

struct ObjListOwner *obj_list_owner_init(struct ObjListOwner *owner)
{
    owner->klass = &gObjListOwnerClass;
    owner->list = obj_list_init(heap_new(sizeof(struct ObjList), 1, gHeapTagOwnedList, 0));
    return owner;
}

void base_obj_nop(void)
{
}

void base_obj_destroy(struct BaseObj *obj, u32 flags)
{
    obj->klass = &gBaseObjClass;
    if (flags & 1)
        heap_delete(obj);
}

void base_obj_init(struct BaseObj *obj)
{
    obj->klass = &gBaseObjClass;
}

/* The first animation of SPRITE_CART_BANNERS for each banner; one more for each language */
#define BANNER_ANIM_CLEARED 0x22
#define BANNER_ANIM_LEVEL_CLEAR 0x2E /* its second word is 6 further */
#define BANNER_ANIM_ENDLESS_OVER 0x39
#define BANNER_ANIM_GAME_OVER 0x4B

#define BANNER_HOLD_FRAMES 80
#define BANNER_Y 80

/* Shows a banner in the language of the game, `first` is the English one; `other` cannot happen. `shown` and
 * `made` are both the sprite. */
#define BANNER_SET_LANGUAGE(shown, made, first, other)    \
    switch (gSys.lang)                                    \
    {                                                     \
    case 0:                                               \
        sprite_set_anim(shown, (first), -1, NULL, 0);     \
        break;                                            \
    case 1:                                               \
        sprite_set_anim(shown, (first) + 1, -1, NULL, 0); \
        break;                                            \
    case 2:                                               \
        sprite_set_anim(shown, (first) + 2, -1, NULL, 0); \
        break;                                            \
    case 3:                                               \
        sprite_set_anim(shown, (first) + 3, -1, NULL, 0); \
        break;                                            \
    case 4:                                               \
        sprite_set_anim(shown, (first) + 4, -1, NULL, 0); \
        break;                                            \
    default:                                              \
        sprite_set_anim(made, other, -1, NULL, 0);        \
        break;                                            \
    }

#define DROP_BANNER_PLACE_PART(part)                  \
    (part).sprite->x = ((part).x + (part).ofsX) >> 8; \
    (part).sprite->y = ((part).y + (part).ofsY) >> 8

/* A banner that waits above the middle of the screen */
#define DROP_BANNER_INIT(banner, first, other)                                                \
    banner->startX = SCREEN_WIDTH / 2 << 8;                                                   \
    banner->floorY = BANNER_Y << 8;                                                           \
    banner->unk24 = 0;                                                                        \
    banner->unk28 = 0;                                                                        \
    banner->timer = 300;                                                                      \
    banner->state = DROP_BANNER_FALL;                                                         \
    for (i = 0; i < DROP_BANNER_PARTS; i++)                                                   \
    {                                                                                         \
        sprite = sprite_new(4, SPRITE_CART_BANNERS, 1, -1, -1, -1, -1);                       \
        banner->parts[i].sprite = sprite;                                                     \
        BANNER_SET_LANGUAGE(banner->parts[i].sprite, sprite, i * 6 + (first), i * 6 + other); \
        sprite_turn_on(banner->parts[i].sprite);                                              \
        banner->parts[i].x = banner->startX;                                                  \
        banner->parts[i].y = -(40 << 8);                                                      \
        banner->parts[i].ofsX = 0;                                                            \
        banner->parts[i].ofsY = 0;                                                            \
        banner->parts[i].unkC = 0;                                                            \
        banner->parts[i].speedY = 0;                                                          \
        DROP_BANNER_PLACE_PART(banner->parts[i]);                                             \
    }

/* It falls and bounces with 2/3 of its speed until a bounce is slower than a pixel a frame, then it rests.
 * Returns 1 when that is over. */
#define DROP_BANNER_STEP(banner)                                            \
    switch (banner->state)                                                  \
    {                                                                       \
    case DROP_BANNER_FALL:                                                  \
        for (i = 0; i < DROP_BANNER_PARTS; i++)                             \
        {                                                                   \
            banner->parts[i].speedY += 20;                                  \
            banner->parts[i].y += banner->parts[i].speedY;                  \
            if (banner->parts[i].y >= BANNER_Y << 8)                        \
            {                                                               \
                banner->parts[i].speedY = -banner->parts[i].speedY * 2 / 3; \
                if (banner->parts[i].speedY >> 8 == 0)                      \
                {                                                           \
                    banner->timer = BANNER_HOLD_FRAMES;                     \
                    banner->state = DROP_BANNER_REST;                       \
                    return 0;                                               \
                }                                                           \
            }                                                               \
            DROP_BANNER_PLACE_PART(banner->parts[i]);                       \
        }                                                                   \
        break;                                                              \
    case DROP_BANNER_REST:                                                  \
        if (--banner->timer <= 0)                                           \
            return 1;                                                       \
        break;                                                              \
    }                                                                       \
    return 0

/* The banner of a lost game in the endless level */
struct DropBanner *endless_over_banner_init(struct DropBanner *banner)
{
    struct Sprite *sprite;
    s32 i;

    DROP_BANNER_INIT(banner, BANNER_ANIM_ENDLESS_OVER, 0x3E);
    return banner;
}

s32 endless_over_banner_step(struct DropBanner *banner)
{
    s32 i;

    DROP_BANNER_STEP(banner);
}

void endless_over_banner_destroy(struct DropBanner *banner, u32 flags)
{
    sprite_delete(banner->parts[0].sprite);
    if (flags & 1)
        heap_delete(banner);
}

/* Returns 1 when it has been shown long enough. */
s32 slide_banner_step(struct SlideBanner *banner)
{
    switch (banner->state)
    {
    case SLIDE_BANNER_NONE:
        break;
    case SLIDE_BANNER_MEET:
        if ((s16)--banner->timer < 0)
        {
            banner->timer = BANNER_HOLD_FRAMES;
            banner->state++;
        }
        banner->x[0] += 1000;
        banner->x[1] -= 1000;
        banner->sprites[0]->x = (banner->x[0] >> 8) + banner->xOfs[0];
        banner->sprites[1]->x = (banner->x[1] >> 8) + banner->xOfs[1];
        break;
    case SLIDE_BANNER_HOLD:
        if ((s16)--banner->timer > 0)
            return 0;
        return 1;
    }
    return 0;
}

void slide_banner_start(struct SlideBanner *banner)
{
    s32 i;

    for (i = 0; i < 2; i++)
    {
        banner->sprites[i] = sprite_new(4, SPRITE_CART_BANNERS, 1, -1, -1, -1, -1);
        switch (gSys.lang)
        {
        case 0:
            sprite_set_anim(banner->sprites[i], i * 6 + BANNER_ANIM_LEVEL_CLEAR, -1, NULL, 0);
            break;
        case 1:
            sprite_set_anim(banner->sprites[i], i * 6 + BANNER_ANIM_LEVEL_CLEAR + 1, -1, NULL, 0);
            banner->xOfs[0] = -4;
            banner->xOfs[1] = 4;
            break;
        case 2:
            sprite_set_anim(banner->sprites[i], i * 6 + BANNER_ANIM_LEVEL_CLEAR + 2, -1, NULL, 0);
            banner->xOfs[0] = -4;
            banner->xOfs[1] = 4;
            break;
        case 3:
            sprite_set_anim(banner->sprites[i], i * 6 + BANNER_ANIM_LEVEL_CLEAR + 3, -1, NULL, 0);
            banner->xOfs[0] = -2;
            banner->xOfs[1] = 2;
            break;
        case 4:
            sprite_set_anim(banner->sprites[i], i * 6 + BANNER_ANIM_LEVEL_CLEAR + 4, -1, NULL, 0);
            banner->xOfs[0] = -2;
            banner->xOfs[1] = 2;
            break;
        default:
            sprite_set_anim(banner->sprites[i], i * 6 + 0x2D, -1, NULL, 0);
            break;
        }
        sprite_turn_on(banner->sprites[i]);
        banner->x[i] = i * (SCREEN_WIDTH << 8);
        banner->sprites[i]->x = banner->x[i] >> 8;
        banner->sprites[i]->y = BANNER_Y;
    }
    banner->timer = 30;
    banner->state = SLIDE_BANNER_MEET;
}

void slide_banner_destroy(struct SlideBanner *banner, u32 flags)
{
    s32 i;

    for (i = 0; i < 2; i++)
    {
        if (banner->sprites[i] != NULL)
            sprite_delete(banner->sprites[i]);
    }
    if (flags & 1)
        heap_delete(banner);
}

struct SlideBanner *slide_banner_init(struct SlideBanner *banner)
{
    s32 i;

    for (i = 0; i < 2; i++)
    {
        banner->sprites[i] = NULL;
        banner->x[i] = 0;
    }
    banner->timer = 0;
    banner->state = SLIDE_BANNER_NONE;
    banner->xOfs[0] = 0;
    banner->xOfs[1] = 0;
    return banner;
}

struct ZoomBanner *zoom_banner_init(struct ZoomBanner *banner)
{
    struct Sprite *sprite;

    sprite = sprite_new(4, SPRITE_CART_BANNERS, 1, -1, -1, -1, -1);
    banner->sprite = sprite;
    BANNER_SET_LANGUAGE(banner->sprite, sprite, BANNER_ANIM_CLEARED, 0x21);
    sprite_turn_on(banner->sprite);
    banner->sprite->x = SCREEN_WIDTH / 2;
    banner->sprite->y = BANNER_Y;
    banner->timer = 0;
    banner->angle = 0x100;
    banner->state = ZOOM_BANNER_GROW;
    return banner;
}

static inline void zoom_banner_set_scale(struct ZoomBanner *obj, s32 phase)
{
    obj->sprite->scaleX = (gSineTable[phase & 0xFF] / 64) * 2;
    obj->sprite->scaleY = (gSineTable[phase & 0xFF] / 64) * 2;
}

/* It grows past its full size and shrinks back a little. Returns 1 when it has been shown long enough. */
u32 zoom_banner_step(struct ZoomBanner *banner)
{
    s32 phase = banner->angle >> 8;

    switch (banner->state)
    {
    case ZOOM_BANNER_GROW:
        zoom_banner_set_scale(banner, phase);
        banner->angle += 0x200;
        if (phase > 0x40)
            banner->state++;
        break;
    case ZOOM_BANNER_SHRINK:
        zoom_banner_set_scale(banner, phase);
        banner->angle += 0x400;
        if (phase > 0x60)
        {
            banner->timer = BANNER_HOLD_FRAMES;
            banner->state++;
        }
        break;
    case ZOOM_BANNER_HOLD:
        if (--banner->timer > 0)
            return 0;
        return 1;
    }
    return 0;
}

void zoom_banner_destroy(struct ZoomBanner *banner, u32 flags)
{
    sprite_delete(banner->sprite);
    if (flags & 1)
        heap_delete(banner);
}

/* The banner of a lost game in the other levels */
struct DropBanner *game_over_banner_init(struct DropBanner *banner)
{
    struct Sprite *sprite;
    s32 i;

    DROP_BANNER_INIT(banner, BANNER_ANIM_GAME_OVER, 0x4A);
    return banner;
}

s32 game_over_banner_step(struct DropBanner *banner)
{
    s32 i;

    DROP_BANNER_STEP(banner);
}

void game_over_banner_destroy(struct DropBanner *banner, u32 flags)
{
    sprite_delete(banner->parts[0].sprite);
    if (flags & 1)
        heap_delete(banner);
}
