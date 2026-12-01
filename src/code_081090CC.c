#include "global.h"

struct AnimPose
{
    u8 filler0[0x12];
    u8 flags;
    u8 filler13[0x16 - 0x13];
    u16 unk16;
    u8 filler18[0x1E - 0x18];
    u8 unk1E;
    u8 filler1F[0x21 - 0x1F];
    u8 kind21;
};

struct AnimPic
{
    struct AnimPose *sprite;
    u8 filler4[4];
    struct AnimPose *pose;
};

struct World
{
    u8 filler0[0x0B];
    u8 flags0B;
    u8 filler0C[0x7C - 0x0C];
    u8 *active;
    struct AnimObj *fig80[2];
    u8 filler88[0x2C1 - 0x88];
    u8 flags2C1;
};

struct AnimObj
{
    u8 filler0[8];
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
    u8 filler0EE[0xF0 - 0xEE];
    u8 *part;
    u8 filler0F4[0x10A - 0xF4];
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
};


struct AnimMode120
{
    u8 low3 : 3;
    u8 mode : 3;
    u8 rest : 2;
};

struct AnimMode120Wide
{
    u16 low6 : 6;
    u16 mode : 3;
    u16 rest : 7;
};

struct AnimMode121Low
{
    u8 low1 : 1;
    u8 mode : 3;
    u8 rest : 4;
};

struct AnimMode121
{
    u8 low4 : 4;
    u8 mid : 3;
    u8 top : 1;
};

struct AnimFlags
{
    u8 low2 : 2;
    u8 mode : 3;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

struct AnimTask
{
    u8 filler0[4];
    void (*state)(struct AnimTask *);
    struct AnimObj *obj;
    u8 filler0C[0x10 - 0x0C];
    u16 timer;
};

/* AnimObj.bits: the battle statuses a figure has (see code_08108AC8.c). */
enum AnimStatusBits
{
    ANIM_STATUS_BIT1 = 0x0001,     /* bits 0-1: one of two exclusive statuses (anim_bit1_chance) */
    ANIM_STATUS_BIT2 = 0x0002,     /* (anim_bit2_chance) */
    ANIM_STATUS_MOTION_A = 0x000C, /* 4: raised, 8: lowered, by factor10A (anim_set_motion_a) */
    ANIM_STATUS_MOTION_B = 0x0030, /* 0x10: raised, 0x20: lowered, by factor10C (anim_set_motion_b) */
    ANIM_STATUS_MOTION_C = 0x00C0, /* 0x40: raised, 0x80: lowered, by factor11C (anim_set_motion_c) */
    ANIM_STATUS_BIT100 = 0x0100,   /* 0x100 and 0x200 exclude each other */
    ANIM_STATUS_BIT200 = 0x0200,
    ANIM_STATUS_BIT400 = 0x0400,   /* 0x400 and 0x800 cancel each other out (anim_bit400_step) */
    ANIM_STATUS_BIT800 = 0x0800,   /* (anim_chance_start) */
    ANIM_STATUS_BIT1000 = 0x1000,  /* bits 12-15: rolled by anim_roll_bit* */
    ANIM_STATUS_BIT2000 = 0x2000,
    ANIM_STATUS_BIT4000 = 0x4000,
    ANIM_STATUS_BIT8000 = 0x8000
};

void set_slot_value(u32 id, s32 value);
void *find_lowest_order_pose(u8 *pic);
void sprite_set_action(void *obj, u32 action, u32 arg, u32 extra);
extern struct World *gWorld;
extern u8 *gParty;
void sound_stop_song(u32 song);
extern s8 gPoseKindPct[];
extern s8 gPoseChancePct[];
u32 mt19937_next(void);
s32 rand_below(s32 range, u32 seed);
void ensure_code_entry(u32 key);
u8 is_state_busy(void);
struct AnimTask *task_create_list_40(void (*entry)(struct AnimTask *));
void state_hero_marker_end_quiet(struct AnimTask *owner);
void state_hero_marker_begin(struct AnimTask *owner);
void state_figure_end(struct AnimTask *owner);
void state_figure_limit(struct AnimTask *owner);
void state_wait_ready(struct AnimTask *owner);
void task_wait_control(struct AnimTask *owner);
s32 anim_bit1_chance(struct AnimObj *obj, s32 value);
s32 anim_bit2_chance(struct AnimObj *obj, s32 value);
s32 anim_bit100_step(struct AnimObj *obj, s32 value);
s32 anim_bit200_step(struct AnimObj *obj, s32 value);
s32 anim_bit400_step(struct AnimObj *obj, s32 value);
s32 anim_chance_start(struct AnimObj *obj, s32 value);
s32 anim_set_motion_a(struct AnimObj *obj, u16 value, s32 extra);
s32 anim_set_motion_b(struct AnimObj *obj, u16 value, s32 extra);
s32 anim_set_motion_c(struct AnimObj *obj, u16 value, s32 extra);
s32 anim_roll_bit1000(struct AnimObj *obj, s32 chance);
s32 anim_roll_bit2000(struct AnimObj *obj, s32 chance);
s32 anim_roll_bit4000(struct AnimObj *obj, s32 chance);
s32 anim_roll_bit8000(struct AnimObj *obj, s32 chance);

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
            obj->lowestPose = find_lowest_order_pose((u8 *)obj + 8);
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
            obj->lowestPose = find_lowest_order_pose((u8 *)obj + 8);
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
        obj->lowestPose = find_lowest_order_pose((u8 *)obj + 8);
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
                struct AnimTask *task = task_create_list_40(state_hero_marker_begin);

                task->obj = obj;
                ((struct AnimFlags *)&obj->flags)->bit5 = 1;
            }
        }
        else
        {
            sprite_set_action(&obj->pic, -1, -1, 0);
        }
    }
}
