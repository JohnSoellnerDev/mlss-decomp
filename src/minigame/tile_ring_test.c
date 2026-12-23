/* A test of the tile ring that nothing starts: two backgrounds and an object that falls onto the ground. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "minigame/cart_common.h"
#include "minigame/tile_ring.h"
#include "minigame/tile_ring_test.h"
#include "struct/obj_list.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/tile_ring.h"
#include "struct/vec.h"
#include "struct/vtable.h"
#include "system/class_list.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/task.h"
#include "system/unpack.h"

extern const u8 gHeapTagRingTestBg[];
extern const u8 gHeapTagRingTestTilesA[];
extern const u8 gHeapTagRingTestTilesB[];
extern const u8 gHeapTagRingTestObj[];
extern const u8 gHeapTagOwnedList[];
extern const u8 gHeapTagRingTestState[];
extern const u8 gHeapTagRingTestDrawTask[];
extern const struct RingTestObjInit gRingTestObjInit;
extern struct RingTest *gRingTest;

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
    scene->unused = 0;
    scene->unused2 = 0;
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
