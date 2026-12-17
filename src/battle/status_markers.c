/* Animates the status markers drawn over battle units. */

#include "global.h"
#include "struct/scene.h"
#include "struct/effect.h"
#include "struct/menu.h"
#include "struct/sprite.h"
#include "struct/obj.h"
#include "battle/status_markers.h"
#include "actor/actor_candidates.h"
#include "struct/world.h"

extern struct World *gWorld;

struct ModeBlock
{
    u8 filler0[0xA];
    u8 mode;
};

struct Owner
{
    u32 unk0;
    void (*state)(struct Owner *);
    struct Sprite *sprite;
    struct Obj *target;
    s16 timer;
    s16 posX;
    s16 posY;
    s16 index;
    s16 scrollStep;
    u8 filler1A[0x6C - 0x1A];
    struct ModeBlock *block;
};

struct WorldView
{
    struct Scene *scene;
    u8 filler4[0xB - 0x4];
    u8 flags0B;
    u8 filler0C[0x4C - 0xC];
    void *listHead;
    u8 filler50[0x58 - 0x50];
    struct Obj *list58[8];
    u8 filler78[0x7C - 0x78];
    u8 *curObj;
    struct Obj *fig80[2];
    u8 filler88[0x244 - 0x88];
    u32 unk244;
    struct Menu *menu248;
    void *ptr24C;
    void *mapSrc250;
    u8 filler254[0x278 - 0x254];
    struct Owner *obj278;
    u32 unk27C;
    u32 unk280;
    u8 filler284[0x2B0 - 0x284];
    u32 word2B0;
    u8 filler2B4[0x2BF - 0x2B4];
    u8 flags2BF; /* bit 5 (0x20): menu flag, cleared when a menu state ends */
    u8 figMode2C0;
    u8 filler2C1[0x2D8 - 0x2C1];
    struct Effect *oldEffect;
    u8 filler2DC[0x2F9 - 0x2DC];
    u8 mode2F9;
    u8 filler2FA[0x310 - 0x2FA];
    void *task310;
    u8 filler314[0x33F - 0x314];
    u8 hero33F;
    u8 unk340;
    u8 filler341;
    u8 pose342;
    u8 filler343[0x346 - 0x343];
    u8 menuMode346;
    u8 filler347[0x349 - 0x347];
    u8 unk349;
    u8 filler34A[0x364 - 0x34A];
    void *savedList;
    u8 filler368[0x374 - 0x368];
    void *listOut374;
    u8 filler378[4];
    void *scrollObj37C;
    u8 filler380[0x3A5 - 0x380];
    u8 mode3A5;
};
/* An OAM entry from the sprite pool, kept in a ring of entries */
struct MarkerNode
{
    s16 x;    /* OAM attr0: despite the name, the screen y (low 8 bits) */
    s16 y;    /* OAM attr1: the screen x (low 9 bits) */
    u16 tile; /* OAM attr2: palette, priority and tile */
    u16 unk6;
    u8 filler8[4];
    struct MarkerNode *prev;
    struct MarkerNode *next;
};

struct MarkerPose
{
    u8 filler0[6];
    u16 unk6;
    u8 filler8[0x34 - 0x8];
    struct MarkerNode *ring;
};

struct MarkerLink
{
    u16 unk0; /* the unit sprite's screen x */
    s16 y2;   /* its screen y */
    u8 filler4[0x12 - 0x4];
    u8 flags12;
    u8 filler13[0x14 - 0x13];
    u16 mask14;
    u8 filler16[0x34 - 0x16];
    struct MarkerNode *poseList;
};

struct MarkerData
{
    u8 filler0[4];
    s8 unk4;
    s8 unk5;
    s8 unk6;
    u8 filler7[0xB - 0x7];
    u8 unkB;
    u8 unkC;
};

struct MarkerDataU6
{
    u8 filler0[6];
    u8 unk6;
};

struct MarkerObj
{
    u32 self0;
    u8 filler4[0xC];
    struct MarkerLink *link;
    u8 filler14[0x7E - 0x14];
    u8 mode7E;
    u8 filler7F[0xE4 - 0x7F];
    struct MarkerData *data;
    u8 fillerE8[0x118 - 0xE8];
    struct MarkerPose *poseCache;
    u8 filler11C[0x11E - 0x11C];
    u16 flags11E;
    u8 filler120[0x122 - 0x120];
    u8 flags122;
    u8 filler123[0x126 - 0x123];
    u16 timer;
    u8 frame;
    u8 subframe;
};

