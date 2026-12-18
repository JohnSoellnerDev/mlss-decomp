/* Resolves contacts between partner heroes and the hits, marker damage and effects that follow. */

#include "global.h"
#include "struct/world.h"
#include "struct/action_obj.h"
#include "struct/action_part.h"
#include "struct/anim_obj.h"
#include "actor/actor_candidates.h"
#include "battle/partner_contact.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "script/slot_values.h"
#include "system/agb_main.h"
#include "gfx/sprite_objects.h"
#include "text/text_window.h"
#include "system/mt19937.h"
#include "system/interwork_glue.h"

extern struct World *gWorld;

struct Obj
{
    u8 filler0[4];
    void *unk4;
    struct Obj *unk8;
    struct Obj *unkC;
    s16 unk10;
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
};

struct Flags0B
{
    u8 low6 : 6;
    u8 bit6 : 1;
    u8 high : 1;
};

struct PartnerState
{
    u8 filler0[0x7E];
    u8 unk7E;
    u8 filler7F[0xE4 - 0x7F];
    u8 *unkE4;
    u8 fillerE8[0xEC - 0xE8];
    s16 unkEC;
    u8 fillerEE[2];
    struct ActionDrops *action;
    u8 fillerF4;
    s8 level;
    s16 unkF6;
    s16 unkF8;
    u8 filler0FA[0x104 - 0xFA];
    s16 unk104;
    u8 filler106[0x108 - 0x106];
    s16 strength;
    u16 unk10A;
    u16 unk10C;
    u8 filler10E[0x111 - 0x10E];
    u8 unk111;
    u8 filler112[0x11E - 0x112];
    u16 unk11E;
    u8 unk120;
    u8 filler121;
    s16 rewardFlags;
    u16 unk124;   /* 8.8 scale for the next hit dealt, then cleared */
    u8 filler126[0x12B - 0x126];
    u8 unk12B;
};

struct ObjAux
{
    u8 filler0[8];
    u8 unk8;
    u8 filler9[3];
    u16 unkC;
};

struct PartnerObj
{
    u8 filler0[0x10];
    s32 unk10;
    s32 unk14;
    s32 unk18;
    u8 filler1C[0x28 - 0x1C];
    struct PartnerState *unk28;
    u8 filler2C[4];
    void *unk30;
    u8 filler34[0x4C - 0x34];
    void *unk4C;
    u8 filler50[4];
    void *unk54;
    void (*unk58)(void *, void *, u32);
    u8 filler5C[0x6C - 0x5C];
    struct ObjAux *unk6C;
    u8 filler70[0x76 - 0x70];
    u8 unk76;
    u8 unk77;
    u8 filler78[0xB2 - 0x78];
    u16 unkB2;
    struct PartnerObj *unkB4;
    u16 unkB8;
    u16 unkBA;
    u16 unkBC;
    u16 unkBE;
    u16 unkC0;
    u8 unkC2;
    u8 fillerC3[0xC8 - 0xC3];
    u16 unkC8;
    u16 unkCA;
    u8 unkCC : 7;
    u8 unkCC_7 : 1;
};

struct Actor;
void body_set_pose(u32 art, struct Actor *body, s32 x, s32 y);
/* The same flags (gWorld byte 0x2C1) reached as a field of the world itself */
struct WorldContact
{
    u8 filler0[0x2C1];
    u8 b0 : 1;
    u8 stage : 1;
    u8 running : 1;
    u8 rest : 5;
    u8 filler2C2[0x2D6 - 0x2C2];
    u16 unk2D6;
};

/* The two possible rewards of an action entry: each halfword holds a 5-bit weight and an 11-bit
   item id. */
struct ActionDrops
{
    u8 filler0[0x1E];
    u8 modifiers;
    u8 filler1F[0x28 - 0x1F];
    u16 weight0 : 5;
    u16 item0 : 11;
    u16 weight1 : 5;
    u16 item1 : 11;
};

/* A partner's strength (s16 at +0x108) as 8.8 fixed point. */
static inline s32 strength_8_8(struct PartnerState *p)
{
    return p->strength << 8;
}

/* Resolve a contact between partners, including any reward and the strength
   and position of the resulting effect. */
