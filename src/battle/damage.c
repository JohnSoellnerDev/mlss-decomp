/* The hits of a battle: how much damage an attack does, what else it does to the target (statuses, items, HP
 * for the attacker) and what is shown of it. */

#include "global.h"
#include "battle/actor.h"
#include "battle/actor_inline.h"
#include "battle/battle_draw.h"
#include "battle/battle_engine.h"
#include "battle/battle_sprites.h"
#include "battle/damage.h"
#include "battle/status.h"
#include "math/mt19937.h"
#include "script/battle_values.h"
#include "script/script_vars.h"
#include "struct/actor.h"
#include "struct/actor_part.h"
#include "struct/battle_sound.h"
#include "struct/bros_attack.h"
#include "struct/game_vars.h"
#include "struct/items.h"
#include "struct/map_units.h"
#include "struct/part_template.h"
#include "struct/party.h"
#include "struct/script.h"
#include "struct/world.h"
#include "system/interwork_glue.h"
#include "system/sound.h"

/* A battler's stache as 8.8 fixed point */
static inline s32 stache_8_8(struct ActorPart *p)
{
    return p->stache << 8;
}

/* An enemy that avoided the hammer or the hand jumps back, up and away with the same speed */
#define JUMP_AWAY(actor, speed) \
    do                          \
    {                           \
        (actor)->u.dx = speed;  \
        (actor)->dh = -(speed); \
    } while (0)

/* The chance of a lucky hit stays from `lowest` to `highest`; `cap` is what it gets above that. */
#define LUCK_LIMITS(q, lowest, highest, cap) \
    if (q < lowest)                          \
        q = lowest;                          \
    if (q > highest)                         \
    {                                        \
        q = cap;                             \
    }

/* A bro's attack hits a battler: takes the damage off its HP, shows the number and gives it the statuses of
 * the hit (the HIT_ bits). Returns an enum AttackResult. */
