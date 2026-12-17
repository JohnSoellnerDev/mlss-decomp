#include "global.h"
#include "ram_routines.h"
#include "struct/sprite_entry.h"
#include "struct/slot_sprite.h"
#include "struct/frame_rec.h"
#include "actor/actor_candidates.h"
#include "actor/link_anim.h"
#include "effect/particle_points.h"
#include "gfx/screen_wipe.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/agb_main.h"
#include "text/text_window.h"

struct SpriteObj
{
    u8 filler0[0x08];
    struct SpriteEntry *entry;
    u8 filler0C[0x28 - 0x0C];
    struct SpriteObj *main;
    struct SpriteObj *owner;
    struct SpriteObj *child;
    u8 filler34[0x38 - 0x34];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler44[0x4C - 0x44];
    void (*callback)(struct SpriteObj *obj);
    u8 filler50[0x9C - 0x50];
    u32 mode;
    u32 unkA0;
    u32 phaseTimer;
    u32 phase;
    u16 timer;
    u16 timer2;
    u8 fillerB0[0x113 - 0xB0];
    u8 unk113;
};

/*
 * A screen wipe (iris) task: iris_timer_step redraws the window shape each frame from
 * framesLeft and duration, and the task ends (calling release) when framesLeft runs out.
 */
struct ShapeTask
{
    u8 filler0[0x18];
    void *cls;
    void *buffer;           /* the shape's vertices (struct WipeVertex), or -1 when it failed */
    void (*release)(u32 arg);
    u32 releaseArg;         /* also the shape's own data: (x, y, radius) or a vertex callback */
    u8 filler28[0x32 - 0x28];
    u8 vertexCount;
    u8 kind;                /* the shape; each comes in a pair that runs in opposite directions */
    u8 filler34[0x40 - 0x34];
    s16 framesLeft;
    u16 duration;
};

/* A vertex of a wipe shape, in 8.8 fixed-point screen coordinates. */
struct WipeVertex
{
    s32 x;
    s32 y;
};

#define WIPE_VERTS(task) ((struct WipeVertex *)(task)->buffer)


extern const u8 gShapeTaskClass[];

/* sprite_release, for iris_timer_step to inline. */
static inline void shape_task_release(struct ShapeTask *obj, u32 freeMem)
{
    obj->cls = (void *)gShapeTaskClass;
    if (obj->buffer != (void *)-1)
    {
        stop_dma_channel();
        if (obj->buffer != NULL)
        {
            heap_free(obj->buffer);
        }
        if (obj->release != NULL)
        {
            obj->release(obj->releaseArg);
        }
    }
    task_remove((struct ListNode *)obj, freeMem);
}

#define SCREEN_WIDTH  240
#define SCREEN_HEIGHT 160
#define FX8(n) ((n) << 8)

extern u8 gUnk_03000ED0;
extern u32 gUnk_03000F6C;
extern const u8 gShapeTaskClass[];
extern const u8 gHeapTagKindSpriteBuf[];

u32 mt19937_next(void);

struct SlotHero
{
    u8 filler0[0x10];
    struct SlotSprite *sprite;
    u8 filler14[0x11E - 0x14];
    u16 unk11E;
};

struct SlotWorld
{
    u8 filler0[0x70];
    struct SlotHero *heroA;
    struct SlotHero *heroB;
    u8 filler78[0x220 - 0x78];
    struct SlotSprite *slots[2];
};

/* FrameSpr.flags12 bit by bit */
struct SprFlags12
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 hidden : 1;
    u8 hi : 2;
} __attribute__((packed));

/* The sprite an actor draws with (FrameActor.spr). */
struct FrameSpr
{
    s16 x;
    s16 y;
    u16 h4;
    u16 h6;
    u16 h8;
    u16 hA;
    u16 hC;
    u8 filler0E[0x11 - 0x0E];
    u8 lo11 : 6;
    u8 flip6 : 1;
    u8 flip7 : 1;
    u8 flags12;     /* struct SprFlags12 */
    u8 filler13[0x16 - 0x13];
    u16 anim;
    u8 filler18[0x1E - 0x18];
    u8 bank : 4;
    u8 hi1E : 4;
    u8 filler1F;
    u8 b20;
    u8 b21;
    u8 filler22;
    u8 b23;
};