s32 resolve_contact_action(struct PartnerObj *actor, struct PartnerObj *target, s32 a2, s32 a3, s32 flags)
{
    struct BounceFields
    {
        u8 pad[0xAC];
        u32 bounce : 16;
        u32 speed : 16;
        u32 padB0 : 16;
        u32 accel : 16;
    };
    struct MoodField
    {
        u8 pad[0xC8];
        u32 mood : 16;
    };
    struct PartnerState *aPart;
    struct PartnerState *tPart;
    s32 scale;
    s32 effect;
    s32 mode;
    s32 roll;
    struct PartnerObj *own;
    void *data;
    s32 code;
    s32 val;
    s32 power;
    s32 kind;
    s32 cap;
    s32 x;
    s32 z;
    s32 factor;

    aPart = actor->unk28;
    tPart = target->unk28;
    gWorld->flags2C1.bits.running = 0;
    if ((tPart->unk7E & 6) != 2 && (tPart->unk7E & 6) != 4)
    {
        return -1;
    }
    if (*(u32 *)((u8 *)target + 8) == 0)
    {
        target = (struct PartnerObj *)((u8 *)target->unk28 + 8);
    }
    gWorld->flags2C1.bits.stage = ((u32)flags >> 19) & 1;
    power = -1;
    scale = 0x100;
    effect = 0;
    if ((((u8 *)target)[0x76] & 6) == 4)
    {
        struct ObjAux *link = target->unk6C;

        if (link != 0 && (flags & 6) == 0 && (((u8 *)link)[9] & 0x80) == 0)
        {
            return 2;
        }
    }
    own = (struct PartnerObj *)((u8 *)tPart + 8);
    if (own != target || (tPart->unk7E & 6) != 4)
    {
        goto strength;
    }

    if ((flags & 0x1000) == 0)
    {
        if ((flags & 0x2000) != 0)
            kind = 1;
        else
            kind = 2;
    }
    else
    {
        kind = 0;
    }
    code = state_bits((struct PartObj *)tPart, kind);
    if (code != 1)
    {
        goto l_e68a;
    }
    if ((flags & 6) == 0)
    {
        if (actor->unk28->unk12B == 2 || (flags & 0x10000) != 0)
        {
            goto l_e5fc;
        }
        apply_partner_effect(target, actor, rand_below(3, mt19937_next()) + 1, 2, actor->unk10 / 256,
                             actor->unk18 / 256, flags & 0x10000);
    }
    goto l_e604;

l_e5fc:
    scale = 0x200;
    code = 0;
l_e604:
    if (code != 1)
    {
        goto l_e68a;
    }
    if ((flags & 6) != 2 && (flags & 6) != 4)
    {
        goto l_e68a;
    }
    if ((flags & 0x18) != 0x10 && (flags & 0x20000) == 0)
    {
        goto l_e62a;
    }
    code = 0;
    goto l_e68a;

l_e62a:
    if ((flags & 0x40000) != 0)
    {
        target->unk4C = (void *)candidates_countdown_then_state;
    }
    body_set_pose(6, (struct Actor *)actor, -0x20, -0x18);
    if (((flags >> 8) & 0xF) == 1)
    {
        ((struct BounceFields *)target)->bounce = 5;
        ((struct BounceFields *)target)->speed = 0x166;
        ((struct BounceFields *)target)->accel = 0xFE9A;
    }
    else
    {
        ((struct BounceFields *)target)->bounce = 2;
        ((struct BounceFields *)target)->speed = 0x100;
        ((struct BounceFields *)target)->accel = 0xFF00;
    }
    code |= 4;

l_e68a:
    if (code == 2)
    {
        gWorld->flags2C1.bits.running = 1;
        power = 1;
        code = 0;
    }
    if (code > 0)
    {
        gWorld->flags2C1.bits.running = 0;
        return (code == 1) ? 1 : 2;
    }

strength:
    data = tPart->action;
    mode = 0;
    if (power > 0)
    {
        goto l_e9ea;
    }
    if ((flags & 0x18) == 0x10)
    {
        effect = 0;
    }
    else if ((flags & 0x18) == 8)
    {
        effect = (flags >> 8) & 0xF;
    }
    else
    {
        u8 n = (flags >> 8) & 0xF;

        if (n == 1)
        {
            effect = 0;
        }
        else if (n == 0)
        {
            effect = 1;
        }
    }

    switch (flags & 0x3F00000)
    {
    case 0x2000000:
        if ((target->unk28->rewardFlags & 0x180) == 0)
        {
            struct ActionDrops *drops = data;

            if (drops->weight0 <= (s32)rand_below(drops->weight0 + drops->weight1, mt19937_next()))
            {
                target->unk28->rewardFlags = (target->unk28->rewardFlags & ~0x180) | 0x100;
                apply_slot_reward(drops->item0, 1);
            }
            else
            {
                target->unk28->rewardFlags = (target->unk28->rewardFlags & ~0x180) | 0x80;
                apply_slot_reward(drops->item1, 1);
            }
        }
        break;
    case 0x100000:
        ((struct MoodField *)actor)->mood = 1;
        break;
    case 0x200000:
        ((struct MoodField *)actor)->mood = 2;
        break;
    case 0x400000:
        ((struct MoodField *)actor)->mood = 8;
        break;
    case 0x800000:
        ((struct MoodField *)actor)->mood = 0x20;
        break;
    case 0x1000000:
        ((struct MoodField *)actor)->mood = 0x100;
        break;
    }

    if (((flags & 0x4000) != 0 && (((struct ActionDrops *)data)->modifiers & 0xC0) == 0x40)
        || ((flags & 0x8000) != 0 && (((struct ActionDrops *)data)->modifiers & 0x30) == 0x10))
    {
        mode = 2;
    }
    else if (((flags & 0x4000) != 0 && (((struct ActionDrops *)data)->modifiers & 0xC0) == 0x80)
             || ((flags & 0x8000) != 0 && (((struct ActionDrops *)data)->modifiers & 0x30) == 0x20))
    {
        mode = 3;
    }
    else if ((flags & 0x18) == 0 && effect == 0)
    {
        roll = rand_below(0x64, mt19937_next());
        kind = aPart->strength;
        if (aPart->unk12B == 7)
        {
            power = kind * 0x133;
        }
        else
        {
            power = kind << 8;
        }
        {
            s32 targetLevel;
            s32 targetStrength;
            s32 actorStrength;
            s32 range;
            s32 q;

            val = aPart->level << 8;
            targetLevel = tPart->level << 8;
            data = &tPart->strength;
            targetStrength = *(s16 *)data << 8;
            actorStrength = strength_8_8(aPart);
            if (targetLevel == 0x6300)
            {
                cap = 0;
                goto l_e99e;
            }
            range = targetLevel * 25;
            code = range / 256;
            if (val <= code + targetLevel + 1 && val >= targetLevel - code - 1)
            {
                q = actorStrength * 0xA00 / targetStrength;
                if (q < 0)
                {
                    q += 0xFF;
                }
                q >>= 8;
                if (q <= 5)
                {
                    q = 6;
                }
                if (q > 16)
                {
                    q = 0xF;
                }
            }
            else
            {
                range = targetLevel / 4;
                if (val <= range + targetLevel + 2 && val >= targetLevel - range - 2)
                {
                    q = actorStrength * 0xC00 / targetStrength;
                    if (q < 0)
                    {
                        q += 0xFF;
                    }
                    q >>= 8;
                    if (q <= 9)
                    {
                        q = 10;
                    }
                    if (q > 20)
                    {
                        q = 0x14;
                    }
                }
                else
                {
                    q = actorStrength * 0x600 / targetStrength;
                    if (q < 0)
                    {
                        q += 0xFF;
                    }
                    q >>= 8;
                    if (q <= 3)
                    {
                        q = 4;
                    }
                    if (q > 10)
                    {
                        q = 10;
                    }
                }
            }
            cap = q;
            if (power != actorStrength)
            {
                cap += 0xF;
                if (cap > 0x19)
                {
                    cap = 0x19;
                }
            }
        }

    l_e99e:
        if ((u32)roll < (u32)cap)
        {
            effect = 2;
            flags = (flags & 0xFFFFFCFF) | (effect << 8);
            mode = 1;
        }
    }

    factor = action_factor((struct ActionObj *)actor, (struct ActionObj *)target, flags);
    {
        s32 t = factor * scale;

        if (t < 0)
        {
            t += 0xFF;
        }
        power = t >> 8;
    }
    switch (mode)
    {
    case 2:
        power <<= 1;
        break;
    case 3:
        power = -power;
        break;
    }

l_e9ea:
    if ((flags & 0x4000000) != 0)
    {
        x = target->unk10 / 256 + (s8)((u8 *)target)[0xC3];
        z = target->unk18 / 256 + (s8)((u8 *)target)[0xC5];
    }
    else
    {
        x = target->unk10 / 256 + (s8)((u8 *)target)[0xC3];
        z = 0;
    }
    apply_partner_effect(actor, target, power, effect, x, z, mode);

    if ((flags & 0x18) == 0 && effect != 1)
    {
        kind = aPart->unk12B;
        if ((kind == 4 && (flags & 6) == 0) || (kind == 5 && (flags & 6) == 2)
            || (kind == 6 && (flags &= 6) == 4))
        {
            ((struct WorldContact *)gWorld)->unk2D6 = target->unkBA;
        }
    }

    if ((tPart->unk111 & 2) == 0 && tPart->unkF6 == 0)
    {
        obj_stop((struct Actor *)own);
        tPart->unk11E = 0;
        return -1;
    }
    return 0;
}