s32 bro_attack_hit(struct Actor *actor, struct Actor *target, s32 unusedX, s32 unusedZ, s32 hit)
{
    struct ActorPart *attacker;
    struct ActorPart *victim;
    s32 scale;
    s32 row;
    s32 popupKind;
    s32 roll;
    const struct PartTemplate *template;
    s32 code;
    s32 power;
    s32 kind;
    s32 luckPct;
    s32 x;
    s32 z;
    s32 factor;

    attacker = actor->part;
    victim = target->part;
    gWorld->hitFlags.fixedDamage = 0;

    if (victim->body.mode.side != SIDE_HERO && victim->body.mode.side != SIDE_ENEMY)
        return ATTACK_BEATS;

    if (target->sprite == 0)
        target = &target->part->body;

    gWorld->hitFlags.landedOn = (hit & HIT_LANDS_ON) != 0;
    power = -1;
    scale = FIXED(1);
    row = 0;

    if (target->mode.side == SIDE_ENEMY)
    {
        const struct Attack *attack = target->attack;

        if (attack != NULL && (hit & HIT_WEAPON) == HIT_JUMP && (attack->openFlags & ATTACK_OPEN) == 0)
            return ATTACK_AVOIDED;
    }

    if (&victim->body == target && victim->body.mode.side == SIDE_ENEMY)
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
                if (actor->part->gearEffect[WORN_BADGE] != GEAR_EFFECT_SPINY_JUMP && !(hit & HIT_PIERCES))
                {
                    /* the hero lands on spikes */
                    hit_apply(target, actor, rand_below(3, mt19937_next()) + 1, HURT_UPWARDS,
                              TO_PIXELS(actor->posX), TO_PIXELS(actor->posZ), hit & HIT_PIERCES);
                }
                else
                {
                    scale = FIXED(2);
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

                    battle_word_show(WORD_MISS, actor, -32, -24);

                    if (HIT_GET_STEP(hit) == 1)
                    {
                        target->timer = 5;
                        JUMP_AWAY(target, FIXED(1.4));
                    }
                    else
                    {
                        target->timer = 2;
                        JUMP_AWAY(target, ONE_PIXEL);
                    }

                    code |= 4;
                }
            }
        }

        if (code == REACTION_IMMUNE)
        {
            gWorld->hitFlags.fixedDamage = 1;
            power = 1;
            code = 0;
        }

        if (code > 0)
        {
            gWorld->hitFlags.fixedDamage = 0;
            return code == REACTION_AVOID ? ATTACK_ON_SPIKES : ATTACK_AVOIDED;
        }
    }

    template = victim->template;
    popupKind = POPUP_NORMAL;

    if (power <= 0)
    {
        if ((hit & HIT_KIND) == HIT_COUNTER)
        {
            row = 0;
        }
        else if ((hit & HIT_KIND) == HIT_BROS)
        {
            row = HIT_GET_STEP(hit);
        }
        else
        {
            u8 n = HIT_GET_STEP(hit);

            if (n == 1)
                row = 0;
            else if (n == 0)
                row = 1;
        }

        switch (hit & HIT_EXTRA)
        {
        case HIT_DROPS_ITEM:
            if (target->part->turns.dropState == 0u)
            {
                if (template->dropWeight0 <=
                    rand_below(template->dropWeight0 + template->dropWeight1, mt19937_next()))
                {
                    target->part->turns.dropState = 2;
                    battle_change_goods(template->dropItem0, 1);
                }
                else
                {
                    target->part->turns.dropState = 1;
                    battle_change_goods(template->dropItem1, 1);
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

        if (((hit & HIT_FIRE) != 0 && template->element.fire == ELEMENT_WEAK) ||
            ((hit & HIT_THUNDER) != 0 && template->element.thunder == ELEMENT_WEAK))
        {
            popupKind = POPUP_CRITICAL;
        }
        else if (((hit & HIT_FIRE) != 0 && template->element.fire == ELEMENT_HEALS) ||
                 ((hit & HIT_THUNDER) != 0 && template->element.thunder == ELEMENT_HEALS))
        {
            popupKind = POPUP_HEALS;
        }
        else if ((hit & HIT_KIND) == HIT_SOLO && row == 0)
        {
            s32 ownLevel;
            s32 targetLevel;
            s32 targetStache;
            s32 ownStache;
            s32 margin;
            s32 chance;

            roll = rand_below(100, mt19937_next());
            kind = attacker->stache;

            if (attacker->gearEffect[WORN_BADGE] == GEAR_EFFECT_LUCKY_HITS)
                power = kind * FIXED(1.2);
            else
                power = kind << 8;

            ownLevel = attacker->level << 8;
            targetLevel = victim->level << 8;
            template = (void *)&victim->stache; /* only the registers need this variable */
            targetStache = *(s16 *)template << 8;
            ownStache = stache_8_8(attacker);

            if (targetLevel == FIXED(LEVEL_MAX))
            {
                luckPct = 0;
            }
            else
            {
                margin = targetLevel * 25;
                code = margin / 256;
                if (ownLevel <= code + targetLevel + 1 && ownLevel >= targetLevel - code - 1)
                {
                    chance = (ownStache * FIXED(10) / targetStache) / 256;
                    LUCK_LIMITS(chance, 6, 16, 15);
                }
                else
                {
                    margin = targetLevel / 4;
                    if (ownLevel <= margin + targetLevel + 2 && ownLevel >= targetLevel - margin - 2)
                    {
                        chance = (ownStache * FIXED(12) / targetStache) / 256;
                        LUCK_LIMITS(chance, 10, 20, 20);
                    }
                    else
                    {
                        chance = (ownStache * FIXED(6) / targetStache) / 256;
                        LUCK_LIMITS(chance, 4, 10, 10);
                    }
                }

                luckPct = chance;

                if (power != ownStache)
                {
                    luckPct += 15;
                    if (luckPct > 25)
                        luckPct = 25;
                }
            }

            if (roll < (u32)luckPct)
            {
                row = 2;
                hit = (hit & ~HIT_STEP(3)) | HIT_STEP(row);
                popupKind = POPUP_LUCKY;
            }
        }

        factor = bro_attack_damage(actor, target, hit);

        power = (factor * scale) / 256;

        switch (popupKind)
        {
        case POPUP_CRITICAL:
            power *= 2;
            break;
        case POPUP_HEALS:
            power = -power;
            break;
        }
    }

    if ((hit & HIT_POPUP_ON_BODY) != 0)
    {
        x = TO_PIXELS(target->posX) + target->ofsX;
        z = TO_PIXELS(target->posZ) + target->ofsZ;
    }
    else
    {
        x = TO_PIXELS(target->posX) + target->ofsX;
        z = 0;
    }

    hit_apply(actor, target, power, row, x, z, popupKind);

    if ((hit & HIT_KIND) == HIT_SOLO && row != 1)
    {
        kind = attacker->gearEffect[WORN_BADGE];
        if ((kind == GEAR_EFFECT_HEAL_JUMP && (hit & HIT_WEAPON) == HIT_JUMP) ||
            (kind == GEAR_EFFECT_HEAL_HAMMER && (hit & HIT_WEAPON) == HIT_HAMMER) ||
            (kind == GEAR_EFFECT_HEAL_HAND && (hit &= HIT_WEAPON) == HIT_HAND))
        {
            gWorld->drainDamage = target->damage;
        }
    }

    if (!victim->battleFlags.staysUp && victim->hp == 0)
    {
        enemy_defeat(&victim->body);
        victim->status = 0;
        return ATTACK_BEATS;
    }

    return ATTACK_HITS;
}

/* An enemy's attack hits a battler, for 0.4 of its power less 0.2 of his DEF, at least 1. `face` says
 * where the bro touched it and picks his hurt pose; on top of it he is thrown up. Also a handler for contacts
 * (Actor.handlers). */
s32 enemy_attack_hit(struct Actor *enemy, struct Actor *target, s32 face)
{
    s32 amount;
    s32 reduced;
    s32 pose;
    s32 power;
    s32 powerScale;
    s32 resist;
    s32 resistScale;

    if (!ACTOR_ACTIVE(&target->part->body))
        return 1;

    power = ((const struct EnemyAttack *)enemy->attack)->power;
    powerScale = enemy->part->powScale;
    resist = target->part->def;
    resistScale = target->part->defScale;
    amount = power * FIXED(0.4);
    amount = (amount * powerScale) / 256;
    reduced = resist * FIXED(0.2);
    amount -= (reduced * resistScale) / 256;
    amount /= 256;
    if (amount <= 0)
        amount = 1;

    pose = HURT_BACKWARDS;

    if (face == FACE_LEFT)
    {
        target->dh = pose;
    }
    else if (face == FACE_RIGHT)
    {
        target->dh = pose;
        pose = HURT_FORWARDS;
    }
    else if (face == FACE_TOP)
    {
        target->dh += PIXELS(4);
        pose = HURT_UPWARDS;
    }
    else
    {
        target->dh = pose;
    }

    hit_apply(enemy, target, amount, pose, TO_PIXELS(target->posX), TO_PIXELS(target->posZ), 0);
    if (!target->part->battleFlags.staysUp && target->part->hp == 0)
    {
        enemy_defeat(target);
        target->part->status = 0;
        return 1;
    }

    if (enemy->attack != NULL && (enemy->attack->hitFlags & ATTACK_RUNS_ON_HIT) != 0 && enemy->onHit != NULL)
        enemy->state = enemy->onHit;
    if (target->child != NULL)
        actor_release(target->child);
    if (target->handlers[CONTACT_BODY] != NULL)
        target->handlers[CONTACT_BODY](target, enemy, 0);

    return 1;
}

/* The HP a poisoned battler loses in its turn: 2-6 under STATUS_POISON_SHORT, 4-12 under STATUS_POISON, twice
 * that with doubleDamage. */
u32 poison_hurt(struct Actor *actor)
{
    struct ActorPart *battler = actor->part;
    s32 amount;

    if (battler->turns.poison != 0u)
        amount = rand_below(5, mt19937_next()) + 2;
    else
        amount = rand_below(9, mt19937_next()) + 4;

    if (gWorld->flags.doubleDamage)
        amount *= 2;
    if (battler->hp - amount < 0)
        battler->hp = 0;
    else
        battler->hp -= amount;

    if (!battler->battleFlags.staysUp && battler->hp == 0)
    {
        enemy_defeat(actor);
        battler->status = 0;
    }

    actor->damage = amount;
    actor->popupKind = POPUP_POISON;
    actor->popupX = TO_PIXELS(actor->posX) + actor->part->setup->ofsX;
    actor->popupY.start = TO_PIXELS(actor->posY) + actor->part->setup->ofsY;
    actor->popupZ = TO_PIXELS(actor->posZ) + actor->part->setup->ofsZ;

    if (battler->id < 0)
    {
        actor->hitEffect = SPRITE_MARIO_POISON_HURTS;

        if (battler->hp == 0)
        {
            gWorld->ko.state = KO_DOWN;
            gWorld->ko.hero = ~battler->id;
        }

        play_sound(battler->id == PART_ID_MARIO ? SE_MARIO_OUCH : SE_LUIGI_OUCH, -1);
    }
    else
    {
        actor->hitEffect = HIT_EFFECT_DEFAULT;
    }

    return 1;
}

/* GEAR_EFFECT_MUSHROOM_POW: `value` plus 0.2, 0.2, 0.25 and 0.3 for each of the four kinds of Mushrooms
 * carried; minus it when `sub` is set. */
static inline s32 mushroom_bonus(s32 value, s32 sub)
{
    s32 first =
        (gParty->items[ITEM_MUSHROOM] != ITEM_NEVER_HAD) ? gParty->items[ITEM_MUSHROOM] * FIXED(0.2) : 0;
    s32 sum = first;

    if (gParty->items[ITEM_SUPER_MUSHROOM] != ITEM_NEVER_HAD)
        sum += gParty->items[ITEM_SUPER_MUSHROOM] * FIXED(0.2);
    if (gParty->items[ITEM_ULTRA_MUSHROOM] != ITEM_NEVER_HAD)
        sum += gParty->items[ITEM_ULTRA_MUSHROOM] * FIXED(0.25);

    if (sub)
    {
        if (gParty->items[ITEM_MAX_MUSHROOM] != ITEM_NEVER_HAD)
            return value - (sum + gParty->items[ITEM_MAX_MUSHROOM] * FIXED(0.3)) / 256;
        return value - sum / 256;
    }

    if (gParty->items[ITEM_MAX_MUSHROOM] != ITEM_NEVER_HAD)
        return value + (sum + gParty->items[ITEM_MAX_MUSHROOM] * FIXED(0.3)) / 256;
    return value + sum / 256;
}

/* Takes the damage of a hit off the target's HP (negative: heals it) and notes what actor_show_hit is to
 * show. `row` is the row of Attack.codes, or for a bro the enum HurtPose. */
void hit_apply(struct Actor *attacker, struct Actor *target, s32 amount, s32 row, s32 popupX, s32 popupZ,
               s32 popupKind)
{
    struct ActorPart *attackerPart;
    const u16 *codes;

    if (target->part == NULL)
    {
        gWorld->hitFlags.fixedDamage = 0;
        return;
    }

    if (target->part->id < 0)
    {
        gWorld->hitFlags.fixedDamage = 0;
        hit_apply_to_bro(attacker, target, amount, row, popupX, popupZ, 0);
        return;
    }

    if (!gWorld->hitFlags.fixedDamage)
    {
        attackerPart = attacker->part;
        if (attackerPart->onceScale != 0)
        {
            amount = amount * attackerPart->onceScale / 256;
            attackerPart->onceScale = 0;
        }

        if (attacker->part->gearEffect[WORN_BADGE] == GEAR_EFFECT_MUSHROOM_POW)
            amount = (amount > 0) ? mushroom_bonus(amount, 0) : mushroom_bonus(amount, 1);
    }

    gWorld->hitFlags.fixedDamage = 0;
    if (gWorld->flags.doubleDamage)
        amount *= 2;

    target->mode.hurt = 1;

    if (!target->touchFlags.noDamage)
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
            status_inflict(target->part, attacker->hitStatus, attacker->statusArg.value,
                           attacker->statusExtra);
        }

        attacker->hitStatus = 0;
        attacker->statusArg.value = 0;
        attacker->statusExtra = 0;
    }

    if (gWorld->active->id < 0)
    {
        battle_raise_events(BATTLE_EVENT_ENEMY_HIT);
        part_start_script(target->part);
    }
    else
    {
        battle_raise_events(BATTLE_EVENT_ENEMY_COUNTERED);
        part_interrupt_script(target->part);
    }

    target->attacker = attacker;
    if (attacker->attack != NULL)
    {
        codes = attacker->attack->codes;
        if (codes[0] != HIT_EFFECT_DEFAULT)
            target->hitEffect = codes[row];
        else
            target->hitEffect = codes[0];
    }

    target->damage = amount;
    target->popupKind = popupKind;
    target->popupX = popupX;
    target->popupY.start = TO_PIXELS(target->posY);
    target->popupZ = popupZ;
}