struct FrameHero;

struct FrameLink
{
    u8 filler0[0x1C];
    u8 flags1C;
};

/* An actor: a node of gWorld's draw list (list78), also embedded at +8 in each hero. */
struct FrameActor
{
    struct FrameActor *next;
    u32 unk4;
    struct FrameSpr *spr;
    u8 filler0C[0x10 - 0x0C];
    s32 x;
    s32 y;
    s32 z;
    u8 filler1C[0x28 - 0x1C];
    struct FrameHero *owner;
    u8 filler2C[0x30 - 0x2C];
    struct FrameActor *link30;      /* the children (chained by their own link30) */
    u8 filler34[0x38 - 0x34];
    s32 savedX;
    s32 savedY;
    s32 savedZ;
    u8 filler44[0x75 - 0x44];
    u8 depth75;
    u8 filler76[0x79 - 0x76];
    u8 flags79;
    u8 filler7A[0xC7 - 0x7A];
    u8 stepXC7;
    u8 fillerC8[0xDC - 0xC8];
    u16 *stateDC;
    u8 fillerE0[0xE4 - 0xE0];
    s16 sE4;
    u8 fillerE6[0xE8 - 0xE6];
    struct FrameLink *linkE8;
    u8 fillerEC[0xEE - 0xEC];
    s16 sEE;
    u8 fillerF0[0x10A - 0xF0];
    u8 step10A;
    u8 filler10B[0x116 - 0x10B];
    u16 flags116;
};

/* A hero (gWorld->groups): a ring of heroes chained by next, with its own actor at +8. */
struct FrameHero
{
    struct FrameHero *next;
    u32 unk4;
    struct FrameActor actor;
};

struct FrameRecTable
{
    u8 filler0[0x2C];
    struct FrameRec *recs;
};

/* gWorld as sprite_frame_update sees it. */
struct FrameWorld
{
    u8 filler0[0x0A];
    u8 lo2 : 2;
    u8 heldA : 2;
    u8 heldB : 2;
    u8 hiA : 2;
    u8 fillerB;
    u8 flagsC;
    u8 fillerD[0x14 - 0x0D];
    u16 recMask;
    u8 filler16[0x58 - 0x16];
    struct FrameHero *groups[8];    /* 6 and 7 are the two heroes */
    struct FrameActor *list78;
    u8 filler7C[0x200 - 0x7C];
    struct FrameSpr *sprites[8];
    u8 filler220[0x248 - 0x220];
    struct FrameRecTable *recTable;
    void *screen24C;
};

#define FRAME_WORLD ((struct FrameWorld *)gWorld)

/* gAnimStepTable: (dx, dy, until) triples, the step to add until the frame counter passes `until`;
   until == -1 ends the table. */
extern const s16 gAnimStepTable[];

/* gUnk_03000BD4: bits 1-2 nonzero selects the alternate palettes */
struct PalMode
{
    u8 b0 : 1;
    u8 alt : 2;
    u8 rest : 5;
};

extern u32 gUnk_03000FC0;
extern u8 gUnk_03000BD4;
extern struct SlotWorld *gWorld;
extern u16 gGlyphIndexTable[];
extern u32 gMapTable[];
extern u8 gUnk_02000280[];
extern u8 *gMemRoutines;
extern u8 iwram_fill[];
extern u8 iwram_copy[];

extern s16 gShapeTable[];
/* Corner (a, b) rotated by the 256-step angle ang, in 1/256 pixels. */
#define WIPE_ROT_X(a, b, ang) ((a) * (gCosineTable[(ang) & 0xFF] / 64) - (b) * (gSineTable[(ang) & 0xFF] / 64))
#define WIPE_ROT_Y(a, b, ang) ((b) * (gCosineTable[(ang) & 0xFF] / 64) + (a) * (gSineTable[(ang) & 0xFF] / 64))