// Hits `partner` (only while its state bits 1-2 say 2 or 4) with an amount worked out like damage:
// obj's power (aux +0xC) * 0x66 scaled by obj's state +0x10A, minus partner's +0x104 * 0x33 scaled
// by partner's +0x10C, all / 256, at least 1. `mode` picks the effect kind (1 -> 1, 3 -> 2 and turns
// partner +0xB2 by 0x400). Afterwards a partner whose +0xF6 is 0 (and bit 1 of +0x111 clear) is
// stopped; otherwise obj's aux flag 0x80 copies +0x54 to +0x4C, partner's +0x30 object is released
// and partner's +0x58 callback runs. Always returns 1.
u32 partner_link_update(struct PartnerObj *obj, struct PartnerObj *partner, u32 mode)
{
    s32 amount;
    s32 t;
    s32 effect;
    s32 remaining;
    s32 power;
    s32 powerScale;
    s32 resist;
    s32 resistScale;

    switch (partner->unk28->unk7E & 6)
    {
    case 2:
    case 4:
        break;
    default:
        return 1;
    }
    power = obj->unk6C->unkC;
    powerScale = obj->unk28->unk10A;
    resist = partner->unk28->unk104;
    resistScale = partner->unk28->unk10C;
    amount = power * 0x66;
    amount = (amount * powerScale) / 0x100;
    t = resist * 0x33;
    amount -= (t * resistScale) / 0x100;
    t = amount;
    if (amount < 0)
        t += 0xFF;
    amount = t >> 8;
    if (amount <= 0)
        amount = 1;
    effect = 0;
    if (mode == 2)
    {
        partner->unkB2 = effect;
    }
    else if (mode == 1)
    {
        partner->unkB2 = effect;
        effect = 1;
    }
    else if (mode == 3)
    {
        partner->unkB2 += 0x400;
        effect = 2;
    }
    else
    {
        partner->unkB2 = effect;
    }
    apply_partner_effect(obj, partner, amount, effect, partner->unk10 / 0x100, partner->unk18 / 0x100, 0);
    if ((partner->unk28->unk111 & 2) == 0)
    {
        remaining = partner->unk28->unkF6;
        if (remaining == 0)
        {
            obj_stop((struct Actor *)partner);
            partner->unk28->unk11E = remaining;
            return 1;
        }
    }
    if (obj->unk6C != 0 && (obj->unk6C->unk8 & 0x80) != 0 && obj->unk54 != 0)
        obj->unk4C = obj->unk54;
    if (partner->unk30 != 0)
        obj_release(partner->unk30);
    if (partner->unk58 != 0)
        partner->unk58(partner, obj, 0);
    return 1;
}

