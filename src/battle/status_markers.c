/* Animates the status markers drawn over battle units. */

#include "global.h"
#include "struct/scene.h"
#include "struct/sprite.h"
#include "battle/status_markers.h"
#include "actor/actor_candidates.h"
#include "struct/world.h"
#include "globals.h"
#include "struct/oam_node.h"
#include "struct/obj_list_head.h"

extern s8 gTable400Timer[];
extern s8 gTable400Y[];
extern u8 gMarkerFrameIndexTable[];
extern s8 gMarkerOffsetXTable[];
extern s8 gMarkerOffsetYTable[];
extern s8 gTable800Lo[];
extern u8 gTable800Hi[];
extern u8 gTable800Ofs[];
extern u8 gTable800Y[];
extern s8 gTable800X[];
extern s8 gTable800X2[];
extern u8 gTable800Flip[];
extern u8 gTable800Tile[];

/*
 * Animates and draws the status markers over the battle's units, picked by each unit's status:
 * the six enemy slots of gWorld->slots (mode bits == 4) first, then the two heroes (== 2).
 * Markers are drawn only while poseCached is set; the STATUS_DOWN marker's animation runs anyway.
 */
void update_world_objects(void)
{
    struct ActorPart **slot;
    struct ActorPart *unit;
    s32 i;

    slot = gWorld->slots;
    for (i = 6; i > 0; slot++, i--)
    {
        unit = *slot;
        if (unit == NULL || unit->body.mode.bits.side != SIDE_ENEMY)
        {
            continue;
        }
        if ((unit->status & STATUS_DOWN) != 0)
        {
            /* the cached pose is only valid while the unit is linked to itself */
            if (unit != unit->link || unit->body.sprite != unit->lowestPose)
            {
                unit->lowestPose = find_lowest_order_pose(&unit->body);
            }
            marker_flag100_update(unit);
            if (!unit->turns.b.flags.bits.poseCached)
            {
                continue;
            }
        }
        else
        {
            if (!unit->turns.b.flags.bits.poseCached)
            {
                continue;
            }
            if ((unit->status & STATUS_POISON_SHORT) != 0)
            {
                marker_flag1_update(unit);
            }
            else if ((unit->status & STATUS_POISON) != 0)
            {
                marker_flag2_update(unit);
            }
        }
        if ((unit->status & STATUS_STATS) != 0)
        {
            marker_cursor_update(unit);
        }
    }
    /* slot now points at the heroes, slots[6] and [7] */
    for (i = 0; i < 2; i++, slot++)
    {
        unit = *slot;
        if (unit != NULL && unit->body.mode.bits.side == SIDE_HERO && unit->turns.b.flags.bits.poseCached)
        {
            if ((unit->status & STATUS_HEAVY) != 0)
            {
                marker_flag400_update(unit);
            }
            else if ((unit->status & STATUS_LIGHT) != 0)
            {
                marker_flag800_update(unit);
            }
        }
    }
}

/*
 * Animates a unit's STATUS_DOWN marker. The 8-frame cycle advances every 2 or 4 frames. While
 * the unit is shown and its pose slot is free, the marker's two OAM sprites are placed at this
 * frame's offsets and appended to the unit's pose ring.
 */
void marker_flag100_update(struct ActorPart *obj)
{
    struct Sprite *sprite;
    struct ObjListHead *oamPool;
    struct OamNode *sprA;
    struct OamNode *sprB;
    struct OamNode *poseRing;
    struct OamNode *ringPrev;
    s32 xA;
    s32 yA;
    s32 xB;
    s32 yB;
    s32 frame;
    u8 frameIdx;
    s32 otherIdx;

    if (--obj->markTimer == 0)
    {
        frame = (u8)obj->markFrame + 1;
        obj->markFrame = frame;
        obj->markTimer = (((frame ^ 1) & 1) << 1) + 2;
        if (obj->markFrame > 7)
        {
            obj->markFrame = 0;
        }
    }
    sprite = obj->body.sprite;
    if (sprite->oamNodes != NULL && sprite->oamNodes->attr3 == 0)
    {
        if ((sprite->flags.byte & 0x20) == 0)
        {
            oamPool = gModelCtx;
            sprA = oamPool->oamCur;
            sprB = sprA->next;
            frameIdx = gMarkerFrameIndexTable[obj->markFrame];
            oamPool->oamCur = sprB->next;
            oamPool->oamUsed += 2;
            sprB->attr3 = 0;
            sprA->attr3 = 0;
            xA = obj->setup->ofsY + (u16)sprite->y - obj->setup->ofsZ;
            sprA->attr0 = (gMarkerOffsetXTable[frameIdx] + xA) & 0xFF;
            yA = obj->setup->ofsX + (u16)sprite->x;
            sprA->attr1 = (gMarkerOffsetYTable[frameIdx] + yA) & 0x1FF;
            sprA->attr2 = 0xB89B;
            xB = obj->setup->ofsY + (u16)sprite->y - obj->setup->ofsZ;
            otherIdx = frameIdx ^ 1;
            sprB->attr0 = (gMarkerOffsetXTable[otherIdx] + xB) & 0xFF;
            yB = obj->setup->ofsX + (u16)sprite->x;
            sprB->attr1 = (gMarkerOffsetYTable[otherIdx] + yB) & 0x1FF;
            sprB->attr2 = 0xB89C;
            if (obj->lowestPose == NULL)
            {
                obj->lowestPose = find_lowest_order_pose(&obj->body);
            }
            sprA->prev->next = sprB->next;
            sprB->next->prev = sprA->prev;
            poseRing = obj->lowestPose->oamNodes;
            sprB->next = poseRing;
            ringPrev = poseRing->prev;
            sprA->prev = ringPrev;
            ringPrev->next = sprA;
            sprB->next->prev = sprB;
        }
    }
}

