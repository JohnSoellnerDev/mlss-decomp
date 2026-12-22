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

/* A battler's stache as 8.8 fixed point */
static inline s32 strength_8_8(struct ActorPart *p)
{
    return p->stache << 8;
}

/* An attack hits a battler: takes the damage off its HP, shows the number and gives it the statuses of the hit
   (the HIT_ bits). Returns 0 when it was hit, -1 when that beat it, and 1 or 2 when it avoided or blocked it
   (1: a jump landed on spikes). */
s32 resolve_contact_action(struct Actor *actor, struct Actor *target, s32 unusedX, s32 unusedZ, s32 hit)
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
    struct ActorPart *aPart;
    struct ActorPart *tPart;
    s32 scale;
    s32 effect;
    s32 mode;
    s32 roll;
    const struct PartTemplate *template;
    s32 code;
    s32 val;
    s32 power;
    s32 kind;
    s32 cap;
    s32 x;
    s32 z;
    s32 factor;

    aPart = actor->part;
    tPart = target->part;
    gWorld->hitFlags.bits.fixedDamage = 0;
    if (tPart->body.mode.bits.side != SIDE_HERO && tPart->body.mode.bits.side != SIDE_ENEMY)
    {
        return -1;
    }
    if (target->sprite == 0)
    {
        target = &target->part->body;
    }
    gWorld->hitFlags.bits.landedOn = (hit & HIT_LANDS_ON) != 0;
    power = -1;
    scale = 0x100;
    effect = 0;
    if (target->mode.bits.side == SIDE_ENEMY)
    {
        const struct Attack *attack = target->attack;

        if (attack != NULL && (hit & HIT_WEAPON) == HIT_JUMP && (attack->flags9 & 0x80) == 0)
        {
            return 2;
        }
    }
    if (&tPart->body == target && tPart->body.mode.bits.side == SIDE_ENEMY)
    {
        if (!(hit & HIT_AS_JUMP))
            kind = (hit & HIT_AS_HAMMER) ? 1 : 2;
        else
            kind = 0;
        code = state_bits(tPart, kind);
        if (code == REACTION_AVOID)
        {
            if ((hit & HIT_WEAPON) == HIT_JUMP)
            {
                if (actor->part->gearEffect[0] != GEAR_EFFECT_SPINY_JUMP && !(hit & HIT_PIERCES))
                {
                    /* the hero lands on spikes */
                    apply_partner_effect(target, actor, rand_below(3, mt19937_next()) + 1, 2,
                                         actor->posX / 256, actor->posZ / 256, hit & HIT_PIERCES);
                }
                else
                {
                    scale = 0x200;
                    code = 0;
                }
            }
            if (code == REACTION_AVOID &&
                ((hit & HIT_WEAPON) == HIT_HAMMER || (hit & HIT_WEAPON) == HIT_HAND))
            {
                if ((hit & HIT_KIND) == HIT_COUNTER || (hit & HIT_REACHES))
                {
                    code = 0;
                }
                else
                {
                    if (hit & HIT_AVOIDED_WAITS)
                        target->state = candidates_countdown_then_state;
                    body_set_pose(6, actor, -0x20, -0x18);
                    if (HIT_GET_STEP(hit) == 1)
                    {
                        target->timer = 5;
                        target->u.dx = 0x166;
                        target->dh = 0xFE9A;
                    }
                    else
                    {
                        target->timer = 2;
                        target->u.dx = 0x100;
                        target->dh = 0xFF00;
                    }
                    code |= 4;
                }
            }
        }
        if (code == REACTION_IMMUNE)
        {
            gWorld->hitFlags.bits.fixedDamage = 1;
            power = 1;
            code = 0;
        }
        if (code > 0)
        {
            gWorld->hitFlags.bits.fixedDamage = 0;
            return code == 1 ? 1 : 2;
        }
    }

    template = tPart->template;
    mode = 0;
    if (power <= 0)
    {
        if ((hit & HIT_KIND) == HIT_COUNTER)
        {
            effect = 0;
        }
        else if ((hit & HIT_KIND) == HIT_BROS)
        {
            effect = HIT_GET_STEP(hit);
        }
        else
        {
            u8 n = HIT_GET_STEP(hit);

            if (n == 1)
            {
                effect = 0;
            }
            else if (n == 0)
            {
                effect = 1;
            }
        }

        switch (hit & HIT_EXTRA)
        {
        case HIT_DROPS_ITEM:
            if (!target->part->turns.half.hi.bits.dropState)
            {
                if (template->dropWeight0 <=
                    rand_below(template->dropWeight0 + template->dropWeight1, mt19937_next()))
                {
                    target->part->turns.half.hi.half =
                        (target->part->turns.half.hi.half & ~TURNS_HI_DROP) | 2 << 7;
                    apply_slot_reward(template->dropItem0, 1);
                }
                else
                {
                    target->part->turns.half.hi.half =
                        (target->part->turns.half.hi.half & ~TURNS_HI_DROP) | 1 << 7;
                    apply_slot_reward(template->dropItem1, 1);
                }
            }
            break;
        case HIT_POISONS_SHORT:
            actor->hitStatus = STATUS_POISON_SHORT;
            break;
        case HIT_POISONS:
            actor->hitStatus = STATUS_POISON;
            break;
        case HIT_LOWERS_POW:
            actor->hitStatus = STATUS_POW_DOWN;
            break;
        case HIT_LOWERS_DEF:
            actor->hitStatus = STATUS_DEF_DOWN;
            break;
        case HIT_DOWNS:
            actor->hitStatus = STATUS_DOWN;
            break;
        }

        if (((hit & HIT_FIRE) != 0 && template->element.bits.fire == ELEMENT_WEAK) ||
            ((hit & HIT_THUNDER) != 0 && template->element.bits.thunder == ELEMENT_WEAK))
        {
            mode = 2;
        }
        else if (((hit & HIT_FIRE) != 0 && template->element.bits.fire == ELEMENT_HEALS) ||
                 ((hit & HIT_THUNDER) != 0 && template->element.bits.thunder == ELEMENT_HEALS))
        {
            mode = 3;
        }
        else if ((hit & HIT_KIND) == HIT_SOLO && effect == 0)
        {
            roll = rand_below(0x64, mt19937_next());
            kind = aPart->stache;
            if (aPart->gearEffect[0] == GEAR_EFFECT_LUCKY_HITS)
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
                template =
                    (void *)&tPart->stache; /* in the variable of the template, or the registers differ */
                targetStrength = *(s16 *)template << 8;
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
                hit = (hit & ~HIT_STEP(3)) | HIT_STEP(effect);
                mode = 1;
            }
        }

        factor = action_factor(actor, target, hit);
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
    }

    if ((hit & HIT_POPUP_ON_BODY) != 0)
    {
        x = target->posX / 256 + target->ofsX;
        z = target->posZ / 256 + target->ofsZ;
    }
    else
    {
        x = target->posX / 256 + target->ofsX;
        z = 0;
    }
    apply_partner_effect(actor, target, power, effect, x, z, mode);

    if ((hit & HIT_KIND) == HIT_SOLO && effect != 1)
    {
        kind = aPart->gearEffect[0];
        if ((kind == GEAR_EFFECT_HEAL_JUMP && (hit & HIT_WEAPON) == HIT_JUMP) ||
            (kind == GEAR_EFFECT_HEAL_HAMMER && (hit & HIT_WEAPON) == HIT_HAMMER) ||
            (kind == GEAR_EFFECT_HEAL_HAND && (hit &= HIT_WEAPON) == HIT_HAND))
        {
            gWorld->drainDamage = target->damage;
        }
    }

    if (!tPart->battleFlags.bits.staysUp && tPart->hp == 0)
    {
        obj_stop(&tPart->body);
        tPart->status = 0;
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
s32 partner_link_update(struct Actor *obj, struct Actor *partner, s32 kind)
{
    s32 amount;
    s32 t;
    s32 effect;
    s32 power;
    s32 powerScale;
    s32 resist;
    s32 resistScale;

    switch (partner->part->body.mode.byte & MODE_SIDE)
    {
    case 2:
    case 4:
        break;
    default:
        return 1;
    }
    power = ((const struct EnemyAttack *)obj->attack)->power;
    powerScale = obj->part->powScale;
    resist = partner->part->def;
    resistScale = partner->part->defScale;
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
    if (kind == 2)
    {
        partner->dh = effect;
    }
    else if (kind == 1)
    {
        partner->dh = effect;
        effect = 1;
    }
    else if (kind == 3)
    {
        partner->dh += 0x400;
        effect = 2;
    }
    else
    {
        partner->dh = effect;
    }
    apply_partner_effect(obj, partner, amount, effect, partner->posX / 0x100, partner->posZ / 0x100, 0);
    if (!partner->part->battleFlags.bits.staysUp)
    {
        if (partner->part->hp == 0)
        {
            obj_stop(partner);
            partner->part->status = 0;
            return 1;
        }
    }
    if (obj->attack != NULL && (obj->attack->flags8 & 0x80) != 0 && obj->handler54 != NULL)
        obj->state = obj->handler54;
    if (partner->child != NULL)
        obj_release(partner->child);
    if (partner->handlers[0] != NULL)
        partner->handlers[0](partner, obj, 0);
    return 1;
}

/*
 * The HP a poisoned battler loses in its turn: 2-6 under STATUS_POISON_SHORT, 4-12 under STATUS_POISON, twice
 * that with doubleDamage. At 0 HP it stops (unless staysUp holds it). Sets the popup with the number and the
 * pose; a bro also gets a sound, and the battle notes that he is down.
 */
u32 hero_random_offset(struct Actor *obj)
{
    struct ActorPart *state = obj->part;
    s32 amount;

    if (state->turns.b.byte0.bits.poison)
        amount = rand_below(5, mt19937_next()) + 2;
    else
        amount = rand_below(9, mt19937_next()) + 4;
    if (gWorld->flags.bits.doubleDamage)
        amount *= 2;
    if (state->hp - amount < 0)
        state->hp = 0;
    else
        state->hp -= amount;
    if (!state->battleFlags.bits.staysUp)
    {
        if (state->hp == 0)
        {
            obj_stop(obj);
            state->status = 0;
        }
    }
    obj->damage = amount;
    obj->popupKind = 4;
    obj->popupX = obj->posX / 0x100 + obj->part->setup->ofsX;
    obj->popupY = obj->posY / 0x100 + obj->part->setup->ofsY;
    obj->popupZ = obj->posZ / 0x100 + obj->part->setup->ofsZ;
    if (state->id < 0)
    {
        obj->jumpInit = 0x2020;
        if (state->hp == 0)
        {
            gWorld->ko.bits.state = KO_DOWN;
            gWorld->ko.bits.hero = ~state->id;
        }
        set_slot_value(state->id == PART_ID_MARIO ? 0xE7 : 0x14D, -1);
    }
    else
    {
        obj->jumpInit = 0x193;
    }
    return 1;
}

/* GEAR_EFFECT_MUSHROOM_POW: `value` plus 0x33, 0x33, 0x40 and 0x4C / 0x100 for each of the first four items (the
 * Mushrooms) carried (0xFF: never had one); minus it when `sub` is set. */
static inline s32 mushroom_bonus(s32 value, s32 sub)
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
    struct ActorPart *attacker_stats;
    const u16 *codes;

    if (target->part == NULL)
    {
        gWorld->hitFlags.bits.fixedDamage = 0;
        return;
    }
    if (target->part->id < 0)
    {
        gWorld->hitFlags.bits.fixedDamage = 0;
        attach_marker_to_part(attacker, target, amount, code_idx, pos_x, pos_z, 0);
        return;
    }
    if (!gWorld->hitFlags.bits.fixedDamage)
    {
        attacker_stats = attacker->part;
        if (attacker_stats->onceScale != 0)
        {
            amount = amount * attacker_stats->onceScale / 0x100;
            attacker_stats->onceScale = 0;
        }
        if (attacker->part->gearEffect[0] == GEAR_EFFECT_MUSHROOM_POW)
            amount = (amount > 0) ? mushroom_bonus(amount, 0) : mushroom_bonus(amount, 1);
    }
    gWorld->hitFlags.bits.fixedDamage = 0;
    if (gWorld->flags.bits.doubleDamage)
        amount *= 2;
    target->mode.bits.hurt = 1;
    if (!target->touchFlags.bits.noDamage)
    {
        if (target->part->hp <= amount)
            target->part->hp = 0;
        else
            target->part->hp -= amount;
        if (amount < 0)
        {
            if (target->part->hp > target->part->maxHp)
                target->part->hp = target->part->maxHp;
            amount = -amount;
        }
        else if (attacker->hitStatus != 0)
        {
            anim_dispatch(target->part, attacker->hitStatus, attacker->statusArg.bits.value,
                          attacker->statusExtra);
        }
        attacker->hitStatus = 0;
        attacker->statusArg.bits.value = 0;
        attacker->statusExtra = 0;
    }
    if (gWorld->active->id < 0)
    {
        set_cur_flags_both(0x20);
        obj_task_attach_idx(target->part);
    }
    else
    {
        set_cur_flags_both(0x800);
        obj_task_attach(target->part);
    }
    target->attacker = attacker;
    if (attacker->attack != NULL)
    {
        codes = attacker->attack->codes;
        if (codes[0] != 0x193)
            target->jumpInit = codes[code_idx];
        else
            target->jumpInit = codes[0];
    }
    target->damage = amount;
    target->popupKind = extra;
    target->popupX = pos_x;
    target->popupY = target->posY / 0x100;
    target->popupZ = pos_z;
}