struct MarkerPool
{
    u8 filler0[2];
    u8 used;
    u8 filler3[0x38 - 0x3];
    struct MarkerNode *free;
};

extern u8 *gModelCtx;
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
 * Animates and draws the status markers over the battle's units, picked by each unit's flags11E:
 * the six enemy slots of gWorld->list58 (mode bits == 4) first, then the two heroes (== 2).
 * Markers are drawn only while flags122 bit 6 is set; the 0x100 marker's animation runs anyway.
 */
void update_world_objects(void)
{
    struct MarkerObj **slot;
    struct MarkerObj *unit;
    s32 i;

    slot = (struct MarkerObj **)((struct WorldView *)gWorld)->list58;
    for (i = 6; i > 0; slot++, i--)
    {
        unit = *slot;
        if (unit == 0 || (unit->mode7E & 6) != 4)
        {
            continue;
        }
        if ((unit->flags11E & 0x100) != 0)
        {
            /* the cached pose is only valid while the unit is linked to itself */
            if ((u32)unit != unit->self0 || (void *)unit->link != (void *)unit->poseCache)
            {
                unit->poseCache = find_lowest_order_pose((struct Actor *)((u8 *)unit + 8));
            }
            marker_flag100_update(unit);
            if ((unit->flags122 & 0x40) == 0)
            {
                continue;
            }
        }
        else
        {
            if ((unit->flags122 & 0x40) == 0)
            {
                continue;
            }
            if ((unit->flags11E & 1) != 0)
            {
                marker_flag1_update(unit);
            }
            else if ((unit->flags11E & 2) != 0)
            {
                marker_flag2_update(unit);
            }
        }
        if ((unit->flags11E & 0xFC) != 0)
        {
            marker_cursor_update(unit);
        }
    }
    /* slot now points at the heroes, list58[6] and [7] */
    for (i = 0; i < 2; i++, slot++)
    {
        unit = *slot;
        if (unit != 0 && (unit->mode7E & 6) == 2 && (unit->flags122 & 0x40) != 0)
        {
            if ((unit->flags11E & 0x400) != 0)
            {
                marker_flag400_update(unit);
            }
            else if ((unit->flags11E & 0x800) != 0)
            {
                marker_flag800_update(unit);
            }
        }
    }
}

/*
 * Animates a unit's 0x100 status marker. The 8-frame cycle advances every 2 or 4 frames. While
 * the unit is shown and its pose slot is free, the marker's two OAM sprites are placed at this
 * frame's offsets and appended to the unit's pose ring.
 */
void marker_flag100_update(struct MarkerObj *obj)
{
    struct MarkerLink *link;
    struct MarkerPool *oamPool;
    struct MarkerNode *sprA;
    struct MarkerNode *sprB;
    struct MarkerNode *poseRing;
    struct MarkerNode *ringPrev;
    s32 ticksLeft;
    s32 xA;
    s32 yA;
    s32 xB;
    s32 yB;
    s32 frame;
    u8 frameIdx;
    u8 hidden;
    s32 otherIdx;

    ticksLeft = obj->timer - 1;
    obj->timer = ticksLeft;
    if ((ticksLeft << 16) == 0)
    {
        frame = obj->frame + 1;
        obj->frame = frame;
        obj->timer = (((frame ^ 1) & 1) << 1) + 2;
        if ((s8)obj->frame > 7)
        {
            obj->frame = 0;
        }
    }
    link = obj->link;
    if (link->poseList != 0 && link->poseList->unk6 == 0)
    {
        hidden = link->flags12 & 0x20;
        if (hidden == 0)
        {
            oamPool = (struct MarkerPool *)gModelCtx;
            sprA = oamPool->free;
            sprB = sprA->next;
            frameIdx = gMarkerFrameIndexTable[(s8)obj->frame];
            oamPool->free = sprB->next;
            oamPool->used += 2;
            sprB->unk6 = 0;
            sprA->unk6 = 0;
            xA = (s8)obj->data->unk5 + (u16)link->y2 - (s8)((struct MarkerDataU6 *)obj->data)->unk6;
            sprA->x = ((s8)gMarkerOffsetXTable[frameIdx] + xA) & 0xFF;
            yA = (s8)obj->data->unk4 + (u16)link->unk0;
            sprA->y = ((s8)gMarkerOffsetYTable[frameIdx] + yA) & 0x1FF;
            sprA->tile = 0xB89B;
            xB = (s8)obj->data->unk5 + (u16)link->y2 - (s8)((struct MarkerDataU6 *)obj->data)->unk6;
            otherIdx = frameIdx ^ 1;
            sprB->x = ((s8)gMarkerOffsetXTable[otherIdx] + xB) & 0xFF;
            yB = (s8)obj->data->unk4 + (u16)link->unk0;
            sprB->y = ((s8)gMarkerOffsetYTable[otherIdx] + yB) & 0x1FF;
            sprB->tile = 0xB89C;
            if (obj->poseCache == 0)
            {
                obj->poseCache = find_lowest_order_pose((struct Actor *)((u8 *)obj + 8));
            }
            sprA->prev->next = sprB->next;
            sprB->next->prev = sprA->prev;
            poseRing = obj->poseCache->ring;
            sprB->next = poseRing;
            ringPrev = poseRing->prev;
            sprA->prev = ringPrev;
            ringPrev->next = sprA;
            sprB->next->prev = sprB;
        }
    }
}
/*
 * Animates and draws the status marker of a unit with flags11E bit 0: one OAM sprite (tile 0xB899)
 * above the unit that swings up and down over 8 frames of 12 ticks each, linked into the unit's
 * pose ring so it is drawn with it. Nothing is drawn while the unit's sprite is hidden
 * (flags12 bit 5).
 */
