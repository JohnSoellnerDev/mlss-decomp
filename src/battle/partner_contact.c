/* The hits of a battle: how much damage an attack does, what else it does to the target (statuses, items, HP
 * for the attacker) and what is shown of it. */

#include "global.h"
#include "struct/party.h"
#include "struct/world.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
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
#include "actor/actor_inline.h"
#include "battle/battle_display.h"

/* Which hammers the bros have (test_flag) */
#define FLAG_SUPER_HAMMERS 0x204
#define FLAG_ULTRA_HAMMERS 0x205

/* A battler's stache as 8.8 fixed point */
static inline s32 strength_8_8(struct ActorPart *p)
{
    return p->stache << 8;
}

/* A bro's attack hits a battler: takes the damage off its HP, shows the number and gives it the statuses of the
 * hit (the HIT_ bits). Returns 0 when it was hit, -1 when that beat it, and 1 or 2 when it avoided or blocked
 * it (1: a jump landed on spikes). */
s32 bro_attack_hit(struct Actor *actor, struct Actor *target, s32 unusedX, s32 unusedZ, s32 hit)
{
    struct ActorPart *attacker;
    struct ActorPart *victim;
    s32 scale;
    s32 pose;
    s32 popupKind;
    s32 roll;
    const struct PartTemplate *template;
    s32 code;
    s32 val;
    s32 power;
    s32 kind;
    s32 luckPct;
    s32 x;
    s32 z;
    s32 factor;
    s32 targetLevel;
    s32 targetStrength;
    s32 actorStrength;
    s32 range;
    s32 q;

    attacker = actor->part;
    victim = target->part;
    gWorld->hitFlags.bits.fixedDamage = 0;
    if (victim->body.mode.bits.side != SIDE_HERO && victim->body.mode.bits.side != SIDE_ENEMY)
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
    pose = 0;
    if (target->mode.bits.side == SIDE_ENEMY)
    {
        const struct Attack *attack = target->attack;

        if (attack != NULL && (hit & HIT_WEAPON) == HIT_JUMP && (attack->flags9 & 0x80) == 0)
        {
            return 2;
        }
    }
    if (&victim->body == target && victim->body.mode.bits.side == SIDE_ENEMY)
    {
        if (!(hit & HIT_AS_JUMP))
            kind = (hit & HIT_AS_HAMMER) ? 1 : 2;
        else
            kind = 0;
        code = part_reaction_to(victim, kind);
        if (code == REACTION_AVOID)
        {
            if ((hit & HIT_WEAPON) == HIT_JUMP)
            {
                if (actor->part->gearEffect[0] != GEAR_EFFECT_SPINY_JUMP && !(hit & HIT_PIERCES))
                {
                    /* the hero lands on spikes */
                    hit_apply(target, actor, rand_below(3, mt19937_next()) + 1, 2, actor->posX / 256,
                              actor->posZ / 256, hit & HIT_PIERCES);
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
                        target->state = actor_spring_home_delayed;
                    battle_word_show(6, actor, -0x20, -0x18);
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

    template = victim->template;
    popupKind = 0;
    if (power <= 0)
    {
        if ((hit & HIT_KIND) == HIT_COUNTER)
        {
            pose = 0;
        }
        else if ((hit & HIT_KIND) == HIT_BROS)
        {
            pose = HIT_GET_STEP(hit);
        }
        else
        {
            u8 n = HIT_GET_STEP(hit);

            if (n == 1)
            {
                pose = 0;
            }
            else if (n == 0)
            {
                pose = 1;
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
            popupKind = 2;
        }
        else if (((hit & HIT_FIRE) != 0 && template->element.bits.fire == ELEMENT_HEALS) ||
                 ((hit & HIT_THUNDER) != 0 && template->element.bits.thunder == ELEMENT_HEALS))
        {
            popupKind = 3;
        }
        else if ((hit & HIT_KIND) == HIT_SOLO && pose == 0)
        {
            roll = rand_below(0x64, mt19937_next());
            kind = attacker->stache;
            if (attacker->gearEffect[0] == GEAR_EFFECT_LUCKY_HITS)
            {
                power = kind * 0x133;
            }
            else
            {
                power = kind << 8;
            }
            val = attacker->level << 8;
            targetLevel = victim->level << 8;
            template = (void *)&victim->stache; /* in the variable of the template, or the registers differ */
            targetStrength = *(s16 *)template << 8;
            actorStrength = strength_8_8(attacker);
            if (targetLevel == 0x6300)
            {
                luckPct = 0;
            }
            else
            {
                range = targetLevel * 25;
                code = range / 256;
                if (val <= code + targetLevel + 1 && val >= targetLevel - code - 1)
                {
                    q = (actorStrength * 0xA00 / targetStrength) / 0x100;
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
                        q = (actorStrength * 0xC00 / targetStrength) / 0x100;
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
                        q = (actorStrength * 0x600 / targetStrength) / 0x100;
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
                luckPct = q;
                if (power != actorStrength)
                {
                    luckPct += 0xF;
                    if (luckPct > 0x19)
                    {
                        luckPct = 0x19;
                    }
                }
            }

            if (roll < (u32)luckPct)
            {
                pose = 2;
                hit = (hit & ~HIT_STEP(3)) | HIT_STEP(pose);
                popupKind = 1;
            }
        }

        factor = bro_attack_damage(actor, target, hit);

        power = (factor * scale) / 0x100;
        switch (popupKind)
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
    hit_apply(actor, target, power, pose, x, z, popupKind);

    if ((hit & HIT_KIND) == HIT_SOLO && pose != 1)
    {
        kind = attacker->gearEffect[0];
        if ((kind == GEAR_EFFECT_HEAL_JUMP && (hit & HIT_WEAPON) == HIT_JUMP) ||
            (kind == GEAR_EFFECT_HEAL_HAMMER && (hit & HIT_WEAPON) == HIT_HAMMER) ||
            (kind == GEAR_EFFECT_HEAL_HAND && (hit &= HIT_WEAPON) == HIT_HAND))
        {
            gWorld->drainDamage = target->damage;
        }
    }

    if (!victim->battleFlags.bits.staysUp && victim->hp == 0)
    {
        enemy_defeat(&victim->body);
        victim->status = 0;
        return -1;
    }
    return 0;
}

/* An enemy's attack hits a battler, for 0.4 of its power less 0.2 of his DEF, at least 1. `kind` says how the
 * bro was touched and picks his hurt pose; with 3 he is thrown up. Also a handler for contacts
 * (Actor.handlers). */
s32 enemy_attack_hit(struct Actor *enemy, struct Actor *target, s32 kind)
{
    s32 amount;
    s32 reduced;
    s32 pose;
    s32 power;
    s32 powerScale;
    s32 resist;
    s32 resistScale;

    switch (target->part->body.mode.byte & MODE_SIDE)
    {
    case SIDE_HERO << 1:
    case SIDE_ENEMY << 1:
        break;
    default:
        return 1;
    }
    power = ((const struct EnemyAttack *)enemy->attack)->power;
    powerScale = enemy->part->powScale;
    resist = target->part->def;
    resistScale = target->part->defScale;
    amount = power * 0x66;
    amount = (amount * powerScale) / 0x100;
    reduced = resist * 0x33;
    amount -= (reduced * resistScale) / 0x100;
    amount /= 0x100;
    if (amount <= 0)
        amount = 1;
    pose = 0;
    if (kind == 2)
    {
        target->dh = pose;
    }
    else if (kind == 1)
    {
        target->dh = pose;
        pose = 1;
    }
    else if (kind == 3)
    {
        target->dh += 0x400;
        pose = 2;
    }
    else
    {
        target->dh = pose;
    }
    hit_apply(enemy, target, amount, pose, target->posX / 0x100, target->posZ / 0x100, 0);
    if (!target->part->battleFlags.bits.staysUp && target->part->hp == 0)
    {
        enemy_defeat(target);
        target->part->status = 0;
        return 1;
    }
    if (enemy->attack != NULL && (enemy->attack->flags8 & 0x80) != 0 && enemy->onHit != NULL)
        enemy->state = enemy->onHit;
    if (target->child != NULL)
        actor_release(target->child);
    if (target->handlers[0] != NULL)
        target->handlers[0](target, enemy, 0);
    return 1;
}

/* The HP a poisoned battler loses in its turn: 2-6 under STATUS_POISON_SHORT, 4-12 under STATUS_POISON, twice
 * that with doubleDamage. */
u32 poison_hurt(struct Actor *actor)
{
    struct ActorPart *battler = actor->part;
    s32 amount;

    if (battler->turns.b.byte0.bits.poison)
        amount = rand_below(5, mt19937_next()) + 2;
    else
        amount = rand_below(9, mt19937_next()) + 4;
    if (gWorld->flags.bits.doubleDamage)
        amount *= 2;
    if (battler->hp - amount < 0)
        battler->hp = 0;
    else
        battler->hp -= amount;
    if (!battler->battleFlags.bits.staysUp && battler->hp == 0)
    {
        enemy_defeat(actor);
        battler->status = 0;
    }
    actor->damage = amount;
    actor->popupKind = 4;
    actor->popupX = actor->posX / 0x100 + actor->part->setup->ofsX;
    actor->popupY.start = actor->posY / 0x100 + actor->part->setup->ofsY;
    actor->popupZ = actor->posZ / 0x100 + actor->part->setup->ofsZ;
    if (battler->id < 0)
    {
        actor->jumpInit = 0x2020;
        if (battler->hp == 0)
        {
            gWorld->ko.bits.state = KO_DOWN;
            gWorld->ko.bits.hero = ~battler->id;
        }
        play_sound(battler->id == PART_ID_MARIO ? 0xE7 : 0x14D, -1);
    }
    else
    {
        actor->jumpInit = 0x193;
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

/* Takes the damage of a hit off the target's HP (negative: heals it) and notes what actor_show_hit is to show.
 * `row` is the row of Attack.codes, or for a bro the column of gHeroPoseSprites. */
void hit_apply(struct Actor *attacker, struct Actor *target, s32 amount, s32 row, s32 popupX, s32 popupZ,
               s32 popupKind)
{
    struct ActorPart *attackerPart;
    const u16 *codes;

    if (target->part == NULL)
    {
        gWorld->hitFlags.bits.fixedDamage = 0;
        return;
    }
    if (target->part->id < 0)
    {
        gWorld->hitFlags.bits.fixedDamage = 0;
        hit_apply_to_bro(attacker, target, amount, row, popupX, popupZ, 0);
        return;
    }
    if (!gWorld->hitFlags.bits.fixedDamage)
    {
        attackerPart = attacker->part;
        if (attackerPart->onceScale != 0)
        {
            amount = amount * attackerPart->onceScale / 0x100;
            attackerPart->onceScale = 0;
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
            status_inflict(target->part, attacker->hitStatus, attacker->statusArg.bits.value,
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
            target->jumpInit = codes[row];
        else
            target->jumpInit = codes[0];
    }
    target->damage = amount;
    target->popupKind = popupKind;
    target->popupX = popupX;
    target->popupY.start = target->posY / 0x100;
    target->popupZ = popupZ;
}

/* The same for a bro: he can go down, and a bro who was tripped gets up by it. */
void hit_apply_to_bro(struct Actor *attacker, struct Actor *target, s32 damage, s32 column, s32 popupX,
                      s32 popupZ, s32 popupKind)
{
    struct ActorPart *part = target->part;
    struct ActorPart *attackerPart;
    s32 kind;
    const struct Attack *attack;
    u16 before;

    if (part == NULL)
        return;
    kind = part->id;
    if (kind == PART_ID_LUIGI)
        attacker->touchFlags.bits.hitLuigi = 1;
    if (kind == PART_ID_MARIO)
        attacker->touchFlags.bits.hitMario = 1;
    target->mode.bits.hurt = 1;
    attackerPart = attacker->part;
    if (attackerPart->onceScale != 0)
    {
        damage = damage * attackerPart->onceScale / 0x100;
        attackerPart->onceScale = 0;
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
    attack = attacker->attack;
    target->jumpInit =
        attack != NULL ? gHeroPoseSprites[gWorld->brosFlags.bits.carrying][attack->codes[0]][column] : 0;
    if (attack != NULL && attack->codes[0] != 0)
    {
        if (kind == PART_ID_MARIO)
            play_sound(0x73, -1);
        if (kind == PART_ID_LUIGI)
            play_sound(0x73, -1);
    }
    else if (kind == PART_ID_MARIO)
        play_sound(0x72, -1);
    else if (kind == PART_ID_LUIGI)
        play_sound(0x72, -1);
    before = part->status;
    if (part->hp != 0 && attacker->hitStatus != 0 &&
        (u8)status_inflict(part, attacker->hitStatus, attacker->statusArg.bits.value, attacker->statusExtra))
    {
        switch (attacker->hitStatus)
        {
        case STATUS_POISON_SHORT:
        case STATUS_POISON:
            if ((before & attacker->hitStatus) == 0)
                hero_hurt_start(target, attacker->hitStatus);
            break;
        case STATUS_DOWN:
        case STATUS_TRIPPED:
            hero_hurt_start(target, attacker->hitStatus);
            break;
        }
    }
    if (before & STATUS_TRIPPED)
    {
        part->status &= ~STATUS_NO_TURN;
        part->turns.bits.down = 0;
    }
    target->attacker = attacker;
    target->damage = damage;
    target->popupKind = popupKind;
    target->popupX = popupX;
    target->popupY.start = target->posY / 0x100;
    target->popupZ = popupZ;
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

/* Starts the damage of a Bros. Attack: declares `kind` (which hit of the attack it is), the factor for the level
 * the player picked (8.8), the damage of the two battlers' stats, and `scale`, which the attack sets for the hit. */
#define BROS_ATTACK_BASE(slow, normal, expert)       \
    s32 kind = HIT_GET_STEP(hit);                    \
    s32 attack = obj->part->pow;                     \
    u16 attackScale = obj->part->powScale;           \
    s32 defense = target->part->def;                 \
    u16 defenseScale = target->part->defScale;       \
    s32 factor;                                      \
    s32 damage;                                      \
    s32 scale;                                       \
                                                     \
    switch (gWorld->turnFlags.bits.brosLevel + 1)    \
    {                                                \
    case 1:                                          \
        factor = slow;                               \
        break;                                       \
    case 2:                                          \
        factor = normal;                             \
        break;                                       \
    case 3:                                          \
        factor = expert;                             \
        break;                                       \
    default:                                         \
        factor = 1;                                  \
        break;                                       \
    }                                                \
    damage = attack * 0x66;                          \
    damage = damage * attackScale / 0x100;           \
    damage -= defenseScale * 0x33 * defense / 0x100; \
    if (damage <= 0x1FF)                             \
    {                                                \
        damage = 0x200;                              \
    }

/* The end of it: the damage in whole points, at least 1 */
#define RETURN_BROS_DAMAGE(scale)     \
    scale = damage * scale / 0x100;   \
    scale = scale * factor / 0x10000; \
    if (scale <= 0)                   \
        scale = 1;                    \
    return scale

/* The damage of a bro's attack: 0.4 of his POW less 0.2 of the target's DEF, times a factor for the attack and
 * how well it was timed. A Bros. Attack has one more for its level (slow, normal, expert) and does at least 2
 * before both. */
s32 bro_attack_damage(struct Actor *obj, struct Actor *target, s32 hit)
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
            BROS_ATTACK_BASE(0xF5, 0x133, 0x170);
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
            RETURN_BROS_DAMAGE(scale);
        }
        case HIT_MARIO | HIT_JUMP | HIT_BROS | HIT_SECOND:
        {
            BROS_ATTACK_BASE(0xF5, 0x133, 0x170);
            switch (kind)
            {
            case 0:
                scale = 0x80;
                break;
            case 1:
                scale = 0x80;
                break;
            case 2:
                scale = gWorld->slots[SLOT_MARIO]->body.target == gWorld->slots[SLOT_LUIGI]->body.target
                            ? 0x180
                            : 0x100;
                break;
            case 3:
                scale = gWorld->slots[SLOT_MARIO]->body.target == gWorld->slots[SLOT_LUIGI]->body.target
                            ? 0x280
                            : 0x180;
                break;
            case 4:
                scale = gWorld->slots[SLOT_MARIO]->body.target == gWorld->slots[SLOT_LUIGI]->body.target
                            ? 0x180
                            : 0x100;
                break;
            case 5:
                scale = gWorld->slots[SLOT_MARIO]->body.target == gWorld->slots[SLOT_LUIGI]->body.target
                            ? 0x300
                            : 0x200;
                break;
            case 6:
                scale = gWorld->slots[SLOT_MARIO]->body.target == gWorld->slots[SLOT_LUIGI]->body.target
                            ? 0x180
                            : 0x100;
                break;
            case 7:
                scale = gWorld->slots[SLOT_MARIO]->body.target == gWorld->slots[SLOT_LUIGI]->body.target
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
            RETURN_BROS_DAMAGE(scale);
        }
        case HIT_MARIO | HIT_HAMMER | HIT_BROS:
        {
            BROS_ATTACK_BASE(0xCC, 0x100, 0x133);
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
            RETURN_BROS_DAMAGE(scale);
        }
        case HIT_MARIO | HIT_HAND | HIT_BROS:
        {
            BROS_ATTACK_BASE(0xCC, 0xE6, 0x100);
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
            RETURN_BROS_DAMAGE(scale);
        }
        case HIT_LUIGI | HIT_JUMP | HIT_BROS:
        {
            BROS_ATTACK_BASE(0xCC, 0x100, 0x133);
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
            RETURN_BROS_DAMAGE(scale);
        }
        case HIT_LUIGI | HIT_HAMMER | HIT_BROS:
        {
            BROS_ATTACK_BASE(0xF5, 0x133, 0x170);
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
            RETURN_BROS_DAMAGE(scale);
        }
        case HIT_LUIGI | HIT_HAMMER | HIT_BROS | HIT_SECOND:
        {
            BROS_ATTACK_BASE(0xF5, 0x133, 0x170);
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
            RETURN_BROS_DAMAGE(scale);
        }
        case HIT_LUIGI | HIT_HAND | HIT_BROS:
        {
            BROS_ATTACK_BASE(0xCC, 0x100, 0x133);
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
            RETURN_BROS_DAMAGE(scale);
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

        if (part->gearEffect[0] == GEAR_EFFECT_COUNTER)
            mult = 0x1C0;
        else
            mult = 0;
        return counter_damage(obj, target, mult);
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
                        (1 - test_flag(gSaveData->roomFlags, NULL, FLAG_SUPER_HAMMERS)) +
                    ((u32)rand_below(3, mt19937_next()) * 0.2 + 0.8) *
                        (test_flag(gSaveData->roomFlags, NULL, FLAG_SUPER_HAMMERS) -
                         test_flag(gSaveData->roomFlags, NULL, FLAG_ULTRA_HAMMERS)) +
                    ((u32)rand_below(3, mt19937_next()) * 0.25 + 0.8) *
                        test_flag(gSaveData->roomFlags, NULL, FLAG_ULTRA_HAMMERS)) *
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
                        (1 - test_flag(gSaveData->roomFlags, NULL, FLAG_SUPER_HAMMERS)) +
                    ((u32)rand_below(3, mt19937_next()) * 0.23 + 0.9) *
                        (test_flag(gSaveData->roomFlags, NULL, FLAG_SUPER_HAMMERS) -
                         test_flag(gSaveData->roomFlags, NULL, FLAG_ULTRA_HAMMERS)) +
                    ((u32)rand_below(3, mt19937_next()) * 0.3 + 0.8) *
                        test_flag(gSaveData->roomFlags, NULL, FLAG_ULTRA_HAMMERS)) *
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
