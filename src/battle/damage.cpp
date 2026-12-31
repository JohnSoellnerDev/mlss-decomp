/* Hits in a battle: what they cost and what follows. */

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
static s32 stache_8_8(struct ActorPart *p)
{
    return p->stache << 8;
}

static void hit_apply_to_bro(struct Actor *attacker, struct Actor *target, s32 damage, s32 pose, s32 popupX,
                             s32 popupZ, s32 popupKind);
static s32 bro_attack_damage(struct Actor *obj, struct Actor *target, s32 hit);

/* A bro's attack hits a battler: takes the damage off its HP, shows the number and gives it the statuses of
 * the hit (the HIT_ bits). Returns an enum AttackResult. */
s32 bro_attack_hit(struct Actor *actor, struct Actor *target, s32 unusedX, s32 unusedZ, s32 hit)
{
    struct ActorPart *attacker;
    struct ActorPart *victim;
    s32 scale;
    s32 row;
    s32 popupKind;
    u32 roll;
    const struct PartTemplate *tmpl;
    s32 code;
    s32 power;
    s32 kind;
    s32 luckPct;
    s32 x;
    s32 z;
    s32 factor;

    attacker = actor->part;
    victim = target->part;
    gWorld->fixedDamage = 0;

    if (victim->body.side != SIDE_HERO && victim->body.side != SIDE_ENEMY)
        return ATTACK_BEATS;

    if (target->sprite == 0)
        target = &target->part->body;

    gWorld->landedOn = (hit & HIT_LANDS_ON) != 0;
    power = -1;
    scale = FIXED(1);
    row = 0;

    if (target->side == SIDE_ENEMY)
    {
        const struct Attack *attack = target->attack;

        if (attack != NULL && (hit & HIT_WEAPON) == HIT_JUMP && (attack->openFlags & ATTACK_OPEN) == 0)
            return ATTACK_AVOIDED;
    }

    if (&victim->body == target && victim->body.side == SIDE_ENEMY)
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

                    if (((hit >> 8) & 0xF) == 1)
                    {
                        target->timer = 5;
                        target->dx = FIXED(1.4);
                        target->dh = -FIXED(1.4);
                    }
                    else
                    {
                        target->timer = 2;

                        do
                        {
                            target->dx = ONE_PIXEL;
                            target->dh = -ONE_PIXEL;
                        } while (0);
                    }

                    code |= 4;
                }
            }
        }

        if (code == REACTION_IMMUNE)
        {
            gWorld->fixedDamage = 1;
            power = 1;
            code = 0;
        }

        if (code > 0)
        {
            gWorld->fixedDamage = 0;
            return code == REACTION_AVOID ? ATTACK_ON_SPIKES : ATTACK_AVOIDED;
        }
    }

    tmpl = victim->tmpl;
    popupKind = POPUP_NORMAL;

    if (power <= 0)
    {
        if ((hit & HIT_KIND) == HIT_COUNTER)
        {
            row = 0;
        }
        else if ((hit & HIT_KIND) == HIT_BROS)
        {
            row = (hit >> 8) & 0xF;
        }
        else
        {
            u8 n = (hit >> 8) & 0xF;

            if (n == 1)
                row = 0;
            else if (n == 0)
                row = 1;
        }

        switch (hit & HIT_EXTRA)
        {
        case HIT_DROPS_ITEM:
            if (target->part->turns.dropState == 0)
            {
                if (tmpl->dropWeight0 <=
                    (s32)rand_below(tmpl->dropWeight0 + tmpl->dropWeight1, mt19937_next()))
                {
                    target->part->turns.dropState = 2;
                    battle_change_goods(tmpl->dropItem0, 1);
                }
                else
                {
                    target->part->turns.dropState = 1;
                    battle_change_goods(tmpl->dropItem1, 1);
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

        if (((hit & HIT_FIRE) != 0 && tmpl->fire == ELEMENT_WEAK) ||
            ((hit & HIT_THUNDER) != 0 && tmpl->thunder == ELEMENT_WEAK))
        {
            popupKind = POPUP_CRITICAL;
        }
        else if (((hit & HIT_FIRE) != 0 && tmpl->fire == ELEMENT_HEALS) ||
                 ((hit & HIT_THUNDER) != 0 && tmpl->thunder == ELEMENT_HEALS))
        {
            popupKind = POPUP_HEALS;
        }
        else if ((hit & HIT_KIND) == HIT_SOLO && row == 0)
        {
            roll = rand_below(100, mt19937_next());
            s32 stache = attacker->stache;
            s32 own;
            if (attacker->gearEffect[WORN_BADGE] == GEAR_EFFECT_LUCKY_HITS)
                own = stache * FIXED(1.2);
            else
                own = stache << 8;
            s32 ownLevel = attacker->level << 8;
            s32 targetLevel = victim->level << 8;
            tmpl = (void *)&victim->stache; /* only matches with this variable and the loop above */
            s32 targetStache = *(s16 *)tmpl << 8;
            s32 ownStache = stache_8_8(attacker);

            if (targetLevel == FIXED(LEVEL_MAX))
            {
                luckPct = 0;
            }
            else
            {
                if (ownLevel <= targetLevel * 25 / 256 + targetLevel + 1 &&
                    ownLevel >= targetLevel - targetLevel * 25 / 256 - 1)
                {
                    luckPct = (ownStache * FIXED(10) / targetStache) / 256;
                    if (luckPct < 6)
                        luckPct = 6;
                    if (luckPct > 16)
                        luckPct = 15;
                }
                else
                {
                    s32 margin = targetLevel / 4;
                    if (ownLevel <= margin + targetLevel + 2 && ownLevel >= targetLevel - margin - 2)
                    {
                        luckPct = (ownStache * FIXED(12) / targetStache) / 256;
                        if (luckPct < 10)
                            luckPct = 10;
                        if (luckPct > 20)
                            luckPct = 20;
                    }
                    else
                    {
                        luckPct = (ownStache * FIXED(6) / targetStache) / 256;
                        if (luckPct < 4)
                            luckPct = 4;
                        if (luckPct > 10)
                            luckPct = 10;
                    }
                }

                if (own != ownStache)
                {
                    luckPct += 15;
                    if (luckPct > 25)
                        luckPct = 25;
                }
            }

            if (roll < luckPct)
            {
                row = 2;
                hit = (hit & ~(3 << 8)) | (row << 8);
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

    if (!victim->staysUp && victim->hp == 0)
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

    if (target->part->body.side != SIDE_HERO && target->part->body.side != SIDE_ENEMY)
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
    if (!target->part->staysUp && target->part->hp == 0)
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

    if (battler->turns.poison != 0)
        amount = rand_below(5, mt19937_next()) + 2;
    else
        amount = rand_below(9, mt19937_next()) + 4;

    if (gWorld->doubleDamage)
        amount *= 2;
    if (battler->hp - amount < 0)
        battler->hp = 0;
    else
        battler->hp -= amount;

    if (!battler->staysUp && battler->hp == 0)
    {
        enemy_defeat(actor);
        battler->status = 0;
    }

    actor->damage = amount;
    actor->popupKind = POPUP_POISON;
    actor->popupX = TO_PIXELS(actor->posX) + actor->part->setup->ofsX;
    actor->popupY = TO_PIXELS(actor->posY) + actor->part->setup->ofsY;
    actor->popupZ = TO_PIXELS(actor->posZ) + actor->part->setup->ofsZ;

    if (battler->id < 0)
    {
        actor->hitEffect = SPRITE_MARIO_POISON_HURTS;

        if (battler->hp == 0)
        {
            gWorld->koState = KO_DOWN;
            gWorld->koHero = ~battler->id;
        }

        play_sound(battler->id == PART_ID_MARIO ? SE_MARIO_OUCH : SE_LUIGI_OUCH, -1);
    }
    else
    {
        actor->hitEffect = HIT_EFFECT_DEFAULT;
    }

    return 1;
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
        gWorld->fixedDamage = 0;
        return;
    }

    if (target->part->id < 0)
    {
        gWorld->fixedDamage = 0;
        hit_apply_to_bro(attacker, target, amount, row, popupX, popupZ, 0);
        return;
    }

    if (!gWorld->fixedDamage)
    {
        attackerPart = attacker->part;
        if (attackerPart->onceScale != 0)
        {
            amount = amount * attackerPart->onceScale / 256;
            attackerPart->onceScale = 0;
        }

        /* 0.2, 0.2, 0.25 and 0.3 more for each of the four kinds of Mushrooms carried */
        if (attacker->part->gearEffect[WORN_BADGE] == GEAR_EFFECT_MUSHROOM_POW)
        {
            amount = amount > 0 ? amount + ((gParty->items[ITEM_MUSHROOM] != ITEM_NEVER_HAD
                                                 ? gParty->items[ITEM_MUSHROOM] * FIXED(0.2)
                                                 : 0) +
                                            (gParty->items[ITEM_SUPER_MUSHROOM] != ITEM_NEVER_HAD
                                                 ? gParty->items[ITEM_SUPER_MUSHROOM] * FIXED(0.2)
                                                 : 0) +
                                            (gParty->items[ITEM_ULTRA_MUSHROOM] != ITEM_NEVER_HAD
                                                 ? gParty->items[ITEM_ULTRA_MUSHROOM] * FIXED(0.25)
                                                 : 0) +
                                            (gParty->items[ITEM_MAX_MUSHROOM] != ITEM_NEVER_HAD
                                                 ? gParty->items[ITEM_MAX_MUSHROOM] * FIXED(0.3)
                                                 : 0)) /
                                               256
                                : amount - ((gParty->items[ITEM_MUSHROOM] != ITEM_NEVER_HAD
                                                 ? gParty->items[ITEM_MUSHROOM] * FIXED(0.2)
                                                 : 0) +
                                            (gParty->items[ITEM_SUPER_MUSHROOM] != ITEM_NEVER_HAD
                                                 ? gParty->items[ITEM_SUPER_MUSHROOM] * FIXED(0.2)
                                                 : 0) +
                                            (gParty->items[ITEM_ULTRA_MUSHROOM] != ITEM_NEVER_HAD
                                                 ? gParty->items[ITEM_ULTRA_MUSHROOM] * FIXED(0.25)
                                                 : 0) +
                                            (gParty->items[ITEM_MAX_MUSHROOM] != ITEM_NEVER_HAD
                                                 ? gParty->items[ITEM_MAX_MUSHROOM] * FIXED(0.3)
                                                 : 0)) /
                                               256;
        }
    }

    gWorld->fixedDamage = 0;
    if (gWorld->doubleDamage)
        amount *= 2;

    target->hurt = 1;

    if (!target->noDamage)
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
            status_inflict(target->part, attacker->hitStatus, attacker->statusArg, attacker->statusExtra);
        }

        attacker->hitStatus = 0;
        attacker->statusArg = 0;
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
    target->popupY = TO_PIXELS(target->posY);
    target->popupZ = popupZ;
}

/* The same for a bro: he can go down, and a bro who was tripped gets up by it. */
static void hit_apply_to_bro(struct Actor *attacker, struct Actor *target, s32 damage, s32 pose, s32 popupX,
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
        attacker->hitLuigi = 1;
    if (kind == PART_ID_MARIO)
        attacker->hitMario = 1;

    target->hurt = 1;
    attackerPart = attacker->part;
    if (attackerPart->onceScale != 0)
    {
        damage = damage * attackerPart->onceScale / 256;
        attackerPart->onceScale = 0;
    }

    if (gWorld->doubleDamage)
        damage *= 2;
    if (part->hp <= damage)
    {
        part->hp = 0;
        gWorld->koState = KO_DOWN;
        gWorld->koHero = ~part->id;
    }
    else
    {
        part->hp -= damage;
    }

    attack = attacker->attack;
    target->hitEffect = attack != NULL ? gHeroPoseSprites[gWorld->carrying][attack->codes[0]][pose] : 0;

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
        status_inflict(part, attacker->hitStatus, attacker->statusArg, attacker->statusExtra))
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
    target->popupY = TO_PIXELS(target->posY);
    target->popupZ = popupZ;
    gWorld->heroHurt = 1;
    battle_raise_events(BATTLE_EVENT_BRO_HIT);
}

/* The damage of a bro's attack: 0.4 of his POW less 0.2 of the target's DEF, times a factor for the attack
 * and how well it was timed. A Bros. Attack has one more for its level (slow, normal, expert) and does at
 * least 2 before both. */
static s32 bro_attack_damage(struct Actor *obj, struct Actor *target, s32 hit)
{
    s32 type;
    struct ActorPart *part;

    if (obj->side != SIDE_HERO)
        return 0;

    type = hit & HIT_KIND;
    part = obj->part;

    if (type == HIT_BROS)
    {
        switch (hit & HIT_ATTACK)
        {
        case HIT_MARIO | HIT_JUMP | HIT_BROS: /* Splash Bros. */
        {
            s32 kind = (hit >> 8) & 0xF;
            s32 attack = obj->part->pow;
            u16 attackScale = obj->part->powScale;
            s32 defense = target->part->def;
            u16 defenseScale = target->part->defScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch (gWorld->brosLevel + 1)
            {
            case 1:
                factor = FIXED(0.96);
                break;
            case 2:
                factor = FIXED(1.2);
                break;
            case 3:
                factor = FIXED(1.44);
                break;
            default:
                factor = 1;
                break;
            }

            damage = attack * FIXED(0.4);
            damage = damage * attackScale / 256;
            damage -= defenseScale * FIXED(0.2) * defense / 256;
            if (damage < FIXED(2))
            {
                damage = FIXED(2);
            }

            switch (kind)
            {
            case 0:
                scale = FIXED(0.5);
                break;

            case 1:
                scale = FIXED(1.0);
                break;

            case 2:
                scale = FIXED(1.0);
                break;

            case 3:
                scale = FIXED(1.5);
                break;

            case 4:
                scale = FIXED(2.0);
                break;

            case 5:
                scale = FIXED(2.5);
                break;

            case 6:
                scale = FIXED(1.0);
                break;

            case 7:
                scale = FIXED(1.5);
                break;

            case 8:
                scale = FIXED(2.2);
                break;

            default:
                scale = FIXED(1.0);
                break;
            }

            scale = damage * scale / 256;
            scale = scale * factor / (256 * 256);
            if (scale <= 0)
                scale = 1;
            return scale;
        }

        case HIT_MARIO | HIT_JUMP | HIT_BROS | HIT_SECOND: /* Swing Bros. */
        {
            s32 kind = (hit >> 8) & 0xF;
            s32 attack = obj->part->pow;
            u16 attackScale = obj->part->powScale;
            s32 defense = target->part->def;
            u16 defenseScale = target->part->defScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch (gWorld->brosLevel + 1)
            {
            case 1:
                factor = FIXED(0.96);
                break;
            case 2:
                factor = FIXED(1.2);
                break;
            case 3:
                factor = FIXED(1.44);
                break;
            default:
                factor = 1;
                break;
            }

            damage = attack * FIXED(0.4);
            damage = damage * attackScale / 256;
            damage -= defenseScale * FIXED(0.2) * defense / 256;
            if (damage < FIXED(2))
            {
                damage = FIXED(2);
            }

            switch (kind)
            {
            case 0:
                scale = FIXED(0.5);
                break;

            case 1:
                scale = FIXED(0.5);
                break;

            case 2:
                scale = gWorld->slots[SLOT_MARIO]->body.target == gWorld->slots[SLOT_LUIGI]->body.target
                            ? FIXED(1.5)
                            : FIXED(1.0);
                break;

            case 3:
                scale = gWorld->slots[SLOT_MARIO]->body.target == gWorld->slots[SLOT_LUIGI]->body.target
                            ? FIXED(2.5)
                            : FIXED(1.5);
                break;

            case 4:
                scale = gWorld->slots[SLOT_MARIO]->body.target == gWorld->slots[SLOT_LUIGI]->body.target
                            ? FIXED(1.5)
                            : FIXED(1.0);
                break;

            case 5:
                scale = gWorld->slots[SLOT_MARIO]->body.target == gWorld->slots[SLOT_LUIGI]->body.target
                            ? FIXED(3.0)
                            : FIXED(2.0);
                break;

            case 6:
                scale = gWorld->slots[SLOT_MARIO]->body.target == gWorld->slots[SLOT_LUIGI]->body.target
                            ? FIXED(1.5)
                            : FIXED(1.0);
                break;

            case 7:
                scale = gWorld->slots[SLOT_MARIO]->body.target == gWorld->slots[SLOT_LUIGI]->body.target
                            ? FIXED(4.0)
                            : FIXED(2.5);
                break;

            case 8:
                scale = FIXED(0.2);
                break;

            default:
                scale = FIXED(1.0);
                break;
            }

            scale = damage * scale / 256;
            scale = scale * factor / (256 * 256);
            if (scale <= 0)
                scale = 1;
            return scale;
        }

        case HIT_MARIO | HIT_HAMMER | HIT_BROS: /* Chopper Bros. */
        {
            s32 kind = (hit >> 8) & 0xF;
            s32 attack = obj->part->pow;
            u16 attackScale = obj->part->powScale;
            s32 defense = target->part->def;
            u16 defenseScale = target->part->defScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch (gWorld->brosLevel + 1)
            {
            case 1:
                factor = FIXED(0.8);
                break;
            case 2:
                factor = FIXED(1.0);
                break;
            case 3:
                factor = FIXED(1.2);
                break;
            default:
                factor = 1;
                break;
            }

            damage = attack * FIXED(0.4);
            damage = damage * attackScale / 256;
            damage -= defenseScale * FIXED(0.2) * defense / 256;
            if (damage < FIXED(2))
            {
                damage = FIXED(2);
            }

            switch (kind)
            {
            case 0:
                scale = FIXED(0.5);
                break;

            case 1:
                scale = FIXED(1.0);
                break;

            case 2:
                scale = FIXED(1.5);
                break;

            case 3:
                scale = FIXED(1.65);
                break;

            case 4:
                if (obj->count == 0)
                    scale = FIXED(1.5);
                else if (obj->count <= 2)
                    scale = FIXED(0.4);
                else if (obj->count <= 4)
                    scale = FIXED(0.2);
                else if (obj->count <= 6)
                    scale = FIXED(0.1);
                else
                    scale = FIXED(0.05);
                break;

            case 5:
                if (obj->count == 0)
                    scale = FIXED(2.0);
                else if (obj->count <= 2)
                    scale = FIXED(0.6);
                else if (obj->count <= 4)
                    scale = FIXED(0.3);
                else if (obj->count <= 6)
                    scale = FIXED(0.2);
                else
                    scale = FIXED(0.1);
                break;

            default:
                scale = FIXED(1.0);
                break;
            }

            scale = damage * scale / 256;
            scale = scale * factor / (256 * 256);
            if (scale <= 0)
                scale = 1;
            return scale;
        }

        case HIT_MARIO | HIT_HAND | HIT_BROS: /* Fire Bros. */
        {
            s32 kind = (hit >> 8) & 0xF;
            s32 attack = obj->part->pow;
            u16 attackScale = obj->part->powScale;
            s32 defense = target->part->def;
            u16 defenseScale = target->part->defScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch (gWorld->brosLevel + 1)
            {
            case 1:
                factor = FIXED(0.8);
                break;
            case 2:
                factor = FIXED(0.9);
                break;
            case 3:
                factor = FIXED(1.0);
                break;
            default:
                factor = 1;
                break;
            }

            damage = attack * FIXED(0.4);
            damage = damage * attackScale / 256;
            damage -= defenseScale * FIXED(0.2) * defense / 256;
            if (damage < FIXED(2))
            {
                damage = FIXED(2);
            }

            switch (kind)
            {
            case 0:
                scale = FIXED(0.5);
                break;

            case 1:
                scale = FIXED(0.5);
                break;

            case 2:
                scale = FIXED(0.25);
                break;

            case 3:
                scale = FIXED(obj->work[PRESS_HITS] * 0.1);
                break;

            case 4:
                scale = FIXED(obj->work[PRESS_HITS] * 0.25);
                break;

            case 5:
                scale = FIXED(obj->work[PRESS_HITS] * 0.45);
                break;

            default:
                scale = FIXED(1.0);
                break;
            }

            scale = damage * scale / 256;
            scale = scale * factor / (256 * 256);
            if (scale <= 0)
                scale = 1;
            return scale;
        }

        case HIT_LUIGI | HIT_JUMP | HIT_BROS: /* Bounce Bros. */
        {
            s32 kind = (hit >> 8) & 0xF;
            s32 attack = obj->part->pow;
            u16 attackScale = obj->part->powScale;
            s32 defense = target->part->def;
            u16 defenseScale = target->part->defScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch (gWorld->brosLevel + 1)
            {
            case 1:
                factor = FIXED(0.8);
                break;
            case 2:
                factor = FIXED(1.0);
                break;
            case 3:
                factor = FIXED(1.2);
                break;
            default:
                factor = 1;
                break;
            }

            damage = attack * FIXED(0.4);
            damage = damage * attackScale / 256;
            damage -= defenseScale * FIXED(0.2) * defense / 256;
            if (damage < FIXED(2))
            {
                damage = FIXED(2);
            }

            kind &= 0xF;
            switch (kind)
            {
            case 0:
                scale = FIXED(0.5);
                break;

            case 1:
                scale = FIXED(1.0);
                break;

            case 2:
                scale = FIXED(1.0);
                break;

            case 3:
                scale = FIXED(1.5);
                break;

            case 4:
                scale = FIXED(2.0);
                break;

            case 5:
                scale = FIXED(2.5);
                break;

            case 6:
                scale = FIXED(1.5);
                break;

            case 7:
                scale = FIXED(0.5);
                break;

            case 8:
                scale = FIXED(1.0);
                break;

            case 9:
                scale = FIXED(0.5);
                break;

            case 10:
                scale = FIXED(1.0);
                break;

            default:
                scale = FIXED(1.0);
                break;
            }

            scale = damage * scale / 256;
            scale = scale * factor / (256 * 256);
            if (scale <= 0)
                scale = 1;
            return scale;
        }

        case HIT_LUIGI | HIT_HAMMER | HIT_BROS: /* Knockback Bros. */
        {
            s32 kind = (hit >> 8) & 0xF;
            s32 attack = obj->part->pow;
            u16 attackScale = obj->part->powScale;
            s32 defense = target->part->def;
            u16 defenseScale = target->part->defScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch (gWorld->brosLevel + 1)
            {
            case 1:
                factor = FIXED(0.96);
                break;
            case 2:
                factor = FIXED(1.2);
                break;
            case 3:
                factor = FIXED(1.44);
                break;
            default:
                factor = 1;
                break;
            }

            damage = attack * FIXED(0.4);
            damage = damage * attackScale / 256;
            damage -= defenseScale * FIXED(0.2) * defense / 256;
            if (damage < FIXED(2))
            {
                damage = FIXED(2);
            }

            switch (kind)
            {
            case 0:
                scale = FIXED(0.5);
                break;

            case 1:
                scale = FIXED(1.0);
                break;

            case 2:
                scale = FIXED(1.5);
                break;

            case 3:
                scale = FIXED(2.0);
                break;
            case 4:
                if (obj->count == 0)
                    scale = FIXED(1.5);
                else
                    scale = FIXED(0.03);
                break;

            case 5:
                if (obj->count == 0)
                    scale = FIXED(2.2);
                else if (obj->count <= 2)
                    scale = FIXED(0.4);
                else if (obj->count <= 4)
                    scale = FIXED(0.2);
                else if (obj->count <= 6)
                    scale = FIXED(0.1);
                else
                    scale = FIXED(0.05);
                break;

            default:
                scale = FIXED(1.0);
                break;
            }

            scale = damage * scale / 256;
            scale = scale * factor / (256 * 256);
            if (scale <= 0)
                scale = 1;
            return scale;
        }

        case HIT_LUIGI | HIT_HAMMER | HIT_BROS | HIT_SECOND: /* Cyclone Bros. */
        {
            s32 kind = (hit >> 8) & 0xF;
            s32 attack = obj->part->pow;
            u16 attackScale = obj->part->powScale;
            s32 defense = target->part->def;
            u16 defenseScale = target->part->defScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch (gWorld->brosLevel + 1)
            {
            case 1:
                factor = FIXED(0.96);
                break;
            case 2:
                factor = FIXED(1.2);
                break;
            case 3:
                factor = FIXED(1.44);
                break;
            default:
                factor = 1;
                break;
            }

            damage = attack * FIXED(0.4);
            damage = damage * attackScale / 256;
            damage -= defenseScale * FIXED(0.2) * defense / 256;
            if (damage < FIXED(2))
            {
                damage = FIXED(2);
            }

            switch (kind)
            {
            case 0:
                scale = FIXED(0.5);
                break;

            case 1:
                scale = FIXED(0.3);
                break;
            case 2:
                scale = (rand_below(4, mt19937_next()) + 1) * FIXED(0.25);
                break;

            case 3:
                scale = (rand_below(4, mt19937_next()) + 1) * FIXED(0.25);
                break;

            default:
                scale = FIXED(1.0);
                break;
            }

            scale = damage * scale / 256;
            scale = scale * factor / (256 * 256);
            if (scale <= 0)
                scale = 1;
            return scale;
        }

        case HIT_LUIGI | HIT_HAND | HIT_BROS: /* Thunder Bros. */
        {
            s32 kind = (hit >> 8) & 0xF;
            s32 attack = obj->part->pow;
            u16 attackScale = obj->part->powScale;
            s32 defense = target->part->def;
            u16 defenseScale = target->part->defScale;
            s32 factor;
            s32 damage;
            s32 scale;

            switch (gWorld->brosLevel + 1)
            {
            case 1:
                factor = FIXED(0.8);
                break;
            case 2:
                factor = FIXED(1.0);
                break;
            case 3:
                factor = FIXED(1.2);
                break;
            default:
                factor = 1;
                break;
            }

            damage = attack * FIXED(0.4);
            damage = damage * attackScale / 256;
            damage -= defenseScale * FIXED(0.2) * defense / 256;
            if (damage < FIXED(2))
            {
                damage = FIXED(2);
            }

            switch (kind)
            {
            case 0:
                scale = FIXED(0.5);
                break;

            case 1:
                scale = FIXED(1.0);
                break;

            case 2:
                scale = FIXED(0.2);
                break;

            case 3:
                scale = FIXED(0.5);
                break;

            case 4:
                scale = FIXED(1.0);
                break;

            case 5:
                scale = FIXED(1.2);
                break;

            case 6:
                scale = FIXED(1.75);
                break;

            default:
                scale = FIXED(1.0);
                break;
            }

            scale = damage * scale / 256;
            scale = scale * factor / (256 * 256);
            if (scale <= 0)
                scale = 1;
            return scale;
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

        switch (hit & (HIT_LUIGI | HIT_WEAPON | (3 << 8)))
        {
        case HIT_MARIO | HIT_JUMP | (0 << 8):
            mult = FIXED(0.6);
            break;

        case HIT_MARIO | HIT_JUMP | (1 << 8):
            mult = FIXED(1.2);
            break;

        case HIT_MARIO | HIT_JUMP | (2 << 8):
            mult = FIXED(2.3);
            break;

        case HIT_LUIGI | HIT_JUMP | (0 << 8):
            mult = FIXED(0.6);
            break;

        case HIT_LUIGI | HIT_JUMP | (1 << 8):
            mult = FIXED(1.0);
            break;

        case HIT_LUIGI | HIT_JUMP | (2 << 8):
            mult = FIXED(2.0);
            break;

        case HIT_MARIO | HIT_HAMMER | (0 << 8):
            mult = FIXED(0.4);
            break;
            /* it goes by the best hammers the bros have */
        case HIT_MARIO | HIT_HAMMER | (1 << 8):
            mult = FIXED(((rand_below(3, mt19937_next()) * 0.1 + 0.9) *
                              (1 - test_flag(gGameVars->roomFlags, NULL, FLAG_SUPER_HAMMERS)) +
                          (rand_below(3, mt19937_next()) * 0.2 + 0.8) *
                              (test_flag(gGameVars->roomFlags, NULL, FLAG_SUPER_HAMMERS) -
                               test_flag(gGameVars->roomFlags, NULL, FLAG_ULTRA_HAMMERS)) +
                          (rand_below(3, mt19937_next()) * 0.25 + 0.8) *
                              test_flag(gGameVars->roomFlags, NULL, FLAG_ULTRA_HAMMERS)));
            break;

        case HIT_MARIO | HIT_HAMMER | (2 << 8):
            mult = FIXED(2.1);
            break;

        case HIT_LUIGI | HIT_HAMMER | (0 << 8):
            mult = FIXED(0.4);
            break;

        case HIT_LUIGI | HIT_HAMMER | (1 << 8):
            mult = FIXED(((rand_below(3, mt19937_next()) * 0.15 + 1.0) *
                              (1 - test_flag(gGameVars->roomFlags, NULL, FLAG_SUPER_HAMMERS)) +
                          (rand_below(3, mt19937_next()) * 0.23 + 0.9) *
                              (test_flag(gGameVars->roomFlags, NULL, FLAG_SUPER_HAMMERS) -
                               test_flag(gGameVars->roomFlags, NULL, FLAG_ULTRA_HAMMERS)) +
                          (rand_below(3, mt19937_next()) * 0.3 + 0.8) *
                              test_flag(gGameVars->roomFlags, NULL, FLAG_ULTRA_HAMMERS)));
            break;

        case HIT_LUIGI | HIT_HAMMER | (2 << 8):
            mult = FIXED(2.5);
            break;

        case HIT_MARIO | HIT_HAND | (0 << 8):
            mult = FIXED(0.3);
            break;

        case HIT_MARIO | HIT_HAND | (1 << 8):
            mult = FIXED(1.15);
            break;

        case HIT_MARIO | HIT_HAND | (2 << 8):
            mult = FIXED(2.2);
            break;

        case HIT_LUIGI | HIT_HAND | (0 << 8):
            mult = FIXED(0.3);
            break;

        case HIT_LUIGI | HIT_HAND | (1 << 8):
            mult = FIXED(1.15);
            break;

        case HIT_LUIGI | HIT_HAND | (2 << 8):
            mult = FIXED(2.2);
            break;

        default:
            return 0;
        }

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

    return 0;
}