/*
 * Animates and draws the status marker of a unit with STATUS_POISON_SHORT: one OAM sprite (tile 0xB899)
 * above the unit that swings up and down over 8 frames of 12 ticks each, linked into the unit's
 * pose ring so it is drawn with it. Nothing is drawn while the unit's sprite is hidden
 * (flags12 bit 5).
 */
void marker_flag1_update(struct ActorPart *obj)
{
    register struct Sprite *sprite asm("r6");
    if (--obj->markTimer == 0)
    {
        obj->markFrame++;
        obj->markTimer = 0xC;
        if (obj->markFrame > 7)
        {
            obj->markFrame = 0;
        }
    }
    sprite = obj->body.sprite;
    if (sprite->oamNodes != NULL && sprite->oamNodes->attr3 == 0 && (sprite->flags.byte & 0x20) == 0)
    {
        struct ObjListHead *pool = gModelCtx;
        struct OamNode *oam = pool->oamCur;
        struct OamNode *ring;
        struct OamNode *ringPrev;
        register struct Sprite **cache asm("r5");
        s32 top;
        s32 rest;
        s32 screenY;

        pool->oamCur = oam->next;
        pool->oamUsed++;
        oam->attr3 = 0;
        top = sprite->y + obj->setup->ofsY - obj->setup->ofsZ;
        rest = top - 8;
        /* up by one pixel a frame for frames 0-4, back down for 5-7 */
        if (obj->markFrame <= 4)
        {
            screenY = rest - obj->markFrame;
        }
        else
        {
            register s32 low asm("r0") = top - 0x10;

            screenY = low + obj->markFrame;
        }
        oam->attr0 = screenY & 0xFF;
        oam->attr1 = (obj->setup->ofsX + sprite->x - 3) & 0x1FF;
        oam->attr2 = 0xB899;
        cache = &obj->lowestPose;
        if (*cache == NULL)
        {
            *cache = find_lowest_order_pose(&obj->body);
        }
        /* move the entry from the free list into the pose's ring */
        oam->prev->next = oam->next;
        oam->next->prev = oam->prev;
        ring = (*cache)->oamNodes;
        oam->next = ring;
        ringPrev = ring->prev;
        oam->prev = ringPrev;
        ring->prev = oam;
        ringPrev->next = oam;
    }
}

/*
 * Animates and draws the status marker of a unit with STATUS_POISON: one OAM sprite (tile 0xB89A)
 * above the unit that swings up and down over 8 frames (frames 2 and 6 last 6 ticks, the others 12),
 * linked into the unit's pose ring so it is drawn with it. Nothing is drawn while the unit's sprite
 * is hidden (flags12 bit 5).
 */
