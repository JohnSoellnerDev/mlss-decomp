/* Status effect rolls, figure jumps, status and slot marker displays, panels and voice messages
 * of battle. */

#include "global.h"
#include "struct/world.h"
#include "struct/anim_task.h"
#include "struct/voice.h"
#include "struct/oam_entry.h"
#include "struct/world_obj.h"
#include "struct/status_obj.h"
#include "struct/sys.h"
#include "struct/battle_obj.h"
#include "struct/bits12.h"
#include "struct/bits1_f.h"
#include "struct/bits11.h"
#include "struct/bits7_e.h"
#include "struct/fig.h"
#include "structs.h"
#include "actor/actor_candidates.h"
#include "battle/battle_display.h"
#include "gfx/sprite_objects.h"
#include "ram_routines.h"
#include "gfx/sprite_list.h"
#include "system/agb_main.h"
#include "actor/actor_motion.h"
#include "gfx/model_parts.h"
#include "gfx/tile_slots.h"
#include "menu/result_screen.h"
#include "gfx/sprite_parts.h"

struct AnimObj
{
    u8 filler0[0x8 - 0x0];
    struct AnimPic pic;
    u8 filler14[0x18 - 0x14];
    s32 unk18;
    u8 filler1C[0x28 - 0x1C];
    u8 *anim;
    u8 filler2C[0x40 - 0x2C];
    s32 unk40;
    u8 filler44[0x4C - 0x44];
    u32 unk4C;
    u8 filler50[0x58 - 0x50];
    u32 unk58;
    u8 filler5C[0x77 - 0x5C];
    u8 flags77;
    u8 filler78[0x7E - 0x78];
    u8 ctrl;
    u8 filler7F[0xB2 - 0x7F];
    u16 stepB2;
    u8 fillerB4[0xEC - 0xB4];
    s16 index;
    u8 fillerEE[0xF0 - 0xEE];
    u8 *part;
    u8 fillerF4[0x108 - 0xF4];
    s16 unk108; /* a party member's stat28 (code_08105A30.c) */
    u16 factor10A;
    u16 factor10C;
    u8 filler10E[0x118 - 0x10E];
    void *lowestPose;
    u16 factor11C;
    u16 bits;
    u8 unk120;
    u8 unk121;
    u8 flags;
    u8 filler123[0x126 - 0x123];
    u16 unk126;
    u8 unk128;
    u8 unk129;
    u8 unk12A;
    u8 filler12B;
    u8 unk12C;
    u8 filler12D[0x130 - 0x12D];
};

/* An AnimObj with its 3-bit fields at 0x120-0x122 spelled out (unk120, unk121, flags) */
struct AnimObjFields
{
    u8 filler0[0x120];
    u32 field0 : 3;
    u32 field1 : 3;
    u32 field2 : 3;
    u32 field3 : 3;
    u32 field4 : 3;
    u32 field5 : 3;
    u32 field6 : 3;
    u32 field7 : 1;
    u32 rest : 10;
};

/* AnimObj.bits: the battle statuses a figure has, set by the anim_* functions anim_dispatch picks. */
enum AnimStatusBits
{
    ANIM_STATUS_BIT1 = 0x0001,     /* bits 0-1: one of two exclusive statuses (anim_bit1_chance) */
    ANIM_STATUS_BIT2 = 0x0002,     /* (anim_bit2_chance) */
    ANIM_STATUS_MOTION_A = 0x000C, /* 4: raised, 8: lowered, by factor10A (anim_set_motion_a) */
    ANIM_STATUS_MOTION_B = 0x0030, /* 0x10: raised, 0x20: lowered, by factor10C (anim_set_motion_b) */
    ANIM_STATUS_MOTION_C = 0x00C0, /* 0x40: raised, 0x80: lowered, by factor11C (anim_set_motion_c) */
    ANIM_STATUS_BIT100 = 0x0100,   /* 0x100 and 0x200 exclude each other */
    ANIM_STATUS_BIT200 = 0x0200,
    ANIM_STATUS_BIT400 = 0x0400,   /* 0x400 and 0x800 exclude each other */
    ANIM_STATUS_BIT800 = 0x0800,   /* (anim_chance_start) */
    ANIM_STATUS_BIT1000 = 0x1000,  /* bits 12-15: rolled by anim_roll_bit* */
    ANIM_STATUS_BIT2000 = 0x2000,
    ANIM_STATUS_BIT4000 = 0x4000,
    ANIM_STATUS_BIT8000 = 0x8000
};

extern struct World *gWorld;
extern u8 *gParty;
extern s8 gPoseChancePct[];
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);

/* Looks up and caches the figure's lowest-order pose once (flags bit 6 marks it cached). */
static inline void anim_cache_lowest_pose(struct AnimObj *obj)
{
    if ((obj->flags & 0x40) == 0)
    {
        obj->lowestPose = find_lowest_order_pose((struct Actor *)((u8 *)obj + 8));
        ((struct AnimFlags *)&obj->flags)->bit6 = 1;
    }
}

/* Inflicts the first status the mask asks for (in this order, C before B) and returns what its
 * anim_* function returns (1: it took hold), or 0 when the mask names none. value is the hit
 * chance in percent, or the factor for the anim_set_motion_* ones, whose chance is extra. */
s32 anim_dispatch(struct AnimObj *obj, u32 mask, s32 value, u32 extra)
{
    if (mask & ANIM_STATUS_BIT1)
    {
        return anim_bit1_chance(obj, value);
    }
    if (mask & ANIM_STATUS_BIT2)
    {
        return anim_bit2_chance(obj, value);
    }
    if (mask & ANIM_STATUS_MOTION_A)
    {
        return anim_set_motion_a(obj, value, extra);
    }
    if (mask & ANIM_STATUS_MOTION_C)
    {
        return anim_set_motion_c(obj, value, extra);
    }
    if (mask & ANIM_STATUS_MOTION_B)
    {
        return anim_set_motion_b(obj, value, extra);
    }
    if (mask & ANIM_STATUS_BIT100)
    {
        return anim_bit100_step(obj, value);
    }
    if (mask & ANIM_STATUS_BIT200)
    {
        return anim_bit200_step(obj, value);
    }
    if (mask & ANIM_STATUS_BIT400)
    {
        return anim_bit400_step(obj, value);
    }
    if (mask & ANIM_STATUS_BIT800)
    {
        return anim_chance_start(obj, value);
    }
    if (mask & ANIM_STATUS_BIT1000)
    {
        return anim_roll_bit1000(obj, value);
    }
    if (mask & ANIM_STATUS_BIT2000)
    {
        return anim_roll_bit2000(obj, value);
    }
    if (mask & ANIM_STATUS_BIT4000)
    {
        return anim_roll_bit4000(obj, value);
    }
    if (mask & ANIM_STATUS_BIT8000)
    {
        return anim_roll_bit8000(obj, value);
    }
    return 0;
}

/* Copies an animation object's state (its two factors, bits, the eight fields and the four bytes
 * at 0x126-0x12A) from src to dst, so dst continues the same animation. */
void anim_copy_state(struct AnimObj *src, struct AnimObj *dst)
{
    dst->factor10A = src->factor10A;
    dst->factor10C = src->factor10C;
    dst->bits = src->bits;
    ((struct AnimObjFields *)dst)->field0 = ((struct AnimObjFields *)src)->field0;
    ((struct AnimObjFields *)dst)->field1 = ((struct AnimObjFields *)src)->field1;
    ((struct AnimObjFields *)dst)->field2 = ((struct AnimObjFields *)src)->field2;
    ((struct AnimObjFields *)dst)->field3 = ((struct AnimObjFields *)src)->field3;
    ((struct AnimObjFields *)dst)->field4 = ((struct AnimObjFields *)src)->field4;
    ((struct AnimObjFields *)dst)->field5 = ((struct AnimObjFields *)src)->field5;
    ((struct AnimObjFields *)dst)->field6 = ((struct AnimObjFields *)src)->field6;
    ((struct AnimObjFields *)dst)->field7 = ((struct AnimObjFields *)src)->field7;
    dst->unk126 = src->unk126;
    dst->unk128 = src->unk128;
    dst->unk129 = src->unk129;
    dst->unk12A = src->unk12A;
}

/* Tries to inflict status bit 1 (it replaces bit 2) with a chance in percent; returns 1 when it
 * takes hold. A hero (index < 0, gParty record ~index) loses 30 points of chance with gear 0xF in
 * record byte 0x37 and 60 with gear 0x11. An enemy is immune when its resistance class
 * (part[0x1C] bits 2-3) has a 0% entry in gPoseChancePct, is always hit at 100%, and otherwise
 * loses a third of the missing percent; without a 0x100/0x200 status it also gets unk128 = 0xFF
 * and unk126 = 1. */
s32 anim_bit1_chance(struct AnimObj *obj, s32 chance)
{
    u8 *party;
    u8 *member;
    s32 hero;
    u8 gear;
    s32 resist;
    s32 roll;
    s32 hit;

    if (obj->bits & ANIM_STATUS_BIT1)
    {
        return 0;
    }
    if (obj->index < 0)
    {
        party = gParty;
        hero = ~obj->index;
        member = party + (((hero << 4) - hero) << 2);
        gear = member[0x37];
        if (gear != 0xF)
        {
            if (gear == 0x11)
            {
                chance -= 60;
            }
        }
        else
        {
            chance -= 30;
        }
        roll = rand_below(100, mt19937_next());
        if (chance < roll)
        {
            return 0;
        }
    }
    else
    {
        resist = 100 - gPoseChancePct[(obj->part[0x1C] >> 2) & 3];
        if (resist == 100)
        {
            return 0;
        }
        if (resist != 0)
        {
            s32 adjusted = chance - resist / 3;

            roll = rand_below(100, mt19937_next());
            hit = 1;
            if (adjusted < roll)
            {
                hit = 0;
            }
            if (hit == 0)
            {
                return 0;
            }
        }
        if ((obj->bits & (ANIM_STATUS_BIT100 | ANIM_STATUS_BIT200)) == 0)
        {
            obj->unk128 = 0xFF;
            obj->unk126 = 1;
        }
    }
    obj->bits = (obj->bits & ~(ANIM_STATUS_BIT1 | ANIM_STATUS_BIT2) & 0xFFFF) | ANIM_STATUS_BIT1;
    ((struct AnimFlags77 *)&obj->unk120)->low3 = 4;
    return 1;
}

/* Tries to inflict status bit 2 (it replaces bit 1) with a chance in percent; returns 1 when it
 * takes hold. Same rules as anim_bit1_chance: a hero (index < 0, gParty record ~index) loses 30
 * points of chance with gear 0xF in record byte 0x37 and 60 with gear 0x11. An enemy is immune
 * when its resistance class (part[0x1C] bits 2-3) has a 0% entry in gPoseChancePct, is always
 * hit at 100%, and otherwise loses a third of the missing percent; without a 0x100/0x200 status
 * it also gets unk128 = 0xFF and unk126 = 1. */
s32 anim_bit2_chance(struct AnimObj *obj, s32 chance)
{
    u8 *party;
    u8 *member;
    s32 hero;
    u8 gear;
    s32 resist;
    s32 roll;
    s32 hit;

    if (obj->bits & ANIM_STATUS_BIT2)
    {
        return 0;
    }
    if (obj->index < 0)
    {
        party = gParty;
        hero = ~obj->index;
        member = party + (((hero << 4) - hero) << 2);
        gear = member[0x37];
        if (gear != 0xF)
        {
            if (gear == 0x11)
            {
                chance -= 60;
            }
        }
        else
        {
            chance -= 30;
        }
        roll = rand_below(100, mt19937_next());
        if (chance < roll)
        {
            return 0;
        }
    }
    else
    {
        resist = 100 - gPoseChancePct[(obj->part[0x1C] >> 2) & 3];
        if (resist == 100)
        {
            return 0;
        }
        if (resist != 0)
        {
            s32 adjusted = chance - resist / 3;

            roll = rand_below(100, mt19937_next());
            hit = 1;
            if (adjusted < roll)
            {
                hit = 0;
            }
            if (hit == 0)
            {
                return 0;
            }
        }
        if ((obj->bits & (ANIM_STATUS_BIT100 | ANIM_STATUS_BIT200)) == 0)
        {
            obj->unk128 = 0xFF;
            obj->unk126 = 1;
        }
    }
    obj->bits = (obj->bits & ~(ANIM_STATUS_BIT1 | ANIM_STATUS_BIT2) & 0xFFFF) | ANIM_STATUS_BIT2;
    ((struct AnimFlags77 *)&obj->unk120)->low3 = 0;
    return 1;
}

extern s8 gAnimPhaseBasePct[];
s32 anim_bit100_step(struct AnimObj *obj, s32 value)
{
    u8 *party;
    u8 *entry;
    s32 actor;
    u8 kind;
    struct World *world;
    s32 penalty;
    s32 divisor;
    s32 rate;
    s32 chance;
    s32 limit;
    u32 result;
    s16 *stat;

    if (obj->bits & ANIM_STATUS_BIT100)
    {
        return 0;
    }
    if (obj->index < 0)
    {
        party = gParty;
        actor = ~obj->index;
        entry = party + (((actor << 4) - actor) << 2);
        kind = entry[0x37];
        world = gWorld;
        if (kind != 0x10)
        {
            penalty = 0;
            if (kind == 0x12)
            {
                penalty = 0x3C;
            }
        }
        else
        {
            penalty = 0x1E;
        }
        stat = &((struct AnimObj *)world->active)->unk108;
        divisor = *stat;
        stat = &obj->unk108;
        rate = (*stat << 8) / divisor;
        chance = 100 - value;
        chance = (rate * chance) / 0x100;
        limit = penalty / 3;
        if (chance > rand_below(100 - limit, mt19937_next()))
        {
            result = 0;
        }
        else
        {
            limit = 100 - penalty;
            if (chance > rand_below(limit, mt19937_next()))
            {
                result = 1;
            }
            else
            {
                result = 2;
            }
        }
        ((struct AnimMode121 *)(&obj->unk121))->mid = result;
        if (((struct AnimMode121 *)(&obj->unk121))->mid == 0)
        {
            return 0;
        }
    }
    else
    {
        limit = 100 - gAnimPhaseBasePct[(obj->part[0x1C] >> 4) & 3];
        if (limit == 100)
        {
            result = 0;
        }
        else if (limit == 0)
        {
            result = 2;
        }
        else
        {
            chance = value - (limit / 3);
            if (chance < rand_below(100, mt19937_next()))
            {
                result = 0;
            }
            else
            {
                chance = value - limit;
                if (chance < rand_below(100, mt19937_next()))
                {
                    result = 1;
                }
                else
                {
                    result = 2;
                }
            }
        }
        ((struct AnimMode121 *)(&obj->unk121))->mid = result;
        if (((struct AnimMode121 *)(&obj->unk121))->mid == 0)
        {
            return 0;
        }
        obj->unk128 = 0xFF;
        obj->unk126 = 1;
        if ((obj->flags & 0x40) == 0)
        {
            anim_cache_lowest_pose(obj);
        }
    }
    obj->bits = (obj->bits & (~(ANIM_STATUS_BIT100 | ANIM_STATUS_BIT200))) | ANIM_STATUS_BIT100;
    return 1;
}
extern s8 gPoseKindPct[];

/* Rolls the ANIM_STATUS_BIT200 status for a figure's party member: it can't be
 * set while bit 0x100 or 0x200 is already on, and the chance is lowered by 30 for
 * kind 0x10 and by 60 for kind 0x12 before the roll against half of it. Returns 1
 * when the status was set. */
s32 anim_bit200_step(struct AnimObj *obj, s32 chance)
{
    u8 *party;
    u8 *entry;
    s32 partyIdx;
    u8 kind;
    s32 half;

    if (obj->bits & (ANIM_STATUS_BIT100 | ANIM_STATUS_BIT200))
    {
        return 0;
    }
    party = gParty;
    partyIdx = ~obj->index;
    entry = party + (((partyIdx << 4) - partyIdx) << 2);
    kind = entry[0x37];
    if (kind != 0x10)
    {
        if (kind == 0x12)
        {
            chance -= 0x3C;
        }
    }
    else
    {
        chance -= 0x1E;
    }
    half = chance / 2;
    if (half < rand_below(100, mt19937_next()))
    {
        return 0;
    }
    obj->bits |= ANIM_STATUS_BIT200;
    ((struct AnimMode121 *)&obj->unk121)->mid = 1;
    return 1;
}

/* Tries to inflict status 0x400 with a chance in percent; returns 1 when the roll succeeds. A
 * figure that already has it is skipped (0). On one with the opposite status 0x800 the two cancel
 * out, unless it is a hero whose unk12C is 0x13 or 0x14 (anim_end_mode gives those their status
 * back); otherwise it gets 0x400. Both of those last cases also set the timed mode (4) in the
 * 3-bit field at bits 15-17 of the word at 0x120, which anim_end_mode ends. */
s32 anim_bit400_step(struct AnimObj *obj, s32 chance)
{
    u16 oldBits;

    if (obj->bits & ANIM_STATUS_BIT400)
    {
        return 0;
    }
    if (chance < rand_below(100, mt19937_next()))
    {
        return 0;
    }
    oldBits = obj->bits;
    obj->bits = oldBits & ~(ANIM_STATUS_BIT400 | ANIM_STATUS_BIT800) & 0xFFFF;
    if ((oldBits & ANIM_STATUS_BIT800) == 0)
    {
        if ((obj->flags & 0x40) == 0)
        {
            obj->lowestPose = find_lowest_order_pose((struct Actor *)((u8 *)obj + 8));
            ((struct AnimFlags *)&obj->flags)->bit6 = 1;
        }
        obj->unk128 = 0xFF;
        obj->unk126 = 1;
        obj->unk12A = 1;
        obj->bits |= ANIM_STATUS_BIT400;
    }
    else if ((u8)(obj->unk12C - 0x13) > 1)
    {
        return 1;
    }
    *(u32 *)((u8 *)obj + 0x120) = (*(u32 *)((u8 *)obj + 0x120) & 0xFFFC7FFF) | 0x20000;
    return 1;
}

/* Tries to inflict status 0x800 with a chance in percent; returns 1 when the roll succeeds. A
 * figure that already has it is skipped (0). On one with the opposite status 0x400 the two cancel
 * out, unless it is a hero whose unk12C is 0x13 or 0x14 (anim_end_mode gives those their status
 * back); otherwise it gets 0x800. Both of those last cases also set the timed mode (4) in the
 * 3-bit field at bits 15-17 of the word at 0x120, which anim_end_mode ends. */
s32 anim_chance_start(struct AnimObj *obj, s32 chance)
{
    u16 oldBits;

    if (obj->bits & ANIM_STATUS_BIT800)
    {
        return 0;
    }
    if (chance < rand_below(100, mt19937_next()))
    {
        return 0;
    }
    oldBits = obj->bits;
    obj->bits = oldBits & ~(ANIM_STATUS_BIT400 | ANIM_STATUS_BIT800) & 0xFFFF;
    if ((oldBits & ANIM_STATUS_BIT400) == 0)
    {
        if ((obj->flags & 0x40) == 0)
        {
            obj->lowestPose = find_lowest_order_pose((struct Actor *)((u8 *)obj + 8));
            ((struct AnimFlags *)&obj->flags)->bit6 = 1;
        }
        obj->unk128 = 0xFF;
        obj->unk126 = 1;
        obj->unk12A = 1;
        obj->bits |= ANIM_STATUS_BIT800;
    }
    else if ((u8)(obj->unk12C - 0x13) > 1)
    {
        return 1;
    }
    *(u32 *)((u8 *)obj + 0x120) = (*(u32 *)((u8 *)obj + 0x120) & 0xFFFC7FFF) | 0x20000;
    return 1;
}

static inline void motion_prepare(struct AnimObj *obj)
{
    if ((obj->flags & 0x40) == 0)
    {
        obj->lowestPose = find_lowest_order_pose((struct Actor *)((u8 *)obj + 8));
        ((struct AnimFlags *)&obj->flags)->bit6 = 1;
    }
    obj->unk129 = 0xFF;
}

/* Applies stat change A (the first of anim_set_motion_a/b/c) to a battler for 5 turns: `factor`
 * becomes factor10A (8.8, 0x100 = unchanged). A factor of 0x100 or more raises the stat (bits bit
 * 2) and always works; a lower one lowers it (bits bit 3) and has to pass a roll: a party member
 * (index < 0) resists unless rand(100) <= chance, an enemy uses its susceptibility from
 * gPoseKindPct (by part[0x1C] bits 0-1): 0% never works, 100% always does, anything else needs
 * rand(100) <= chance - (100 - susceptibility) / 3. Returns 1 if the change was applied. */