/*
 * Takes a random step off the partner's remaining count (unkF6, clamped at zero): 2-6 when
 * unk120's low bits are set, else 4-12, doubled while the world's flags0D bit 0 is set. At zero
 * the object stops (unless unk111 bit 1 holds it). Then it sets the step and the display offsets
 * from its position. A negative unkEC takes the figure path: it sets the sprite code, sets the
 * world's figure mode once the count is used up, and plays a sound.
 */
u32 hero_random_offset(struct PartnerObj *obj)
{
    struct PartnerState *state = obj->unk28;
    s32 amount;
    s32 remaining;

    if (state->unk120 & 7)
        amount = rand_below(5, mt19937_next()) + 2;
    else
        amount = rand_below(9, mt19937_next()) + 4;
    if (gWorld->flags.byte & 1)
        amount *= 2;
    if (state->unkF6 - amount < 0)
        state->unkF6 = 0;
    else
        state->unkF6 -= amount;
    if ((state->unk111 & 2) == 0)
    {
        remaining = state->unkF6;
        if (remaining == 0)
        {
            obj_stop((struct Actor *)obj);
            state->unk11E = remaining;
        }
    }
    obj->unkBA = amount;
    obj->unkC2 = 4;
    obj->unkBC = obj->unk10 / 0x100 + (s8)obj->unk28->unkE4[4];
    obj->unkBE = obj->unk14 / 0x100 + (s8)obj->unk28->unkE4[5];
    obj->unkC0 = obj->unk18 / 0x100 + (s8)obj->unk28->unkE4[6];
    if (state->unkEC < 0)
    {
        obj->unkB8 = 0x2020;
        if (state->unkF6 == 0)
        {
            gWorld->figMode2C0.bits.mode = 1;
            gWorld->figMode2C0.bits.figLead2 = ~state->unkEC;
        }
        set_slot_value(state->unkEC == -1 ? 0xE7 : 0x14D, -1);
    }
    else
    {
        obj->unkB8 = 0x193;
    }
    return 1;
}

extern u8 *gParty;

/* `value` plus the bonus from the party's four gear slots (0xFF: empty), weighted 0x33, 0x33, 0x40,
 * 0x4C, / 0x100; minus it when `sub` is set. */
static inline s32 party_gear_apply(s32 value, s32 sub)
{
    s32 first = (gParty[0x8A] != 0xFF) ? gParty[0x8A] * 0x33 : 0;
    s32 sum = first;

    if (gParty[0x8B] != 0xFF)
        sum += gParty[0x8B] * 0x33;
    if (gParty[0x8C] != 0xFF)
        sum += gParty[0x8C] * 0x40;
    if (sub)
    {
        if (gParty[0x8D] != 0xFF)
            return value - (sum + gParty[0x8D] * 0x4C) / 0x100;
        return value - sum / 0x100;
    }
    if (gParty[0x8D] != 0xFF)
        return value + (sum + gParty[0x8D] * 0x4C) / 0x100;
    return value + sum / 0x100;
}

u8 anim_dispatch(struct AnimObj *obj, u32 mask, s32 value, u32 extra);

/* Apply one hit from attacker to target: scale the damage by the attacker's bonus, subtract it from the target's HP (negative amounts heal, capped at max HP), then play the hit animation and queue the hit's marker and sound codes. */
void apply_partner_effect(struct PartnerObj *attacker, struct PartnerObj *target, s32 amount, s32 code_idx, s32 pos_x, s32 pos_z, s32 extra)
{
    struct PartnerState *attacker_stats;
    u16 *codes;

    if (target->unk28 == NULL)
    {
        gWorld->flags2C1.bits.running = 0;
        return;
    }
    if (target->unk28->unkEC < 0)
    {
        gWorld->flags2C1.bits.running = 0;
        attach_marker_to_part((struct ActionObj *)attacker, (struct ActionObj *)target, amount, code_idx, pos_x, pos_z, 0);
        return;
    }
    if (!gWorld->flags2C1.bits.running)
    {
        attacker_stats = attacker->unk28;
        if (attacker_stats->unk124 != 0)
        {
            amount = amount * attacker_stats->unk124 / 0x100;
            attacker_stats->unk124 = 0;
        }
        if (attacker->unk28->unk12B == 9)
            amount = (amount > 0) ? party_gear_apply(amount, 0) : party_gear_apply(amount, 1);
    }
    gWorld->flags2C1.bits.running = 0;
    if (gWorld->flags.byte & 1)
        amount *= 2;
    ((struct Flags0B *)&target->unk76)->high = 1;
    if (!(target->unk77 & 0x80))
    {
        if (target->unk28->unkF6 <= amount)
            target->unk28->unkF6 = 0;
        else
            target->unk28->unkF6 -= amount;
        if (amount < 0)
        {
            if (target->unk28->unkF6 > target->unk28->unkF8)
                target->unk28->unkF6 = target->unk28->unkF8;
            amount = -amount;
        }
        else if (attacker->unkC8 != 0)
        {
            anim_dispatch((struct AnimObj *)target->unk28, attacker->unkC8, attacker->unkCC, attacker->unkCA);
        }
        attacker->unkC8 = 0;
        attacker->unkCC = 0;
        attacker->unkCA = 0;
    }
    if (((struct Obj *)gWorld->active)->unkEC < 0)
    {
        set_cur_flags_both(0x20);
        obj_task_attach_idx((struct TaskObj *)target->unk28);
    }
    else
    {
        set_cur_flags_both(0x800);
        obj_task_attach((struct TaskObj *)target->unk28);
    }
    target->unkB4 = attacker;
    if (attacker->unk6C != NULL)
    {
        codes = *(u16 **)attacker->unk6C;
        if (codes[0] != 0x193)
            target->unkB8 = codes[code_idx];
        else
            target->unkB8 = codes[0];
    }
    target->unkBA = amount;
    target->unkC2 = extra;
    target->unkBC = pos_x;
    target->unkBE = target->unk14 / 0x100;
    target->unkC0 = pos_z;
}

