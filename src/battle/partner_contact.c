/* Resolves contacts between partner heroes and the hits, marker damage and effects that follow. */

#include "global.h"
#include "struct/party.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/action_part.h"
#include "struct/actor_part.h"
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
#include "globals.h"
#include "battle/battle_display.h"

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
s32 resolve_contact_action(struct Actor *actor, struct Actor *target, s32 a2, s32 a3, s32 flags)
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
    struct Actor *own;
    void *data;
    s32 code;
    s32 val;
    s32 power;
    s32 kind;
    s32 cap;
    s32 x;
    s32 z;
    s32 factor;

    aPart = (struct PartnerState *)actor->part;
    tPart = (struct PartnerState *)target->part;
    gWorld->flags2C1.bits.running = 0;
    if ((tPart->unk7E & 6) != 2 && (tPart->unk7E & 6) != 4)
    {
        return -1;
    }
    if (*(u32 *)((u8 *)target + 8) == 0)
    {
        target = (struct Actor *)((u8 *)target->part + 8);
    }
    gWorld->flags2C1.bits.stage = ((u32)flags >> 19) & 1;
    power = -1;
    scale = 0x100;
    effect = 0;
    if ((((u8 *)target)[0x76] & 6) == 4)
    {
        struct ObjAux *link = (struct ObjAux *)target->anim;

        if (link != NULL && (flags & 6) == 0 && (((u8 *)link)[9] & 0x80) == 0)
        {
            return 2;
        }
    }
    own = (struct Actor *)((u8 *)tPart + 8);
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
        if (((struct PartnerState *)actor->part)->unk12B == 2 || (flags & 0x10000) != 0)
        {
            goto l_e5fc;
        }
        apply_partner_effect(target, actor, rand_below(3, mt19937_next()) + 1, 2, actor->posX / 256,
                             actor->posZ / 256, flags & 0x10000);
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
        target->state = candidates_countdown_then_state;
    }
    body_set_pose(6, actor, -0x20, -0x18);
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
        if ((((struct PartnerState *)target->part)->rewardFlags & 0x180) == 0)
        {
            struct ActionDrops *drops = data;

            if (drops->weight0 <= rand_below(drops->weight0 + drops->weight1, mt19937_next()))
            {
                ((struct PartnerState *)target->part)->rewardFlags =
                    (((struct PartnerState *)target->part)->rewardFlags & ~0x180) | 0x100;
                apply_slot_reward(drops->item0, 1);
            }
            else
            {
                ((struct PartnerState *)target->part)->rewardFlags =
                    (((struct PartnerState *)target->part)->rewardFlags & ~0x180) | 0x80;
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

    if (((flags & 0x4000) != 0 && (((struct ActionDrops *)data)->modifiers & 0xC0) == 0x40) ||
        ((flags & 0x8000) != 0 && (((struct ActionDrops *)data)->modifiers & 0x30) == 0x10))
    {
        mode = 2;
    }
    else if (((flags & 0x4000) != 0 && (((struct ActionDrops *)data)->modifiers & 0xC0) == 0x80) ||
             ((flags & 0x8000) != 0 && (((struct ActionDrops *)data)->modifiers & 0x30) == 0x20))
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
        if (roll < (u32)cap)
        {
            effect = 2;
            flags = (flags & 0xFFFFFCFF) | (effect << 8);
            mode = 1;
        }
    }

    factor = action_factor(actor, target, flags);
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
        x = target->posX / 256 + (s8)((u8 *)target)[0xC3];
        z = target->posZ / 256 + (s8)((u8 *)target)[0xC5];
    }
    else
    {
        x = target->posX / 256 + (s8)((u8 *)target)[0xC3];
        z = 0;
    }
    apply_partner_effect(actor, target, power, effect, x, z, mode);

    if ((flags & 0x18) == 0 && effect != 1)
    {
        kind = aPart->unk12B;
        if ((kind == 4 && (flags & 6) == 0) || (kind == 5 && (flags & 6) == 2) ||
            (kind == 6 && (flags &= 6) == 4))
        {
            ((struct WorldContact *)gWorld)->unk2D6 = target->damage;
        }
    }

    if ((tPart->unk111 & 2) == 0 && tPart->unkF6 == 0)
    {
        obj_stop(own);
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
u32 partner_link_update(struct Actor *obj, struct Actor *partner, u32 mode)
{
    s32 amount;
    s32 t;
    s32 effect;
    s32 remaining;
    s32 power;
    s32 powerScale;
    s32 resist;
    s32 resistScale;

    switch (((struct PartnerState *)partner->part)->unk7E & 6)
    {
    case 2:
    case 4:
        break;
    default:
        return 1;
    }
    power = ((struct ObjAux *)obj->anim)->unkC;
    powerScale = ((struct PartnerState *)obj->part)->unk10A;
    resist = ((struct PartnerState *)partner->part)->unk104;
    resistScale = ((struct PartnerState *)partner->part)->unk10C;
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
        partner->dh = effect;
    }
    else if (mode == 1)
    {
        partner->dh = effect;
        effect = 1;
    }
    else if (mode == 3)
    {
        partner->dh += 0x400;
        effect = 2;
    }
    else
    {
        partner->dh = effect;
    }
    apply_partner_effect(obj, partner, amount, effect, partner->posX / 0x100, partner->posZ / 0x100, 0);
    if ((partner->part->unk111 & 2) == 0)
    {
        remaining = ((struct PartnerState *)partner->part)->unkF6;
        if (remaining == 0)
        {
            obj_stop(partner);
            partner->part->unk11E = remaining;
            return 1;
        }
    }
    if (obj->anim != NULL && (((struct ObjAux *)obj->anim)->unk8 & 0x80) != 0 && obj->handler54 != NULL)
        obj->state = obj->handler54;
    if (partner->child != NULL)
        obj_release(partner->child);
    if (partner->handlers[0] != NULL)
        ((void (*)(void *, void *, u32))partner->handlers[0])(partner, obj, 0);
    return 1;
}