s32 anim_set_motion_a(struct AnimObj *obj, u16 factor, s32 chance)
{
    s32 resist;
    s32 roll;

    if (factor <= 0xFF)
    {
        if (obj->index < 0)
        {
            roll = rand_below(100, mt19937_next());
            if (chance < roll)
            {
                return 0;
            }
        }
        else
        {
            resist = 100 - gPoseKindPct[obj->part[0x1C] & 3];
            if (resist == 100)
            {
                return 0;
            }
            if (resist != 0)
            {
                s32 odds = chance - resist / 3;
                s32 hit;

                roll = rand_below(100, mt19937_next());
                hit = 1;
                if (odds < roll)
                {
                    hit = 0;
                }
                if (hit == 0)
                {
                    return 0;
                }
            }
            motion_prepare(obj);
        }
        obj->bits = (obj->bits & 0xFFF3) | 8; /* lowered */
    }
    else
    {
        if (obj->index >= 0)
        {
            motion_prepare(obj);
        }
        obj->bits = (obj->bits & 0xFFF3) | 4; /* raised */
    }
    obj->factor10A = factor;
    ((struct AnimMode120 *)&obj->unk120)->mode = 5; /* turns left */
    return 1;
}

/* Applies stat change B (the second of anim_set_motion_a/b/c) to a battler for 5 turns: `factor`
 * becomes factor10C (8.8, 0x100 = unchanged). A factor of 0x100 or more raises the stat (bits bit
 * 4) and always works; a lower one lowers it (bits bit 5) and has to pass a roll: a party member
 * (index < 0) resists unless rand(100) <= chance, an enemy uses its susceptibility from
 * gPoseKindPct (by part[0x1C] bits 0-1): 0% never works, 100% always does, anything else needs
 * rand(100) <= chance - (100 - susceptibility) / 3. Returns 1 if the change was applied. */
s32 anim_set_motion_b(struct AnimObj *obj, u16 factor, s32 chance)
{
    s32 resist;
    s32 roll;

    if (factor <= 0xFF)
    {
        if (obj->index < 0)
        {
            roll = rand_below(100, mt19937_next());
            if (chance < roll)
            {
                return 0;
            }
        }
        else
        {
            resist = 100 - gPoseKindPct[obj->part[0x1C] & 3];
            if (resist == 100)
            {
                return 0;
            }
            if (resist != 0)
            {
                s32 odds = chance - resist / 3;
                s32 hit;

                roll = rand_below(100, mt19937_next());
                hit = 1;
                if (odds < roll)
                {
                    hit = 0;
                }
                if (hit == 0)
                {
                    return 0;
                }
            }
            motion_prepare(obj);
        }
        obj->bits = (obj->bits & 0xFFCF) | 0x20; /* lowered */
    }
    else
    {
        if (obj->index >= 0)
        {
            motion_prepare(obj);
        }
        obj->bits = (obj->bits & 0xFFCF) | 0x10; /* raised */
    }
    obj->factor10C = factor;
    ((struct AnimMode120Wide *)((u8 *)obj + 0x120))->mode = 5; /* turns left */
    return 1;
}

/* Applies stat change C (the third of anim_set_motion_a/b/c) to a battler for 5 turns: `factor`
 * becomes factor11C (8.8, 0x100 = unchanged). A factor of 0x100 or more raises the stat (bits bit
 * 6) and always works; a lower one lowers it (bits bit 7) and has to pass a roll: a party member
 * (index < 0) resists unless rand(100) <= chance, an enemy uses its susceptibility from
 * gPoseKindPct (by part[0x1C] bits 0-1): 0% never works, 100% always does, anything else needs
 * rand(100) <= chance - (100 - susceptibility) / 3. Returns 1 if the change was applied. */
s32 anim_set_motion_c(struct AnimObj *obj, u16 factor, s32 chance)
{
    s32 resist;
    s32 roll;

    if (factor <= 0xFF)
    {
        if (obj->index < 0)
        {
            roll = rand_below(100, mt19937_next());
            if (chance < roll)
            {
                return 0;
            }
        }
        else
        {
            resist = 100 - gPoseKindPct[obj->part[0x1C] & 3];
            if (resist == 100)
            {
                return 0;
            }
            if (resist != 0)
            {
                s32 odds = chance - resist / 3;
                s32 hit;

                roll = rand_below(100, mt19937_next());
                hit = 1;
                if (odds < roll)
                {
                    hit = 0;
                }
                if (hit == 0)
                {
                    return 0;
                }
            }
            motion_prepare(obj);
        }
        obj->bits = (obj->bits & 0xFF3F) | 0x80; /* lowered */
    }
    else
    {
        if (obj->index >= 0)
        {
            motion_prepare(obj);
        }
        obj->bits = (obj->bits & 0xFF3F) | 0x40; /* raised */
    }
    obj->factor11C = factor;
    ((struct AnimMode121Low *)&obj->unk121)->mode = 5; /* turns left */
    return 1;
}

/* Clears the release bit (0x100) and the mid field. A slot-less object (index < 0) that is not
   flagged 0x20 gets a state_hero_marker_begin task that holds it; a slotted object resets its sprite action. */
void anim_bit100_release(struct AnimObj *obj)
{
    if (obj->bits & 0x100)
    {
        obj->bits &= 0xFEFF;
        ((struct AnimMode121 *)&obj->unk121)->mid = 0;
        if (obj->index < 0)
        {
            if ((obj->flags & 0x20) == 0)
            {
                struct AnimTask *task = (struct AnimTask *)task_create_list_40(state_hero_marker_begin);

                task->obj = obj;
                ((struct AnimFlags *)&obj->flags)->bit5 = 1;
            }
        }
        else
        {
            sprite_set_action((struct SpriteObj *)(&obj->pic), -1, -1, 0);
        }
    }
}

/* the sprite id a pose's animation was loaded from, like the 0x2xxx ids sprite_set_action takes */
#define POSE_ANIM_ID(pose) ((pose)->unk16 | ((((u32)(pose)->unk1E << 28) >> 16) + 0x1000))

/* AnimObj.index of the two heroes: the bitwise NOT of their gParty index */
#define HERO_INDEX_MARIO -1
#define HERO_INDEX_LUIGI -2

/* AnimObj.stepB2 (a figure jump's vertical speed, added to its height unk18) drops by this each frame */
#define FIGURE_JUMP_GRAVITY 0xB3

/* each hero's first animation id; a jump only starts from it */
#define MARIO_ANIM_BASE 0x2000
#define LUIGI_ANIM_BASE 0x204D

/* A battle status slot's object (obj_spawn 0x7001): kind is the status it shows. */
struct StatusSlot
{
    u8 filler0[0x74];
    u8 listSlot;
    u8 filler75[0x78 - 0x75];
    u8 flags78;
    u8 filler79[0x9C - 0x79];
    s32 kind;
    u32 state;
};

struct StatusMarker
{
    u8 filler0[0x10];
    s16 index;
};

/* The task that lays out the status slots: kinds[i] is slot i's kind (0x7F: kind 4, else
   kinds[i] + base); without a table every slot is kind 5. */
struct StatusTask
{
    u8 filler0[4];
    void (*state)(struct StatusTask *);
    u8 filler8[4];
    u8 *kinds;
    u8 filler10[0x12 - 0x10];
    s16 count;
    s16 base;
    s16 shown;
};

struct Flags78Hi3
{
    u8 lo5 : 5;
    u8 hi3 : 3;
};

struct WorldView
{
    u8 filler0[0x7 - 0x0];
    u8 lock; /* bits 5-7: the status slot picked, plus 1 */
    u8 filler8[0xA - 0x8];
    u8 modeByte;
    u8 flags0B;
    u8 fillerC;
    u8 flags0D;
    u8 fillerE[0x1C - 0xE];
    u8 *flagPtr1C;
    u8 filler20[0x74 - 0x20];
    s32 unk74;
    u8 filler78[0x7C - 0x78];
    struct ActiveObj *active;
    struct AnimObj *fig80[2];
    u8 filler88[0x1B8 - 0x88];
    struct Unit24 *units;
    struct Fig *defaultTarget;
    u8 filler1C0[0x1F0 - 0x1C0];
    u8 *tileBank;
    u8 filler1F4[0x24C - 0x1F4];
    void *unk24C;
    void *slot4Tiles;
    u8 filler254[0x278 - 0x254];
    struct Obj *markerObj;
    struct Obj *marks[2];
    struct Obj *slotObjs[2];
    struct WorldEffect *effect;
    struct Obj *timerObj;
    u8 filler294[0x29C - 0x294];
    struct Voice voice29C;
    u32 unk2B0;
    u8 filler2B4[0x2BC - 0x2B4];
    u8 uploadState;
    u8 filler2BD[0x2BF - 0x2BD];
    u8 flags2BF;
    u8 figMode : 2; /* 0: no hero block drawn */
    u8 figLead2 : 1; /* fig2 leads */
    u8 figModeHi : 5;
    u8 flags2C1;
    s8 scroll[3]; /* first list entry shown, per list kind */
    s8 cursorRow[3]; /* row of the cursor in the 5 shown, per list kind */
    u8 filler2C8[0x2F9 - 0x2C8];
    u8 stateByte;
    u8 filler2FA[0x2FC - 0x2FA];
    struct BattleObj *slots[4];
    struct BattleObj *held[1]; /* lock slot 5: the slot taken out of slots[] (status_anim_start) */
    struct Obj *statusObj;
    u16 counter314;
    u16 scroll316;
    u32 tierBits;
    u8 filler31C[0x32C - 0x31C];
    u8 items2[19]; /* entries of list kind 2 */
    u8 count0;
    u8 count1;
    u8 count2;
    u8 filler342;
    u8 sel[3]; /* selected entry (low 7 bits), per list kind */
    u8 filler346[0x348 - 0x346];
};

/* Bits 15-17 of the word at AnimObj+0x120: the turns status 0x400 / 0x800 has left. */
#define ANIM_STATUS_400_800_TURNS 0x38000

/* AnimObj.unk12C of a hero with status 0x800 / 0x400 of its own, which it keeps
   (anim_end_mode gives it back when the timed one ends). */
#define FIGURE_KIND_OWN_BIT800 0x13
#define FIGURE_KIND_OWN_BIT400 0x14

struct SpriteObj;
void sprite_set_action(struct SpriteObj *obj, s32 mode, s32 image, s32 flags);
void ensure_code_entry(u32 key);
u32 is_state_busy(void);
struct TaskNode;
struct TaskNode *task_create_list_40(void *fn);
struct TaskNode *task_create_list_4c(void *fn, void *obj);

/* Called when the turns of status 0x400 / 0x800 run out: clears both statuses, gives a hero whose
   unk12C says it has one of them of its own (0x13: 0x800, 0x14: 0x400) that status back and
   refreshes its pose, then clears the turn counter. */
void anim_end_mode(struct AnimObj *obj)
{
    if (*(u32 *)((u8 *)obj + 0x120) & ANIM_STATUS_400_800_TURNS)
    {
        obj->bits &= ~(ANIM_STATUS_BIT400 | ANIM_STATUS_BIT800) & 0xFFFF;
        if (obj->index < 0)
        {
            u32 kind = obj->unk12C;
            u32 bits = obj->bits;
            u32 next;

            if (kind != FIGURE_KIND_OWN_BIT800)
            {
                next = bits;
                if (kind == FIGURE_KIND_OWN_BIT400)
                {
                    next |= ANIM_STATUS_BIT400;
                }
            }
            else
            {
                next = ANIM_STATUS_BIT800 | bits;
            }
            obj->bits = next;
            obj->unk128 = 0xFF;
            obj->unk126 = 1;
            obj->unk12A = 1;
            ((struct AnimFlags *)&obj->flags)->bit6 = 1;
        }
        *(u32 *)((u8 *)obj + 0x120) &= ~ANIM_STATUS_400_800_TURNS;
    }
}

/* Ends a hero's marker once its pose has finished: stops the marker's action, clears the figure's
   bit 5, returns the task to state 0 and stops the hero's song (0x147 for Mario, 0xF5 for Luigi). */
void state_hero_marker_end(struct AnimTask *owner)
{
    struct AnimObj *obj = owner->obj;
    struct AnimPic *pic = &obj->pic;

    if (pic->pose->flags & 8)
    {
        u32 song;
        s32 index;

        sprite_set_action((struct SpriteObj *)pic, -1, -1, 0);
        ((struct AnimFlags *)&obj->flags)->bit5 = 0;
        owner->state = 0;
        index = obj->index;
        song = 0xF5;
        if (index == HERO_INDEX_MARIO)
        {
            song += 0x52;
        }
        sound_stop_song(song);
    }
}

// Starts the hero marker when its control bits say it is active (bits 1-2 == 2): plays the marker
// action (a lower one when the object has no index), moves the owner to state_hero_marker_end and
// sets the matching slot value. Otherwise it clears the object's bit 5 and resets the owner's state.
void state_hero_marker_begin(struct AnimTask *owner)
{
    struct AnimObj *obj = owner->obj;

    if ((obj->ctrl & 6) == 2)
    {
        struct AnimPic *pic = &obj->pic;
        s32 index;
        s32 noIndex;
        u32 action;
        u32 slot;

        index = obj->index;
        noIndex = -1;
        action = 0x2057;
        if (index == noIndex)
        {
            action -= 0x2F;
        }
        sprite_set_action((struct SpriteObj *)pic, 2, action, 0);
        owner->state = state_hero_marker_end;
        if (obj->index == noIndex)
        {
            slot = 0x147;
        }
        else
        {
            slot = 0xF5;
        }
        set_slot_value(slot, noIndex);
    }
    else
    {
        ((struct AnimFlags *)&obj->flags)->bit5 = 0;
        owner->state = 0;
    }
}

/* Like state_hero_marker_end, but leaves the hero's song playing: once the marker's pose has finished, stops
   the marker's action, clears the figure's bit 5 and returns the task to state 0. */
void state_hero_marker_end_quiet(struct AnimTask *owner)
{
    struct AnimObj *obj = owner->obj;
    struct AnimPic *pic = &obj->pic;

    if (pic->pose->flags & 8)
    {
        sprite_set_action((struct SpriteObj *)pic, -1, -1, 0);
        ((struct AnimFlags *)&obj->flags)->bit5 = 0;
        owner->state = 0;
    }
}

/* Counts owner->timer down one frame at a time. When it runs out, plays sound 0x151
   (set_slot_value with -1) and moves the task on to state_hero_marker_end_quiet. */
void state_countdown_slot(struct AnimTask *owner)
{
    u16 timer = owner->timer;

    if ((s16)owner->timer != 0)
    {
        s32 remaining = timer - 1;

        owner->timer = remaining;
        if ((remaining << 16) != 0)
        {
            return;
        }
    }
    set_slot_value(0x151, -1);
    owner->state = state_hero_marker_end_quiet;
}

/* Waits until the game isn't busy, then starts the hero's ready pose (0x202B for Mario, 0x205A for
 * Luigi), plays the ready sound slot (0xF0 or 0xFE) and counts 16 frames in state_countdown_slot. */
void state_wait_ready(struct AnimTask *owner)
{
    if (!(u8)is_state_busy()) {
        struct AnimObj *obj = owner->obj;
        struct AnimPic *pic = &obj->pic;
        u32 action;
        u32 slot;

        if (obj->index == HERO_INDEX_MARIO)
        {
            action = 0x202B;
        }
        else
        {
            action = 0x205A;
        }
        sprite_set_action((struct SpriteObj *)pic, 0, action, 0);
        if (obj->index == HERO_INDEX_MARIO)
        {
            slot = 0xF0;
        }
        else
        {
            slot = 0xFE;
        }
        set_slot_value(slot, -1);
        owner->timer = 0x10;
        owner->state = state_countdown_slot;
    }
}

/* Figure wait control: while the figure's control bits are 2, it loads its wait animation
   (0x205A, or 0x202B when the figure is Mario, HERO_INDEX_MARIO) and goes to state_wait_ready.
   Otherwise it clears flags bit 5 and ends the state. */
void task_wait_control(struct AnimTask *owner)
{
    struct AnimObj *obj = owner->obj;

    if ((obj->ctrl & 6) == 2)
    {
        s32 index;
        s32 mario;
        u32 action;

        index = obj->index;
        mario = HERO_INDEX_MARIO;
        action = 0x205A;
        if (index == mario)
        {
            action -= 0x2F;
        }
        ensure_code_entry(action);
        owner->state = state_wait_ready;
    }
    else
    {
        ((struct AnimFlags *)&obj->flags)->bit5 = 0;
        owner->state = 0;
    }
}

/* Clears the lowered flag 0x80 of ANIM_STATUS_MOTION_C in obj->bits and resets its factor (factor11C)
 * to 0x100, unchanged, when the status is set. */
void anim_bit80_scale11c(struct AnimObj *obj)
{
    if (obj->bits & 0x80)
    {
        obj->bits &= ~0x80;
        obj->factor11C = 0x100;
    }
}

/* Clears the "lowered" bit 0x20 of the motion B status (ANIM_STATUS_MOTION_B) once it has been
 * applied, and resets the motion factor factor10C to 0x100 (8.8 fixed point: unchanged). */
void anim_bit20_scale10c(struct AnimObj *obj)
{
    if (obj->bits & 0x20)
    {
        obj->bits &= 0xFFDF;
        obj->factor10C = 0x100;
    }
}

/* When the lowered bit (8) of the stat motion is set, clears it and resets the motion factor to
   1.0 (0x100 in 8.8 fixed point, unchanged). */
void anim_bit8_scale10a(struct AnimObj *obj)
{
    if (obj->bits & 8)
    {
        obj->bits &= 0xFFF7;
        obj->factor10A = 0x100;
    }
}

/* Clears the four high status bits (0xF000: the 0x1000 to 0x8000 flags) of obj->bits and keeps the low 12 bits. */
void anim_clear_high_bits(struct AnimObj *obj)
{
    obj->bits &= 0xFFF;
}

/* Stops an animation's mode bits (low two bits of bits). An object with no index (index < 0)
 * that isn't already flagged 0x20 gets a wait task (task_wait_control) that watches it, and
 * the flag is set. */
void anim_stop_mode(struct AnimObj *obj)
{
    if (obj->bits & 3)
    {
        if (obj->index < 0)
        {
            if ((obj->flags & 0x20) == 0)
            {
                struct AnimTask *task = (struct AnimTask *)task_create_list_40(task_wait_control);

                task->obj = obj;
                ((struct AnimFlags *)&obj->flags)->bit5 = 1;
            }
        }
        obj->bits &= 0xFFFC;
    }
}

/* Rolls a percent chance for the animation object: does nothing (returns 0) if its 0x8000 bit is
   already set or the roll misses. On a hit, sets the 0x8000 bit and puts its flags in mode 3, then
   returns 1. */
s32 anim_roll_bit8000(struct AnimObj *obj, s32 chance)
{
    if (obj->bits & 0x8000)
    {
        return 0;
    }
    if (chance < rand_below(100, mt19937_next()))
    {
        return 0;
    }
    obj->bits = (s16)(obj->bits & 0xFFF) | (s16)0x8000;
    ((struct AnimFlags *)&obj->flags)->mode = 3;
    return 1;
}

/* Rolls a percent chance (rand_below(100) must be <= chance to succeed). If the roll succeeds and
 * the object's 0x4000 bit is still clear, sets that bit (keeping the low 12 bits) and switches its
 * mode to 3. Returns 1 when the bit was set, 0 otherwise. Sibling rolls set 0x2000, 0x1000, 0x8000. */
s32 anim_roll_bit4000(struct AnimObj *obj, s32 chance)
{
    if (obj->bits & 0x4000)
    {
        return 0;
    }
    if (chance < rand_below(100, mt19937_next()))
    {
        return 0;
    }
    obj->bits = (obj->bits & 0xFFF) | 0x4000;
    ((struct AnimFlags *)&obj->flags)->mode = 3;
    return 1;
}

/* Rolls the 0x2000 status (bits 12-15 are the rolled statuses, see AnimStatusBits) for obj: fails if
   obj already has it or a d100 roll comes up above chance. On success it replaces the rolled bits
   with 0x2000 and sets the pose's mode to 3. Returns 1 if the status was given. */
s32 anim_roll_bit2000(struct AnimObj *obj, s32 chance)
{
    if (obj->bits & ANIM_STATUS_BIT2000)
    {
        return 0;
    }
    if (chance < rand_below(100, mt19937_next()))
    {
        return 0;
    }
    obj->bits = (obj->bits & 0xFFF) | ANIM_STATUS_BIT2000;
    ((struct AnimFlags *)&obj->flags)->mode = 3;
    return 1;
}

/* Rolls a chance percent (0-99) for an animation object that doesn't yet have bit 0x1000 set.
   On success it sets bit 0x1000, switches the flags' mode to 3 and returns 1; otherwise returns 0. */
s32 anim_roll_bit1000(struct AnimObj *obj, s32 chance)
{
    if (obj->bits & 0x1000)
    {
        return 0;
    }
    if (chance < rand_below(100, mt19937_next()))
    {
        return 0;
    }
    obj->bits = (obj->bits & 0xFFF) | 0x1000;
    ((struct AnimFlags *)&obj->flags)->mode = 3;
    return 1;
}

