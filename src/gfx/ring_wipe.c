/* The wipe by a ring that opens or closes. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/ring_wipe.h"
#include "struct/ring_wipe.h"
#include "system/dma_queue.h"
#include "system/heap.h"

/* A wipe of rings, by RingWipe.mode */
struct RingWipeEntry
{
    u32 fill;         /* what the tiles start with */
    const u8 *rings;  /* the ring of each tile in the upper left quarter of the screen, 15x10 */
    const u8 *shapes; /* for each of a tile's 8 lines the pixels that are filled at each of the 16 steps */
    u8 uncovers;      /* BG0 shows the text again afterwards */
    u8 filler1[3];
};

extern const struct RingWipeEntry gRingWipes[];
extern const u8 gHeapTagRingWipeTiles[];
extern const u8 gHeapTagRingWipeMap[];

#define RING_WIPE_TILES_SIZE 0x200
#define RING_WIPE_TILES_VRAM BG_TILES(0, 0x1F0)
#define RING_WIPE_MAP_SIZE   0x500
#define RING_WIPE_MAP_VRAM   BG_MAP(6)
#define RING_WIPE_TILE       (TILEMAP_PALETTE(15) | 0x1F0) /* the first of the tiles */

/* Starts a wipe unless one is running. Returns true when it started. */
bool ring_wipe_start(struct RingWipe *wipe, u8 mode)
{
    u32 fill;
    const u8 *rings;
    u16 x;
    u16 y;

    if (wipe->active)
        return false;

    wipe->tiles = NEW(heap_new_array(RING_WIPE_TILES_SIZE, 1, gHeapTagRingWipeTiles, 0));
    fill = gRingWipes[mode].fill;
    cpu_fast_set(&fill, wipe->tiles, CPU_SET_SRC_FIXED | RING_WIPE_TILES_SIZE / 4);
    dma_copy_or_queue(wipe->tiles, RING_WIPE_TILES_VRAM, RING_WIPE_TILES_SIZE, 32, DMA_AT_ONCE);
    wipe->map = NEW(heap_new_array(RING_WIPE_MAP_SIZE, 1, gHeapTagRingWipeMap, 0));
    fill = 0;
    cpu_fast_set(&fill, wipe->map, CPU_SET_SRC_FIXED | RING_WIPE_MAP_SIZE / 4);

    rings = gRingWipes[mode].rings;
    for (y = 0; y < 10; y++)
    {
        for (x = 0; x < 15; x++)
        {
            wipe->map[y * 32 + x] = RING_WIPE_TILE + rings[y * 15 + x];
            wipe->map[y * 32 + 29 - x] = (RING_WIPE_TILE | TILEMAP_HFLIP) + rings[y * 15 + x];
            wipe->map[(19 - y) * 32 + x] = (RING_WIPE_TILE | TILEMAP_VFLIP) + rings[y * 15 + x];
            wipe->map[(19 - y) * 32 + 29 - x] =
                (RING_WIPE_TILE | TILEMAP_HFLIP | TILEMAP_VFLIP) + rings[y * 15 + x];
        }
    }

    dma_copy_or_queue(wipe->map, RING_WIPE_MAP_VRAM, RING_WIPE_MAP_SIZE, 32, DMA_AT_ONCE);
    REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_SCREENBASE(6);
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 0;
    wipe->mode = mode;
    wipe->step = 0;
    wipe->active = 1;

    return true;
}

/* Ends a wipe: frees its buffers and gives BG0 back to the text if the screen is uncovered now
 */
static inline void end_ring_wipe(struct RingWipe *wipe)
{
    wipe->active = 0;
    if (wipe->tiles != NULL)
        heap_delete_array(wipe->tiles);
    if (wipe->map != NULL)
        heap_delete_array(wipe->map);
    if (gRingWipes[wipe->mode].uncovers)
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(21);
}

/* One frame of a wipe: the next ring starts and the rings before it go one step on. Returns false when it is
 * over. */
bool ring_wipe_step(struct RingWipe *wipe)
{
    const u8 *shapes;
    u16 ring;
    u8 i;

    if (!wipe->active)
        return false;

    shapes = gRingWipes[wipe->mode].shapes;
    for (ring = 0; ring < 16; ring++)
    {
        if (ring <= wipe->step)
        {
            u16 step = wipe->step - ring;

            if (step >= 16)
                step = 15;
            for (i = 0; i < 32; i++)
            {
                u8 pixels = (shapes[(i >> 2) * 16 + step] >> ((~i & 3) * 2)) & 3;

                switch (pixels)
                {
                case 0:
                    wipe->tiles[ring * 32 + i] = 0;
                    break;
                case 1:
                    wipe->tiles[ring * 32 + i] = 0x90;
                    break;
                case 2:
                    wipe->tiles[ring * 32 + i] = 0x09;
                    break;
                case 3:
                    wipe->tiles[ring * 32 + i] = 0x99;
                    break;
                }
            }
        }
    }

    dma_copy_or_queue(wipe->tiles, RING_WIPE_TILES_VRAM, RING_WIPE_TILES_SIZE, 32, DMA_NEXT_VBLANK);
    if (++wipe->step > 32)
    {
        end_ring_wipe(wipe);
        return false;
    }

    return true;
}

/* Ends a wipe. */
void ring_wipe_end(struct RingWipe *wipe)
{
    end_ring_wipe(wipe);
}

/* Destructor of struct RingWipe; destroyFlags bit 0: frees the object. */
void ring_wipe_destroy(struct RingWipe *wipe, u32 destroyFlags)
{
    if (destroyFlags & 1)
        heap_delete(wipe);
}

/* Constructor of struct RingWipe. */
struct RingWipe *ring_wipe_init(struct RingWipe *wipe)
{
    wipe->active = 0;
    return wipe;
}