struct ActorUnkBE
{
    u8 filler0[0xBE];
    u16 unkBE;
};

/*
 * Takes a random step off the partner's remaining count (unkF6, clamped at zero): 2-6 when
 * unk120's low bits are set, else 4-12, doubled while the world's flags0D bit 0 is set. At zero
 * the object stops (unless unk111 bit 1 holds it). Then it sets the step and the display offsets
 * from its position. A negative unkEC takes the figure path: it sets the sprite code, sets the
 * world's figure mode once the count is used up, and plays a sound.
 */
u32 hero_random_offset(struct Actor *obj)
{
    struct PartnerState *state = (struct PartnerState *)obj->part;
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
            obj_stop(obj);
            state->unk11E = remaining;
        }
    }
    obj->damage = amount;
    obj->unkC2 = 4;
    obj->unkBC = obj->posX / 0x100 + (s8)((struct PartnerState *)obj->part)->unkE4[4];
    ((struct ActorUnkBE *)obj)->unkBE = obj->posY / 0x100 + (s8)((struct PartnerState *)obj->part)->unkE4[5];
    obj->unkC0 = obj->posZ / 0x100 + (s8)((struct PartnerState *)obj->part)->unkE4[6];
    if (state->unkEC < 0)
    {
        obj->jumpInit = 0x2020;
        if (state->unkF6 == 0)
        {
            gWorld->figMode2C0.bits.mode = 1;
            gWorld->figMode2C0.bits.figLead2 = ~state->unkEC;
        }
        set_slot_value(state->unkEC == -1 ? 0xE7 : 0x14D, -1);
    }
    else
    {
        obj->jumpInit = 0x193;
    }
    return 1;
}

/* `value` plus the bonus from the party's four gear slots (0xFF: empty), weighted 0x33, 0x33, 0x40,
 * 0x4C, / 0x100; minus it when `sub` is set. */
static inline s32 party_gear_apply(s32 value, s32 sub)
{
    s32 first = (gParty->items[0] != 0xFF) ? gParty->items[0] * 0x33 : 0;
    s32 sum = first;

    if (gParty->items[1] != 0xFF)
        sum += gParty->items[1] * 0x33;
    if (gParty->items[2] != 0xFF)
        sum += gParty->items[2] * 0x40;
    if (sub)
    {
        if (gParty->items[3] != 0xFF)
            return value - (sum + gParty->items[3] * 0x4C) / 0x100;
        return value - sum / 0x100;
    }
    if (gParty->items[3] != 0xFF)
        return value + (sum + gParty->items[3] * 0x4C) / 0x100;
    return value + sum / 0x100;
}