/* Looks up the figure's lowest-order pose the first time it is needed; flag bit 6 marks it as cached. */
void anim_ensure_pose(struct AnimObj *anim)
{
    if ((anim->flags & 0x40) == 0)
    {
        anim->lowestPose = find_lowest_order_pose((struct Actor *)&anim->pic);
        ((struct AnimFlags *)&anim->flags)->bit6 = 1;
    }
}

/* Clears the motion status bits in clearMask (ANIM_STATUS_MOTION_A/B/C). Each motion whose bits are cleared
 * gets its factor back to 0x100 (8.8, unchanged). */
void anim_clear_flag_bits(struct AnimObj *obj, u32 clearMask)
{
    if (clearMask & ANIM_STATUS_MOTION_A)
    {
        obj->factor10A = 0x100;
    }
    if (clearMask & ANIM_STATUS_MOTION_B)
    {
        obj->factor10C = 0x100;
    }
    if (clearMask & ANIM_STATUS_MOTION_C)
    {
        obj->factor11C = 0x100;
    }
    obj->bits &= ~clearMask;
}

/* A or B pressed: makes hero figure gWorld->fig80[slot] jump. Plays the buzzer (0x15F, unless
 * flags2C1 bit 3 mutes it) when that figure is missing or not under player control. The jump
 * only starts while the hero is in pose kind 0, 1 or 0xE showing his base animation (Mario 0x2000,
 * Luigi 0x204D): it sets flags0B bit 2 and starts the jump task (state_figure_wait) on his body. */
void figure_select_action(s32 slot)
{
    struct AnimObj *hero = (struct AnimObj *)gWorld->fig[slot];
    struct AnimPose *pose;
    u8 kind;
    s16 heroIndex;

    if (hero == NULL)
    {
        if ((gWorld->flags2C1.byte & 8) == 0)
            set_slot_value(0x15F, -1);
        return;
    }
    /* control mode (bits 1-2) must be 1 */
    if ((hero->ctrl & 6) != 2)
    {
        if ((gWorld->flags2C1.byte & 8) == 0)
            set_slot_value(0x15F, -1);
        return;
    }
    pose = hero->pic.pose;
    kind = pose->kind21;
    if ((kind == 0 || kind == 0xE || kind == 1)
        && ((heroIndex = hero->index) != HERO_INDEX_MARIO || POSE_ANIM_ID(pose) == MARIO_ANIM_BASE)
        && (heroIndex != HERO_INDEX_LUIGI || POSE_ANIM_ID(pose) == LUIGI_ANIM_BASE))
    {
        gWorld->flags0B.bits.bit2 = 1;
        task_create_list_4c(state_figure_wait, (u8 *)hero + 8);
    }
}

/* Task state after figure_select_action: sets flags0B bit 2 and checks that the hero is still in his
 * base animation (kind 0, 1 or 0xE, and POSE_ANIM_ID of MARIO_ANIM_BASE or LUIGI_ANIM_BASE). If so, the
 * jump starts (state_figure_begin). Otherwise the task ends and bit 2 is cleared. */
void state_figure_wait(struct AnimTask *owner)
{
    struct AnimObj *obj = owner->obj;
    struct AnimPose *sprite;
    u8 kind;
    s16 heroIndex;

    gWorld->flags0B.bits.bit2 = 1;
    sprite = obj->pic.sprite;
    kind = sprite->kind21;
    if (!((kind == 0 || kind == 0xE || kind == 1)
          && ((heroIndex = *(s16 *)(obj->anim + 0xEC)) != HERO_INDEX_MARIO
              || POSE_ANIM_ID(sprite) == MARIO_ANIM_BASE)
          && (heroIndex != HERO_INDEX_LUIGI || POSE_ANIM_ID(sprite) == LUIGI_ANIM_BASE)))
    {
        owner->state = 0;
        gWorld->flags0B.bits.bit2 = 0;
    }
    else
    {
        owner->state = state_figure_begin;
        owner->state(owner);
    }
}

/* Starts a figure's jump (task state after state_figure_wait): ends the task if the object is
 * busy with a state of its own; otherwise plays sound 0x2B, sets the jump's starting speed and
 * plays the jump action (5; the active hero uses 0xA unless bit 3 of its flags77 is set), then
 * moves on to state_figure_move. World.flags0B bit 2 stays set while the jump runs. */
void state_figure_begin(struct AnimTask *owner)
{
    struct AnimObj *obj = owner->obj;
    u32 (*isqrt)(u32);

    gWorld->flags0B.bits.bit2 = 1;
    if (obj->unk4C != 0)
    {
        gWorld->flags0B.bits.bit2 = 0;
        owner->state = 0;
        return;
    }
    set_slot_value(0x2B, -1);
    isqrt = MATH_ROUTINE(u32 (*)(u32), iwram_sqrt);
    obj->stepB2 = ((s32)isqrt(0xB37D29) - FIGURE_JUMP_GRAVITY) / 2;
    if (obj == (struct AnimObj *)(gWorld->active + 8))
    {
        sprite_set_action((struct SpriteObj *)obj, (*(gWorld->active + 0x7F) & 8) ? 5 : 0xA, 0, 0);
    }
    else
    {
        sprite_set_action((struct SpriteObj *)obj, 5, 0, 0);
    }
    ((struct AnimPoseFlags *)&obj->pic.sprite->flags)->mode = 1;
    owner->state = state_figure_move;
}

/* A figure's jump: each frame gravity lowers stepB2 and the height (unk18) follows it. When it falls
   back to the ground it lands (action 6, except for gWorld->active + 8) and the task moves on to
   state_figure_limit. */
void state_figure_move(struct AnimTask *owner)
{
    struct AnimObj *obj = owner->obj;

    gWorld->flags0B.bits.bit2 = 1;
    if (obj->unk4C != 0)
    {
        gWorld->flags0B.bits.bit2 = 0;
        owner->state = 0;
        return;
    }
    obj->stepB2 -= FIGURE_JUMP_GRAVITY;
    obj->unk18 = obj->unk40 + (s16)obj->stepB2;
    if ((s16)obj->stepB2 > 0)
    {
        return;
    }
    if ((u8 *)obj != gWorld->active + 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 6, 0, 0);
    }
    ((struct AnimPoseFlags *)&obj->pic.sprite->flags)->mode = 1;
    ((struct AnimFlags77 *)&obj->flags77)->low3 = 1;
    owner->state = state_figure_limit;
}

/* Figure jump state, after the rise: the figure keeps falling by FIGURE_JUMP_GRAVITY per frame until it reaches
 * the height of its animation's ground (anim + 0xE0). There it is put back on the ground: the action is reset
 * (unless it's the hero marker), and the state moves on to state_figure_end. A figure whose unk4C is set is
 * released at once. */
void state_figure_limit(struct AnimTask *owner)
{
    struct AnimObj *obj = owner->obj;

    gWorld->flags0B.bits.bit2 = 1;
    if (obj->unk4C != 0)
    {
        gWorld->flags0B.bits.bit2 = 0;
        owner->state = 0;
        return;
    }
    obj->stepB2 -= FIGURE_JUMP_GRAVITY;
    obj->unk18 = obj->unk40 + (s16)obj->stepB2;
    if (obj->unk18 > *(s32 *)(obj->anim + 0xE0))
    {
        return;
    }
    obj->unk58 = 0;
    ((struct AnimFlags77 *)&obj->flags77)->low3 = 0;
    obj->unk18 = *(s32 *)(obj->anim + 0xE0);
    if ((u8 *)obj != gWorld->active + 8)
    {
        sprite_set_action((struct SpriteObj *)obj, 8, 0, 0);
    }
    owner->state = state_figure_end;
}

/* Last state of a figure's action. It sets the world's busy bit (bit2) and ends at once when
   the figure's unk4C is set. The hero marker's action comes from its flag bits; any other figure
   waits until its sprite's flag 8 is set, then gets action 0. Then the busy bit is cleared and the
   task goes back to state 0. */
void state_figure_end(struct AnimTask *owner)
{
    struct AnimObj *obj = owner->obj;

    gWorld->flags0B.bits.bit2 = 1;
    if (obj->unk4C != 0)
    {
        gWorld->flags0B.bits.bit2 = 0;
        owner->state = 0;
        return;
    }
    if (obj == (struct AnimObj *)(gWorld->active + 8))
    {
        u32 flagBits = (u32)*(gWorld->active + 0x7F) >> 3;
        u32 action = 1;

        action &= ~flagBits;
        sprite_set_action((struct SpriteObj *)obj, action, 0, 0);
    }
    else
    {
        if ((obj->pic.sprite->flags & 8) == 0)
        {
            return;
        }
        sprite_set_action((struct SpriteObj *)obj, 0, 0, 0);
    }
    gWorld->flags0B.bits.bit2 = 0;
    owner->state = 0;
}

/* Lays out the battle status slots for the task: slot i gets the kind from task->kinds (0x7F: kind 4,
 * else plus kindBase; without a table every slot is kind 5), creating the slot object where there is
 * none, and releases the slots past task->count. A slot the lock has picked up goes back into its place
 * first. Sets the scroll step for the slots shown. */
void status_slots_setup(struct StatusTask *task)
{
    s32 count;
    s32 kindBase;
    u8 *kinds;
    struct StatusSlot *picked;
    struct StatusSlot *slot;
    s32 kind;
    s32 i;

    count = task->count;
    kindBase = task->base;
    kinds = task->kinds;
    if (gWorld->affine.byte & 0xE0)
    {
        /* lock slots 1-4 are slots[0-3], 5 is held[0] */
        picked = (struct StatusSlot *)((struct WorldView *)gWorld)->held[(gWorld->affine.byte >> 5) - 5];
        for (i = 0;; i++)
        {
            if (kinds != NULL)
                kind = kinds[i];
            else
                kind = 5;
            if (kind == 0x7F)
                kind = 4;
            else if (kinds != NULL)
                kind += kindBase;
            if (kind == picked->kind)
                break;
        }
        if ((struct StatusSlot *)gWorld->table2FC[i] != NULL)
            obj_release((struct PoolObj *)((struct StatusSlot *)gWorld->table2FC[i]));
        ((struct WorldView *)gWorld)->slots[i] = (struct BattleObj *)picked;
        ((struct WorldView *)gWorld)->held[(gWorld->affine.byte >> 5) - 5] = NULL;
        gWorld->affine.bits.hi3 = i + 1;
    }
    for (i = 0; i < count; i++)
    {
        slot = (struct StatusSlot *)gWorld->table2FC[i];
        if (slot == NULL)
        {
            slot = (struct StatusSlot *)obj_spawn(NULL, 0x7001, *(s32 *)(gWorld->active + 0x40) / 0x100, *(s32 *)(gWorld->active + 0x44) / 0x100, 0x30, 0, 1);
            slot->listSlot = 0xFF;
            ((struct Flags78Hi3 *)&slot->flags78)->hi3 = 1;
            ((struct WorldView *)gWorld)->slots[i] = (struct BattleObj *)slot;
        }
        if (kinds != NULL)
            kind = kinds[i];
        else
            kind = 5;
        if (kind == 0x7F)
            kind = 4;
        else if (kinds != NULL)
            kind += kindBase;
        slot->kind = kind;
        slot->state = 0;
    }
    for (i = count; i < 4; i++)
    {
        if ((struct StatusSlot *)gWorld->table2FC[i] != NULL)
            obj_release((struct PoolObj *)((struct StatusSlot *)gWorld->table2FC[i]));
        gWorld->table2FC[i] = NULL;
    }
    task->shown = count;
    gWorld->counter314 = 0;
    gWorld->scroll316 = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(((struct StatusMarker *)gWorld->statusObj)->index << 8, count);
    task->state = (void (*)(struct StatusTask *))state_status_wait_slot;
}

struct Owner
{
    u8 filler0[0x4];
    void (*state)(struct Owner *);
    struct BattleObj *obj;
    u8 filler0C[0x10 - 0x0C];
    u16 progress;
    s16 startY;
    s16 startX;
    u16 timer;
    u16 flag18;
};

struct OamList
{
    u8 filler0[0x2];
    u8 count;
    u8 filler3[0x38 - 0x3];
    struct OamEntry *head;
};

struct Pic
{
    s16 posX;
    s16 posY;
    s16 scaleX; /* 0x100 = 1.0 */
    s16 scaleY;
    u8 filler8[0x11 - 0x8];
    u8 flags11;
    u8 filler12[0x21 - 0x12];
    u8 kind;
    u8 filler22[0x34 - 0x22];
    struct OamEntry *anchor;
};

/* Pic.flags11 as bits */
struct PicFlags11Bits
{
    u8 lo2 : 2;
    u8 b23 : 2;
    u8 rest : 4;
};

struct SpriteBox
{
    u8 filler0[0x18];
    s32 z;      /* height above the ground, 8.8 fixed point */
    u8 filler1C[0x28 - 0x1C];
    void *body; /* the figure: signed_byte_e4 gives its head height in pixels */
};

/* The bro whose turn it is in battle */
struct ActiveObj
{
    u8 filler0[0x8];
    struct SpriteBox sprite;
    u8 filler34[0x48 - 0x34];
    void *action48;
    u8 filler4C[0xBA - 0x4C];
    s16 speed; /* vertical speed, positive going up */
};

/* gWorld->affine.byte bits that freeze the battle's command blocks */
#define WORLD_LOCK_INPUT 0xE0

/* Obj.state of a command block (set by status_slots_update) */
#define CMD_BLOCK_STATE_DISABLED 1     /* greyed out: a jump bounces off it but can't pick it */
#define CMD_BLOCK_STATE_PASS_THROUGH 2 /* a jump goes through it */
#define CMD_BLOCK_TOP_Z 0x3000    /* height (8.8) a bro's head reaches when it hits a command block */

struct WorldEffect
{
    u8 filler0[0x4];
    void (*fn)(void);
    u8 *table;
    s32 kind;
    u16 unk10;
    u8 filler12[0x14 - 0x12];
    s16 unk14;
};

extern u8 *gWorkBuf;
extern struct OamList *gModelCtx;
extern u8 gOamTileTable[];
/* Per list-window kind (WorldEffect.kind & 0xF): the box's tile column, tile row, width and
   height in tiles. */
extern u8 gSlotTableX[];
extern u8 gSlotTableZ[];
extern u8 gGaugeTableC[];
extern u8 gGaugeTableD[];

void text_printer_setup(void *voice, void *block, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g, u32 h);
s32 text_print_char(void *voice);

extern struct Sys gSys;

/* Like oam_write_tiles (code_0807ED70.c), inlined, with OBJ palette 11 built in: writes the BCD
 * digits of `tiles` right to left as 8x8 OBJs (tile 0x49 + 2 * digit) ending at x. The palette is
 * a literal here (its 0xFFFFB000 pool constant), not prio << 12. */
static inline void oam_write_tiles_pal11(u32 tiles, s32 x, s32 y, u32 right)
{
    u16 *oam;

    if (right != 0)
    {
        x = number_right_edge(tiles, x);
    }
    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (tiles & 0xF) * 2 + 0x49;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | 0xB000;
        oam += 4;
        tiles >>= 4;
    } while (tiles != 0);
    gSys.oamCur = oam;
}

/* The same with the big digit tiles (0xC0 + 2 * digit), no right alignment: what
 * draw_number_rotated inlines when it has no angle. */
static inline void oam_write_big_tiles(u32 tiles, s32 x, s32 y)
{
    u16 *oam;

    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (tiles & 0xF) * 2 + 0xC0;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | 0xB000;
        oam += 4;
        tiles >>= 4;
    } while (tiles != 0);
    gSys.oamCur = oam;
}

/* Waits for the status panel to finish sliding in. Each step updates the status slots and advances the
   panel's counter by 0x400. Once the counter is full (0x2000), it waits while the slot under the status
   object is still occupied; when that slot is free, it clears the lock bits and returns to the slot update. */
void state_status_wait_slot(struct Owner *owner)
{
    struct WorldView *world;
    struct BattleObj *statusSlot;
    s32 progress;

    status_slots_update(owner);
    world = (struct WorldView *)gWorld;
    progress = world->counter314 += 0x400;
    if ((s32)(progress << 16) > 0x1FFF0000)
    {
        world->counter314 = 0x2000;
        statusSlot = gWorld->table2FC[((struct StatusObj *)gWorld->statusObj)->index];
        if (statusSlot->owner != 0)
        {
            owner->state = (void (*)(struct Owner *))status_wait_slot;
        }
        else
        {
            world->lock &= 0x1F;
            owner->state = status_slots_update;
        }
    }
}

/* Winds the status panel out. Each step updates the status slots and counts the panel's timer down by
   one step; when it runs out, the five slot objects are released, the status object is cleared, and
   key repeat goes back to its normal rate (4). */
void state_status_release(struct Owner *owner)
{
    struct WorldView *world;
    struct BattleObj *slot;
    s32 counter;
    s32 i;

    while (owner == 0)
        ;
    status_slots_update(owner);
    owner->state = state_status_release;
    world = (struct WorldView *)gWorld;
    counter = world->counter314 -= 0x400;
    if ((s32)(counter << 16) <= 0)
    {
        for (i = 0; i < 5; i++)
        {
            slot = gWorld->table2FC[i];
            if (slot != 0)
            {
                slot->owner->state = 0;
                obj_release((struct PoolObj *)slot);
                gWorld->table2FC[i] = 0;
            }
        }
        if ((struct StatusObj *)gWorld->statusObj != 0)
        {
            owner->state = 0;
            gWorld->statusObj = 0;
        }
        gSys.keys[1].interval = 4;
    }
}

/* Moves the four status slots around the active object's ring: the ring scrolls toward the
   status object's slot, each slot's state and picture follow the game's flags, and the slot at the
   status object's index lifts while it is idle. */
void status_slots_update(struct Owner *owner)
{
    struct WorldView *world;
    struct ActiveObj *active;
    struct BattleObj *slot;
    struct BattleObj *fig;
    s32 activeX;
    s32 activeY;
    s32 timer;
    s32 counter;
    s32 statusSlot;
    s32 scroll;
    s32 scrollTarget;
    s32 delta;
    s32 half;
    s32 i;
    s32 state;
    s32 anim;
    s32 radius;
    s32 sineIdx;
    s32 dx;
    s32 dy;
    s32 limit;

    world = (struct WorldView *)gWorld;
    active = world->active;
    activeX = ((struct BattleObj *)active)->z;
    activeY = *(s32 *)((u8 *)active + 0x1C);
    timer = (s16)owner->timer;
    counter = (s16)world->counter314;
    statusSlot = (s16)((struct StatusObj *)world->statusObj)->index;
    scroll = (s16)world->scroll316;

    scrollTarget = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(statusSlot << 8, timer);
    delta = (scrollTarget - scroll) & 0xFF;
    half = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((timer / 2) + 0x20, timer);
    if (delta <= 0x7F)
    {
        if (delta < half)
        {
            scroll = scrollTarget;
        }
        else
        {
            scroll += half;
        }
    }
    else
    {
        delta -= 0x100;
        if (delta > -half)
        {
            scroll = scrollTarget;
        }
        else
        {
            scroll -= half;
        }
    }
    scroll &= 0xFF;
    gWorld->scroll316 = scroll;
    if (timer > 1)
    {
        gSys.keys[1].interval = 8;
    }
    else
    {
        gSys.keys[1].interval = 4;
    }

    for (i = 0; i < 4; i++)
    {
        slot = gWorld->table2FC[i];
        if (slot == 0)
        {
            continue;
        }
        state = 0;
        switch (slot->kind)
        {
        case 0:
        case 4:
            break;
        case 1:
            fig = (struct BattleObj *)gWorld->fig[0];
            if ((fig->ctrl & 6) != 2 || (((struct BattleObj *)gWorld->fig[1])->ctrl & 6) != 2 || gWorld->hero340 == 0 || (fig->bits & 0x300) != 0 || (((struct BattleObj *)gWorld->fig[1])->bits & 0x300) != 0)
            {
                state = 1;
            }
            break;
        case 2:
            if (gWorld->count2 == 0 || (((struct BattleObj *)active)->bits & 0x8000) != 0)
            {
                state = 1;
            }
            break;
        case 3:
            if ((*gWorld->unk1C & 0x80) != 0
                || ((((struct BattleObj *)gWorld->fig[0])->ctrl & 6) == 2 && (((struct BattleObj *)gWorld->fig[0])->bits & 0x300) != 0)
                || ((((struct BattleObj *)gWorld->fig[1])->ctrl & 6) == 2 && (((struct BattleObj *)gWorld->fig[1])->bits & 0x300) != 0))
            {
                state = 1;
            }
            break;
        case 5:
            ((struct StatusObj *)gWorld->statusObj)->index = 0;
            statusSlot = 0;
            if (*(s32 *)((u8 *)active + 0x34) != 0)
            {
                state = 2;
            }
            break;
        }
        slot->state = state;
        if (i == (gWorld->affine.byte >> 5) - 1)
        {
            continue;
        }
        anim = slot->kind;
        if (anim == 5)
        {
            anim = 4;
        }
        if (state == 1)
        {
            anim += 5;
        }
        if (slot->pic->kind != anim)
        {
            sprite_set_action((struct SpriteObj *)slot, anim, 0, 0);
        }

        if (timer > 1)
        {
            sineIdx = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(i << 8, timer) - scroll;
            dx = (counter * (gSineTable[sineIdx & 0xFF] / 64)) / 256;
            dy = (counter * (gCosineTable[sineIdx & 0xFF] / 64)) / 256 - 0x2000;
            radius = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xC80000, 0xC80 - dy / 16);
            slot->x = activeX + (dx * radius) / 0x1000;
            slot->y = activeY + (radius * 25 * 0x400) / 0x1000 - 0x6400;
            slot->x0 = activeX + dx;
            slot->y0 = activeX + dy;
        }
        else
        {
            radius = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0xC80000, 0xC80 - (counter - 0x2000) / 16);
            slot->x = activeX;
            slot->y = activeY + (radius * 25 * 0x400) / 0x1000 - 0x6400;
        }

        if (i == statusSlot && state == 0)
        {
            if ((s16)owner->flag18 != 0)
            {
                slot->z += (s16)owner->flag18;
                owner->flag18 -= 0x80;
                limit = (gSineTable[1] / 64) * 2 + 0x3000;
                if (limit >= slot->z)
                {
                    slot->phase = state;
                    owner->flag18 = state;
                }
            }
            else
            {
                slot->z = (gSineTable[((s16)slot->phase++ * 4 + 1) & 0xFF] / 64) * 2 + 0x3000;
            }
        }
        else
        {
            slot->z = 0x3000;
        }

        if (state == 2)
        {
            ((struct PicFlags11Bits *)&slot->pic->flags11)->b23 = 1;
            slot->pic->scaleX = 0x80;
            slot->pic->scaleY = 0x80;
        }
        else
        {
            ((struct PicFlags11Bits *)&slot->pic->flags11)->b23 = 0;
            slot->pic->scaleX = radius / 0x10;
            slot->pic->scaleY = radius / 0x10;
        }
        if (i != statusSlot)
        {
            ((struct PicFlags11Bits *)&slot->pic->flags11)->b23 = 1;
        }
    }
}

