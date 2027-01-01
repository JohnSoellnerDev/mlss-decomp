/* The states of the test of the tile ring. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "minigame/cart_common.h"
#include "minigame/tile_ring.h"
#include "minigame/ring_test.h"
#include "struct/obj_list.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/vec.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/task.h"
#include "system/unpack.h"

static RingTest *gRingTest;

static void ring_test_copy_tilemaps(void);

/* Sets up both backgrounds and the object in the first frame, then lets the object fall. It never ends by
 * itself. */
s32 RingTestMainState::step(RingTest *scene)
{
    switch (state)
    {
    case 0:
        gRingTest = scene;
        scene->tilesA = new (HEAP_EWRAM, "BG01", false) TileRing();
        scene->tilesA->init_packed(gCartLevel0MapA, 224, 32, 0, 0, VRAM + 23 * BG_MAP_SIZE, 0);
        scene->tilesB = new (HEAP_EWRAM, "BG03", false) TileRing();
        scene->tilesB->init_packed(gCartLevel0MapB, 224, 32, 0, 0, VRAM + 29 * BG_MAP_SIZE, 0);
        scene->load_bg();

        /* the falling object uses the ground of background A */
        scene->child = new (HEAP_EWRAM, "7CHR", false)
            RingTestGroundObj(&(RingTestObjInit){ 120, 80, 0, 0x5004, 0 }, scene->tilesA, 20);
        scene->child->createSprite(1);
        scene->child->refreshSprite(1);

        /* no colour blending in this frame */
        REG_BUF_BLDCNT = 0;
        REG_BUF_BLDY = 0;
        set_irq_callback(IRQ_SLOT_VBLANK, ring_test_copy_tilemaps);
        state++;
        break;

    case 1:
        /* each frame: the object is updated, moved by its speed and placed */
        scene->child->update(&scene->camera);
        scene->child->moveBySpeed();
        scene->child->updateSpeed();
        scene->child->placeSprite(&scene->camera);

        /* the backgrounds scroll with the camera */
        s32 scrollX = scene->camera.x >> 8;
        s32 scrollY = scene->camera.y >> 8;
        scene->tilesA->scroll(scrollX, scrollY);
        scene->tilesB->scroll(scrollX, scrollY);

        REG_BUF_BG1HOFS = scrollX;
        REG_BUF_BG1VOFS = scrollY;
        REG_BUF_BG3HOFS = scrollX;
        REG_BUF_BG3VOFS = scrollY;
        break;
    }

    return 0;
}

BaseObj::BaseObj() {}

BaseObj::~BaseObj() {}

void BaseObj::nop() {}

ObjListOwner::ObjListOwner()
{
    list = new (HEAP_EWRAM, "LIST", false) List<BaseObj>;
}

ObjListOwner::~ObjListOwner()
{
    delete list;
}

static void ring_test_copy_tilemaps(void)
{
    gRingTest->tilesA->copy_to_vram();
    gRingTest->tilesB->copy_to_vram();
}

RingTestState::RingTestState()
{
    state = 0;
}

RingTestState::~RingTestState() {}

s32 RingTestState::step(RingTest *scene)
{
    return 0;
}

RingTestIdleState::RingTestIdleState() {}

RingTestIdleState::~RingTestIdleState() {}

s32 RingTestIdleState::step(RingTest *scene) {}

RingTestMainState::RingTestMainState() {}

RingTestMainState::~RingTestMainState() {}