/* Turns the point (*pa, *pb) by the 256-step angle a (nothing to do for 0). The table values are
   used at 1/64 and the products divided by 256. */
static inline void wipe_rotate(s32 *pa, s32 *pb, u8 a)
{
    if (a != 0)
    {
        s32 a0 = *pa;

        *pa = (a0 * (gCosineTable[a] / 64) - *pb * (gSineTable[a] / 64)) / 256;
        *pb = (*pb * (gCosineTable[a] / 64) + a0 * (gSineTable[a] / 64)) / 256;
    }
}

void sprite_frame_update(void)
{
    s32 i;
    struct FrameActor *node;

    /* Per-frame pass over the sprite world: refreshes record flags, binds slots,
       moves grouped actors with their group leader, syncs the paired pair of heroes,
       then writes screen entries and advances the animation step table. */
    FRAME_WORLD->heldA &= ~FRAME_WORLD->heldB;
    FRAME_WORLD->heldB = 0;

    for (i = 0; i < 8; i++)
    {
        u32 bit = 1 << i;

        if (!(FRAME_WORLD->recTable->recs[i].flags & 3))
            FRAME_WORLD->recMask &= ~bit;
        else
            FRAME_WORLD->recMask |= bit;
    }

    for (i = 0; i < 8; i++)
    {
        struct FrameSpr *sprite = FRAME_WORLD->sprites[i];

        if (!((struct SprFlags12 *)&sprite->flags12)->hidden)
        {
            if (((struct SprFlags12 *)&sprite->flags12)->b3)
                obj_bind_slots((struct PoolRecord *)sprite);
        }
    }

    for (i = 0; i < 8; i++)
    {
        struct FrameHero *grp = FRAME_WORLD->groups[i];
        struct FrameHero *ring = grp->next;

        if (ring != NULL && grp->actor.linkE8 != NULL && (grp->actor.linkE8->flags1C & 0x80))
        {
            s32 dx = grp->actor.x - grp->actor.savedX;
            s32 dy = grp->actor.y - grp->actor.savedY;
            s32 dz = grp->actor.z - grp->actor.savedZ;

            for (; ring != grp; ring = ring->next)
            {
                ring->actor.x += dx;
                ring->actor.y += dy;
                ring->actor.z += dz;
            }
        }
    }

    for (i = 0; i < 8; i++)
    {
        struct FrameHero *grp = FRAME_WORLD->groups[i];
        s32 dx = grp->actor.x - grp->actor.savedX;
        s32 dy = grp->actor.y - grp->actor.savedY;
        s32 dz = grp->actor.z - grp->actor.savedZ;
        struct FrameActor *child;

        for (child = grp->actor.link30; child != NULL; child = child->link30)
        {
            if (child->flags79 & 8)
            {
                child->x += dx;
                child->y += dy;
                child->z += dz;
            }
        }
    }

    if (FRAME_WORLD->flagsC & 0x80)
    {
        struct FrameHero *leadHero = FRAME_WORLD->groups[6];
        struct FrameActor *src;
        struct FrameActor *dst;
        struct FrameSpr *spr;

        if (leadHero->actor.sEE != 0)
        {
            struct FrameHero *followHero;

            src = &leadHero->actor;
            followHero = FRAME_WORLD->groups[7];
            dst = &followHero->actor;
            spr = dst->spr;
            if ((spr->anim | ((spr->bank + 1) << 12)) == 0x206D)
                followHero->actor.depth75 = leadHero->actor.depth75 + 1;
            else if ((spr->anim | ((spr->bank + 1) << 12)) == 0x206E)
            {
                if (spr->b21 == 1 && spr->b23 <= 9)
                    followHero->actor.depth75 = leadHero->actor.depth75 + 1;
                else
                    dst->depth75 = src->depth75 - 1;
            }
            else if ((spr->anim | ((spr->bank + 1) << 12)) == 0x2075)
            {
                if (spr->b21 == 0)
                    followHero->actor.depth75 = leadHero->actor.depth75 + 1;
                else
                    followHero->actor.depth75 = leadHero->actor.depth75 - 1;
            }
            else if ((spr->anim | ((spr->bank + 1) << 12)) != 0x206C)
                followHero->actor.depth75 = leadHero->actor.depth75 - 1;
            else if ((spr->b21 == 2 && spr->b23 > 3) || spr->b21 == 3 || (spr->b21 == 5 && spr->b23 > 1))
                dst->depth75 = src->depth75 - 1;
            else
                dst->depth75 = src->depth75 + 1;
        }
        else
        {
            struct FrameHero *followHero;

            followHero = FRAME_WORLD->groups[7];
            src = &followHero->actor;
            dst = &leadHero->actor;
            spr = dst->spr;
            if ((spr->anim | ((spr->bank + 1) << 12)) == 0x203E)
                leadHero->actor.depth75 = followHero->actor.depth75 + 1;
            else if ((spr->anim | ((spr->bank + 1) << 12)) == 0x203F)
            {
                if (spr->b21 == 1 && spr->b23 <= 9)
                    leadHero->actor.depth75 = followHero->actor.depth75 + 1;
                else
                    dst->depth75 = src->depth75 - 1;
            }
            else if ((spr->anim | ((spr->bank + 1) << 12)) == 0x2046)
            {
                if (spr->b21 == 0)
                    leadHero->actor.depth75 = followHero->actor.depth75 + 1;
                else
                    leadHero->actor.depth75 = followHero->actor.depth75 - 1;
            }
            else if ((spr->anim | ((spr->bank + 1) << 12)) != 0x203D)
                leadHero->actor.depth75 = followHero->actor.depth75 - 1;
            else if ((spr->b21 == 2 && spr->b23 > 3) || spr->b21 == 3 || (spr->b21 == 5 && spr->b23 > 1))
                dst->depth75 = src->depth75 - 1;
            else
                dst->depth75 = src->depth75 + 1;
        }
        dst->x = src->x;
        dst->y = src->y;
        dst->z = src->z;
        dst->spr->h4 = src->spr->h4;
        dst->spr->h6 = src->spr->h6;
        dst->spr->h8 = src->spr->h8;
        dst->spr->hA = src->spr->hA;
        dst->spr->hC = src->spr->hC;
        dst->spr->flip6 = src->spr->flip6;
        dst->spr->flip7 = src->spr->flip7;
        ((struct SprFlags12 *)&dst->spr->flags12)->mode = ((struct SprFlags12 *)&src->spr->flags12)->mode;
        ((struct SprFlags12 *)&dst->spr->flags12)->b4 = ((struct SprFlags12 *)&src->spr->flags12)->b4;
        dst->spr->b20 = src->spr->b20;
    }

    for (node = FRAME_WORLD->list78; node != NULL; node = node->next)
    {
        struct FrameSpr *spr;
        struct FrameHero *owner;
        struct FrameHero *hero;

        node->savedX = node->x;
        node->savedY = node->y;
        node->savedZ = node->z;
        spr = node->spr;
        if (spr == NULL || ((struct SprFlags12 *)&spr->flags12)->hidden)
            continue;
        if (node->unk4 != 0)
        {
            spr->x = 0x78;
            node->spr->y = 0x50;
            continue;
        }
        owner = node->owner;
        if (owner == NULL || &owner->actor != node)
        {
            write_screen_entry(FRAME_WORLD->screen24C, (struct SpriteObj *)node);
            continue;
        }
        if (*owner->actor.stateDC == 0)
            continue;
        write_screen_entry(FRAME_WORLD->screen24C, (struct SpriteObj *)node);
        hero = node->owner;
        if (hero == NULL || &hero->actor != node || hero->actor.sE4 < 0)
            continue;
        if (hero->actor.flags116 & 0x100)
        {
            const s16 *step;
            u32 frame;
            struct FrameActor *child;
            struct FrameHero *ring;

            step = gAnimStepTable;
            frame = hero->actor.step10A++;
            while (step[2] < (s32)frame)
            {
                step += 3;
                if (step[2] == -1)
                {
                    step = gAnimStepTable;
                    hero->actor.step10A = 0;
                    break;
                }
            }
            hero->actor.stepXC7 = step[0];
            hero->actor.spr->x += step[0];
            hero->actor.spr->y += step[1];
            for (child = hero->actor.link30; child != NULL; child = child->link30)
            {
                if (child->flags79 & 8)
                {
                    child->spr->x += step[0];
                    child->spr->y += step[1];
                }
            }
            if (hero->next != NULL)
            {
                for (ring = hero->next; ring != hero; ring = ring->next)
                {
                    ring->actor.spr->x += step[0];
                    ring->actor.spr->y += step[1];
                    for (child = ring->actor.link30; child != NULL; child = child->link30)
                    {
                        if (child->flags79 & 8)
                        {
                            child->spr->x += step[0];
                            child->spr->y += step[1];
                        }
                    }
                }
            }
        }
        else
        {
            hero->actor.step10A = 0;
        }
    }
}