struct MarkerFlagBits
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 mid : 2;
    u8 bit7 : 1;
};

struct ActionHero
{
    u8 filler0[0x34];
    u32 unk34;
};

extern const u16 gActionCodes[][18];
extern u8 *gUnk_03000FC0; /* the save block: game flags at +0x38C */
/* Applies a marker's hit from obj to the part it touched: scales and subtracts the damage from the
   part's hp (knocking the hero out when it runs out), picks the marker's action code, and sets
   the hit's animation and flags. */
void attach_marker_to_part(struct ActionObj *obj, struct ActionObj *marker, s32 damage, s32 column, s32 arg5, s32 arg6, s32 arg7)
{
    struct ActionPart *part = marker->part;
    struct ActionPart *obj_part;
    s32 kind;
    u16 **codes;
    u16 part_flags;

    if (part == NULL)
        return;
    kind = part->kind;
    if (kind == -2)
        ((struct MarkerFlagBits *)&obj->markerFlags)->bit4 = 1;
    if (kind == -1)
        ((struct MarkerFlagBits *)&obj->markerFlags)->bit3 = 1;
    ((struct MarkerFlagBits *)&marker->ownerFlags)->bit7 = 1;
    obj_part = obj->part;
    if (obj_part->damageScale != 0)
    {
        damage = damage * obj_part->damageScale / 0x100;
        obj_part->damageScale = 0;
    }
    if (gWorld->flags.byte & 1)
        damage *= 2;
    if (part->hp <= damage)
    {
        part->hp = 0;
        gWorld->figMode2C0.bits.mode = 1;
        gWorld->figMode2C0.bits.figLead2 = ~part->kind;
    }
    else
    {
        part->hp -= damage;
    }
    codes = obj->codes;
    marker->actionCode = codes != NULL ? gActionCodes[gWorld->flagsC.byte >> 7][**codes * 3 + column] : 0;
    if (codes != NULL && **codes != 0)
    {
        if (kind == -1)
            set_slot_value(0x73, -1);
        if (kind == -2)
            set_slot_value(0x73, -1);
    }
    else
    {
        if (kind == -1)
            set_slot_value(0x72, -1);
        else if (kind == -2)
            set_slot_value(0x72, -1);
    }
    part_flags = part->flags11E;
    if (part->hp != 0 && obj->animMode != 0 && anim_dispatch((struct AnimObj *)part, obj->animMode, obj->unkCC, obj->unkCA))
    {
        switch (obj->animMode)
        {
        case 1:
        case 2:
            if ((part_flags & obj->animMode) == 0)
                sprite_objects_obj_set_mode((struct SpriteObj *)marker, obj->animMode);
            break;
        case 0x100:
        case 0x200:
            sprite_objects_obj_set_mode((struct SpriteObj *)marker, obj->animMode);
            break;
        }
    }
    if (part_flags & 0x200)
    {
        part->flags11E &= ~0x300;
        part->bits121_mid = 0;
    }
    marker->attacker = obj;
    marker->damage = damage;
    marker->unkC2 = arg7;
    marker->unkBC = arg5;
    marker->unkBE = marker->posY / 0x100;
    marker->unkC0 = arg6;
    gWorld->flags2C1.byte |= 1;
    set_cur_flags_both(0x10000);
}

/* Damage of a plain attack: attack minus defense (both 8.8-scaled), times mult (8.8), at least
   2.0 for mult above 0x99, 4.0 for mult above 0x1FF and always 1.0; returned in whole points. */
static inline s32 plain_damage(struct ActionObj *obj, struct ActionObj *target, s32 mult)
{
    s32 attack = obj->part->attack;
    s32 m = mult;
    u16 attackScale = obj->part->attackScale;
    s32 defense = target->part->defense;
    u16 defenseScale = target->part->defenseScale;
    s32 damage;

    damage = attack * 0x66;
    damage = damage * attackScale / 0x100;
    damage -= defenseScale * 0x33 * defense / 0x100;
    damage = damage * m / 0x100;
    if (m > 0x99 && damage <= 0x1FF)
        damage = 0x200;
    if (m > 0x1FF && damage <= 0x3FF)
        damage = 0x400;
    if (damage <= 0x100)
        damage = 0x100;
    damage /= 0x100;
    return damage;
}

