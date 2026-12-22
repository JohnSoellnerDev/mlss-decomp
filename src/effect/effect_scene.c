/* Effect scene: the scrolling tile ring with its ground lookups, the effect scene setup, and
 * the drop, banner and sliding-sprite effects. */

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

extern const u8 gHeapTagTileRing[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);

/* Sets up the tile ring for a packed map: unpacks the map into a heap buffer, allocates the per-column table, and fills the ring's 32x32 tiles from the map at the camera's tile position (x, y in pixels).
 * Takes the same arguments as tile_ring_init; surfaces goes unused, as the column table is allocated here. */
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
    cursor = ring->cursor;
    for (row = 0; row < 32; row++)
    {
        for (col = 0; col < 32; col++)
        {
            ring->ring[cursor.row * 32 + cursor.col] =
                ring->srcMap[(ring->tileRow + row) * ring->mapW + (col + ring->tileCol)];
            cursor.col++;
        }
        cursor.row++;
    }
}

/* Fills the whole 32x32 tile ring from srcMap (mapW x mapH tiles, already unpacked) at the camera's
 * tile position (x, y in pixels), and sets the ring's position and cursor to match. tile_ring_init_packed
 * does the same after unpacking. */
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
    cursor = ring->cursor;
    for (row = 0; row < 32; row++)
    {
        for (col = 0; col < 32; col++)
        {
            ring->ring[cursor.row * 32 + cursor.col] =
                ring->srcMap[(ring->tileRow + row) * ring->mapW + (col + ring->tileCol)];
            cursor.col++;
        }
        cursor.row++;
    }
}

/* Scrolls the tile ring to the new camera position (x, y in pixels): each tile column or row that scrolls
 * into view is copied from the source map into the ring, wrapping around the ring's 32x32 tiles, and the
 * ring's cursor moves with it. */
void tile_ring_scroll(struct TileRing *obj, u32 x, u32 y)
{
    struct RingCursor cursor;
    s32 i;

    if (x > obj->lastX)
    {
        while ((x >> 3) != obj->tileCol)
        {
            u16 srcCol = (obj->tileCol + 0x20) % obj->mapW;
            u16 srcRow = obj->tileRow % obj->mapH;

            cursor = obj->cursor;
            cursor.col += 32;
            for (i = 0; i < 32; i++)
            {
                obj->ring[cursor.row * 32 + cursor.col] = obj->srcMap[(s16)srcRow * obj->mapW + (s16)srcCol];
                cursor.row++;
                srcRow = ((s16)srcRow + 1) % obj->mapH;
            }
            obj->cursor.col++;
            obj->tileCol++;
        }
    }
    else if (x < obj->lastX)
    {
        while ((x >> 3) != obj->tileCol)
        {
            u16 srcCol = (obj->tileCol - 1) % obj->mapW;
            u16 srcRow = obj->tileRow % obj->mapH;

            cursor = obj->cursor;
            cursor.col--;
            for (i = 0; i < 32; i++)
            {
                obj->ring[cursor.row * 32 + cursor.col] = obj->srcMap[(s16)srcRow * obj->mapW + (s16)srcCol];
                cursor.row++;
                srcRow = ((s16)srcRow + 1) % obj->mapH;
            }
            obj->cursor.col--;
            obj->tileCol--;
        }
    }

    if (y > obj->lastY)
    {
        while ((y >> 3) != obj->tileRow)
        {
            u16 srcCol = obj->tileCol % obj->mapW;
            u16 srcRow = (obj->tileRow + 0x20) % obj->mapH;

            cursor = obj->cursor;
            cursor.row += 32;
            for (i = 0; i < 32; i++)
            {
                obj->ring[cursor.row * 32 + cursor.col] = obj->srcMap[(s16)srcRow * obj->mapW + (s16)srcCol];
                cursor.col++;
                srcCol = ((s16)srcCol + 1) % obj->mapW;
            }
            obj->cursor.row++;
            obj->tileRow++;
        }
    }
    else if (y < obj->lastY)
    {
        while ((y >> 3) != obj->tileRow)
        {
            u16 srcCol = obj->tileCol % obj->mapW;
            u16 srcRow = (obj->tileRow - 1) % obj->mapH;

            cursor = obj->cursor;
            cursor.row--;
            for (i = 0; i < 32; i++)
            {
                obj->ring[cursor.row * 32 + cursor.col] = obj->srcMap[(s16)srcRow * obj->mapW + (s16)srcCol];
                cursor.col++;
                srcCol = ((s16)srcCol + 1) % obj->mapW;
            }
            obj->cursor.row--;
            obj->tileRow--;
        }
    }

    obj->lastX = x;
    obj->lastY = y;
    obj->tileCol = obj->lastX / 8;
    obj->tileRow = obj->lastY / 8;
}