/* Apply one hit from attacker to target: scale the damage by the attacker's bonus, subtract it from the
 * target's HP (negative amounts heal, capped at max HP), then play the hit animation and queue the hit's
 * marker and sound codes. */
void apply_partner_effect(struct Actor *attacker, struct Actor *target, s32 amount, s32 code_idx, s32 pos_x,
                          s32 pos_z, s32 extra)
{
    struct PartnerState *attacker_stats;
    u16 *codes;

    if (target->part == NULL)
    {
        gWorld->flags2C1.bits.running = 0;
        return;
    }
    if (((struct PartnerState *)target->part)->unkEC < 0)
    {
        gWorld->flags2C1.bits.running = 0;
        attach_marker_to_part(attacker, target, amount, code_idx, pos_x, pos_z, 0);
        return;
    }
    if (!gWorld->flags2C1.bits.running)
    {
        attacker_stats = (struct PartnerState *)attacker->part;
        if (attacker_stats->unk124 != 0)
        {
            amount = amount * attacker_stats->unk124 / 0x100;
            attacker_stats->unk124 = 0;
        }
        if (((struct PartnerState *)attacker->part)->unk12B == 9)
            amount = (amount > 0) ? party_gear_apply(amount, 0) : party_gear_apply(amount, 1);
    }
    gWorld->flags2C1.bits.running = 0;
    if (gWorld->flags.byte & 1)
        amount *= 2;
    ((struct Flags0B *)&target->mode)->high = 1;
    if (!(target->flags77.byte & 0x80))
    {
        if (((struct PartnerState *)target->part)->unkF6 <= amount)
            ((struct PartnerState *)target->part)->unkF6 = 0;
        else
            ((struct PartnerState *)target->part)->unkF6 -= amount;
        if (amount < 0)
        {
            if (((struct PartnerState *)target->part)->unkF6 > ((struct PartnerState *)target->part)->unkF8)
                ((struct PartnerState *)target->part)->unkF6 = ((struct PartnerState *)target->part)->unkF8;
            amount = -amount;
        }
        else if (attacker->unkC8 != 0)
        {
            anim_dispatch((struct AnimObj *)target->part, attacker->unkC8, attacker->cc.bits.low,
                          attacker->scale);
        }
        attacker->unkC8 = 0;
        attacker->cc.bits.low = 0;
        attacker->scale = 0;
    }
    if (((struct ActorPart *)gWorld->active)->slot < 0)
    {
        set_cur_flags_both(0x20);
        obj_task_attach_idx((struct TaskObj *)target->part);
    }
    else
    {
        set_cur_flags_both(0x800);
        obj_task_attach((struct TaskObj *)target->part);
    }
    target->attacker = attacker;
    if (attacker->anim != NULL)
    {
        codes = *(u16 **)attacker->anim;
        if (codes[0] != 0x193)
            target->jumpInit = codes[code_idx];
        else
            target->jumpInit = codes[0];
    }
    target->damage = amount;
    target->unkC2 = extra;
    target->unkBC = pos_x;
    ((struct ActorUnkBE *)target)->unkBE = target->posY / 0x100;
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

/* Applies a marker's hit from obj to the part it touched: scales and subtracts the damage from the
   part's hp (knocking the hero out when it runs out), picks the marker's action code, and sets
   the hit's animation and flags. */
void attach_marker_to_part(struct Actor *obj, struct Actor *marker, s32 damage, s32 column, s32 arg5,
                           s32 arg6, s32 arg7)
{
    struct ActionPart *part = (struct ActionPart *)marker->part;
    struct ActionPart *obj_part;
    s32 kind;
    u16 **codes;
    u16 part_flags;

    if (part == NULL)
        return;
    kind = part->kind;
    if (kind == -2)
        ((struct MarkerFlagBits *)&obj->flags77.byte)->bit4 = 1;
    if (kind == -1)
        ((struct MarkerFlagBits *)&obj->flags77.byte)->bit3 = 1;
    ((struct MarkerFlagBits *)&marker->mode)->bit7 = 1;
    obj_part = (struct ActionPart *)obj->part;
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
    codes = (u16 **)obj->anim;
    marker->jumpInit = codes != NULL ? gActionCodes[gWorld->flagsC.byte >> 7][**codes][column] : 0;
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
    if (part->hp != 0 && obj->unkC8 != 0 &&
        (u8)anim_dispatch((struct AnimObj *)part, obj->unkC8, obj->cc.bits.low, obj->scale))
    {
        switch (obj->unkC8)
        {
        case 1:
        case 2:
            if ((part_flags & obj->unkC8) == 0)
                sprite_objects_obj_set_mode(marker, obj->unkC8);
            break;
        case 0x100:
        case 0x200:
            sprite_objects_obj_set_mode(marker, obj->unkC8);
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
    ((struct ActorUnkBE *)marker)->unkBE = marker->posY / 0x100;
    marker->unkC0 = arg6;
    gWorld->flags2C1.byte |= 1;
    set_cur_flags_both(0x10000);
}

/* Damage of a plain attack: attack minus defense (both 8.8-scaled), times mult (8.8), at least
   2.0 for mult above 0x99, 4.0 for mult above 0x1FF and always 1.0; returned in whole points. */
static inline s32 plain_damage(struct Actor *obj, struct Actor *target, s32 mult)
{
    s32 attack = ((struct ActionPart *)obj->part)->attack;
    s32 m = mult;
    u16 attackScale = ((struct ActionPart *)obj->part)->attackScale;
    s32 defense = target->part->defense;
    u16 defenseScale = ((struct ActionPart *)target->part)->defenseScale;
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

s32 action_factor(struct Actor *obj, struct Actor *target, s32 action)
{
    s32 type;
    struct ActionPart *part;

    if ((obj->mode & 6) != 2)
        return 0;
    type = action & 0x18;
    part = (struct ActionPart *)obj->part;
    if (type == 8)
    {
        switch (action & 0x7F)
        {
        case 8:
        {
            s32 kind = (action >> 8) & 0xF;
            s32 attack = ((struct ActionPart *)obj->part)->attack;
            u16 attackScale = ((struct ActionPart *)obj->part)->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = ((struct ActionPart *)target->part)->defenseScale;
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
            s32 attack = ((struct ActionPart *)obj->part)->attack;
            u16 attackScale = ((struct ActionPart *)obj->part)->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = ((struct ActionPart *)target->part)->defenseScale;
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
                scale = ((struct ActionHero *)gWorld->slots[HERO_SLOT_A])->unk34 ==
                                ((struct ActionHero *)gWorld->slots[HERO_SLOT_B])->unk34
                            ? 0x180
                            : 0x100;
                break;
            case 3:
                scale = ((struct ActionHero *)gWorld->slots[HERO_SLOT_A])->unk34 ==
                                ((struct ActionHero *)gWorld->slots[HERO_SLOT_B])->unk34
                            ? 0x280
                            : 0x180;
                break;
            case 4:
                scale = ((struct ActionHero *)gWorld->slots[HERO_SLOT_A])->unk34 ==
                                ((struct ActionHero *)gWorld->slots[HERO_SLOT_B])->unk34
                            ? 0x180
                            : 0x100;
                break;
            case 5:
                scale = ((struct ActionHero *)gWorld->slots[HERO_SLOT_A])->unk34 ==
                                ((struct ActionHero *)gWorld->slots[HERO_SLOT_B])->unk34
                            ? 0x300
                            : 0x200;
                break;
            case 6:
                scale = ((struct ActionHero *)gWorld->slots[HERO_SLOT_A])->unk34 ==
                                ((struct ActionHero *)gWorld->slots[HERO_SLOT_B])->unk34
                            ? 0x180
                            : 0x100;
                break;
            case 7:
                scale = ((struct ActionHero *)gWorld->slots[HERO_SLOT_A])->unk34 ==
                                ((struct ActionHero *)gWorld->slots[HERO_SLOT_B])->unk34
                            ? 0x400
                            : 0x280;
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
            s32 attack = ((struct ActionPart *)obj->part)->attack;
            u16 attackScale = ((struct ActionPart *)obj->part)->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = ((struct ActionPart *)target->part)->defenseScale;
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
                if ((s16)obj->count == 0)
                    scale = 0x180;
                else if ((s16)obj->count <= 2)
                    scale = 0x66;
                else if ((s16)obj->count <= 4)
                    scale = 0x33;
                else if ((s16)obj->count <= 6)
                    scale = 0x19;
                else
                    scale = 0xC;
                break;
            case 5:
                if ((s16)obj->count == 0)
                    scale = 0x200;
                else if ((s16)obj->count <= 2)
                    scale = 0x99;
                else if ((s16)obj->count <= 4)
                    scale = 0x4C;
                else if ((s16)obj->count <= 6)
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
            s32 attack = ((struct ActionPart *)obj->part)->attack;
            u16 attackScale = ((struct ActionPart *)obj->part)->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = ((struct ActionPart *)target->part)->defenseScale;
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
                scale = obj->param9C * 0.1 * 256.0;
                break;
            case 4:
                scale = obj->param9C * 0.25 * 256.0;
                break;
            case 5:
                scale = obj->param9C * 0.45 * 256.0;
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
            s32 attack = ((struct ActionPart *)obj->part)->attack;
            u16 attackScale = ((struct ActionPart *)obj->part)->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = ((struct ActionPart *)target->part)->defenseScale;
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
            s32 attack = ((struct ActionPart *)obj->part)->attack;
            u16 attackScale = ((struct ActionPart *)obj->part)->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = ((struct ActionPart *)target->part)->defenseScale;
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
                if ((s16)obj->count == 0)
                    scale = 0x180;
                else
                    scale = 7;
                break;
            case 5:
                if ((s16)obj->count == 0)
                    scale = 0x233;
                else if ((s16)obj->count <= 2)
                    scale = 0x66;
                else if ((s16)obj->count <= 4)
                    scale = 0x33;
                else if ((s16)obj->count <= 6)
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
            s32 attack = ((struct ActionPart *)obj->part)->attack;
            u16 attackScale = ((struct ActionPart *)obj->part)->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = ((struct ActionPart *)target->part)->defenseScale;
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
                scale = (rand_below(4, mt19937_next()) + 1) * 0x40;
                break;
            case 3:
                scale = (rand_below(4, mt19937_next()) + 1) * 0x40;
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
            s32 attack = ((struct ActionPart *)obj->part)->attack;
            u16 attackScale = ((struct ActionPart *)obj->part)->attackScale;
            s32 defense = target->part->defense;
            u16 defenseScale = ((struct ActionPart *)target->part)->defenseScale;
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
        defenseScale = ((struct ActionPart *)target->part)->defenseScale;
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
            mult =
                (((u32)rand_below(3, mt19937_next()) * 0.1 + 0.9) *
                     (1 - test_flag(gSaveData + 0x38C, NULL, 0x204)) +
                 ((u32)rand_below(3, mt19937_next()) * 0.2 + 0.8) *
                     (test_flag(gSaveData + 0x38C, NULL, 0x204) - test_flag(gSaveData + 0x38C, NULL, 0x205)) +
                 ((u32)rand_below(3, mt19937_next()) * 0.25 + 0.8) * test_flag(gSaveData + 0x38C, NULL, 0x205)) *
                256.0;
            break;
        case 0x202:
            mult = 0x219;
            break;
        case 3:
            mult = 0x66;
            break;
        case 0x103:
            mult =
                (((u32)rand_below(3, mt19937_next()) * 0.15 + 1.0) *
                     (1 - test_flag(gSaveData + 0x38C, NULL, 0x204)) +
                 ((u32)rand_below(3, mt19937_next()) * 0.23 + 0.9) *
                     (test_flag(gSaveData + 0x38C, NULL, 0x204) - test_flag(gSaveData + 0x38C, NULL, 0x205)) +
                 ((u32)rand_below(3, mt19937_next()) * 0.3 + 0.8) * test_flag(gSaveData + 0x38C, NULL, 0x205)) *
                256.0;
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