void marker_flag1_update(struct MarkerObj *obj)
{
    register struct MarkerLink *link asm("r6");
    s32 left = obj->timer - 1;

    obj->timer = left;
    if ((left << 16) == 0)
    {
        obj->frame++;
        obj->timer = 0xC;
        if ((s8)obj->frame > 7)
        {
            obj->frame = 0;
        }
    }
    link = obj->link;
    if (link->poseList != NULL && link->poseList->unk6 == 0 && (link->flags12 & 0x20) == 0)
    {
        struct MarkerPool *pool = (struct MarkerPool *)gModelCtx;
        struct MarkerNode *oam = pool->free;
        struct MarkerNode *ring;
        struct MarkerNode *ringPrev;
        register struct MarkerPose **cache asm("r5");
        s32 top;
        s32 rest;
        s32 screenY;

        pool->free = oam->next;
        pool->used++;
        oam->unk6 = 0;
        top = link->y2 + obj->data->unk5 - obj->data->unk6;
        rest = top - 8;
        /* up by one pixel a frame for frames 0-4, back down for 5-7 */
        if ((s8)obj->frame <= 4)
        {
            screenY = rest - (s8)obj->frame;
        }
        else
        {
            register s32 low asm("r0") = top - 0x10;

            screenY = low + (s8)obj->frame;
        }
        oam->x = screenY & 0xFF;
        oam->y = ((s8)obj->data->unk4 + link->unk0 - 3) & 0x1FF;
        oam->tile = 0xB899;
        cache = &obj->poseCache;
        if (*cache == NULL)
        {
            *cache = find_lowest_order_pose((struct Actor *)((u8 *)obj + 8));
        }
        /* move the entry from the free list into the pose's ring */
        oam->prev->next = oam->next;
        oam->next->prev = oam->prev;
        ring = (*cache)->ring;
        oam->next = ring;
        ringPrev = ring->prev;
        oam->prev = ringPrev;
        ring->prev = oam;
        ringPrev->next = oam;
    }
}

/*
 * Animates and draws the status marker of a unit with flags11E bit 1: one OAM sprite (tile 0xB89A)
 * above the unit that swings up and down over 8 frames (frames 2 and 6 last 6 ticks, the others 12),
 * linked into the unit's pose ring so it is drawn with it. Nothing is drawn while the unit's sprite
 * is hidden (flags12 bit 5).
 */