/* Applies a marker's hit from obj to the part it touched: scales and subtracts the damage from the
   part's hp (knocking the hero out when it runs out), picks the marker's action code, and sets
   the hit's animation and flags. */
void attach_marker_to_part(struct Actor *obj, struct Actor *marker, s32 damage, s32 column, s32 arg5,
                           s32 arg6, s32 arg7)
{
    struct ActorPart *part = marker->part;
    struct ActorPart *obj_part;
    s32 kind;
    const struct Attack *attack;
    u16 part_flags;

    if (part == NULL)
        return;
    kind = part->id;
    if (kind == -2)
        obj->touchFlags.bits.hitLuigi = 1;
    if (kind == -1)
        obj->touchFlags.bits.hitMario = 1;
    marker->mode.bits.hurt = 1;
    obj_part = obj->part;
    if (obj_part->onceScale != 0)
    {
        damage = damage * obj_part->onceScale / 0x100;
        obj_part->onceScale = 0;
    }
    if (gWorld->flags.bits.doubleDamage)
        damage *= 2;
    if (part->hp <= damage)
    {
        part->hp = 0;
        gWorld->ko.bits.state = KO_DOWN;
        gWorld->ko.bits.hero = ~part->id;
    }
    else
    {
        part->hp -= damage;
    }
    attack = obj->attack;
    marker->jumpInit =
        attack != NULL ? gActionCodes[gWorld->brosFlags.bits.carrying][attack->codes[0]][column] : 0;
    if (attack != NULL && attack->codes[0] != 0)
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
    part_flags = part->status;
    if (part->hp != 0 && obj->hitStatus != 0 &&
        (u8)anim_dispatch(part, obj->hitStatus, obj->statusArg.bits.value, obj->statusExtra))
    {
        switch (obj->hitStatus)
        {
        case 1:
        case 2:
            if ((part_flags & obj->hitStatus) == 0)
                sprite_objects_obj_set_mode(marker, obj->hitStatus);
            break;
        case 0x100:
        case 0x200:
            sprite_objects_obj_set_mode(marker, obj->hitStatus);
            break;
        }
    }
    if (part_flags & 0x200)
    {
        part->status &= ~STATUS_NO_TURN;
        part->turns.bits.down = 0;
    }
    marker->attacker = obj;
    marker->damage = damage;
    marker->popupKind = arg7;
    marker->popupX = arg5;
    marker->popupY = marker->posY / 0x100;
    marker->popupZ = arg6;
    gWorld->hitFlags.bits.heroHurt = 1;
    set_cur_flags_both(0x10000);
}