/* The same for a bro: he can go down, and a bro who was tripped gets up by it. */
void hit_apply_to_bro(struct Actor *attacker, struct Actor *target, s32 damage, s32 pose, s32 popupX,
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
        attacker->touchFlags.hitLuigi = 1;
    if (kind == PART_ID_MARIO)
        attacker->touchFlags.hitMario = 1;

    target->mode.hurt = 1;
    attackerPart = attacker->part;
    if (attackerPart->onceScale != 0)
    {
        damage = damage * attackerPart->onceScale / 256;
        attackerPart->onceScale = 0;
    }

    if (gWorld->flags.doubleDamage)
        damage *= 2;
    if (part->hp <= damage)
    {
        part->hp = 0;
        gWorld->ko.state = KO_DOWN;
        gWorld->ko.hero = ~part->id;
    }
    else
    {
        part->hp -= damage;
    }

    attack = attacker->attack;
    target->hitEffect =
        attack != NULL ? gHeroPoseSprites[gWorld->brosFlags.carrying][attack->codes[0]][pose] : 0;

    if (attack != NULL && attack->codes[0] != 0)
    {
        if (kind == PART_ID_MARIO)
            play_sound(SE_HERO_HURT_BADLY, -1);
        if (kind == PART_ID_LUIGI)
            play_sound(SE_HERO_HURT_BADLY, -1);
    }
    else if (kind == PART_ID_MARIO)
    {
        play_sound(SE_HERO_HURT, -1);
    }
    else if (kind == PART_ID_LUIGI)
    {
        play_sound(SE_HERO_HURT, -1);
    }

    before = part->status;

    if (part->hp != 0 && attacker->hitStatus != 0 &&
        status_inflict(part, attacker->hitStatus, attacker->statusArg.value, attacker->statusExtra))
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
        part->turns.down = 0;
    }

    target->attacker = attacker;
    target->damage = damage;
    target->popupKind = popupKind;
    target->popupX = popupX;
    target->popupY.start = TO_PIXELS(target->posY);
    target->popupZ = popupZ;
    gWorld->hitFlags.heroHurt = 1;
    battle_raise_events(BATTLE_EVENT_BRO_HIT);
}

