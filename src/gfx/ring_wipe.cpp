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

#include "data/gfx/ring_wipe/gRingWipes_refs.inc"

RingWipeEntry gRingWipes[] = {
#include "data/gfx/ring_wipe/gRingWipes.inc"
};

#define RING_WIPE_TILES_SIZE 0x200
#define RING_WIPE_TILES_VRAM BG_TILES(0, 0x1F0)
#define RING_WIPE_MAP_SIZE   0x500
#define RING_WIPE_MAP_VRAM   BG_MAP(6)
#define RING_WIPE_TILE       (TILEMAP_PALETTE(15) | 0x1F0) /* the first of the tiles */

/* Starts a wipe unless one is running. Returns true when it started. */
bool RingWipe::start(u8 mode)
{
    if (active)
        return false;

    tiles = new (1, "MAPC", 0) u8[RING_WIPE_TILES_SIZE];
    CpuFastFill(gRingWipes[mode].fill, tiles, RING_WIPE_TILES_SIZE);
    dma_copy_or_queue(tiles, RING_WIPE_TILES_VRAM, RING_WIPE_TILES_SIZE, 32, DMA_AT_ONCE);
    map = new (1, "MAPE", 0) u16[RING_WIPE_MAP_SIZE / sizeof(u16)];
    CpuFastFill(0, map, RING_WIPE_MAP_SIZE);
    const u8 *rings = gRingWipes[mode].rings;

    for (u16 y = 0; y < 10; y++)
    {
        for (u16 x = 0; x < 15; x++)
        {
            map[y * 32 + x] = RING_WIPE_TILE + rings[y * 15 + x];
            map[y * 32 + (29 - x)] = (RING_WIPE_TILE | TILEMAP_HFLIP) + rings[y * 15 + x];
            map[(19 - y) * 32 + x] = (RING_WIPE_TILE | TILEMAP_VFLIP) + rings[y * 15 + x];
            map[(19 - y) * 32 + (29 - x)] =
                (RING_WIPE_TILE | TILEMAP_HFLIP | TILEMAP_VFLIP) + rings[y * 15 + x];
        }
    }

    dma_copy_or_queue(map, RING_WIPE_MAP_VRAM, RING_WIPE_MAP_SIZE, 32, DMA_AT_ONCE);
    REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_SCREENBASE(6);
    REG_BUF_BG0HOFS = 0;
    REG_BUF_BG0VOFS = 0;

    this->mode = mode;
    step = 0;
    active = 1;
    return true;
}

/* Constructor of class RingWipe. */
RingWipe::RingWipe()
{
    active = 0;
}

RingWipe::~RingWipe() {}

/* Ends a wipe. */
void RingWipe::end()
{
    active = 0;
    delete[] tiles;
    delete[] map;
    if (gRingWipes[mode].uncovers)
        REG_BUF_BG0CNT = BGCNT_PRIORITY(0) | BGCNT_CHARBASE(2) | BGCNT_SCREENBASE(21);
}

/* One frame of a wipe: the next ring starts and the rings before it go one step on. Returns false when it is
 * over. */
bool RingWipe::update()
{
    if (!active)
        return false;

    /* the shape of this wipe: 2 bits per pixel, 16 steps deep */
    const u8 *shapes = gRingWipes[mode].shapes;

    /* each ring starts when the step reaches its number */
    for (u16 ring = 0; ring < 16; ring++)
    {
        if (ring <= this->step)
        {
            /* each ring is one step behind the ring before it */
            u16 step = this->step - ring;

            if (step >= 16)
                step = 15;

            for (u8 i = 0; i < 32; i++)
            {
                u8 pixels = (shapes[(i >> 2) * 16 + step] >> ((~i & 3) * 2)) & 3;

                switch (pixels)
                {
                case 0:
                    tiles[ring * 32 + i] = 0;
                    break;
                case 1:
                    tiles[ring * 32 + i] = 0x90;
                    break;
                case 2:
                    tiles[ring * 32 + i] = 0x09;
                    break;
                case 3:
                    tiles[ring * 32 + i] = 0x99;
                    break;
                }
            }
        }
    }

    /* the tiles go to the screen at the next vertical blank */
    dma_copy_or_queue(tiles, RING_WIPE_TILES_VRAM, RING_WIPE_TILES_SIZE, 32, DMA_NEXT_VBLANK);

    /* the wipe goes on for 32 steps, then it is over */
    if (++this->step > 32)
    {
        end();
        return false;
    }

    return true;
}