s32 action_factor(struct ActionObj *obj, struct ActionObj *target, s32 action)
{
    s32 type;
    struct ActionPart *part;

    if ((obj->ownerFlags & 6) != 2)
        return 0;
    type = action & 0x18;
    part = obj->part;
    if (type == 8)
    {
        switch (action & 0x7F)
        {
        case 8:
        {
            s32 kind = (action >> 8) & 0xF;
            s32 attack = obj->part->attack;
            u16 attackScale = obj->part->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = target->part->defenseScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch ((gWorld->flags2BF.byte >> 6) + 1)
            {
            case 1:
                factor = 0xF5;
                break;
            case 2:
                factor = 0x133;
                break;
            case 3:
                factor = 0x170;
                break;
            default:
                factor = 1;
                break;
            }
            damage = attack * 0x66;
            damage = damage * attackScale / 0x100;
            damage -= defenseScale * 0x33 * defense / 0x100;
            if (damage <= 0x1FF)
                damage = 0x200;
            switch (kind)
            {
            case 0:
                scale = 0x80;
                break;
            case 1:
                scale = 0x100;
                break;
            case 2:
                scale = 0x100;
                break;
            case 3:
                scale = 0x180;
                break;
            case 4:
                scale = 0x200;
                break;
            case 5:
                scale = 0x280;
                break;
            case 6:
                scale = 0x100;
                break;
            case 7:
                scale = 0x180;
                break;
            case 8:
                scale = 0x233;
                break;
            default:
                scale = 0x100;
                break;
            }
            scale = damage * scale / 0x100;
            scale = scale * factor / 0x10000;
            if (scale <= 0)
                scale = 1;
            return scale;
        }
        case 0x28:
        {
            s32 kind = (action >> 8) & 0xF;
            s32 attack = obj->part->attack;
            u16 attackScale = obj->part->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = target->part->defenseScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch ((gWorld->flags2BF.byte >> 6) + 1)
            {
            case 1:
                factor = 0xF5;
                break;
            case 2:
                factor = 0x133;
                break;
            case 3:
                factor = 0x170;
                break;
            default:
                factor = 1;
                break;
            }
            damage = attack * 0x66;
            damage = damage * attackScale / 0x100;
            damage -= defenseScale * 0x33 * defense / 0x100;
            if (damage <= 0x1FF)
                damage = 0x200;
            switch (kind)
            {
            case 0:
                scale = 0x80;
                break;
            case 1:
                scale = 0x80;
                break;
            case 2:
                scale = ((struct ActionHero *)gWorld->slots[HERO_SLOT_A])->unk34 == ((struct ActionHero *)gWorld->slots[HERO_SLOT_B])->unk34 ? 0x180 : 0x100;
                break;
            case 3:
                scale = ((struct ActionHero *)gWorld->slots[HERO_SLOT_A])->unk34 == ((struct ActionHero *)gWorld->slots[HERO_SLOT_B])->unk34 ? 0x280 : 0x180;
                break;
            case 4:
                scale = ((struct ActionHero *)gWorld->slots[HERO_SLOT_A])->unk34 == ((struct ActionHero *)gWorld->slots[HERO_SLOT_B])->unk34 ? 0x180 : 0x100;
                break;
            case 5:
                scale = ((struct ActionHero *)gWorld->slots[HERO_SLOT_A])->unk34 == ((struct ActionHero *)gWorld->slots[HERO_SLOT_B])->unk34 ? 0x300 : 0x200;
                break;
            case 6:
                scale = ((struct ActionHero *)gWorld->slots[HERO_SLOT_A])->unk34 == ((struct ActionHero *)gWorld->slots[HERO_SLOT_B])->unk34 ? 0x180 : 0x100;
                break;
            case 7:
                scale = ((struct ActionHero *)gWorld->slots[HERO_SLOT_A])->unk34 == ((struct ActionHero *)gWorld->slots[HERO_SLOT_B])->unk34 ? 0x400 : 0x280;
                break;
            case 8:
                scale = 0x33;
                break;
            default:
                scale = 0x100;
                break;
            }
            scale = damage * scale / 0x100;
            scale = scale * factor / 0x10000;
            if (scale <= 0)
                scale = 1;
            return scale;
        }
        case 10:
        {
            s32 kind = (action >> 8) & 0xF;
            s32 attack = obj->part->attack;
            u16 attackScale = obj->part->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = target->part->defenseScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch ((gWorld->flags2BF.byte >> 6) + 1)
            {
            case 1:
                factor = 0xCC;
                break;
            case 2:
                factor = 0x100;
                break;
            case 3:
                factor = 0x133;
                break;
            default:
                factor = 1;
                break;
            }
            damage = attack * 0x66;
            damage = damage * attackScale / 0x100;
            damage -= defenseScale * 0x33 * defense / 0x100;
            if (damage <= 0x1FF)
                damage = 0x200;
            switch (kind)
            {
            case 0:
                scale = 0x80;
                break;
            case 1:
                scale = 0x100;
                break;
            case 2:
                scale = 0x180;
                break;
            case 3:
                scale = 0x1A6;
                break;
            case 4:
                if (obj->unk24 == 0)
                    scale = 0x180;
                else if (obj->unk24 <= 2)
                    scale = 0x66;
                else if (obj->unk24 <= 4)
                    scale = 0x33;
                else if (obj->unk24 <= 6)
                    scale = 0x19;
                else
                    scale = 0xC;
                break;
            case 5:
                if (obj->unk24 == 0)
                    scale = 0x200;
                else if (obj->unk24 <= 2)
                    scale = 0x99;
                else if (obj->unk24 <= 4)
                    scale = 0x4C;
                else if (obj->unk24 <= 6)
                    scale = 0x33;
                else
                    scale = 0x19;
                break;
            default:
                scale = 0x100;
                break;
            }
            scale = damage * scale / 0x100;
            scale = scale * factor / 0x10000;
            if (scale <= 0)
                scale = 1;
            return scale;
        }
        case 12:
        {
            s32 kind = (action >> 8) & 0xF;
            s32 attack = obj->part->attack;
            u16 attackScale = obj->part->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = target->part->defenseScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch ((gWorld->flags2BF.byte >> 6) + 1)
            {
            case 1:
                factor = 0xCC;
                break;
            case 2:
                factor = 0xE6;
                break;
            case 3:
                factor = 0x100;
                break;
            default:
                factor = 1;
                break;
            }
            damage = attack * 0x66;
            damage = damage * attackScale / 0x100;
            damage -= defenseScale * 0x33 * defense / 0x100;
            if (damage <= 0x1FF)
                damage = 0x200;
            switch (kind)
            {
            case 0:
                scale = 0x80;
                break;
            case 1:
                scale = 0x80;
                break;
            case 2:
                scale = 0x40;
                break;
            case 3:
                scale = obj->variant * 0.1 * 256.0;
                break;
            case 4:
                scale = obj->variant * 0.25 * 256.0;
                break;
            case 5:
                scale = obj->variant * 0.45 * 256.0;
                break;
            default:
                scale = 0x100;
                break;
            }
            scale = damage * scale / 0x100;
            scale = scale * factor / 0x10000;
            if (scale <= 0)
                scale = 1;
            return scale;
        }
        case 9:
        {
            s32 kind = (action >> 8) & 0xF;
            s32 attack = obj->part->attack;
            u16 attackScale = obj->part->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = target->part->defenseScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch ((gWorld->flags2BF.byte >> 6) + 1)
            {
            case 1:
                factor = 0xCC;
                break;
            case 2:
                factor = 0x100;
                break;
            case 3:
                factor = 0x133;
                break;
            default:
                factor = 1;
                break;
            }
            damage = attack * 0x66;
            damage = damage * attackScale / 0x100;
            damage -= defenseScale * 0x33 * defense / 0x100;
            if (damage <= 0x1FF)
                damage = 0x200;
            kind &= 0xF;
            switch (kind)
            {
            case 0:
                scale = 0x80;
                break;
            case 1:
                scale = 0x100;
                break;
            case 2:
                scale = 0x100;
                break;
            case 3:
                scale = 0x180;
                break;
            case 4:
                scale = 0x200;
                break;
            case 5:
                scale = 0x280;
                break;
            case 6:
                scale = 0x180;
                break;
            case 7:
                scale = 0x80;
                break;
            case 8:
                scale = 0x100;
                break;
            case 9:
                scale = 0x80;
                break;
            case 10:
                scale = 0x100;
                break;
            default:
                scale = 0x100;
                break;
            }
            scale = damage * scale / 0x100;
            scale = scale * factor / 0x10000;
            if (scale <= 0)
                scale = 1;
            return scale;
        }
        case 11:
        {
            s32 kind = (action >> 8) & 0xF;
            s32 attack = obj->part->attack;
            u16 attackScale = obj->part->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = target->part->defenseScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch ((gWorld->flags2BF.byte >> 6) + 1)
            {
            case 1:
                factor = 0xF5;
                break;
            case 2:
                factor = 0x133;
                break;
            case 3:
                factor = 0x170;
                break;
            default:
                factor = 1;
                break;
            }
            damage = attack * 0x66;
            damage = damage * attackScale / 0x100;
            damage -= defenseScale * 0x33 * defense / 0x100;
            if (damage <= 0x1FF)
                damage = 0x200;
            switch (kind)
            {
            case 0:
                scale = 0x80;
                break;
            case 1:
                scale = 0x100;
                break;
            case 2:
                scale = 0x180;
                break;
            case 3:
                scale = 0x200;
                break;
            case 4:
                if (obj->unk24 == 0)
                    scale = 0x180;
                else
                    scale = 7;
                break;
            case 5:
                if (obj->unk24 == 0)
                    scale = 0x233;
                else if (obj->unk24 <= 2)
                    scale = 0x66;
                else if (obj->unk24 <= 4)
                    scale = 0x33;
                else if (obj->unk24 <= 6)
                    scale = 0x19;
                else
                    scale = 0xC;
                break;
            default:
                scale = 0x100;
                break;
            }
            scale = damage * scale / 0x100;
            scale = scale * factor / 0x10000;
            if (scale <= 0)
                scale = 1;
            return scale;
        }
        case 0x2B:
        {
            s32 kind = (action >> 8) & 0xF;
            s32 attack = obj->part->attack;
            u16 attackScale = obj->part->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = target->part->defenseScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch ((gWorld->flags2BF.byte >> 6) + 1)
            {
            case 1:
                factor = 0xF5;
                break;
            case 2:
                factor = 0x133;
                break;
            case 3:
                factor = 0x170;
                break;
            default:
                factor = 1;
                break;
            }
            damage = attack * 0x66;
            damage = damage * attackScale / 0x100;
            damage -= defenseScale * 0x33 * defense / 0x100;
            if (damage <= 0x1FF)
                damage = 0x200;
            switch (kind)
            {
            case 0:
                scale = 0x80;
                break;
            case 1:
                scale = 0x4C;
                break;
            case 2:
                scale = ((u32)rand_below(4, mt19937_next()) + 1) * 0x40;
                break;
            case 3:
                scale = ((u32)rand_below(4, mt19937_next()) + 1) * 0x40;
                break;
            default:
                scale = 0x100;
                break;
            }
            scale = damage * scale / 0x100;
            scale = scale * factor / 0x10000;
            if (scale <= 0)
                scale = 1;
            return scale;
        }
        case 13:
        {
            s32 kind = (action >> 8) & 0xF;
            s32 attack = obj->part->attack;
            u16 attackScale = obj->part->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = target->part->defenseScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch ((gWorld->flags2BF.byte >> 6) + 1)
            {
            case 1:
                factor = 0xCC;
                break;
            case 2:
                factor = 0x100;
                break;
            case 3:
                factor = 0x133;
                break;
            default:
                factor = 1;
                break;
            }
            damage = attack * 0x66;
            damage = damage * attackScale / 0x100;
            damage -= defenseScale * 0x33 * defense / 0x100;
            if (damage <= 0x1FF)
                damage = 0x200;
            switch (kind)
            {
            case 0:
                scale = 0x80;
                break;
            case 1:
                scale = 0x100;
                break;
            case 2:
                scale = 0x33;
                break;
            case 3:
                scale = 0x80;
                break;
            case 4:
                scale = 0x100;
                break;
            case 5:
                scale = 0x133;
                break;
            case 6:
                scale = 0x1C0;
                break;
            default:
                scale = 0x100;
                break;
            }
            scale = damage * scale / 0x100;
            scale = scale * factor / 0x10000;
            if (scale <= 0)
                scale = 1;
            return scale;
        }
        case 0x29:
        case 0x2A:
        case 0x2C:
        case 0x2D:
        case 0x48:
        case 0x49:
        case 0x4A:
        case 0x4B:
        case 0x4C:
        case 0x4D:
            return 1;
        }
    }
    else if (type == 0x10)
    {
        s32 mult;
        s32 attack;
        u16 attackScale;
        s32 defense;
        u16 defenseScale;
        s32 damage;

        if (part->unk12B == 1)
            mult = 0x1C0;
        else
            mult = 0;
        attack = part->attack;
        attackScale = part->attackScale;
        defense = target->part->defense;
        defenseScale = target->part->defenseScale;
        damage = attack * 0x66;
        damage = damage * attackScale / 0x100;
        damage -= defenseScale * 0x33 * defense / 0x100;
        damage /= 2;
        if (mult > 0x100)
        {
            damage *= mult;
            damage /= 0x10000;
        }
        else
            damage /= 0x100;
        if (damage <= 1)
            damage = 1;
        return damage;
    }
    else if (type == 0)
    {
        s32 mult;

        switch (action & 0x307)
        {
        case 0:
            mult = 0x99;
            break;
        case 0x100:
            mult = 0x133;
            break;
        case 0x200:
            mult = 0x24C;
            break;
        case 1:
            mult = 0x99;
            break;
        case 0x101:
            mult = 0x100;
            break;
        case 0x201:
            mult = 0x200;
            break;
        case 2:
            mult = 0x66;
            break;
        case 0x102:
            mult = (((u32)rand_below(3, mt19937_next()) * 0.1 + 0.9) * (1 - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x204))
                    + ((u32)rand_below(3, mt19937_next()) * 0.2 + 0.8)
                          * (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x204) - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x205))
                    + ((u32)rand_below(3, mt19937_next()) * 0.25 + 0.8) * test_flag(gUnk_03000FC0 + 0x38C, 0, 0x205))
                   * 256.0;
            break;
        case 0x202:
            mult = 0x219;
            break;
        case 3:
            mult = 0x66;
            break;
        case 0x103:
            mult = (((u32)rand_below(3, mt19937_next()) * 0.15 + 1.0) * (1 - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x204))
                    + ((u32)rand_below(3, mt19937_next()) * 0.23 + 0.9)
                          * (test_flag(gUnk_03000FC0 + 0x38C, 0, 0x204) - test_flag(gUnk_03000FC0 + 0x38C, 0, 0x205))
                    + ((u32)rand_below(3, mt19937_next()) * 0.3 + 0.8) * test_flag(gUnk_03000FC0 + 0x38C, 0, 0x205))
                   * 256.0;
            break;
        case 0x203:
            mult = 0x280;
            break;
        case 4:
            mult = 0x4C;
            break;
        case 0x104:
            mult = 0x126;
            break;
        case 0x204:
            mult = 0x233;
            break;
        case 5:
            mult = 0x4C;
            break;
        case 0x105:
            mult = 0x126;
            break;
        case 0x205:
            mult = 0x233;
            break;
        default:
            return 0;
        }
        return plain_damage(obj, target, mult);
    }
    return 0;
}