/* Damage of a plain attack: attack minus defense (both 8.8-scaled), times mult (8.8), at least
   2.0 for mult above 0x99, 4.0 for mult above 0x1FF and always 1.0; returned in whole points. */
static inline s32 plain_damage(struct Actor *obj, struct Actor *target, s32 mult)
{
    s32 attack = obj->part->pow;
    s32 m = mult;
    u16 attackScale = obj->part->powScale;
    s32 defense = target->part->def;
    u16 defenseScale = target->part->defScale;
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

s32 action_factor(struct Actor *obj, struct Actor *target, s32 hit)
{
    s32 type;
    struct ActorPart *part;

    if (obj->mode.bits.side != SIDE_HERO)
        return 0;
    type = hit & HIT_KIND;
    part = obj->part;
    if (type == HIT_BROS)
    {
        switch (hit & HIT_ATTACK)
        {
        case HIT_MARIO | HIT_JUMP | HIT_BROS:
        {
            s32 kind = HIT_GET_STEP(hit);
            s32 attack = obj->part->pow;
            u16 attackScale = obj->part->powScale;
            s32 defense = target->part->def;
            u16 defenseScale = target->part->defScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch (gWorld->turnFlags.bits.brosLevel + 1)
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
        case HIT_MARIO | HIT_JUMP | HIT_BROS | HIT_SECOND:
        {
            s32 kind = HIT_GET_STEP(hit);
            s32 attack = obj->part->pow;
            u16 attackScale = obj->part->powScale;
            s32 defense = target->part->def;
            u16 defenseScale = target->part->defScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch (gWorld->turnFlags.bits.brosLevel + 1)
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
                scale = gWorld->slots[HERO_SLOT_A]->body.owner == gWorld->slots[HERO_SLOT_B]->body.owner
                            ? 0x180
                            : 0x100;
                break;
            case 3:
                scale = gWorld->slots[HERO_SLOT_A]->body.owner == gWorld->slots[HERO_SLOT_B]->body.owner
                            ? 0x280
                            : 0x180;
                break;
            case 4:
                scale = gWorld->slots[HERO_SLOT_A]->body.owner == gWorld->slots[HERO_SLOT_B]->body.owner
                            ? 0x180
                            : 0x100;
                break;
            case 5:
                scale = gWorld->slots[HERO_SLOT_A]->body.owner == gWorld->slots[HERO_SLOT_B]->body.owner
                            ? 0x300
                            : 0x200;
                break;
            case 6:
                scale = gWorld->slots[HERO_SLOT_A]->body.owner == gWorld->slots[HERO_SLOT_B]->body.owner
                            ? 0x180
                            : 0x100;
                break;
            case 7:
                scale = gWorld->slots[HERO_SLOT_A]->body.owner == gWorld->slots[HERO_SLOT_B]->body.owner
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
        case HIT_MARIO | HIT_HAMMER | HIT_BROS:
        {
            s32 kind = HIT_GET_STEP(hit);
            s32 attack = obj->part->pow;
            u16 attackScale = obj->part->powScale;
            s32 defense = target->part->def;
            u16 defenseScale = target->part->defScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch (gWorld->turnFlags.bits.brosLevel + 1)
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
        case HIT_MARIO | HIT_HAND | HIT_BROS:
        {
            s32 kind = HIT_GET_STEP(hit);
            s32 attack = obj->part->pow;
            u16 attackScale = obj->part->powScale;
            s32 defense = target->part->def;
            u16 defenseScale = target->part->defScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch (gWorld->turnFlags.bits.brosLevel + 1)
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
                scale = obj->work.press.hits * 0.1 * 256.0;
                break;
            case 4:
                scale = obj->work.press.hits * 0.25 * 256.0;
                break;
            case 5:
                scale = obj->work.press.hits * 0.45 * 256.0;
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
        case HIT_LUIGI | HIT_JUMP | HIT_BROS:
        {
            s32 kind = HIT_GET_STEP(hit);
            s32 attack = obj->part->pow;
            u16 attackScale = obj->part->powScale;
            s32 defense = target->part->def;
            u16 defenseScale = target->part->defScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch (gWorld->turnFlags.bits.brosLevel + 1)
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
        case HIT_LUIGI | HIT_HAMMER | HIT_BROS:
        {
            s32 kind = HIT_GET_STEP(hit);
            s32 attack = obj->part->pow;
            u16 attackScale = obj->part->powScale;
            s32 defense = target->part->def;
            u16 defenseScale = target->part->defScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch (gWorld->turnFlags.bits.brosLevel + 1)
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
        case HIT_LUIGI | HIT_HAMMER | HIT_BROS | HIT_SECOND:
        {
            s32 kind = HIT_GET_STEP(hit);
            s32 attack = obj->part->pow;
            u16 attackScale = obj->part->powScale;
            s32 defense = target->part->def;
            u16 defenseScale = target->part->defScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch (gWorld->turnFlags.bits.brosLevel + 1)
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
        case HIT_LUIGI | HIT_HAND | HIT_BROS:
        {
            s32 kind = HIT_GET_STEP(hit);
            s32 attack = obj->part->pow;
            u16 attackScale = obj->part->powScale;
            s32 defense = target->part->def;
            u16 defenseScale = target->part->defScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch (gWorld->turnFlags.bits.brosLevel + 1)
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
        case HIT_LUIGI | HIT_JUMP | HIT_BROS | HIT_SECOND:
        case HIT_MARIO | HIT_HAMMER | HIT_BROS | HIT_SECOND:
        case HIT_MARIO | HIT_HAND | HIT_BROS | HIT_SECOND:
        case HIT_LUIGI | HIT_HAND | HIT_BROS | HIT_SECOND:
        case 0x48:
        case 0x49:
        case 0x4A:
        case 0x4B:
        case 0x4C:
        case 0x4D:
            return 1;
        }
    }
    else if (type == HIT_COUNTER)
    {
        s32 mult;
        s32 attack;
        u16 attackScale;
        s32 defense;
        u16 defenseScale;
        s32 damage;

        if (part->gearEffect[0] == GEAR_EFFECT_COUNTER)
            mult = 0x1C0;
        else
            mult = 0;
        attack = part->pow;
        attackScale = part->powScale;
        defense = target->part->def;
        defenseScale = target->part->defScale;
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
    else if (type == HIT_SOLO)
    {
        s32 mult;

        switch (hit & (HIT_LUIGI | HIT_WEAPON | HIT_STEP(3)))
        {
        case HIT_MARIO | HIT_JUMP | HIT_STEP(0):
            mult = 0x99;
            break;
        case HIT_MARIO | HIT_JUMP | HIT_STEP(1):
            mult = 0x133;
            break;
        case HIT_MARIO | HIT_JUMP | HIT_STEP(2):
            mult = 0x24C;
            break;
        case HIT_LUIGI | HIT_JUMP | HIT_STEP(0):
            mult = 0x99;
            break;
        case HIT_LUIGI | HIT_JUMP | HIT_STEP(1):
            mult = 0x100;
            break;
        case HIT_LUIGI | HIT_JUMP | HIT_STEP(2):
            mult = 0x200;
            break;
        case HIT_MARIO | HIT_HAMMER | HIT_STEP(0):
            mult = 0x66;
            break;
        case HIT_MARIO | HIT_HAMMER | HIT_STEP(1):
            mult = (((u32)rand_below(3, mt19937_next()) * 0.1 + 0.9) *
                        (1 - test_flag(gSaveData->roomFlags, NULL, 0x204)) +
                    ((u32)rand_below(3, mt19937_next()) * 0.2 + 0.8) *
                        (test_flag(gSaveData->roomFlags, NULL, 0x204) -
                         test_flag(gSaveData->roomFlags, NULL, 0x205)) +
                    ((u32)rand_below(3, mt19937_next()) * 0.25 + 0.8) *
                        test_flag(gSaveData->roomFlags, NULL, 0x205)) *
                   256.0;
            break;
        case HIT_MARIO | HIT_HAMMER | HIT_STEP(2):
            mult = 0x219;
            break;
        case HIT_LUIGI | HIT_HAMMER | HIT_STEP(0):
            mult = 0x66;
            break;
        case HIT_LUIGI | HIT_HAMMER | HIT_STEP(1):
            mult = (((u32)rand_below(3, mt19937_next()) * 0.15 + 1.0) *
                        (1 - test_flag(gSaveData->roomFlags, NULL, 0x204)) +
                    ((u32)rand_below(3, mt19937_next()) * 0.23 + 0.9) *
                        (test_flag(gSaveData->roomFlags, NULL, 0x204) -
                         test_flag(gSaveData->roomFlags, NULL, 0x205)) +
                    ((u32)rand_below(3, mt19937_next()) * 0.3 + 0.8) *
                        test_flag(gSaveData->roomFlags, NULL, 0x205)) *
                   256.0;
            break;
        case HIT_LUIGI | HIT_HAMMER | HIT_STEP(2):
            mult = 0x280;
            break;
        case HIT_MARIO | HIT_HAND | HIT_STEP(0):
            mult = 0x4C;
            break;
        case HIT_MARIO | HIT_HAND | HIT_STEP(1):
            mult = 0x126;
            break;
        case HIT_MARIO | HIT_HAND | HIT_STEP(2):
            mult = 0x233;
            break;
        case HIT_LUIGI | HIT_HAND | HIT_STEP(0):
            mult = 0x4C;
            break;
        case HIT_LUIGI | HIT_HAND | HIT_STEP(1):
            mult = 0x126;
            break;
        case HIT_LUIGI | HIT_HAND | HIT_STEP(2):
            mult = 0x233;
            break;
        default:
            return 0;
        }
        return plain_damage(obj, target, mult);
    }
    return 0;
}