/* Damage of a plain attack: 0.4 of the attacker's POW less 0.2 of the target's DEF, times `mult` (8.8). It is
 * at least 4 for a mult from 2 on, at least 2 for one above 0.6, and always at least 1. */
static inline s32 plain_damage(struct Actor *obj, struct Actor *target, s32 mult)
{
    s32 attack = obj->part->pow;
    s32 m = mult;
    u16 attackScale = obj->part->powScale;
    s32 defense = target->part->def;
    u16 defenseScale = target->part->defScale;
    s32 damage;

    damage = attack * FIXED(0.4);
    damage = damage * attackScale / 256;
    damage -= defenseScale * FIXED(0.2) * defense / 256;
    damage = damage * m / 256;

    if (m > FIXED(0.6) && damage < FIXED(2))
        damage = FIXED(2);
    if (m >= FIXED(2) && damage < FIXED(4))
        damage = FIXED(4);
    if (damage <= FIXED(1))
        damage = FIXED(1);

    damage /= 256;
    return damage;
}

/* Starts the damage of a Bros. Attack: declares `kind` (which hit of the attack it is), the factor for the
 * level the player picked (8.8), the damage of the two battlers' stats, and `scale`, which the attack sets
 * for the hit. */
#define BROS_ATTACK_BASE(slow, normal, expert)           \
    s32 kind = HIT_GET_STEP(hit);                        \
    s32 attack = obj->part->pow;                         \
    u16 attackScale = obj->part->powScale;               \
    s32 defense = target->part->def;                     \
    u16 defenseScale = target->part->defScale;           \
    s32 factor;                                          \
    s32 damage;                                          \
    s32 scale;                                           \
                                                         \
    switch (gWorld->turnFlags.brosLevel + 1)             \
    {                                                    \
    case 1:                                              \
        factor = FIXED(slow);                            \
        break;                                           \
    case 2:                                              \
        factor = FIXED(normal);                          \
        break;                                           \
    case 3:                                              \
        factor = FIXED(expert);                          \
        break;                                           \
    default:                                             \
        factor = 1;                                      \
        break;                                           \
    }                                                    \
                                                         \
    damage = attack * FIXED(0.4);                        \
    damage = damage * attackScale / 256;                 \
    damage -= defenseScale * FIXED(0.2) * defense / 256; \
    if (damage < FIXED(2))                               \
    {                                                    \
        damage = FIXED(2);                               \
    }