/* Sprites for the world slots: each slot with a picture takes the next free OAM entry, fills
 * its attributes from the picture's position and kind, and links it into its anchor's ring.
 * The free list's head is left at the first entry not used. */
void oam_link_slot_entries(void)
{
    struct OamEntry *entry;
    struct OamEntry *next;
    struct OamEntry *prev;
    struct OamEntry *anchorNext;
    struct OamEntry *anchor;
    struct BattleObj *slot;
    struct Pic *pic;
    s32 i;
    s32 kind;
    s32 posX;
    s32 posY;
    s32 attrX;
    s32 tile;

    entry = gModelCtx->head;
    for (i = 0; i < 5; i++)
    {
        slot = gWorld->table2FC[i];
        if (slot != 0)
        {
            pic = slot->pic;
            kind = pic->kind;
            if (kind == 5)
            {
                kind = 4;
            }
            if (kind > 4)
            {
                kind -= 5;
            }
            posX = pic->posX;
            posY = pic->posY;
            tile = gOamTileTable[kind] + 0x5D;
            if (kind == 3)
            {
                attrX = (posX - 8) & 0x1FF;
                entry->attr0 = ((posY - 4) & 0xFF) | 0x4000;
                entry->attr1 = attrX;
            }
            else
            {
                attrX = (posX - 0x10) & 0x1FF;
                entry->attr0 = ((posY - 4) & 0xFF) | 0x4000;
                entry->attr1 = attrX | 0x4000;
            }
            entry->attr2 = tile | 0xD800;
            next = entry->unk10;
            prev = entry->unkC;
            anchor = slot->pic->anchor;
            anchorNext = anchor->unkC;
            entry->unk6 = 0;
            entry->unk8 = anchorNext->unk8;
            next->unkC = prev;
            prev->unk10 = next;
            entry->unkC = anchorNext;
            entry->unk10 = anchor;
            anchorNext->unk10 = entry;
            anchor->unkC = entry;
            gModelCtx->count++;
            entry = next;
        }
    }
    gModelCtx->head = entry;
}

/* Starts an object's motion: creates its motion task if it has none, clamps the offsets for this height
   and kind, derives the speed from the clamped X offset, and records the start point, height and kind. */
struct Owner *obj_motion_start(struct BattleObj *obj, s32 x, s32 y, s32 height, s32 kind)
{
    struct Owner *motion;
    s32 offsetX;
    s32 offsetY;
    s32 (*divide)(s32, s32);

    motion = obj->owner;
    if (motion == 0)
    {
        motion = (struct Owner *)task_create_list_4c(state_motion_step, obj);
        obj->owner = motion;
    }
    clamp_reflect_offsets(&offsetX, &offsetY, obj->z, height, kind);
    obj->unkA4 = offsetX;
    obj->unkA8 = offsetY;
    divide = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div);
    obj->speed = divide(0x2CC000, offsetX / 32 * offsetX / 64);
    obj->x0 = x;
    obj->y0 = y;
    obj->h = height;
    obj->unk98 = kind;
    obj->unk94 = obj->pic->scaleX;
    motion->startY = obj->unk38 / 256;
    motion->startX = obj->unk3C / 256;
    motion->progress = 0;
    return motion;
}

/* Task step of an object's jump (started by obj_motion_start): adds the object's speed to the
 * progress (0x4000 = landed). Until then the object moves in a straight line from the task's start
 * spot (in pixels; startY holds the x) to (x0, y0), at the height parabola_height gives, and its
 * sprite scales from the start scale (unk94) to 1.0. At the end it is put on (x0, y0) at height h
 * with scale 1.0, and the task ends. */
void state_motion_step(struct Owner *task)
{
    struct BattleObj *obj;
    struct Pic *pic;
    s32 progress;
    s32 t;
    s32 rounded;
    s32 frac;
    s32 delta;
    s32 fromX;
    s32 fromY;
    s32 toX;
    s32 toY;
    s32 startScale;

    obj = task->obj;
    progress = obj->speed + task->progress;
    task->progress = progress;
    if ((s32)(progress << 16) > 0x40000000)
    {
        obj->x = obj->x0;
        obj->y = obj->y0;
        obj->z = obj->h;
        obj->pic->scaleX = 0x100;
        obj->pic->scaleY = 0x100;
        task->state = 0;
        obj->owner = 0;
    }
    else
    {
        t = (s16)task->progress;
        fromX = task->startY << 8;
        fromY = task->startX << 8;
        toX = obj->x0;
        toY = obj->y0;
        /* the part of the way done, 0x100 = all */
        rounded = t;
        if (rounded < 0)
        {
            rounded += 0x3F;
        }
        frac = rounded >> 6;
        delta = frac * (toX - fromX);
        if (delta < 0)
        {
            delta += 0xFF;
        }
        obj->x = fromX + (delta >> 8);
        delta = frac * (toY - fromY);
        if (delta < 0)
        {
            delta += 0xFF;
        }
        obj->y = fromY + (delta >> 8);
        obj->z = parabola_height(t, obj->unkA4, obj->unkA8, obj->unk98);
        startScale = obj->unk94;
        pic = obj->pic;
        delta = frac * (0x100 - startScale);
        if (delta < 0)
        {
            delta += 0xFF;
        }
        pic->scaleY = pic->scaleX = startScale + (delta >> 8);
    }
}

/* Moves the status screen's cursor (low 7 bits of `cursor`) one place left or right among `count`
   entries, wrapping at both ends, while input isn't locked, the selected slot has no owner and the
   active object isn't busy. Each step scrolls the view by one and plays sound 0x78. The result is
   stored in the status object and returned. */
s32 status_cursor_step(u32 cursor, u32 count)
{
    s32 sel;
    s32 next;

    sel = cursor & 0x7F;
    if ((gWorld->affine.byte & 0xE0) == 0)
    {
        if (gWorld->table2FC[sel] == NULL || gWorld->table2FC[sel]->owner == 0)
        {
            if (((struct ActiveObj *)gWorld->active)->action48 == 0)
            {
                if ((gSys.keys[1].fired & DPAD_LEFT) != 0 && count != 1)
                {
                    next = count - 1;
                    if (sel > 0)
                    {
                        next = sel - 1;
                    }
                    sel = next;
                    gWorld->scroll316 -= 1;
                    set_slot_value(0x78, -1);
                }
                if ((gSys.keys[1].fired & DPAD_RIGHT) != 0 && count != 1)
                {
                    next = count - 1;
                    sel = (sel < next) ? sel + 1 : 0;
                    gWorld->scroll316 += 1;
                    set_slot_value(0x78, -1);
                }
            }
        }
    }
    ((struct StatusObj *)gWorld->statusObj)->index = sel;
    return sel;
}

/*
 * Battle: checks whether the jumping bro's head hits the command block in `slot`. While input isn't
 * locked and the block is solid, a rising bro that reaches the block's height is held there and
 * bounces back down at half speed. Returns 1 when that picks the block (plays sound 0x77), -1 when
 * it is a kind-4 or kind-5 block, and 0 when nothing is picked (no hit, or a disabled block).
 */
s32 slot_marker_step(u32 slot)
{
    struct WorldView *world;
    struct BattleObj *block;
    struct ActiveObj *bro;
    struct SpriteBox *sprite;
    s16 *speedZ;
    u32 *blockState;
    s32 headHeight;
    s32 topZ;
    s32 speed;

    world = (struct WorldView *)gWorld;
    block = world->slots[slot];
    if ((world->lock & WORLD_LOCK_INPUT) != 0)
    {
        return 0;
    }
    if (block == NULL)
    {
        return 0;
    }
    if (block->owner != NULL)
    {
        return 0;
    }
    blockState = &block->state;
    if (*blockState == CMD_BLOCK_STATE_PASS_THROUGH)
    {
        return 0;
    }
    bro = world->active;
    sprite = &bro->sprite;
    speedZ = &bro->speed;
    if (*speedZ < 0)
    {
        return 0;
    }
    headHeight = signed_byte_e4(sprite->body);
    topZ = CMD_BLOCK_TOP_Z - (headHeight << 8);
    if (sprite->z < topZ)
    {
        return 0;
    }
    sprite->z = topZ;
    speed = -*speedZ;
    *speedZ = (s32)(speed + ((u32)speed >> 31)) >> 1;
    if (*blockState == CMD_BLOCK_STATE_DISABLED)
    {
        return 0;
    }
    if (block->kind == 4)
    {
        return -1;
    }
    if (block->kind > 4)
    {
        if (block->kind == 5)
        {
            return -1;
        }
    }
    set_slot_value(0x77, -1);
    return 1;
}

/* Draws the two digit words hiDigits and loDigits as rows of big digit sprites at x, y. A nonzero
   angle (256 steps a turn) rotates each row with its own affine matrix, and the two rows are offset
   across the rotated line. An angle of 0 draws the upright number directly. */
void draw_number_rotated(u32 hiDigits, u32 loDigits, s32 x, s32 y, u32 angle)
{
    if (angle == 0)
    {
        oam_write_big_tiles(hiDigits, x, y);
    }
    else
    {
        u16 *oam;
        s32 startX;
        s32 startY;
        s32 sine;
        s32 cosine;
        s32 affineSlot;
        u32 affine;

        oam = gSys.oamCur;
        startX = x;
        startY = y;
        sine = gSineTable[angle & 0xFF] / 64;
        cosine = gCosineTable[angle & 0xFF] / 64;
        affineSlot = gWorld->affine.bits.affineNext;
        affine = ((struct SysFlags888View *)&gSys)->flags888; /* oamBank is bit 3 */
        affine <<= 28;
        affine >>= 31;
        affine <<= 10;
        {
            u32 off = affineSlot << 5;

            off += (u32)&gSys.oam;
            affine += off;
        }
        ((struct OamAffineParams *)affine)->pa = 0x100;
        ((struct OamAffineParams *)affine)->pb = 0;
        ((struct OamAffineParams *)affine)->pc = 0;
        ((struct OamAffineParams *)affine)->pd = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x10000, sine);
        y = (y - cosine * 5 / 256) & 0xFF;
        do
        {
            s32 tile = (hiDigits & 0xF) * 2 + 0xC0;

            x = (x - 8) & 0x1FF;
            oam[0] = y | 0x8100;
            oam[1] = x | (affineSlot << 9);
            oam[2] = tile | 0xB000;
            oam += 4;
            hiDigits >>= 4;
        } while (hiDigits != 0);
        affineSlot--;
        affine = ((struct SysFlags888View *)&gSys)->flags888; /* oamBank is bit 3 */
        affine <<= 28;
        affine >>= 31;
        affine <<= 10;
        {
            u32 off = affineSlot << 5;

            off += (u32)&gSys.oam;
            affine += off;
        }
        ((struct OamAffineParams *)affine)->pa = 0x100;
        ((struct OamAffineParams *)affine)->pb = 0;
        ((struct OamAffineParams *)affine)->pc = 0;
        ((struct OamAffineParams *)affine)->pd = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x10000, cosine);
        y = (startY + sine * 5 / 256) & 0xFF;
        x = startX;
        do
        {
            s32 tile = (loDigits & 0xF) * 2 + 0xC0;

            x = (x - 8) & 0x1FF;
            oam[0] = y | 0x8100;
            oam[1] = x | (affineSlot << 9);
            oam[2] = tile | 0xB000;
            oam += 4;
            loDigits >>= 4;
        } while (loDigits != 0);
        gWorld->affine.bits.affineNext = affineSlot - 1;
        gSys.oamCur = oam;
    }
}

/* Draws the two digit words hiDigits and loDigits as rows of digit sprites (one row per word,
   one tile per non-zero-padded nibble) at x, y. A nonzero angle (64 steps a turn) rotates each
   row: its own affine slot takes the sine and cosine of the angle, and the rows are stacked
   by the same offset. An angle of 0 draws the upright number directly. */
void battle_display_draw_number(u32 hiDigits, u32 loDigits, s32 x, s32 y, u32 angle)
{
    angle &= 0x3F;
    if (angle == 0)
    {
        oam_write_tiles_pal11(hiDigits, x, y, 0);
    }
    else
    {
        u16 *oam;
        s32 x0;
        s32 y0;
        s32 sine;
        s32 cosine;
        s32 affineSlot;
        u32 affine;
        s32 attr0;
        s32 hiRest;
        s32 loRest;

        oam = gSys.oamCur;
        x0 = x;
        y0 = y;
        sine = gSineTable[angle & 0xFF] / 64;
        cosine = gCosineTable[angle & 0xFF] / 64;
        affineSlot = gWorld->affine.bits.affineNext;
        affine = ((struct SysFlags888View *)&gSys)->flags888; /* oamBank is bit 3 */
        affine <<= 28;
        affine >>= 31;
        affine <<= 10;
        {
            u32 off = affineSlot << 5;

            off += (u32)&gSys.oam;
            affine += off;
        }
        ((struct OamAffineParams *)affine)->pa = 0x100;
        ((struct OamAffineParams *)affine)->pb = 0;
        ((struct OamAffineParams *)affine)->pc = 0;
        ((struct OamAffineParams *)affine)->pd = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x10000, sine);
        attr0 = (y - cosine * 7 / 256) & 0xFF;
        hiRest = hiDigits;
        loRest = loDigits;
        do
        {
            if ((hiRest & 0xF) != (loRest & 0xF))
            {
                s32 tile = (hiRest & 0xF) * 2 + 0x49;

                x = (x - 8) & 0x1FF;
                oam[0] = attr0 | 0x8100;
                oam[1] = x | (affineSlot << 9);
                oam[2] = tile | 0xB000;
                oam += 4;
            }
            hiRest >>= 4;
            loRest >>= 4;
        } while (hiRest != 0);
        affineSlot--;
        affine = ((struct SysFlags888View *)&gSys)->flags888; /* oamBank is bit 3 */
        affine <<= 28;
        affine >>= 31;
        affine <<= 10;
        {
            u32 off = affineSlot << 5;

            off += (u32)&gSys.oam;
            affine += off;
        }
        ((struct OamAffineParams *)affine)->pa = 0x100;
        ((struct OamAffineParams *)affine)->pb = 0;
        ((struct OamAffineParams *)affine)->pc = 0;
        ((struct OamAffineParams *)affine)->pd = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(0x10000, cosine);
        attr0 = (y0 + sine * 7 / 256) & 0xFF;
        x = x0;
        do
        {
            s32 tile = (loDigits & 0xF) * 2 + 0x49;

            x = (x - 8) & 0x1FF;
            if ((hiDigits & 0xF) != (loDigits & 0xF))
            {
                oam[0] = attr0 | 0x8100;
                oam[1] = (affineSlot << 9) | x;
            }
            else
            {
                oam[0] = y0 | 0x8000;
                oam[1] = x;
            }
            oam[2] = tile | 0xB000;
            oam += 4;
            hiDigits >>= 4;
            loDigits >>= 4;
        } while (loDigits != 0);
        gWorld->affine.bits.affineNext = affineSlot - 1;
        gSys.oamCur = oam;
    }
}

/* Draws a number as sprites, one per hex digit (lowest digit first; digit d uses glyph tiles
 * 0x49 + 2 * d). The sprites are shown at (x, y) with an affine matrix in the next free affine slot,
 * so they scale by scale (0x100 is 1:1). alignRight puts the number's right edge at x. Falls back to
 * oam_write_tiles_pal11 for a scale above 0xFF, and draws nothing for a scale of 0 or less. */
void unknown_thumb_0810b238(u32 digits, s32 x, s32 y, s32 scale, s32 alignRight)
{
    u16 *oam;
    s32 slot;
    s32 invScale;
    u32 bank;
    u32 off;
    struct OamAffineParams *affine;

    if (scale <= 0)
        return;
    if (scale > 0xFF)
    {
        oam_write_tiles_pal11(digits, x, y, 0);
        return;
    }
    oam = gSys.oamCur;
    slot = gWorld->affine.bits.affineNext--;
    invScale = ((s32 (*)(s32, s32))(gMathRoutines + ((u32)iwram_div - (u32)iwram_sqrt)))(0x10000, scale);
    bank = gSys.oamBank;
    bank <<= 10;
    off = (slot << 5) + (u32)&gSys.oam;
    affine = (struct OamAffineParams *)(bank + off);
    affine->pa = invScale;
    affine->pb = 0;
    affine->pc = 0;
    affine->pd = scale;
    y = (y - 8) & 0xFF;
    x -= 4;
    if (alignRight != 0)
        x = number_right_edge(digits, x);
    do
    {
        s32 glyphTile = (digits & 0xF) * 2 + 0x49;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8300;
        oam[1] = x | (slot << 9);
        oam[2] = glyphTile | 0xB000;
        oam += 4;
        digits >>= 4;
    } while (digits != 0);
    gSys.oamCur = oam;
}

/* Pic byte 0x1F: four 2-bit fields */
struct PicBits1F
{
    u8 filler0[0x1F];
    u8 lo2 : 2;
    u8 mid2 : 2;
    u8 b4 : 2;
    u8 hi2 : 2;
};


/* Places the world's one object (kept at world + 0x278) at tile position (x, y, z), spawning it on first
   use. Its action is set from mode (+1 while the world is active at its limit); if the position changed,
   its motion restarts and its state-release task is queued. */
void place_world_object(s32 x, s32 y, s32 z, s32 mode, u32 kind)
{
    struct WorldView *world;
    struct BattleObj *obj;
    struct PicBits1F *picBits;
    s32 action;
    s32 handle;
    s32 slotOfs;
    s32 curX;
    s32 *posH;
    s32 *posY;
    s32 *posX;

    action = mode;
    world = (struct WorldView *)gWorld;
    slotOfs = 0x278;
    obj = *(struct BattleObj **)((u8 *)world + slotOfs);
    if ((s32)world->active == world->unk74)
    {
        action += 1;
    }
    if (obj == 0)
    {
        obj = (struct BattleObj *)obj_spawn(0, (u16)kind, x, y, z, 0, 1);
        *((u8 *)obj + 0x79) |= 1;
        sprite_set_action((struct SpriteObj *)obj, action, 0, 0);
        *((u8 *)obj + 0x74) = 0x80;
        *(struct BattleObj **)((u8 *)gWorld + slotOfs) = obj;
    }
    else
    {
        if ((*((u8 *)obj->pic + 0x12) & 0x20) != 0)
        {
            sprite_entry_update((struct SpriteEnt *)obj->pic);
        }
        picBits = (struct PicBits1F *)obj->pic;
        picBits->hi2 = 2;
        picBits->b4 = 2;
        picBits->mid2 = 2;
        picBits->lo2 = 2;
        if (*((u8 *)obj->pic + 0x21) != action)
        {
            sprite_set_action((struct SpriteObj *)obj, action, 0, 0);
        }
    }
    x <<= 8;
    y <<= 8;
    z <<= 8;
    curX = obj->x0;
    posX = &obj->x0;
    posY = &obj->y0;
    posH = &obj->h;
    if (curX != x || *posY != y || *posH != z)
    {
        *posX = x;
        *posY = y;
        *posH = z;
        *((u8 *)obj + 0x79) |= 0x20;
        obj->speed = 0x1000;
        handle = *(s32 *)((u8 *)obj + 0x80);
        start_motion((struct MotionObj *)obj);
        if (handle == 0)
        {
            task_create_list_4c(release_sprite_state, obj);
        }
    }
}