void marker_flag2_update(struct MarkerObj *obj)
{
    register struct MarkerLink *link asm("r6");
    u16 *timer = &obj->timer;
    s32 left = *timer - 1;
    s32 frameTicks;

    *timer = left;
    if ((left << 16) == 0)
    {
        obj->frame++;
        if ((s8)obj->frame == 2 || (s8)obj->frame == 6)
        {
            frameTicks = 6;
        }
        else
        {
            frameTicks = 0xC;
        }
        *timer = frameTicks;
        if ((s8)obj->frame > 7)
        {
            obj->frame = 0;
        }
    }
    link = obj->link;
    if (link->poseList != NULL && link->poseList->unk6 == 0 && (link->flags12 & 0x20) == 0)
    {
        struct MarkerPool *pool = (struct MarkerPool *)gModelCtx;
        struct MarkerNode *oam = pool->free;
        struct MarkerNode *ring;
        struct MarkerNode *ringPrev;
        register struct MarkerPose **cache asm("r5");
        s32 top;
        s32 rest;
        s32 screenY;

        pool->free = oam->next;
        pool->used++;
        oam->unk6 = 0;
        top = link->y2 + obj->data->unk5 - obj->data->unk6;
        rest = top - 8;
        /* up by one pixel a frame for frames 0-4, back down for 5-7 */
        if ((s8)obj->frame <= 4)
        {
            screenY = rest - (s8)obj->frame;
        }
        else
        {
            register s32 low asm("r0") = top - 0x10;

            screenY = low + (s8)obj->frame;
        }
        oam->x = screenY & 0xFF;
        oam->y = ((s8)obj->data->unk4 + link->unk0 - 3) & 0x1FF;
        oam->tile = 0xB89A;
        cache = &obj->poseCache;
        if (*cache == NULL)
        {
            *cache = find_lowest_order_pose((struct Actor *)((u8 *)obj + 8));
        }
        /* move the entry from the free list into the pose's ring */
        oam->prev->next = oam->next;
        oam->next->prev = oam->prev;
        ring = (*cache)->ring;
        oam->next = ring;
        ringPrev = ring->prev;
        oam->prev = ringPrev;
        ring->prev = oam;
        ringPrev->next = oam;
    }
}

void marker_cursor_update(struct MarkerObj *obj)
{
    s16 sel = (s8)obj->subframe;
    struct MarkerLink *link;

    if ((gWorld->figMode2C0.byte & 8) == 0 && (gWorld->word2B0 & 0x3F) == 0x20)
    {
        s32 mask = (obj->flags11E & 0xFC) >> 2;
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
        obj->subframe = sel;
    }
    if (sel < 0)
    {
        return;
    }
    link = obj->link;
    if (link->poseList != NULL && link->poseList->unk6 == 0 && (link->flags12 & 0x20) == 0)
    {
        struct MarkerPool *pool = (struct MarkerPool *)gModelCtx;
        struct MarkerNode *a = pool->free;
        struct MarkerNode *b = a->next;
        struct MarkerPose **cache;
        s32 bob;
        s32 bx;

        pool->free = b->next;
        pool->used += 2;
        b->unk6 = 0;
        a->unk6 = 0;
        a->x = ((s8)obj->data->unkC + link->y2 - 0xC) & 0xFF;
        a->y = (((s8)obj->data->unkB + link->unk0 - 8) & 0x1FF) | 0x4000;
        {
            s32 tile = (sel >> 1) * 4 + 0x89;
            s32 attr2;

            attr2 = (sel > 3 ? 0xC800 : 0xB800) | tile;
            a->tile = attr2;
        }
        sel &= 1;
        bob = 0;
        if ((gWorld->word2B0 & 0x3F) < 0x20)
        {
            bob = 1;
        }
        bx = link->y2 + (s8)obj->data->unkC - 0xC + (sel ? 2 : -2) * bob;
        bx = (bx & 0xFF) | 0x8000;
        b->x = bx;
        b->y = ((s8)obj->data->unkB + link->unk0 + 8) & 0x1FF;
        b->tile = (sel * 2 + 0x95) | 0xB800;
        cache = &obj->poseCache;
        if (*cache == NULL)
        {
            *cache = find_lowest_order_pose((struct Actor *)((u8 *)obj + 8));
        }
        /* move the two entries from the free list into the pose's ring */
        a->prev->next = b->next;
        b->next->prev = a->prev;
        b->next = (*cache)->ring;
        a->prev = b->next->prev;
        a->prev->next = a;
        b->next->prev = b;
    }
}

/* Steps the marker's animation (gTable400Timer gives how long each frame lasts). While the
   linked unit is visible and not hidden, it takes a pair of OAM entries from the sprite
   pool, places them over the unit at the marker's offset (gTable400Y) and puts them on
   the unit's ring of entries. */