extern u8 gSys[];
void update_slot_sprites(void)
{
    u32 palBase = (u32)gUnk_02000280;
    u32 level;
    s32 i;
    struct SlotSprite *obj;
    u32 bit;
    s32 mask;
    u8 *pal;
    struct SlotHero *hero;
    void (*copy)(u8 *, u8 *, u32);
    u32 idx;

    if (test_flag((u8 *)gUnk_03000FC0 + 0x38C, 0, 0x205) == 0)
    {
        if (test_flag((u8 *)gUnk_03000FC0 + 0x38C, 0, 0x204) == 0)
        {
            level = test_flag((u8 *)gUnk_03000FC0 + 0x38C, 0, 0x203) != 0;
        }
        else
        {
            level = 2;
        }
    }
    else
    {
        level = 3;
    }
    if (level == 0)
    {
        return;
    }
    for (i = 0; i < 2; i++)
    {
        obj = gWorld->slots[i];
        if (obj == NULL || (obj->unk13 & 3) != 0)
        {
            continue;
        }
        gWorld->slots[i] = NULL;
        bit = 0;
        mask = obj->palMask;
        while (((mask >> bit) & 1) == 0)
        {
            bit++;
        }
        pal = (u8 *)((bit << 5) + palBase);
        hero = gWorld->heroA;
        if (hero->sprite != obj)
        {
            hero = gWorld->heroB;
            if (hero->unk11E & 2)
            {
                copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
                idx = gGlyphIndexTable[(gSys[0x888] & 6) ? 0x1A : 0x19];
                copy((u8 *)gMapTable + *(gMapTable + idx), pal, 0x20);
            }
            else if (hero->unk11E & 1)
            {
                copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
                idx = gGlyphIndexTable[(gSys[0x888] & 6) ? 0x18 : 0x17];
                copy((u8 *)gMapTable + *(gMapTable + idx), pal, 0x20);
            }
        }
        else
        {
            if (hero->unk11E & 2)
            {
                copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
                idx = gGlyphIndexTable[(gSys[0x888] & 6) ? 0x16 : 0x15];
                copy((u8 *)gMapTable + *(gMapTable + idx), pal, 0x20);
            }
            else if (hero->unk11E & 1)
            {
                copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
                idx = gGlyphIndexTable[(gSys[0x888] & 6) ? 0x14 : 0x13];
                copy((u8 *)gMapTable + *(gMapTable + idx), pal, 0x20);
            }
        }
        if ((gSys[0x888] & 6) == 0)
        {
            if (level == 1)
            {
                ((u16 *)pal)[1] = 0x214A;
            }
            else if (level == 2)
            {
                ((u16 *)pal)[1] = 0x56F7;
            }
            else if (level == 3)
            {
                ((u16 *)pal)[1] = 0x33BF;
            }
        }
        else
        {
            if (level == 1)
            {
                ((u16 *)pal)[1] = 0x14E6;
            }
            else if (level == 2)
            {
                ((u16 *)pal)[1] = 0x4A93;
            }
            else if (level == 3)
            {
                ((u16 *)pal)[1] = 0x275B;
            }
        }
    }
}