/* The end of it: the damage in whole points, at least 1 */
#define RETURN_BROS_DAMAGE(scale)         \
    scale = damage * scale / 256;         \
    scale = scale * factor / (256 * 256); \
    if (scale <= 0)                       \
        scale = 1;                        \
    return scale

/* The factor of a Bros. Attack's hit number `step` */
#define STEP_SCALE(step, value) \
    case step:                  \
        scale = FIXED(value);   \
        break

#define OTHER_STEPS_SCALE(value) \
    default:                     \
        scale = FIXED(value);    \
        break

/* A hit of an advanced form gets weaker with the hits before it (Actor.count): the first one, up to the
 * third, the fifth, the seventh, and all later ones. */
#define TIRING_STEP_SCALE(step, first, third, fifth, seventh, later) \
    case step:                                                       \
        if ((s16)obj->count == 0)                                    \
            scale = FIXED(first);                                    \
        else if ((s16)obj->count <= 2)                               \
            scale = FIXED(third);                                    \
        else if ((s16)obj->count <= 4)                               \
            scale = FIXED(fifth);                                    \
        else if ((s16)obj->count <= 6)                               \
            scale = FIXED(seventh);                                  \
        else                                                         \
            scale = FIXED(later);                                    \
        break

/* The factor of a solo attack, by hero, weapon and timing */
#define SOLO_SCALE(attack, value) \
    case attack:                  \
        mult = FIXED(value);      \
        break