/* Puts the target cursor (sprite 0x7001, see place_world_object) on a figure, playing action
 * `action`. Actions above 16 put it 0x20 px right of the figure at height 4; otherwise it goes to
 * the figure's cursor offset (offsets[4], offsets[5]), at height +0x10 for a side-3 figure (ctrl
 * bits 1-2) and offsets[6] (signed_byte_e4) for the others. Coordinates are in pixels. */
void refresh_world_object(struct WorldObj *fig, s32 action)
{
    s32 x;
    s32 y;
    s32 z;
    s32 v;
    s32 w;
    s32 base;

    if (action > 16)
    {
        v = fig->srcX;
        if (v < 0)
        {
            v += 0xFF;
        }
        x = (v >> 8) + 0x20;
        v = fig->srcY;
        if (v < 0)
        {
            v += 0xFF;
        }
        y = v >> 8;
        z = 4;
    }
    else if ((fig->ctrl7E & 6) == 6)
    {
        v = fig->srcX;
        if (v < 0)
        {
            v += 0xFF;
        }
        x = (v >> 8) + fig->offsets[4];
        w = fig->srcY;
        if (w < 0)
        {
            w += 0xFF;
        }
        y = (w >> 8) + fig->offsets[5];
        v = fig->srcZ;
        if (v < 0)
        {
            v += 0xFF;
        }
        z = (v >> 8) + 0x10;
    }
    else
    {
        v = fig->srcX;
        if (v < 0)
        {
            v += 0xFF;
        }
        x = (v >> 8) + fig->offsets[4];
        w = fig->srcY;
        if (w < 0)
        {
            w += 0xFF;
        }
        y = (w >> 8) + fig->offsets[5];
        w = signed_byte_e4((struct PartObj *)fig);
        v = fig->srcZ;
        if (v < 0)
        {
            v += 0xFF;
        }
        z = (v >> 8) + w;
    }
    place_world_object(x, y, z, action, 0x7001);
}

/* Moves a slot's marker to entry `index` of its list and draws it. The list has `count` entries (at gWorld + 0x33F
 * + slot); the index wraps around when it's below the stored lo, and it's capped to the stored top when it's out
 * of range (lists of 5 or fewer entries are not checked). The marker is drawn at the slot's column and row,
 * stepping 11 px per entry, with mode 9 past mode_base when highlighted and mode 11 otherwise. */
void update_slot_marker(s32 index, s32 slot, s32 highlighted, s32 modeBase)
{
    s32 count;
    s32 top;
    u16 mode;
    s32 x;
    s32 y;
    s32 rowOffset;
    s32 z;

    switch (slot)
    {
    case 0:
        count = gWorld->hero33F;
        break;
    case 1:
        count = gWorld->hero340;
        break;
    case 2:
        count = gWorld->count2;
        break;
    default:
        break;
    }
    count = (s16)count;
    if (count > 5)
    {
        top = (s8)gWorld->cmd2C2[1][slot];
        index = index - (s8)gWorld->cmd2C2[0][slot];
        if (index < 0)
        {
            index += count;
        }
        if (index - 1 > top)
        {
            index = top - 1;
        }
        if ((u32)index > 4)
        {
            index = top;
        }
    }
    gWorld->cmd2C2[1][slot] = index;
    if (highlighted != 0)
    {
        mode = modeBase + 9;
    }
    else
    {
        mode = 0xB;
    }
    x = (gSlotTableX[slot] << 3) + 4 + (s16)obj_last_x(gWorld->focus24C);
    y = obj_last_y(gWorld->focus24C);
    rowOffset = index * 0xB + (gSlotTableZ[slot] << 3);
    z = (s16)y - rowOffset - 0x18;
    place_world_object(x, 0, z, (s16)mode, 0x7001);
}

/* A 2-frame OBJ tile animation: each frame is 8 tiles (0x100 bytes) of a 16-tile block in gWorkBuf,
 * copied to the same OBJ VRAM tiles. gWorld->uploadState counts the frames down. */
#define ANIM_TILES_SRC      0x4E70     /* gWorkBuf offset of the animation's tile blocks */
#define ANIM_TILES_VRAM     0x060113A0 /* OBJ VRAM the current frame is copied to */
#define ANIM_FRAME_BYTES    0x100      /* 8 tiles of 4bpp */
#define ANIM_PERIOD         0x26       /* frames per animation cycle */
#define ANIM_SECOND_HALF    0x13       /* countdown value that shows the second frame */

/* One frame of the 2-frame OBJ tile animation of tile block `block`: when the countdown runs out it
 * copies the block's first 8 tiles to OBJ VRAM and restarts at ANIM_PERIOD; halfway it copies the
 * other 8 tiles. */
void tile_upload_step(u16 block)
{
    struct WorldView *world;
    u8 countdown;

    world = (struct WorldView *)gWorld;
    countdown = world->uploadState;
    if (countdown == 0)
    {
        dma_copy_or_queue(gWorkBuf + ((block << 9) + ANIM_TILES_SRC), (void *)ANIM_TILES_VRAM, ANIM_FRAME_BYTES, 0x20, 0);
        gWorld->uploadState = ANIM_PERIOD;
    }
    else if (countdown == ANIM_SECOND_HALF)
    {
        dma_copy_or_queue(gWorkBuf + ((((block << 4) + 8) << 5) + ANIM_TILES_SRC), (void *)ANIM_TILES_VRAM, ANIM_FRAME_BYTES, 0x20, 0);
    }
    gWorld->uploadState = gWorld->uploadState - 1;
}

/* Opens the voice message window: sets up tile slot 4 as a framed 0x11x0x11 text box, clears its
   tiles, points the world's voice at it with the next text, notes whether that text fits the window
   (narrower than 0x68 px: no scrolling), renders the first line, clears world flag 0x40 and hands
   over to scroll_text_step after a 90 frame wait. */
void start_voice_message(struct Owner *owner)
{
    void *tiles;
    struct Voice *voice;
    u32 text;
    s16 more;

    owner->startY = 0x40;
    owner->timer = 0;
    set_tile_slot(gWorld->slot4, 4, 0, 0xf, 0x11, 0x11, 2);
    draw_slot_frame(gWorld->slot4, 5, 4, 4);
    fill_slot(gWorld->slot4, 4, 0x90);
    tiles = slot_block_ptr(gWorld->slot4, 4);
    voice = &gWorld->voice29C;
    text_printer_setup(voice, tiles, 0x11, 0, 0, 0, 1, 2, 1, 3);
    text = next_text_id();
    owner->flag18 = measure_text(3, (void *)text, 0) < 0x68;
    /* gMemRoutines + 0: the IWRAM fill routine (value, dst, bytes) */
    ((void (*)(u32, void *, u32))gMemRoutines)(0, tiles, 0x440);
    voice->textId = text;
    voice->unkC = 0;
    voice->unkD = 0xd;
    *((u8 *)voice + 0x12) |= 0x20; /* flags12 */
    do
    {
        if (voice->unkC < 0)
            break;
        more = text_print_char(voice);
    } while (more != 0);
    gWorld->flags0B.bits.bit6 = 0;
    owner->state = (void (*)(struct Owner *))scroll_text_step;
    owner->timer = 90;
}

/* Runs the voice message once per 0x800 of the world timer's startY: the timer moves down by 0x800, the
 * 0x420-byte message buffer scrolls by 0x20 and its tail is cleared. While a voice text is playing, the
 * track runs until it ends and the owner's counter resets; otherwise the counter ticks, and after 10 ticks
 * the next text id is taken. */
void update_voice_message(struct Owner *owner)
{
    struct Owner *timerObj;
    struct Voice *voice;
    u8 *buf;
    s32 zero;
    s16 more;
    u16 timerNext;

    timerObj = (struct Owner *)gWorld->timerObj;
    timerNext = timerObj->startY;
    if ((s16)timerObj->startY > 0x7FF)
    {
        timerNext -= 0x800;
        zero = 0;
        timerObj->startY = timerNext;
        buf = slot_block_ptr(gWorld->slot4, 4);
        MEM_ROUTINE(void (*)(void *, void *, u32), iwram_copy)(buf + 0x20, buf, 0x420);
        *(s32 *)(buf + 0x200) = zero;
        *(s32 *)(buf + 0x204) = zero;
        *(s32 *)(buf + 0x208) = zero;
        *(s32 *)(buf + 0x20C) = zero;
        *(s32 *)(buf + 0x210) = zero;
        *(s32 *)(buf + 0x214) = zero;
        *(s32 *)(buf + 0x218) = zero;
        *(s32 *)(buf + 0x21C) = zero;
        *(s32 *)(buf + 0x420) = zero;
        *(s32 *)(buf + 0x424) = zero;
        *(s32 *)(buf + 0x428) = zero;
        *(s32 *)(buf + 0x42C) = zero;
        *(s32 *)(buf + 0x430) = zero;
        *(s32 *)(buf + 0x434) = zero;
        *(s32 *)(buf + 0x438) = zero;
        *(s32 *)(buf + 0x43C) = zero;
        voice = &gWorld->voice29C;
        if (*(u8 *)voice->textId != 0)
        {
            voice->unkC -= 8;
            do
            {
                if (voice->unkC < 0)
                {
                    break;
                }
                more = text_print_char(voice);
            } while (more != 0);
            owner->startY = 0;
        }
        else
        {
            owner->startY++;
            if ((s16)owner->startY > 10)
            {
                voice->textId = next_text_id();
            }
        }
    }
}

/* Turns the world effect (the list-window effect, reused if one exists) on for `kind` (0-2): resets
   its scroll and timer, and when the kind changes points its table at the world block (0x320, 0x323
   or 0x32C) and records the kind with bit 31 set. */
void set_world_effect(s32 kind)
{
    struct WorldView *world;
    struct WorldEffect *effect;

    effect = gWorld->effect;
    if (effect != 0)
    {
        effect->fn = (void (*)(void))draw_world_effect_rows;
    }
    else
    {
        effect = (struct WorldEffect *)task_create_list_48(draw_world_effect_rows, 0);
        effect->kind = -1;
    }
    world = (struct WorldView *)gWorld;
    world->effect = effect;
    effect->unk14 = 0;
    effect->unk10 = 0;
    if ((effect->kind & 0xF) != (kind & 0xF))
    {
        switch (kind)
        {
        case 0:
            effect->table = (u8 *)world + 0x320;
            break;
        case 1:
            effect->table = (u8 *)world + 0x323;
            break;
        case 2:
            effect->table = (u8 *)world + 0x32C;
            break;
        }
        effect->kind = kind | 0x80000000;
    }
}

/* Sets up the display for the world effect's list window: scrolls BG2 vertically by the effect's
   unk14 in pixels (8.8 fixed point; values below 0x40 count as 8), shows every layer inside the
   windows but hides BG2 outside them, and puts window 1 on the inside of the list box of the
   effect's kind (gSlotTableX/Z: the box's tile column and row, gGaugeTableC/D: its width and
   height in tiles, one tile of frame on each side). */
void update_world_effect_windows(void)
{
    struct WorldEffect *effect;
    vu16 *win;
    u32 kind;
    s32 scrollY;
    s32 offset;

    effect = gWorld->effect;
    kind = effect->kind & 0xF;
    if (effect->unk14 <= 0x3F)
    {
        scrollY = 8;
    }
    else
    {
        offset = effect->unk14;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        scrollY = offset >> 8;
    }
    REG_BG2HOFS = 0;
    REG_BG2VOFS = scrollY - 3;
    REG_WININ = 0x3F3F;
    REG_WINOUT = 0x3F3B;
    win = (vu16 *)REG_ADDR_WIN1H;
    *win = ((gSlotTableX[kind] + gGaugeTableC[kind] - 1) << 3) | ((gSlotTableX[kind] + 1) << 11);
    win += 2;
    *win = ((gSlotTableZ[kind] + gGaugeTableD[kind] - 1) << 3) | ((gSlotTableZ[kind] + 1) << 11);
}

struct FigBody
{
    u8 filler0[4];
    s8 ofsX;
    s8 ofsY;
};

struct Unit24
{
    u8 filler0[0x0C];
    u32 *names;
    u8 unk10;
    u8 unk11;
    u8 filler12[0x18 - 0x12];
};

struct Obj
{
    u8 filler0[0x4 - 0x0];
    void *unk4;
    struct Child *unk8;
    struct Obj *unkC;
    u16 unk10;
    u16 unk12;
    u16 unk14;
    u16 unk16;
    u16 unk18;
    u8 filler1A[0x40 - 0x1A];
    s32 unk40;
    s32 unk44;
    u8 filler48[0x4C - 0x48];
    void *unk4C;
    u8 filler50[0x79 - 0x50];
    u8 unk79;
    u8 filler7A[0x80 - 0x7A];
    void *unk80;
    u8 filler84[0xE0 - 0x84];
    s32 unkE0;
    u8 fillerE4[0xEC - 0xE4];
    s16 unkEC;
    u8 fillerEE[0xF0 - 0xEE];
};

struct Child
{
    u8 filler0[4];
    u16 unk4;
    u16 unk6;
    u8 filler8[8];
    u16 *unk10;
    u8 filler14[0x7E - 0x14];
    u8 unk7E;
};

struct PanelInfo
{
    u8 filler0[0x16];
    s16 unk16;
};

struct SlotChild
{
    u16 unk0;
    u16 unk2;
    u16 unk4;
    u16 unk6;
    u8 filler8[0x11 - 0x08];
    u8 unk11;
    u8 unk12;
    u8 filler13[0x1F - 0x13];
    u8 unk1F;
};


/* A figure's handle: the target pointer stored for it is its Fig record at +8. */
static inline struct Fig *fig_handle(struct Fig *f)
{
    return (struct Fig *)((u8 *)f + 8);
}

u32 vcount_store(u32 *p);

extern const struct ItemRow gItemTable[];
extern u32 *gTextLangTable[];

struct EffRow
{
    u8 filler0[4];
    void (*unk4)(void *);
    u8 *items;
    u32 flags;
    s16 row;
    u8 filler12[4];
    u16 count;
};
extern vu16 gUnk_0200001A;
extern u16 gUnk_0200001E;
void obj_release_node(struct SpriteObj *obj);
struct TaskNode *list_add_task(struct TaskNode **list, void *fn);
extern u16 gUnk_02000048;

static inline void *world_slot4(void)
{
    return gWorld->slot4;
}

/* Pixel height of `rows` list rows (11 pixels each), stored in `dst`. */
#define LIST_PIXELS(dst, rows) \
    do                         \
    {                          \
        (dst) = (rows);        \
        (dst) *= 11;           \
    } while (0)

void draw_world_effect_rows(struct EffRow *obj)
{
    void *bank;
    s32 count;
    u8 *items;
    u16 scroll;
    s32 kind;
    s32 row;
    s32 idx;
    s32 item;
    u32 vslot;

    kind = obj->flags & 0xF;
    bank = (void *)gWorld->tileBank;
    row = obj->row;
    items = obj->items;
    switch (kind)
    {
    case 0:
        count = gWorld->hero33F;
        obj->count = count;
        break;
    case 1:
        count = gWorld->hero340;
        obj->count = count;
        break;
    case 2:
        count = gWorld->count2;
        obj->count = count;
        break;
    }
    if (row == 0)
    {
        MEM_ROUTINE(void (*)(u32, void *, u32), iwram_fill)(0, bank, 0x10E0);
    }
    scroll = ((struct WorldView *)gWorld)->scroll[kind];

    do
    {
        idx = (s16)scroll + row;
        if (idx >= count)
        {
            idx -= count;
        }
        item = items[idx];

        switch (kind)
        {
        case 0:
        {
            struct Fig *active = (struct Fig *)gWorld->active;
            u32 pal;

            if ((row == 0 && (active->h11E & 0x1000)) || (row == 1 && (active->h11E & 0x2000))
                || (row == 2 && (active->h11E & 0x4000)))
            {
                pal = 3;
            }
            else
            {
                pal = 1;
            }
            draw_text(bank, 9, 0, (u16)(row * 0xB + 1), (u8 *)gTextLangTable[gSys.lang][item], pal);
            break;
        }
        case 1:
        {
            struct Fig *active = (struct Fig *)gWorld->active;
            struct Unit24 *rec = &((struct WorldView *)gWorld)->units[item];
            u32 pal;
            u32 y;
            u32 frame;

            if ((gWorld->levels318 >> (item << 1)) & 2)
            {
                frame = rec->unk11;
            }
            else
            {
                frame = rec->unk10;
            }
            if ((s32)frame > active->unkFC
                || (((active->h11E & 0xF000) >> 12) & (item > 2 ? (item <= 5 ? 2 : 4) : 1)))
            {
                pal = 3;
            }
            else
            {
                pal = 1;
            }
            y = (u16)(row * 0xB + 1);
            draw_text(bank, 0xC, 0, y, (u8 *)(*(u32 *)rec->names[gSys.lang]), pal);
            vram_slots_draw_number(bank, 0xC, 0x60, y, frame, pal, 1, 0);
            break;
        }
        case 2:
        {
            u32 heroValue;
            u32 pal;
            u32 marked;
            s32 slot;
            u32 y;

            heroValue = ((struct ItemCounts *)gParty)->count[item];
            pal = 3;
            if (heroValue != 0)
            {
                pal = 1;
            }
            marked = 0;
            for (slot = 0; slot < 2; slot++)
            {
                struct Fig *fig = (struct Fig *)gWorld->fig[slot];

                if (fig == 0)
                {
                    continue;
                }
                switch (gItemTable[item].kind)
                {
                case 1:
                    if ((fig->unk7E & 6) == 2 && fig->unkF6 < fig->hpMaxF8)
                    {
                        marked = 1;
                    }
                    break;
                case 3:
                    if ((fig->unk7E & 6) == 6)
                    {
                        marked = 1;
                    }
                    break;
                case 11:
                    if ((fig->unk7E & 6) == 2 && fig->unkFC < fig->spMaxFE)
                    {
                        marked = 1;
                    }
                    break;
                case 12:
                    if ((fig->unk7E & 6) == 2 && (fig->unkF6 < fig->hpMaxF8 || fig->unkFC < fig->spMaxFE))
                    {
                        marked = 1;
                    }
                    break;
                case 2:
                    if ((fig->unk7E & 6) == 2)
                    {
                        switch (fig->status12C)
                        {
                        default:
                            if ((fig->h11E & 0xC00) != 0 && (fig->status120 & 0x38000) != 0)
                            {
                                marked = 1;
                            }
                            break;
                        case 0x13:
                            if ((fig->h11E & 0x800) == 0)
                            {
                                marked = 1;
                            }
                            break;
                        case 0x14:
                            if ((fig->h11E & 0x400) == 0)
                            {
                                marked = 1;
                            }
                            break;
                        }
                        if ((fig->h11E & 0xF1AB) != 0)
                        {
                            marked = 1;
                        }
                    }
                    break;
                case 13:
                case 14:
                    marked = 1;
                    break;
                }
            }
            if (marked == 0)
            {
                pal = 3;
            }
            y = (u16)(row * 0xB + 1);
            draw_text(bank, 0xF, 8, y, (u8 *)(*gItemTable[item].names[gSys.lang]), pal);
            vram_slots_draw_number(bank, 0xF, 0x78, y, heroValue, pal, 1, 0);
            break;
        }
        }

        row++;
        if (count <= row || row > 4)
        {
            if ((s32)obj->flags < 0)
            {
                s32 units;
                u32 height;

                obj->flags &= 0x7FFFFFFF;
                obj->row = 0;
                switch (kind)
                {
                case 0:
                {
                    u32 pixels;

                    LIST_PIXELS(pixels, ((struct WorldView *)gWorld)->count0);
                    height = pixels + 8;
                    units = height >> 3;
                    break;
                }
                case 1:
                {
                    u32 pixels;

                    LIST_PIXELS(pixels, ((struct WorldView *)gWorld)->count1);
                    height = pixels + 8;
                    units = height >> 3;
                    break;
                }
                case 2:
                {
                    u32 pixels;

                    LIST_PIXELS(pixels, ((struct WorldView *)gWorld)->count2);
                    height = pixels + 8;
                    units = height >> 3;
                    break;
                }
                }
                set_tile_slot(gWorld->slot4, 2, 0, gSlotTableX[kind] + 1, gSlotTableZ[kind] + 1, gGaugeTableC[kind],
                              gGaugeTableD[kind] - 2 < units ? 9 : units + 2);
                draw_slot_frame(gWorld->slot4, 3, 2, 2);
                fill_slot(gWorld->slot4, 2, 0x90);
                obj->unk4 = (void (*)(void *))copy_gauge_tiles;
            }
            else
            {
                copy_gauge_tiles((struct Obj *)obj);
            }
            goto display;
        }
    } while ((u8)vcount_store(&vslot) <= 0x46);
    obj->row = row;
display:
    draw_obj_display(obj);
}