void marker_flag400_update(struct MarkerObj *obj)
{
    struct MarkerLink *link;
    struct MarkerPool *pool;
    struct MarkerNode *partA;
    struct MarkerNode *partB;
    struct MarkerNode *ring;
    struct MarkerNode *ringPrev;
    s32 remaining = obj->timer - 1;
    s32 bank;
    register s32 bit asm("r2");
    s32 t;
    s32 pos;
    s32 screenY;
    s32 unitX;
    s32 unitY;
    s32 tileBank;
    u16 mask;

    obj->timer = remaining;
    if ((remaining << 16) == 0)
    {
        obj->frame++;
        if ((s8)obj->frame > 9)
        {
            obj->frame = 0;
        }
        obj->timer = gTable400Timer[(s8)obj->frame];
    }
    link = obj->link;
    if (link->poseList != 0 && link->poseList->unk6 == 0 && (link->flags12 & 0x20) == 0)
    {
        bank = 0;
        mask = link->mask14;
        if ((mask & 1) == 0)
        {
            bit = 1;
        next_bank:
            t = (bank << 16) + 0x10000;
            bank = (u32)t >> 16;
            pos = t >> 16;
            if (pos <= 15 && ((mask >> pos) & bit) == 0)
                goto next_bank;
        }
        pool = (struct MarkerPool *)gModelCtx;
        partA = pool->free;
        unitX = (s16)link->unk0;
        unitY = link->y2;
        screenY = unitY + (s8)gTable400Y[(s8)obj->frame];
        partB = partA->next;
        pool->free = partB->next;
        pool->used += 2;
        partB->unk6 = 0;
        partA->unk6 = 0;
        partA->x = screenY & 0xFF;
        partA->y = ((unitX - 0xC) & 0x1FF) | 0x4000;
        tileBank = (bank << 16) >> 4;
        partA->tile = tileBank | 0x8BA;
        partB->x = (screenY & 0xFF) | 0x8000;
        partB->y = (unitX + 4) & 0x1FF;
        partB->tile = tileBank | 0x8BE;

        partA->prev->next = partB->next;
        partB->next->prev = partA->prev;
        ring = link->poseList;
        partB->next = ring;
        ringPrev = ring->prev;
        partA->prev = ringPrev;
        ringPrev->next = partA;
        partB->next->prev = partB;
    }
}

/* Animates a flag-0x800 marker: its frame ticks every 5 steps (wrapping after 25), and when the link's pose ring
 * is idle the five ring sprites of the current frame are drawn from the sprite pool into the link's ring, in a
 * palette bank picked from the link's mask. */
void marker_flag800_update(struct MarkerObj *obj)
{
    struct MarkerLink *link;
    struct MarkerNode *head;
    struct MarkerNode *cur;
    struct MarkerNode *headPrev;
    struct MarkerNode *ring;
    struct MarkerNode *ringPrev;
    s32 linkX;
    s32 linkY;
    s32 timerLeft;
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
    s32 screenX;
    s32 baseX;
    s32 bankAttr;

    timerLeft = obj->timer - 1;
    obj->timer = timerLeft;
    if ((timerLeft << 16) == 0)
    {
        obj->timer = 5;
        frame = obj->frame + 1;
        obj->frame = frame;
        if ((s8)frame > 25)
        {
            obj->frame = 0;
        }
    }
    link = obj->link;
    if (link->poseList != 0 && link->poseList->unk6 == 0 && (link->flags12 & 0x20) == 0)
    {
        bank = 0;
        mask = link->mask14;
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
        head = ((struct MarkerPool *)gModelCtx)->free;
        cur = head;
        linkX = (s16)link->unk0;
        linkY = link->y2;
        for (ringIndex = 0; ringIndex <= 4; ringIndex++)
        {
            frameS = (s8)obj->frame;
            rangeLo = gTable800Lo[ringIndex];
            if (frameS >= rangeLo && frameS <= (s8)gTable800Hi[ringIndex])
            {
                rel = frameS - rangeLo;
                tileIdx = (rel + (s8)gTable800Ofs[ringIndex]) % 10;
                cur->x = ((s8)gTable800Y[ringIndex] + linkY - rel) & 0xFF;
                baseX = gTable800X[ringIndex] + linkX;
                screenX = gTable800X2[tileIdx] + baseX;
                cur->y = (screenX & 0x1FF) | ((s8)gTable800Flip[tileIdx] << 12);
                bankAttr = (bank << 16) >> 4;
                cur->tile = (bankAttr | 0x800) | ((s8)gTable800Tile[tileIdx] + 0xB8);
                ((struct MarkerPool *)gModelCtx)->used += 1;
                cur->unk6 = 0;
                cur = cur->next;
            }
        }
        ((struct MarkerPool *)gModelCtx)->free = cur;
        cur = cur->prev;
        headPrev = head->prev;
        headPrev->next = cur->next;
        cur->next->prev = head->prev;
        ring = link->poseList;
        cur->next = ring;
        ringPrev = ring->prev;
        head->prev = ringPrev;
        ringPrev->next = head;
        cur->next->prev = cur;
    }
}
