/* A test of the tile ring that nothing starts: an object that falls onto the ground. */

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

RingTestObj::RingTestObj(const struct RingTestObjInit *init, s32 gravity)
{
    u16 slotMask;
    s32 id;
    s32 bank;
    u16 index;

    this->gravity = gravity;
    this->init = *init;
    sprite = NULL;
    pos.x = prev.x = this->init.x * ONE_PIXEL;
    pos.y = prev.y = this->init.y * ONE_PIXEL;
    speedX = 0;
    speedY = 0;

    sprite_load_tiles(0, this->init.spriteId, -1, 1);
    id = this->init.spriteId;
    bank = (id >> 12) & 0xF;
    index = id & 0xFFF;
    obj_palettes_load(0, bank << 12 | index, 0, 0, 0, &slotMask, -1);
}

RingTestObj::~RingTestObj()
{
    if (sprite != NULL)
        RingTestObj::removeSprite();
}

s32 RingTestObj::update(struct Vec2 *camera)
{
    return 0;
}

void RingTestObj::createSprite(u32 withSize)
{
    sprite = sprite_new(0, init.spriteId, withSize, -1, -1, -1, -1);
    sprite->x = pos.x >> 8;
    sprite->y = pos.y >> 8;
}

void RingTestObj::removeSprite()
{
    sprite_delete(sprite);
    sprite = NULL;
}

void RingTestObj::refreshSprite(u32 show)
{
    if (!sprite->loaded)
        sprite_set_anim(sprite, init.anim, -1, NULL, 0);

    if (show != 0)
        sprite_turn_on(sprite);
    else
        sprite_turn_off(sprite);
}

void RingTestObj::placeSprite(struct Vec2 *camera)
{
    sprite->x = (pos.x - camera->x) >> 8;
    sprite->y = (pos.y - camera->y) >> 8;
}

void RingTestObj::setPos(struct Vec2 *pos)
{
    this->pos.x = prev.x = pos->x;
    this->pos.y = prev.y = pos->y;
}

void RingTestObj::moveBySpeed()
{
    pos.x += speedX;
    pos.y += speedY + gravity;
}

/* Sets the speed to how far it moved since the last call. */
void RingTestObj::updateSpeed()
{
    speedX = pos.x - prev.x;
    speedY = pos.y - prev.y;
    prev.x = pos.x;
    prev.y = pos.y;
}

RingTestGroundObj::RingTestGroundObj(const struct RingTestObjInit *init, struct TileRing *ground, s32 gravity)
    : RingTestObj(init, gravity)
{
    this->ground = ground;
}

s32 RingTestGroundObj::update(struct Vec2 *camera) {}

/* It stops on the ground. */
void RingTestGroundObj::moveBySpeed()
{
    s32 groundY;

    RingTestObj::moveBySpeed();
    groundY = ground->ground_y(pos.x) * ONE_PIXEL;
    if (pos.y > groundY)
        pos.y = groundY;
}

RingTestDrawTask::RingTestDrawTask(u8 prio, const char *tag) : Task(prio, tag) {}

bool RingTest::in_view(struct RingTestObj *child)
{
    if (child->pos.x < camera.x - 32 * ONE_PIXEL)
        return false;
    if (child->pos.x > camera.x + (SCREEN_WIDTH + 32) * ONE_PIXEL)
        return false;
    if (child->pos.y < camera.y)
        return false;
    if (child->pos.y > camera.y + SCREEN_HEIGHT * ONE_PIXEL)
        return false;
    return true;
}

void RingTest::load_bg()
{
    const u8 *packed = gCartTiles;
    u8 *tiles = new (1, "WORK", 0) u8[read_packed_length(packed)];

    gRamDecompressRoutine(packed, tiles);
    CpuFastCopy(tiles, BG_TILES(0, 0), 2 * BG_CHAR_SIZE);
    delete[] tiles;

    CpuFastCopy(gCartPalette, BG_PALETTE(0), BG_PLTT_SIZE);
    BG_PALETTE(0)[0] = RGB(16, 12, 0); /* backdrop colour */

    /* the BG1CNT and BG3CNT shadows */
    REG_BUF_BG1CNT = BGCNT_SCREENBASE(23) | BGCNT_PRIORITY(1);
    REG_BUF_BG3CNT = BGCNT_SCREENBASE(29) | BGCNT_PRIORITY(2);
    REG_BUF_DISPCNT |= DISPCNT_BG1_ON | DISPCNT_BG3_ON;
    gSys.bgPalDirty |= BG_PALETTES_BUT_TEXT;
}

RingTest::RingTest(u8 prio, const char *tag) : Task(prio, tag)
{
    frameTask = new (1, "OTKD", 0) RingTestDrawTask(8, "OTKD");
    frameTask->parent = this;
    state = new (1, "MT7P", 0) RingTestMainState;

    camera.x = 0;
    camera.y = 0;
    unused = 0;
    unused2 = 0;

    REG_BUF_BLDCNT = BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN;
    REG_BUF_BLDY = 31;
}

RingTest::~RingTest()
{
    delete frameTask;
    delete state;
}

/* Draws the sprites. */
void RingTestDrawTask::run()
{
    u16 *oam;

    oam = gSys.oamCur;
    sprites_step_anims();
    sprites_draw();
    gSortOamNodes(gObjLists.oamNodes, gObjLists.oamNodes + (OAM_NODE_COUNT - 1));
    oam = gWriteOamNodes(gObjLists.oamNodes, oam);

    gSys.oamCur = oam;
}

/* Ends when its state says so or SELECT is pressed. */
void RingTest::run()
{
    if (gSys.keys[0].pressed & SELECT_BUTTON)
    {
        delete this;

        return;
    }

    if (state->step(this) != 0)
        delete this;
}