/* The factor of a hit is another one if the bros have different targets */
#define STEP_SCALE_BY_TARGET(step, same, apart)                                                  \
    case step:                                                                                   \
        scale = gWorld->slots[SLOT_MARIO]->body.target == gWorld->slots[SLOT_LUIGI]->body.target \
                    ? FIXED(same)                                                                \
                    : FIXED(apart);                                                              \
        break

/* One of three factors by chance, from `least` on by `step` */
#define ONE_OF_THREE(least, step) ((u32)rand_below(3, mt19937_next()) * (step) + (least))

/* The damage of a bro's attack: 0.4 of his POW less 0.2 of the target's DEF, times a factor for the attack
 * and how well it was timed. A Bros. Attack has one more for its level (slow, normal, expert) and does at
 * least 2 before both. */
s32 bro_attack_damage(struct Actor *obj, struct Actor *target, s32 hit)
{
    s32 type;
    struct ActorPart *part;

    if (obj->mode.side != SIDE_HERO)
        return 0;

    type = hit & HIT_KIND;
    part = obj->part;

    if (type == HIT_BROS)
    {
        switch (hit & HIT_ATTACK)
        {
        case HIT_MARIO | HIT_JUMP | HIT_BROS: /* Splash Bros. */
        {
            BROS_ATTACK_BASE(0.96, 1.2, 1.44);

            switch (kind)
            {
                STEP_SCALE(0, 0.5);
                STEP_SCALE(1, 1.0);
                STEP_SCALE(2, 1.0);
                STEP_SCALE(3, 1.5);
                STEP_SCALE(4, 2.0);
                STEP_SCALE(5, 2.5);
                STEP_SCALE(6, 1.0);
                STEP_SCALE(7, 1.5);
                STEP_SCALE(8, 2.2);
                OTHER_STEPS_SCALE(1.0);
            }

            RETURN_BROS_DAMAGE(scale);
        }

        case HIT_MARIO | HIT_JUMP | HIT_BROS | HIT_SECOND: /* Swing Bros. */
        {
            BROS_ATTACK_BASE(0.96, 1.2, 1.44);

            switch (kind)
            {
                STEP_SCALE(0, 0.5);
                STEP_SCALE(1, 0.5);
                STEP_SCALE_BY_TARGET(2, 1.5, 1.0);
                STEP_SCALE_BY_TARGET(3, 2.5, 1.5);
                STEP_SCALE_BY_TARGET(4, 1.5, 1.0);
                STEP_SCALE_BY_TARGET(5, 3.0, 2.0);
                STEP_SCALE_BY_TARGET(6, 1.5, 1.0);
                STEP_SCALE_BY_TARGET(7, 4.0, 2.5);
                STEP_SCALE(8, 0.2);
                OTHER_STEPS_SCALE(1.0);
            }

            RETURN_BROS_DAMAGE(scale);
        }

        case HIT_MARIO | HIT_HAMMER | HIT_BROS: /* Chopper Bros. */
        {
            BROS_ATTACK_BASE(0.8, 1.0, 1.2);

            switch (kind)
            {
                STEP_SCALE(0, 0.5);
                STEP_SCALE(1, 1.0);
                STEP_SCALE(2, 1.5);
                STEP_SCALE(3, 1.65);
                TIRING_STEP_SCALE(4, 1.5, 0.4, 0.2, 0.1, 0.05);
                TIRING_STEP_SCALE(5, 2.0, 0.6, 0.3, 0.2, 0.1);
                OTHER_STEPS_SCALE(1.0);
            }

            RETURN_BROS_DAMAGE(scale);
        }

        case HIT_MARIO | HIT_HAND | HIT_BROS: /* Fire Bros. */
        {
            BROS_ATTACK_BASE(0.8, 0.9, 1.0);

            switch (kind)
            {
                STEP_SCALE(0, 0.5);
                STEP_SCALE(1, 0.5);
                STEP_SCALE(2, 0.25);
                STEP_SCALE(3, obj->work.press.hits * 0.1);
                STEP_SCALE(4, obj->work.press.hits * 0.25);
                STEP_SCALE(5, obj->work.press.hits * 0.45);
                OTHER_STEPS_SCALE(1.0);
            }

            RETURN_BROS_DAMAGE(scale);
        }

        case HIT_LUIGI | HIT_JUMP | HIT_BROS: /* Bounce Bros. */
        {
            BROS_ATTACK_BASE(0.8, 1.0, 1.2);
            kind &= 0xF;
            switch (kind)
            {
                STEP_SCALE(0, 0.5);
                STEP_SCALE(1, 1.0);
                STEP_SCALE(2, 1.0);
                STEP_SCALE(3, 1.5);
                STEP_SCALE(4, 2.0);
                STEP_SCALE(5, 2.5);
                STEP_SCALE(6, 1.5);
                STEP_SCALE(7, 0.5);
                STEP_SCALE(8, 1.0);
                STEP_SCALE(9, 0.5);
                STEP_SCALE(10, 1.0);
                OTHER_STEPS_SCALE(1.0);
            }

            RETURN_BROS_DAMAGE(scale);
        }

        case HIT_LUIGI | HIT_HAMMER | HIT_BROS: /* Knockback Bros. */
        {
            BROS_ATTACK_BASE(0.96, 1.2, 1.44);

            switch (kind)
            {
                STEP_SCALE(0, 0.5);
                STEP_SCALE(1, 1.0);
                STEP_SCALE(2, 1.5);
                STEP_SCALE(3, 2.0);
            case 4:
                if (obj->count == 0)
                    scale = FIXED(1.5);
                else
                    scale = FIXED(0.03);
                break;
                TIRING_STEP_SCALE(5, 2.2, 0.4, 0.2, 0.1, 0.05);
                OTHER_STEPS_SCALE(1.0);
            }

            RETURN_BROS_DAMAGE(scale);
        }

        case HIT_LUIGI | HIT_HAMMER | HIT_BROS | HIT_SECOND: /* Cyclone Bros. */
        {
            BROS_ATTACK_BASE(0.96, 1.2, 1.44);

            switch (kind)
            {
                STEP_SCALE(0, 0.5);
                STEP_SCALE(1, 0.3);
            case 2:
                scale = (rand_below(4, mt19937_next()) + 1) * FIXED(0.25);
                break;

            case 3:
                scale = (rand_below(4, mt19937_next()) + 1) * FIXED(0.25);
                break;
                OTHER_STEPS_SCALE(1.0);
            }

            RETURN_BROS_DAMAGE(scale);
        }

        case HIT_LUIGI | HIT_HAND | HIT_BROS: /* Thunder Bros. */
        {
            BROS_ATTACK_BASE(0.8, 1.0, 1.2);

            switch (kind)
            {
                STEP_SCALE(0, 0.5);
                STEP_SCALE(1, 1.0);
                STEP_SCALE(2, 0.2);
                STEP_SCALE(3, 0.5);
                STEP_SCALE(4, 1.0);
                STEP_SCALE(5, 1.2);
                STEP_SCALE(6, 1.75);
                OTHER_STEPS_SCALE(1.0);
            }

            RETURN_BROS_DAMAGE(scale);
        }

        case HIT_LUIGI | HIT_JUMP | HIT_BROS | HIT_SECOND:
        case HIT_MARIO | HIT_HAMMER | HIT_BROS | HIT_SECOND:
        case HIT_MARIO | HIT_HAND | HIT_BROS | HIT_SECOND:
        case HIT_LUIGI | HIT_HAND | HIT_BROS | HIT_SECOND:
        case 72:
        case 73:
        case 74:
        case 75:
        case 76:
        case 77:
            return 1;
        }
    }
    else if (type == HIT_COUNTER)
    {
        s32 mult;

        if (part->gearEffect[WORN_BADGE] == GEAR_EFFECT_COUNTER)
            mult = FIXED(1.75);
        else
            mult = 0;

        return counter_damage(obj, target, mult);
    }
    else if (type == HIT_SOLO)
    {
        s32 mult;

        switch (hit & (HIT_LUIGI | HIT_WEAPON | HIT_STEP(3)))
        {
            SOLO_SCALE(HIT_MARIO | HIT_JUMP | HIT_STEP(0), 0.6);
            SOLO_SCALE(HIT_MARIO | HIT_JUMP | HIT_STEP(1), 1.2);
            SOLO_SCALE(HIT_MARIO | HIT_JUMP | HIT_STEP(2), 2.3);
            SOLO_SCALE(HIT_LUIGI | HIT_JUMP | HIT_STEP(0), 0.6);
            SOLO_SCALE(HIT_LUIGI | HIT_JUMP | HIT_STEP(1), 1.0);
            SOLO_SCALE(HIT_LUIGI | HIT_JUMP | HIT_STEP(2), 2.0);
            SOLO_SCALE(HIT_MARIO | HIT_HAMMER | HIT_STEP(0), 0.4);
            /* it goes by the best hammers the bros have */
        case HIT_MARIO | HIT_HAMMER | HIT_STEP(1):
            mult = FIXED(
                (ONE_OF_THREE(0.9, 0.1) * (1 - GAME_FLAG(FLAG_SUPER_HAMMERS)) +
                 ONE_OF_THREE(0.8, 0.2) * (GAME_FLAG(FLAG_SUPER_HAMMERS) - GAME_FLAG(FLAG_ULTRA_HAMMERS)) +
                 ONE_OF_THREE(0.8, 0.25) * GAME_FLAG(FLAG_ULTRA_HAMMERS)));
            break;
            SOLO_SCALE(HIT_MARIO | HIT_HAMMER | HIT_STEP(2), 2.1);
            SOLO_SCALE(HIT_LUIGI | HIT_HAMMER | HIT_STEP(0), 0.4);

        case HIT_LUIGI | HIT_HAMMER | HIT_STEP(1):
            mult = FIXED(
                (ONE_OF_THREE(1.0, 0.15) * (1 - GAME_FLAG(FLAG_SUPER_HAMMERS)) +
                 ONE_OF_THREE(0.9, 0.23) * (GAME_FLAG(FLAG_SUPER_HAMMERS) - GAME_FLAG(FLAG_ULTRA_HAMMERS)) +
                 ONE_OF_THREE(0.8, 0.3) * GAME_FLAG(FLAG_ULTRA_HAMMERS)));
            break;
            SOLO_SCALE(HIT_LUIGI | HIT_HAMMER | HIT_STEP(2), 2.5);
            SOLO_SCALE(HIT_MARIO | HIT_HAND | HIT_STEP(0), 0.3);
            SOLO_SCALE(HIT_MARIO | HIT_HAND | HIT_STEP(1), 1.15);
            SOLO_SCALE(HIT_MARIO | HIT_HAND | HIT_STEP(2), 2.2);
            SOLO_SCALE(HIT_LUIGI | HIT_HAND | HIT_STEP(0), 0.3);
            SOLO_SCALE(HIT_LUIGI | HIT_HAND | HIT_STEP(1), 1.15);
            SOLO_SCALE(HIT_LUIGI | HIT_HAND | HIT_STEP(2), 2.2);

        default:
            return 0;
        }

        return plain_damage(obj, target, mult);
    }

    return 0;
}