void marker_flag2_update(struct ActorPart *obj)
{
    register struct Sprite *sprite asm("r6");
    u16 *timer = &obj->markTimer;
    s32 left = *timer - 1;
    s32 frameTicks;

    *timer = left;
    if ((left << 16) == 0)
    {
        obj->markFrame++;
        if (obj->markFrame == 2 || obj->markFrame == 6)
        {
            frameTicks = 6;
        }
        else
        {
            frameTicks = 0xC;
        }
        *timer = frameTicks;
        if (obj->markFrame > 7)
        {
            obj->markFrame = 0;
        }
    }
    sprite = obj->body.sprite;
    if (sprite->oamNodes != NULL && sprite->oamNodes->attr3 == 0 && (sprite->flags.byte & 0x20) == 0)
    {
        struct ObjListHead *pool = gModelCtx;
        struct OamNode *oam = pool->oamCur;
        struct OamNode *ring;
        struct OamNode *ringPrev;
        register struct Sprite **cache asm("r5");
        s32 top;
        s32 rest;
        s32 screenY;

        pool->oamCur = oam->next;
        pool->oamUsed++;
        oam->attr3 = 0;
        top = sprite->y + obj->setup->ofsY - obj->setup->ofsZ;
        rest = top - 8;
        /* up by one pixel a frame for frames 0-4, back down for 5-7 */
        if (obj->markFrame <= 4)
        {
            screenY = rest - obj->markFrame;
        }
        else
        {
            register s32 low asm("r0") = top - 0x10;

            screenY = low + obj->markFrame;
        }
        oam->attr0 = screenY & 0xFF;
        oam->attr1 = (obj->setup->ofsX + sprite->x - 3) & 0x1FF;
        oam->attr2 = 0xB89A;
        cache = &obj->lowestPose;
        if (*cache == NULL)
        {
            *cache = find_lowest_order_pose(&obj->body);
        }
        /* move the entry from the free list into the pose's ring */
        oam->prev->next = oam->next;
        oam->next->prev = oam->prev;
        ring = (*cache)->oamNodes;
        oam->next = ring;
        ringPrev = ring->prev;
        oam->prev = ringPrev;
        ring->prev = oam;
        ringPrev->next = oam;
    }
}

void marker_cursor_update(struct ActorPart *obj)
{
    s16 sel = obj->statMark;
    struct Sprite *sprite;

    if (!gWorld->ko.bits.marksHeld && (gWorld->frameCount & 0x3F) == 0x20)
    {
        s32 mask = (obj->status & STATUS_STATS) >> 2;
        u8 off;

        do
        {
            sel++;
            if (sel > 5)
            {
                sel = 0;
            }
            off = ((mask >> sel) ^ 1) & 1;
        } while (off != 0);
        obj->statMark = sel;
    }
    if (sel < 0)
    {
        return;
    }
    sprite = obj->body.sprite;
    if (sprite->oamNodes != NULL && sprite->oamNodes->attr3 == 0 && (sprite->flags.byte & 0x20) == 0)
    {
        struct ObjListHead *pool = gModelCtx;
        struct OamNode *a = pool->oamCur;
        struct OamNode *b = a->next;
        s32 bob;
        s32 bx;

        pool->oamCur = b->next;
        pool->oamUsed += 2;
        b->attr3 = 0;
        a->attr3 = 0;
        a->attr0 = (obj->setup->markY + sprite->y - 0xC) & 0xFF;
        a->attr1 = ((obj->setup->markX + sprite->x - 8) & 0x1FF) | 0x4000;
        {
            s32 attr2;

            attr2 = (sel > 3 ? 0xC800 : 0xB800) | ((sel >> 1) * 4 + 0x89);
            a->attr2 = attr2;
        }
        sel &= 1;
        bob = 0;
        if ((gWorld->frameCount & 0x3F) < 0x20)
        {
            bob = 1;
        }
        bx = sprite->y + obj->setup->markY - 0xC + (sel ? 2 : -2) * bob;
        bx = (bx & 0xFF) | 0x8000;
        b->attr0 = bx;
        b->attr1 = (obj->setup->markX + sprite->x + 8) & 0x1FF;
        b->attr2 = (sel * 2 + 0x95) | 0xB800;
        if (obj->lowestPose == NULL)
        {
            obj->lowestPose = find_lowest_order_pose(&obj->body);
        }
        /* move the two entries from the free list into the pose's ring */
        a->prev->next = b->next;
        b->next->prev = a->prev;
        b->next = obj->lowestPose->oamNodes;
        a->prev = b->next->prev;
        a->prev->next = a;
        b->next->prev = b;
    }
}

/* Steps the animation of the STATUS_HEAVY marker (gTable400Timer gives how long each frame lasts). While the
   linked unit is visible and not hidden, it takes a pair of OAM entries from the sprite
   pool, places them over the unit at the marker's offset (gTable400Y) and puts them on
   the unit's ring of entries. */