#define TILEMAP_ROWS 32
#define TILE_NUM_MASK 0x3FF /* BG tilemap entry: tile number */
#define TILE_HFLIP 0x400    /* BG tilemap entry: horizontal flip */

extern const u8 gHeapTagEffectBg[];
extern const u8 gHeapTagEffectTilesA[];
extern const u8 gHeapTagEffectTilesB[];
extern const u8 gHeapTagEffectChild[];
extern const u8 gHeapTagOwnedList[];
extern const u8 gHeapTagEffectState[];
extern const u8 gHeapTagObjectPass[];
extern const struct EffectChildInit gEffectChildInit;
extern struct EffectScene *gEffectScene;

static inline s32 surface_row(const struct Surface *surface)
{
    return surface->row;
}

static inline s32 surface_kind(const struct Surface *surface)
{
    return surface->kind;
}

/* Classifies the surface of a tile in map row `row`: solid for the solid tile codes, a slope (mirrored
   when the tile is flipped horizontally) for the slope codes. Any other tile is solid too, but with
   row set to TILEMAP_ROWS (no row). */
struct Surface tile_ring_tile_surface(void *obj, u16 tile, s32 row)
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

/* Scans tilemap column `col` from the top for the first ground tile and returns its row and
 * surface kind (a slope's kind depends on its horizontal flip), or row 32 when there is none. */
struct Surface tile_ring_scan_column(struct TileRing *obj, u32 col)
{
    struct Surface result;
    s32 row;