/* Draws the sprites of one list panel (kind 0, 1 or 2) into OAM and moves its scroll position so the
 * cursor stays in view. kind 1 draws the single cursor sprite, kind 2 draws up to five item icons. */
void draw_obj_display(void *obj)
{
    struct EffRow *list = obj;
    s32 kind;
    s8 *scroll;
    s32 sel;

    kind = list->flags & 0xF;
    scroll = &((struct WorldView *)gWorld)->scroll[kind];
    switch (kind)
    {
    case 0:
        sel = gWorld->count343 & 0x7F;
        break;
    case 1:
    {
        u16 *oam;
        s32 top;

        sel = gWorld->cursor344 & 0x7F;
        oam = gSys.oamCur;
        top = gSlotTableZ[1] * 8;
        *oam++ = ((((struct WorldView *)gWorld)->cursorRow[1] * 11 + top + 6) & 0xFF) | 0x4000;
        *oam++ = ((gSlotTableX[1] * 8 + 0x68) & 0x1FF) | 0x8000;
        *oam++ = 0xD09D;
        oam++;
        gSys.oamCur = oam;
        break;
    }
    case 2:
    {
        u16 *oam;
        s32 shown;
        s32 i;

        oam = gSys.oamCur;
        shown = gWorld->count2;
        if (shown > 5)
            shown = 5;
        for (i = 0; i < shown; i++)
        {
            s32 y = i * 11;
            s32 idx = *scroll + i;
            u8 *entry;
            u32 itemKind;

            if (idx >= gWorld->count2)
                idx -= gWorld->count2;
            entry = (u8 *)gItemTable + gWorld->table32C[idx] * 16;
            itemKind = entry[2];
            *oam++ = (y + 0x21) & 0xFF;
            *oam++ = 0x6E;
            *oam = (itemKind + 0xA8) | (((itemKind == 5 || itemKind == 7) ? 1 : 0) + 11) << 12;
            oam += 2;
        }
        gSys.oamCur = oam;
        sel = gWorld->unk345 & 0x7F;
        break;
    }
    }
    if ((s16)list->count > 5)
    {
        u16 *oam;
        u16 x;
        u16 y;

        oam = gSys.oamCur;
        x = (gSlotTableX[kind] + (gGaugeTableC[kind] >> 1)) * 8;
        y = gSlotTableZ[kind] * 8;
        *oam++ = y & 0xFF;
        *oam++ = x = (x + 8) & 0x1FF;
        *oam++ = 0xB0A7;
        oam++;
        *oam++ = (y + (gGaugeTableD[kind] - 1) * 8) & 0xFF;
        *oam++ = x | 0x2000;
        *oam++ = 0xB0A7;
        oam++;
        gSys.oamCur = oam;
        if (((struct WorldView *)gWorld)->cursorRow[kind] == 0)
        {
            if (*scroll == (s16)list->count - 1 && sel == 0)
                return;
            if (sel < *scroll)
            {
                *scroll = sel;
                set_world_effect(list->flags);
            }
            else if (*scroll < sel - 4)
            {
                *scroll = sel;
                set_world_effect(list->flags);
            }
        }
        else if (((struct WorldView *)gWorld)->cursorRow[kind] == 4)
        {
            if (sel < *scroll && sel + (s16)list->count - 5 == *scroll)
            {
                (*scroll)++;
                if (*scroll >= (s16)list->count)
                    *scroll = 0;
                set_world_effect(list->flags);
            }
            else if (*scroll < sel - 4)
            {
                *scroll = sel - 4;
                set_world_effect(list->flags);
            }
        }
    }
}

/* Raster task that slides the timer window panel in, 3 lines a frame (obj->unk14 is the distance so
   far). Past 0x18 lines it snaps to 0x20, frees the timer's tile slots 4 and 5, sends the timer object
   to timer_object_state_db08 and leaves battle_bg_scroll_callback to fix the scroll. Each frame BG2/BG3
   scroll up with the panel and WIN0V/WIN1V get an 11-line band that follows it.
   gUnk_0200001A / gUnk_0200001E are the RAM copies of REG_BG2VOFS / REG_BG3VOFS. */
void slide_window_panel(struct Obj *obj)
{
    s32 height;
    s32 panelY;
    s32 h;
    s32 slide;
    s32 bottomOfs;
    s32 topOfs;
    s32 scrollA;
    s32 scrollB;
    u32 win;
    vu16 *bg2Scroll;
    vu32 *win0v;

    height = obj->unk14 + 3;
    obj->unk14 = height;
    if ((s16)height > 0x20)
    {
        obj->unk14 = 0x18;
    }
    else if ((s16)height > 0x18)
    {
        obj->unk14 = 0x20;
        if (gWorld->timerObj != 0)
        {
            release_tile_slot(world_slot4(), 4);
            release_tile_slot(world_slot4(), 5);
            gWorld->timerObj->unk4 = timer_object_state_db08;
        }
        obj->unkC = (struct Obj *)battle_bg_scroll_callback;
    }
    panelY = ((struct PanelInfo *)gWorld->timerObj->unkC)->unk16;
    REG_BG2VOFS = panelY - ((h = obj->unk14) + 6);
    REG_BG3VOFS = gUnk_0200001E - obj->unk14;

    /* WIN0V and WIN1V in one write: bottom edge in the low byte, top edge in the high byte. */
    win0v = (vu32 *)REG_ADDR_WIN0V;
    bg2Scroll = &gUnk_0200001A;
    scrollA = bg2Scroll[0];
    slide = (s16)obj->unk14;
    bottomOfs = slide - 0x99;
    win = scrollA - bottomOfs;
    scrollB = bg2Scroll[0];
    topOfs = slide - 0x8E;
    win |= (scrollB - topOfs) << 8;
    win |= ((bg2Scroll[0] - bottomOfs) | ((bg2Scroll[0] - topOfs) << 8)) << 16;
    *win0v = win;
}

/* Sets up the status panel in slot 4: clears the old tiles, draws the panel frame and its title, then starts the
   raster effect that slides the background out and back in once the panel is shown. */
void setup_status_panel(void)
{
    struct Obj *slideOut;
    u32 zero;

    zero = 0;
    release_slot4_tiles();
    set_tile_slot(world_slot4(), 0, zero, 0xD, zero, 0x12, 3);
    draw_slot_frame(world_slot4(), 1, 0, 0);
    draw_slot_text(world_slot4(), 0, 7, 6, (void *)zero, 0x91);
    slideOut = raster_line_add(bg_slide_out, 0, 0);
    slideOut->unk14 = 0x18;
    ((struct Obj *)raster_line_add(bg_slide_timer, 2, 0))->unk8 = (struct Child *)slideOut;
    ((struct Obj *)raster_line_add(bg_restore_while_busy, 0x18, 0))->unk8 = (struct Child *)slideOut;
}

static inline __typeof__(gWorld->timerObj) get_world_timerObj(void)
{
    return gWorld->timerObj;
}

/* Starts the timer's status panel when no timer task exists yet: the timer task (kept in gWorld->timerObj,
   flags0B bit 6 set), the raster line that slides the timer window in, and the window's WININ/WINOUT
   shadow values. Then a retract_window_panel raster line starting at 0x18. */
void create_status_objects(void)
{
    struct Obj *timerTask;
    struct Obj *windowLine;
    s32 flags;

    if (get_world_timerObj() == 0)
    {
        if (gWorld->timerObj == 0)
        {
            timerTask = (struct Obj *)task_create_list_4c(scroll_text_step, 0);
            gWorld->timerObj = timerTask;
            flags = gWorld->flags0B.byte;
            flags |= 0x40;
            gWorld->flags0B.byte = flags;
            windowLine = raster_line_add(timer_window_setup, 0x86, update_voice_message);
            gWorld->timerObj->unkC = windowLine;
            windowLine->unk16 = gUnk_0200001A;
            {
                register vu16 *win asm("r1") = (vu16 *)&gUnk_02000048;
                *win = 0x3F3F;
                win++;
                *win = 0x3F3B;
            }
        }
        ((struct Obj *)raster_line_add(retract_window_panel, 0x88, 0))->unk14 = 0x18;
    }
}

/* Closes the window panel 3 pixels per frame: scrolls BG2 and BG3 with it and sets WIN0V to its edges
 * while it is open; once it has closed, marks the object as done (unk4 = 0). */
void retract_window_panel(struct Obj *obj)
{
    u16 prevHeight;
    s32 bgBase;
    s32 prevPlus3;
    s32 height;
    s32 y;
    s32 winTop;
    s32 winBottom;
    s32 leftEdge;
    s32 rightEdge;
    u32 winV;
    vu16 *shadow;
    vu32 *win0;

    prevHeight = obj->unk14;
    height = prevHeight - 3;
    obj->unk14 = height;
    if ((s16)height <= 0)
    {
        obj->unk4 = 0;
    }
    else
    {
        bgBase = ((struct PanelInfo *)gWorld->timerObj->unkC)->unk16;
        REG_BG2VOFS = bgBase - (prevPlus3 = prevHeight + 3);
        REG_BG3VOFS = gUnk_0200001E - obj->unk14;
        win0 = (vu32 *)REG_ADDR_WIN0V;
        shadow = &gUnk_0200001A;
        leftEdge = shadow[0];
        y = (s16)obj->unk14;
        winTop = y - 0x99;
        winV = leftEdge - winTop;
        rightEdge = shadow[0];
        winBottom = y - 0x8E;
        winV |= (rightEdge - winBottom) << 8;
        winV |= ((shadow[0] - winTop) | ((shadow[0] - winBottom) << 8)) << 16;
        *win0 = winV;
    }
}
/* Returns the marker task for world slot `index`, creating it on first use. Returns 0 if the slot has no
   figure. The marker follows the figure's panel; its speed depends on whether the second figure is
   present, and on whether the figure has no fixed position (unkEC == -1). */
struct Obj *spawn_slot_marker(u32 index)
{
    struct Fig *fig;
    struct Obj *marker;

    fig = (struct Fig *)gWorld->fig[index];
    if (fig == 0)
    {
        return 0;
    }
    if (gWorld->marks[index] != 0)
    {
        return gWorld->marks[index];
    }
    marker = (struct Obj *)list_add_task((struct TaskNode **)((u8 *)gWorld + 0x48), panel_slide_step);
    marker->unk8 = (struct Child *)fig;
    if ((struct Fig *)gWorld->fig[1] == 0)
    {
        marker->unk12 = 0x20;
    }
    else
    {
        if (fig->unkEC == -1)
        {
            marker->unk12 = 0x3C;
        }
        else
        {
            marker->unk12 = 4;
        }
    }
    marker->unk14 = 0xA0;
    marker->unk16 = 0;
    marker->unk18 = 0xFFFF;
    gWorld->marks[index] = marker;
    return marker;
}


/* Draws the BCD number `value` as 8x8 digit sprites (tiles 0x49 + 2 * digit, palette 11) ending at x. */
static inline void draw_digits_49(u32 value, u32 x, s32 y)
{
    s16 *oam;

    y &= 0xFF;
    oam = (s16 *)gSys.oamCur;
    do
    {
        s32 tile = (value & 0xF) * 2 + 0x49;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | 0xB000;
        oam += 4;
        value >>= 4;
    } while (value != 0);
    gSys.oamCur = (u16 *)oam;
}

/* Bit `bit` of `mask` is clear. */
static inline u8 bit_clear(s32 mask, s32 bit)
{
    return ((mask >> bit) ^ 1) & 1;
}

void draw_panel_values(struct Obj *obj)
{
    struct Fig *fig = (struct Fig *)obj->unk8;
    s32 pal;
    s32 x;
    s32 y;
    s32 numX;
    s32 nx;
    u16 *oam;
    u16 bits;
    u32 timer;
    s16 *bpMax;

    if (fig->unkEC == -1)
        pal = 11;
    else
        pal = 12;
    x = (s16)obj->unk12;
    y = (s16)obj->unk14;
    if (((struct Bits7E *)&fig->unk7E)->mode != 1 && (gWorld->flags0B.byte & 0x80))
        return;
    {
        s16 *cur = (s16 *)&fig->unkFA;
        s16 *max = (s16 *)&fig->unkF6;

        if (*cur != *max)
            battle_display_draw_number(to_bcd(*cur), to_bcd(*max), x + 0x14, y - 6, (s16)obj->unk10);
        else
            draw_digits_49(to_bcd(*max), x + 0x14, y - 6);
    }
    bpMax = (s16 *)&fig->unkFC;
    if (fig->unk100 != fig->unkFC)
    {
        u32 hi;
        u32 lo;

        numX = x + 0x28;
        hi = to_bcd(fig->unk100);
        lo = to_bcd(*bpMax);
        if (fig->unkFC < 100)
        {
            nx = numX;
            if (fig->unkFC < 10)
                nx = x + 0x20;
        }
        else
        {
            nx = x + 0x30;
        }
        battle_display_draw_number(hi, lo, nx, y + 6, (s16)obj->unk10);
    }
    else
    {
        u32 bcd;

        numX = x + 0x28;
        bcd = to_bcd(*bpMax);
        if (fig->unkFC < 100)
        {
            nx = numX;
            if (fig->unkFC < 10)
                nx = x + 0x20;
        }
        else
        {
            nx = x + 0x30;
        }
        draw_digits_49(bcd, nx, y + 6);
    }
    timer = obj->unk10;
    if ((s16)obj->unk10 > 0)
    {
        obj->unk10 = timer - 6;
        if ((s16)(timer - 6) <= 0)
        {
            fig->unkFA = fig->unkF6;
            fig->unk100 = fig->unkFC;
            obj->unk10 = 0;
        }
    }
    else if (fig->unkFA != fig->unkF6 || fig->unk100 != fig->unkFC)
    {
        obj->unk10 = 0x3A;
    }
    if (gWorld->flags0B.byte & 0x80)
        return;
    oam = gSys.oamCur;
    bits = fig->h11E & 0xFC;
    if (bits != 0)
    {
        u16 idx;
        s32 sel;

        if ((gWorld->word2B0 & 0x3F) == 0x20)
        {
            do
            {
                u32 next = obj->unk18 + 1;

                obj->unk18 = next;
                if ((s16)next > 5)
                    obj->unk18 = 0;
            } while (bit_clear(bits >> 2, (s16)obj->unk18));
        }
        idx = obj->unk18;
        sel = (s16)obj->unk18;
        if (sel >= 0)
        {
            u16 *p = oam;
            s32 bob = 0;
            s32 frame;
            u32 bobAttr;
            u32 tileAttr;

            oam++;
            if ((gWorld->word2B0 & 0x3F) < 0x20)
                bob = 1;
            bobAttr = ((y - 8 + (s8)((sel & 1) ? bob << 1 : -(bob << 1))) & 0xFF) | 0x8000;
            *p = bobAttr;
            *oam++ = (x + 0x27) & 0x1FF;
            frame = (s16)idx;
            *oam = ((frame & 1) * 2 + 0x95) | 0xC000;
            oam += 2;
            *oam++ = (y - 8) & 0xFF;
            *oam++ = ((x + 0x19) & 0x1FF) | 0x4000;
            tileAttr = ((frame / 2) * 4 + 0x89) | (frame <= 3 ? 0xB000 : 0xC000);
            *oam = tileAttr;
            oam += 2;
        }
    }
    else
    {
        obj->unk18 = 0xFFFF;
    }
    *oam++ = (y & 0xFF) | 0x4000;
    *oam++ = (x & 0x1FF) | 0xC000;
    *oam = (pal << 12) | 0x6F;
    gSys.oamCur = oam + 2;
}

void draw_counter_display(struct Obj *obj)
{
    struct Fig *fig = (struct Fig *)obj->unk8;
    s32 pal;
    s32 x;
    s32 y;
    s32 cur;
    s32 max;
    s32 shown;
    s32 numX;
    s32 base;
    u32 bcd;
    s16 *oam;

    if (fig->unkEC == -1)
        pal = 11;
    else
        pal = 12;
    x = (s16)obj->unk12;
    y = (s16)obj->unk14;
    if (((struct Bits7E *)&fig->unk7E)->mode != 1 && (gWorld->flags0B.byte & 0x80))
        return;
    if ((s16)obj->unk16 == 1)
    {
        cur = fig->unkFC;
        max = fig->spMaxFE;
        shown = fig->unk100;
    }
    else if ((s16)obj->unk16 == 2)
    {
        cur = fig->unkF6;
        max = fig->hpMaxF8;
        shown = fig->unkFA;
    }
    if (shown != cur)
        battle_display_draw_number(to_bcd(shown), to_bcd(cur), x + 0x15, y + 4, (s16)obj->unk10);
    else
        draw_digits_49(to_bcd(cur), x + 0x15, y + 4);

    if ((s16)obj->unk10 > 0)
    {
        obj->unk10 -= 6;
        if ((s16)obj->unk10 <= 0)
        {
            fig->unkFA = fig->unkF6;
            fig->unk100 = fig->unkFC;
            obj->unk10 = 0;
        }
    }
    else if (fig->unkFA != fig->unkF6 || fig->unk100 != fig->unkFC)
    {
        obj->unk10 = 0x3A;
    }

    bcd = to_bcd(max);
    base = x + 0x29;
    if (max < 100)
    {
        numX = base;
        if (max < 10)
            numX = x + 0x21;
    }
    else
    {
        numX = x + 0x31;
    }
    {
        u32 value = bcd;
        s32 dx = numX;
        s32 dy = (y + 4) & 0xFF;

        oam = (s16 *)gSys.oamCur;
        do
        {
            s32 tile = (value & 0xF) * 2 + 0x49;

            dx = (dx - 8) & 0x1FF;
            oam[0] = dy | 0x8000;
            oam[1] = dx;
            oam[2] = tile | 0xB000;
            oam += 4;
            value >>= 4;
        } while (value != 0);
        gSys.oamCur = (u16 *)oam;
    }

    if (!(gWorld->flags0B.byte & 0x80))
    {
        oam[0] = (y & 0xFF) | 0x4000;
        oam[1] = (x & 0x1FF) | 0xC000;
        oam += 2;
        oam[0] = (pal << 12) | 0x6F;
        oam += 2;
        gSys.oamCur = (u16 *)oam;
    }
}

/* Slides a status panel up one step per frame while the world is in a slide mode (the low two
   bits of modeByte are 2 or 3), drawing its values. It stops at y 0x88 and then draws
   each frame without moving. The attached child's y follows the panel, unless its mode is 1. */
void panel_slide_step(struct Obj *obj)
{
    struct Child *child;
    u16 prevSlide;

    if ((((u32)gWorld->mode.byte << 30) >> 30) > 1)
    {
        draw_panel_values(obj);
        prevSlide = obj->unk14;
        if ((s16)obj->unk14 > 0x88)
        {
            obj->unk14 = prevSlide - 4;
            child = obj->unk8;
            if (child != 0 && ((struct Bits7E *)&child->unk7E)->mode != 1)
            {
                child->unk10[1] = prevSlide + 0x14;
            }
            if ((s16)obj->unk14 > 0x88)
            {
                return;
            }
        }
        obj->unk14 = 0x88;
        obj->unk4 = draw_panel_values;
    }
}

/* Last step of a panel marker (its unk4 once the slide is over): moves the marker on 4 units a frame
 * until it passes 0x9F, nudging its child's position with it. Once it's past, it forgets its world
 * mark slot (marks[0], or marks[1] for the other figure) and stops (unk4 = 0). */
void panel_slide_end(struct Obj *obj)
{
    struct Obj **markSlot;
    struct Child *child;
    u16 prevSlide;

    draw_panel_values(obj);
    prevSlide = obj->unk14;
    if ((s16)obj->unk14 <= 0x9F)
    {
        obj->unk14 = prevSlide + 4;
        child = obj->unk8;
        if (child != 0 && ((struct Bits7E *)&child->unk7E)->mode != 1)
        {
            child->unk10[1] = prevSlide + 0x1C;
        }
        if ((s16)obj->unk14 <= 0x9F)
        {
            return;
        }
    }
    markSlot = &gWorld->marks[0];
    if (obj->unk8 == (*markSlot)->unk8)
    {
        *markSlot = 0;
    }
    else
    {
        gWorld->marks[1] = 0;
    }
    obj->unk4 = 0;
}

/* Keeps figure slot `index`'s display object in step with the world's state byte. The slot's object is
   created on first use; when the state changes, its sprite record is reloaded at the figure's position
   for the state's frame and its animation step is set. A zero state releases the slot. */