void marker_flag400_update(struct ActorPart *obj)
{
    struct Sprite *sprite;
    struct ObjListHead *pool;
    struct OamNode *partA;
    struct OamNode *partB;
    struct OamNode *ring;
    struct OamNode *ringPrev;
    s32 remaining = obj->markTimer - 1;
    s16 bank;
    s32 screenY;
    s32 unitX;
    s32 tileBank;
    u16 mask;

    obj->markTimer = remaining;
    if ((remaining << 16) == 0)
    {
        obj->markFrame++;
        if (obj->markFrame > 9)
        {
            obj->markFrame = 0;
        }
        obj->markTimer = gTable400Timer[obj->markFrame];
    }
    sprite = obj->body.sprite;
    if (sprite->oamNodes != NULL && sprite->oamNodes->attr3 == 0 && (sprite->flags.byte & 0x20) == 0)
    {
        bank = 0;
        mask = sprite->palMask;
        while (bank < 16 && !((mask >> bank) & 1))
            bank++;
        pool = gModelCtx;
        partA = pool->oamCur;
        unitX = (s16)sprite->x;
        screenY = sprite->y + gTable400Y[obj->markFrame];
        partB = partA->next;
        pool->oamCur = partB->next;
        pool->oamUsed += 2;
        partB->attr3 = 0;
        partA->attr3 = 0;
        partA->attr0 = screenY & 0xFF;
        partA->attr1 = ((unitX - 0xC) & 0x1FF) | 0x4000;
        tileBank = bank << 12;
        partA->attr2 = tileBank | 0x8BA;
        partB->attr0 = (screenY & 0xFF) | 0x8000;
        partB->attr1 = (unitX + 4) & 0x1FF;
        partB->attr2 = tileBank | 0x8BE;

        partA->prev->next = partB->next;
        partB->next->prev = partA->prev;
        ring = sprite->oamNodes;
        partB->next = ring;
        ringPrev = ring->prev;
        partA->prev = ringPrev;
        ringPrev->next = partA;
        partB->next->prev = partB;
    }
}

/* Animates the STATUS_LIGHT marker: its frame ticks every 5 steps (wrapping after 25), and when the link's pose ring
 * is idle the five ring sprites of the current frame are drawn from the sprite pool into the link's ring, in a
 * palette bank picked from the link's mask. */
void marker_flag800_update(struct ActorPart *obj)
{
    struct Sprite *sprite;
    struct OamNode *head;
    struct OamNode *cur;
    struct OamNode *ring;
    struct OamNode *ringPrev;
    s32 linkX;
    s32 linkY;
    s32 frame;
    s32 bank;
    s32 bankBit;
    s32 bankPos;
    s32 step;
    u16 mask;
    s32 bankBits;
    s32 ringIndex;
    s32 frameS;
    s32 rangeLo;
    s32 rel;
    s32 tileIdx;
    s32 baseX;

    if (--obj->markTimer == 0)
    {
        obj->markTimer = 5;
        frame = (u8)obj->markFrame + 1;
        obj->markFrame = frame;
        if ((s8)frame > 25)
        {
            obj->markFrame = 0;
        }
    }
    sprite = obj->body.sprite;
    if (sprite->oamNodes != NULL && sprite->oamNodes->attr3 == 0 && (sprite->flags.byte & 0x20) == 0)
    {
        bank = 0;
        mask = sprite->palMask;
        if ((mask & 1) == 0)
        {
            bankBits = mask;
            bankBit = 1;
        next_bank:
            step = (bank << 16) + 0x10000;
            bank = (u32)step >> 16;
            bankPos = step >> 16;
            if (bankPos <= 15 && ((bankBits >> bankPos) & bankBit) == 0)
                goto next_bank;
        }
        head = gModelCtx->oamCur;
        cur = head;
        linkX = (s16)sprite->x;
        linkY = sprite->y;
        for (ringIndex = 0; ringIndex <= 4; ringIndex++)
        {
            frameS = obj->markFrame;
            rangeLo = gTable800Lo[ringIndex];
            if (frameS >= rangeLo && frameS <= (s8)gTable800Hi[ringIndex])
            {
                rel = frameS - rangeLo;
                tileIdx = (rel + (s8)gTable800Ofs[ringIndex]) % 10;
                cur->attr0 = ((s8)gTable800Y[ringIndex] + linkY - rel) & 0xFF;
                baseX = gTable800X[ringIndex] + linkX;
                cur->attr1 = ((gTable800X2[tileIdx] + baseX) & 0x1FF) | ((s8)gTable800Flip[tileIdx] << 12);
                cur->attr2 = (((bank << 16) >> 4) | 0x800) | ((s8)gTable800Tile[tileIdx] + 0xB8);
                gModelCtx->oamUsed += 1;
                cur->attr3 = 0;
                cur = cur->next;
            }
        }
        gModelCtx->oamCur = cur;
        cur = cur->prev;
        head->prev->next = cur->next;
        cur->next->prev = head->prev;
        ring = sprite->oamNodes;
        cur->next = ring;
        ringPrev = ring->prev;
        head->prev = ringPrev;
        ringPrev->next = head;
        cur->next->prev = cur;
    }
}