    for (row = 0; row < TILEMAP_ROWS; row++)
    {
        u16 tile = obj->srcMap[obj->mapW * row + col];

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

/* Returns the ground's y in pixels under x = pos (24.8 fixed point): the top row of the column's
 * surface entry (tile_ring_scan_surfaces, columns wrap at mapW) times 8, plus how far the
 * slope's top has dropped at x within the tile. */
s16 tile_ring_ground_y(struct TileRing *obj, s32 pos)
{
    s32 x = pos >> 8;
    struct Surface surface;

    surface = obj->surfaces[(s16)(((u32)x >> 3) % obj->mapW)];
    switch (surface_kind(&surface))
    {
    case SURFACE_SOLID:
        return surface_row(&surface) * 8;
    case SURFACE_SLOPE: /* 0 to 7 */
    {
        s32 top = surface_row(&surface) * 8;

        return top + x % 8;
    }
    case SURFACE_SLOPE_FLIPPED: /* 8 to 1 */
    {
        s32 top = surface_row(&surface) * 8 + 8;

        return top - x % 8;
    }
    case SURFACE_SLOPE2_B_FLIPPED: /* 8 to 5 */
    {
        s32 top = surface_row(&surface) * 8;
        s32 rise = x % 8 / 2 - 8;

        return top - rise;
    }
    case SURFACE_SLOPE2_A_FLIPPED: /* 4 to 1 */
    {
        s32 top = surface_row(&surface) * 8 + 4;

        return top - x % 8 / 2;
    }
    case SURFACE_SLOPE2_A: /* 0 to 3 */
    {
        s32 top = surface_row(&surface) * 8;

        return top + x % 8 / 2;
    }
    case SURFACE_SLOPE2_B: /* 4 to 7 */
    {
        s32 top = surface_row(&surface) * 8;
        s32 drop = x % 8 / 2 + 4;

        return top + drop;
    }
    }
    return surface_row(&surface) * 8;
}

static inline u16 ring_tile(struct TileRing *ring, u32 x, s32 row)
{
    return ring->srcMap[ring->mapW * row + (x >> 3)];
}

/* Scans the tilemap column at x down from row y >> 3 for the first ground tile (inlined copy of
   tile_ring_surface_below). */
static inline struct Surface scan_rows_from(struct TileRing *obj, u32 x, u32 y)
{
    s32 row;
    struct Surface result;
    s16 col = (x >> 3) % obj->mapW;

    for (row = y >> 3; row < TILEMAP_ROWS; row++)
    {
        u16 tile = ring_tile(obj, x, row);

        result = tile_ring_tile_surface(obj, tile, row);
        if (result.row != TILEMAP_ROWS)
            return result;
    }

    return result;
}

s16 tile_ring_ground_y_below(struct TileRing *obj, s32 xpos, s32 ypos)
{
    s32 x = xpos >> 8;
    struct Surface surface;

    surface = scan_rows_from(obj, x, (ypos >> 8) - 0x18);
    switch (surface_kind(&surface))
    {
    case SURFACE_SOLID:
        return surface_row(&surface) * 8;
    case SURFACE_SLOPE: /* 0 to 7 */
    {
        s32 top = surface_row(&surface) * 8;

        return top + x % 8;
    }
    case SURFACE_SLOPE_FLIPPED: /* 8 to 1 */
    {
        s32 top = surface_row(&surface) * 8 + 8;

        return top - x % 8;
    }
    case SURFACE_SLOPE2_B_FLIPPED: /* 8 to 5 */
    {
        s32 top = surface_row(&surface) * 8;
        s32 rise = x % 8 / 2 - 8;

        return top - rise;
    }
    case SURFACE_SLOPE2_A_FLIPPED: /* 4 to 1 */
    {
        s32 top = surface_row(&surface) * 8 + 4;

        return top - x % 8 / 2;
    }
    case SURFACE_SLOPE2_A: /* 0 to 3 */
    {
        s32 top = surface_row(&surface) * 8;

        return top + x % 8 / 2;
    }
    case SURFACE_SLOPE2_B: /* 4 to 7 */
    {
        s32 top = surface_row(&surface) * 8;
        s32 drop = x % 8 / 2 + 4;

        return top + drop;
    }
    }
    return surface_row(&surface) * 8;
}

/* Returns the slope step (0, +-0x10 or +-0x20) of the surface kind that the tile column at
   pos has in surfaces (see enum SurfaceKind). */
s32 tile_ring_slope_step(struct TileRing *obj, s32 pos)
{
    struct Surface entry;
    s32 kind;

    entry = obj->surfaces[(s16)(((u32)(pos >> 8) >> 3) % obj->mapW)];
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

/* Returns the 8-bit angle of the view line between two positions x and y on obj's view: the rows at x and y
 * are projected with tile_ring_ground_y, and arc_tan2 turns their offset and the horizontal span (y - x) into an angle. */
s32 tile_ring_ground_angle(struct TileRing *obj, s32 x, s32 y)
{
    s16 rowX = tile_ring_ground_y(obj, x);
    s16 rowY = tile_ring_ground_y(obj, y);

    return arc_tan2((y - x) >> 8, rowY - rowX) >> 8;
}

/* Fills the per-column surface table (surfaces) with tile_ring_scan_column's entry
 * for each tile column. */
void tile_ring_scan_surfaces(struct TileRing *obj)
{
    struct Surface *table;
    struct Surface *entry;
    s32 col;

    for (col = 0; col < obj->mapW; col++)
    {
        table = obj->surfaces;
        entry = (struct Surface *)(col * 4 + (u32)table);
        *entry = tile_ring_scan_column(obj, col);
    }
}

struct Surface tile_ring_surface_above(struct TileRing *obj, u32 x, u32 y)
{
    s32 row;
    struct Surface result;
    s16 col = (x >> 3) % obj->mapW;

    for (row = y >> 3; row > 0; row--)
    {
        u16 tile = ring_tile(obj, x, row);

        result = tile_ring_tile_surface(obj, tile & TILE_NUM_MASK, row);
        if (result.row != TILEMAP_ROWS)
            return result;
    }
    return result;
}

struct Surface tile_ring_surface_below(struct TileRing *obj, u32 x, u32 y)
{
    s32 row;
    struct Surface result;
    s16 col = (x >> 3) % obj->mapW;

    for (row = y >> 3; row < TILEMAP_ROWS; row++)
    {
        u16 tile = ring_tile(obj, x, row);

        result = tile_ring_tile_surface(obj, tile, row);
        if (result.row != TILEMAP_ROWS)
            return result;
    }

    return result;
}

/* Returns the surface entry (surfaces) of the tile column at x (8 units per tile column; columns wrap
   at mapW). */
struct Surface tile_ring_column_surface(struct TileRing *obj, u32 x)
{
    return obj->surfaces[(s16)((x >> 3) % obj->mapW)];
}

/* Copies the object's 0x800-byte tilemap to VRAM at vramDest with DMA3. */
void tile_ring_copy_to_vram(struct TileRing *obj)
{
    DmaCopy32(3, obj, obj->vramDest, 0x800);
}

/* Frees the object's two tile buffers (mapBuf and the per-column surface table surfaces), if
 * they are allocated, and clears their pointers. */
void tile_ring_free_buffers(struct TileRing *obj)
{
    if (obj->mapBuf != NULL)
    {
        heap_free_a(obj->mapBuf);
        obj->mapBuf = NULL;
    }
    if (obj->surfaces != NULL)
    {
        heap_free_a(obj->surfaces);
        obj->surfaces = NULL;
    }
}

/* Frees the tile buffers of obj, then obj itself when flags bit 0 is set. */
void tile_ring_destroy(struct TileRing *obj, u32 flags)
{
    tile_ring_free_buffers(obj);
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Forgets the object's two tile buffers (mapBuf and surfaces) without freeing them; see
 * tile_ring_free_buffers. */
struct TileRing *tile_ring_clear_buffers(struct TileRing *obj)
{
    obj->mapBuf = NULL;
    obj->surfaces = NULL;
    return obj;
}

/* Removes the scene's object pass, destroys its state and takes the scene's own task out of the list. */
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

/* Per-frame task of the effect scene: Select (newly pressed) ends it at once; otherwise it steps the
 * scene's state, and ends the scene when that says it is done (nonzero). */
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

/* Per-frame object pass: updates the object list, sorts its sprite nodes, emits their OAM entries
 * and keeps the OAM write position (gSys.oamCur) for the next frame. */
void object_pass_task_update(void)
{
    u16 *oam;

    oam = gSys.oamCur;
    update_obj_list();
    obj_list_pass_0a8c();
    WRITE_OAM_NODES(oam);
    gSys.oamCur = oam;
}

/* Destructor of the effect scene (gEffectSceneClass). flags bit 0: free its memory too. */
void effect_scene_destroy(struct EffectScene *scene, u32 flags)
{
    effect_scene_tear_down(scene, flags);
}

/* Constructor of the effect scene: links it into the task list with gEffectSceneClass, adds a second task for the
 * object pass (gObjectPassTaskClass) and the scene's state, clears the camera, and fades the screen to black
 * (BLDCNT and BLDY). */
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

/* Sets up the effect scene's backgrounds: decompresses the BG tiles (gSceneBgGfxPack + 0x81F4) to
   VRAM char block 0, loads the BG palettes into the shadow (BG_PALETTE) with a new backdrop
   colour, points BG1 at screen block 23 and BG3 at block 29, turns both on in the DISPCNT shadow
   and marks BG palettes 0-14 dirty. gRamDecompressRoutine is the RAM copy of the decompressor.
   scene is not used. */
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

/* Returns 1 if the child lies inside the scene's view: x from 32 px left of the camera to 272 px right of
 * it, y from the camera to 160 px below it. */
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

/* Inserts a task that runs the object pass (gObjectPassTaskClass) and returns it. */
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

/* Empty callback: a slot in a handler table that does nothing (same as stub_nop_080514BE). */
void effect_ground_child_update(void)
{
}

/* Sets up a child of the base class gEffectChildClass: at rest at the start position, with its sprite graphics
 * loaded but no sprite yet. */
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

/* Constructor of a child that lands on the ground of a tile ring (gEffectGroundChildClass). */
struct EffectChild *effect_ground_child_init(struct EffectChild *child, const struct EffectChildInit *init,
                                             struct TileRing *ground, s32 gravity)
{
    effect_child_setup(child, init, gravity);
    load_child_gfx(child);
    child->klass = &gEffectGroundChildClass;
    child->ground = ground;
    return child;
}

/* Derives the child's speed from how far it moved this frame, and keeps the position for the next one. */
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

/* Loads the record of the child's sprite if that isn't done yet, then shows the sprite (show != 0) or
 * takes it off the screen. */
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

/* Releases the child's sprite. */
void effect_child_remove_sprite(struct EffectChild *child)
{
    release_obj_131c(child->sprite);
    child->sprite = NULL;
}

/* Creates the child's sprite at the child's position. */
void effect_child_create_sprite(struct EffectChild *child, u32 withSize)
{
    child->sprite = create_obj_de4(0, child->init.spriteId, withSize, -1, -1, -1, -1);
    child->sprite->x = child->pos.x >> 8;
    child->sprite->y = child->pos.y >> 8;
}

/* Placeholder method with nothing to report: always returns 0. */
s32 effect_child_update(void)
{
    return 0;
}

/* Destructor of the base class gEffectChildClass: releases the sprite. flags bit 0: free the child's memory
 * too. */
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

/* Constructor of the base class gEffectChildClass. */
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

/* Steps the scene. State 0 sets it up: BG1's tilemap layer (tilesA, from gSceneBgGfxPack + 4 into screen
   block 23) and BG3's (tilesB, + 0x2F34 into block 29), their gfx, a child that lands on BG1's ground,
   the fade cleared (BLDCNT and BLDY shadows) and the DMA callback. State 1, every frame: runs the child
   and scrolls BG1 and BG3 to the camera. */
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
        // BLDCNT and BLDY shadows: no fade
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
        // BG1HOFS/BG1VOFS, then BG3HOFS/BG3VOFS shadows
        REG_BUF_BG1HOFS = scrollX;
        REG_BUF_BG1VOFS = scrollY;
        REG_BUF_BG3HOFS = scrollX;
        REG_BUF_BG3VOFS = scrollY;
        break;
    }
    return 0;
}

/* Destructor of gEffectStateClass. flags bit 0: free the state's memory too (so in the others). */
void effect_state_destroy(struct EffectState *state, u32 flags)
{
    state->klass = &gEffectStateBaseClass;
    if (flags & 1)
    {
        heap_free_b(state);
    }
}

/* Constructor of gEffectStateClass, the state of the effect scene. */
struct EffectState *effect_state_init(struct EffectState *state)
{
    state->state = 0;
    state->klass = &gEffectStateClass;
    return state;
}

/* Empty placeholder callback: does nothing. */
void effect_idle_state_step(void)
{
}

/* Destructor of gEffectIdleStateClass. */
void effect_idle_state_destroy(struct EffectState *state, u32 flags)
{
    state->klass = &gEffectStateBaseClass;
    if (flags & 1)
    {
        heap_free_b(state);
    }
}

/* Constructor of gEffectIdleStateClass, a state that does nothing. */
void effect_idle_state_init(struct EffectState *state)
{
    state->state = 0;
    state->klass = &gEffectIdleStateClass;
}

/* Callback slot that reports "no" (0) and does nothing else. */
s32 effect_state_base_step(void)
{
    return 0;
}

/* Destructor of gEffectStateBaseClass. */
void effect_state_base_destroy(struct EffectState *state, u32 flags)
{
    state->klass = &gEffectStateBaseClass;
    if (flags & 1)
    {
        heap_free_b(state);
    }
}

/* Constructor of gEffectStateBaseClass, the base class of the states. */
void effect_state_base_init(struct EffectState *state)
{
    state->klass = &gEffectStateBaseClass;
    state->state = 0;
}

/* IRQ callback for the effect scene: copies both BG tilemap layers (tilesA, tilesB) to VRAM by DMA. */
void effect_scene_copy_tilemaps(void)
{
    tile_ring_copy_to_vram(gEffectScene->tilesA);
    tile_ring_copy_to_vram(gEffectScene->tilesB);
}

/* Destructor of gObjListOwnerClass: destroys the list. flags bit 0: free the owner's memory too. */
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

/* Constructor of gObjListOwnerClass: gives the owner an empty list. */
struct ObjListOwner *obj_list_owner_init(struct ObjListOwner *owner)
{
    owner->klass = &gObjListOwnerClass;
    owner->list = obj_list_init(heap_alloc2(sizeof(struct ObjList), 1, gHeapTagOwnedList, 0));
    return owner;
}

/* Empty callback: a slot in a handler table that does nothing (same as stub_nop_080514BE). */
void base_obj_nop(void)
{
}

/* Sets the object's class to the root class gBaseObjClass (the class of base_obj_init too), then
 * frees the object when flags bit 0 (free) is set. */
void base_obj_destroy(struct BaseObj *obj, u32 flags)
{
    obj->klass = &gBaseObjClass;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Sets the object's class to the root class gBaseObjClass and leaves the object alive (base_obj_destroy
 * without the free). */
void base_obj_init(struct BaseObj *obj)
{
    obj->klass = &gBaseObjClass;
}

/* Sets up the bouncing drop effect in `p` (a 0x34-byte buffer): one sprite with the current
 * language's record (0x39 + language, or 0x3E), starting 40 px above the screen at x = 120 px,
 * falling onto y = 80 px. Returns the effect. */
struct DropBanner *level6_game_over_banner_init(struct DropBanner *banner)
{
    struct Sprite *sprite;
    s32 i;

    banner->startX = 0x7800;
    banner->floorY = 0x5000;
    banner->unk24 = 0;
    banner->unk28 = 0;
    banner->timer = 300;
    banner->state = 0;
    for (i = 0; i <= 0; i++)
    {
        sprite = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
        banner->parts[i].sprite = sprite;
        switch (gSys.lang)
        {
        case 0:
            obj_load_record(banner->parts[i].sprite, i * 6 + 0x39, -1, NULL, 0);
            break;
        case 1:
            obj_load_record(banner->parts[i].sprite, i * 6 + 0x3A, -1, NULL, 0);
            break;
        case 2:
            obj_load_record(banner->parts[i].sprite, i * 6 + 0x3B, -1, NULL, 0);
            break;
        case 3:
            obj_load_record(banner->parts[i].sprite, i * 6 + 0x3C, -1, NULL, 0);
            break;
        case 4:
            obj_load_record(banner->parts[i].sprite, i * 6 + 0x3D, -1, NULL, 0);
            break;
        default:
            obj_load_record(sprite, i * 6 + 0x3E, -1, NULL, 0);
            break;
        }
        sprite_update_cd0(banner->parts[i].sprite);
        banner->parts[i].x = banner->startX;
        banner->parts[i].y = -0x2800;
        banner->parts[i].ofsX = 0;
        banner->parts[i].ofsY = 0;
        banner->parts[i].unkC = 0;
        banner->parts[i].speedY = 0;
        banner->parts[i].sprite->x = (banner->parts[i].x + banner->parts[i].ofsX) >> 8;
        banner->parts[i].sprite->y = (banner->parts[i].y + banner->parts[i].ofsY) >> 8;
    }
    return banner;
}

/* Steps a drop banner. State 0: it falls, and bounces with 2/3 of its speed each time it passes the
 * floor, until the bounce is slower than a pixel per frame. State 1: it rests for 80 frames. Returns 1
 * when that is over. */
s32 level6_game_over_banner_step(struct DropBanner *banner)
{
    s32 i;

    switch (banner->state)
    {
    case 0:
        for (i = 0; i < 1; i++)
        {
            banner->parts[i].speedY += 0x14;
            banner->parts[i].y += banner->parts[i].speedY;
            if (banner->parts[i].y > 0x4FFF)
            {
                banner->parts[i].speedY = -banner->parts[i].speedY * 2 / 3;
                if (banner->parts[i].speedY >> 8 == 0)
                {
                    banner->timer = 0x50;
                    banner->state = 1;
                    return 0;
                }
            }
            banner->parts[i].sprite->x = (banner->parts[i].x + banner->parts[i].ofsX) >> 8;
            banner->parts[i].sprite->y = (banner->parts[i].y + banner->parts[i].ofsY) >> 8;
        }
        break;
    case 1:
        if (--banner->timer <= 0)
            return 1;
        break;
    }
    return 0;
}

/* Releases the banner's sprite. flags bit 0: free the banner too. */
void level6_game_over_banner_destroy(struct DropBanner *banner, u32 flags)
{
    release_obj_131c(banner->parts[0].sprite);
    if (flags & 1)
    {
        heap_free_b(banner);
    }
}

/* One step of the effect. State 1 drifts the sprite pair (posX up, posY down by 1000 in 8.8
 * fixed point each step) until its timer runs out, then state 2 holds it for 0x50 more steps.
 * Returns 1 once that hold is over, 0 otherwise. */
s32 slide_banner_step(struct SlideBanner *pair)
{
    switch (pair->state)
    {
    case 0:
        break;
    case 1:
        pair->timer--;
        if ((s16)pair->timer < 0)
        {
            pair->timer = 0x50;
            pair->state++;
        }
        pair->x[0] += 1000;
        pair->x[1] += -1000;
        pair->sprites[0]->x = (pair->x[0] >> 8) + pair->xOfs[0];
        pair->sprites[1]->x = (pair->x[1] >> 8) + pair->xOfs[1];
        break;
    case 2:
        pair->timer--;
        if ((s16)pair->timer > 0)
            return 0;
        return 1;
    }
    return 0;
}

/* Sets up the sliding sprite pair in `p` (a struct SlideBanner): two sprites with the current
 * language's records (0x2E + language and 0x34 + language, or 0x2D and 0x33 for others) at y 80,
 * the first at the screen's left edge and the second at x 240, each nudged by a few pixels in
 * languages 1-4, sliding together for 30 frames. */
void slide_banner_start(struct SlideBanner *pair)
{
    struct Sprite *sprite;
    s32 i;

    for (i = 0; i < 2; i++)
    {
        sprite = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
        pair->sprites[i] = sprite;
        switch (gSys.lang)
        {
        case 0:
            obj_load_record(pair->sprites[i], i * 6 + 0x2E, -1, NULL, 0);
            break;
        case 1:
            obj_load_record(pair->sprites[i], i * 6 + 0x2F, -1, NULL, 0);
            pair->xOfs[0] = -4;
            pair->xOfs[1] = 4;
            break;
        case 2:
            obj_load_record(pair->sprites[i], i * 6 + 0x30, -1, NULL, 0);
            pair->xOfs[0] = -4;
            pair->xOfs[1] = 4;
            break;
        case 3:
            obj_load_record(pair->sprites[i], i * 6 + 0x31, -1, NULL, 0);
            pair->xOfs[0] = -2;
            pair->xOfs[1] = 2;
            break;
        case 4:
            obj_load_record(pair->sprites[i], i * 6 + 0x32, -1, NULL, 0);
            pair->xOfs[0] = -2;
            pair->xOfs[1] = 2;
            break;
        default:
            obj_load_record(sprite, i * 6 + 0x2D, -1, NULL, 0);
            break;
        }
        sprite_update_cd0(pair->sprites[i]);
        pair->x[i] = (i * 15) << 12; /* 0 or 240 px */
        pair->sprites[i]->x = pair->x[i] >> 8;
        pair->sprites[i]->y = 80;
    }
    pair->timer = 30;
    pair->state = 1;
}

/* Releases the pair's sprites. flags bit 0: free the pair too. */
void slide_banner_destroy(struct SlideBanner *pair, u32 flags)
{
    s32 i;

    for (i = 0; i < 2; i++)
    {
        if (pair->sprites[i] != NULL)
        {
            release_obj_131c(pair->sprites[i]);
        }
    }
    if (flags & 1)
    {
        heap_free_b(pair);
    }
}

/* Clears a sliding sprite pair (struct SlideBanner): both sprite pointers, both x positions,
 * both per-language x nudges, the timer and the state. Returns the object. */
struct SlideBanner *slide_banner_init(struct SlideBanner *pair)
{
    s32 i;

    for (i = 0; i < 2; i++)
    {
        pair->sprites[i] = NULL;
        pair->x[i] = 0;
    }
    pair->timer = 0;
    pair->state = 0;
    pair->xOfs[0] = 0;
    pair->xOfs[1] = 0;
    return pair;
}

/* Sets up the zoom-in banner of a transition (stepped by zoom_banner_step): creates its sprite from
 * record 0x22-0x26 (one per language in gSys.lang, 0x21 otherwise) centred on screen at
 * (120, 80), and starts it at angle 0x100, state 0, timer 0. */
struct ZoomBanner *zoom_banner_init(struct ZoomBanner *banner)
{
    void *sprite;
    s32 y;

    sprite = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
    banner->sprite = sprite;
    switch (gSys.lang) // language
    {
    case 0:
        obj_load_record(banner->sprite, 0x22, -1, NULL, 0);
        break;
    case 1:
        obj_load_record(banner->sprite, 0x23, -1, NULL, 0);
        break;
    case 2:
        obj_load_record(banner->sprite, 0x24, -1, NULL, 0);
        break;
    case 3:
        obj_load_record(banner->sprite, 0x25, -1, NULL, 0);
        break;
    case 4:
        obj_load_record(banner->sprite, 0x26, -1, NULL, 0);
        break;
    default:
        obj_load_record(sprite, 0x21, -1, NULL, 0);
        break;
    }
    sprite_update_cd0(banner->sprite);
    banner->sprite->x = 0x78;
    banner->sprite->y = y = 0x50;
    banner->timer = 0;
    banner->angle = y + 0xB0;
    banner->state = 0;
    return banner;
}

static inline void effect_c_wave(struct ZoomBanner *obj, s32 phase)
{
    obj->sprite->scaleX = (gSineTable[phase & 0xFF] / 64) * 2;
    obj->sprite->scaleY = (gSineTable[phase & 0xFF] / 64) * 2;
}

/* Steps the zoom-in banner set up by zoom_banner_init, once a frame. Its size (sprite +4/+6)
 * follows a sine wave of `angle` (8.8, 0x100 steps a cycle): it grows while the angle runs up to
 * 0x40 at 2 steps a frame, eases back a little up to 0x60 at 4 steps a frame, then holds for 80
 * frames. Returns 1 once it is done, 0 while it runs. */
u32 zoom_banner_step(struct ZoomBanner *banner)
{
    s32 phase = banner->angle >> 8;

    switch (banner->state)
    {
    case 0: /* grow */
        effect_c_wave(banner, phase);
        banner->angle += 0x200;
        if (phase > 0x40)
        {
            banner->state++;
        }
        break;
    case 1: /* ease back */
        effect_c_wave(banner, phase);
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

/* Releases the banner's sprite. flags bit 0: free the banner too. */
void zoom_banner_destroy(struct ZoomBanner *banner, u32 flags)
{
    release_obj_131c(banner->sprite);
    if (flags & 1)
    {
        heap_free_b(banner);
    }
}

/* Sets up a drop-in effect: rests at screen (120, 80) for 300 frames, and creates its sprite
 * (records 0x4A-0x4F, one per language in gSys.lang) at x 120, 40 pixels above the screen. */
struct DropBanner *game_over_banner_init(struct DropBanner *banner)
{
    struct Sprite *sprite;
    s32 i;

    banner->startX = 0x7800;
    banner->floorY = 0x5000;
    banner->unk24 = 0;
    banner->unk28 = 0;
    banner->timer = 300;
    banner->state = 0;
    for (i = 0; i <= 0; i++)
    {
        sprite = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
        banner->parts[i].sprite = sprite;
        // language
        switch (gSys.lang)
        {
        case 0:
            obj_load_record(banner->parts[i].sprite, i * 6 + 0x4B, -1, NULL, 0);
            break;
        case 1:
            obj_load_record(banner->parts[i].sprite, i * 6 + 0x4C, -1, NULL, 0);
            break;
        case 2:
            obj_load_record(banner->parts[i].sprite, i * 6 + 0x4D, -1, NULL, 0);
            break;
        case 3:
            obj_load_record(banner->parts[i].sprite, i * 6 + 0x4E, -1, NULL, 0);
            break;
        case 4:
            obj_load_record(banner->parts[i].sprite, i * 6 + 0x4F, -1, NULL, 0);
            break;
        default:
            obj_load_record(sprite, i * 6 + 0x4A, -1, NULL, 0);
            break;
        }
        sprite_update_cd0(banner->parts[i].sprite);
        banner->parts[i].x = banner->startX;
        banner->parts[i].y = -0x2800;
        banner->parts[i].ofsX = 0;
        banner->parts[i].ofsY = 0;
        banner->parts[i].unkC = 0;
        banner->parts[i].speedY = 0;
        banner->parts[i].sprite->x = (banner->parts[i].x + banner->parts[i].ofsX) >> 8;
        banner->parts[i].sprite->y = (banner->parts[i].y + banner->parts[i].ofsY) >> 8;
    }
    return banner;
}

/* Steps a drop banner; the same as level6_game_over_banner_step. */
s32 game_over_banner_step(struct DropBanner *banner)
{
    s32 i;

    switch (banner->state)
    {
    case 0:
        for (i = 0; i < 1; i++)
        {
            banner->parts[i].speedY += 0x14;
            banner->parts[i].y += banner->parts[i].speedY;
            if (banner->parts[i].y > 0x4FFF)
            {
                banner->parts[i].speedY = -banner->parts[i].speedY * 2 / 3;
                if (banner->parts[i].speedY >> 8 == 0)
                {
                    banner->timer = 0x50;
                    banner->state = 1;
                    return 0;
                }
            }
            banner->parts[i].sprite->x = (banner->parts[i].x + banner->parts[i].ofsX) >> 8;
            banner->parts[i].sprite->y = (banner->parts[i].y + banner->parts[i].ofsY) >> 8;
        }
        break;
    case 1:
        if (--banner->timer <= 0)
            return 1;
        break;
    }
    return 0;
}

/* Releases the banner's sprite. flags bit 0: free the banner too. */
void game_over_banner_destroy(struct DropBanner *banner, u32 flags)
{
    release_obj_131c(banner->parts[0].sprite);
    if (flags & 1)
    {
        heap_free_b(banner);
    }
}