void update_slot_display(u32 index)
{
    struct Obj *obj;
    struct Obj *slot;
    struct Obj *created;
    struct WorldView *world;
    struct Fig *fig;
    struct SlotChild *rec;
    s32 frame;
    s32 lastFrame;
    s32 storedState;
    u32 slotOffset;
    u8 *slotBase;
    u8 state;

    world = (struct WorldView *)gWorld;
    slotOffset = index << 2;
    if ((world->flags0B & 8) != 0)
    {
        return;
    }
    {
        u8 *slots = (u8 *)world + 0x284;
        slot = *(struct Obj **)(slots + slotOffset);
    }
    if (slot != 0)
    {
        obj = slot;
    }
    else
    {
        created = (struct Obj *)list_add_task((struct TaskNode **)((u8 *)world + 0x48), step_slot_object);
        created->unk8 = (struct Child *)slot;
        created->unk16 = 0;
        slotBase = (u8 *)gWorld + 0x284;
        *(struct Obj **)(slotBase + slotOffset) = created;
        obj = created;
    }
    if (obj == 0)
    {
        return;
    }
    if (gWorld->stateByte == 0)
    {
        release_slot_object(index);
        return;
    }
    fig = (struct Fig *)gWorld->fig[index];
    state = gWorld->stateByte;
    if (state == 2)
    {
        frame = (fig->h11E & 0x2000) ? 0x1D : 0x19;
    }
    else
    {
        frame = (fig->h11E & 0x1000) ? 0x1B : 0x17;
    }
    if (frame > 3)
    {
        state |= 0x20;
    }
    lastFrame = frame - 1;
    frame = lastFrame - fig->unkEC;
    storedState = ((s32)((u32)obj->unk16 << 16) >> 17) & 0x1F;
    if (storedState == state)
    {
        return;
    }
    if (obj->unk8 != 0)
    {
        rec = (struct SlotChild *)obj->unk8;
    }
    else
    {
        rec = (struct SlotChild *)spawn_obj_by_id(0x7001, 0, 2, 1);
        obj->unk8 = (struct Child *)rec;
    }
    obj_load_record((struct RecObj *)rec, frame, -1, (void (*)(void *, s32))0, 0);
    rec->unk0 = fig->unkD8 / 0x100 - 0xE;
    rec->unk2 = (fig->unkDC - fig->unkE0) / 0x100 - 0x34;
    ((struct Bits1F *)&rec->unk1F)->top = 1;
    ((struct Bits1F *)&rec->unk1F)->bits45 = 1;
    ((struct Bits1F *)&rec->unk1F)->b23 = 1;
    ((struct Bits1F *)&rec->unk1F)->b01 = 1;
    if ((fig->h11E & 0x300) != 0)
    {
        ((struct Bits11 *)&rec->unk11)->mode = 1;
    }
    storedState = ((s32)((u32)obj->unk16 << 16) >> 17) & 0xF;
    if (storedState == gWorld->stateByte)
    {
        if ((s16)rec->unk4 == 0x100)
        {
            sprite_entry_update((struct SpriteEnt *)rec);
            obj->unk4 = clear_slot_entry;
        }
        else
        {
            ((struct Bits12 *)&rec->unk12)->b4 = 1;
            obj->unk4 = step_slot_object;
        }
    }
    else
    {
        rec->unk6 = 0x400;
        rec->unk4 = 0x400;
        ((struct Bits12 *)&rec->unk12)->b4 = 1;
        obj->unk4 = step_slot_object;
    }
    obj->unk16 = (state << 1) | index;
}

// Idle state of a figure's slot marker (after step_slot_object has shrunk it to full size): keeps the
// sprite semi-transparent (OBJ mode 1) unless flags2BF bit 0 is set and the figure has no 0x300 status,
// and frees the marker when the world is shutting slots down or the figure leaves marker mode 1.
void clear_slot_entry(struct Obj *obj)
{
    struct SlotChild *sprite;
    struct Fig *fig;
    struct Obj *marker;
    s16 slot;
    s32 translucent;
    s32 slotIdx;

    slot = obj->unk16 & 1;
    if ((gWorld->flags0B.byte & 0x80) != 0)
    {
        marker = gWorld->slotObjs[slot];
        if (marker != 0)
        {
            obj_release_node((struct SpriteObj *)marker->unk8);
            gWorld->slotObjs[slot] = 0;
            marker->unk4 = 0;
        }
    }
    else
    {
        if (gWorld->slotObjs[slot] == 0)
        {
            return;
        }
        fig = (struct Fig *)gWorld->fig[slot];
        sprite = (struct SlotChild *)obj->unk8;
        if ((gWorld->flags2BF.byte & 1) == 0 || (fig->h11E & 0x300) != 0)
        {
            translucent = 1;
        }
        else
        {
            translucent = 0;
        }
        ((struct Bits11 *)&sprite->unk11)->mode = translucent;
        if (((struct Bits7E *)&fig->unk7E)->mode == 1)
        {
            return;
        }
        slotIdx = slot;
        marker = gWorld->slotObjs[slotIdx];
        if (marker != 0)
        {
            obj_release_node((struct SpriteObj *)marker->unk8);
            gWorld->slotObjs[slot] = 0;
            marker->unk4 = 0;
        }
    }
}

/* Per-frame step of a slot object. While world flag 0x80 is set, it releases the slot's child (gWorld->slotObjs,
   picked by obj->unk16 & 1) and clears that slot. Otherwise it shrinks the child's scale by 0x40 a frame (8.8,
   0x100 = 1.0) down to 1.0, where it clears the flag bit and switches to clear_slot_entry, then updates the sprite. */
void step_slot_object(struct Obj *obj)
{
    struct SlotChild *child;
    struct Obj *slotObj;
    s32 slot;
    s32 scale;

    if (gWorld->flags0B.byte & 0x80)
    {
        slot = obj->unk16 & 1;
        slotObj = gWorld->slotObjs[slot];
        if (slotObj != 0)
        {
            obj_release_node((struct SpriteObj *)slotObj->unk8);
            gWorld->slotObjs[slot] = 0;
            slotObj->unk4 = 0;
        }
    }
    else
    {
        child = (struct SlotChild *)obj->unk8;
        scale = child->unk6 - 0x40;
        child->unk6 = scale;
        child->unk4 = scale;
        if ((s16)scale <= 0x100)
        {
            child->unk6 = 0x100;
            child->unk4 = 0x100;
            ((struct Bits12 *)&child->unk12)->b4 = 0;
            obj->unk4 = clear_slot_entry;
        }
        sprite_entry_update((struct SpriteEnt *)child);
    }
}

/* Moves actor's target to the figure the player's d-pad points at: among the live figures, the
   nearest one ahead of the current target in the pressed direction (0x40 up, 0x80 down, 0x20
   left, 0x10 right), else the nearest behind it. Mode 1, 3 and 0x81 pick the actor's own
   figures and the default target. Returns 1. */
u32 pick_target_by_input(struct Fig *actor, s32 mode)
{
    struct Fig *target;
    struct Fig *self;
    struct Fig *cand;
    s32 targetX;
    s32 targetY;
    struct Fig *bestAhead;
    struct Fig *bestBehind;
    s32 bestBehindScore;
    s32 bestScore;
    s32 i;
    s32 k;
    s32 along;
    s32 across;
    s32 state;
    s32 distSq;
    s32 score;

    target = (struct Fig *)actor->target34;

    for (i = 0; i < 8; i++)
    {
        cand = (struct Fig *)gWorld->slots[i];
        if ((cand->unk7E & 6) == 4)
        {
            bestAhead = cand;
        }
    }

    if (mode == 3)
    {
        if (target == 0)
        {
            if (gSys.keys[1].fired & 0x80)
            {
                target = fig_handle((struct Fig *)candidate_for_slot((struct Rec *)actor));
            }
        }
        else if (gSys.keys[1].fired & 0x40)
        {
            target = 0;
        }
    }
    else if (mode == 1)
    {
        self = fig_handle(actor);
        if (target == self && (gSys.keys[1].fired & 0x40))
        {
            target = 0;
        }
        else if (target == 0)
        {
            if (gSys.keys[1].fired & 0x80)
            {
                target = self;
            }
        }
        else if (gSys.keys[1].fired & 0xF0)
        {
            if ((struct Fig *)gWorld->fig[1] != 0 && target == fig_handle((struct Fig *)gWorld->fig[0]))
            {
                if ((((struct Fig *)gWorld->fig[1])->unk7E & 6) == 2)
                {
                    target = fig_handle((struct Fig *)gWorld->fig[1]);
                }
            }
            else if ((((struct Fig *)gWorld->fig[0])->unk7E & 6) == 2)
            {
                target = fig_handle((struct Fig *)gWorld->fig[0]);
            }
        }
    }
    else if (mode == 0x81)
    {
        if (gSys.keys[1].fired & 0x40)
        {
            target = 0;
        }
        else if (gSys.keys[1].fired & 0x80)
        {
            target = fig_handle(actor);
        }
    }
    else if (target == 0)
    {
        if (gSys.keys[1].fired & 0x10)
        {
            target = (struct Fig *)gWorld->target1BC;
        }
    }
    else
    {
        targetX = target->unk38 / 0x100 + target->part->body->ofsX;
        targetY = target->unk3C / 0x100 + target->part->body->ofsY;

        bestBehindScore = 0;
        bestScore = 0x7FFFFFFF;
        bestBehind = 0;
        bestAhead = 0;

        if (gSys.keys[1].fired & 0x40)
        {
            for (k = 0; k < 8; k++)
            {
                cand = (struct Fig *)gWorld->slots[k];
                state = cand->unk7E & 6;
                if (state == 6)
                {
                    continue;
                }
                along = targetY - cand->y44 / 0x100 - cand->body->ofsY;
                across = cand->x40 / 0x100 + cand->body->ofsX - targetX;
                if ((cand->flags110 & 0x20) == 0 && state == 4)
                {
                    distSq = along * along + across * across;
                    if (along > 0)
                    {
                        score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(distSq, along);
                        if (bestScore > score)
                        {
                            bestScore = score;
                            bestAhead = cand;
                        }
                    }
                    else
                    {
                        score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(along * along, MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(distSq));
                        if (score > bestBehindScore)
                        {
                            bestBehindScore = score;
                            bestBehind = cand;
                        }
                    }
                }
            }
        }
        else if (gSys.keys[1].fired & 0x80)
        {
            for (k = 0; k < 8; k++)
            {
                cand = (struct Fig *)gWorld->slots[k];
                state = cand->unk7E & 6;
                if (state == 6)
                {
                    continue;
                }
                along = cand->y44 / 0x100 + cand->body->ofsY - targetY;
                across = cand->x40 / 0x100 + cand->body->ofsX - targetX;
                if ((cand->flags110 & 0x20) == 0 && state == 4)
                {
                    distSq = along * along + across * across;
                    if (along > 0)
                    {
                        score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(distSq, along);
                        if (bestScore > score)
                        {
                            bestScore = score;
                            bestAhead = cand;
                        }
                    }
                    else
                    {
                        score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(along * along, MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(distSq));
                        if (score > bestBehindScore)
                        {
                            bestBehindScore = score;
                            bestBehind = cand;
                        }
                    }
                }
            }
        }
        else if (gSys.keys[1].fired & 0x20)
        {
            if (target == (struct Fig *)gWorld->target1BC)
            {
                target = 0;
            }
            else
            {
                for (k = 0; k < 8; k++)
                {
                    cand = (struct Fig *)gWorld->slots[k];
                    state = cand->unk7E & 6;
                    if (state == 6)
                    {
                        continue;
                    }
                    along = targetX - cand->x40 / 0x100 - cand->body->ofsX;
                    across = cand->y44 / 0x100 + cand->body->ofsY - targetY;
                    if ((cand->flags110 & 0x20) == 0 && state == 4)
                    {
                        distSq = along * along + across * across;
                        if (along > 0)
                        {
                            score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(distSq, along);
                            if (bestScore > score)
                            {
                                bestScore = score;
                                bestAhead = cand;
                            }
                        }
                        else
                        {
                            score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(along * along, MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(distSq));
                            if (score > bestBehindScore)
                            {
                                bestBehindScore = score;
                                bestBehind = cand;
                            }
                        }
                    }
                }
            }
        }
        else if (gSys.keys[1].fired & 0x10)
        {
            for (k = 0; k < 8; k++)
            {
                cand = (struct Fig *)gWorld->slots[k];
                state = cand->unk7E & 6;
                if (state == 6)
                {
                    continue;
                }
                along = cand->x40 / 0x100 + cand->body->ofsX - targetX;
                across = cand->y44 / 0x100 + cand->body->ofsY - targetY;
                if ((cand->flags110 & 0x20) == 0 && state == 4)
                {
                    distSq = along * along + across * across;
                    if (along > 0)
                    {
                        score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(distSq, along);
                        if (bestScore > score)
                        {
                            bestScore = score;
                            bestAhead = cand;
                        }
                    }
                    else
                    {
                        score = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(along * along, MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(distSq));
                        if (score > bestBehindScore)
                        {
                            bestBehindScore = score;
                            bestBehind = cand;
                        }
                    }
                }
            }
        }

        if (bestAhead != 0)
        {
            target = fig_handle(bestAhead);
        }
        else if (bestBehind != 0)
        {
            target = fig_handle(bestBehind);
        }
    }

    actor->target34 = (u8 *)target;
    return 1;
}

struct MarkerPos
{
    u8 filler0[0x10];
    s32 unk10;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x84 - 0x1C];
    s32 unk84;
    s32 unk88;
    s32 unk8C;
};

struct Flags79
{
    u8 low : 4;
    u8 bit4 : 1;
    u8 high : 3;
};

extern u16 gUnk_0200001A;

void queue_display_entry(u32 kind, void *text, void *dst, u32 size, u32 a, u32 b);
struct GlyphIndexTable
{
    u8 filler0[0xE];
    u16 index;
    u16 index10;
};

extern u32 gMapTable[];
extern struct GlyphIndexTable gGlyphIndexTable;

/* Releases the objects of both battle-slot markers and clears their entries in gWorld->slotObjs. */
void release_slot_objects(void)
{
    struct Obj *slot = gWorld->slotObjs[0];

    if (slot != 0)
    {
        obj_release_node((struct SpriteObj *)(struct Obj *)slot->unk8);
        gWorld->slotObjs[0] = 0;
        slot->unk4 = 0;
    }
    slot = gWorld->slotObjs[1];
    if (slot != 0)
    {
        obj_release_node((struct SpriteObj *)(struct Obj *)slot->unk8);
        gWorld->slotObjs[1] = 0;
        slot->unk4 = 0;
    }
}

/* Releases the task node of battle-slot object index (0 or 1) and clears its gWorld->slotObjs entry. */
void release_slot_object(u32 index)
{
    struct Obj *slot = gWorld->slotObjs[index];

    if (slot != 0)
    {
        obj_release_node((struct SpriteObj *)(struct Obj *)slot->unk8);
        gWorld->slotObjs[index] = 0;
        slot->unk4 = 0;
    }
}

/* Returns the slot object for index (0 or 1), or 0 while world flag 0x08 is set. When the slot is
   empty it adds a task node to the world's list at +0x48 (step_slot_object) and stores it in
   gWorld->slotObjs[index]. */
struct Obj *unknown_thumb_0810d74c(u32 index)
{
    struct Obj *slot;
    struct Obj *node;

    if (gWorld->flags0B.byte & 8)
    {
        return 0;
    }
    slot = gWorld->slotObjs[index];
    if (slot != 0)
    {
        return slot;
    }
    node = (struct Obj *)list_add_task((struct TaskNode **)((u8 *)gWorld + 0x48), step_slot_object);
    node->unk8 = (struct Child *)slot;
    node->unk16 = (u32)slot;
    gWorld->slotObjs[index] = node;
    return node;
}

/* Updates the two battle-slot displays: each figure whose unk7E bits 1-2 equal 2 gets its slot
   display updated, and any other figure has its slot object released. Slot 1 is skipped when there
   is no fig2. */
void update_slot_markers(void)
{
    if ((((struct Fig *)gWorld->fig[0])->unk7E & 6) == 2)
    {
        update_slot_display(0);
    }
    else
    {
        release_slot_object(0);
    }
    if ((struct Fig *)gWorld->fig[1] != 0)
    {
        if ((((struct Fig *)gWorld->fig[1])->unk7E & 6) == 2)
        {
            update_slot_display(1);
        }
        else
        {
            release_slot_object(1);
        }
    }
}

/* Stores the new slot state byte in the world, then refreshes both battle-slot markers to match it. */
void set_slot_state(u32 state)
{
    gWorld->stateByte = state;
    update_slot_markers();
}

/* Points the callback of the slot mark at index (gWorld->marks[index], if there is one) at panel_slide_end, so that mark's panel slides closed. */
void unknown_thumb_0810d818(u32 index)
{
    struct Obj *mark = gWorld->marks[index];

    if (mark != 0)
    {
        mark->unk4 = panel_slide_end;
    }
}

// Points each existing slot marker's callback (unk4) at panel_slide_end, so the panel slides closed.
void set_mark_callbacks(void)
{
    if (gWorld->marks[0] != 0)
    {
        gWorld->marks[0]->unk4 = panel_slide_end;
    }
    if (gWorld->marks[1] != 0)
    {
        gWorld->marks[1]->unk4 = panel_slide_end;
    }
}

/* Sets the state of mark `index`: copies the state's 0x300-byte graphic (3 blocks per state) into
 * the mark's tiles and, for states 0-2, picks the draw callback. Other states change only the
 * graphic. Does nothing when the mark is missing or already in this state. */
void set_mark_state(u32 index, u32 state)
{
    struct Obj *mark = gWorld->marks[index];
    void *callback;

    if (mark != 0)
    {
        if ((s16)mark->unk16 != (s32)state)
        {
            mark->unk16 = state;
            dma_copy_or_queue(gWorld->tileBank + (((state * 3) << 8) + 0x1880), (void *)0x06010DE0, 0x300, 0x20, 0);
            switch ((s32)state)
            {
            case 0:
                callback = draw_panel_values;
                break;
            case 1:
                callback = draw_counter_display;
                break;
            case 2:
                callback = draw_counter_display;
                break;
            default:
                return;
            }
            mark->unk4 = callback;
        }
    }
}

/* Queues the tiles of the mark glyph: the archive entry at gGlyphIndexTable.index in gMapTable is
 * copied to the world's tile bank at +0x1880 (0x900 bytes). */
void queue_mark_display(void)
{
    u16 idx = gGlyphIndexTable.index;
    u32 *entry = gMapTable + idx;
    u8 *text = (u8 *)gMapTable + *entry;

    queue_display_entry(0, text, gWorld->tileBank + 0x1880, 0x900, 0, 0);
}

/* Spawns the two slot markers, slot 0 then slot 1. */
void spawn_slot_markers(void)
{
    spawn_slot_marker(0);
    spawn_slot_marker(1);
}

/* Raster handler: while the object at unk8 is busy, copies the BG2/BG3 vertical scroll shadows
   (gUnk_0200001A / gUnk_0200001E, the RAM copies of REG_BG2VOFS / REG_BG3VOFS) back into the
   hardware registers; once it is idle, clears this object's handler (unk4). */
void bg_restore_while_busy(struct Obj *obj)
{
    if (((struct Obj *)obj->unk8)->unk4 == 0)
    {
        obj->unk4 = 0;
    }
    else
    {
        REG_BG2VOFS = gUnk_0200001A;
        REG_BG3VOFS = gUnk_0200001E;
    }
}

/* Timer for the background slide: remaining = 0x19 minus the counter of the object at unk8 (stored in
   unk10). While remaining is 0x17 or less, the two BG vertical offsets are set from the saved scroll
   values (minus 0x18); once it passes that, the slide is over and unk4 is cleared. */
void bg_slide_timer(struct Obj *obj)
{
    s32 remaining = 0x19 - ((struct Obj *)obj->unk8)->unk14;

    obj->unk10 = remaining;
    if ((s16)remaining > 0x17)
    {
        obj->unk4 = 0;
    }
    else
    {
        REG_BG2VOFS = gUnk_0200001A - 0x18;
        REG_BG3VOFS = gUnk_0200001E - 0x18;
    }
}

/* One frame of the BG slide-out: moves the offset (obj->unk14) up by 3 and scrolls BG2/BG3 by it. When the slide
 * ends, the handler (obj->unk4) is cleared. gUnk_0200001A / gUnk_0200001E are the RAM copies of REG_BG2VOFS / REG_BG3VOFS. */
void bg_slide_out(struct Obj *obj)
{
    s32 offset = obj->unk14 - 3;

    obj->unk14 = offset;
    if ((s16)offset <= 0)
    {
        obj->unk4 = 0;
    }
    else
    {
        REG_BG2VOFS = gUnk_0200001A + offset;
        REG_BG3VOFS = *(vu16 *)&gUnk_0200001E + obj->unk14;
    }
}

/* Raster handler for the battle background: pins BG2's vertical scroll to -0x1A, sets BG3's to the
   saved scroll (gUnk_0200001E, the RAM copy of REG_BG3VOFS) minus 0x20, then clears its own handler (unk4). */
void battle_bg_scroll_callback(struct Obj *obj)
{
    *(vs16 *)REG_ADDR_BG2VOFS = -0x1A;
    REG_BG3VOFS = gUnk_0200001E - 0x20;
    obj->unk4 = 0;
}

/* Adds the slide_window_panel raster line at line 0x86 (the timer window's line) and clears its unk14. */
void spawn_timer_child(void)
{
    struct Obj *child = raster_line_add(slide_window_panel, 0x86, 0);

    child->unk14 = 0;
}

