/* Sprite nodes and object pool: per-frame sprite updates, slot allocation, object spawn and
 * release, and OAM output of active parts. */

#include "global.h"
#include "struct/slot_sprite.h"
#include "struct/frame_rec.h"
#include "struct/sys.h"
#include "struct/world.h"
#include "struct/sprite_obj.h"
#include "struct/party_member.h"
#include "struct/sprite_flags12.h"
#include "struct/part_template.h"
#include "struct/slot_table.h"
#include "struct/rec_flags29.h"
#include "struct/rec_flags11.h"
#include "struct/draw_node.h"
#include "struct/sprite_node.h"
#include "ram_routines.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "text/text_window.h"
#include "structs.h"
#include "battle/battle_display.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "script/part_cmds.h"
#include "system/agb_main.h"

extern struct World *gWorld;

extern struct Sys gSys;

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

/* gAnimStepTable: (dx, dy, until) triples, the step to add until the frame counter passes `until`;
   until == -1 ends the table. */
extern const s16 gAnimStepTable[];

extern u32 gUnk_03000FC0;
extern u16 gGlyphIndexTable[];
extern u32 gMapTable[];
extern u8 gUnk_02000280[];
extern u8 iwram_copy[];

void sprite_frame_update(void)
{
    s32 i;
    struct FrameActor *node;

    /* Per-frame pass over the sprite world: refreshes record flags, binds slots,
       moves grouped actors with their group leader, syncs the paired pair of heroes,
       then writes screen entries and advances the animation step table. */
    gWorld->mode.bits.m2 &= ~gWorld->mode.bits.f45;
    gWorld->mode.bits.f45 = 0;

    for (i = 0; i < 8; i++)
    {
        u32 bit = 1 << i;

        if (!(((struct FrameRecTable *)gWorld->menu248)->recs[i].flags & 3))
            gWorld->recMask &= ~bit;
        else
            gWorld->recMask |= bit;
    }

    for (i = 0; i < 8; i++)
    {
        struct FrameSpr *sprite = (struct FrameSpr *)gWorld->sprites[i];

        if (!((struct SprFlags12 *)&sprite->flags12)->hidden)
        {
            if (((struct SprFlags12 *)&sprite->flags12)->b3)
                obj_bind_slots((struct PoolRecord *)sprite);
        }
    }

    for (i = 0; i < 8; i++)
    {
        struct FrameHero *grp = (struct FrameHero *)gWorld->slots[i];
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
        struct FrameHero *grp = (struct FrameHero *)gWorld->slots[i];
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

    if (gWorld->flagsC.byte & 0x80)
    {
        struct FrameHero *leadHero = (struct FrameHero *)gWorld->slots[HERO_SLOT_A];
        struct FrameActor *src;
        struct FrameActor *dst;
        struct FrameSpr *spr;

        if (leadHero->actor.sEE != 0)
        {
            struct FrameHero *followHero;

            src = &leadHero->actor;
            followHero = (struct FrameHero *)gWorld->slots[HERO_SLOT_B];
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

            followHero = (struct FrameHero *)gWorld->slots[HERO_SLOT_B];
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

    for (node = (struct FrameActor *)gWorld->layers; node != NULL; node = node->next)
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
            write_screen_entry(gWorld->focus24C, (struct SpriteObj *)node);
            continue;
        }
        if (*owner->actor.stateDC == 0)
            continue;
        write_screen_entry(gWorld->focus24C, (struct SpriteObj *)node);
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
        obj = ((struct SlotWorld *)gWorld)->slots[i];
        if (obj == NULL || (obj->unk13 & 3) != 0)
        {
            continue;
        }
        ((struct SlotWorld *)gWorld)->slots[i] = NULL;
        bit = 0;
        mask = obj->palMask;
        while (((mask >> bit) & 1) == 0)
        {
            bit++;
        }
        pal = (u8 *)((bit << 5) + palBase);
        hero = (struct SlotHero *)gWorld->slots[HERO_SLOT_A];
        if (hero->sprite != obj)
        {
            hero = (struct SlotHero *)gWorld->slots[HERO_SLOT_B];
            if (hero->unk11E & 2)
            {
                copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
                idx = gGlyphIndexTable[gSys.linkMode ? 0x1A : 0x19];
                copy((u8 *)gMapTable + *(gMapTable + idx), pal, 0x20);
            }
            else if (hero->unk11E & 1)
            {
                copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
                idx = gGlyphIndexTable[gSys.linkMode ? 0x18 : 0x17];
                copy((u8 *)gMapTable + *(gMapTable + idx), pal, 0x20);
            }
        }
        else
        {
            if (hero->unk11E & 2)
            {
                copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
                idx = gGlyphIndexTable[gSys.linkMode ? 0x16 : 0x15];
                copy((u8 *)gMapTable + *(gMapTable + idx), pal, 0x20);
            }
            else if (hero->unk11E & 1)
            {
                copy = MEM_ROUTINE(void (*)(u8 *, u8 *, u32), iwram_copy);
                idx = gGlyphIndexTable[gSys.linkMode ? 0x14 : 0x13];
                copy((u8 *)gMapTable + *(gMapTable + idx), pal, 0x20);
            }
        }
        if (gSys.linkMode == 0)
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

struct SpriteLink
{
    u8 filler0[0xA];
    u8 flags;
    u8 filler0C[0x30 - 0xB];
    struct SpriteLink *next;
};

struct SpriteEntry
{
    u16 posX;
    u16 posY;
    u8 filler4[4];
    struct SpriteLink link8;
    u8 filler3C[0x7E - 0x3C];
    u8 state;
    u8 filler7F[0x12D - 0x7F];
    u8 type;
};

struct SpriteInfo
{
    u8 unk0;
    u8 unk1;
};

struct PoolRecord
{
    u8 filler0[4];
    u16 unk4;
    u16 unk6;
    u16 unk8;
    u16 unkA;
    u16 unkC;
    u8 filler0E[0x11 - 0x0E];
    u8 flags11;
    u8 flags12;
    u8 flags13;
    u16 mask14;
    u8 filler16[0x1C - 0x16];
    u16 half1C;
    u8 filler1E;
    u8 flags1F;
    u8 unk20;
    u8 filler21[0x29 - 0x21];
    u8 flags29;
    u8 filler2A[0x5C - 0x2A];
    u32 unk5C;
    u32 unk60;
};
struct ChildBits
{
    u8 f0 : 2;
    u8 f2 : 2;
    u8 f4 : 2;
    u8 f6 : 2;
};

struct PoolFlags
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct PoolBits76
{
    u8 filler0[0x76];
    u8 bit0 : 1;
    u8 busy : 2;
    u8 rest : 5;
};

struct PoolBits77
{
    u8 filler0[0x77];
    u8 lo5 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct RecFlags12
{
    u8 lo4 : 4;
    u8 b4 : 1;
    u8 hi3 : 3;
};

struct RecFlags13
{
    u8 lo2 : 2;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 rest : 4;
};

struct PoolObj
{
    struct PoolObj *next; /* in gWorld->list78, the live objects */
    void *unk4;           /* partner object pointing back here; both links are cleared on release */
    struct PoolRecord *record;
    void *buffer;         /* chain of struct SpriteNode, given back on release */
    s32 unk10;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x28 - 0x1C];
    struct PoolObj *ring;    /* owner (obj_spawn's tmpl); the owner's own object sits at ring + 8 */
    u32 unk2C;
    struct PoolObj *sibling; /* next object of the same owner, chained from the owner's object */
    u32 oamStart;
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler44[0x4C - 0x44];
    u32 unk4C;
    u8 filler50[0x54 - 0x50];
    u32 unk54;
    u8 filler58[0x68 - 0x58];
    u32 link68; /* callback run with the object when it is released (0: none) */
    u32 unk6C;
    u8 filler70[0x76 - 0x70];
    u8 flags76;
    u8 filler77;
    u8 frame78;
    u8 flags79; /* 8: released together with its owner's object */
    u8 filler7A[0x7C - 0x7A];
    u16 unk7C;
    u8 filler7E[0x90 - 0x7E];
    u16 unk90;
    u8 filler92[0x9C - 0x92];
    u32 unk9C;
    u32 unkA0;
    u32 unkA4;
    u32 unkA8;
    u8 fillerAC[0xC5 - 0xAC];
    u8 unkC5; /* height of its top above posZ (s8): number popups and markers are raised by it */
    u8 fillerC6;
    s8 biasX;
    u16 unkC8;   /* unkC8-unkCC: copied from the owner's object by obj_spawn */
    u16 unkCA;
    u8 unkCC : 7;
    u8 bitCC7 : 1;
    u8 fillerCD[0xD0 - 0xCD];
};

extern u8 *gWorkBuf;
extern u8 *gMemRoutines;

/* gWorkBuf + OBJ_POOL_OFFSET: the pool of OBJ_POOL_COUNT struct PoolObj slots obj_spawn takes from */
#define OBJ_POOL_OFFSET 0x1000
#define OBJ_POOL_COUNT 16

/* gWorkBuf + OBJ_FIXED_OFFSET: the 8 struct PoolObj slots scripts take by number (OBJ_FIXED_FIRST to
   OBJ_FIXED_LAST), right before the spawn pool */
#define OBJ_FIXED_OFFSET 0x980
#define OBJ_FIXED_FIRST 8
#define OBJ_FIXED_LAST 15
#define OBJ_MODE_FIXED 3   /* a fixed slot taken by pool_slot_init */

/* pool_slot_init's height that leaves the object's height at 0 */
#define OBJ_HEIGHT_NONE 0xFFFFFF00

struct SpriteEnt
{
    u8 filler0[0x12];
    u8 flags12;
    u8 flags13;
    u16 mask14;
    u16 unk16;
    u8 filler18[0x1C - 0x18];
    u16 half1C;
    u8 byte1E;
    u8 filler1F[0x54 - 0x1F];
    u32 ptr54;
    u8 filler58[0x68 - 0x58];
    struct SpriteEnt *next68;
};

struct ModelCtx
{
    u8 filler0[0xC];
    u16 slotTab[(0x30 - 0xC) / 2];
    struct SpriteEnt *list30;
    u32 unk34;
    u32 unk38;
};

extern struct ModelCtx *gModelCtx;

struct DrawChild
{
    struct DrawChild *next;
    s32 x;
    s32 y;
    s32 z;
    u8 filler10[0x1B - 0x10];
    u8 flags;
};

/* struct DrawNode.bits */
struct DrawNodeBits
{
    u8 layer : 5; /* OAM layer it was drawn on, 0: drawn without one */
    u8 rest : 3;
};

struct SpriteWorld
{
    u8 unk0[4];
    u8 counter4; /* live entries whose state & 6 is 2 (release_object) */
    u8 counter5; /* live entries whose state & 6 is 4 */
    u8 unk6;
    u8 oamRow;
    u8 unk8[0xA - 8];
    u8 unkA;
    u8 unkB[0xD - 0xB];
    u8 unkD;
    u8 unkE[0x12 - 0xE];
    u16 unk12;
          u16 unk14; /* bit i set: sprite slot i is taken (alloc_slot_for_node) */
      u16 scrollX;
    u16 scrollY;
    u8 unk1A[0x1C - 0x1A];
    struct SpriteInfo *info;
    u8 unk20[0x3C - 0x20];
    struct SpriteNode *freeNodes;
    u8 unk40[0x44 - 0x40];
    struct SpriteNode *spriteList;
    u8 unk48[0x4C - 0x48];
    struct SpriteNode *list4C;
    u8 unk50[0x58 - 0x50];
    struct SlotHead *slots[8];
    struct PoolObj *list78;
    u8 unk7C[0x1C0 - 0x7C];
    u32 frames[8];
    u8 unk1E0[0x220 - 0x1E0];
    struct SpriteEnt *slot220;
    struct SpriteEnt *slot224;
    u8 unk228[0x238 - 0x228];
    struct DrawNode *nodeFree;
    struct DrawNode *nodeUsed;
    u8 unk240[0x244 - 0x240];
    void *resource244;
    struct SlotTable *table248;
    s32 *camera;
};

struct SlotMove
{
    u8 filler0[0x24];
    u16 dx;
    u16 dy;
};

struct SlotHead
{
    u8 filler0[0xF0];
    struct SlotMove *move;
};

struct StateBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 kind : 3;
    u8 top : 2;
};

struct SpriteFlags13
{
    u8 lo2 : 2;
    u8 rest : 6;
};

extern const u8 gRomMotionTable[];

u32 sprite_alloc(void *ctx, u32 a, u32 b, u32 c, u32 d, u32 e);
u32 find_entry_code(struct SlotTable *tbl, u32 v);
struct MenuTable;
u32 menu_entry_refresh(struct MenuTable *obj, u8 slotIndex, u8 restorePalette);

/* Walks the world's sprite list. Each node counts its timer down: when it reaches 0 (or goes negative
   with flag 8 set in the entry's link flags), the entry is released, the node's buffer is freed and its
   callback cleared. Otherwise the entry is parked at (0x78, 0x50), and if flag 0x20 is set it is updated
   and the node's callback runs. */
void update_sprite_list(void)
{
    s32 visible;
    struct SpriteNode *node = ((struct SpriteWorld *)gWorld)->spriteList;
    struct SpriteEntry *entry;
    u32 linkFlags;

    if (node != NULL)
    {
        do
        {
            s16 timer;
            entry = (struct SpriteEntry *)node->unk8;
            timer = --node->vx;

            if (timer == 0)
            {
                goto release;
            }
            linkFlags = entry->link8.flags;
            if (timer < 0 && (8 & linkFlags))
            {
                goto release;
            }
            entry->posX = 0x78;
            entry->posY = 0x50;
            visible = 0x20;
            visible &= linkFlags;
            if (visible)
            {
                sprite_entry_update((struct SpriteEnt *)entry);
                node->callback(node);
            }
            goto next;

        release:
            obj_release_node((struct SpriteObj *)entry);
            if ((void *)node->z != NULL)
            {
                heap_free((void *)node->z);
            }
            node->callback = NULL;

        next:
            node = node->next;
        } while (node != NULL);
    }
}

struct Party
{
    struct PartyMember members[2];
};

extern u8 *gParty;
extern u8 gPartTemplates[];
extern u16 gPartSetupA[];
extern u16 gPartSetupB[];
extern u8 gLevelExpTable[];

/* One 12-byte row of gLevelExpTable. */
struct LevelExpRow
{
    u8 unk0[4];
    u8 exp;
    u8 unk5[7];
};

struct PartSlotBits7E
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 rest : 5;
};

struct PartSlotBits80
{
    u8 low : 5;
    u8 top : 3;
} __attribute__((packed));

/* The part object's byte 0x1F: three 2-bit fields. */
struct PartObjBits1F
{
    u8 a : 2;
    u8 b : 2;
    u8 c : 2;
    u8 rest : 2;
} __attribute__((packed));

struct PartFlagBits
{
    u8 low : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
} __attribute__((packed));

struct PartKindBits
{
    u16 low : 7;
    u16 kind : 2;
    u16 rest : 7;
} __attribute__((packed, aligned(2)));

/* The part object (gWorld->obj) halfwords place_part_in_slot resets. */
struct PartObjScale
{
    u8 filler0[4];
    u16 scaleX;
    u16 scaleY;
    u8 filler8[0xE - 0x8];
    u16 unkE;
};

/* The halfword holding PartKindBits, read and written whole. */
struct PartKindWord
{
    u16 value;
} __attribute__((packed, aligned(2)));

/* A party slot's record as place_part_in_slot rebuilds it (gWorld->slots[n]). */
struct PartRec
{
    u8 filler0[0x04];
    void *obj4;
    void *link8; /* listed in gWorld->list78 through this field */
    u8 filler0C[0x10 - 0x0C];
    u8 *obj10;
    u8 filler14[0x18 - 0x14];
    s32 posX;
    s32 posY;
    s32 posZ;
    u8 filler24[0x30 - 0x24];
    struct PartRec *self;
    u8 filler34[0x40 - 0x34];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 filler4C[0x54 - 0x4C];
    void *hook;
    u8 filler58[0x7D - 0x58];
    u8 unk7D;
    u8 state;
    u8 filler7F;
    struct PartSlotBits80 unk80;
    u8 unk81;
    u8 filler82[0x98 - 0x82];
    u16 unk98;
    u8 filler9A[0xCB - 0x9A];
    u8 ofsX;
    u8 ofsY;
    u8 ofsZ;
    u8 fillerCE[0xD8 - 0xCE];
    s32 homeX;
    s32 homeY;
    s32 homeZ;
    u8 *setup;
    u32 unkE8;
    s16 mode;
    u8 fillerEE[0xF0 - 0xEE];
    u8 *copy;
    u8 slot;
    u8 unkF5;
    u16 unkF6;
    u16 unkF8;
    u8 fillerFA[0xFC - 0xFA];
    u16 unkFC;
    u16 unkFE;
    u8 filler100[0x102 - 0x100];
    u16 unk102;
    u16 unk104;
    u16 unk106;
    u16 unk108;
    u16 unk10A;
    u16 unk10C;
    u8 filler10E[0x110 - 0x10E];
    struct PartFlagBits flags110;
    u8 filler111[0x11C - 0x111];
    u16 unk11C;
    u8 filler11E[0x120 - 0x11E];
    union
    {
        u32 word;
        struct
        {
            u16 lo;
            struct PartKindBits hi;
        } half;
    } u120;
    u8 filler124[0x12B - 0x124];
    u8 unk12B;
    u8 kind;
    u8 unk12D;
};

/* gWorld fields place_part_in_slot keeps a slot's object and state in while it rebuilds it. */
struct PartWorldState
{
    u8 filler0[0x88];
    u8 anim[4];
    u8 *obj;
    u8 filler90[0x17E - 0x90];
    u16 unkF6;
    u8 filler180[0x184 - 0x180];
    u16 unkFC;
    u8 filler186[0x198 - 0x186];
    struct PartFlagBits flags110;
    u8 filler199[0x1AA - 0x199];
    struct PartKindBits flags122;
};

/* A slot of kind 0x19 sets unk108 to its party member's base value plus a bonus from the party
 * bytes 0x8A-0x8D (0xFF = none, weights 51, 51, 76 and 102 per 256), capped at 999. */
static inline void part_add_bonus(struct PartRec *h)
{
    if (h != NULL && h->kind == 0x19)
    {
        s32 acc = ((gParty[0x8A] != 0xFF) ? gParty[0x8A] * 51 : 0)
                + ((gParty[0x8B] != 0xFF) ? gParty[0x8B] * 51 : 0)
                + ((gParty[0x8C] != 0xFF) ? gParty[0x8C] * 0x4C : 0);
        s32 val;
        u32 base = ((struct Party *)gParty)->members[~h->mode].stat28;

        if (gParty[0x8D] != 0xFF)
            val = acc + gParty[0x8D] * 0x66;
        else
            val = acc;
        h->unk108 = base + val / 256;
        if ((s16)h->unk108 > 999)
            h->unk108 = 999;
    }
}

u32 mt19937_next(void);
u32 rand_below(u32 n, u32 rnd);

u32 place_part_in_slot(u32 slot, s32 mode, s32 a2, s32 a3, s32 s0, s32 s4, s32 keep)
{
    struct PartRec *h;
    u8 *entry;
    u16 *setup;
    u8 *entrySp;
    s16 sum;
    s32 i;
    u16 setupH;
    struct PartObjBits1F bits;

    h = (struct PartRec *)((struct SlotHead *)gWorld->slots[slot]);
    ((struct PartWorldState *)gWorld)->obj = h->obj4;
    ((struct PartWorldState *)gWorld)->unkF6 = h->unkF6;
    ((struct PartWorldState *)gWorld)->unkFC = h->unkFC;
    {
        struct PartKindWord src = *(struct PartKindWord *)&h->u120.half.hi;
        struct PartKindWord *dst = (struct PartKindWord *)&((struct PartWorldState *)gWorld)->flags122;
        s32 kindBits = src.value & 0x180;

        dst->value = ((s16)dst->value & ~0x180) | kindBits;
    }
    anim_copy_state((struct AnimObj *)h, (struct AnimObj *)((struct PartWorldState *)gWorld)->anim);
    release_object((struct SpriteEntry *)h);
    task_list_remove((struct RingNode *)h);
    ((void (*)(u32, void *, u32))gMemRoutines)(0, h, 0x130);
    h->self = h;
    h->obj4 = ((struct PartWorldState *)gWorld)->obj;
    h->slot = slot;
    h->flags110.bit6 = s4;
    h->mode = mode;
    h->homeX = h->targetX = h->posX = a2 << 8;
    h->homeY = h->targetY = h->posY = a3 << 8;
    h->homeZ = h->targetZ = h->posZ = s0 << 8;
    h->unk98 = 0x100;

    if (mode < 0)
    {
        u8 *obj;

        if (mode == -2)
        {
            entry = gParty + 0x3C;
            setup = gPartSetupA;
        }
        if (mode == -1)
        {
            entry = gParty;
            setup = gPartSetupB;
        }
        obj = ((struct PartWorldState *)gWorld)->obj;
        if (*(u16 *)(entry + 0xE) != 0)
        {
            u32 kind;
            u32 pick;

            h->link8 = (struct PoolObj *)gWorld->layers;
            ((struct SpriteWorld *)gWorld)->list78 = (struct PoolObj *)&h->link8;
            ((struct PartSlotBits7E *)&h->state)->mode = 1;
            obj_setup_load((struct SpriteObj *)obj, *setup);
            obj_load_record((struct RecObj *)obj, 0, -1, (void (*)(void *, s32))0, 0);
            kind = obj[0x25];
            pick = rand_below(kind, mt19937_next());
            obj_load_record((struct RecObj *)obj, 0, pick, (void (*)(void *, s32))0, 0);
            bits = *(struct PartObjBits1F *)&obj[0x1F];
            bits.a = 2;
            bits.b = 2;
            bits.c = 2;
            *(struct PartObjBits1F *)&obj[0x1F] = bits;
        }
        else
        {
            h->state |= 6;
            bits = *(struct PartObjBits1F *)&obj[0x1F];
            bits.a = 0;
            bits.b = 0;
            bits.c = 0;
            *(struct PartObjBits1F *)&obj[0x1F] = bits;
            ((struct PartObjScale *)obj)->unkE = 0;
        }
        ((struct PartFlagBits *)&obj[0x11])->bit6 = h->flags110.bit6;
        ((struct PartObjScale *)obj)->scaleY = 0x100;
        ((struct PartObjScale *)obj)->scaleX = 0x100;
        h->unkF5 = entry[0x30];
        h->unkF6 = *(u16 *)(entry + 0xE);
        h->unkF8 = *(u16 *)(entry + 0x12);
        h->unk106 = *(u16 *)(entry + 0x20);
        h->unk102 = *(u16 *)(entry + 0x1C);
        h->unk104 = *(u16 *)(entry + 0x24);
        h->unk108 = *(u16 *)(entry + 0x28);
        h->unkFC = *(u16 *)(entry + 0x14);
        h->unkFE = *(u16 *)(entry + 0x18);
        *(u8 *)&h->unk80 = (*(u8 *)&h->unk80 & 0x1F) | 0x20;
        h->setup = (u8 *)setup;
        h->unkE8 = 0;
        h->obj10 = obj;
        h->unk12B = entry[0x35] + 1;
        h->kind = entry[0x37] + 1;
        h->unk12D = entry[0x38] + 1;
        part_add_bonus(h);
        if (h->unk12D == 0x1D)
            gWorld->flags.bits.bit0 = 1;
    }
    else
    {
        h->link8 = (struct PoolObj *)gWorld->layers;
        ((struct SpriteWorld *)gWorld)->list78 = (struct PoolObj *)&h->link8;
        entry = gPartTemplates + mode * 0x2C;
        entrySp = *(u8 **)(entry + 8);
        ((struct PartSlotBits7E *)&h->state)->mode = 2;
        h->unk7D = entrySp[0xA];
        h->unkF5 = entry[4];
        h->unkF6 = *(u16 *)(entry + 6);
        h->unkF8 = *(u16 *)(entry + 6);
        h->unk106 = *(u16 *)(entry + 0x1A);
        h->unkF6 = *(u16 *)(entry + 6);
        h->unkF8 = *(u16 *)(entry + 6);
        h->unk106 = *(u16 *)(entry + 0x1A);
        h->unk104 = *(u16 *)(entry + 0x18);

        sum = 0;
        for (i = (s8)h->unkF5 - 1; i >= 0; i--)
            sum += ((struct LevelExpRow *)gLevelExpTable)[i].exp + gLevelExpTable[0x4A8 + 12 * i];
        h->unk108 = sum / 2;
        if (entrySp[7] != 0)
            h->unk80.top = entrySp[7] - 1;
        else
            ((struct Bit0Byte *)&h->unk81)->bit0 = 1;
        h->setup = entrySp;
        h->unkE8 = *(u32 *)(entry + 0x20);
        h->copy = (u8 *)((struct PartTemplate *)(gWorkBuf + 0x33E0) + slot);
        ((struct PartTemplate *)(gWorkBuf + 0x33E0))[slot] = ((struct PartTemplate *)gPartTemplates)[mode];
        setupH = *(u16 *)h->setup;
        if (setupH != 0)
        {
            u8 *obj;
            u32 kind;
            u32 pick;

            obj = ((struct PartWorldState *)gWorld)->obj;
            obj_setup_load((struct SpriteObj *)obj, setupH);
            obj_load_record((struct RecObj *)obj, 0, -1, (void (*)(void *, s32))0, 0);
            kind = obj[0x25];
            pick = rand_below(kind, mt19937_next());
            obj_load_record((struct RecObj *)obj, 0, pick, (void (*)(void *, s32))0, 0);
            bits = *(struct PartObjBits1F *)&obj[0x1F];
            bits.a = 2;
            bits.b = 2;
            bits.c = 2;
            *(struct PartObjBits1F *)&obj[0x1F] = bits;
            ((struct PartFlagBits *)&obj[0x11])->bit6 = h->flags110.bit6;
            ((struct PartObjScale *)obj)->scaleY = 0x100;
            ((struct PartObjScale *)obj)->scaleX = 0x100;
            h->obj10 = obj;
        }
        if ((gWorld->mode.byte & 3) != 0 && *(void **)(entry + 0x10) != NULL)
        {
            ((void (*)(void *))*(void **)(entry + 0x10))(h);
            while (h->hook != NULL)
                ((void (*)(void *))h->hook)(&h->link8);
        }
    }

    h->unk10A = 0x100;
    h->unk10C = 0x100;
    h->unk11C = 0x100;
    h->ofsX = h->setup[4];
    h->ofsY = h->setup[5];
    h->ofsZ = h->setup[6];
    if (keep == 1)
    {
        h->unkF6 = ((struct PartWorldState *)gWorld)->unkF6;
        h->flags110.bit7 = ((struct PartWorldState *)gWorld)->flags110.bit7;
        h->unkFC = ((struct PartWorldState *)gWorld)->unkFC;
        h->u120.half.hi.kind = ((struct PartWorldState *)gWorld)->flags122.kind;
        anim_copy_state((struct AnimObj *)((struct PartWorldState *)gWorld)->anim, (struct AnimObj *)h);
    }
    if ((h->state & 6) == 2)
        gWorld->unk4++;
    else if ((h->state & 6) == 4)
        gWorld->unk5++;
    set_state_word_1780((void *)gWorld->cur, gWorld->unk5);
    if (mode < 0)
    {
        switch (h->kind)
        {
        case 0x13:
            anim_chance_start((struct AnimObj *)h, 0xC8);
            h->u120.word &= 0xFFFC7FFF;
            break;
        case 0x14:
            anim_bit400_step((struct AnimObj *)h, 0xC8);
            h->u120.word &= 0xFFFC7FFF;
            break;
        case 0x15:
            switch (rand_below(3, mt19937_next()))
            {
            case 0:
                anim_chance_start((struct AnimObj *)h, 0xC8);
                h->u120.word &= 0xFFFC7FFF;
                break;
            case 1:
                anim_bit400_step((struct AnimObj *)h, 0xC8);
                h->u120.word &= 0xFFFC7FFF;
                break;
            }
            break;
        }
    }
    return (u32)h;
}

/* Releases a sprite entry: drops its count in gWorld, unlinks the child chain from its
 * link, updates the shared state word and marks the entry released (mode 3, kind 0). */
void release_object(struct SpriteEntry *obj)
{
    if (obj != NULL)
    {
        u32 modeBits = obj->state & 6;
        struct StateBits *bits = (struct StateBits *)&obj->state;
        struct SpriteLink *child;

        if (modeBits == 2)
        {
            gWorld->unk4--;
        }
        else if (modeBits == 4)
        {
            gWorld->unk5--;
        }
        child = &obj->link8;
        if (child != NULL)
        {
            do
            {
                obj_list_remove((struct SpriteObj *)child);
                child = child->next;
            } while (child != NULL);
        }
        set_state_word_1780((void *)gWorld->cur, gWorld->unk5);
        bits->mode = 3;
        bits->kind = 0;
        if (obj->type == 0x1D)
        {
            gWorld->flags.bits.bit0 = 0;
        }
    }
}

/* Places the part in world slot `slot` at the spot its row of gRomMotionTable gives for the current
 * layout: the three 10-bit signed offsets and the flag bit are read straight from the 4-byte entry
 * (see struct MotionEntry in code_080F5884.c). For a slot that moves and a non-negative mode, the
 * world scroll follows the slot's move when `flag` is set. Returns place_part_in_slot's result, or
 * 0 when the slot is empty. */
u32 place_from_table(s32 slot, s32 mode, s32 flag)
{
    struct SpriteWorld *world = (struct SpriteWorld *)gWorld;
    struct SlotHead *head = world->slots[slot];
    u32 result;

    if (head == NULL)
    {
        result = 0;
    }
    else
    {
        if (mode >= 0)
        {
            if (head->move != NULL)
            {
                if (flag != 0)
                {
                    world->scrollX += head->move->dx;
                    world->scrollY += head->move->dy;
                }
            }
        }
        {
            u32 layout = ((struct SpriteInfo *)gWorld->unk1C)->unk1;
            u8 *motion = (u8 *)gRomMotionTable + (((layout << 1) + layout) << 3) + (slot << 2);
            result = place_part_in_slot(slot, mode,
                ((s32)(*(u16 *)motion << 22)) >> 22,
                ((s32)(*(u32 *)motion << 12)) >> 22,
                ((s32)(*(u16 *)(motion + 2) << 18)) >> 22,
                (*(u32 *)motion << 1) >> 31,
                0);
        }
    }
    return result;
}

/* Gives a sprite node's entry a sprite slot: nothing to do if the entry is hidden or has no palette
   bits, and no new slot if a slot already shows the same palette; otherwise it takes the first
   free slot (bit clear in gWorld->unk14) and loads the entry's sprite into it. */
void alloc_slot_for_node(struct SpriteNode *task)
{
    struct SpriteEnt *ent;
    u32 entryKey;
    s32 palIndex;
    s32 i;
    s32 freeSlot;
    u8 *rec;

    ent = (struct SpriteEnt *)task->unk8;
    if (ent->flags12 & 0x20)
    {
        task->callback = NULL;
        return;
    }
    if (ent->flags13 & 3)
        return;
    if ((((u32)gWorld->mode.byte << 30) >> 30) <= 1)
        return;
    if (ent->mask14 == 0)
    {
        task->callback = NULL;
        return;
    }
    entryKey = (u16)find_entry_code((struct SlotTable *)gWorld->menu248, (u16)(((((u32)ent->byte1E << 28) >> 16) + 0x1000) | ent->unk16));
    palIndex = 0;
    while (((((u16)(ent->mask14 >> palIndex)) ^ 1) & 1) != 0)
        palIndex++;
    for (i = 0; i <= 7; i++)
    {
        if (((((u16)(gWorld->recMask >> i)) ^ 1) & 1) == 0)
        {
            rec = (u8 *)(i * 0x1C + (u32)((struct SlotTable *)gWorld->menu248)->records);
            if (((((u32)rec[1]) << 28) >> 28) == palIndex && (rec[0] & 3) != 0)
            {
                task->callback = NULL;
                return;
            }
        }
    }
    freeSlot = 0;
    while ((gWorld->recMask >> freeSlot) & 1)
        freeSlot++;
    gWorld->recMask |= 1 << freeSlot;
    sprite_alloc((struct SlotTable *)gWorld->menu248, (u8)freeSlot, (u16)entryKey, (u8)(palIndex + 0x10), 0xFFFF, 0xFFFF);
    task->callback = NULL;
}

/*
 * Gives a sprite task its sprite slot. A slot already holding the same palette row
 * is refreshed and reused; otherwise the first free slot in gWorld->unk14 is taken.
 * Tasks that are hidden, disabled or have no palette clear their callback and stop.
 */
void alloc_slot_refresh_for_node(struct SpriteNode *task)
{
    struct SpriteEnt *ent;
    u32 key;
    s32 palIndex;
    s32 i;
    s32 freeSlot;
    u8 *rec;

    ent = (struct SpriteEnt *)task->unk8;
    if (ent->flags12 & 0x20)
    {
        task->callback = NULL;
        return;
    }
    if (ent->flags13 & 3)
        return;
    if ((((u32)gWorld->mode.byte << 30) >> 30) <= 1)
        return;
    if (ent->mask14 == 0)
    {
        task->callback = NULL;
        return;
    }
    key = (u32)task->z;
    palIndex = 0;
    while (((((u16)(ent->mask14 >> palIndex)) ^ 1) & 1) != 0)
        palIndex++;
    for (i = 0; i <= 7; i++)
    {
        if (((((u16)(gWorld->recMask >> i)) ^ 1) & 1) == 0)
        {
            rec = (u8 *)(i * 0x1C + (u32)((struct SlotTable *)gWorld->menu248)->records);
            if (((((u32)rec[1]) << 28) >> 28) == palIndex && (rec[0] & 3) != 0)
            {
                menu_entry_refresh((struct MenuTable *)(struct SlotTable *)gWorld->menu248, (u8)i, 0);
                sprite_alloc((struct SlotTable *)gWorld->menu248, (u8)i, (u16)key, (u8)(palIndex + 0x10), 0xFFFF, 0xFFFF);
                task->callback = NULL;
                return;
            }
        }
    }
    freeSlot = 0;
    while ((gWorld->recMask >> freeSlot) & 1)
        freeSlot++;
    gWorld->recMask |= 1 << freeSlot;
    sprite_alloc((struct SlotTable *)gWorld->menu248, (u8)freeSlot, (u16)key, (u8)(palIndex + 0x10), 0xFFFF, 0xFFFF);
    task->callback = NULL;
}

/* For each bit set in ent->mask14, refreshes the first slot of the table248 records (eight records of
   0x1C bytes) that is in use (byte 0, bits 0-1) and whose byte 1 low nibble is that bit number. */
void refresh_slots_for_mask(struct SpriteEnt *ent, s32 mode)
{
    u32 mask = ent->mask14;
    u32 bitIndex = 0;

    while (mask != 0)
    {
        if (mask & 1)
        {
            s32 slot;

            for (slot = 0; slot <= 7; slot++)
            {
                u8 *entry = (u8 *)(slot * 0x1C + (u32)((struct SlotTable *)gWorld->menu248)->records);

                if (((((u32)entry[1]) << 28) >> 28) == bitIndex && (entry[0] & 3) != 0)
                {
                    menu_entry_refresh((struct MenuTable *)(struct SlotTable *)gWorld->menu248, (u8)slot, (u8)mode);
                    break;
                }
            }
        }
        mask >>= 1;
        bitIndex++;
    }
}

/* Refreshes a shown sprite entry (flags12 bit 5) and puts it on the active list. An entry with
   half1C 0 and byte1E high nibble 6 has nothing to draw: when it has ptr54 it is just reset
   (mask14 0x7800). Otherwise a changed mask14 is added to gWorld->unk12, an entry of bank 1 with
   half1C 0 or 1 goes into gWorld->slot220 (or slot224 when that one is taken), and any other
   entry whose graphic (bank = byte1E low nibble, id unk16) find_entry_code knows gets an
   alloc_slot_for_node task on gWorld->list4C, unless another hidden entry with the same mask14
   already holds a slot (flags13 low 2 bits). */
void sprite_entry_update(struct SpriteEnt *ent)
{
    if (ent == NULL)
    {
        return;
    }
    if (!(ent->flags12 & 0x20))
    {
        return;
    }
    list_push_active((struct PartObj *)ent);
    if ((*(u32 *)&ent->half1C & 0x00F0FFFF) != 0x600000)
    {
        u16 oldMask = ent->mask14;
        u32 slotBits = ((u32)ent->flags13 << 30) >> 30;
        u32 bankBits;
        u16 code;
        u32 found;
        u16 newMask;
        u16 dirtyMask;
        struct SpriteEnt *other;
        struct SpriteNode *task;
        struct SpriteWorld *world;
        void (*taskFn)(void *);

        sprite_update_cd0((struct ObjNode *)ent);
        if (slotBits != 0)
        {
            ((struct SpriteFlags13 *)&ent->flags13)->lo2 = slotBits;
        }
        newMask = ent->mask14;
        if (oldMask != newMask)
        {
            dirtyMask = gWorld->flags12;
            gWorld->flags12 = dirtyMask | newMask;
        }
        code = ent->half1C;
        bankBits = (u32)ent->byte1E << 28;
        if (((code | ((bankBits >> 16) + 0x1000)) - 0x2000) <= 1)
        {
            if ((struct SpriteEnt *)gWorld->sprites[8] == NULL)
            {
                ((struct SpriteWorld *)gWorld)->slot220 = ent;
            }
            else if ((struct SpriteEnt *)gWorld->sprites[8] != ent)
            {
                ((struct SpriteWorld *)gWorld)->slot224 = ent;
            }
        }
        else
        {
            found = find_entry_code((struct SlotTable *)gWorld->menu248, (u16)((((bankBits >> 28) + 1) << 12) | ent->unk16));
            if ((found << 16) == 0xFFFF0000)
            {
                return;
            }
            other = gModelCtx->list30;
            if (other != NULL)
            {
                do
                {
                    if (!(other->flags12 & 0x20) && other != ent && other->mask14 == ent->mask14
                        && ((struct SpriteFlags13 *)&other->flags13)->lo2 != 0)
                    {
                        return;
                    }
                    other = other->next68;
                } while (other != NULL);
            }
            taskFn = (void (*)(void *))alloc_slot_for_node;
            world = (struct SpriteWorld *)gWorld;
            task = world->freeNodes;
            world->freeNodes = task->next;
            task->next = world->list4C;
            task->callback = taskFn;
            task->vx = 0;
            world->list4C = task;
            task->unk8 = (struct SpriteNode **)(struct SpriteEntry *)ent;
        }
    }
    else
    {
        if (ent->ptr54 == 0)
        {
            return;
        }
        ((struct SpriteFlags12 *)&ent->flags12)->bit5 = 0;
        ((struct SpriteFlags12 *)&ent->flags12)->mode = 0;
        ent->mask14 = 0x7800;
        ((struct SpriteFlags13 *)&ent->flags13)->lo2 = 0;
    }
}

// Lets go of the slots a sprite record holds (mask14) before it is reloaded; nothing happens
// when it is already free (flags12 bit 5) or holds none. A record with flags29 bit 4 owns its
// slots alone: they are freed in gModelCtx->slotTab and mask14 cleared (it hangs if another
// live record shares the first one). A record of kind 0x600000 (half1C 0, byte1E high nibble 6)
// is only marked free. Otherwise the table248 entry loaded into its first slot is refreshed
// when no other live record uses that slot, and obj_release_slots releases the record.
void obj_bind_slots(struct PoolRecord *rec)
{
    u16 mask;
    s32 firstSlot;
    struct SpriteEnt *other;
    s32 i;

    if (rec == NULL)
    {
        return;
    }
    if (rec->flags12 & 0x20)
    {
        return;
    }
    mask = rec->mask14;
    if (mask == 0)
    {
        return;
    }
    firstSlot = 0;
    while (((mask ^ 1) & 1) != 0)
    {
        mask >>= 1;
        firstSlot++;
    }

    if (rec->flags29 & 0x10)
    {
        for (other = gModelCtx->list30; other != NULL; other = other->next68)
        {
            if (!(other->flags12 & 0x20) && other != (struct SpriteEnt *)rec && ((other->mask14 >> firstSlot) & 1))
            {
                // an exclusive slot is shared: stop here
                for (;;)
                {
                }
            }
        }
        for (i = firstSlot; mask != 0; mask >>= 1, i++)
        {
            if (((mask ^ 1) & 1) == 0)
            {
                gModelCtx->slotTab[i] |= 0xFFFF;
            }
        }
        rec->mask14 = 0;
    }

    if ((*(u32 *)&rec->half1C & 0x00F0FFFF) == 0x600000)
    {
        ((struct SpriteFlags12 *)&rec->flags12)->bit5 = 1;
        return;
    }

    for (i = 0; i <= 7; i++)
    {
        u8 *entry = (u8 *)(i * 0x1C + (u32)((struct SlotTable *)gWorld->menu248)->records);

        // entry: byte 0 bits 0-1 in use, byte 1 bits 0-3 the slot it is loaded into
        if (((((u32)entry[1]) << 28) >> 28) == firstSlot && (entry[0] & 3) != 0)
        {
            for (other = gModelCtx->list30;; other = other->next68)
            {
                if (other == NULL)
                {
                    menu_entry_refresh((struct MenuTable *)(struct SlotTable *)gWorld->menu248, (u8)i, 0);
                    break;
                }
                if (!(other->flags12 & 0x20) && other != (struct SpriteEnt *)rec && ((other->mask14 >> firstSlot) & 1))
                {
                    break;
                }
            }
            break;
        }
    }

    obj_release_slots((struct ObjNode *)rec);
}

/* Takes a free slot from the object pool (0xD0-byte objects after gWorkBuf + 0x1000), clears it, links it
   into the world's list and places it at x, y, z (pixels, stored as 8.8 fixed point). parent is the object
   it is spawned from, or NULL. A nonzero groupFlags also sets up the object's sprite record. */
struct PoolObj *obj_spawn(struct PoolObj *parent, u32 groupFlags, s32 x, s32 y, s32 z, u32 visible, u32 extra)
{
    struct PoolRecord *record;
    struct PoolObj *obj;
    u16 group;

    group = groupFlags;
    obj = (struct PoolObj *)(gWorkBuf + 0x1000);
    if (obj->flags76 & 6)
    {
        do
        {
            obj = (struct PoolObj *)((u8 *)obj + 0xD0);
        } while (obj->flags76 & 6);
    }
    record = obj->record;
    ((void (*)(u32, void *, u32))gMemRoutines)(0, obj, 0xD0);
    obj->record = record;
    obj->ring = parent;
    obj->next = (struct PoolObj *)gWorld->layers;
    ((struct SpriteWorld *)gWorld)->list78 = obj;
    if (group != 0)
    {
        obj_bind_slots(record);
        ((struct RecFlags13 *)&record->flags13)->b2 = 0;
        ((struct RecFlags13 *)&record->flags13)->b3 = 0;
        setup_obj_10bc((struct ObjNode *)record, 0, group, 1, -1, -1, -1, -1);
        ((struct RecFlags13 *)&record->flags13)->b2 = 1;
        ((struct RecFlags13 *)&record->flags13)->b3 = 1;
        obj_load_record((struct RecObj *)record, 0, -1, (void (*)(void *, s32))0, 0);
        list_remove_active((struct PartObj *)record);
        obj_load_record((struct RecObj *)record, 0, -1, (void (*)(void *, s32))0, 0);
        sprite_entry_update((struct SpriteEnt *)record);
        {
            struct ChildBits *bits = (struct ChildBits *)&record->flags1F;

            bits->f0 = 2;
            bits->f2 = 2;
            bits->f4 = 2;
            bits->f6 = 2;
        }
        ((struct RecFlags11 *)&record->flags11)->b6 = visible & 1;
    }
    ((struct PoolFlags *)&obj->flags76)->mode = 2;
    obj->unk10 = x << 8;
    obj->posX = x << 8;
    obj->unk14 = y << 8;
    obj->posY = y << 8;
    obj->unk18 = z << 8;
    obj->posZ = z << 8;
    obj->unk90 = 0x100;
    if (parent != NULL)
    {
        struct PoolObj *ownerObj = (struct PoolObj *)((u8 *)parent + 8);

        obj->unkC8 = ownerObj->unkC8;
        obj->unkCC = ownerObj->unkCC;
        obj->unkCA = ownerObj->unkCA;
    }
    obj->bitCC7 = 0;
    return obj;
}

/*
 * Spawns an object of type `type` for src's owner at `at`'s position (src's own when NULL), facing
 * as src's record does, and chains it into src's sibling list. The child copies src's busy mode
 * and flag bits 5-6, unk6C, unk2C, unk7C and the four state parameters (unk9C-unkA8), and starts
 * with no state (unk4C) and no release callback.
 */
struct PoolObj *obj_spawn_linked(struct PoolObj *src, u32 type, struct PoolObj *at)
{
    struct PoolObj *pos = at;
    struct PoolObj *child;
    u16 kind = type;

    if (pos == NULL)
    {
        pos = src;
    }
    child = obj_spawn(src->ring, kind, pos->posX / 0x100, pos->posY / 0x100, pos->posZ / 0x100,
        ((u32)src->record->flags11 << 25) >> 31, 1);
    child->sibling = src->sibling;
    src->sibling = child;
    ((struct PoolBits76 *)child)->busy = ((struct PoolBits76 *)src)->busy;
    ((struct PoolBits77 *)child)->bit6 = ((struct PoolBits77 *)src)->bit6;
    ((struct PoolBits77 *)child)->bit5 = ((struct PoolBits77 *)src)->bit5;
    child->unk6C = src->unk6C;
    child->unk2C = src->unk2C;
    child->unk4C = 0;
    child->link68 = 0;
    child->unk7C = src->unk7C;
    child->unk9C = src->unk9C;
    child->unkA0 = src->unkA0;
    child->unkA4 = src->unkA4;
    child->unkA8 = src->unkA8;
    return child;
}

/*
 * Takes fixed object slot `slot` (OBJ_FIXED_FIRST..OBJ_FIXED_LAST) for a script: clears the object
 * (keeping its sprite record), puts it on the live list as OBJ_MODE_FIXED and sets its record's
 * four flags1F fields to 2, as obj_spawn does. Sets its height unless it is OBJ_HEIGHT_NONE. NULL for a bad or already taken slot.
 */
struct PoolObj *pool_slot_init(s32 slot, u32 height)
{
    struct PoolObj *obj;
    struct PoolRecord *rec;

    if (slot <= OBJ_FIXED_FIRST - 1)
    {
        goto none;
    }
    if (slot > OBJ_FIXED_LAST)
    {
        goto none;
    }
    {
        u8 *base = gWorkBuf + (slot * 0xD0 + OBJ_FIXED_OFFSET);
        obj = (struct PoolObj *)(base + (s32)-(OBJ_FIXED_FIRST * 0xD0));
    }
    if (((struct PoolFlags *)&obj->flags76)->mode == OBJ_MODE_FIXED)
    {
none:
        return NULL;
    }
    rec = obj->record;
    ((void (*)(u32, void *, u32))gMemRoutines)(0, obj, sizeof(struct PoolObj));
    obj->record = rec;
    obj->next = (struct PoolObj *)gWorld->layers;
    ((struct SpriteWorld *)gWorld)->list78 = obj;
    ((struct PoolFlags *)&obj->flags76)->mode = OBJ_MODE_FIXED;
    obj->unk90 = 0x100;
    rec->unk20 = 0x10;
    {
        struct ChildBits *bits = (struct ChildBits *)&rec->flags1F;
        bits->f0 = 2;
        bits->f2 = 2;
        bits->f4 = 2;
        bits->f6 = 2;
    }
    if (height != OBJ_HEIGHT_NONE)
    {
        obj->unkC5 = height;
    }
    return obj;
}

/* Releases a pooled object: runs its release callback, releases the objects that go with it when it
   is its owner's own object (else unlinks it from the owner's chain), gives back its sprite nodes,
   breaks the partner link, resets its sprite record, takes it off the live list and frees its pool
   slot. */
void obj_release(struct PoolObj *obj)
{
    if (obj != NULL)
    {
        u8 *stateFlags;
        u32 onRelease;

        ((struct StateBits *)&obj->flags76)->kind = 0;
        obj_list_remove((struct SpriteObj *)obj);
        onRelease = obj->link68;
        stateFlags = &obj->flags76;
        if (onRelease != 0 && onRelease != (u32)obj_release)
        {
            ((void (*)(void *))onRelease)(obj);
        }
        if (obj->ring != NULL)
        {
            struct PoolObj *ownerObj = (struct PoolObj *)((u8 *)obj->ring + 8);

            if (obj == ownerObj)
            {
                struct PoolObj *child = obj->sibling;

                if (child != NULL)
                {
                    do
                    {
                        struct PoolObj *next = child->sibling;

                        if (child->flags79 & 8)
                        {
                            obj_release(child);
                        }
                        child = next;
                    } while (child != NULL);
                }
            }
            else
            {
                struct PoolObj *prev = ownerObj;

                while (prev->sibling != NULL)
                {
                    if (obj == prev->sibling)
                    {
                        prev->sibling = obj->sibling;
                        obj->sibling = NULL;
                        break;
                    }
                    prev = prev->sibling;
                }
            }
        }
        {
            u32 node = (u32)obj->buffer;

            if (node != 0)
            {
                do
                {
                    node = sprite_node_release((struct SpriteNode *)node);
                } while (node != 0);
            }
        }
        if (obj->unk4 != NULL)
        {
            ((struct PoolObj *)obj->unk4)->unk4 = NULL;
            obj->unk4 = NULL;
        }
        {
            struct PoolRecord *rec = obj->record;

            rec->unk20 = 0x10;
            rec->unk4 = 0x100;
            rec->unk6 = 0x100;
            rec->unk8 = 0x100;
            rec->unkA = 0x100;
            rec->unkC = 0;
            ((struct RecFlags11 *)&rec->flags11)->mid2 = 0;
            ((struct RecFlags11 *)&rec->flags11)->b4 = 0;
            ((struct RecFlags11 *)&rec->flags11)->b5 = 0;
            ((struct RecFlags11 *)&rec->flags11)->b6 = 0;
            ((struct RecFlags11 *)&rec->flags11)->b7 = 0;
            ((struct RecFlags12 *)&rec->flags12)->b4 = 0;
            ((struct RecFlags29 *)&rec->flags29)->b1 = 0;
            rec->unk5C = 0;
            rec->unk60 = 0;
            obj_bind_slots(rec);
            list_remove_active((struct PartObj *)rec);
        }
        {
            struct PoolObj *prev = NULL;
            struct PoolObj *cur = (struct PoolObj *)gWorld->layers;

            for (;;)
            {
                if (cur == NULL)
                    goto unlinked;
                if (cur != obj)
                {
                    prev = cur;
                    cur = prev->next;
                    continue;
                }
                if (prev != NULL)
                    prev->next = obj->next;
                else
                    ((struct SpriteWorld *)gWorld)->list78 = obj->next;
                goto unlinked;
            }
        unlinked:;
        }
        {
            u32 poolOfs = (u32)obj - OBJ_POOL_OFFSET;

            if (poolOfs - (u32)gWorkBuf <= OBJ_POOL_COUNT * sizeof(struct PoolObj) - 1)
            {
                ((struct PoolFlags *)stateFlags)->mode = 0;
            }
        }
        obj->unk54 = 0;
    }
}

/* Draws every live draw node: each object's OAM rows go on the next free OAM layer (or the shared
   row when its node has no layer) and each visible child is placed at its position. Nodes whose
   object is gone go back on the free list. */
void draw_sprite_nodes(void)
{
    struct DrawNode *prev;
    struct DrawNode *node;
    struct DrawNode *next;
    struct DrawChild *child;
    struct PoolObj *obj;
    u32 oamLayer;
    u32 oamCount;
    u32 anyPlaced;
    u32 oamAttr;
    u32 hidden;
    s32 x;
    s32 y;
    s32 z;
    u32 oamCursor;

    prev = NULL;
    oamLayer = ((u32)gWorld->affine.byte << 27) >> 27;
    for (node = gWorld->nodeUsed; node != NULL; node = next)
    {
        next = node->next;
        obj = node->obj;
        if (obj != NULL)
        {
            prev = node;
            oamCursor = obj->oamStart;
            oamCount = block_flag_byte((struct PartObj *)obj);
            anyPlaced = 0;
        }
        else
        {
            if (prev != NULL)
                prev->next = next;
            else
                gWorld->nodeUsed = next;
            node->next = gWorld->nodeFree;
            gWorld->nodeFree = node;
            continue;
        }
        if (oamCount == 0)
            continue;
        if (((struct DrawNodeBits *)&node->bits)->layer != 0)
        {
            ((struct DrawNodeBits *)&node->bits)->layer = oamLayer;
            oam_list_rows_a((struct OamRow *)oamCursor, oamCount, oamLayer);
            oamLayer--;
        }
        else
        {
            oam_list_rows_b((struct OamRow *)oamCursor, oamCount);
        }
        for (child = node->child; child != NULL; child = child->next)
        {
            hidden = (u8)(child->flags & 0x80);
            if (hidden != 0)
                continue;
            x = child->x / 256;
            y = child->y / 256;
            z = child->z / 256;
            offset_three_words((u8 *)((s32 *)gWorld->focus24C), &x, &y, &z, hidden);
            oamAttr = (((u32)child->flags << 26) >> 30) << 10;
            oam_place_points(&oamCursor, oamCount, x, y, z << 14, oamAttr, ((u32)child->flags << 25) >> 31);
            if (!anyPlaced)
            {
                oamCursor = gModelCtx->unk38;
                anyPlaced = 1;
            }
        }
        if (anyPlaced)
            gModelCtx->unk38 = oamCursor;
    }
    gWorld->affine.bits.affineNext = oamLayer;
}

/* Writes `count` sprite parts into the OAM entry list at *oamList (each entry links to the next at +0x10,
 * *oamList moves along it). The parts come from the 6-halfword point records at gWorkBuf + 0x37E8: y, attr0 bits,
 * x, attr1 bits, tile, attr2 bits. x/y are the sprite's screen position; flipX mirrors the part horizontally
 * (not for affine parts). Off-screen positions write nothing. */
void oam_place_points(u32 *oamList, u32 count, s32 x, s32 y, u32 zBits, u32 attr0Bits, u32 flipX)
{
    u16 attr0 = attr0Bits;
    u16 *pt;
    u16 coord;

    if (x < -0x40 || y < -0x40 || x > 0x130 || y > 0xE0)
        return;
    pt = (u16 *)(gWorkBuf + 0x37E8);
    if (flipX == 0)
    {
        while (count-- != 0)
        {
            u16 *oam = (u16 *)*oamList;

            coord = (*pt++ + y) & 0xFF;
            oam[0] = coord | *pt++ | attr0;
            coord = (*pt++ + x) & 0x1FF;
            oam[1] = coord | *pt++;
            oam[2] = *pt;
            coord = *pt++ & 0xC00;
            *(u32 *)(oam + 4) = (coord << 20) | zBits;
            oam[3] = 0;
            *oamList = *(u32 *)(*oamList + 0x10);
        }
    }
    else
    {
        while (count-- != 0)
        {
            u16 *entry = (u16 *)*oamList;
            u16 *oam;
            u32 affine;

            coord = (*pt++ + y) & 0xFF;
            affine = *pt & 0x100;
            oam = entry;
            if (affine)
            {
                oam[0] = coord | *pt++ | attr0;
                coord = (x - *pt++) & 0x1FF;
                oam[1] = coord | *pt++;
            }
            else
            {
                oam[0] = coord | *pt++ | attr0;
                coord = (x - *pt++) & 0x1FF;
                oam[1] = coord | (*pt++ ^ 0x1000);
            }
            entry[2] = *pt;
            coord = *pt++ & 0xC00;
            *(u32 *)(oam + 4) = (coord << 20) | zBits;
            oam[3] = 0;
            *oamList = *(u32 *)(*oamList + 0x10);
        }
    }
}

/* Four OAM entries whose attr3 words hold one affine matrix */
struct OamAffineQuad
{
    u16 attr0a[3];
    vu16 pa : 16;
    u16 attr0b[3];
    vu16 pb : 16;
    u16 attr0c[3];
    vu16 pc : 16;
    u16 attr0d[3];
    vu16 pd : 16;
};

struct PartChild
{
    struct PartChild *next;
    s32 x;
    s32 y;
    s32 z;
};

struct PartKids
{
    u8 filler0[8];
    struct PartChild *parts;
    u8 flags;
};

extern u8 *gMathRoutines;
extern u8 iwram_div[];
extern u8 iwram_sqrt[];

/* Writes the OAM entries for every visible pool object, from the top layer down: multi-part objects emit each child part, single objects emit their frame, and objects with a height (posZ) above zero are drawn scaled through an affine slot. Returns the OAM position after the last entry. */
u32 emit_active_parts_oam(u32 oam)
{
    u32 out = oam;
    u32 level;
    struct PoolObj *obj;
    struct PartKids *kids;
    struct PartChild *child;
    u16 *frame;
    s32 screenX;
    s32 screenY;
    s32 screenZ;
    s32 entryX;
    s32 entryY;
    s32 entryZ;
    s32 scale;
    s32 quadCount;
    u16 lowBits;
    u8 noScale;
    s32 offX;
    s32 offY;
    struct OamAffineQuad *affine;

    if ((gWorld->mode.byte & 3) == 0)
        return out;
    level = ((u32)gWorld->affine.byte << 27) >> 27;
    for (obj = (struct PoolObj *)gWorld->layers; obj != NULL; obj = obj->next)
    {
        if (obj->record == NULL)
            continue;
        if (obj->record->flags12 & 0x20)
            continue;
        if (obj->flags79 & 1)
            continue;
        kids = (struct PartKids *)obj->unk4;
        if (kids != NULL)
        {
            if (kids->flags & 0x20)
                continue;
            for (child = kids->parts; child != NULL; child = child->next)
            {
                u16 *src;
                s32 left;

                if (child->z < 0)
                    continue;
                screenX = child->x / 256;
                screenY = child->y / 256;
                screenZ = 0;
                offset_three_words((u8 *)((s32 *)gWorld->focus24C), &screenX, &screenY, &screenZ, 0);
                if (screenX < -64 || screenY < -64 || screenX > 304 || screenY > 224)
                    continue;
                src = (u16 *)gWorld->frames[obj->frame78 >> 5];
                left = *src++;
                for (left--; left != -1; left--)
                {
                    lowBits = (src[0] + screenY) & 0xFF;
                    ((u16 *)out)[0] = lowBits | src[1];
                    lowBits = (src[2] + screenX) & 0x1FF;
                    ((u16 *)out)[1] = lowBits | src[3];
                    ((u16 *)out)[2] = src[4];
                    out += 8;
                    src += 5;
                }
            }
            continue;
        }

        if (obj->posZ < 0)
            continue;
        entryX = obj->posX / 256 + obj->biasX;
        entryY = obj->posY / 256;
        entryZ = 0;
        offset_three_words((u8 *)((s32 *)gWorld->focus24C), &entryX, &entryY, &entryZ, 0);
        if (entryX < -64 || entryY < -64 || entryX > 304 || entryY > 224)
            continue;
        frame = (u16 *)gWorld->frames[obj->frame78 >> 5];
        quadCount = *frame++;
        if (obj->posZ == 0 || (noScale = obj->flags79 & 2) != 0)
        {
            for (quadCount--; quadCount != -1; quadCount--)
            {
                lowBits = (frame[0] + entryY) & 0xFF;
                ((u16 *)out)[0] = lowBits | frame[1];
                lowBits = (frame[2] + entryX) & 0x1FF;
                ((u16 *)out)[1] = lowBits | frame[3];
                ((u16 *)out)[2] = frame[4];
                out += 8;
                frame += 5;
            }
            continue;
        }
        scale = obj->posZ / 128 + 0x100;
        if (scale > 0x200)
            scale = 0x200;
        affine = (struct OamAffineQuad *)(((u8 *)&gSys) + 0x80 + (gSys.oamBank << 10) + (level << 5));
        affine->pa = scale;
        affine->pb = noScale;
        affine->pc = noScale;
        affine->pd = scale;
        if (quadCount == 1)
        {
            lowBits = (frame[0] + entryY) & 0xFF;
            ((u16 *)out)[0] = lowBits | frame[1] | 0x100;
            lowBits = (frame[2] + entryX) & 0x1FF;
            ((u16 *)out)[1] = lowBits | frame[3] | (level << 9);
            ((u16 *)out)[2] = frame[4];
            out += 8;
        }
        else
        {
            for (quadCount--; quadCount != -1; quadCount--)
            {
                offX = (s16)frame[0];
                offY = (s16)frame[2];
                if (offX != 0)
                    offX = ((s32 (*)(s32, s32))(gMathRoutines + ((u32)iwram_div - (u32)iwram_sqrt)))(offX << 8, scale);
                if (offY != 0)
                    offY = ((s32 (*)(s32, s32))(gMathRoutines + ((u32)iwram_div - (u32)iwram_sqrt)))(offY << 8, scale);
                ((u16 *)out)[0] = ((entryY + offX) & 0xFF) | frame[1] | 0x100;
                ((u16 *)out)[1] = ((entryX + offY) & 0x1FF) | frame[3] | (level << 9);
                ((u16 *)out)[2] = frame[4];
                out += 8;
                frame += 5;
            }
        }
        level--;
    }
    gWorld->affine.bits.affineNext = level;
    return out;
}