/* Adds the background slide-in raster line at line 0, and the restore line at line 0x18 that points back to it. */
void spawn_linked_children(void)
{
    struct Obj *first = raster_line_add(bg_slide_in, 0, 0);

    first->unk14 = 0;
    ((struct Obj *)raster_line_add(bg_restore_after_sprite, 0x18, 0))->unk8 = (struct Child *)first;
}

/* Clears the world's effect object if one is running: unlinks it, clears its state pointer
   and frees its tile slots 2 and 3 of slot4Tiles. */
void clear_world_effect(void)
{
    struct Obj *effect = (struct Obj *)gWorld->effect;

    if (effect != 0)
    {
        gWorld->effect = 0;
        effect->unk4 = 0;
        release_tile_slot(gWorld->slot4, 2);
        release_tile_slot(gWorld->slot4, 3);
    }
}

/* Copies the gauge's filled tiles into the tile bank: the fill is gGaugeTableC[kind] tiles wide by the
   height of rows (at most 5) in 11/8 tile steps. The next frame then draws the object. */
void copy_gauge_tiles(struct Obj *obj)
{
    u8 *bank = gWorld->tileBank;
    s32 rows = (s16)obj->unk16;
    s32 height;
    void *slot;
    u32 tileCount;

    if (rows > 5)
    {
        rows = 5;
    }
    slot = gWorld->slot4;
    height = (rows * 11 + 8) / 8;
    tileCount = gGaugeTableC[(u32)obj->unkC & 0xF] * height;
    copy_slot_tiles(slot, 2, bank, 0, tileCount);
    obj->unk4 = draw_obj_display;
}

/* Removes the timer task: clears its window line's handler and its own handler, and forgets the task in gWorld->timerObj. */
void timer_object_state_db08(struct Obj *obj)
{
    obj->unkC->unk4 = 0;
    obj->unk4 = 0;
    gWorld->timerObj = 0;
}

/* Frees the two tile slots of the timer panel and points the timer task at timer_object_state_db08, so it is removed on its next run. Does nothing when no timer task exists. */
void release_timer_tiles(void)
{
    if (gWorld->timerObj != 0)
    {
        release_tile_slot(gWorld->slot4, 4);
        release_tile_slot(gWorld->slot4, 5);
        gWorld->timerObj->unk4 = timer_object_state_db08;
    }
}

/* Raster task for the timer panel: scrolls BG2 so the panel's text follows the timer, and sets up window 0
   around the panel. BG2HOFS gets the horizontal scroll (8 while the timer is under 0x40, else timer/0x100);
   BG2VOFS gets obj->unk16 - 6 in the same 32-bit store. WININ, WIN0H and WIN0V are then set to frame the
   panel from the RAM copy of BG2VOFS. */
void timer_window_setup(struct Obj *obj)
{
    s32 scroll;
    s32 left;
    vu32 *hofs;

    if ((s16)gWorld->timerObj->unk12 <= 0x3F)
    {
        scroll = 8;
    }
    else
    {
        scroll = (s16)gWorld->timerObj->unk12 / 0x100;
    }
    hofs = (vu32 *)REG_ADDR_BG2HOFS;
    left = (u16)(scroll - 7);
    *hofs = left | (((s32)(s16)obj->unk16 - 6) << 16);
    *(vu32 *)REG_ADDR_WININ = 0x3F3B3F3F;
    *(vu32 *)REG_ADDR_WIN0H = 0x7FF07FF0;
    *(vu32 *)REG_ADDR_WIN0V = (*(vu16 *)&gUnk_0200001A + 0x99) | ((*(vu16 *)&gUnk_0200001A + 0x8E) << 8)
        | (((*(vu16 *)&gUnk_0200001A + 0x99) | ((*(vu16 *)&gUnk_0200001A + 0x8E) << 8)) << 16);
}

/* Slides the voice-message panel up 3 units a frame until it reaches the BG2 scroll (gUnk_0200001A,
 * the RAM copy of REG_BG2VOFS) minus 0xF. Then it starts the message and hands the object to child_slide_to_bg2. */
void voice_message_step(struct Obj *obj)
{
    struct Obj *child = obj->unkC;

    child->unk16 -= 3;
    if (*(vu16 *)&gUnk_0200001A - 0xF > (s16)child->unk16)
    {
        child->unk16 = *(vu16 *)&gUnk_0200001A - 0xF;
        start_voice_message((struct Owner *)obj);
        obj->unk4 = child_slide_to_bg2;
    }
}

/* Timer window step: while a voice message is playing (world flags0B bit 6) it hands the frame to
 * voice_message_step. Otherwise it counts down the hold time in unk16; once that has run out and unk18
 * is 0, it slides the window's offset (unk12) by 0x40 a frame. */
void scroll_text_step(struct Obj *obj)
{
    if (gWorld->flags0B.byte & 0x40)
    {
        voice_message_step(obj);
    }
    else
    {
        u16 holdLeft = obj->unk16;

        if ((s16)obj->unk16 > 0)
        {
            obj->unk16 = holdLeft - 1;
        }
        else if ((s16)obj->unk18 == 0)
        {
            obj->unk12 += 0x40;
        }
    }
}

/* Starts the timer's status panel if no timer task exists yet: the task (gWorld->timerObj) scrolls the
   timer text, and a raster line at line 0x86 runs timer_window_setup and loads the window's WININ shadow. */
void start_timer_display(void)
{
    struct Obj *timerTask;
    struct Obj *windowLine;

    if (gWorld->timerObj == 0)
    {
        timerTask = (struct Obj *)task_create_list_4c((void *)(u32)scroll_text_step, (void *)0);
        gWorld->timerObj = timerTask;
        gWorld->flags0B.bits.bit6 = 1;
        windowLine = raster_line_add(timer_window_setup, 0x86, update_voice_message);
        gWorld->timerObj->unkC = windowLine;
        windowLine->unk16 = gUnk_0200001A;
        {
            register vu16 *win asm("r1") = (vu16 *)&gUnk_02000048;
            *win = 0x3F3F;
            win++;
            *win = 0x3F3B;
        }
    }
}

static inline void release_slot4_pair(void)
{
    release_tile_slot(gWorld->slot4, 0);
    release_tile_slot(gWorld->slot4, 1);
}

/* Shows a text line centred on the screen in the frame of slot 4: clears the slot pair, sets up the
   frame's rectangle, then draws the text centred on x = 0x60. */
void show_slot4_text_centered(void *text)
{
    s32 width;
    void *window;

    release_slot4_pair();
    set_tile_slot(gWorld->slot4, 0, 0, 0, 0, 0xE, 3);
    draw_slot_frame(gWorld->slot4, 1, 0, 1);
    width = measure_text(3, text, 0);
    window = gWorld->slot4;
    draw_slot_text(window, 0, 0x60 - width, 6, text, 0x91);
}

/* Frees tile slots 0 and 1 of the world's slot-4 window (the text frame). */
void release_slot4_tiles(void)
{
    release_tile_slot(gWorld->slot4, 0);
    release_tile_slot(gWorld->slot4, 1);
}

/* Shows a text line at the left of the screen in the frame of slot 4: clears the slot pair, sets up the
   frame's rectangle, then draws the text at x = 7, y = 6. */
void show_slot4_text_left(void *text)
{
    release_slot4_tiles();
    set_tile_slot(gWorld->slot4, 0, 0, 0xD, 0, 0x12, 3);
    draw_slot_frame(gWorld->slot4, 1, 0, 0);
    draw_slot_text(gWorld->slot4, 0, 7, 6, text, 0x91);
}

/* Uploads the OBJ tile frame of block `block` that the animation countdown shows now: the block's first
   8 tiles while the countdown is above ANIM_SECOND_HALF, the other 8 while it is 1..0x12 (see
   tile_upload_step). Does nothing at 0 and at ANIM_SECOND_HALF. */
void upload_obj_tiles(u32 block)
{
    u16 blockIdx = block;
    u8 countdown = gWorld->uploadState;

    if (countdown > ANIM_SECOND_HALF)
    {
        dma_copy_or_queue(gWorkBuf + ((blockIdx << 9) + ANIM_TILES_SRC), (void *)ANIM_TILES_VRAM, ANIM_FRAME_BYTES, 0x20, 0);
    }
    else if ((u8)(countdown - 1) <= 0x11)
    {
        dma_copy_or_queue(gWorkBuf + ((((blockIdx << 4) + 8) << 5) + ANIM_TILES_SRC), (void *)ANIM_TILES_VRAM, ANIM_FRAME_BYTES, 0x20, 0);
    }
}

/* Queues the upload of the gMapTable entry named by index10 of gGlyphIndexTable into gWorkBuf + 0x4E70, then
 * clears the world's upload state. */
void queue_obj_upload_entry(void)
{
    u16 idx = gGlyphIndexTable.index10;
    u32 *entry = gMapTable + idx;
    u8 *text = (u8 *)gMapTable + *entry;

    queue_display_entry(0, text, gWorkBuf + 0x4E70, -1, 0, 0);
    gWorld->uploadState = 0;
}

/* Releases the world's marker object if it has one: clears its unk80 field, frees it with obj_release
   and clears gWorld->markerObj. Does nothing when there is no marker. */
void release_marker_object(void)
{
    struct Obj *marker = (struct Obj *)gWorld->obj278;

    if (marker != 0)
    {
        marker->unk80 = 0;
        obj_release((struct PoolObj *)marker);
        gWorld->obj278 = 0;
    }
}

/* Releases the sprite attached to obj (obj->unk8): clears its bit 4 (flags79) and, if it still has
 * a motion pending in unk80, waits while motion_step is running. Once that is done, obj's state
 * (unk4) is cleared. */
void release_sprite_state(struct Obj *obj)
{
    struct Obj *sprite = (struct Obj *)obj->unk8;

    ((struct Flags79 *)&sprite->unk79)->bit4 = 0;
    if (sprite->unk80 != 0)
    {
        if (motion_step((struct MotionObj *)sprite) == 0)
        {
            return;
        }
    }
    obj->unk4 = 0;
}

/* Puts the target cursor (sprite 0x7001) on the active figure: 4 px left of its x and 0x18 above its
 * height, with obj passed on as the placement argument. */
void place_at_active(struct Obj *obj)
{
    struct Obj *active = (struct Obj *)gWorld->active;

    place_world_object(active->unk40 / 0x100 - 4, active->unk44 / 0x100, active->unkE0 / 0x100 + 0x18, (s32)obj, 0x7001);
}

/* Moves the world's marker to (x, y, z), given in whole pixels. Each axis is stored in 8.8 fixed point
 * in both of the marker's position copies (the 0x10.. and the 0x84.. fields). */
void set_marker_position(s32 x, s32 y, s32 z)
{
    struct MarkerPos *marker = (struct MarkerPos *)((struct Obj *)gWorld->obj278);

    marker->unk84 = x << 8;
    marker->unk10 = x << 8;
    marker->unk88 = y << 8;
    marker->unk14 = y << 8;
    marker->unk8C = z << 8;
    marker->unk18 = z << 8;
}

/* Returns x moved right by 4 for each hex digit of value (at least one digit), i.e. where a
 * right-aligned number with that many digits ends. */
s32 number_right_edge(u32 value, s32 x)
{
    s32 width = 0;

    do
    {
        value >>= 4;
        width += 4;
    } while (value != 0);
    return x + width;
}

/* Draws `value` as hex digits: one OAM sprite per digit, 8 px apart, going left from x, each using the
   tile pair from 0xC0 and palette 12. With `right` set, x first moves to the number's right edge
   (number_right_edge). Writes the OAM entries at gSys.oamPtr and advances it. */
void draw_digits_c0_p12(u32 value, u32 x, s32 y, s32 right)
{
    u16 *oam;

    if (right != 0)
    {
        x = number_right_edge(value, x);
    }
    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (value & 0xF) * 2 + 0xC0;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | 0xC000;
        oam += 4;
        value >>= 4;
    } while (value != 0);
    gSys.oamCur = oam;
}

/* Draws `digits` as hex digits: one OAM sprite per digit, 8 px apart, going left from x, each using the
 * tile pair from 0x49 and palette 12. With `rightAlign` set, x first moves to the number's right edge
 * (number_right_edge). Writes the OAM entries at gSys.oamPtr and advances it. */
void draw_digits_49_p12(u32 digits, u32 x, s32 y, s32 rightAlign)
{
    s16 *oam;

    if (rightAlign != 0)
    {
        x = number_right_edge(digits, x);
    }
    y &= 0xFF;
    oam = (s16 *)gSys.oamCur;
    do
    {
        s32 tile = (digits & 0xF) * 2 + 0x49;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | 0xC000;
        oam += 4;
        digits >>= 4;
    } while (digits != 0);
    gSys.oamCur = (u16 *)oam;
}

/* Draws `value` as hex digits: one OAM sprite per digit, 8 px apart, going left from x, each using the
   tile pair from 0xC0 and palette 11. With `right` set, x first moves to the number's right edge
   (number_right_edge). Writes the OAM entries at gSys.oamPtr and advances it. */
void draw_digits_c0_p11(u32 value, u32 x, s32 y, s32 right)
{
    u16 *oam;

    if (right != 0)
    {
        x = number_right_edge(value, x);
    }
    y &= 0xFF;
    oam = gSys.oamCur;
    do
    {
        s32 tile = (value & 0xF) * 2 + 0xC0;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | 0xB000;
        oam += 4;
        value >>= 4;
    } while (value != 0);
    gSys.oamCur = oam;
}

/* Draws `value` as hex digits: one OAM sprite per digit, 8 px apart, going left from x, each using the
   tile pair from 0x49 and palette 11. With `right` set, x first moves to the number's right edge
   (number_right_edge). Writes the OAM entries at gSys.oamPtr and advances it. */
void draw_digits_49_p11(u32 value, u32 x, s32 y, s32 right)
{
    s16 *oam;

    if (right != 0)
    {
        x = number_right_edge(value, x);
    }
    y &= 0xFF;
    oam = (s16 *)gSys.oamCur;
    do
    {
        s32 tile = (value & 0xF) * 2 + 0x49;

        x = (x - 8) & 0x1FF;
        oam[0] = y | 0x8000;
        oam[1] = x;
        oam[2] = tile | 0xB000;
        oam += 4;
        value >>= 4;
    } while (value != 0);
    gSys.oamCur = (u16 *)oam;
}

/* Sets the world's mode bits to 0xA0, busy-waits until the status object pointer is set,
 * then starts its motion with the active object's position (unk40/unk44) and the 0x3000/0x3800 speeds. */
u32 status_anim_wait(void)
{
    struct BattleObj *held = ((struct WorldView *)gWorld)->held[0];

    gWorld->affine.byte = (gWorld->affine.byte & 0x1F) | 0xA0;
    while (held == NULL)
    {
    }
    return (u32)obj_motion_start(held, ((struct Obj *)gWorld->active)->unk40, ((struct Obj *)gWorld->active)->unk44, 0x3000, 0x3800);
}

/* Takes the object out of the status slot (slots[statusObj->unk10]), keeps it in held[0] and
   starts its jump to a point left of and above the active object (32 and 8 px in 8.8 fixed point).
   status_anim_wait then sends it on to the active object. */
u32 status_anim_start(void)
{
    struct WorldView *world = (struct WorldView *)gWorld;
    s32 offset = (s16)world->statusObj->unk10 * sizeof(struct BattleObj *);
    struct BattleObj **entry = world->slots;
    struct BattleObj *obj, *empty;
    struct Obj *active;
    s32 targetY;

    entry = (struct BattleObj **)((u8 *)entry + offset);
    obj = *entry;
    active = (struct Obj *)world->active;
    targetY = active->unk44 - 0x800;
    empty = 0;
    world->held[0] = obj;
    *entry = empty;
    return (u32)obj_motion_start(obj, active->unk40 - 0x2000, targetY, 0, 0x3800);
}

/* Sets the status display's word (unk18 of gWorld->statusObj) to 0x241. */
void set_status_word(void)
{
    ((struct Obj *)gWorld->statusObj)->unk18 = 0x241;
}

/* Per-frame state while the status display waits for its slot object: updates the slots, then once the
   object in the status slot has no pending work (unk4C == 0) clears the top three mode bits and switches
   the owner to status_slots_update for good. */
void status_wait_slot(struct Obj *owner)
{
    struct BattleObj *statusSlot;

    status_slots_update((struct Owner *)owner);
    statusSlot = gWorld->table2FC[((s16)((struct Obj *)gWorld->statusObj)->unk10)];
    if (statusSlot->owner == 0)
    {
        gWorld->affine.byte &= 0x1F;
        owner->unk4 = status_slots_update;
    }
}

/* Sets the status display's entry (gWorld->statusObj) to value, dst and flag. The first call creates
 * the status object and sets up its slots; later calls update the entry and restart its countdown. */
s32 set_status_entry(u32 value, struct Obj *dst, u32 flag)
{
    struct Obj *obj;

    obj = (struct Obj *)gWorld->statusObj;
    if (obj == 0)
    {
        obj = (struct Obj *)task_create_list_4c(0, 0);
        gWorld->statusObj = obj;
        obj->unk12 = value;
        obj->unk14 = flag;
        obj->unkC = dst;
        obj->unk18 = 0;
        status_slots_setup((struct StatusTask *)obj);
    }
    else
    {
        obj->unk12 = value;
        obj->unk14 = flag;
        obj->unkC = dst;
        obj->unk4 = countdown_world_counter;
    }
}

/* A and B press: each calls figure_select_action with slot 0 when fig1's unkEC is the matching
   no-slot value (-1 for A, -2 for B), otherwise with slot 1. */
void hero_select_input(void)
{
    if (gSys.keys[1].pressed & A_BUTTON)
    {
        if (((struct Fig *)gWorld->fig[0])->unkEC == -1)
        {
            figure_select_action(0);
        }
        else
        {
            figure_select_action(1);
        }
    }
    if (gSys.keys[1].pressed & B_BUTTON)
    {
        if (((struct Fig *)gWorld->fig[0])->unkEC == -2)
        {
            figure_select_action(0);
        }
        else
        {
            figure_select_action(1);
        }
    }
}

/* Raster-line handler (added with raster_line_add): once the sprite link in obj->unk8 is idle, clears
 * the handler (obj->unk4). Either way it restores BG2 and BG3 vertical offsets from their RAM copies. */
void bg_restore_after_sprite(struct Obj *obj)
{
    if (((struct Obj *)obj->unk8)->unk4 == 0)
    {
        obj->unk4 = 0;
    }
    REG_BG2VOFS = gUnk_0200001A;
    REG_BG3VOFS = gUnk_0200001E;
}

/* Slides the BG layers in: each frame obj->unk14 (the slide offset) grows by 3 until it reaches 0x18.
 * Then the slot-4 pair is released and bg_slide_offset_callback takes over. Both BG vertical offsets are
 * the scroll copies gUnk_0200001A / gUnk_0200001E (the REG_BG2VOFS / REG_BG3VOFS shadows) plus the slide. */
void bg_slide_in(struct Obj *obj)
{
    s32 offset = obj->unk14 + 3;

    obj->unk14 = offset;
    if ((s16)offset > 0x18)
    {
        obj->unk14 = 0x18;
        release_slot4_pair();
        obj->unkC = (struct Obj *)bg_slide_offset_callback;
    }
    REG_BG2VOFS = *(vu16 *)&gUnk_0200001A + obj->unk14;
    REG_BG3VOFS = *(vu16 *)&gUnk_0200001E + obj->unk14;
}

/* Slides the voice-message panel's child 3 units a frame toward the BG2 scroll (gUnk_0200001A, the RAM
 * copy of REG_BG2VOFS). Once it passes that value it is set there, and obj hands back to scroll_text_step. */
void child_slide_to_bg2(struct Obj *obj)
{
    struct Obj *child = obj->unkC;

    child->unk16 += 3;
    if ((s16)child->unk16 > *(vu16 *)&gUnk_0200001A)
    {
        child->unk16 = *(vu16 *)&gUnk_0200001A;
        obj->unk4 = scroll_text_step;
    }
}

/* Status display countdown: each frame takes 0x400 off gWorld->counter314. While it is still above zero the
   status slots are updated; when it runs out it is reset, the status slots are set up again and updated. */
void countdown_world_counter(struct Obj *obj)
{
    s16 *counter = (s16 *)&gWorld->counter314;

    if ((*counter -= 0x400) > 0)
    {
        status_slots_update((struct Owner *)obj);
    }
    else
    {
        *counter = 0;
        status_slots_setup((struct StatusTask *)obj);
        status_slots_update((struct Owner *)obj);
    }
}

/* Scrolls BG2 and BG3 vertically: each RAM scroll copy plus the object's slide (unk14). Then clears the object's handler (unk4). */
void bg_slide_offset_callback(struct Obj *obj)
{
    REG_BG2VOFS = *(vu16 *)&gUnk_0200001A + obj->unk14;
    REG_BG3VOFS = *(vu16 *)&gUnk_0200001E + obj->unk14;
    obj->unk4 = 0;
}
